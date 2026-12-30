#include <lvgl.h>
#include "ui/actions.h"
#include "ui/ui.h"
#include "ui/screens.h"
#include <Arduino.h>
#include <Preferences.h>
#include "auto_pumps.h"
#include "elegantota.h"
#include "constants.h"
#include "display.h"
#include "log.h"
#include "enow.h"
#include "zone_summary.h"
#include "zone_widgets.h"
#include <freertos/task.h>
#include <string.h>
#include <type_traits>

#define RW_MODE false
#define RO_MODE true

extern Preferences settings;
extern uint32_t GFX_BL_VALUE, GFX_BL_TIME;
extern int ROTATION;
extern bool is_paused, tank_empty, hand_paused;
extern void revert_display();
extern void program_pause();
extern void program_resume();
uint32_t start_time, programm_time;

void set_tab_clickable(lv_obj_t *tabview, bool clickable)
{
    // 1. Переключаем свайпы (на контенте и на самих страницах)
    lv_obj_set_scrollable(lv_tabview_get_content(tabview), clickable);
    // 2. Переключаем клики на кнопках панели вкладок
    lv_obj_t *tab_bar = lv_tabview_get_tab_bar(tabview);
    uint32_t child_count = lv_obj_get_child_count(tab_bar);

    for (uint32_t i = 0; i < child_count; i++)
    {
        lv_obj_t *btn = lv_obj_get_child(tab_bar, i);
        if (btn)
        {
            lv_obj_set_disabled(btn, !clickable);
        }
    }
}

template <typename T>
void save_setting(const char *key, T value)
{
    settings.begin("Settings", RW_MODE);
    if constexpr (std::is_same_v<T, bool>)
        settings.putBool(key, value);
    else if constexpr (std::is_same_v<T, int>)
        settings.putInt(key, value);
    else if constexpr (std::is_same_v<T, uint32_t> || std::is_same_v<T, long>)
        settings.putLong(key, value);
    settings.end();
}

void set_k_buttons_visible(bool visible)
{
    lv_obj_set_hidden(objects.button10, !visible);
    lv_obj_set_hidden(objects.button_10, !visible);
    lv_obj_set_hidden(objects.button_dec, !visible);
    lv_obj_set_hidden(objects.button_inc, !visible);
    lv_obj_set_hidden(objects.button_reset, !visible);
}

// Синхронизирует кнопки верхней панели вкладок с видимостью их страниц:
// у скрытой страницы не должно оставаться кнопки, ведущей на пустой экран.
static void sync_main_tab_buttons()
{
    static const int tab_indices[] = {1, 2, 3}; // tab_1, tab_2, tab_settings
    lv_obj_t *pages[] = {objects.tab_1, objects.tab_2, objects.tab_settings};
    for (size_t i = 0; i < sizeof(tab_indices) / sizeof(tab_indices[0]); i++)
    {
        lv_obj_t *btn = lv_tabview_get_tab_button(objects.tabview, tab_indices[i]);
        if (btn)
            lv_obj_set_hidden(btn, lv_obj_is_hidden(pages[i]));
    }
}

void set_ui_pumping_state(bool running)
{
    lv_obj_set_hidden(objects.prog_bar, !running);
    lv_obj_set_hidden(objects.tab_1, running);
    lv_obj_set_hidden(objects.tab_2, running);
    lv_obj_set_hidden(objects.tab_settings, running);
    lv_obj_set_hidden(objects.start, running);
    lv_obj_set_hidden(objects.stop, !running);
    lv_obj_set_hidden(objects.spinner, !running);
    lv_obj_set_hidden(objects.pause_btn, !running);
    set_k_buttons_visible(!running);
    lv_obj_set_disabled(objects.start, running || tank_empty);
    lv_obj_set_disabled(objects.stop, !running);
    sync_main_tab_buttons();
}

void update_zone_list()
{
    for (int i = 0; i < PUMP_AMOUNT; i++)
    {
        lv_obj_t *card = get_zone_card(i);
        lv_obj_t *zone_button = lv_obj_get_child(objects.zone_selection, i);
        // Первый дочерний объект строки быстрого запуска показывает время
        // зоны. Оно меняется на вкладке «Настройка зон», поэтому подпись
        // нужно обновлять вместе с видимостью строки.
        lv_obj_t *zone_info = lv_obj_get_child(zone_button, 0);
        if (zone_info != nullptr)
            lv_label_set_text_fmt(zone_info, "%lu мин", dw_time[i]);

        update_zone_card_time(i, dw_time[i]);
        lv_obj_set_hidden(card, dw_time[i] == 0);
        lv_obj_set_hidden(zone_button, dw_time[i] == 0);
    }
    update_zone_summary();
}

