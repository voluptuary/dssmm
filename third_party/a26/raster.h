#ifndef RASTER_H
#define RASTER_H
void tv_raster(int line);
extern int pf_mask_valid;	/* raster.c: colvect PF bits are current */
extern unsigned int a26_mask_dirty;	/* raster.c: direct TIA mask-state writes */
#endif
