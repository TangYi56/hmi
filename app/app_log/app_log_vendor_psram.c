/* SPDX-License-Identifier: Apache-2.0 */

#include "app_log_vendor_psram.h"
#include "log_api.h"

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <os_sync.h>

static uint8_t *trace_buffer;
static size_t trace_capacity;
static size_t trace_used;
static size_t trace_dropped;
static bool trace_awake;
static bool trace_writing;

/* The vendor callbacks run on the log path: never call a logging API here. */
static void trace_append(const uint8_t *data, size_t len)
{
    uint32_t key;
    uint8_t *dest;

    if (data == NULL || len == 0)
    {
        return;
    }

    key = os_lock();
    if (!trace_awake || trace_writing || len > trace_capacity - trace_used)
    {
        trace_dropped += len;
        os_unlock(key);
        return;
    }
    trace_writing = true;
    dest = trace_buffer + trace_used;
    os_unlock(key);

    /* Do not keep interrupts locked while writing external RAM. */
    memcpy(dest, data, len);

    key = os_lock();
    trace_used += len;
    trace_writing = false;
    os_unlock(key);
}

static void trace_set_awake(bool awake)
{
    uint32_t key = os_lock();

    trace_awake = awake;
    os_unlock(key);
}

static void trace_init(void)
{
    trace_set_awake(true);
}

static void trace_deinit(void)
{
    trace_set_awake(false);
}

static void trace_direct_send(uint8_t *data, uint32_t len)
{
    trace_append(data, len);
}

static void trace_async_send(uint8_t *data, uint16_t len, LOG_VENDOR_TX_DONE_CB done)
{
    trace_append(data, len);

    /* Copying to PSRAM is the whole transfer, so the borrowed buffer is free
     * by the time this returns. */
    if (done != NULL)
    {
        done();
    }
}

static T_LOG_VENDOR_CB_FUNC trace_callbacks = {
    .vendor_log_init_func = trace_init,
    .vendor_log_deinit_func = trace_deinit,
    .direct_send_func = trace_direct_send,
    .async_send_func = trace_async_send,
};

int app_log_vendor_psram_start(void *buffer, size_t capacity)
{
    uint32_t key;

    if (buffer == NULL || capacity == 0)
    {
        return -EINVAL;
    }

    key = os_lock();
    if (trace_buffer != NULL)
    {
        os_unlock(key);
        return -EALREADY;
    }
    os_unlock(key);

    key = os_lock();
    trace_buffer = buffer;
    trace_capacity = capacity;
    trace_awake = true;
    os_unlock(key);

    log_enable_vendor(&trace_callbacks);
    return 0;
}

struct app_log_vendor_psram_view app_log_vendor_psram_get_view(void)
{
    uint32_t key = os_lock();
    struct app_log_vendor_psram_view view = {
        .data = trace_buffer,
        .used = trace_used,
        .capacity = trace_capacity,
        .dropped_bytes = trace_dropped,
    };

    os_unlock(key);
    return view;
}
