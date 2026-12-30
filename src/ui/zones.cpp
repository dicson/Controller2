/**
 * @file zones.cpp
 * @brief Реализация виджетов и логики отображения зон полива в графическом интерфейсе LVGL.
 *
 * Модуль отвечает за создание и обновление карточек зон, индикаторов прогресса полива,
 * кнопок выбора зон и настройки времени, а также текстов сводки программы полива.
 */

#include "zones.h"
#include "screens.h"
#include "fonts.h"
#include "styles.h"
#include "actions.h"
#include "lv_cpp_utils.h"
#include "zone_widgets.h"

// Время полива грязной водой для каждой зоны (объявлено в другом модуле)
extern uint32_t dw_time[PUMP_AMOUNT];

namespace
{

    // Цветовая палитра и геометрические параметры карточек зон
    constexpr uint32_t ZONE_CARD_BG = 0x142026;            // Фон обычной карточки зоны
    constexpr uint32_t ZONE_CARD_BORDER = 0x273B46;        // Граница обычной карточки зоны
    constexpr uint32_t ZONE_CARD_TITLE = 0xECEFF1;         // Цвет названия обычной карточки
    constexpr uint32_t ZONE_CARD_TEXT_MUTED = 0x9FB3BD;    // Цвет приглушенного текста
    constexpr uint32_t ZONE_CARD_ACTIVE_BG = 0x19303B;     // Фон активной (выбранной/работающей) карточки зоны
    constexpr uint32_t ZONE_CARD_ACTIVE_BORDER = 0x42A5F5; // Граница активной карточки зоны
    constexpr uint32_t ZONE_CARD_ACTIVE_TIME = 0x90CAF9;   // Цвет оставшегося времени активной зоны
    constexpr uint32_t ZONE_CARD_QUEUED_BG = 0x101B21;     // Фон ожидающей зоны
    constexpr uint32_t ZONE_CARD_QUEUED_BORDER = 0x1F2F37; // Граница ожидающей зоны
    constexpr uint32_t ZONE_CARD_QUEUED_TITLE = 0x9FB3BD;  // Цвет названия ожидающей зоны
    constexpr uint32_t ZONE_CARD_QUEUED_TIME = 0x78909C;   // Цвет времени ожидающей зоны
    constexpr uint32_t ZONE_CARD_DONE_BG = 0x10251B;       // Фон завершённой зоны
    constexpr uint32_t ZONE_CARD_DONE_BORDER = 0x2E7D32;   // Граница завершённой зоны
    constexpr uint32_t ZONE_CARD_DONE_TITLE = 0xD6DEE3;    // Цвет названия завершённой зоны
    constexpr uint32_t ZONE_CARD_DONE_TIME = 0xA5D6A7;     // Цвет времени завершённой зоны
    constexpr uint32_t ZONE_CARD_DONE_ICON = 0x4CAF50;     // Цвет галочки завершённой зоны
    constexpr uint32_t ZONE_BAR_TRACK = 0x263238;          // Цвет трека полосы прогресса

    // Оформление карточки итога программы: успешное завершение и остановка.
    constexpr uint32_t RESULT_DONE_BG = 0x0E1F17;
    constexpr uint32_t RESULT_DONE_BORDER = 0x2E7D32;
    constexpr uint32_t RESULT_DONE_DOT = 0x4CAF50;
    constexpr uint32_t RESULT_DONE_TITLE = 0xA5D6A7;
    constexpr uint32_t RESULT_STOPPED_BG = 0x101B21;
    constexpr uint32_t RESULT_STOPPED_BORDER = 0x33454F;
    constexpr uint32_t RESULT_STOPPED_DOT = 0xFFB74D;
    constexpr uint32_t RESULT_STOPPED_TITLE = 0xECEFF0;
    constexpr uint32_t RESULT_DETAILS_COLOR = 0xD6DEE3;
    constexpr uint32_t RESULT_HINT_COLOR = 0x9FB3BD;

