#include <lvgl.h>
#include "constants.h"
#include "screens.h"
#include "fonts.h"
#include "styles.h"
#include "actions.h"
#include "lv_cpp_utils.h"
#include "zone_summary.h"
#include "zone_widgets.h"

extern uint32_t dw_time[PUMP_AMOUNT]; // время полива грязной водой

namespace {

constexpr uint32_t ZONE_PANEL_BG = 0x0C1216;
constexpr uint32_t ZONE_PANEL_BORDER = 0x22313A;
constexpr uint32_t ZONE_CARD_BG = 0x142026;
constexpr uint32_t ZONE_CARD_BORDER = 0x273B46;
constexpr uint32_t ZONE_CARD_ACTIVE_BG = 0x19303B;
constexpr uint32_t ZONE_CARD_ACTIVE_BORDER = 0x42A5F5;
constexpr uint32_t ZONE_CARD_TEXT_MUTED = 0x9FB3BD;
constexpr uint32_t ZONE_CARD_EMPTY_HINT = 0x78909C;
constexpr uint32_t ZONE_BAR_TRACK = 0x263238;

constexpr int ZONE_CARD_WIDTH = 182;
constexpr int ZONE_CARD_HEIGHT = 34;
constexpr int ZONE_CARD_GAP_ROW = 6;
constexpr int ZONE_CARD_GAP_COLUMN = 8;

lv_obj_t *zone_cards[PUMP_AMOUNT];
lv_obj_t *zone_bars[PUMP_AMOUNT];
lv_obj_t *zone_time_labels[PUMP_AMOUNT];

lv_obj_t *zone_program_summary = nullptr;
lv_obj_t *zone_summary_count_caption = nullptr;
lv_obj_t *zone_summary_time_caption = nullptr;
lv_obj_t *zone_summary_count = nullptr;
lv_obj_t *zone_summary_time = nullptr;
lv_obj_t *zone_empty_hint = nullptr;

ZoneSummary zone_summary_cache{};
bool zone_program_running = false;
ZoneProgramState zone_program_state = ZoneProgramState::Running;
uint32_t zone_progress_position = 0;
uint32_t zone_progress_total = 0;
uint32_t zone_progress_remaining_minutes = 0;

int active_zone_card = -1;

lv_obj_t *create_plain_container(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

lv_obj_t *create_zone_number_badge_sized(lv_obj_t *parent, int number, int x, int y, int size)
{
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_pos(badge, x, y);
    lv_obj_set_size(badge, size, size);
    lv_obj_set_style_bg_color(badge, lv_color_hex(0x0d3b25), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(badge, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(badge, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(badge, 70, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(badge, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(badge, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(badge, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollable(badge, false);
    lv_obj_set_clickable(badge, false);

    lv_obj_t *label = lv_label_create(badge);
    lv_obj_set_size(label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_align(label, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, &ui_font_ubuntu_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(label, "%d", number);
    return badge;
}

// Небольшой цветовой образец с подписью для легенды в заголовке панели.
void create_zone_legend_entry(lv_obj_t *parent, uint32_t color, const char *text)
{
    lv_obj_t *entry = create_plain_container(parent);
    lv_obj_set_size(entry, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_layout(entry, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(entry, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(entry, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(entry, 5, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *swatch = lv_obj_create(entry);
    lv_obj_set_size(swatch, 12, 12);
    lv_obj_set_style_bg_color(swatch, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(swatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(swatch, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(swatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(swatch, false);
    lv_obj_set_scrollable(swatch, false);

    lv_obj_t *label = lv_label_create(entry);
    lv_obj_set_size(label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(label, lv_color_hex(ZONE_CARD_TEXT_MUTED), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(label, text);
    lv_obj_set_clickable(label, false);
    lv_obj_set_scrollable(label, false);
}

// Статистика в заголовке: приглушённая подпись и значение под ней.
lv_obj_t *create_program_stat(lv_obj_t *parent,
                              const char *caption,
                              uint32_t value_color,
                              lv_obj_t **caption_out,
                              lv_obj_t **value_out)
{
    lv_obj_t *block = create_plain_container(parent);
    lv_obj_set_size(block, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_layout(block, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(block, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(block, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(block, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *caption_label = lv_label_create(block);
    lv_obj_set_size(caption_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(caption_label, lv_color_hex(ZONE_CARD_TEXT_MUTED), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(caption_label, caption);
    *caption_out = caption_label;

    lv_obj_t *value_label = lv_label_create(block);
    lv_obj_set_size(value_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(value_label, lv_color_hex(value_color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(value_label, "0");
    *value_out = value_label;
    return block;
}

const char *program_state_caption(ZoneProgramState state)
{
    switch (state)
    {
    case ZoneProgramState::Paused:
        return "Пауза";
    case ZoneProgramState::WaitingForWater:
        return "Ждём воду";
    case ZoneProgramState::Running:
    default:
        return "В работе";
    }
}

void render_zone_program_header()
{
    if (zone_summary_count == nullptr || zone_summary_time == nullptr)
        return;

    if (zone_program_running)
    {
        lv_label_set_text_static(zone_summary_count_caption, program_state_caption(zone_program_state));
        char position_buf[24];
        snprintf(position_buf, sizeof(position_buf), "%lu из %lu",
                 (unsigned long)zone_progress_position,
                 (unsigned long)zone_progress_total);
        lv_label_set_text(zone_summary_count, position_buf);

        lv_label_set_text_static(zone_summary_time_caption, "Осталось");
        char remaining_buf[32];
        format_duration_minutes(zone_progress_remaining_minutes, remaining_buf, sizeof(remaining_buf));
        lv_label_set_text(zone_summary_time, remaining_buf);
        return;
    }

    lv_label_set_text_static(zone_summary_count_caption, "Настроено");
    char count_buf[24];
    format_zone_count(zone_summary_cache.configured, count_buf, sizeof(count_buf));
    lv_label_set_text(zone_summary_count, count_buf);

    lv_label_set_text_static(zone_summary_time_caption, "Общее время");
    char time_buf[32];
    format_duration_minutes(zone_summary_cache.total_minutes, time_buf, sizeof(time_buf));
    lv_label_set_text(zone_summary_time, time_buf);
}

void create_zone_program_header(lv_obj_t *parent)
{
    lv_obj_t *header = create_plain_container(parent);
    lv_obj_set_width(header, LV_PCT(100));
    lv_obj_set_height(header, 58);
    lv_obj_set_style_pad_left(header, 16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(header, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(header, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(header, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(header, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(header, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(header, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(header, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_track_place(header, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(header, 8, LV_PART_MAIN | LV_STATE_DEFAULT);

    zone_program_summary = create_plain_container(header);
    lv_obj_set_size(zone_program_summary, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_layout(zone_program_summary, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(zone_program_summary, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(zone_program_summary, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(zone_program_summary, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(zone_program_summary, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
    create_program_stat(zone_program_summary, "Настроено", 0xffffff,
                        &zone_summary_count_caption, &zone_summary_count);
    create_program_stat(zone_program_summary, "Общее время", 0x42a5f5,
                        &zone_summary_time_caption, &zone_summary_time);

    lv_obj_t *spacer = create_plain_container(header);
    lv_obj_set_height(spacer, 1);
    lv_obj_set_flex_grow(spacer, 1);

    lv_obj_t *legend = create_plain_container(header);
    lv_obj_set_size(legend, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_layout(legend, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(legend, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(legend, LV_FLEX_ALIGN_END, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(legend, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(legend, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    create_zone_legend_entry(legend, ZONE_BAR_COLOR_IDLE, "Полив");
    create_zone_legend_entry(legend, ZONE_BAR_COLOR_DW, "Подкормка");
}

void create_zone_card(lv_obj_t *grid, int index)
{
    lv_obj_t *card = lv_obj_create(grid);
    zone_cards[index] = card;
    lv_obj_set_size(card, ZONE_CARD_WIDTH, ZONE_CARD_HEIGHT);
    lv_obj_set_style_bg_color(card, lv_color_hex(ZONE_CARD_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(card, lv_color_hex(ZONE_CARD_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(card, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_clickable(card, false);
    lv_obj_set_scrollable(card, false);
    lv_obj_set_hidden(card, true);

    lv_obj_t *title = lv_label_create(card);
    lv_obj_set_pos(title, 10, 1);
    lv_obj_set_size(title, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xeceff1), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(title, "Зона %d", index + 1);
    lv_obj_set_clickable(title, false);
    lv_obj_set_scrollable(title, false);

    lv_obj_t *time_label = lv_label_create(card);
    lv_obj_align(time_label, LV_ALIGN_TOP_RIGHT, -8, 1);
    lv_obj_set_size(time_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(time_label, lv_color_hex(ZONE_CARD_TEXT_MUTED), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(time_label, "%lu мин", (unsigned long)dw_time[index]);
    zone_time_labels[index] = time_label;
    lv_obj_set_clickable(time_label, false);
    lv_obj_set_scrollable(time_label, false);

    lv_obj_t *bar = lv_bar_create(card);
    zone_bars[index] = bar;
    lv_obj_set_pos(bar, 10, ZONE_CARD_HEIGHT - 8);
    lv_obj_set_size(bar, ZONE_CARD_WIDTH - 20, 5);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, lv_color_hex(ZONE_BAR_TRACK), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(bar, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(bar, lv_color_hex(ZONE_BAR_COLOR_IDLE), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(bar, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_clickable(bar, false);
    lv_obj_set_scrollable(bar, false);
}

} // namespace

lv_obj_t *get_zone_bar(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return nullptr;
    return zone_bars[zone];
}

lv_obj_t *get_zone_card(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return nullptr;
    return zone_cards[zone];
}

void update_zone_card_time(int zone, uint32_t minutes)
{
    if (zone < 0 || zone >= PUMP_AMOUNT || zone_time_labels[zone] == nullptr)
        return;
    lv_label_set_text_fmt(zone_time_labels[zone], "%lu мин", (unsigned long)minutes);
}

void set_active_zone_card(int zone)
{
    if (zone == active_zone_card)
        return;

    if (active_zone_card >= 0 && active_zone_card < PUMP_AMOUNT)
    {
        lv_obj_t *previous = zone_cards[active_zone_card];
        if (previous != nullptr)
        {
            lv_obj_set_style_bg_color(previous, lv_color_hex(ZONE_CARD_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(previous, lv_color_hex(ZONE_CARD_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    active_zone_card = (zone >= 0 && zone < PUMP_AMOUNT) ? zone : -1;
    if (active_zone_card >= 0 && zone_cards[active_zone_card] != nullptr)
    {
        lv_obj_t *current = zone_cards[active_zone_card];
        lv_obj_set_style_bg_color(current, lv_color_hex(ZONE_CARD_ACTIVE_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(current, lv_color_hex(ZONE_CARD_ACTIVE_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
        // При большом числе зон прокручиваем сетку к текущей зоне.
        lv_obj_scroll_to_view(current, LV_ANIM_OFF);
    }
}

void set_zone_program_summary(const ZoneSummary &summary)
{
    zone_summary_cache = summary;
    if (zone_empty_hint != nullptr)
        lv_obj_set_hidden(zone_empty_hint, summary.configured != 0);
    if (!zone_program_running)
        render_zone_program_header();
}

void set_zone_program_running(bool running)
{
    if (zone_program_running == running)
        return;
    zone_program_running = running;
    render_zone_program_header();
}

void update_zone_program_progress(ZoneProgramState state,
                                  uint32_t position,
                                  uint32_t total,
                                  uint32_t remaining_minutes)
{
    zone_program_state = state;
    zone_progress_position = position;
    zone_progress_total = total;
    zone_progress_remaining_minutes = remaining_minutes;
    if (zone_program_running)
        render_zone_program_header();
}

// Приводит правые панели главного экрана к палитре левой панели.
void style_zone_panel(lv_obj_t *panel)
{
    if (panel == nullptr)
        return;
    lv_obj_set_style_bg_color(panel, lv_color_hex(ZONE_PANEL_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(ZONE_PANEL_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void show_comm_error_card(const char *relay_name)
{
    if (objects.message_box_title != nullptr && relay_name != nullptr)
        lv_label_set_text_fmt(objects.message_box_title, "Связь потеряна: %s", relay_name);
    if (objects.message_box != nullptr)
        lv_obj_set_hidden(objects.message_box, false);
}

void create_zone_bars()
{
    lv_obj_t *parent_obj = objects.bars_panel;

    // Внешняя панель: заголовок со сводкой и легендой, под ним сетка карточек.
    lv_obj_set_style_bg_color(parent_obj, lv_color_hex(ZONE_PANEL_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(parent_obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(parent_obj, lv_color_hex(ZONE_PANEL_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(parent_obj, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(parent_obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(parent_obj, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(parent_obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(parent_obj, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(parent_obj, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(parent_obj, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(parent_obj, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_track_place(parent_obj, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(parent_obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(parent_obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollable(parent_obj, false);

    create_zone_program_header(parent_obj);

    lv_obj_t *grid = lv_obj_create(parent_obj);
    lv_obj_set_width(grid, LV_PCT(100));
    lv_obj_set_flex_grow(grid, 1);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(grid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(grid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(grid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(grid, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(grid, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(grid, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(grid, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(grid, ZONE_CARD_GAP_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(grid, ZONE_CARD_GAP_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(grid, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(grid, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_cross_place(grid, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_track_place(grid, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollable(grid, true);
    lv_obj_set_scroll_dir(grid, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(grid, LV_SCROLLBAR_MODE_AUTO);

    for (int i = 0; i < PUMP_AMOUNT; i++)
        create_zone_card(grid, i);

    zone_empty_hint = lv_label_create(parent_obj);
    lv_obj_set_size(zone_empty_hint, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(zone_empty_hint, lv_color_hex(ZONE_CARD_EMPTY_HINT), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(zone_empty_hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(zone_empty_hint, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(zone_empty_hint, "Зоны не настроены\nУкажите время на вкладке\nНастройка зон");
    lv_obj_set_floating(zone_empty_hint, true);
    lv_obj_align(zone_empty_hint, LV_ALIGN_CENTER, 0, 18);
    lv_obj_set_hidden(zone_empty_hint, true);
}

// Тёмный бейдж с номером зоны. Он одинаково выглядит в быстром запуске
// и в настройке зон, поэтому номер не сливается с временем.
static lv_obj_t *create_zone_number_badge(lv_obj_t *parent, int number, int y)
{
    return create_zone_number_badge_sized(parent, number, 6, y, 38);
}

void create_zone_selection()
{
    lv_obj_t *parent_obj = objects.zone_selection;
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
        lv_obj_set_style_pad_top(zone_button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(zone_button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(zone_button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(zone_button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

        // Время — первый дочерний объект карточки: по этому индексу его
        // обновляет update_zone_list() после изменения настроек.
        lv_obj_t *zone_label = lv_label_create(zone_button);
        lv_obj_set_pos(zone_label, 64, 0);
        lv_obj_set_size(zone_label, 116, 22);
        lv_obj_set_style_text_color(zone_label, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(zone_label, "%lu мин", dw_time[i]);

        create_zone_number_badge(zone_button, i + 1, 3);

        lv_obj_t *action_label = lv_label_create(zone_button);
        lv_obj_set_pos(action_label, 64, 22);
        lv_obj_set_size(action_label, 116, 22);
        lv_obj_set_style_text_color(action_label, lv_color_hex(0xb7e4c7), LV_PART_MAIN | LV_STATE_DEFAULT);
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
        lv_obj_set_style_pad_top(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

        // Набор детей должен сохранять порядок: 0 — номер, 1 — время
        // (TIME_INPUT_INDEX), 2 — карандаш.
        create_zone_number_badge(obj, i + 1, 3);

        lv_obj_t *time_label = lv_label_create(obj);
        lv_obj_set_pos(time_label, 64, 10);
        lv_obj_set_size(time_label, 92, 26);
        lv_obj_set_event_bubble(time_label, true);
        lv_obj_set_clickable(time_label, true);
        lv_obj_set_style_text_color(time_label, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(time_label, "%lu мин", dw_time[i]);
        lv_obj_set_ext_click_area(time_label, EXT_CLICK_AREA_SMALL);

        // Карандаш делает очевидным, что время зоны редактируется.
        lv_obj_t *edit_icon = lv_label_create(obj);
        lv_obj_set_size(edit_icon, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(edit_icon, LV_ALIGN_RIGHT_MID, -6, 0);
        lv_obj_set_style_text_color(edit_icon, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(edit_icon, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(edit_icon, LV_SYMBOL_EDIT);

        if (dw_time[i] != 0)
            lv_obj_set_style_bg_opa(obj, FULL_OPACITY, LV_PART_MAIN);
        else
            lv_obj_set_style_bg_opa(obj, LOW_OPACITY, LV_PART_MAIN);
    }
}

void create_zones_widgets()
{
    style_zone_panel(objects.obj0);
    style_zone_panel(objects.k_panel);
    create_zone_times_buttons();
    create_zone_selection();
    create_zone_bars();
}
