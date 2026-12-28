#!/usr/bin/env python3
"""Retain the original Settings right-panel bevel/stripes in a reusable profile."""
import argparse,re,struct
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--check',action='store_true');args=p.parse_args()
source=(root/'src/dssmm_background_data.h').read_text()
text='/* Generated from credited DS Style Settings assets; see docs/LAUNCHER-PORT.md. */\nstatic const uint8_t dssmm_panel_profile[2][6][4] = {\n'
row_indices=None
for theme in ('light','dark'):
 palette=[int(v,16) for v in re.findall(r'0x[0-9a-f]+',re.search(r'dssmm_'+theme+r'_palette\[\] = \{(.*?)\};',source,re.S)[1])]
 data=struct.unpack('<38400H',(root/f'assets/backgrounds/{theme}-settings.rgb555').read_bytes())
 def pair(x,y):return palette.index(data[y*240+x])|(palette.index(data[y*240+x+1])<<4)
 rows=[]
 for y in range(21,152):
  rows.append((pair(14,y),palette.index(data[y*240+120]),pair(224,y),pair(226,y)))
 templates=list(dict.fromkeys(rows))
 assert len(templates)==6
 indices=[templates.index(row) for row in rows]
 if row_indices is None:
  row_indices=indices
 else:
  assert row_indices==indices,'Light and Dark no longer share a row sequence'
 text+=' {\n'
 for values in templates:
  text+='  {'+','.join(f'0x{v:02x}' for v in values)+'},\n'
 text+=' },\n'
text+='};\n'
text+='static const uint8_t dssmm_panel_rows[131] = {\n'
for i in range(0,len(row_indices),24):
 text+='  '+','.join(map(str,row_indices[i:i+24]))+',\n'
text+='};\n'
target=root/'src/res/dssmm-panel.h'
if args.check:assert target.read_text()==text,'Regenerate DS Style panel profile'
else:target.write_text(text)