void update_zone_summary()
{
    const ZoneSummary summary = calculate_zone_summary(dw_time, pump_finished, k_dw_time);
    char buf[128];
    format_queue_summary(summary, buf, sizeof(buf));
    if (objects.zone_summary != nullptr)
        lv_label_set_text(objects.zone_summary, buf);
    if (objects.zone_times_summary != nullptr)
    {
        format_zone_summary(summary, buf, sizeof(buf), false);
        lv_label_set_text(objects.zone_times_summary, buf);
    }
    set_zone_program_summary(summary);
}

// Строка быстрого запуска одновременно показывает, участвует ли зона
// в текущей программе. Подпись хранится в user_data строки.
static void set_zone_button_in_program(lv_obj_t *zone_button, bool in_program)
{
    if (zone_button == nullptr)
        return;

    lv_obj_set_clickable(zone_button, !in_program);
    lv_obj_set_style_bg_opa(zone_button, in_program ? LOW_OPACITY : FULL_OPACITY, LV_PART_MAIN);
    lv_obj_t *label = (lv_obj_t *)lv_obj_get_user_data(zone_button);
    if (label != nullptr)
        lv_label_set_text_static(label, in_program ? "В программе" : "Полить");
}

void action_revert_display(lv_event_t *e)
{
    revert_display();
    save_setting("ROTATION", ROTATION);
    // Поворот меняет только ориентацию матрицы (0 ↔ 2), размеры экрана
    // остаются прежними. Пересоздавать LVGL-интерфейс не нужно: достаточно
    // перерисовать активный экран, сохранив все виджеты и введённые значения.
    lv_obj_invalidate(lv_screen_active());
}

void action_debug(lv_event_t *e)
{
    bool debug = lv_obj_is_checked(objects.debug);
    lv_obj_set_hidden(objects.debug_label, !debug);
    minutes = debug ? DEBUG_TIME_MINUTES : REAL_TIME_MINUTES;
}

void action_plant_food(lv_event_t *e)
{
    plant_food = lv_obj_is_checked(objects.plant_food);
    save_setting("plant_food", plant_food);
    update_zone_bar_styles();
}

void action_use_pult(lv_event_t *e)
{
    use_pult = lv_obj_is_checked(objects.pult);
    lv_obj_set_hidden(objects.esp_lora, !use_pult);
    save_setting("use_pult", use_pult);
}

void action_esp_lora_clicked(lv_event_t *e)
{
    esp_now = lv_obj_is_checked(objects.esp_now);
    lora = lv_obj_is_checked(objects.lora);
    save_setting("lora", lora);
    save_setting("esp_now", esp_now);
}

void action_bl_changed(lv_event_t *e)
{
    GFX_BL_VALUE = lv_slider_get_value(objects.bl);
    lv_label_set_text_fmt(objects.bl_value, "%lu%%", (unsigned long)brightness_to_percent(GFX_BL_VALUE));
    // Через общий контроллер, иначе он потеряет фактическое значение яркости
    display_set_brightness(GFX_BL_VALUE);
}

void action_bl_released(lv_event_t *e)
{
    GFX_BL_VALUE = lv_slider_get_value(objects.bl);
    lv_label_set_text_fmt(objects.bl_value, "%lu%%", (unsigned long)brightness_to_percent(GFX_BL_VALUE));
    save_setting("GFX_BL_VALUE", GFX_BL_VALUE);
}

void action_settings_cancel(lv_event_t *e)
{
    lv_obj_t *ta = lv_keyboard_get_textarea(objects.settings_kb);
    char buf[16];
    if (ta == objects.pause)
    {
        snprintf(buf, sizeof(buf), "%lu", water_pause);
        lv_textarea_set_text(objects.pause, buf);
    }
    else if (ta == objects.bl_idle)
    {
        snprintf(buf, sizeof(buf), "%lu", GFX_BL_TIME);
        lv_textarea_set_text(objects.bl_idle, buf);
    }
    lv_obj_set_hidden(objects.settings_kb, true);
    set_tab_clickable(objects.settings_tv, true);
}

