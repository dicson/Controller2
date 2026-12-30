#include <lvgl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "instruction.h"
#include "zone_summary.h"
#include "zone_widgets.h"
#include "ui/actions.h"
#include "ui/screens.h"
#include "ui/ui.h"
#include "ui/zones.h"

namespace {

constexpr int SCREEN_WIDTH = 800;
constexpr int SCREEN_HEIGHT = 480;

uint16_t framebuffer[SCREEN_WIDTH * SCREEN_HEIGHT] __attribute__((aligned(64)));

struct DemoZone {
    int index;
    uint32_t minutes;
    int progress;
};

constexpr DemoZone DEMO_ZONES[] = {
    {0, 15, 100},
    {1, 10, 65},
    {2, 5, 25},
    {3, 20, 0},
    {4, 8, 80},
    {5, 12, 40},
};

void stub_action(lv_event_t *e)
{
    (void)e;
}

}  // namespace

/* Data used by the generated zone widgets. These are demo values, not the
 * contents of the controller's NVS. */
uint32_t dw_time[PUMP_AMOUNT];
bool pump_finished[PUMP_AMOUNT];

/*
 * The generated screens reference these callbacks. A static preview cannot
 * execute them without the rest of the firmware, so they are all no-ops here.
 */
extern "C" {
#define ACTION_STUB(name) void name(lv_event_t *e) { stub_action(e); }

ACTION_STUB(action_bl_changed)
ACTION_STUB(action_bl_released)
ACTION_STUB(action_input_done)
ACTION_STUB(action_idle_time_focused)
ACTION_STUB(action_idle_time_unfocused)
ACTION_STUB(action_start)
ACTION_STUB(action_stop)
ACTION_STUB(action_debug)
ACTION_STUB(action_pause_ready)
ACTION_STUB(action_pause_released)
ACTION_STUB(action_spinbox_decrement_event_cb)
ACTION_STUB(action_spinbox_increment_event_cb)
ACTION_STUB(action_k_reset)
ACTION_STUB(action_update)
ACTION_STUB(action_zone_selected)
ACTION_STUB(action_zone_time_clicked)
ACTION_STUB(action_update_display)
ACTION_STUB(action_update_relay)
ACTION_STUB(action_update_back)
ACTION_STUB(action_update_relay_1)
ACTION_STUB(action_update_relay_back)
ACTION_STUB(action_use_pult)
ACTION_STUB(action_decrement_10)
ACTION_STUB(action_increment_10)
ACTION_STUB(action_esp_lora_clicked)
ACTION_STUB(action_revert_display)
ACTION_STUB(action_update_relay_2)
ACTION_STUB(action_pump_sensor_clicked)
ACTION_STUB(action_plant_food)
ACTION_STUB(action_pause_btn)
ACTION_STUB(action_pump_pct_dec)
ACTION_STUB(action_pump_pct_inc)
ACTION_STUB(action_log_open)
ACTION_STUB(action_log_clear)
ACTION_STUB(action_log_clear_confirm)
ACTION_STUB(action_log_clear_cancel)
ACTION_STUB(action_log_back)
ACTION_STUB(action_input_cancel)
ACTION_STUB(action_time_input_key)
ACTION_STUB(action_settings_cancel)

#undef ACTION_STUB
}

void action_restart(lv_event_t *e)
{
    stub_action(e);
}

