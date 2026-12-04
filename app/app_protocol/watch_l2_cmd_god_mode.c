#include "watch_l2_cmd_god_mode.h"
#include "watch_l2.h"
#include "honey_protocol.h"
#include "honey_protocol_log.h"

#include <stdbool.h>

static bool send_status(uint8_t key, uint8_t status)
{
    const uint8_t rsp[] =
    {
        WATCH_L2_CMD_GOD_MODE,
        0x00u,
        key,
        0x00u, 0x01u,
        status,
    };
    return honey_protocol_send_with_ack(rsp, sizeof(rsp));
}

static void on_cmd_god_mode(uint8_t version, const watch_l2_kv_t *kvs, uint8_t n)
{
    (void)version;

    for (uint8_t i = 0; i < n; i++)
    {
        switch (kvs[i].key)
        {
        case WATCH_L2_GOD_MODE_SYSTEM_CONFIG_UPDATE:
            /* The value layout for the system-config image is still being
             * specified. Answer with a defined status so the phone never
             * waits for a response that will not come; the real write path
             * replaces this branch once the format is frozen. */
            HONEY_PROTOCOL_LOG("L2 GOD_MODE: system config update not implemented (len=%u)",
                               (unsigned)kvs[i].val_len);
            (void)send_status(kvs[i].key,
                              WATCH_L2_GOD_MODE_STATUS_NOT_IMPLEMENTED);
            break;
        default:
            HONEY_PROTOCOL_LOG("L2 GOD_MODE: unsupported key=0x%02x",
                               kvs[i].key);
            (void)send_status(kvs[i].key, WATCH_L2_GOD_MODE_STATUS_UNSUPPORTED);
            break;
        }
    }
}

void watch_l2_god_mode_register(void)
{
    watch_l2_register(WATCH_L2_CMD_GOD_MODE, on_cmd_god_mode);
}