void action_idle_time_focused(lv_event_t *e)
{
    lv_keyboard_set_textarea(objects.settings_kb, objects.bl_idle);
    lv_obj_set_hidden(objects.settings_kb, false);
    set_tab_clickable(objects.settings_tv, false);
    lv_textarea_set_cursor_pos(objects.bl_idle, LV_TEXTAREA_CURSOR_LAST);
}

void action_pause_released(lv_event_t *e)
{
    lv_keyboard_set_textarea(objects.settings_kb, objects.pause);
    lv_obj_set_hidden(objects.settings_kb, false);
    set_tab_clickable(objects.settings_tv, false);
    lv_textarea_set_cursor_pos(objects.pause, LV_TEXTAREA_CURSOR_LAST);
}

void action_pause_ready(lv_event_t *e)
{
    lv_obj_set_hidden(objects.settings_kb, true);
    set_tab_clickable(objects.settings_tv, true);
    const char *txt = lv_textarea_get_text(objects.pause);
    water_pause = (txt[0] == '\0') ? 0 : atol(txt);
    if (txt[0] == '\0' || water_pause < 10)
    {
        lv_textarea_set_text(objects.pause, "10");
        water_pause = 10;
    }
    save_setting("water_pause", water_pause);
}

void action_idle_time_unfocused(lv_event_t *e)
{
    lv_obj_set_hidden(objects.settings_kb, true);
    set_tab_clickable(objects.settings_tv, true);
    const char *txt = lv_textarea_get_text(objects.bl_idle);
    GFX_BL_TIME = (txt[0] == '\0') ? MIN_GFX_BL_TIME : atol(txt);
    if (GFX_BL_TIME < MIN_GFX_BL_TIME || (txt[0] == '\0'))
    {
        GFX_BL_TIME = MIN_GFX_BL_TIME;
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", MIN_GFX_BL_TIME);
        lv_textarea_set_text(objects.bl_idle, buf);
    }
    save_setting("GFX_BL_TIME", GFX_BL_TIME);
}

// Вспомогательная функция для расчета общего времени программы
void calculate_program_time()
{
    programm_time = 0;
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (dw_time[i] > 0 && pump_finished[i] == false)
        {
            programm_time += (uint64_t)dw_time[i] * MS_PER_SECOND * minutes * k_dw_time / 100;
        }
    }
}

void action_start(lv_event_t *e)
{
    if (tank_empty)
        return;
    start_time = millis();
    zoneTimer = millis();
    update_bars(true);
    set_active_zone_card(-1);

    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        pump_finished[i] = false;
        lv_bar_set_value(get_zone_bar(i), 0, LV_ANIM_OFF);
    }

    calculate_program_time();
    if (programm_time <= 0)
        return;

    hide_zone_program_result();

    program_progress_reset();
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (dw_time[i] > 0)
            program_progress_add_zone(i);
    }

    update_zone_summary();
    lv_bar_set_range(objects.prog_bar, 0, programm_time);
    // Программа могла быть запущена с пульта при открытой другой вкладке:
    // переходим на «Программу», чтобы не остаться на скрытой странице
    lv_tabview_set_active(objects.tabview, 0, LV_ANIM_OFF);
    set_ui_pumping_state(true);
    set_zone_program_running(true);
    lv_bar_set_value(objects.prog_bar, 0, LV_ANIM_OFF);
    log_add(LOG_INFO, "Старт программы");
    update_progress_status(true);
}

