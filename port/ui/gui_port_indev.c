/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation
 *
 * SPDX-License-Identifier: LicenseRef-Realtek-5-Clause
 */

#include "guidef.h"
#include "gui_port.h"
#include "os_sched.h"
#include "os_sync.h"
#include "wdg.h"
#include "kb_algo.h"
#include "wheel_algo.h"
#include "tp_algo.h"
#include "gui_api.h"
#include "trace.h"
#include "rtk_touch.h"
#include "app_key_button.h"

static gui_touch_port_data_t raw_data = {0};

static gui_wheel_port_data_t wheel_port_data = {0};

bool home_state = false;
bool back_state = false;
bool menu_state = false;
bool power_state = false;
uint32_t home_timestamp_ms_press = 0;
uint32_t home_timestamp_ms_release = 0;
uint32_t home_timestamp_ms_pressing = 0;
uint32_t back_timestamp_ms_press = 0;
uint32_t back_timestamp_ms_release = 0;
uint32_t back_timestamp_ms_pressing = 0;
uint32_t menu_timestamp_ms_press = 0;
uint32_t menu_timestamp_ms_release = 0;
uint32_t menu_timestamp_ms_pressing = 0;
uint32_t power_timestamp_ms_press = 0;
uint32_t power_timestamp_ms_release = 0;
uint32_t power_timestamp_ms_pressing = 0;

gui_touch_port_data_t *port_touchpad_get_data()
{
    rtk_touch_data_t data = rtk_touch_get_data();

    raw_data.x_coordinate_start = data.x_start;
    raw_data.y_coordinate_start = data.y_start;
    raw_data.timestamp_ms_start = data.timestamp_ms_start;
    raw_data.x_coordinate = data.x;
    raw_data.y_coordinate = data.y;
    raw_data.timestamp_ms = data.timestamp_ms_pressing;
    raw_data.width = 0;
    raw_data.event = data.is_press ? GUI_TOUCH_EVENT_DOWN : GUI_TOUCH_EVENT_UP;
    return &raw_data;
}

void port_button_set_indicate(void (*callback)(void))
{
    (void)callback;
}

gui_wheel_port_data_t *port_wheel_get_data(void)
{
    return &wheel_port_data;
}

static struct gui_indev indev =
{
    .tp_get_data = port_touchpad_get_data,
    .wheel_get_port_data = port_wheel_get_data,

    .touch_timeout_ms = 30,
    .long_button_time_ms = 800,
    .short_button_time_ms = 300,
    .quick_slide_time_ms = 50,

    .kb_long_button_time_ms = 2000,
    .kb_short_button_time_ms = 60,

};

extern void gui_indev_info_register(struct gui_indev *info);
void gui_port_indev_init(void)
{
    int touch_ret = rtk_touch_init();
    if (touch_ret != 0)
    {
        gui_log("Touch init unavailable/failed: %d (released fallback)", touch_ret);
    }
    uint32_t timeout_ms = rtk_touch_get_timeout_ms();
    indev.touch_timeout_ms = timeout_ms != 0U ? timeout_ms : 30U;
    gui_indev_info_register(&indev);

    gui_kb_create("Home", &home_state,
                  &home_timestamp_ms_press,
                  &home_timestamp_ms_release);
    gui_kb_create("Back", &back_state,
                  &back_timestamp_ms_press,
                  &back_timestamp_ms_release);
    gui_kb_create("Menu", &menu_state,
                  &menu_timestamp_ms_press,
                  &menu_timestamp_ms_release);
    gui_kb_create("Power", &power_state,
                  &power_timestamp_ms_press,
                  &power_timestamp_ms_release);

    app_key_button_init();
}
