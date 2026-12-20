#ifndef CONTROLLER2_SIMULATOR_LV_CONF_H
#define CONTROLLER2_SIMULATOR_LV_CONF_H

/*
 * Reuse the firmware configuration so widgets, color format, fonts and
 * gradients match the display. Only the few settings that differ on a
 * desktop build are overwritten here.
 */
#include "../include/lv_conf.h"

/* No FreeRTOS on the host. LVGL runs in a single thread. */
#undef LV_USE_OS
#define LV_USE_OS LV_OS_NONE

/* Use the host C library for allocation and formatting. */
#undef LV_USE_STDLIB_MALLOC
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#undef LV_USE_STDLIB_STRING
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#undef LV_USE_STDLIB_SPRINTF
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* Rendering is deterministic and does not need LVGL log output. */
#undef LV_USE_LOG
#define LV_USE_LOG 0
#undef LV_LOG_PRINTF
#define LV_LOG_PRINTF 0

#endif /* CONTROLLER2_SIMULATOR_LV_CONF_H */