void action_stop(lv_event_t *e)
{
    handle_messages();
    const bool was_running = !lv_obj_is_hidden(objects.stop);
    const bool completed = was_running && program_progress_is_complete();
    const uint32_t program_zones_total = program_progress_total();

    uint32_t finished_zones = 0;
    uint32_t finished_minutes = 0;
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (!program_progress_zone_included(i) || !pump_finished[i])
            continue;
        ++finished_zones;
        finished_minutes += dw_time[i];
    }

    // Защита от невалидного current_zone (по умолчанию 255) до назначения зоны в periodTick()
    if (current_zone < PUMP_AMOUNT && !pump_finished[current_zone])
    {
        zone_off(current_zone);
        log_addf(LOG_WARN, "Зона %d: остановлена", current_zone + 1);
    }

    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        lv_obj_t *zone_button = lv_obj_get_child(objects.zone_selection, i);
        set_zone_button_in_program(zone_button, false);
        pump_finished[i] = true;
        if (pump_state[i] == SWITCH_LEVEL)
            pump_state[i] = !SWITCH_LEVEL;
    }
    now_pumping = false;
    set_active_zone_card(-1);
    // Остановка завершает и ручную паузу, иначе hand_paused останется
    // взведённым и автоматическая пауза при пустом баке перестанет работать.
    hand_paused = false;
    set_ui_pumping_state(false);
    update_tank_card(tank_empty, false);
    update_zone_list();
    set_zone_program_running(false);
    program_progress_reset();
    if (is_paused)
    {
        // Визуализация активного состояния
        lv_label_set_text(objects.pause_btn_label, "Пауза");
        lv_obj_set_style_bg_color(objects.pause_btn, lv_color_hex(0x263238), LV_PART_MAIN);
        lv_obj_remove_local_style_prop(objects.prog_bar, LV_STYLE_BG_COLOR, LV_PART_INDICATOR);
        is_paused = !is_paused;
    }
    log_add(LOG_INFO, "Программа остановлена");

    if (was_running)
        show_zone_program_result(completed,
                                 finished_zones,
                                 program_zones_total,
                                 scale_summary_minutes(finished_minutes, k_dw_time));
}

void action_log_open(lv_event_t *e)
{
    // Экран создаётся один раз: при повторном открытии используем готовый.
    if (objects.log == nullptr)
        create_screen_log();
    lv_obj_set_hidden(objects.log_clear_confirm, true);
    loadScreen(SCREEN_ID_LOG);
    log_screen_refresh();
}

void action_log_clear(lv_event_t *e)
{
    lv_obj_set_hidden(objects.log_clear_confirm, false);
}

void action_log_clear_confirm(lv_event_t *e)
{
    log_clear();
    log_add(LOG_INFO, "Журнал очищен");
    lv_obj_set_hidden(objects.log_clear_confirm, true);
    log_screen_refresh();
}

void action_log_clear_cancel(lv_event_t *e)
{
    lv_obj_set_hidden(objects.log_clear_confirm, true);
}

void action_log_back(lv_event_t *e)
{
    lv_obj_set_hidden(objects.log_clear_confirm, true);
    // auto_del = false: экран журнала остаётся в памяти, иначе objects.log
    // станет висячим указателем и повторное открытие упадёт.
    lv_screen_load_anim(objects.main, LV_SCREEN_LOAD_ANIM_OUT_RIGHT, SCREEN_ANIM_DURATION_MS, 0, false);
}

void action_pause_btn(lv_event_t *e)
{
    if (tank_empty)
        return;
    update_tank_card(false, false);
    is_paused = !is_paused;
    hand_paused = is_paused;
    is_paused ? program_pause() : program_resume();
    update_progress_status(true);
}

void save_k_dw_time()
{
    lv_label_set_text_fmt(objects.k_dw_time, "%lu", k_dw_time);
    save_setting("k_dw_time", k_dw_time);
    update_zone_summary();
}

void action_decrement_10(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT)
    {
        if (k_dw_time >= K_DW_STEP + MIN_K_DW_TIME)
            k_dw_time -= K_DW_STEP;
        else
            k_dw_time = MIN_K_DW_TIME;
        save_k_dw_time();
    }
}

void action_spinbox_decrement_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT)
    {
        if (k_dw_time > MIN_K_DW_TIME)
        {
            --k_dw_time;
            save_k_dw_time();
        }
    }
}

void action_increment_10(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT)
    {
        k_dw_time += K_DW_STEP;
        if (k_dw_time > MAX_K_DW_TIME)
            k_dw_time = MAX_K_DW_TIME;
        save_k_dw_time();
    }
}

void action_spinbox_increment_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT)
    {
        if (k_dw_time < MAX_K_DW_TIME)
        {
            ++k_dw_time;
            save_k_dw_time();
        }
    }
}

void action_k_reset(lv_event_t *e)
{
    k_dw_time = DEFAULT_K_DW_TIME;
    save_k_dw_time();
}

