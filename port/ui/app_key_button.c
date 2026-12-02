/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation
 *
 * SPDX-License-Identifier: LicenseRef-Realtek-5-Clause
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include "pin_def.h"
#include "os_timer.h"
#include "os_sched.h"
#include "trace.h"
#include "app_key_button.h"
#include "mfb_api.h"

#define APP_KEY_LOG(...)   DBG_DIRECT(__VA_ARGS__)

/* Measured board wiring: key1 -> ADC_5, key2 -> ADC_6, key3 -> ADC_7. */
#define POWER_KEY           ADC_6
#define MENU_KEY            ADC_7
#define HOME_KEY            ADC_5

#define APP_KEY_DEBOUNCE_TIME_MS    20
#define APP_KEY_TIMER_MFB_DEBOUNCE  1

extern bool     power_state;
extern uint32_t power_timestamp_ms_press;
extern uint32_t power_timestamp_ms_release;
extern bool     home_state;
extern uint32_t home_timestamp_ms_press;
extern uint32_t home_timestamp_ms_release;
extern bool     back_state;
extern uint32_t back_timestamp_ms_press;
extern uint32_t back_timestamp_ms_release;
extern bool     menu_state;
extern uint32_t menu_timestamp_ms_press;
extern uint32_t menu_timestamp_ms_release;

typedef struct
{
    uint8_t    pin;
    bool      *out_state;
    uint32_t  *out_press;
    uint32_t  *out_release;
} app_key_button_t;

enum
{
    APP_KEY_POWER = 0,
    APP_KEY_HOME,
    APP_KEY_MENU,
    APP_KEY_BACK,
    APP_KEY_NUM,
};

static app_key_button_t s_keys[APP_KEY_NUM];

typedef struct
{
    const struct device *port;
    gpio_pin_t           pin;
    uint8_t              pad;
    uint32_t             last_ms;
} app_key_gpio_t;

static const struct device *app_key_port = DEVICE_DT_GET(DT_NODELABEL(gpiob));

static app_key_gpio_t s_key_gpio[] =
{
    { .port = NULL, .pin = 23, .pad = POWER_KEY },
    { .port = NULL, .pin = 22, .pad = HOME_KEY  },
    { .port = NULL, .pin = 24, .pad = MENU_KEY  },
};

static struct gpio_callback s_key_gpio_cb;

static app_key_button_t *app_key_lookup(uint8_t pin)
{
    for (uint32_t i = 0; i < APP_KEY_NUM; i++)
    {
        if (s_keys[i].out_state != NULL && s_keys[i].pin == pin)
        {
            return &s_keys[i];
        }
    }

    return NULL;
}

static void app_key_isr(uint8_t pin, int level)
{
    app_key_button_t *key = app_key_lookup(pin);
    bool              pressed = (level == 0);

    if (key == NULL || pressed == *(key->out_state))
    {
        return;
    }

    if (pressed)
    {
        *(key->out_press) = (uint32_t)os_sys_time_get();
    }
    else
    {
        *(key->out_release) = (uint32_t)os_sys_time_get();
    }
    *(key->out_state) = pressed;

    APP_KEY_LOG("[KEY] pin %d %s\n", pin, pressed ? "pressed" : "released");
}

static void app_key_gpio_cb(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(cb);

    uint32_t now = (uint32_t)os_sys_time_get();

    for (uint32_t i = 0; i < ARRAY_SIZE(s_key_gpio); i++)
    {
        app_key_gpio_t *key = &s_key_gpio[i];

        if ((pins & BIT(key->pin)) == 0U)
        {
            continue;
        }

        int  level = gpio_pin_get_raw(port, key->pin);
        bool pressed = (level == 0);

        /* Re-arm the opposite edge, CONFIG_RTL87X3G_GPIO_SUPPORT_BOTH_EDGE is off. */
        (void)gpio_pin_interrupt_configure(port, key->pin,
                                           pressed ? GPIO_INT_EDGE_RISING
                                           : GPIO_INT_EDGE_FALLING);

        if ((now - key->last_ms) < APP_KEY_DEBOUNCE_TIME_MS)
        {
            continue;
        }
        key->last_ms = now;

        app_key_isr(key->pad, level);
    }
}

static bool  s_mfb_raw_pressed;
static bool  s_mfb_pressed;
static void *s_mfb_debounce_timer;

