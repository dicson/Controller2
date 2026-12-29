/**
 * @file zones.cpp
 * @brief Реализация виджетов и логики отображения зон полива в графическом интерфейсе LVGL.
 *
 * Модуль отвечает за создание и обновление карточек зон, индикаторов прогресса полива,
 * заголовков программы орошения, а также кнопок выбора зон и настройки времени полива.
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
    constexpr uint32_t ZONE_CARD_ACTIVE_BG = 0x19303B;     // Фон активной (выбранной/работающей) карточки зоны
    constexpr uint32_t ZONE_CARD_ACTIVE_BORDER = 0x42A5F5; // Граница активной карточки зоны
    constexpr uint32_t ZONE_CARD_TEXT_MUTED = 0x9FB3BD;    // Цвет приглушенного текста
    constexpr uint32_t ZONE_BAR_TRACK = 0x263238;          // Цвет трека полосы прогресса

    // Размеры и отступы карточек зон
    constexpr int ZONE_CARD_WIDTH = 182;
    constexpr int ZONE_CARD_HEIGHT = 34;
    constexpr int ZONE_CARD_GAP_ROW = 6;
    constexpr int ZONE_CARD_GAP_COLUMN = 8;

    // Массивы указателей на элементы интерфейса зон
    lv_obj_t *zone_cards[PUMP_AMOUNT];
    lv_obj_t *zone_bars[PUMP_AMOUNT];
    lv_obj_t *zone_time_labels[PUMP_AMOUNT];

    // Кэш и состояние программы полива зон
    ZoneSummary zone_summary_cache{};
    bool zone_program_running = false;
    ZoneProgramState zone_program_state = ZoneProgramState::Running;
    uint32_t zone_progress_position = 0;
    uint32_t zone_progress_total = 0;
    uint32_t zone_progress_remaining_minutes = 0;

    int active_zone_card = -1; // Индекс активной зоны (-1, если нет активной)

    /**
     * @brief Создает значок (бейджик) с номером зоны заданного размера и позиции.
     * @param parent Родительский объект LVGL.
     * @param number Номер зоны (отображается внутри значка).
     * @param x Координата X.
     * @param y Координата Y.
     * @param size Размер значка (ширина и высота).
     * @return Указатель на созданный объект бейджика.
     */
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
            return "Пауза";
        case ZoneProgramState::WaitingForWater:
            return "Ждём воду";
        case ZoneProgramState::Running:
        default:
            return "В работе";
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

        lv_label_set_text_static(objects.zone_summary_time_caption, "Осталось");
        char remaining_buf[32];
        format_duration_minutes(zone_progress_remaining_minutes, remaining_buf, sizeof(remaining_buf));
        lv_label_set_text(objects.zone_summary_time, remaining_buf);
    }

    /**
     * @brief Обновляет шапку сводки в режиме ожидания (программа не запущенна).
     */
    void render_idle_program_header()
    {
        lv_label_set_text_static(objects.zone_summary_count_caption, "Настроено");
        char count_buf[24];
        format_zone_count(zone_summary_cache.configured, count_buf, sizeof(count_buf));
        lv_label_set_text(objects.zone_summary_count, count_buf);

        lv_label_set_text_static(objects.zone_summary_time_caption, "Общее время");
        char time_buf[32];
        format_duration_minutes(zone_summary_cache.total_minutes, time_buf, sizeof(time_buf));
        lv_label_set_text(objects.zone_summary_time, time_buf);
    }

    /**
     * @brief Рендерит шапку сводки программы полива в зависимости от состояния работы.
     */
    void render_zone_program_header()
    {
        if (objects.zone_summary_count == nullptr || objects.zone_summary_time == nullptr)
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
        lv_obj_set_pos(title, 10, 1);
        lv_obj_set_size(title, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(title, lv_color_hex(0xeceff1), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(title, "Зона %d", index + 1);
        lv_obj_set_clickable(title, false);
        lv_obj_set_scrollable(title, false);

        // Метка времени полива для зоны
        lv_obj_t *time_label = lv_label_create(card);
        lv_obj_align(time_label, LV_ALIGN_TOP_RIGHT, -8, 1);
        lv_obj_set_size(time_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(time_label, lv_color_hex(ZONE_CARD_TEXT_MUTED), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(time_label, "%lu мин", (unsigned long)dw_time[index]);
        zone_time_labels[index] = time_label;
        lv_obj_set_clickable(time_label, false);
        lv_obj_set_scrollable(time_label, false);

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
 * @номер зоны (0-indexed).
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
    lv_label_set_text_fmt(zone_time_labels[zone], "%lu мин", (unsigned long)minutes);
}

/**
 * @brief Устанавливает активную карточку зоны (подсвечивает её и сбрасывает подсветку с предыдущей).
 * @param zone Индекс активной зоны (-1 для снятия активности со всех).
 */
void set_active_zone_card(int zone)
{
    if (zone == active_zone_card)
        return;

    // Снимаем выделение с предыдущей активной карточки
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

    // Выделяем новую активную карточку и прокручиваем к ней
    if (active_zone_card >= 0 && zone_cards[active_zone_card] != nullptr)
    {
        lv_obj_t *current = zone_cards[active_zone_card];
        lv_obj_set_style_bg_color(current, lv_color_hex(ZONE_CARD_ACTIVE_BG), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(current, lv_color_hex(ZONE_CARD_ACTIVE_BORDER), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_scroll_to_view(current, LV_ANIM_OFF);
    }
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
 * @brief Отображает карточку/модальное окно с сообщением о потере связи с релейным блоком.
 * @param relay_name Название релейного блока, с которым потеряна связь.
 */
void show_comm_error_card(const char *relay_name)
{
    if (objects.message_box_title != nullptr && relay_name != nullptr)
        lv_label_set_text_fmt(objects.message_box_title, "Связь потеряна: %s", relay_name);
    if (objects.message_box != nullptr)
        lv_obj_set_hidden(objects.message_box, false);
}

/**
 * @brief Создает карточки зон в подготовленной в EEZ Studio сетке.
 */
void create_zone_bars()
{
    // Получаем созданную в EEZ Studio сетку карточек зон
    lv_obj_t *grid = objects.zone_bars_grid;

    // Создаем карточки для всех зон
    for (int i = 0; i < PUMP_AMOUNT; i++)
        create_zone_card(grid, i);
}

/**
 * @brief Хелпер для создания стандартного бейджика с номером зоны фиксированного размера.
 * @param parent Родительский объект.
 * @param number Номер зоны.
 * @param y Координата Y.
 * @return Указатель на созданный бейдж.
 */
static lv_obj_t *create_zone_number_badge(lv_obj_t *parent, int number, int y)
{
    return create_zone_number_badge_sized(parent, number, 6, y, 38);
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

        create_zone_number_badge(obj, i + 1, 3);

        lv_obj_t *time_label = lv_label_create(obj);
        lv_obj_set_pos(time_label, 64, 10);
        lv_obj_set_size(time_label, 92, 26);
        lv_obj_set_event_bubble(time_label, true);
        lv_obj_set_clickable(time_label, true);
        lv_obj_set_style_text_color(time_label, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(time_label, "%lu мин", dw_time[i]);
        lv_obj_set_ext_click_area(time_label, EXT_CLICK_AREA_SMALL);

        lv_obj_t *edit_icon = lv_label_create(obj);
        lv_obj_set_size(edit_icon, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(edit_icon, LV_ALIGN_RIGHT_MID, -6, 0);
        lv_obj_set_style_text_color(edit_icon, lv_color_hex(0xffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(edit_icon, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(edit_icon, LV_SYMBOL_EDIT);

        // Устанавливаем прозрачность кнопки в зависимости от того, задано ли время полива
        if (dw_time[i] != 0)
            lv_obj_set_style_bg_opa(obj, FULL_OPACITY, LV_PART_MAIN);
        else
            lv_obj_set_style_bg_opa(obj, LOW_OPACITY, LV_PART_MAIN);
    }
}

/**
 * @brief Инициализирует виджеты зон, создавая кнопки настройки и выбора.
 */
void create_zones_widgets()
{
    create_zone_times_buttons();
    create_zone_selection();
    create_zone_bars();
}
