Overview
********

DeskMate dashboard application for the rtl87x3g series. It drives the SH8601Z
410x502 QSPI LCD through HoneyGUI and renders a vehicle-style dashboard: speed
and power arcs, map panel, media/lyrics card, turn indicators, LED strip and a
status bar.

The UI is not hand-written C. It is a HoneyGUI Visual Designer project kept in
``ui_design/`` and exported to C sources that the application compiles in. The
BLE layer carries a phone-side navigation projection (HoneyProtocol over the
HMIS private service) that streams JPEG map frames into a HoneyGUI
``gui_stream`` widget.

Layout
******

* ``main.c`` - application entry point: lower-level init, GUI server start.
* ``app_lower_init.c`` - MPU region, 200 MHz CPU, 4-bit NOR flash at 200 MHz and
  the two OPI PSRAM partitions at 280 MHz.
* ``flash_map.h`` - the flash partition table (app bank, OTA, user data, FTL).
  It must stay in sync with the Realtek ``mp.ini`` package layout.
* ``boards/rtl87x3g_sample.overlay`` - console UART, pinctrl groups, LCD node,
  ``gpio-keys`` node.
* ``port/ui/`` - HoneyGUI porting layer: display controller, input devices,
  OS glue, filesystem, FTL and the GPU/2D accelerator binding.
* ``port/flashdb/`` - FlashDB + FAL port on top of the Realtek FMC API. Skipped
  at configure time while ``component/FlashDB`` is absent.
* ``port/posix/`` - posix-device port. Skipped at configure time while
  ``component/posix`` is absent.
* ``src/ble/`` - GAP / advertising / GATT services, the HMIS private service
  that carries the projection stream, the projection session engine and the BLE
  event thread.
* ``ui_design/`` - the designer project: ``ui/`` HML sources, ``assets/``, the
  exported ``src/`` tree and the romfs it builds. This is a **separate git
  repository**, see `UI workflow`_.
* ``scripts/`` - ``build.sh`` / ``flash.sh`` wrappers around ``west build`` and
  ``mpcli.exe``.
* ``mp.ini`` - firmware package description consumed by the post-build step.

Building
********

The application and SDK are siblings under the West workspace root::

   ws-8773g-dashboard/
     .west/
     dashboard/
     zephyrproject/
       zephyr/
       realtek-app/
       modules/

Run the build from ``dashboard/``. CMake resolves the SDK from the sibling
``zephyrproject/`` directory; ``-DREALTEK_APP_DIR=<path>`` can override the
Realtek application SDK location. After moving the application, use a pristine
build once. The old ``build/`` and ``build_sample/`` directories have been
preserved as ``build_before_move/`` and ``build_sample_before_move/`` because
their caches contain the old absolute source paths and cannot be reused as-is.

.. code-block:: console

   west build -b rtl87x3g_sample -p

``scripts/build.sh [-p]`` does the same and is what ``.vscode/tasks.json``
runs. Add ``DRY=1`` to only print the command.

The firmware version comes from the tracked ``VERSION`` file (currently
``v3.14.2.0``) instead of git tags: the SDK script expects a ``v3.7-rtk-``
prefixed tag, which this repository does not carry, so every build used to fall
back to ``0.0.0.0``. Bump ``VERSION`` when releasing, or pass
``-DDASHBOARD_GENERATE_VERSION=ON`` to regenerate it from an annotated tag.

``VERSION`` is the single source of truth for the release number. At configure
time it is copied into ``build/mp.ini``, the file post-build hands to
``prepend_header``, so the tracked ``mp.ini`` stays untouched and any tooling
that reads the ini sees the same version as the
``app_MP-v<major>.<minor>.<patch>.<tweak>-...bin`` name. Note that this
``prepend_header`` build does not write the four-part ``Version`` into the
512-byte MP header - only ``PartNumber`` and ``OtaVersion`` land there - so the
ini field matters for merge/production tooling, not for the image header bytes.

Two images land in ``bin/``:

* ``app.bin`` - headerless application image at ``BANK0_APP_ADDR``, what
  ``scripts/flash.sh`` writes.
* ``app_MP-<version>--<hash>.bin`` - the same code with the MP/ECDSA header
  prepended by ``cmake/post_build.cmake``, for the production programming flow.

Flashing
********

Two independent regions must be programmed; the build only produces the first.

**Application image** - ``0x7009E000`` (``BANK0_APP_ADDR``):

.. code-block:: console

   scripts/flash.sh              # default COM7
   scripts/flash.sh COM8         # another download port

The device has to be in MP download mode first (P2_0 to GND, then reset).

**UI resources** - the romfs mounted by ``dashboardEntry.c``:

