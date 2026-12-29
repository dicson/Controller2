#ifndef DISPLAY_H
#define DISPLAY_H

#include <lvgl.h>
#include "ui/ui.h"

// --- External variables (defined in settings or elsewhere) ---
extern uint32_t GFX_BL_VALUE;
extern uint32_t GFX_BL_TIME;
extern int ROTATION;

// --- Function Prototypes ---
bool setup_display();
void loop_display();
void revert_display();

// Плавное управление яркостью подсветки (0..255)
void display_set_brightness(uint8_t value);
#endif