// Блокирует кнопки изменения подкормки на границах диапазона,
// чтобы визуально было понятно, куда дальше менять значение нельзя.
void update_pump_pct_buttons()
{
    if (objects.pump_pct_dec_btn == nullptr || objects.pump_pct_inc_btn == nullptr)
        return;

    lv_obj_set_disabled(objects.pump_pct_dec_btn, pump_active_pct <= MIN_PUMP_ACTIVE_PCT);
    lv_obj_set_disabled(objects.pump_pct_inc_btn, pump_active_pct >= MAX_PUMP_ACTIVE_PCT);
}

void action_pump_pct_dec(lv_event_t *e)
{
    if (pump_active_pct > MIN_PUMP_ACTIVE_PCT)
    {
        --pump_active_pct;
        lv_label_set_text_fmt(objects.pump_pct, "%lu%%", pump_active_pct);
        save_setting("pump_active_pct", pump_active_pct);
        update_pump_pct_buttons();
    }
}

void action_pump_pct_inc(lv_event_t *e)
{
    if (pump_active_pct < MAX_PUMP_ACTIVE_PCT)
    {
        ++pump_active_pct;
        lv_label_set_text_fmt(objects.pump_pct, "%lu%%", pump_active_pct);
        save_setting("pump_active_pct", pump_active_pct);
        update_pump_pct_buttons();
    }
}

void action_update_back(lv_event_t *e)
{
    lv_screen_load_anim(objects.main, LV_SCREEN_LOAD_ANIM_OUT_RIGHT, SCREEN_ANIM_DURATION_MS, 0, true);
}

void action_update_relay_back(lv_event_t *e)
{
    lv_screen_load_anim(objects.main, LV_SCREEN_LOAD_ANIM_OUT_RIGHT, SCREEN_ANIM_DURATION_MS, 0, true);
}

void action_update(lv_event_t *e)
{
    create_screen_update_selector();
    loadScreen(SCREEN_ID_UPDATE_SELECTOR);
}

void action_update_display(lv_event_t *e)
{
    // Во время OTA pump_loop() не выполняется, поэтому полив и насос
    // должны быть остановлены до запуска сервера обновления.
    if (now_pumping || is_paused)
        action_stop(NULL);
    if (pump_water_state)
        pump_off();

    ota_mode = true;
    if (pultTaskHandle != NULL)
        vTaskSuspend(pultTaskHandle);
    if (!ota_setup())
    {
        ota_mode = false;
        if (pultTaskHandle != NULL)
            vTaskResume(pultTaskHandle);
        log_add(LOG_ERROR, "OTA: точка доступа не запущена");
        return;
    }

    create_screen_update_display();
    loadScreen(SCREEN_ID_UPDATE_DISPLAY);
}

void action_update_relay(lv_event_t *e)
{
    create_screen_update_relay();
    lv_screen_load_anim(objects.update_relay, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
}

void action_update_relay_1(lv_event_t *e)
{
    send_root_command(255, false, 1);
}

void action_update_relay_2(lv_event_t *e)
{
    send_root_command(255, false, 2);
}

void action_zone_selected(lv_event_t *e)
{
    if (tank_empty || system_error_state)
    {
        // Показываем вкладку «Программа» с существующим предупреждением
        // о пустом баке или сообщением об ошибке связи.
        lv_tabview_set_active(objects.tabview, 0, LV_ANIM_OFF);
        return;
    }

    lv_obj_t *zone_button = lv_event_get_current_target_obj(e);
    int32_t zone_num = lv_obj_get_index(zone_button);

    const bool starting_program = lv_obj_is_hidden(objects.stop);
    if (starting_program)
    {
        hide_zone_program_result();
        program_progress_reset();
    }
    if (pump_finished[zone_num])
    {
        pump_finished[zone_num] = false;
        program_progress_add_zone((uint8_t)zone_num);
        set_zone_card_queued(zone_num);
    }
    set_zone_button_in_program(zone_button, true);

    if (starting_program)
    {
        start_time = millis();
        set_active_zone_card(-1);
        set_ui_pumping_state(true);
        lv_obj_set_hidden(objects.tab_1, false);
        sync_main_tab_buttons();

        for (byte i = 0; i < PUMP_AMOUNT; i++)
            lv_bar_set_value(get_zone_bar(i), 0, LV_ANIM_OFF);

        zoneTimer = millis();
    }

    calculate_program_time();
    update_zone_summary();
    set_zone_program_running(true);

    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        lv_obj_t *card = get_zone_card(i);
        // В быстром запуске показываем все зоны программы, включая уже
        // завершённые, чтобы их отметка не пропадала при добавлении новой зоны.
        const bool zone_in_program = program_progress_zone_included(i);
        lv_obj_set_hidden(card, !zone_in_program);
    }

    lv_bar_set_range(objects.prog_bar, 0, programm_time);
    update_progress_status(true);
}

