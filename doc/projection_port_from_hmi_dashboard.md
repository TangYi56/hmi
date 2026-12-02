# Navigation projection: port notes from `hmi_dashboard`

The projection feature of this board is a straight port of the optimized
implementation in
`BB2Plus-github-dashboard/sdk/board/evb/hmi_dashboard`
(`ble: carry navigation projection over HoneyProtocol 0x10 on HMIS` +
`ble: accelerate jpeg mirroring`). Two device families ship the same feature;
this note records what is byte-identical, what had to be scaled, and what was
adapted to the local build.

## File mapping

| hmi_dashboard                                              | dashboard                                   | state |
| ---------------------------------------------------------- | ------------------------------------------- | ----- |
| `src/hmi_rtk_bt/hmi_ble/private_service/navi_projection_service.c` | `src/ble/navi_projection_service.c` | ported, 3 adaptations (below) |
| `src/hmi_rtk_bt/hmi_ble/private_service/navi_projection_service.h` | `src/ble/navi_projection_service.h` | ported, model id only |
| `src/hmi_rtk_bt/hmi_ble/private_service/hmi_ctrl_service.c` | `src/ble/hmi_ctrl_service.c`        | identical |
| `src/hmi_rtk_bt/hmi_ble/private_service/hmi_ctrl_service.h` | `src/ble/hmi_ctrl_service.h`        | identical |
| `src/hmi_rtk_bt/hmi_bt_log.h`                                | `src/ble/hmi_bt_log.h`              | identical |
| `src/hmi_rtk_bt/hmi_app/hmi_ble_ctrl.c` (carrier half)       | `src/ble/app_ble_ctrl.c`            | reduced to the carrier |
| `src/hmi_rtk_bt/hmi_ble/hmi_ble_gap_init.c` (adv payload)    | `src/ble/app_ble_adv.c`             | ported |
| `src/hmi_rtk_bt/hmi_ble/hmi_ble_gap_msg.c` (fan-out)         | `src/ble/app_ble_gap.c`             | inlined |
| –                                                           | `src/ble/navi_stream_bridge.c`      | **deleted** (replaced by the transport) |
| `.../designer/src/callbacks/DashboardMain_callbacks.c` (projection block) | `ui_design/src/callbacks/DashboardMain_callbacks.c` | identical (190 lines) |
| `.../designer/src/user/DashboardMain_user.c` (transport init + boot hook) | `ui_design/src/user/DashboardMain_user.c` | ported, buffer size scaled |
| `.../designer/src/ui/DashboardMain_ui.{c,h}`                 | `ui_design/src/ui/DashboardMain_ui.{c,h}` | QR page + hidden stream added |
| `.../designer/ui/DashboardMain.hml`                          | `ui_design/ui/DashboardMain.hml`     | QR page + hidden stream added |

`ui_design/src/ui/DashboardMain_ui.h` is now **identical** to the
hmi_dashboard one, which is the simplest proof that the widget set (and the
handle names the callbacks look up: `img_map`, `map_streaming`,
`link_qrcode`) really matches.

## What the port changes functionally

* The dedicated `0xFFD0` GATT service is gone. HoneyProtocol L1/L2 is carried
  by the HMIS private service (`0xFFC1` write / `0xFFC2` notify / `0xFFC3`
  read, 128-bit UUID `484D4953-...`), which is the service the HoneyBox phone
  app scans for. `app_ble_adv.c` therefore advertises the 128-bit HMIS UUID
  plus a 6-byte manufacturer payload instead of the 16-bit service UUID; the
  local name moved to the scan response because the advertising payload is
  full.
* Frames arrive as HoneyProtocol `0x10` file transfers (one JPEG per file) and
  are reassembled **directly into a stream-transport buffer**; the completed
  buffer is committed to the `gui_stream` widget, which decodes it on the GUI
  task. The old triple-buffer-of-PSRAM + GUI-copy bridge is gone.
* The QR page (`link_qrcode`) is created hidden; a long press of Menu on the
  carplay page arms it with the HoneyBox URL, and the first committed frame
  swaps it for the live map.
* The GAP connection state is fanned out to the engine and the carrier from
  `app_ble_gap_handle_msg()` instead of through a callback list.

## Adaptations (each one is a local-configuration difference, not a behaviour change)

1. **Housekeeping timer.** hmi_dashboard drives `navi_projection_process()`
   from the APP Timer module. This project never calls `app_init_timer()`, so
   the engine owns a 1 KB thread that loops `process()` every
   `NAVI_POLL_PERIOD_MS` (100 ms). Only the retry / timeout paths run there;
   frame reception stays on the BLE callbacks.
2. **GUI heap size.** `navi_projection_jpeg_fits_heap()` bounds a frame by
   `PSRAM_GUI_HEAP_SIZE`, which came from hmi_dashboard's `app_flags.h`
   (`0x280000`). Here the value is `0x600000`, mirroring `.lower_mem_size` in
   `port/ui/gui_port_os.c`.
3. **GAP message registration.** `hmi_le_msg_cback_register()` has no
   equivalent here; the fan-out is inlined in `app_ble_gap_handle_msg()`.

## Resolution-driven constants (the UI is a 1.25x scale-up of the 800x480 UI)

| constant                     | hmi_dashboard (800x480) | dashboard (1024x600) |
| ---------------------------- | ----------------------- | -------------------- |
| `NAVI_MAX_DECODED_PIXELS`    | 192000                  | 300000 (= 192000 x 1.5625) |
| OPEN per-axis limit          | 640 x 640               | 1024 x 600           |
| `APP_STREAM_MAX_FRAME`       | 40 KB                   | 128 KB (`NAVI_MAX_JPEG_SIZE`) |
| `APP_STREAM_BUF_COUNT`       | 5                       | 5                    |
| `link_qrcode` x/y/w/h        | 411 / 99 / 340 / 340    | 526 / 124 / 425 / 425 |
| `NAVI_QR_MODEL_ID`           | `RTL8773E`              | `RTL8773G`           |

`NAVI_MAX_DECODED_PIXELS` is the gate that rejects a frame before it reaches the
JPEG decoder, so its value decides behaviour and must keep the same relationship
to the *streamed region*, not to the panel. hmi_dashboard's 192000 is not its
800x480 panel (384000) but its 410x370 map region (151700) with a ~1.27x margin;
192000 x (1024/800) x (600/480) = 300000 keeps that margin over this board's
513x463 = 237519 region (1.263x vs 1.266x). The per-axis caps are only a sanity
bound on the OPEN parameters, as they are there.

The QR geometry keeps the hmi_dashboard relationship to the map area: centred
on `img_map` (`482,105,513x463`) with the same width/height ratio
(425/513 = 0.829 vs 340/410 = 0.829).

## What to check on hardware

* The phone finds the device through the 128-bit HMIS UUID and the
  manufacturer payload (model byte `0x01` for RTL8773G).
* Long press Menu on the carplay page: the QR code appears, the panel stays on
  the placeholder map. Scan it, start the projection: the QR disappears and
  the live map replaces the placeholder.
* Disconnect the phone: the session resets, the placeholder map and the QR
  state return.
