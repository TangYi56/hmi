/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation
 *
 * SPDX-License-Identifier: LicenseRef-Realtek-5-Clause
 */

#ifndef _APP_BLE_CTRL_H_
#define _APP_BLE_CTRL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "app_msg.h"

void app_ble_ctrl_init(void);

void app_ble_ctrl_handle_gap_msg(T_IO_MSG *p_gap_msg);

#ifdef __cplusplus
}
#endif

#endif /* _APP_BLE_CTRL_H_ */