* ``ui_design/build/app_romfs.bin`` - raw payload, write at ``0x704D1400``,
  which is ``USER_DATA1_ADDR`` (``0x704D1000``) plus ``IMG_HDR_SIZE`` (``0x400``).
* ``ui_design/build/UserData1_MP-<hash>.bin`` - the same payload with the MP
  header, write at ``USER_DATA1_ADDR`` (``0x704D1000``).

Use the same ``mpcli`` invocation as for the app, changing only ``-A`` and
``-F``. The romfs address also appears as ``romfsBaseAddr`` in
``ui_design/project.json`` and as a literal in ``ui_design/src/dashboardEntry.c``;
all three must agree with ``USER_DATA1_ADDR`` in ``flash_map.h``. If the UI
shows a blank screen with an asset assert, this region is the first thing to
check - a ``west build`` alone never updates it.

Boot sequence
*************

1. ``main()`` - when ``CONFIG_UART_CONSOLE`` is off, remaps the ROM log UART to
   P3_1 first, so the rest of the boot is visible on that pad.
2. ``app_system_lower_init()`` - MPU region over ``SPIC1_MEM_BASE``, CPU to
   200 MHz, NOR flash to 4-bit mode at 200 MHz, both OPI PSRAM partitions to
   280 MHz. Each step logs its result through ``DBG_DIRECT``.
3. The ``printf`` banner prints the board target and the ``main`` thread id.
4. ``gui_server_init()`` - runs the port hooks (``gui_port_*_init``), loads the
   default font, swaps the framebuffer and creates the GUI server thread.
5. The GUI thread calls ``gui_components_init()``, which walks the
   ``.honeygui$init7`` linker section.
6. ``ui_design/src/dashboardEntry.c:app_init()`` - mounts the romfs, creates the
   stream transport and then ``gui_view_create(..., "dashboardMainView", ...)``.
7. ``gui_set_keep_active_time(10000000)`` - the panel stays on for 10 s after
   the last input event.

Configuration
*************

Everything is set in ``prj.conf``. The only application-level Kconfig options
are the Bluetooth profile switches in ``Kconfig``, inside the
``DeskMate Application`` menu.

Logging and console
===================

.. code-block:: none

   CONFIG_LOG=y
   CONFIG_LOG_BACKEND_UART=y
   CONFIG_SHELL_LOG_BACKEND=n
   CONFIG_LOG_BUFFER_SIZE=4096
   CONFIG_LOG_PROCESS_THREAD_CUSTOM_PRIORITY=y
   CONFIG_LOG_PROCESS_THREAD_PRIORITY=1
   CONFIG_LOG_PROCESS_TRIGGER_THRESHOLD=1
   CONFIG_LOG_PROCESS_THREAD_SLEEP_MS=100

``LOG_*`` goes to the console UART directly instead of through the shell: log
lines keep their own format and are not dropped while the shell is parsing.
The log thread is raised to priority 1 and woken on every message so deferred
output is not parked at the end of the buffer. ``gui_log()`` takes a different
path - it is ``printf`` through ``port/ui/gui_port_os.c`` - so GUI traces and
``LOG_*`` traces both end up on the same UART.

The console is ``uart2`` on P2_0 (TX) / P2_1 (RX). ``boards/rtl87x3g_sample.overlay``
currently pins it to **115200** while the pin routing is being brought up; the
board default is 2000000. Change ``current-speed`` there to match your adapter.

Shell
=====

.. code-block:: none

   CONFIG_SHELL=y
   CONFIG_SHELL_BACKEND_SERIAL=y
   CONFIG_SHELL_THREAD_PRIORITY_OVERRIDE=y
   CONFIG_SHELL_THREAD_PRIORITY=0

The shell shares ``uart2`` with the console and runs at the highest priority.
It blocks in ``k_poll`` while idle, so it only costs CPU when a key press wakes
it. Note that the ``cmd`` dashboard command from ``ui_design/README.md`` is
compiled only for the simulator build, not for the target.

Display and GUI
===============

.. code-block:: none

   CONFIG_REALTEK_HONEYGUI=y
   CONFIG_REALTEK_H264_DECODER=y
   CONFIG_REALTEK_H264BSD=y
   CONFIG_DISPLAY=y
   CONFIG_REALTEK_DISPLAY=y
   CONFIG_REALTEK_DISPLAY_ENABLE_LCDC=y
   CONFIG_REALTEK_DISPLAY_ENABLE_PPE=y
   CONFIG_REALTEK_DISPLAY_ENABLE_IDU=y
   CONFIG_REALTEK_DISPLAY_GUI_ACC=y
   CONFIG_REALTEK_DISPLAY_ENABLE_JPU=y
   CONFIG_REALTEK_LCD_SH8601Z_410_502_QSPI=y

