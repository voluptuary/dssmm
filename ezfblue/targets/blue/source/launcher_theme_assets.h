#ifndef LAUNCHER_THEME_ASSETS_H
#define LAUNCHER_THEME_ASSETS_H


#include "list_background.h"
#include "accent_icons_data.h"
#include "blank/SET_lz.h"
#include "blank/START_lz.h"
#define gImage_icon_chip gImage_icon_chip_BLANK
#include "blank/icon_chip.h"
#undef gImage_icon_chip
#include "dark/SET_lz.h"
#include "dark/START_lz.h"
#define gImage_icon_chip gImage_icon_chip_DARK
#include "dark/icon_chip.h"
#undef gImage_icon_chip

#define LAUNCHER_CUSTOM_THEME_ENABLED 0
#define LAUNCHER_THEME_COUNT 16
#define LAUNCHER_THEME_TABLE_ENTRIES \
    { "Pale Blue", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(10, 14, 17), RGB(10, 14, 17), RGB(10, 14, 17), RGB(10, 14, 17), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Light Blue", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(5, 19, 25), RGB(5, 19, 25), RGB(5, 19, 25), RGB(5, 19, 25), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Blue", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(0, 11, 30), RGB(0, 11, 30), RGB(0, 11, 30), RGB(0, 11, 30), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Dark Blue", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(0, 0, 18), RGB(0, 0, 18), RGB(0, 0, 18), RGB(0, 0, 18), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Green", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(0, 20, 7), RGB(0, 20, 7), RGB(0, 20, 7), RGB(0, 20, 7), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Pale Green", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(9, 24, 15), RGB(9, 24, 15), RGB(9, 24, 15), RGB(9, 24, 15), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Bright Green", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(0, 24, 0), RGB(0, 24, 0), RGB(0, 24, 0), RGB(0, 24, 0), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Lime", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(18, 26, 0), RGB(18, 26, 0), RGB(18, 26, 0), RGB(18, 26, 0), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Yellow", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(26, 24, 0), RGB(26, 24, 0), RGB(26, 24, 0), RGB(26, 24, 0), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Red", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(31, 0, 2), RGB(31, 0, 2), RGB(31, 0, 2), RGB(31, 0, 2), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Orange", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(31, 18, 0), RGB(31, 18, 0), RGB(31, 18, 0), RGB(31, 18, 0), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Brown", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(23, 9, 0), RGB(23, 9, 0), RGB(23, 9, 0), RGB(23, 9, 0), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Pink", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(31, 3, 20), RGB(31, 3, 20), RGB(31, 3, 20), RGB(31, 3, 20), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Pale Pink", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(26, 14, 26), RGB(26, 14, 26), RGB(26, 14, 26), RGB(26, 14, 26), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Magenta", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(26, 0, 29), RGB(26, 0, 29), RGB(26, 0, 29), RGB(26, 0, 29), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }, \
    { "Purple", (const unsigned char *)gImage_SET_BLANK_LZ, (const unsigned char *)gImage_START_BLANK_LZ, 0, 0, 0, 0, (const unsigned short*)gImage_icon_chip_BLANK, RGB(31, 31, 31), RGB(00, 00, 00), RGB(17, 0, 26), RGB(17, 0, 26), RGB(17, 0, 26), RGB(17, 0, 26), RGB(31, 31, 31), LAUNCHER_COLOUR_AUTO, RGB(31, 31, 31), RGB(29, 29, 29), RGB(31, 31, 31), RGB(28, 28, 28), RGB(4, 4, 4), RGB(2, 2, 2), RGB(4, 4, 4), RGB(2, 2, 2) }

#endif
