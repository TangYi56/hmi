/*
 * Copyright (c) 2026, Realtek Semiconductor Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_DEBUG_OVERLAY_H
#define APP_DEBUG_OVERLAY_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Create the FPS / widget count / RAM debug badge on top of the GUI root.
 *
 * The badge is a root-level child, so it stays visible across view switches;
 * it is appended after the views so the view tree never covers it.
 *
 * Nothing calls this explicitly: app_debug_overlay.c registers it at a late
 * GUI init level (after GUI_INIT_APP_EXPORT), so the badge is created once the
 * HoneyGUI Designer entry has already created the first view. Call it again
 * only if the root was rebuilt; repeated calls are ignored.
 *
 * Enabled by CONFIG_DASHBOARD_DEBUG_OVERLAY.
 */
void app_debug_overlay_show(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_DEBUG_OVERLAY_H */