    // Размеры карточек зон
    constexpr int ZONE_CARD_WIDTH = 182;
    constexpr int ZONE_CARD_HEIGHT = 34;

    // Общие размеры и цвета кнопок и бейджей зон
    constexpr int ZONE_BUTTON_WIDTH = 185;
    constexpr int ZONE_BUTTON_HEIGHT = 45;
    constexpr int ZONE_BUTTON_RADIUS = 6;
    constexpr uint32_t ZONE_BUTTON_BG = 0x1c6a44;
    constexpr uint32_t ZONE_TEXT_LIGHT = 0xffffff;
    constexpr int ZONE_BADGE_X = 6;
    constexpr int ZONE_BADGE_Y = 3;
    constexpr int ZONE_BADGE_SIZE = 38;

    // Массивы указателей на элементы интерфейса зон
    lv_obj_t *zone_cards[PUMP_AMOUNT];
    lv_obj_t *zone_bars[PUMP_AMOUNT];
    lv_obj_t *zone_titles[PUMP_AMOUNT];
    lv_obj_t *zone_time_labels[PUMP_AMOUNT];
    lv_obj_t *zone_check_icons[PUMP_AMOUNT];

    enum class ZoneCardState : uint8_t
    {
        Idle,
        Queued,
        Active,
        Finished,
    };
    ZoneCardState zone_card_states[PUMP_AMOUNT] = {};
    uint32_t zone_active_remaining[PUMP_AMOUNT] = {};

    // Кэш и состояние программы полива зон
    ZoneSummary zone_summary_cache{};
    bool zone_program_running = false;
    ZoneProgramState zone_program_state = ZoneProgramState::Running;
    uint32_t zone_progress_position = 0;
    uint32_t zone_progress_total = 0;
    uint32_t zone_progress_remaining_minutes = 0;

    int active_zone_card = -1; // Индекс активной зоны (-1, если нет активной)

    void set_minutes_label_text(lv_obj_t *label, uint32_t minutes)
    {
        lv_label_set_text_fmt(label, "%lu мин", (unsigned long)minutes);
    }

