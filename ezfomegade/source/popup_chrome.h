#ifndef DS_STYLE_POPUP_CHROME_H
#define DS_STYLE_POPUP_CHROME_H

static void Launcher_DrawPopupPanel(u32 x, u32 y)
{
    const u16 *image = (const u16*)gImage_MENU;
    /* Built-in popup backgrounds are materialized into the file cache;
       only a custom theme returns a distinct raw image. */
    u32 custom = launcher_custom_theme_mode != 0;
    u32 i;
    vu16 *dst;
    DrawPic((u16*)image, x, y, 168, 110, custom, 0, 1);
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

static void Launcher_DrawPopupButtonHints(void)
{
    Clear(60, 117, 55, 14, gl_color_selectBG_sd, 1);
    Clear(125, 117, 55, 14, gl_color_selectBG_sd, 1);
    DrawHZText12(gl_menu_btn, 0, 60, 118, LAUNCHER_SELECTED_TEXT, 1);
}

#endif
