#!/usr/bin/env python3
"""Actual linked plugin loader/FatFs with FAT16 sectors and a halfword-only cart."""
from pathlib import Path
import argparse,struct,subprocess,tempfile,ctypes,os
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_BLOCK,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
root=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--native-gbc',action='store_true');p.add_argument('--native-image',action='store_true');p.add_argument('--native-s8gba',action='store_true');p.add_argument('--pack',type=Path);p.add_argument('--extension');p.add_argument('--game-bytes',type=int,default=32768)
p.add_argument('--game-rom',type=Path,help='Use a GB/GBC ROM instead of the generated test file')
p.add_argument('--fault-read-sector',type=int,default=-1,help='Always fail sdcard_read_blocks covering this sector')
p.add_argument('--fault-read-after',type=int,default=-1,help='Fail every sdcard_read_blocks call after this many successful calls')
p.add_argument('--recover',action='store_true',help='After an injected fault, rerun the same load without it and require a launch')
p.add_argument('--output-rom',type=Path,help='Save the ROM assembled by the native loader for emulator testing')
a=p.parse_args();assert 0<a.game_bytes<=3*1024*1024
exact_stack = os.environ.get('DSSMM_ARM_IGM') == '1'
if a.game_rom or a.output_rom:
 assert a.native_gbc and a.game_rom and a.game_rom.suffix.lower() in ('.gb','.gbc')
 a.extension=a.game_rom.suffix.lower()[1:]
elf=(root/'firmware.ewram.elf').read_bytes()
version=(root/'superfw.gba').read_bytes()[0xc8:0xcc]
syms={r.split()[-1]:int(r.split()[0],16) for r in subprocess.check_output(['arm-none-eabi-nm',str(root/'firmware.ewram.elf')],text=True).splitlines() if len(r.split())==3}
entry=next(v for k,v in syms.items() if k.startswith('load_extemu_rom'))
s8gba_path=root/'build/s8gba.gba'
if not s8gba_path.exists():
 # SD/Lite do not bundle S8GBA (Chis-only), so build the payload on demand.
 s8gba_path=Path(tempfile.mkdtemp())/'s8gba.gba'
 subprocess.run(['bash',str(root/'scripts/build-s8gba.sh'),str(s8gba_path)],check=True)
s8gba=s8gba_path.read_bytes()
pce_path=root/'build/pceadvance.gba'
if not pce_path.exists():
 # The bundled payload is built by the kernel build; build on demand when absent.
 pce_path=Path(tempfile.mkdtemp())/'pceadvance.gba'
 subprocess.run(['bash',str(root/'scripts/build-pceadvance.sh'),str(pce_path)],check=True)
pce=pce_path.read_bytes()
cases=[('sms','mb',s8gba),('gg','mb',s8gba),('pce','gba',pce),('nsf','mbz',bytes([0x10,64,0,0,0x78,0x42,0xf0,0,0xf0,0,0xf0,0,0x60,0])),('txt','bin',struct.pack('<I',0xea00002e)+bytes(252)),('jpg','gba',struct.pack('<I',0xea00002e)+bytes(252))]
if a.native_gbc or a.native_image or a.native_s8gba:
 assert not(a.native_image and (a.native_gbc or a.native_s8gba)),'Select one native core'
 assert not(a.native_s8gba and (a.native_gbc or a.native_image)),'Select one native core'
 assert not a.pack,'Native cores use the pinned built-in payloads'
 boot_syms={r.split()[-1]:int(r.split()[0],16) for r in subprocess.check_output(['arm-none-eabi-nm',str(root/'firmware.elf')],text=True).splitlines() if len(r.split())==3}
 boot=(root/'superfw.gba').read_bytes()
 assets=boot[boot_syms['assets_start']-0x08000000:boot_syms['assets_end']-0x08000000]
 if 'satoru_prefix' in boot_syms:
  assets=boot[boot_syms['satoru_prefix']-0x08000000:boot_syms['satoru_prefix_end']-0x08000000]+assets
 tags=set();position=0
 while position+8<=len(assets):
  tag=assets[position:position+4];size=struct.unpack_from('<I',assets,position+4)[0]
  if not size:break
  tags.add(tag);position+=8+((size+3)&~3)
 if a.native_image and b'IMGV' not in tags:
  print('Bundled image viewer is not present on this board.');raise SystemExit(0)
 if a.native_s8gba and b'S8GB' not in tags:
  print('Bundled S8GBA core is not bundled on this board; portable plugin tests remain mandatory.');raise SystemExit(0)
 payload=s8gba if a.native_s8gba else (root/('build/satoru.gba' if a.native_gbc else 'build/image.gba')).read_bytes()
 if a.native_gbc:
  assert len(payload)%4==0 and payload[0xac:0xb0]==b'SATR'
 cases=[('gb','gba',payload),('gbc','gba',payload)] if a.native_gbc else [(ext,'gba',payload) for ext in ('jpg','jpeg','png','gif','bmp')] if a.native_image else [('sms','gba',payload),('gg','gba',payload),('sg','gba',payload),('sc','gba',payload),('col','gba',payload)] if a.native_s8gba else [('pce','gba',payload)]