    /**
     * @brief Применяет к карточке зоны оформление одного из состояний программы.
     * @param zone Номер зоны (0-indexed).
     * @param state Новое состояние карточки.
     */
    void apply_zone_card_state(int zone, ZoneCardState state)
    {
        if (zone < 0 || zone >= PUMP_AMOUNT || zone_cards[zone] == nullptr)
            return;

        zone_card_states[zone] = state;
        uint32_t bg = ZONE_CARD_BG;
        uint32_t border = ZONE_CARD_BORDER;
        uint32_t title_color = ZONE_CARD_TITLE;
        uint32_t time_color = ZONE_CARD_TEXT_MUTED;
        bool show_check = false;

        switch (state)
        {
        case ZoneCardState::Queued:
            bg = ZONE_CARD_QUEUED_BG;
            border = ZONE_CARD_QUEUED_BORDER;
            title_color = ZONE_CARD_QUEUED_TITLE;
            time_color = ZONE_CARD_QUEUED_TIME;
            break;
        case ZoneCardState::Active:
            bg = ZONE_CARD_ACTIVE_BG;
            border = ZONE_CARD_ACTIVE_BORDER;
            title_color = ZONE_CARD_TITLE;
            time_color = ZONE_CARD_ACTIVE_TIME;
            break;
        case ZoneCardState::Finished:
            bg = ZONE_CARD_DONE_BG;
            border = ZONE_CARD_DONE_BORDER;
            title_color = ZONE_CARD_DONE_TITLE;
            time_color = ZONE_CARD_DONE_TIME;
            show_check = true;
            break;
        case ZoneCardState::Idle:
        default:
            break;
        }

        lv_obj_set_style_bg_color(zone_cards[zone], lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(zone_cards[zone], lv_color_hex(border), LV_PART_MAIN | LV_STATE_DEFAULT);

        if (zone_titles[zone] != nullptr)
            lv_obj_set_style_text_color(zone_titles[zone], lv_color_hex(title_color), LV_PART_MAIN | LV_STATE_DEFAULT);

        if (zone_time_labels[zone] != nullptr)
        {
            lv_obj_set_style_text_color(zone_time_labels[zone], lv_color_hex(time_color), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_align(zone_time_labels[zone], LV_ALIGN_TOP_RIGHT, show_check ? -26 : -8, 1);
            if (state == ZoneCardState::Active)
            {
                zone_active_remaining[zone] = UINT32_MAX;
                lv_label_set_text_static(zone_time_labels[zone], "—");
            }
            else
            {
                set_minutes_label_text(zone_time_labels[zone], dw_time[zone]);
            }
        }

        if (zone_check_icons[zone] != nullptr)
            lv_obj_set_hidden(zone_check_icons[zone], !show_check);
    }

    /**
     * @brief Возвращает все карточки зон в обычное состояние вне программы.
     */
    void reset_zone_card_states()
    {
        active_zone_card = -1;
        for (int i = 0; i < PUMP_AMOUNT; ++i)
            apply_zone_card_state(i, ZoneCardState::Idle);
    }

    /**
     * @brief Создает бейдж с номером зоны.
     * @param parent Родительский объект LVGL.
     * @param number Номер зоны (отображается внутри бейджа).
     * @return Указатель на созданный бейдж.
     */
    lv_obj_t *create_zone_number_badge(lv_obj_t *parent, int number)
    {
        lv_obj_t *badge = lv_obj_create(parent);
        lv_obj_set_pos(badge, ZONE_BADGE_X, ZONE_BADGE_Y);
        lv_obj_set_size(badge, ZONE_BADGE_SIZE, ZONE_BADGE_SIZE);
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
        lv_obj_set_style_text_font(label, &ui_font_roboto_medium_20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(ZONE_TEXT_LIGHT), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(label, "%d", number);
        return badge;
    }

    /**
     * @brief Возвращает текстовое описание для текущего состояния программы полива.
     * @param state Состояние программы (ZoneProgramState).
     * @return Строка с описанием состояния на русском языке.
     */
    const char *program_state_caption(ZoneProgramState state)
    {
        switch (state)
        {
        case ZoneProgramState::Paused:
            return "Пауза:";
        case ZoneProgramState::WaitingForWater:
            return "Ждём воду:";
        case ZoneProgramState::Running:
        default:
            return "В работе:";
        }
    }

    /**
     * @brief Обновляет шапку сводки при запущенной программе полива.
     */
    void render_running_program_header()
    {
        lv_label_set_text_static(objects.zone_summary_count_caption, program_state_caption(zone_program_state));
        char position_buf[24];
        snprintf(position_buf, sizeof(position_buf), "%lu из %lu",
                 (unsigned long)zone_progress_position,
                 (unsigned long)zone_progress_total);
        lv_label_set_text(objects.zone_summary_count, position_buf);

        lv_label_set_text_static(objects.zone_summary_time_caption, "Осталось:");
        char remaining_buf[32];
        format_duration_minutes(zone_progress_remaining_minutes, remaining_buf, sizeof(remaining_buf));
        lv_label_set_text(objects.zone_summary_time, remaining_buf);
    }

    /**
     * @brief Обновляет шапку сводки в режиме ожидания (программа не запущена).
     */
    void render_idle_program_header()
    {
        lv_label_set_text_static(objects.zone_summary_count_caption, "Настроено:");
        char count_buf[24];
        format_zone_count(zone_summary_cache.configured, count_buf, sizeof(count_buf));
        lv_label_set_text(objects.zone_summary_count, count_buf);

        lv_label_set_text_static(objects.zone_summary_time_caption, "Общее время:");
        char time_buf[32];
        format_duration_minutes(zone_summary_cache.total_minutes, time_buf, sizeof(time_buf));
        lv_label_set_text(objects.zone_summary_time, time_buf);
    }

    /**
     * @brief Рендерит шапку сводки программы полива в зависимости от состояния работы.
     */
    void render_zone_program_header()
    {
        if (objects.zone_summary_count_caption == nullptr ||
            objects.zone_summary_count == nullptr ||
            objects.zone_summary_time_caption == nullptr ||
            objects.zone_summary_time == nullptr)
            return;

        if (zone_program_running)
            render_running_program_header();
        else
            render_idle_program_header();
    }

    /**
     * @brief Создает карточку отдельной зоны полива с названием, меткой времени и полосой прогресса.
     * @param grid Родительский контейнер (сетка карточек).
     * @param index Индекс зоны (от 0 до PUMP_AMOUNT - 1).
     */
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

        // Метка с названием зоны (например, "Зона 1")
        lv_obj_t *title = lv_label_create(card);
        zone_titles[index] = title;
        lv_obj_set_pos(title, 10, 1);
        lv_obj_set_size(title, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(title, lv_color_hex(ZONE_CARD_TITLE), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(title, "Зона %d", index + 1);
        lv_obj_set_clickable(title, false);
        lv_obj_set_scrollable(title, false);

        // Метка времени полива для зоны
        lv_obj_t *time_label = lv_label_create(card);
        lv_obj_align(time_label, LV_ALIGN_TOP_RIGHT, -8, 1);
        lv_obj_set_size(time_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(time_label, lv_color_hex(ZONE_CARD_TEXT_MUTED), LV_PART_MAIN | LV_STATE_DEFAULT);
        set_minutes_label_text(time_label, dw_time[index]);
        zone_time_labels[index] = time_label;
        lv_obj_set_clickable(time_label, false);
        lv_obj_set_scrollable(time_label, false);

        // Галочка завершённой зоны; показывается только во время программы.
        lv_obj_t *check = lv_label_create(card);
        zone_check_icons[index] = check;
        lv_obj_set_size(check, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(check, LV_ALIGN_TOP_RIGHT, -8, 4);
        lv_obj_set_style_text_font(check, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(check, lv_color_hex(ZONE_CARD_DONE_ICON), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(check, LV_SYMBOL_OK);
        lv_obj_set_hidden(check, true);
        lv_obj_set_clickable(check, false);
        lv_obj_set_scrollable(check, false);

        zone_card_states[index] = ZoneCardState::Idle;
        zone_active_remaining[index] = UINT32_MAX;

        // Полоса прогресса (индикатор выполнения полива)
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

/**
 * @brief Возвращает объект полосы прогресса (lv_bar_t) для указанной зоны.
 * @param zone Номер зоны (0-indexed).
 * @return Указатель на объект полосы прогресса или nullptr при неверном индексе.
 */
lv_obj_t *get_zone_bar(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return nullptr;
    return zone_bars[zone];
}

/**
 * @brief Возвращает объект карточки указанной зоны.
 * @param zone Номер зоны (0-indexed).
 * @return Указатель на объект карточки или nullptr при неверном индексе.
 */
lv_obj_t *get_zone_card(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return nullptr;
    return zone_cards[zone];
}

/**
 * @brief Обновляет отображаемое время полива на карточке конкретной зоны.
 * @param zone Номер зоны (0-indexed).
 * @param minutes Время полива в минутах.
 */
void update_zone_card_time(int zone, uint32_t minutes)
{
    if (zone < 0 || zone >= PUMP_AMOUNT || zone_time_labels[zone] == nullptr)
        return;
    set_minutes_label_text(zone_time_labels[zone], minutes);
}

/**
 * @brief Устанавливает активную карточку зоны (подсвечивает её и сбрасывает подсветку с предыдущей).
 * @param zone Индекс активной зоны (-1 для снятия активности со всех).
 */
void set_active_zone_card(int zone)
{
    if (zone == active_zone_card)
        return;

    // Предыдущая активная зона возвращается в очередь, если не была завершена.
    if (active_zone_card >= 0 && active_zone_card < PUMP_AMOUNT &&
        zone_card_states[active_zone_card] == ZoneCardState::Active)
    {
        apply_zone_card_state(active_zone_card, zone_program_running ? ZoneCardState::Queued : ZoneCardState::Idle);
    }

    active_zone_card = (zone >= 0 && zone < PUMP_AMOUNT) ? zone : -1;

    // Выделяем новую активную карточку и прокручиваем к ней
    if (active_zone_card >= 0 && zone_cards[active_zone_card] != nullptr)
    {
        apply_zone_card_state(active_zone_card, ZoneCardState::Active);
        lv_obj_scroll_to_view(zone_cards[active_zone_card], LV_ANIM_OFF);
    }
}

/**
 * @brief Отмечает карточку зоны как завершённую в текущей программе.
 * @param zone Номер зоны (0-indexed).
 */
void set_zone_card_finished(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return;
    apply_zone_card_state(zone, ZoneCardState::Finished);
    if (active_zone_card == zone)
        active_zone_card = -1;
}

/**
 * @brief Возвращает карточку зоны в состояние ожидания в очереди программы.
 * @param zone Номер зоны (0-indexed).
 */
void set_zone_card_queued(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return;
    apply_zone_card_state(zone, ZoneCardState::Queued);
    if (active_zone_card == zone)
        active_zone_card = -1;
}

/**
 * @brief Обновляет оставшееся время на карточке активной зоны.
 * @param zone Номер зоны (0-indexed).
 * @param remaining_ms Оставшееся время зоны в миллисекундах.
 */
void update_zone_card_remaining(int zone, uint32_t remaining_ms)
{
    if (zone < 0 || zone >= PUMP_AMOUNT || zone_time_labels[zone] == nullptr)
        return;
    if (zone_card_states[zone] != ZoneCardState::Active)
        return;

    // Последнюю минуту показываем в секундах, чтобы короткие интервалы
    // (в том числе в отладочном режиме) не отображались как «1 мин».
    const bool show_seconds = remaining_ms < 60000u;
    const uint32_t value = show_seconds
                               ? (remaining_ms + 999u) / 1000u
                               : (remaining_ms + 59999u) / 60000u;
    const uint32_t cache_key = show_seconds ? (value | 0x80000000u) : value;
    if (zone_active_remaining[zone] == cache_key)
        return;
    zone_active_remaining[zone] = cache_key;

    if (show_seconds)
        lv_label_set_text_fmt(zone_time_labels[zone], "%lu с", (unsigned long)value);
    else
        set_minutes_label_text(zone_time_labels[zone], value);
}

/**
 * @brief Устанавливает кэш сводки программы полива и управляет видимостью подсказки о пустых зонах.
 * @param summary Структура с данными сводки (ZoneSummary).
 */
void set_zone_program_summary(const ZoneSummary &summary)
{
    zone_summary_cache = summary;
    if (objects.zone_empty_hint != nullptr)
        lv_obj_set_hidden(objects.zone_empty_hint, summary.configured != 0);
    if (!zone_program_running)
        render_zone_program_header();
}

/**
 * @brief Устанавливает флаг активности программы полива и обновляет шапку.
 * @param running True, если программа запущена; false в противном случае.
 */
void set_zone_program_running(bool running)
{
    if (zone_program_running == running)
        return;
    zone_program_running = running;
    reset_zone_card_states();
    if (running)
    {
        for (int i = 0; i < PUMP_AMOUNT; ++i)
        {
            if (dw_time[i] > 0)
                apply_zone_card_state(i, ZoneCardState::Queued);
        }
    }
    render_zone_program_header();
}

/**
 * @brief Обновляет информацию о прогрессе выполнения программы полива.
 * @param state Состояние программы (ZoneProgramState).
 * @param position Текущий шаг/зона.
 * @param total Общее количество шагов/зон.
 * @param remaining_minutes Оставшееся время в минутах.
 */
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

/**
 * @brief Показывает итог завершённой или остановленной программы в панели зон.
 * @param completed True для успешного завершения, false для ручной остановки.
 * @param zones_done Число политых зон.
 * @param zones_total Всего настроено зон.
 * @param minutes_done Расчётное время политых зон в минутах.
 */
void show_zone_program_result(bool completed,
                              uint32_t zones_done,
                              uint32_t zones_total,
                              uint32_t minutes_done)
{
    if (objects.zone_program_result == nullptr)
        return;

    lv_obj_set_style_bg_color(objects.zone_program_result,
                              lv_color_hex(completed ? RESULT_DONE_BG : RESULT_STOPPED_BG),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(objects.zone_program_result,
                                  lv_color_hex(completed ? RESULT_DONE_BORDER : RESULT_STOPPED_BORDER),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(objects.zone_program_result_dot,
                              lv_color_hex(completed ? RESULT_DONE_DOT : RESULT_STOPPED_DOT),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(objects.zone_program_result_title,
                                lv_color_hex(completed ? RESULT_DONE_TITLE : RESULT_STOPPED_TITLE),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(objects.zone_program_result_details,
                                lv_color_hex(RESULT_DETAILS_COLOR),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(objects.zone_program_result_hint,
                                lv_color_hex(RESULT_HINT_COLOR),
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_label_set_text_static(objects.zone_program_result_title,
                             completed ? "Программа завершена" : "Программа остановлена");

    char duration[32];
    char details[96];
    format_duration_minutes(minutes_done, duration, sizeof(duration));
    if (completed)
    {
        char zones[24];
        format_zone_count(zones_done, zones, sizeof(zones));
        snprintf(details, sizeof(details), "Полито: %s | %s", zones, duration);
    }
    else if (minutes_done > 0)
    {
        snprintf(details, sizeof(details), "Полито: %lu из %lu | %s",
                 (unsigned long)zones_done, (unsigned long)zones_total, duration);
    }
    else
    {
        snprintf(details, sizeof(details), "Полито: 0 из %lu", (unsigned long)zones_total);
    }
    lv_label_set_text(objects.zone_program_result_details, details);
    lv_label_set_text_static(objects.zone_program_result_hint,
                             "Нажмите «Старт», чтобы запустить снова");

    lv_obj_set_hidden(objects.zone_program_result, false);
    lv_obj_update_layout(objects.zone_bars_grid);
    lv_obj_scroll_to_view(objects.zone_program_result, LV_ANIM_OFF);
}

/**
 * @brief Скрывает карточку итога программы.
 */
void hide_zone_program_result()
{
    if (objects.zone_program_result == nullptr)
        return;
    lv_obj_set_hidden(objects.zone_program_result, true);
}

/**
 * @brief Отображает карточку/модальное окно с сообщением о потере связи с релейным блоком.
 * @param relay_name Название релейного блока, с которым потеряна связь.
 */
void show_comm_error_card(const char *relay_name)
{
    if (objects.message_box_title != nullptr && relay_name != nullptr)
        lv_label_set_text_fmt(objects.message_box_title, "Связь потеряна: %s", relay_name);
    if (objects.comm_error_overlay != nullptr)
        lv_obj_set_hidden(objects.comm_error_overlay, false);
    if (objects.message_box != nullptr)
        lv_obj_set_hidden(objects.message_box, false);
}

namespace
{
    /**
     * @brief Применяет общие размер и оформление кнопки зоны.
     */
    void style_zone_button(lv_obj_t *button)
    {
        lv_obj_set_size(button, ZONE_BUTTON_WIDTH, ZONE_BUTTON_HEIGHT);
        add_style_button(button);
        lv_obj_set_style_bg_color(button, lv_color_hex(ZONE_BUTTON_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(button, ZONE_BUTTON_RADIUS, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    /**
     * @brief Создает карточки зон в подготовленной в EEZ Studio сетке.
     */
    void create_zone_cards()
    {
        lv_obj_t *grid = objects.zone_bars_grid;
        for (int i = 0; i < PUMP_AMOUNT; i++)
            create_zone_card(grid, i);
        // Карточка итога описана в EEZ Studio и должна идти после всех карточек зон.
        if (objects.zone_program_result != nullptr)
            lv_obj_move_to_index(objects.zone_program_result, -1);
    }

    /**
     * @brief Создает кнопки выбора зон для ручного управления или обзора.
     */
    void create_zone_selection()
    {
        lv_obj_t *parent_obj = objects.zone_selection;
        for (int i = 0; i < PUMP_AMOUNT; i++)
        {
            lv_obj_t *zone_button = lv_button_create(parent_obj);
            lv_obj_add_event_cb(zone_button, action_zone_selected, LV_EVENT_CLICKED, (void *)0);
            lv_obj_set_clickable(zone_button, true);
            style_zone_button(zone_button);

            lv_obj_t *zone_label = lv_label_create(zone_button);
            lv_obj_set_pos(zone_label, 64, 0);
            lv_obj_set_size(zone_label, 116, 22);
            lv_obj_set_style_text_color(zone_label, lv_color_hex(ZONE_TEXT_LIGHT), LV_PART_MAIN | LV_STATE_DEFAULT);
            set_minutes_label_text(zone_label, dw_time[i]);

            create_zone_number_badge(zone_button, i + 1);

            lv_obj_t *action_label = lv_label_create(zone_button);
            lv_obj_set_pos(action_label, 64, 22);
            lv_obj_set_size(action_label, 116, 22);
            lv_obj_set_style_text_color(action_label, lv_color_hex(0xb7e4c7), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(action_label, "Полить");
            lv_obj_set_user_data(zone_button, action_label);
        }
    }

    /**
     * @brief Создает интерактивные кнопки настройки времени полива для каждой зоны.
     */
    void create_zone_times_buttons()
    {
        lv_obj_t *parent_obj = objects.zone_times;
        for (int i = 0; i < PUMP_AMOUNT; i++)
        {
            lv_obj_t *obj = lv_button_create(parent_obj);
            lv_obj_add_event_cb(obj, action_zone_time_clicked, LV_EVENT_RELEASED, (void *)0);
            lv_obj_set_checkable(obj, false);
            style_zone_button(obj);

            create_zone_number_badge(obj, i + 1);

            lv_obj_t *time_label = lv_label_create(obj);
            lv_obj_set_pos(time_label, 64, 10);
            lv_obj_set_size(time_label, 92, 26);
            lv_obj_set_event_bubble(time_label, true);
            lv_obj_set_clickable(time_label, true);
            lv_obj_set_style_text_color(time_label, lv_color_hex(ZONE_TEXT_LIGHT), LV_PART_MAIN | LV_STATE_DEFAULT);
            set_minutes_label_text(time_label, dw_time[i]);
            lv_obj_set_ext_click_area(time_label, EXT_CLICK_AREA_SMALL);

            lv_obj_t *edit_icon = lv_label_create(obj);
            lv_obj_set_size(edit_icon, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_align(edit_icon, LV_ALIGN_RIGHT_MID, -6, 0);
            lv_obj_set_style_text_color(edit_icon, lv_color_hex(ZONE_TEXT_LIGHT), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(edit_icon, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(edit_icon, LV_SYMBOL_EDIT);

            // Прозрачность кнопки зависит от того, задано ли время полива зоны.
            if (dw_time[i] != 0)
                lv_obj_set_style_bg_opa(obj, FULL_OPACITY, LV_PART_MAIN);
            else
                lv_obj_set_style_bg_opa(obj, LOW_OPACITY, LV_PART_MAIN);
        }
    }
} // namespace

/**
 * @brief Инициализирует виджеты зон, создавая кнопки настройки и выбора.
 */
void create_zones_widgets()
{
    create_zone_times_buttons();
    create_zone_selection();
    create_zone_cards();
}
