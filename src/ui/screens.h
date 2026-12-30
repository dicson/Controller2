#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_MAIN = 1,
    SCREEN_ID_UPDATE_DISPLAY = 2,
    SCREEN_ID_UPDATE_SELECTOR = 3,
    SCREEN_ID_UPDATE_RELAY = 4,
    SCREEN_ID_LOG = 5,
    _SCREEN_ID_LAST = 5
};

typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *update_display;
    lv_obj_t *update_selector;
    lv_obj_t *update_relay;
    lv_obj_t *log;
    lv_obj_t *tabview;
    lv_obj_t *tab_main;
    lv_obj_t *prog_bar;
    lv_obj_t *bar_label;
    lv_obj_t *spinner;
    lv_obj_t *start;
    lv_obj_t *stop;
    lv_obj_t *plant_food;
    lv_obj_t *pump;
    lv_obj_t *tank;
    lv_obj_t *tank_title_row;
    lv_obj_t *tank_icon;
    lv_obj_t *tank_empty_label;
    lv_obj_t *tank_refill_label;
    lv_obj_t *tank_progress_row;
    lv_obj_t *tank_time;
    lv_obj_t *pause_bar;
    lv_obj_t *bars_panel;
    lv_obj_t *zone_bars_grid;
    lv_obj_t *zone_program_result;
    lv_obj_t *zone_program_result_title_row;
    lv_obj_t *zone_program_result_dot;
    lv_obj_t *zone_program_result_title;
    lv_obj_t *zone_program_result_details;
    lv_obj_t *zone_program_result_hint;
    lv_obj_t *zone_program_header;
    lv_obj_t *zone_program_summary;
    lv_obj_t *zone_summary_count_block;
    lv_obj_t *zone_summary_count_caption;
    lv_obj_t *zone_summary_count;
    lv_obj_t *zone_summary_time_block;
    lv_obj_t *zone_summary_time_caption;
    lv_obj_t *zone_summary_time;
    lv_obj_t *zone_program_spacer;
    lv_obj_t *zone_program_legend;
    lv_obj_t *zone_program_legend_watering;
    lv_obj_t *zone_program_legend_watering_swatch;
    lv_obj_t *zone_program_legend_watering_label;
    lv_obj_t *zone_program_legend_feed;
    lv_obj_t *zone_program_legend_feed_swatch;
    lv_obj_t *zone_program_legend_feed_label;
    lv_obj_t *zone_empty_hint;
    lv_obj_t *k_panel;
    lv_obj_t *obj0;
    lv_obj_t *k_dw_time;
    lv_obj_t *button_10;
    lv_obj_t *obj1;
    lv_obj_t *button_dec;
    lv_obj_t *obj2;
    lv_obj_t *button_reset;
    lv_obj_t *obj3;
    lv_obj_t *k_reset;
    lv_obj_t *button_inc;
    lv_obj_t *obj4;
    lv_obj_t *button10;
    lv_obj_t *obj5;
    lv_obj_t *pause_btn;
    lv_obj_t *pause_btn_label;
    lv_obj_t *debug_label;
    lv_obj_t *tab_1;
    lv_obj_t *zone_selection_hint;
    lv_obj_t *zone_summary;
    lv_obj_t *zone_selection;
    lv_obj_t *tab_2;
    lv_obj_t *zone_times_hint;
    lv_obj_t *zone_times_summary;
    lv_obj_t *zone_times;
    lv_obj_t *tab_settings;
    lv_obj_t *settings_tv;
    lv_obj_t *obj6;
    lv_obj_t *pause;
    lv_obj_t *obj7;
    lv_obj_t *brightness;
    lv_obj_t *bl;
    lv_obj_t *bl_value;
    lv_obj_t *bl_idle;
    lv_obj_t *r_display;
    lv_obj_t *obj8;
    lv_obj_t *obj9;
    lv_obj_t *obj10;
    lv_obj_t *pult;
    lv_obj_t *esp_lora;
    lv_obj_t *esp_now;
    lv_obj_t *lora;
    lv_obj_t *obj11;
    lv_obj_t *obj12;
    lv_obj_t *pump_pct_dec_btn;
    lv_obj_t *obj13;
    lv_obj_t *pump_pct;
    lv_obj_t *pump_pct_inc_btn;
    lv_obj_t *obj14;
    lv_obj_t *obj15;
    lv_obj_t *obj16;
    lv_obj_t *obj17;
    lv_obj_t *update;
    lv_obj_t *obj18;
    lv_obj_t *version;
    lv_obj_t *obj19;
    lv_obj_t *obj20;
    lv_obj_t *obj21;
    lv_obj_t *obj22;
    lv_obj_t *obj23;
    lv_obj_t *obj24;
    lv_obj_t *obj25;
    lv_obj_t *debug;
    lv_obj_t *log_btn;
    lv_obj_t *obj26;
    lv_obj_t *obj27;
    lv_obj_t *instruction_list;
    lv_obj_t *settings_kb;
    lv_obj_t *comm_error_overlay;
    lv_obj_t *message_box;
    lv_obj_t *message_box_icon;
    lv_obj_t *message_box_title;
    lv_obj_t *message_box_text;
    lv_obj_t *message_box_restart_btn;
    lv_obj_t *message_box_restart_label;
    lv_obj_t *time_input_overlay;
    lv_obj_t *time_input_card;
    lv_obj_t *time_input_title;
    lv_obj_t *time_input_hint;
    lv_obj_t *time_input_value_box;
    lv_obj_t *time_input_value;
    lv_obj_t *time_input_unit;
    lv_obj_t *time_input_cancel_btn;
    lv_obj_t *time_input_cancel_label;
    lv_obj_t *time_input_ok_btn;
    lv_obj_t *time_input_ok_label;
    lv_obj_t *time_key_1;
    lv_obj_t *time_key_1_label;
    lv_obj_t *time_key_2;
    lv_obj_t *time_key_2_label;
    lv_obj_t *time_key_3;
    lv_obj_t *time_key_3_label;
    lv_obj_t *time_key_4;
    lv_obj_t *time_key_4_label;
    lv_obj_t *time_key_5;
    lv_obj_t *time_key_5_label;
    lv_obj_t *time_key_6;
    lv_obj_t *time_key_6_label;
    lv_obj_t *time_key_7;
    lv_obj_t *time_key_7_label;
    lv_obj_t *time_key_8;
    lv_obj_t *time_key_8_label;
    lv_obj_t *time_key_9;
    lv_obj_t *time_key_9_label;
    lv_obj_t *time_key_clear;
    lv_obj_t *time_key_clear_label;
    lv_obj_t *time_key_0;
    lv_obj_t *time_key_0_label;
    lv_obj_t *time_key_backspace;
    lv_obj_t *time_key_backspace_label;
    lv_obj_t *obj28;
    lv_obj_t *obj29;
    lv_obj_t *obj30;
    lv_obj_t *obj31;
    lv_obj_t *obj32;
    lv_obj_t *obj33;
    lv_obj_t *obj34;
    lv_obj_t *obj35;
    lv_obj_t *obj36;
    lv_obj_t *obj37;
    lv_obj_t *obj38;
    lv_obj_t *obj39;
    lv_obj_t *obj40;
    lv_obj_t *obj41;
    lv_obj_t *obj42;
    lv_obj_t *obj43;
    lv_obj_t *obj44;
    lv_obj_t *obj45;
    lv_obj_t *obj46;
    lv_obj_t *update_display_status;
    lv_obj_t *update_display_back;
    lv_obj_t *obj47;
    lv_obj_t *obj48;
    lv_obj_t *obj49;
    lv_obj_t *obj50;
    lv_obj_t *obj51;
    lv_obj_t *obj52;
    lv_obj_t *obj53;
    lv_obj_t *obj54;
    lv_obj_t *obj55;
    lv_obj_t *obj56;
    lv_obj_t *obj57;
    lv_obj_t *obj58;
    lv_obj_t *obj59;
    lv_obj_t *obj60;
    lv_obj_t *update_selector_back;
    lv_obj_t *obj61;
    lv_obj_t *obj62;
    lv_obj_t *obj63;
    lv_obj_t *obj64;
    lv_obj_t *obj65;
    lv_obj_t *obj66;
    lv_obj_t *obj67;
    lv_obj_t *obj68;
    lv_obj_t *obj69;
    lv_obj_t *obj70;
    lv_obj_t *obj71;
    lv_obj_t *obj72;
    lv_obj_t *obj73;
    lv_obj_t *obj74;
    lv_obj_t *obj75;
    lv_obj_t *obj76;
    lv_obj_t *obj77;
    lv_obj_t *obj78;
    lv_obj_t *obj79;
    lv_obj_t *obj80;
    lv_obj_t *obj81;
    lv_obj_t *obj82;
    lv_obj_t *update_relay_status;
    lv_obj_t *update_relay_back;
    lv_obj_t *obj83;
    lv_obj_t *obj84;
    lv_obj_t *log_list;
    lv_obj_t *log_empty;
    lv_obj_t *log_title;
    lv_obj_t *log_clear_btn;
    lv_obj_t *obj85;
    lv_obj_t *log_back_btn;
    lv_obj_t *obj86;
    lv_obj_t *obj87;
    lv_obj_t *log_clear_confirm;
    lv_obj_t *obj88;
    lv_obj_t *obj89;
    lv_obj_t *obj90;
    lv_obj_t *obj91;
    lv_obj_t *obj92;
    lv_obj_t *obj93;
    lv_obj_t *obj94;
} objects_t;

extern objects_t objects;

void create_screen_main();
void delete_screen_main();
void tick_screen_main();

void create_screen_update_display();
void delete_screen_update_display();
void tick_screen_update_display();

void create_screen_update_selector();
void delete_screen_update_selector();
void tick_screen_update_selector();

void create_screen_update_relay();
void delete_screen_update_relay();
void tick_screen_update_relay();

void create_screen_log();
void delete_screen_log();
void tick_screen_log();

void create_screen_by_id(enum ScreensEnum screenId);
void delete_screen_by_id(enum ScreensEnum screenId);
void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/