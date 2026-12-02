/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation
 *
 * SPDX-License-Identifier: LicenseRef-Realtek-5-Clause
 */

#include <string.h>
#include "app_ble_ctrl.h"
#include "trace.h"
#include "gap_msg.h"
#include "gap_conn_le.h"
#include "hmi_ctrl_service.h"
#include "navi_projection_service.h"
#include "hmi_bt_log.h"

#define HMI_CONN_HANDLE_INVALID     0xFFFF

static uint16_t hmi_conn_handle = HMI_CONN_HANDLE_INVALID;
static bool     hmi_event_cccd_enabled = false;

static void hmi_l1_carrier_tx(const uint8_t *data, uint16_t len)
{
    if (hmi_conn_handle == HMI_CONN_HANDLE_INVALID || !hmi_event_cccd_enabled)
    {
        return;
    }
    if (!hmi_ctrl_service_notify(hmi_conn_handle, (void *)data, len))
    {
        APP_PRINT_WARN1("hmi_l1_carrier_tx: notify %u bytes failed", len);
    }
}

static void app_hmi_send_data_cb(T_EXT_SEND_DATA_RESULT result)
{
    if (result.cause == GAP_SUCCESS)
    {
        HMI_LOG_INFO2("app_hmi_send_data_cb: notify sent ok, conn_handle 0x%x, credits %d",
                      result.conn_handle, result.credits);
    }
    else
    {
        APP_PRINT_ERROR2("app_hmi_send_data_cb: notify sent fail, conn_handle 0x%x, cause 0x%x",
                         result.conn_handle, result.cause);
    }
}

static T_APP_RESULT app_hmi_callback(T_SERVER_ID service_id, void *p_data)
{
    T_APP_RESULT app_result = APP_RESULT_SUCCESS;

    if (service_id == hmi_ctrl_service_id)
    {
        T_HMI_CALLBACK_DATA *p_hmi_cb = (T_HMI_CALLBACK_DATA *)p_data;
        switch (p_hmi_cb->msg_type)
        {
        case SERVICE_CALLBACK_TYPE_INDIFICATION_NOTIFICATION:
            if (p_hmi_cb->msg_data.notify_index == HMI_NOTIFY_EVENT_ENABLE)
            {
                hmi_event_cccd_enabled = true;
                APP_PRINT_INFO0("app_hmi_callback: HMI_NOTIFY_EVENT_ENABLE");
            }
            else
            {
                hmi_event_cccd_enabled = false;
                APP_PRINT_INFO0("app_hmi_callback: HMI_NOTIFY_EVENT_DISABLE");
            }
            break;

        case SERVICE_CALLBACK_TYPE_READ_CHAR_VALUE:
            APP_PRINT_INFO0("app_hmi_callback: HMI STATUS read");
            break;

        case SERVICE_CALLBACK_TYPE_WRITE_CHAR_VALUE:
            navi_projection_feed_l1(p_hmi_cb->msg_data.write.p_value,
                                    p_hmi_cb->msg_data.write.len);
            break;

        default:
            break;
        }
    }

    return app_result;
}

void app_ble_ctrl_handle_gap_msg(T_IO_MSG *p_gap_msg)
{
    T_LE_GAP_MSG gap_msg;

    if (p_gap_msg == NULL || p_gap_msg->type != IO_MSG_TYPE_BT_STATUS ||
        p_gap_msg->subtype != GAP_MSG_LE_CONN_STATE_CHANGE)
    {
        return;
    }

    memcpy(&gap_msg, &p_gap_msg->u.param, sizeof(p_gap_msg->u.param));

    switch ((T_GAP_CONN_STATE)gap_msg.msg_data.gap_conn_state_change.new_state)
    {
    case GAP_CONN_STATE_DISCONNECTED:
        hmi_conn_handle        = HMI_CONN_HANDLE_INVALID;
        hmi_event_cccd_enabled = false;
        APP_PRINT_INFO0("app_ble_ctrl: disconnected");
        break;

    case GAP_CONN_STATE_CONNECTED:
        hmi_conn_handle = le_get_conn_handle(gap_msg.msg_data.gap_conn_state_change.conn_id);
        APP_PRINT_INFO1("app_ble_ctrl: connected, conn_handle 0x%x", hmi_conn_handle);
        break;

    default:
        break;
    }
}

void app_ble_ctrl_init(void)
{
    hmi_ctrl_service_add_service(app_hmi_callback, app_hmi_send_data_cb);

    navi_projection_set_carrier(hmi_l1_carrier_tx);
}