static void app_key_mfb_isr(void)
{
    mfb_irq_disable();

    s_mfb_raw_pressed = !mfb_get_level();
    os_timer_start(&s_mfb_debounce_timer);
}

static void app_key_mfb_debounce(void *timer)
{
    bool     pressed;
    uint32_t now;

    (void)timer;

    pressed = !mfb_get_level();

    if (pressed != s_mfb_raw_pressed)
    {
        mfb_irq_enable();
        return;
    }

    if (pressed != s_mfb_pressed)
    {
        s_mfb_pressed = pressed;
        *(s_keys[APP_KEY_BACK].out_state) = pressed;
        now = (uint32_t)os_sys_time_get();
        if (pressed)
        {
            *(s_keys[APP_KEY_BACK].out_press) = now;
        }
        else
        {
            *(s_keys[APP_KEY_BACK].out_release) = now;
        }
        APP_KEY_LOG("[KEY] mfb %s\n", pressed ? "pressed" : "released");
    }
    mfb_irq_enable();
}

void app_key_mfb_init(void)
{
    s_mfb_pressed = !mfb_get_level();

    os_timer_create(&s_mfb_debounce_timer, "mfb_deb", APP_KEY_TIMER_MFB_DEBOUNCE,
                    APP_KEY_DEBOUNCE_TIME_MS, false, app_key_mfb_debounce);

    mfb_init(app_key_mfb_isr);
}

void app_key_button_init(void)
{
    s_keys[APP_KEY_POWER].pin           = POWER_KEY;
    s_keys[APP_KEY_POWER].out_state     = &power_state;
    s_keys[APP_KEY_POWER].out_press     = &power_timestamp_ms_press;
    s_keys[APP_KEY_POWER].out_release   = &power_timestamp_ms_release;

    s_keys[APP_KEY_HOME].pin            = HOME_KEY;
    s_keys[APP_KEY_HOME].out_state      = &home_state;
    s_keys[APP_KEY_HOME].out_press      = &home_timestamp_ms_press;
    s_keys[APP_KEY_HOME].out_release    = &home_timestamp_ms_release;

    s_keys[APP_KEY_MENU].pin            = MENU_KEY;
    s_keys[APP_KEY_MENU].out_state      = &menu_state;
    s_keys[APP_KEY_MENU].out_press      = &menu_timestamp_ms_press;
    s_keys[APP_KEY_MENU].out_release    = &menu_timestamp_ms_release;

    s_keys[APP_KEY_BACK].out_state      = &back_state;
    s_keys[APP_KEY_BACK].out_press      = &back_timestamp_ms_press;
    s_keys[APP_KEY_BACK].out_release    = &back_timestamp_ms_release;

    if (!device_is_ready(app_key_port))
    {
        APP_KEY_LOG("[KEY] gpio port not ready\n");
        return;
    }

    uint32_t mask = 0;

    for (uint32_t i = 0; i < ARRAY_SIZE(s_key_gpio); i++)
    {
        app_key_gpio_t *key = &s_key_gpio[i];

        key->port = app_key_port;
        key->last_ms = 0;

        (void)gpio_pin_configure(key->port, key->pin, GPIO_INPUT | GPIO_PULL_UP);
        mask |= BIT(key->pin);
    }

    gpio_init_callback(&s_key_gpio_cb, app_key_gpio_cb, mask);
    int ret = gpio_add_callback(app_key_port, &s_key_gpio_cb);
    if (ret != 0)
    {
        APP_KEY_LOG("[KEY] add_callback failed %d\n", ret);
    }

    for (uint32_t i = 0; i < ARRAY_SIZE(s_key_gpio); i++)
    {
        int ret2 = gpio_pin_interrupt_configure(app_key_port, s_key_gpio[i].pin,
                                                GPIO_INT_EDGE_FALLING);
        if (ret2 != 0)
        {
            APP_KEY_LOG("[KEY] pin %d irq config failed %d\n", s_key_gpio[i].pin, ret2);
        }
    }

    app_key_mfb_init();

    APP_KEY_LOG("[KEY] init: Home=ADC_5 Power=ADC_6 Menu=ADC_7 Back=MFB (home=%d power=%d menu=%d mfb=%d)\n",
                gpio_pin_get_raw(app_key_port, 22),
                gpio_pin_get_raw(app_key_port, 23),
                gpio_pin_get_raw(app_key_port, 24),
                mfb_get_level());
}
