#pragma once
/* LVGL for the lab simulator: the kits' RGB565 software renderer and fonts, no OS. */
#define LV_CONF_H
#define LV_COLOR_DEPTH 16
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
#ifndef LV_MEM_SIZE /* a project may cap the pool at its board's size (sim.cmake) */
#define LV_MEM_SIZE (256 * 1024)
#endif
#define LV_USE_OS LV_OS_NONE
#define LV_USE_SNAPSHOT 1
#define LV_USE_QRCODE 1
#define LV_USE_LOG 0
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_SUPPORT_RGB565 1
#define LV_USE_SYSMON 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
