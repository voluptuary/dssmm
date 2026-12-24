#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;typedef uint16_t u16;
#define NOR_PROGRESS_X 72
#define NOR_PROGRESS_Y 118
#define NOR_PROGRESS_W 96
#define NOR_PROGRESS_H 8
static u32 gl_color_selectBG_sd=0x1234,gl_color_text=0x2345;
static unsigned refreshes,fills;
static u16 last_fill;
static void Launcher_UpdateNORWriteClock(unsigned force){(void)force;refreshes++;}
static void Clear(int x,int y,int w,int h,u32 color,int direct){(void)direct;assert(x==72&&y==118&&w>0&&w<=96&&h==8);assert(color==gl_color_text||color==gl_color_selectBG_sd);if(color==gl_color_text){assert(w<=96);last_fill=(u16)w;}fills++;}
#include "omega-progress.impl.h"
int main(void){
 for(u32 total=1;total<=512;total++){
  u32 last=101;refreshes=fills=0;last_fill=0;
  for(u32 done=0;done<=total;done++){
   u32 before=fills;
   NOR_DrawWriteProgress(done,total,&last);assert(last==done*100/total);
   if(fills!=before && done*96/total>0) assert(last_fill==done*96/total);
   unsigned saved=refreshes;NOR_DrawWriteProgress(done,total,&last);assert(saved==refreshes);
  }
  assert(refreshes==(total<100?total+1:101));assert(fills>=refreshes&&fills<=refreshes*2);
 }
 puts("Omega NOR progress: all 1..512-block spans, redraw cadence and drawing bounds passed.");
}