namespace {

uint32_t sim_tick(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint32_t>(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;
    (void)px_map;
    /* Full-screen mode renders directly into framebuffer. */
    lv_display_flush_ready(disp);
}

/**
 * Adds the widgets that the firmware creates in fill_widgets(): zone cards,
 * quick-start buttons, zone time buttons and the zone summary. Static values
 * are filled in to make the preview representative.
 */
void prepare_main_screen(bool demo_zones)
{
    if (demo_zones) {
        for (const DemoZone &zone : DEMO_ZONES)
            dw_time[zone.index] = zone.minutes;
    }

    if (!demo_zones) {
        memset(dw_time, 0, sizeof(dw_time));
    }
    lv_slider_set_value(objects.bl, DEFAULT_GFX_BL_VALUE, LV_ANIM_OFF);
    lv_label_set_text_fmt(objects.bl_value, "%lu%%", (unsigned long)brightness_to_percent(DEFAULT_GFX_BL_VALUE));
    lv_textarea_set_text(objects.bl_idle, "30");
    lv_textarea_set_text(objects.pause, "180");
    lv_label_set_text_fmt(objects.k_dw_time, "%d", DEFAULT_K_DW_TIME);
    lv_label_set_text_fmt(objects.pump_pct, "%d%%", DEFAULT_PUMP_ACTIVE_PCT);
    lv_label_set_text(objects.version, VERSION);

    create_instruction_widgets();
    create_zones_widgets();

    const ZoneSummary summary = calculate_zone_summary(dw_time, pump_finished, DEFAULT_K_DW_TIME);
    char summary_buf[128];
    format_queue_summary(summary, summary_buf, sizeof(summary_buf));
    lv_label_set_text(objects.zone_summary, summary_buf);
    format_zone_summary(summary, summary_buf, sizeof(summary_buf), false);
    lv_label_set_text(objects.zone_times_summary, summary_buf);
    set_zone_program_summary(summary);

    for (int i = 0; i < PUMP_AMOUNT; ++i) {
        lv_obj_t *card = get_zone_card(i);
        lv_obj_t *quick_start = lv_obj_get_child(objects.zone_selection, i);
        const bool present = dw_time[i] != 0;

        lv_obj_set_hidden(card, !present);
        lv_obj_set_hidden(quick_start, !present);
        if (!present)
            continue;

        for (const DemoZone &zone : DEMO_ZONES) {
            if (zone.index == i) {
                lv_bar_set_value(get_zone_bar(i), zone.progress, LV_ANIM_OFF);
                break;
            }
        }
    }
}

/* Mirror fill_widgets()/actions.cpp state changes for preview scenes. */
void sync_main_tab_buttons()
{
    static const int tab_indices[] = {1, 2, 3};
    lv_obj_t *pages[] = {objects.tab_1, objects.tab_2, objects.tab_settings};
    for (size_t i = 0; i < sizeof(tab_indices) / sizeof(tab_indices[0]); ++i) {
        lv_obj_t *btn = lv_tabview_get_tab_button(objects.tabview, tab_indices[i]);
        if (btn)
            lv_obj_set_hidden(btn, lv_obj_is_hidden(pages[i]));
    }
}

void set_k_buttons_visible(bool visible)
{
    lv_obj_set_hidden(objects.button10, !visible);
    lv_obj_set_hidden(objects.button_10, !visible);
    lv_obj_set_hidden(objects.button_dec, !visible);
    lv_obj_set_hidden(objects.button_inc, !visible);
    lv_obj_set_hidden(objects.button_reset, !visible);
}

void apply_pumping_ui_state(bool running)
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
    lv_obj_set_disabled(objects.start, running);
    lv_obj_set_disabled(objects.stop, !running);
    sync_main_tab_buttons();
}

/**
 * Shows an irrigation program in progress: zone 1 is finished, zone 2 is
 * pumping at 40%, and the remaining configured zones are waiting in queue.
 */
void prepare_pumping_screen(bool demo_zones, bool waiting_for_water = false)
{
    if (!demo_zones)
        return;

    for (int i = 0; i < PUMP_AMOUNT; ++i)
        pump_finished[i] = true;
    for (const DemoZone &zone : DEMO_ZONES)
        pump_finished[zone.index] = false;
    pump_finished[0] = true; // first zone already watered

    const ZoneSummary summary = calculate_zone_summary(dw_time, pump_finished, DEFAULT_K_DW_TIME);
    char buf[128];
    format_queue_summary(summary, buf, sizeof(buf));
    lv_label_set_text(objects.zone_summary, buf);
    set_zone_program_summary(summary);
    set_zone_program_running(true);

    uint32_t program_ms = 0;
    uint32_t elapsed_ms = 0;
    uint32_t finished_zones = 0;
    bool has_active_zone = false;
    for (const DemoZone &zone : DEMO_ZONES) {
        const uint32_t zone_ms = zone.minutes * 60u * 1000u;
        program_ms += zone_ms;

        int progress = 0;
        if (zone.index == 0) {
            progress = 100;
            ++finished_zones;
            elapsed_ms += zone_ms;
            set_zone_card_finished(zone.index);
        } else if (zone.index == 1) {
            progress = 40;
            has_active_zone = true;
            elapsed_ms += zone_ms * progress / 100;
            set_active_zone_card(zone.index);
            const uint32_t zone_remaining_ms = zone_ms - zone_ms * progress / 100;
            update_zone_card_remaining(zone.index, zone_remaining_ms);
        }
        lv_bar_set_value(get_zone_bar(zone.index), progress, LV_ANIM_OFF);
    }

    const uint32_t remaining_ms = program_ms > elapsed_ms ? program_ms - elapsed_ms : 0;
    const uint32_t remaining_seconds = remaining_ms / 1000;
    const uint32_t hours = remaining_seconds / 3600;
    const uint32_t minutes = (remaining_seconds / 60) % 60;
    const uint32_t seconds = remaining_seconds % 60;
    char remaining[16];
    std::snprintf(remaining, sizeof(remaining), "%lu:%02lu:%02lu",
                  (unsigned long)hours, (unsigned long)minutes, (unsigned long)seconds);
    char status[64];
    if (waiting_for_water) {
        std::snprintf(status, sizeof(status), "Ждём воду | зона 2 | осталось %s", remaining);
    } else {
        std::snprintf(status, sizeof(status), "Зона 2 | осталось %s", remaining);
    }
    lv_label_set_text(objects.bar_label, status);
    lv_bar_set_range(objects.prog_bar, 0, program_ms);
    lv_bar_set_value(objects.prog_bar, elapsed_ms, LV_ANIM_OFF);

    const uint32_t active_position = finished_zones + (has_active_zone ? 1u : 0u);
    const uint32_t remaining_minutes = remaining_minutes_ceil(remaining_ms);
    update_zone_program_progress(
        waiting_for_water ? ZoneProgramState::WaitingForWater : ZoneProgramState::Running,
        active_position, summary.configured, remaining_minutes);

    lv_tabview_set_active(objects.tabview, 0, LV_ANIM_OFF);
    apply_pumping_ui_state(true);
}

void prepare_tank_empty_scene()
{
    lv_tabview_set_active(objects.tabview, 0, LV_ANIM_OFF);
    lv_obj_set_disabled(objects.start, true);
    lv_obj_set_hidden(objects.tank, false);
    lv_obj_set_hidden(objects.tank_refill_label, true);
    lv_obj_set_hidden(objects.tank_progress_row, true);
}

/**
 * Mirrors handle_tank_pause() / program_pause(): the active zone is paused
 * because the tank is empty, and the refill timer is shown.
 */
void prepare_tank_pause_scene(bool demo_zones)
{
    if (!demo_zones)
        return;

    prepare_pumping_screen(true, true);

    lv_label_set_text(objects.pause_btn_label, "Продолжить");
    lv_obj_set_style_bg_color(objects.pause_btn, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(objects.prog_bar, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_INDICATOR);
    lv_obj_set_disabled(objects.pause_btn, true);

    lv_obj_set_hidden(objects.tank, false);
    lv_obj_set_hidden(objects.tank_refill_label, false);
    lv_obj_set_hidden(objects.tank_progress_row, false);

    const uint32_t pause_ms = static_cast<uint32_t>(DEFAULT_WATER_PAUSE) * MS_PER_SECOND * REAL_TIME_MINUTES;
    const uint32_t pause_pass = pause_ms / 3;
    const uint32_t remaining_ms = pause_ms - pause_pass;
    const uint32_t remaining_seconds = remaining_ms / 1000;
    lv_label_set_text_fmt(objects.tank_time, "%lu:%02lu:%02lu",
                          (unsigned long)(remaining_seconds / 3600),
                          (unsigned long)((remaining_seconds / 60) % 60),
                          (unsigned long)(remaining_seconds % 60));
    lv_bar_set_range(objects.pause_bar, 0, pause_ms);
    lv_bar_set_value(objects.pause_bar, pause_pass, LV_ANIM_OFF);
}

void prepare_comm_error_scene(bool demo_zones)
{
    prepare_pumping_screen(demo_zones);

    show_comm_error_card("реле 1");
    lv_obj_set_hidden(objects.stop, true);
}

void prepare_time_input_scene()
{
    lv_tabview_set_active(objects.tabview, 2, LV_ANIM_OFF);

    lv_label_set_text(objects.time_input_title, "Зона 2");
    lv_label_set_text(objects.time_input_value, "10");
    lv_obj_set_hidden(objects.time_input_overlay, false);
}

void prepare_program_status_scene(bool completed)
{
    lv_tabview_set_active(objects.tabview, 0, LV_ANIM_OFF);
    if (completed)
        show_zone_program_status(true, 6, 6, 70);
    else
        show_zone_program_status(false, 2, 6, 25);
}

lv_obj_t *screen_object(enum ScreensEnum screen)
{
    switch (screen) {
    case SCREEN_ID_MAIN:
        return objects.main;
    case SCREEN_ID_UPDATE_DISPLAY:
        return objects.update_display;
    case SCREEN_ID_UPDATE_SELECTOR:
        return objects.update_selector;
    case SCREEN_ID_UPDATE_RELAY:
        return objects.update_relay;
    case SCREEN_ID_LOG:
        return objects.log;
    default:
        return nullptr;
    }
}

bool parse_screen(const char *name, enum ScreensEnum &screen)
{
    if (std::strcmp(name, "main") == 0)
        screen = SCREEN_ID_MAIN;
    else if (std::strcmp(name, "update_display") == 0)
        screen = SCREEN_ID_UPDATE_DISPLAY;
    else if (std::strcmp(name, "update_selector") == 0)
        screen = SCREEN_ID_UPDATE_SELECTOR;
    else if (std::strcmp(name, "update_relay") == 0)
        screen = SCREEN_ID_UPDATE_RELAY;
    else if (std::strcmp(name, "log") == 0)
        screen = SCREEN_ID_LOG;
    else
        return false;
    return true;
}

bool write_ppm(const char *path)
{
    FILE *file = std::fopen(path, "wb");
    if (!file) {
        std::fprintf(stderr, "cannot create %s\n", path);
        return false;
    }

    std::fprintf(file, "P6\n%d %d\n255\n", SCREEN_WIDTH, SCREEN_HEIGHT);
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        for (int x = 0; x < SCREEN_WIDTH; ++x) {
            const uint16_t pixel = framebuffer[y * SCREEN_WIDTH + x];
            const unsigned char rgb[3] = {
                static_cast<unsigned char>(((pixel >> 11) & 0x1f) * 255 / 31),
                static_cast<unsigned char>(((pixel >> 5) & 0x3f) * 255 / 63),
                static_cast<unsigned char>((pixel & 0x1f) * 255 / 31),
            };
            std::fwrite(rgb, 1, sizeof(rgb), file);
        }
    }

    std::fclose(file);
    return true;
}

void print_usage(const char *name)
{
    std::fprintf(stderr,
                 "usage: %s <screen> <output.ppm> [--tab N] [--subtab N] [--empty-zones] "
                 "[--clear-confirm] [--pumping] [--tank-empty] [--tank-pause] [--comm-error] "
                 "[--time-input] [--program-finished] [--program-stopped]\n"
                 "screens: main, update_display, update_selector, update_relay, log\n",
                 name);
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc < 3) {
        print_usage(argv[0]);
        return 2;
    }

