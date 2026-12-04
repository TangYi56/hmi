#ifndef _WATCH_L2_CMD_GOD_MODE_H_
#define _WATCH_L2_CMD_GOD_MODE_H_

#include "watch_l2_cmd_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 0x15 god mode: privileged, phone -> watch only. */
#define WATCH_L2_GOD_MODE_SYSTEM_CONFIG_UPDATE   0x01u

/* Response carries the same key and a 1-byte status value. */
#define WATCH_L2_GOD_MODE_STATUS_OK              0x00u
#define WATCH_L2_GOD_MODE_STATUS_UNSUPPORTED     0x01u
#define WATCH_L2_GOD_MODE_STATUS_NOT_IMPLEMENTED 0x02u

void watch_l2_god_mode_register(void);

#ifdef __cplusplus
}
#endif

#endif /* _WATCH_L2_CMD_GOD_MODE_H_ */