``CONFIG_REALTEK_DISPLAY_GUI_ACC`` enables the 2D accelerator path and the JPU
entry (``modules/display/bindings/honeygui/hardware_engine/JPU``) that HoneyGUI
uses for hardware JPEG decode; the framework also carries a software decoder
(``realgui/3rd/tjpgd``). ``CONFIG_REALTEK_H264_DECODER`` plus
``CONFIG_REALTEK_H264BSD`` bring in the H.264 software decoder behind the video
widgets - drop both if the UI has no video, ``samples/honeygui`` leaves them off
for that reason.

**Do not enable ``CONFIG_REALTEK_BUILD_EXAMPLE_*_WIDGET`` in this application.**
Every HoneyGUI example exports its own ``app_init`` through
``GUI_INIT_APP_EXPORT``, which collides at link time with the one in
``ui_design/src/dashboardEntry.c`` (duplicate ``__honeygui_init_app_init``) and
would create a second view on the GUI root. The application owns the entry
point; widget examples belong to ``samples/honeygui``.

Bluetooth
=========

.. code-block:: none

   CONFIG_REALTEK_SUBSYS_BLE_MGR=y
   CONFIG_RTK_BT_BREDR=y
   CONFIG_RTK_BR_PROFILE_A2DP=y
   CONFIG_RTK_BR_PROFILE_AVRCP=y
   CONFIG_RTK_BR_PROFILE_HFP=y
   CONFIG_RTK_BR_PROFILE_PAN=y

``CONFIG_RTK_BT_BREDR`` selects the BTM, SYSM and Remote subsystems; the four
profile switches depend on it, so switching BR/EDR off turns them off too.
Turn off the profiles you do not need - each one pulls a codec or protocol stack
into the image.

Memory
======

.. code-block:: none

   CONFIG_MAIN_STACK_SIZE=4096
   CONFIG_HEAP_MEM_POOL_SIZE=2048

The GUI server does not run as a Zephyr thread: ``port_thread_create()`` in
``port/ui/gui_port_os.c`` forwards to the Realtek ROM ``os_task_create``, and
``gui_server_init()`` asks for a 10 KB stack there. ``CONFIG_MAIN_STACK_SIZE``
therefore only covers ``main()``, and ``CONFIG_HEAP_MEM_POOL_SIZE`` only the
Zephyr heap. The GUI frame buffers live in PSRAM, which is why
``app_lower_init.c`` brings the OPI partitions up before ``gui_server_init()``.

Input
*****

Keys are declared in ``boards/rtl87x3g_sample.overlay`` under ``gpio_keys`` and
registered by ``port/ui/gui_port_indev.c``. The names there must match the
``strcmp`` targets in ``ui_design/src/callbacks/DashboardMain_callbacks.c``.

===========  ==================  ==========================================  ========
Key          Pad                 Source                                      Status
===========  ==================  ==========================================  ========
``Back``     MFB                 ``mfb_api`` (dedicated pad, not a GPIO)     active
``Power``    P0_0 (ADC_0)        ``gpio-keys`` key2                          active
``Home``     P3_0 (PA23)         ``gpio-keys`` key1                          disabled
``Menu``     P3_1 (PA24)         ``gpio-keys`` key3                          disabled
===========  ==================  ==========================================  ========

Disabled keys are not registered: ``gui_port_indev.c`` gates each entry on
``DT_NODE_HAS_STATUS``, so the key table shrinks to whatever the device tree
enables. The MFB path debounces in a 30 ms ``k_work`` because the pad only
delivers an edge interrupt.

The touch panel (CHSC6417) is currently out of the build. Its SCL pad is P0_0,
the same pad as the Power key, so the two cannot coexist: ``i2c1`` is
``status = "disabled"``, ``CONFIG_REALTEK_TOUCH_CHSC6417_ZEPHYR`` is not set and
the overlay carries the instructions for restoring both once the key moves to
another pad.

Bluetooth services
******************

The device advertises as ``BLE_NAVI``. The 31-byte advertising payload is
fully used by the 128-bit HMIS UUID and a 6-byte manufacturer payload (model,
capabilities, battery, short device id); the local name and appearance live in
the scan response. The advertised HMIS UUID is what the HoneyBox companion app
filters on, so the projection link is only discoverable while it is on air.

Registered services:

* DIS and BAS plus the generic simple-BLE service, from
  ``subsys/bluetooth/gatt_profile`` inside ``realtek-app``.
* The HMIS private service (``hmi_ctrl_service.c``), a 128-bit vendor service
  ``484D4953-0000-1000-8000-00805F9B34FB`` with ``0xFFC1`` write (phone to
  device), ``0xFFC2`` notify (device to phone) and ``0xFFC3`` read (status).

