# SPDX-License-Identifier: Apache-2.0

target_sources(${APP_TARGET_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app_log_vendor_psram.c)
target_include_directories(${APP_TARGET_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
