#include <lvgl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "instruction_text.h"
#include "zone_summary.h"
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
ACTION_STUB(action_settings_cancel)

#undef ACTION_STUB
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
 * Adds the widgets that the firmware creates in fill_widgets(): zone bars,
 * quick-start buttons, zone time buttons and the zone legend. Static values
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

    lv_label_set_text_static(objects.instruction_text, instruction_text);
    create_zones_widgets();

    const ZoneSummary summary = calculate_zone_summary(dw_time, pump_finished, DEFAULT_K_DW_TIME);
    char summary_buf[128];
    format_queue_summary(summary, summary_buf, sizeof(summary_buf));
    lv_label_set_text(objects.zone_summary, summary_buf);
    format_zone_summary(summary, summary_buf, sizeof(summary_buf), true);
    set_zone_program_summary_text(summary_buf);

    for (int i = 0; i < PUMP_AMOUNT; ++i) {
        lv_obj_t *bar = lv_obj_get_child(objects.bars_panel, i);
        lv_obj_t *quick_start = lv_obj_get_child(objects.zone_selection, i);
        const bool present = dw_time[i] != 0;

        lv_obj_set_hidden(bar, !present);
        lv_obj_set_hidden(quick_start, !present);
        if (!present)
            continue;

        for (const DemoZone &zone : DEMO_ZONES) {
            if (zone.index == i) {
                lv_bar_set_value(bar, zone.progress, LV_ANIM_OFF);
                break;
            }
        }
    }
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
                 "usage: %s <screen> <output.ppm> [--tab N] [--subtab N] [--empty-zones] [--clear-confirm]\n"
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

    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "--tab") == 0 && i + 1 < argc) {
            tab = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--subtab") == 0 && i + 1 < argc) {
            subtab = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--empty-zones") == 0) {
            demo_zones = false;
        } else if (std::strcmp(argv[i], "--clear-confirm") == 0) {
            clear_confirm = true;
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
