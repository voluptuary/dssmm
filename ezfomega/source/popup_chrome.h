#ifndef DS_STYLE_POPUP_CHROME_H
#define DS_STYLE_POPUP_CHROME_H

#if LAUNCHER_CUSTOM_THEME_ENABLED
static void Launcher_DrawCustomPopupPanel(u32 x, u32 y)
{
    const u16 *image = (const u16*)gImage_MENU_CUSTOM_THEME;
    u32 i;
    vu16 *dst;
    DrawPic((u16*)image, x, y, 168, 110, 1, 0, 1);
    /* Repaint the one-pixel frame opaquely. DrawPic may colour-key the frame
       (zero is transparent in custom mode), which lets the list behind it
       show through and makes the top-left edge look thicker. */
    dst = (vu16*)VideoBuffer + y * 240 + x;
    for(i = 0; i < 168; i++)
    {
        dst[i] = image[i];
        dst[109 * 240 + i] = image[109 * 168 + i];
    }
    for(i = 0; i < 110; i++)
    {
        dst[i * 240] = image[i * 168];
        dst[i * 240 + 167] = image[i * 168 + 167];
    }
}
#endif

static void Launcher_DrawPopupRect(u32 x, u32 y, u32 w, u32 h, u16 colour)
{
    vu16 *top;
    vu16 *bottom;
    u32 col;
    u32 row;

    if(w < 2 || h < 2)
        return;
    top = (vu16*)VideoBuffer + y * 240 + x;
    bottom = (vu16*)VideoBuffer + (y + h - 1) * 240 + x;
    for(col = 0; col < w; col++)
    {
        top[col] = colour;
        bottom[col] = colour;
    }
    for(row = 1; row + 1 < h; row++)
    {
        vu16 *line = (vu16*)VideoBuffer + (y + row) * 240 + x;
        line[0] = colour;
        line[w - 1] = colour;
    }
}

static void Launcher_DrawPopupContentBand(u32 x, u32 y, u32 rel_y,
    u32 clip_x, u32 clip_w, u32 h)
{
    u32 row;
    u32 col;

    if(!clip_w || clip_x >= 168 || clip_w > 168 - clip_x ||
        rel_y >= 110 || h > 110 - rel_y)
        return;

#if LAUNCHER_CUSTOM_THEME_ENABLED
    if(launcher_custom_theme_mode)
    {
        const u16 *image = (const u16*)gImage_MENU_CUSTOM_THEME;
        Launcher_DrawPicClipStride(image + rel_y * 168 + clip_x, 168,
            x + clip_x, y + rel_y, clip_w, h);
        return;
    }
#endif

    for(row = rel_y; row < rel_y + h; row++)
    {
        vu16 *dst = (vu16*)VideoBuffer + (y + row) * 240 + x + clip_x;
        u16 fill = (row & 1) ? gl_color_body_fill : gl_color_body_stripe;
        for(col = 0; col < clip_w; col++)
            dst[col] = fill;
    }
}

/* Restore only pixels inside the inner frame; row redraws must preserve all
   four frame strokes and the one-pixel gap around them. */
static void Launcher_RestoreNorPopupPanelRows(u32 rel_y, u32 h)
{
    Launcher_DrawPopupContentBand(36, 25, rel_y, 3, 162, h);
}

/* Restore the same stripe phase as the initial panel draw. */
static void Launcher_RestorePopupMenuRow(u32 row_y, u32 h)
{
    if(row_y < 25)
        return;
    Launcher_DrawPopupContentBand(36, 25, row_y - 25, 6, 156, h);
}

static void Launcher_DrawPopupGap(u32 x, u32 y)
{
    vu16 *top = (vu16*)VideoBuffer + (y + 1) * 240 + x;
    vu16 *bottom = (vu16*)VideoBuffer + (y + 108) * 240 + x;
    u32 col;
    u32 row;

    for(col = 1; col < 167; col++)
    {
        top[col] = gl_color_body_fill;
        bottom[col] = gl_color_body_fill;
    }
    for(row = 2; row < 108; row++)
    {
        vu16 *line = (vu16*)VideoBuffer + (y + row) * 240 + x;
        line[1] = gl_color_body_fill;
        line[166] = gl_color_body_fill;
    }
}

static void Launcher_DrawPopupPanel(u32 x, u32 y)
{
#if LAUNCHER_CUSTOM_THEME_ENABLED
    if(launcher_custom_theme_mode)
    {
        Launcher_DrawCustomPopupPanel(x, y);
        return;
    }
#endif
    /* Two thin black frames, a one-pixel gap, and one-pixel stripes. */
    Launcher_DrawPopupContentBand(x, y, 0, 0, 168, 110);
    Launcher_DrawPopupGap(x, y);
    Launcher_DrawPopupRect(x, y, 168, 110, RGB(0, 0, 0));
    Launcher_DrawPopupRect(x + 2, y + 2, 164, 106, RGB(0, 0, 0));
}

static void Launcher_DrawPopupButtonHintsAt(u32 y)
{
    Clear(60, y, 55, 14, gl_color_selectBG_sd, 1);
    Clear(125, y, 55, 14, gl_color_selectBG_sd, 1);
    DrawHZText12(gl_menu_btn, 0, 60, y + 1, LAUNCHER_SELECTED_TEXT, 1);
}

static void Launcher_DrawPopupButtonHints(void)
{
    Launcher_DrawPopupButtonHintsAt(117);
}

/* NOR management uses the same fine frame as the horizontal filename box.
   Place its A/B hints higher to leave visible padding at the panel bottom. */
static void Launcher_DrawNorPopupButtonHints(void)
{
    Launcher_DrawPopupButtonHintsAt(114);
}

#endif
