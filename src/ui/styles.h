#ifndef EEZ_LVGL_UI_STYLES_H
#define EEZ_LVGL_UI_STYLES_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Style: button
lv_style_t *get_style_button_MAIN_DEFAULT();
lv_style_t *get_style_button_MAIN_DISABLED();
void add_style_button(lv_obj_t *obj);
void remove_style_button(lv_obj_t *obj);

// Style: zone_panel
lv_style_t *get_style_zone_panel_MAIN_DEFAULT();
void add_style_zone_panel(lv_obj_t *obj);
void remove_style_zone_panel(lv_obj_t *obj);

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_STYLES_H*/