void action_restart(lv_event_t *e)
{
    (void)e;
    ESP.restart();
}

namespace
{
    constexpr int TIME_INPUT_MAX_DIGITS = 2;
    constexpr uint32_t TIME_INPUT_MAX_MINUTES = 99;
    constexpr int TIME_INPUT_KEY_CLEAR = 10;
    constexpr int TIME_INPUT_KEY_BACKSPACE = 11;

    int time_input_zone = -1; // номер редактируемой зоны, -1 — окно закрыто
    char time_input_text[TIME_INPUT_MAX_DIGITS + 1] = "0";

    void update_time_input_value()
    {
        lv_label_set_text(objects.time_input_value, time_input_text);
    }
} // namespace

void action_input_cancel(lv_event_t *e)
{
    (void)e;
    time_input_zone = -1;
    lv_obj_set_hidden(objects.time_input_overlay, true);
}

void action_zone_time_clicked(lv_event_t *e)
{
    lv_obj_t *zone_btn = lv_event_get_current_target_obj(e);
    const int zone_num = (int)lv_obj_get_index(zone_btn);
    if (zone_num < 0 || zone_num >= PUMP_AMOUNT)
        return;

    time_input_zone = zone_num;

    const uint32_t minutes = dw_time[zone_num] > TIME_INPUT_MAX_MINUTES ? TIME_INPUT_MAX_MINUTES : dw_time[zone_num];
    snprintf(time_input_text, sizeof(time_input_text), "%lu", (unsigned long)minutes);
    update_time_input_value();
    lv_label_set_text_fmt(objects.time_input_title, "Зона %d", zone_num + 1);
    lv_obj_set_hidden(objects.time_input_overlay, false);
}

void action_time_input_key(lv_event_t *e)
{
    if (time_input_zone < 0)
        return;

    const int key = (int)(intptr_t)lv_event_get_user_data(e);
    const size_t len = strlen(time_input_text);

    if (key >= 0 && key <= 9)
    {
        // Первая цифра заменяет исходный ноль, далее число растёт до двух разрядов.
        if (len == 1 && time_input_text[0] == '0')
        {
            time_input_text[0] = (char)('0' + key);
        }
        else if (len < TIME_INPUT_MAX_DIGITS)
        {
            time_input_text[len] = (char)('0' + key);
            time_input_text[len + 1] = '\0';
        }
        else
        {
            return;
        }
    }
    else if (key == TIME_INPUT_KEY_CLEAR)
    {
        time_input_text[0] = '0';
        time_input_text[1] = '\0';
    }
    else if (key == TIME_INPUT_KEY_BACKSPACE)
    {
        if (len > 1)
            time_input_text[len - 1] = '\0';
        else
            time_input_text[0] = '0';
    }
    else
    {
        return;
    }

    update_time_input_value();
}

void action_input_done(lv_event_t *e)
{
    (void)e;
    if (time_input_zone < 0)
        return;

    const int zone_num = time_input_zone;
    time_input_zone = -1;

    lv_obj_set_hidden(objects.time_input_overlay, true);
    hide_zone_program_result();

    const uint32_t minutes = (uint32_t)strtoul(time_input_text, nullptr, 10);

    settings.begin("Settings", RW_MODE);
    dw_time[zone_num] = minutes;
    settings.putBytes("dw_time", dw_time, sizeof(dw_time));
    settings.end();

    lv_obj_t *zone_btn = lv_obj_get_child(objects.zone_times, zone_num);
    if (zone_btn != nullptr)
    {
        lv_obj_t *time_label = lv_obj_get_child(zone_btn, TIME_INPUT_INDEX);
        if (time_label != nullptr)
            lv_label_set_text_fmt(time_label, "%lu мин", (unsigned long)minutes);
        lv_obj_set_style_bg_opa(zone_btn, minutes == 0 ? LOW_OPACITY : FULL_OPACITY, LV_PART_MAIN);
    }

    update_zone_list();
}
