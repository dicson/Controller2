#include <lvgl.h>
#include "constants.h"
#include "screens.h"
#include "styles.h"
#include "actions.h"
#include "lv_cpp_utils.h"

extern uint32_t dw_time[PUMP_AMOUNT]; // время полива грязной водой

// Строка легенды цветов полосы зоны: цветовой образец и подпись.
// Высота строки подстраивается под многострочную подпись.
static lv_obj_t *create_zone_legend_entry(lv_obj_t *parent, uint32_t color, const char *text)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_size(row, 190, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(row, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(row, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(row, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(row, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(row, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(row, false);
    lv_obj_set_scrollable(row, false);

    lv_obj_t *swatch = lv_obj_create(row);
    lv_obj_set_size(swatch, 18, 16);
    lv_obj_set_style_bg_color(swatch, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(swatch, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(swatch, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(swatch, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(swatch, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(swatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(swatch, false);
    lv_obj_set_scrollable(swatch, false);

    lv_obj_t *label = lv_label_create(row);
    lv_obj_set_size(label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(label, text);
    lv_obj_set_clickable(label, false);
    lv_obj_set_scrollable(label, false);

    return row;
}

// Легенда размещается в свободной правой части панели,
// чтобы не участвовать в flex-раскладке полос (индексы 0..30).
static void create_zone_legend()
{
    lv_obj_t *legend = lv_obj_create(objects.bars_panel);
    lv_obj_set_pos(legend, 370, 0);
    lv_obj_set_size(legend, 190, LV_SIZE_CONTENT);
    lv_obj_set_floating(legend, true);
    lv_obj_set_style_bg_opa(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(legend, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(legend, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(legend, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(legend, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(legend, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(legend, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(legend, false);
    lv_obj_set_scrollable(legend, false);

    lv_obj_t *title = lv_label_create(legend);
    lv_obj_set_size(title, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(title, lv_color_hex(0x9e9e9e), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(title, "Цвета полос");
    lv_obj_set_clickable(title, false);
    lv_obj_set_scrollable(title, false);

    create_zone_legend_entry(legend, ZONE_BAR_COLOR_IDLE, "Полив");
    create_zone_legend_entry(legend, ZONE_BAR_COLOR_DW, "Полив\nс подкормкой");
}

void create_zone_bars()
{
    lv_obj_t *parent_obj = objects.bars_panel;
    for (int i = 0; i < PUMP_AMOUNT; i++)
    {
        // bar_0
        lv_obj_t *obj = lv_bar_create(parent_obj);
        lv_obj_set_size(obj, 110, 19);
        lv_obj_set_hidden(obj, true);
        lv_obj_set_style_radius(obj, 3, LV_PART_INDICATOR);
        lv_obj_set_style_radius(obj, 3, LV_STATE_DEFAULT);
        lv_obj_set_style_radius(obj, 3, LV_PART_MAIN);

        lv_obj_set_style_bg_color(obj, lv_color_hex(0x087343), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(obj, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(obj, lv_color_hex(0x2196f3), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_layout(obj, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_track_place(obj, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_main_place(obj, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(obj, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        {
            lv_obj_t *parent_obj = obj;
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.obj1 = obj;
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_fmt(obj, "ЗОНА  %d", i + 1);
        }
    }
    create_zone_legend();
}

void create_zone_selection()
{
    lv_obj_t *parent_obj = objects.tab_1;
    for (int i = 0; i < PUMP_AMOUNT; i++)
    {
        lv_obj_t *zone_button = lv_button_create(parent_obj);
        lv_obj_set_size(zone_button, 185, 45);
        lv_obj_add_event_cb(zone_button, action_zone_selected, LV_EVENT_CLICKED, (void *)0);
        lv_obj_set_clickable(zone_button, true);
        add_style_button(zone_button);
        lv_obj_set_style_bg_color(zone_button, lv_color_hex(0x1c6a44), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(zone_button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_max_width(zone_button, 536870911, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(zone_button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(zone_button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_layout(zone_button, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_flow(zone_button, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_main_place(zone_button, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_cross_place(zone_button, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);

        lv_obj_t *zone_label = lv_label_create(zone_button);
        lv_obj_set_size(zone_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_align(zone_label, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(zone_label, "%d", i + 1);

        lv_obj_t *action_label = lv_label_create(zone_button);
        lv_obj_set_size(action_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_align(action_label, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(action_label, "Полить");
        // Подпись нужна обработчику для показа состояния «В программе».
        lv_obj_set_user_data(zone_button, action_label);
    }
}

void create_zone_times_buttons()
{

    lv_obj_t *parent_obj = objects.zone_times;
    for (int i = 0; i < PUMP_AMOUNT; i++)
    {
        // zone
        lv_obj_t *obj = lv_button_create(parent_obj);
        // objects.zone1 = obj;
        lv_obj_set_size(obj, 185, 45);
        lv_obj_add_event_cb(obj, action_zone_time_clicked, LV_EVENT_RELEASED, (void *)0);
        lv_obj_set_checkable(obj, false);
        add_style_button(obj);
        lv_obj_set_style_bg_color(obj, lv_color_hex(0x1c6a44), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_main_place(obj, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(obj, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(obj, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_layout(obj, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        {
            lv_obj_t *parent_obj = obj;
            {
                lv_obj_t *obj = lv_label_create(parent_obj);
                lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text_fmt(obj, "%d", i + 1);
            }
            {
                lv_obj_t *obj = lv_label_create(parent_obj);
                lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                lv_obj_set_event_bubble(obj, true);
                lv_obj_set_clickable(obj, true);
                lv_obj_set_style_pad_bottom(obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_pad_left(obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_pad_right(obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
                // lv_obj_set_style_outline_width(obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
                // lv_obj_set_style_outline_pad(obj, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text_fmt(obj, "%lu мин.", dw_time[i]);
                lv_obj_set_ext_click_area(obj, EXT_CLICK_AREA_SMALL);
                if (dw_time[i] != 0)
                    lv_obj_set_style_bg_opa(parent_obj, FULL_OPACITY, LV_PART_MAIN);
                else
                    lv_obj_set_style_bg_opa(parent_obj, LOW_OPACITY, LV_PART_MAIN);
            }
        }
    }
}

void create_zones_widgets()
{
    create_zone_times_buttons();
    create_zone_selection();
    create_zone_bars();
}
