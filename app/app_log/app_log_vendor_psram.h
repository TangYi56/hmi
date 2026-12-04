#ifndef APP_LOG_VENDOR_PSRAM_H
#define APP_LOG_VENDOR_PSRAM_H

#include <stddef.h>
#include <stdint.h>

struct app_log_vendor_psram_view
{
    const uint8_t *data;
    size_t used;
    size_t capacity;
    size_t dropped_bytes;
};

/* Call once from a thread, after PSRAM is ready.
 * The caller reserves the buffer and keeps it writable until reboot.
 * Returns 0 on submitting the request, not on confirmation from the SDK.
 * Vendor registration can replace UART logging on a supporting runtime. */
int app_log_vendor_psram_start(void *buffer, size_t capacity);

/* Only the published prefix [data, data + used) is safe to read. It is never
 * overwritten, even if logging continues after taking the view. */
struct app_log_vendor_psram_view app_log_vendor_psram_get_view(void);

#endif
