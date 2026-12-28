#ifndef DS_STYLE_LIST_BACKGROUND_H
#define DS_STYLE_LIST_BACKGROUND_H

#include "carousel_background.h"

/* The built-in list repeats two solid rows. Keep aligned row sources so
   full draws, row-cache fills and clipped repairs can use the same DMA
   copies as ordinary backgrounds without allocating a framebuffer. */
static const u16 launcher_list_light[2][240] __attribute__((aligned(4))) = {
    {[0 ... 239] = RGB(28, 28, 28)},
    {[0 ... 239] = RGB(31, 31, 31)},
};
static const u16 launcher_list_dark[2][240] __attribute__((aligned(4))) = {
    {[0 ... 239] = RGB(3, 3, 3)},
    {[0 ... 239] = RGB(0, 0, 0)},
};

static inline int Launcher_IsStripedListBG(const u16 *bg)
{
    return bg == launcher_list_light[0] || bg == launcher_list_dark[0];
}

static inline const u16 *Launcher_BackgroundRow(const u16 *bg, unsigned y)
{
    if(bg == launcher_list_light[0])
        return launcher_list_light[y & 1];
    if(bg == launcher_list_dark[0])
        return launcher_list_dark[y & 1];
    if(Launcher_IsIndexedCarouselBG(bg))
        return launcher_carousel_rows[((const u8*)bg)[y]];
    return bg + y * 240;
}

#endif
