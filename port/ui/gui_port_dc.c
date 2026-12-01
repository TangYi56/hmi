/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation
 *
 * SPDX-License-Identifier: LicenseRef-Realtek-5-Clause
 */

#include "guidef.h"
#include "gui_port.h"
#include "gui_api.h"
#include "string.h"
#include "platform_utils.h"
#include "rtk_display.h"
#include "board_display.h"
#include "address_map.h"

static rtk_display_t *display;
static uint8_t *full_fb_a;
static uint8_t *full_fb_b;
static uint32_t full_pixels;
static uint32_t full_bytes;

/* NAVI reserves the first 512 KiB of SPIC1. Keep the two LCD buffers above it. */
#define DASHBOARD_LCD_FB_OFFSET 0x100000U

static struct gui_dispdev dc;

static void port_gui_lcd_update_full(struct gui_dispdev *dc)
{
    if (dc == NULL || dc->frame_buf == NULL || display == NULL)
    {
        return;
    }

    (void)rtk_display_submit(display, dc->frame_buf, full_pixels,
                             RTK_DISPLAY_WAIT_FOREVER);
    (void)rtk_display_wait_complete(display, RTK_DISPLAY_WAIT_FOREVER);
}

static void gui_dc_lcd_power_on(void)
{
    if (display != NULL)
    {
        (void)rtk_display_power_on(display);
    }
}

static void gui_dc_lcd_power_off(void)
{
    if (display != NULL)
    {
        (void)rtk_display_power_off(display);
    }
}

void gui_port_dc_init(void)
{
    if (display != NULL)
    {
        rtk_display_delete(display);
        display = NULL;
    }

    if (board_display_new(&display) != 0 ||
        rtk_display_init(display) != 0)
    {
        gui_log("LCD display init failed");
        if (display != NULL)
        {
            rtk_display_delete(display);
            display = NULL;
        }
        return;
    }

    uint32_t width = rtk_display_get_width(display);
    uint32_t height = rtk_display_get_height(display);
    uint32_t bits = rtk_display_get_pixel_bits(display);
    uint32_t frame_bytes = width * height * (bits / 8U);

    if (width == 0 || height == 0 ||
        frame_bytes * 2U + DASHBOARD_LCD_FB_OFFSET >
        CONFIG_REALTEK_LCD_FULL_FB_SIZE)
    {
        gui_log("LCD %ux%u %ubit framebuffer does not fit: %u bytes",
                width, height, bits, frame_bytes);
        rtk_display_delete(display);
        display = NULL;
        return;
    }

    full_bytes = frame_bytes;
    full_pixels = width * height;
    full_fb_a = (uint8_t *)(SPIC1_MEM_BASE + DASHBOARD_LCD_FB_OFFSET);
    full_fb_b = full_fb_a + frame_bytes;

    dc.type = DC_DOUBLE;
    dc.section_count = 0;
    dc.frame_buf = NULL;
    dc.fb_width = width;
    dc.fb_height = height;
    dc.disp_buf_1 = full_fb_a;
    dc.disp_buf_2 = full_fb_b;
    dc.bit_depth = bits;
    dc.screen_width = width;
    dc.screen_height = height;

    dc.lcd_update = port_gui_lcd_update_full;
    dc.lcd_power_off = gui_dc_lcd_power_off;
    dc.lcd_power_on = gui_dc_lcd_power_on;
    dc.reset_lcd_timer = NULL;
    dc.get_lcd_us = NULL;
    dc.lcd_te_wait = NULL;

    gui_dc_info_register(&dc);
    gui_log("gui_port_dc DC_DOUBLE %s %ux%u %ubit, fb=%u bytes, offset=0x%x",
            rtk_display_get_type(display) == RTK_DISPLAY_TYPE_RGB ? "RGB" : "QSPI",
            width, height, bits, full_bytes, DASHBOARD_LCD_FB_OFFSET);
}
