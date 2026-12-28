/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "compiler.h"
#include "dssmm_background.h"
#include "dssmm_background_data.h"
#ifdef __GBA__
#include "gbahw.h"
#endif
#ifdef DSSMM_EXTERNAL_BACKGROUNDS
#include "dssmm_background_offsets.h"
extern void *font_base_addr;
#endif
#ifndef DSSMM_BG_DMA_THRESHOLD
#define DSSMM_BG_DMA_THRESHOLD 32
#endif
void dssmm_background_palette(volatile uint16_t *palette,bool dark) {
  const uint16_t *source=dark?dssmm_dark_palette:dssmm_light_palette;
  for(unsigned i=0;i<16;++i)palette[i]=source[i];
}
/* Native DE SD_LIST is alternating solid scanlines; no extra framebuffer.
 * Coordinates must be even in Mode4. Keep all VRAM stores halfword-wide. */
void dssmm_background_clear(volatile uint8_t *frame,bool dark,unsigned x,unsigned y,unsigned width,unsigned height) {
  if(x>=240 || y>=160 || (x&1) || (width&1))return;
  if(width>240-x)width=240-x;
  if(height>160-y)height=160-y;
  const uint16_t *palette=dark?dssmm_dark_palette:dssmm_light_palette;
  unsigned a=0,b=0;
  /* Exact SD_LIST values: light28/31; dark3/0. */
  for(unsigned i=0;i<16;++i) {
    if(palette[i]==(dark?0x0c63:0x739c))a=i;
    if(palette[i]==(dark?0x0000:0x7fff))b=i;
  }
  for(unsigned row=y;row<y+height;++row) {
    unsigned color=(row&1)?b:a;
    volatile uint16_t *dest=(volatile uint16_t *)(frame+row*240+x);
    for(unsigned col=0;col<width/2;++col)dest[col]=color|(color<<8);
  }
}
static NOINLINE void draw_horizontal_caption(volatile uint8_t *frame,bool dark) {
  const uint8_t *colors=dssmm_caption_colors[dark];
  unsigned edge=colors[0], gap=colors[1], left=colors[2], right=colors[3], stripe=colors[4];
  /* The panel occupies x=39..200. Preserve x=38 and x=201 in the
     first and last Mode 4 halfwords. */
  for(unsigned y=112;y<=157;++y) {
    volatile uint16_t *row=(volatile uint16_t*)(frame+y*240+38);
    row[0]=(row[0]&0xff)|(edge<<8);
    row[81]=(row[81]&0xff00)|edge;
    unsigned fill, first, last;
    if(y==112 || y==157)
      fill=first=last=edge|(edge<<8);
    else if(y==113 || y==156)
      fill=first=last=gap|(gap<<8);
    else {
      fill=(y==114 || y==155)?right:(y&1)?gap:stripe;
      fill|=fill<<8;
      first=gap|(left<<8);
      last=right|(gap<<8);
    }
    row[1]=first;
#ifdef __GBA__
    dma_memset16(row+2,fill,78);
#else
    for(unsigned i=2;i<80;++i)row[i]=fill;
#endif
    row[80]=last;
  }
}

IWRAM_CODE NOINLINE void dssmm_background_draw(volatile uint8_t *frame,bool dark,unsigned kind) {
  static const uint8_t stream_indices[]={4,0,1,3,2,3};
  if(kind>DSSMM_BG_GRID){dssmm_background_clear(frame,dark,0,0,240,160);return;}
  unsigned stream_index=stream_indices[kind];
#ifdef DSSMM_EXTERNAL_BACKGROUNDS
#ifdef FONTS_EXT
  const unsigned base=DSSMM_BG_BASE_EXTENDED;
#else
  const unsigned base=DSSMM_BG_BASE_STANDARD;
#endif
  const uint8_t *asset=(const uint8_t *)font_base_addr+base;
  if(*(const uint32_t *)asset!=DSSMM_BG_MAGIC) {
    dssmm_background_clear(frame,dark,0,0,240,160);return;
  }
  const uint16_t *source=(const uint16_t *)(asset+dssmm_stream_offsets[dark][stream_index]);
  unsigned words=dssmm_stream_lengths[dark][stream_index];
#else
  static const uint16_t * const streams[2][5]={
    {dssmm_light_start,dssmm_light_settings,dssmm_light_vertical,dssmm_light_grid,dssmm_light_list},
    {dssmm_dark_start,dssmm_dark_settings,dssmm_dark_vertical,dssmm_dark_grid,dssmm_dark_list}
  };
  static const unsigned lengths[2][5]={
    {sizeof(dssmm_light_start)/2,sizeof(dssmm_light_settings)/2,sizeof(dssmm_light_vertical)/2,sizeof(dssmm_light_grid)/2,sizeof(dssmm_light_list)/2},
    {sizeof(dssmm_dark_start)/2,sizeof(dssmm_dark_settings)/2,sizeof(dssmm_dark_vertical)/2,sizeof(dssmm_dark_grid)/2,sizeof(dssmm_dark_list)/2}
  };
  const uint16_t *source=streams[dark][stream_index];
  unsigned words=lengths[dark][stream_index];
#endif
  volatile uint16_t *out=(volatile uint16_t *)frame;
  unsigned pos=0;
  while(pos<19200) {
    if(!words--){dssmm_background_clear(frame,dark,0,0,240,160);return;}
    unsigned token=*source++,length=(token>>8)+1;
    uint16_t value=(token&15)|((token&240)<<4);
    if(length>19200-pos){dssmm_background_clear(frame,dark,0,0,240,160);return;}
#ifdef __GBA__
    if(length>=DSSMM_BG_DMA_THRESHOLD)dma_memset16(out+pos,value,length);
    else
#endif
      for(unsigned i=0;i<length;++i)out[pos+i]=value;
    pos+=length;
  }
  if(kind==DSSMM_BG_HORIZONTAL)draw_horizontal_caption(frame,dark);
}

const uint8_t *dssmm_icon_pixels(unsigned expected_size) {
#ifdef DSSMM_EXTERNAL_BACKGROUNDS
#ifdef FONTS_EXT
  const unsigned base=DSSMM_BG_BASE_EXTENDED;
#else
  const unsigned base=DSSMM_BG_BASE_STANDARD;
#endif
  const uint8_t *asset=(const uint8_t*)font_base_addr+base;
  const uint32_t *icons=(const uint32_t*)(asset+DSSMM_ICON_OFFSET);
  if(*(const uint32_t*)asset==DSSMM_BG_MAGIC && icons[0]==0x314e4349 &&
      icons[1]==DSSMM_ICON_BYTES && icons[1]==expected_size)
    return (const uint8_t*)(icons+2);
#else
  (void)expected_size;
#endif
  return 0;
}