    const char *screen_name = argv[1];
    const char *output = argv[2];
    int tab = 0;
    int subtab = 0;
    bool demo_zones = true;
    bool clear_confirm = false;
    bool pumping = false;
    bool tank_empty = false;
    bool tank_pause = false;
    bool comm_error = false;
    bool time_input_open = false;
    bool program_finished = false;
    bool program_stopped = false;

    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "--tab") == 0 && i + 1 < argc) {
            tab = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--subtab") == 0 && i + 1 < argc) {
            subtab = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--empty-zones") == 0) {
            demo_zones = false;
        } else if (std::strcmp(argv[i], "--clear-confirm") == 0) {
            clear_confirm = true;
        } else if (std::strcmp(argv[i], "--pumping") == 0) {
            pumping = true;
        } else if (std::strcmp(argv[i], "--tank-empty") == 0) {
            tank_empty = true;
        } else if (std::strcmp(argv[i], "--tank-pause") == 0) {
            tank_pause = true;
        } else if (std::strcmp(argv[i], "--comm-error") == 0) {
            comm_error = true;
        } else if (std::strcmp(argv[i], "--time-input") == 0) {
            time_input_open = true;
        } else if (std::strcmp(argv[i], "--program-finished") == 0) {
            program_finished = true;
        } else if (std::strcmp(argv[i], "--program-stopped") == 0) {
            program_stopped = true;
        } else {
            print_usage(argv[0]);
            return 2;
        }
    }

    enum ScreensEnum screen;
    if (!parse_screen(screen_name, screen)) {
        std::fprintf(stderr, "unknown screen: %s\n", screen_name);
        print_usage(argv[0]);
        return 2;
    }

    lv_init();
    lv_tick_set_cb(sim_tick);

    lv_display_t *display = lv_display_create(SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, framebuffer, nullptr, sizeof(framebuffer),
                           LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush_cb);

    /* create_screens() initializes the theme and creates the main screen. */
    create_screens();
    if (screen != SCREEN_ID_MAIN)
        create_screen_by_id(screen);

    if (screen == SCREEN_ID_MAIN) {
        prepare_main_screen(demo_zones);
        if (tab >= 0)
            lv_tabview_set_active(objects.tabview, tab, LV_ANIM_OFF);
        if (tab == 3 && subtab >= 0)
            lv_tabview_set_active(objects.settings_tv, subtab, LV_ANIM_OFF);
        if (pumping)
            prepare_pumping_screen(demo_zones);
        if (tank_empty)
            prepare_tank_empty_scene();
        if (tank_pause)
            prepare_tank_pause_scene(demo_zones);
        if (comm_error)
            prepare_comm_error_scene(demo_zones);
        if (time_input_open)
            prepare_time_input_scene();
        if (program_finished)
            prepare_program_status_scene(true);
        if (program_stopped)
            prepare_program_status_scene(false);
    }
    if (screen == SCREEN_ID_LOG && clear_confirm)
        lv_obj_set_hidden(objects.log_clear_confirm, false);

    lv_obj_t *screen_obj = screen_object(screen);
    if (!screen_obj) {
        std::fprintf(stderr, "screen was not created: %s\n", screen_name);
        return 1;
    }
    lv_screen_load(screen_obj);
    lv_obj_update_layout(screen_obj);

    /* Let LVGL settle pending timers and perform a full render. */
    for (int i = 0; i < 5; ++i)
        lv_timer_handler();
    lv_refr_now(display);

    if (!write_ppm(output))
        return 1;

    return 0;
}
