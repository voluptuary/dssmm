#ifndef DS_STYLE_CAROUSEL_BACKGROUND_H
#define DS_STYLE_CAROUSEL_BACKGROUND_H

#include "carousel_rows_data.h"

enum {
    LAUNCHER_HORIZONTAL_LIGHT,
    LAUNCHER_HORIZONTAL_DARK,
    LAUNCHER_VERTICAL_LIGHT,
    LAUNCHER_VERTICAL_DARK,
    LAUNCHER_NOR_GRID,
};

static inline const unsigned char *Launcher_CarouselBackground(unsigned kind)
{
    return launcher_carousel_row_ids[kind];
}

/* A built-in carousel background is identified by its row map rather than a
   full raster. Only the shared background copy/sampling paths dereference it. */
static inline int Launcher_IsIndexedCarouselBG(const u16 *bg)
{
    unsigned long address = (unsigned long)bg;
    unsigned long start = (unsigned long)launcher_carousel_row_ids;
    return address - start < sizeof(launcher_carousel_row_ids);
}

#endif