if a.pack:
 cases=[(path.stem,path.suffix[1:],path.read_bytes()) for path in sorted(a.pack.iterdir()) if path.suffix in ('.mb','.mbz','.gba','.bin') and path.stat().st_size<0x40000]
if a.extension:cases=[case for case in cases if case[0]==a.extension]
assert cases,'No matching plugin cases'
for extension,suffix,payload in cases:
 plugin_key='sms' if extension=='gg' else extension
 disk=bytearray(8192*512)
 def w16(pos,value):struct.pack_into('<H',disk,pos,value)
 disk[:3]=b'\xeb\x3c\x90';disk[3:11]=b'DSSMM   ';w16(11,512);disk[13]=1;w16(14,1);disk[16]=2;w16(17,512);w16(19,8192);disk[21]=0xf8;w16(22,32);disk[54:62]=b'FAT16   ';w16(510,0xaa55)
 for copy in range(2):w16((1+copy*32)*512,0xfff8);w16((1+copy*32)*512+2,0xffff)
 next_cluster=2
 def allocate(data):
  global next_cluster
  first=next_cluster;count=(len(data)+511)//512
  for i in range(count):
   cluster=next_cluster;next_cluster+=1
   for copy in range(2):w16((1+copy*32)*512+cluster*2,cluster+1 if i+1<count else 0xffff)
   start=(97+cluster-2)*512;disk[start:start+min(512,len(data)-i*512)]=data[i*512:(i+1)*512]
  return first
 def record(name,attr,cluster,size):
  base,_,ext=name.partition('.');return struct.pack('<11sB14xHI',base.upper().encode().ljust(8,b' ')+ext.upper().encode().ljust(3,b' '),attr,cluster,size)
 game=a.game_rom.read_bytes() if a.game_rom else bytes((i*31)&255 for i in range(a.game_bytes))
 assert 0<len(game)<=3*1024*1024
 system=allocate(bytes(512));plug=allocate(bytes(512));gc=allocate(game);pc=allocate(payload)
 disk[65*512:65*512+32]=record('SYSTEM',16,system,0)
 game_record=record('SMOKE.'+extension,32,gc,len(game))
 if len(extension)>3:
  # FatFs resolves a lossy SFN (SMOKE.JPEG) only through its LFN entry.
  sfn=game_record[:11];ck=0
  for byte in sfn:ck=(((ck&1)<<7)+(ck>>1)+byte)&255
  chars=[ord(c) for c in 'Smoke.'+extension]+[0]
  while len(chars)%13:chars.append(0xffff)
  chunks=[chars[i:i+13] for i in range(0,len(chars),13)];lfn=b''
  for index in reversed(range(len(chunks))):
   lfn_entry=bytearray(32);lfn_entry[0]=(index+1)|(64 if index==len(chunks)-1 else 0);lfn_entry[11]=15;lfn_entry[13]=ck
   for slot,pos in enumerate((1,3,5,7,9,14,16,18,20,22,24,28,30)):struct.pack_into('<H',lfn_entry,pos,chunks[index][slot])
   lfn+=bytes(lfn_entry)
  disk[65*512+32:65*512+32+len(lfn)]=lfn
  disk[65*512+32+len(lfn):65*512+64+len(lfn)]=game_record
 else:
  disk[65*512+32:65*512+64]=game_record
 system_sector=(97+system-2)*512;disk[system_sector:system_sector+32]=record('PLUG',16,plug,0)
 plug_sector=(97+plug-2)*512
 if not (a.native_image or a.native_s8gba):disk[plug_sector:plug_sector+32]=record(plugin_key+'.'+suffix,32,pc,len(payload))
 fault_runs=[bool(a.fault_read_sector>=0 or a.fault_read_after>=0)]
 if fault_runs[0] and a.recover:fault_runs.append(False)
 for expect_fault in fault_runs:
  cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM)
  for address,size in [(0x02000000,0x40000),(0x027c0000,0x40000),(0x03000000,0x8000),(0x04000000,0x1000),(0x05000000,0x1000),(0x06000000,0x20000),(0x08000000,0x2000000),(0x01000000,0x1000)]:cpu.mem_map(address,size)
  phoff=struct.unpack_from('<I',elf,28)[0];phsize,n=struct.unpack_from('<HH',elf,42)
  for i in range(n):
   kind,off,address,_,size,_,_,_=struct.unpack_from('<8I',elf,phoff+i*phsize)
   if kind==1 and size:cpu.mem_write(address,elf[off:off+size])
  cpu.mem_write(syms['FatFs'],struct.pack('<I',syms['sdfs']))
  cpu.mem_write(0x098000a0,b'SUPERFW\0');cpu.mem_write(0x098000c8,version+struct.pack('<I',512));cpu.mem_write(0x09a00004,b'DSRT')
  name=('/Smoke.'+extension).encode()+b'\0';cpu.mem_write(0x0203ff00,name)
  cpu.reg_write(UC_ARM_REG_R0,0x0203ff00);cpu.reg_write(UC_ARM_REG_R1,len(game));cpu.reg_write(UC_ARM_REG_R2,syms['pogo_plugin_loader']);cpu.reg_write(UC_ARM_REG_R3,syms['loadpogo_progress']|1)
  if a.native_gbc or a.native_image or a.native_s8gba:
   cpu.mem_write(0x09e00000,assets)
  if a.native_gbc:
   cpu.mem_write(0x0203fe80,struct.pack('<II',0x0203fea0,0));cpu.mem_write(0x0203fea0,b'vfs:GCEM\0')
   cpu.mem_write(syms['use_slowld'],b'\1')
   cpu.reg_write(UC_ARM_REG_R2,0x0203fe80);cpu.reg_write(UC_ARM_REG_R3,syms['loadrom_progress']|1)
  cpu.reg_write(UC_ARM_REG_SP,0x03007f00);cpu.reg_write(UC_ARM_REG_LR,0x01000001)
  state={'launched':False,'minimum':0x03007f00,'phases':set(),'reads':0,'writes':0,'waitcnt':None}
  def stack_sample(uc,address,size,user):
   state['minimum']=min(state['minimum'],uc.reg_read(UC_ARM_REG_SP))
  def code(uc,address,size,user):
   if exact_stack:
    stack_sample(uc,address,size,user)
   if a.native_gbc and address==syms['launch_reset']:
    assert uc.reg_read(UC_ARM_REG_R0)==0,'Native GB/GBC reset policy changed'
    assert state['waitcnt']==0x4000,('WAITCNT at handoff',extension,suffix,state['waitcnt'])
    expected=payload
    assert bytes(uc.mem_read(0x08000000,len(payload)))==expected,'Native core changed beyond its verified Exit/timing adaptation'
    offset=len(payload)
    assert bytes(uc.mem_read(0x08000000+offset,len(game)))==game,'Native game append offset/data differ'
    assert bytes(uc.mem_read(0x08000000+offset+((len(game)+3)&~3),16))==bytes(16),'Native game tail overwrote its boundary'
    if a.output_rom:
     a.output_rom.write_bytes(uc.mem_read(0x08000000,offset+len(game)))
    state['launched']=True;uc.emu_stop();return
   if address==syms['launch_pogo_reset']:
    assert state['waitcnt']==0x4000,('WAITCNT at handoff',extension,suffix,state['waitcnt'])
    mode,size=(uc.reg_read(r) for r in (UC_ARM_REG_R1,UC_ARM_REG_R2));assert mode==(1 if suffix in ('mb','mbz') else 0)
    patched=bytes(uc.mem_read(0x08000000,size)).count(struct.pack('<II',0xe51ff004,0x09a00000))
    if extension in ('pce',):assert patched,'Known plugin Exit hook missing'  # S8GBA (sms/gg) exits via the fallback stub, not a scptch hook
    assert uc.reg_read(UC_ARM_REG_R3)==int(not patched),'Known hooks must preserve the ROM entry; unknown RAM plugins keep the fallback'
    abi=struct.unpack('<4I',uc.mem_read(0x0203fbf8,16));assert abi[0]==len(game) and abi[2:]==(0xfab0babe,2)
    assert uc.mem_read(abi[1],len(game))==game
    if a.native_image:
     written=bytes(uc.mem_read(0x08000000,size))
     if written!=payload:
      diffs=[i for i in range(0,len(payload)-3,4) if written[i:i+4]!=payload[i:i+4]]
      assert len(diffs)==1 and payload[diffs[0]:diffs[0]+4]==struct.pack('<I',0xe3a00014) and written[diffs[0]:diffs[0]+4]==struct.pack('<I',0xe3a00901),'Bundled image payload changed beyond the WAITCNT adaptation'
    state['launched']=True;uc.emu_stop();return
   if address==syms.get('loadrom_progress'):
    state['phases'].add(cpu.mem_read(syms['progress_action'],1)[0])
    assert uc.reg_read(UC_ARM_REG_R0)<=uc.reg_read(UC_ARM_REG_R1)==(len(game) if a.native_gbc else len(payload)+len(game))
    uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR));return
   if address not in (syms['sdcard_read_blocks'],syms['sdcard_write_blocks']):return
   buf,sector,count=(uc.reg_read(r)for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2));assert count and sector+count<=8192
   if address==syms['sdcard_read_blocks']:
    call=state['reads'];state['reads']+=1
    if expect_fault and ((a.fault_read_sector>=0 and sector<=a.fault_read_sector<sector+count) or (a.fault_read_after>=0 and call>=a.fault_read_after)):
     # Persistent card read error: the loader must fail cleanly, not hang or launch garbage.
     state['faulted']=True;uc.reg_write(UC_ARM_REG_R0,1);uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR));return
    uc.mem_write(buf,bytes(disk[sector*512:(sector+count)*512]))
   else:
    state['writes']+=1;disk[sector*512:(sector+count)*512]=uc.mem_read(buf,count*512)
   uc.reg_write(UC_ARM_REG_R0,0);uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
  def bus(uc,access,address,size,value,user):
   assert size==2 and address%2==0,('Cartridge write',hex(address),size)
  def registers(uc,access,address,size,value,user):
   if address==0x04000204:state['waitcnt']=value
  def stack_guard(uc,access,address,size,value,user):
   raise AssertionError(f'Native plugin wrote to the IWRAM stack guard at {address:#010x}')
  stack_base=syms['__IWRAM_END__']
  cpu.hook_add(UC_HOOK_MEM_WRITE,bus,begin=0x08000000,end=0x09ffffff)
  cpu.hook_add(UC_HOOK_MEM_WRITE,registers,begin=0x04000204,end=0x04000205)
  cpu.hook_add(UC_HOOK_MEM_WRITE,stack_guard,begin=stack_base,end=stack_base+127)
  if exact_stack:
   cpu.hook_add(UC_HOOK_CODE,code)
  else:
   cpu.hook_add(UC_HOOK_BLOCK,stack_sample)
   for symbol in ('launch_reset','launch_pogo_reset','loadrom_progress',
                  'sdcard_read_blocks','sdcard_write_blocks'):
    if symbol in syms:
     address=syms[symbol]
     cpu.hook_add(UC_HOOK_CODE,code,begin=address,end=address)
  # Full v2.0 Chis Satoru replays a larger UPKR stream than other players.
  instruction_limit = 2000000 if expect_fault else 200000000 if a.native_gbc else 30000000
  try:cpu.emu_start(entry|1,0x01000000,count=instruction_limit)
  except Exception:
   print(f'{extension}: PC={cpu.reg_read(UC_ARM_REG_PC):08x} LR={cpu.reg_read(UC_ARM_REG_LR):08x} SP={cpu.reg_read(UC_ARM_REG_SP):08x}')
   raise
  if expect_fault:
   assert state.get('faulted'),'Configured read fault was never reached'
   assert not state['launched'],(extension,suffix,'Loader launched despite a persistent card read error')
   print(f'Native {extension}.{suffix} read-fault recovery: no launch, no crash, bounded run ({state["reads"]} reads, {state["writes"]} writes).')
  else:
   assert state['phases']==({0} if a.native_gbc else {0,1}),('Plugin/game progress phases missing',extension,sorted(state['phases']))
   assert state['launched'],(extension,suffix,'Native loader returned',cpu.reg_read(UC_ARM_REG_R0))
   assert state['minimum']>=syms['__IWRAM_END__']+128,'Native plugin stack crossed live globals'
   metric='instruction-level' if exact_stack else 'basic-block sampled'
   if a.recover:print(f'Native {extension}.{suffix} recovered and launched after the injected read fault.')
   print(f'Native {extension}.{suffix} '+('Satoru ' if a.native_gbc else '')+f'loader/FatFs/ABI/cart bus passed ({state["reads"]} reads, {state["writes"]} writes); {metric} stack peak {0x03007f00-state["minimum"]}B.')