The projection is carried over those two characteristics - the engine owns no
GATT table of its own. ``app_ble_ctrl.c`` binds the engine's L1 transmit hook to
``0xFFC2`` notifications and feeds every ``0xFFC1`` write back into the L1
reassembler. Two protocol layers ride on top:

* L1 frames: sync ``0xAB``, control byte, length, CRC16, sequence, up to 248
  payload bytes.
* L2: ``0x11`` session commands (``OPEN`` / ``ACK`` / ``CLOSE`` / ``ERROR`` /
  ``CREDIT`` / ``REPORT``) and ``0x10`` file transfer (one JPEG per file:
  ``BEGIN`` / ``DATA`` / ``END`` / ``ABORT``).

Received frames are reassembled **straight into a stream-transport buffer**
(zero copy) and committed to the ``gui_stream`` widget, which decodes them on
the GUI task; a validated frame is checked for JPEG structure, geometry
consistency and decoder heap budget before it is committed. Frames larger than
one transport buffer are refused by the session. The QR code on the
``carplay_view`` page encodes the HoneyBox URL built from the public device
address (``navi_projection_build_qr_url()``); it is shown on a long press of the
Menu key and replaced by the live map as soon as the first frame is on screen.

See ``src/ble/navi_projection_service.h`` for the full constant list, the
session API and ``NAVI_QR_URL_BASE``.

UI workflow
***********

``ui_design/`` is exported by HoneyGUI Visual Designer and is its own git
repository (with its own ``.gitignore``), so it is intentionally excluded from
the sub-directory scan in the top-level ``CMakeLists.txt`` - the build wiring
lives in the application to avoid leaving untracked files inside that
repository. Edits belong in a commit made inside ``ui_design/``.

The generated tree is:

* ``src/dashboardEntry.c`` - ``GUI_INIT_APP_EXPORT`` entry, romfs mount, view
  creation. The ``@protected`` blocks survive a re-export.
* ``src/ui/DashboardMain_ui.c`` - the widget tree built from
  ``ui/DashboardMain.hml``.
* ``src/callbacks/`` - widget event handlers.
* ``src/user/`` - application logic: data refresh, media card, stream
  transport, shell command.

Because an export rewrites everything under ``ui_design/src``, code that must
survive a re-export has only two safe homes:

* the ``@protected`` blocks inside generated files (``dashboardEntry.c``:
  ``entry_includes`` / ``app_init_pre`` / ``app_init_post``;
  ``DashboardMain_callbacks.c``: ``custom_functions``). The exporter keeps
  their contents, so they are the place for a one-line hook, not for whole
  features.
* everything outside ``ui_design/``. The application CMakeLists globs
  ``port/ui/*.c`` and ``src/**/*.c``, so a new file there is compiled without
  touching a single generated file. ``ui_design/src/user/`` is labelled
  "generated once only, feel free to modify" by the designer, but it still
  belongs to the designer's tree.

``port/ui/app_debug_overlay.c`` is the worked example (FPS / widget count /
RAM / low RAM badge at the top centre of the screen, the same one the 410x502
watch demo has in ``app_main_watch.c``). It registers itself with
``GUI_APP_INIT_EXPORT(app_debug_overlay_init, "8")``: level 8 is the section
after ``GUI_INIT_APP_EXPORT`` (level 7) and the linker collects
``.honeygui$init*`` with ``SORT_BY_NAME``, so the badge is created after
``dashboardEntry.c`` has built the first view. That is what makes it the last
child of the GUI root, i.e. drawn last and therefore on top, and it stays
there across view switches because new views are inserted after the current
one rather than at the tail. It is switched on by
``CONFIG_DASHBOARD_DEBUG_OVERLAY=y`` in ``prj.conf``; set that line to ``=n``
(or delete it) to build without the badge - the Kconfig default is ``n``.

After editing the UI in the designer, rebuild the romfs and flash the resource
region again (see `Flashing`_); recompiling alone shows the old assets. Note
that ``project.json`` declares a 1024x600 design canvas while the panel is
410x502 and that geometry is fixed by ``port/ui/gui_port_dc.c`` - check the
layout on the target after an export rather than trusting the designer canvas.

Notes
*****

* ``ui_design/`` is currently untracked in the dashboard repository, and
  ``build/`` / ``bin/`` are gitignored, so a fresh clone has no exported UI and
  the build prints ``ui_design: no generated sources ... UI will not be built``.
  Without ``ui_design/src`` the firmware boots to an empty root node.
* ``port/flashdb`` and ``port/posix`` return early when their ``component/``
  trees are missing; the build prints a ``skip`` status line and continues. That
  is expected, not a failure.
* ``flash_map.h`` and ``mp.ini`` describe the same flash package. Editing one
  without the other shifts the app image or the OTA bank and the bootloader will
  refuse the image.
