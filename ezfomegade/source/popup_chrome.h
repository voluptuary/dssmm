#ifndef DS_STYLE_POPUP_CHROME_H
#define DS_STYLE_POPUP_CHROME_H

static void Launcher_DrawPopupPanel(u32 x, u32 y)
{
    const u16 *image = (const u16*)gImage_MENU;
    /* Built-in popup backgrounds are materialized into the file cache;
       only a custom theme returns a distinct raw image. */
    u32 custom = launcher_custom_theme_mode != 0;
    DrawPic((u16*)image, x, y, 168, 110, custom, 0, 1);
}

/* Modal wait panels extend the frame by one pixel so a row drawn just
   outside the panel cannot peek past its top-left corner. */
static void Launcher_DrawPopupPanelFramed(u32 x, u32 y)
{
    const u16 *image = (const u16*)gImage_MENU;
    Clear(x - 1, y - 1, 170, 112, image[0], 1);
    Launcher_DrawPopupPanel(x, y);
}

static void Launcher_DrawPopupButtonHints(void)
{
    Clear(60, 117, 55, 14, gl_color_selectBG_sd, 1);
    Clear(125, 117, 55, 14, gl_color_selectBG_sd, 1);
    DrawHZText12(gl_menu_btn, 0, 60, 118, LAUNCHER_SELECTED_TEXT, 1);
}

#endif
