#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
a=s.index('/* DSSMM_HELP_DATA_BEGIN */')
b=s.index('/* DSSMM_HELP_DATA_END */')+len('/* DSSMM_HELP_DATA_END */')
data=s[a:b]
a=s.index('/* DSSMM_HELP_INPUT_BEGIN */')
b=s.index('/* DSSMM_HELP_INPUT_END */')+len('/* DSSMM_HELP_INPUT_END */')
input_fn=s[a:b]
Path(sys.argv[2]).write_text('''#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define FONT_STYLE_DSSMM 1
#define KEY_BUTTUP 64
#define KEY_BUTTDOWN 128
#define MIN(a,b) ((a)<(b)?(a):(b))
static unsigned menu_font=1,frame_count;
static uint8_t launcher_help_topic;
static struct { int16_t from_y,to_y; unsigned start; bool active; } help_motion;
'''+data+'\n'+input_fn+'''
int main(void) {
  assert(launcher_help_topic_total()==6);
  assert(!strcmp(launcher_help_topic_name(HELP_ONLINE_TOPIC),"Online Help"));
  assert(launcher_help_line_total(HELP_ONLINE_TOPIC)==2);
  assert(!strcmp(launcher_help_lines(HELP_ONLINE_TOPIC)[0],"For help visit:"));
  assert(!strcmp(launcher_help_lines(HELP_ONLINE_TOPIC)[1],"github.com/voluptuary/dssmm"));
  for(unsigned t=0;t<launcher_help_topic_total();++t) {
    assert(launcher_help_topic_name(t) && *launcher_help_topic_name(t));
    const char *const *lines=launcher_help_lines(t);
    unsigned n=launcher_help_line_total(t);
    assert(n>=1 && n<=7);
    for(unsigned i=0;i<n;++i) {
      assert(lines[i] && *lines[i]);
      assert(strlen(lines[i])<=36);
    }
  }
  assert(launcher_help_line_y(0)==22 && launcher_help_line_y(1)==36);
  launcher_help_topic=0;frame_count=0;
  launcher_help_move(KEY_BUTTDOWN);
  assert(launcher_help_topic==1 && help_motion.active);
  assert(help_motion.from_y==22 && help_motion.to_y==36 && help_motion.start==0);
  frame_count=4;assert(launcher_help_highlight_y()==29 && help_motion.active);
  frame_count=8;assert(launcher_help_highlight_y()==36 && !help_motion.active);
  launcher_help_move(KEY_BUTTDOWN);assert(launcher_help_topic==2);
  launcher_help_move(KEY_BUTTDOWN);assert(launcher_help_topic==3);
  launcher_help_move(KEY_BUTTDOWN);assert(launcher_help_topic==4);
  launcher_help_move(KEY_BUTTDOWN);assert(launcher_help_topic==HELP_ONLINE_TOPIC);
  launcher_help_move(KEY_BUTTDOWN);assert(launcher_help_topic==HELP_ONLINE_TOPIC);
  launcher_help_move(KEY_BUTTUP);assert(launcher_help_topic==4);
  launcher_help_topic=0;help_motion.active=false;
  launcher_help_move(KEY_BUTTUP);
  assert(launcher_help_topic==0 && !help_motion.active);
  menu_font=0;assert(launcher_help_line_y(0)==24 && launcher_help_line_y(1)==42);
}
''')
PY
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'DSSMM Help topics, bounds, selection motion and native-font layout passed.\n'
