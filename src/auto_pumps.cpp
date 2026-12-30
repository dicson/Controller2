#include <Arduino.h>
#include <lvgl.h>
#include "ui/screens.h"
#include "ui/actions.h"
#include "enow.h"
#include "constants.h"
#include "display.h"
#include "log.h"
#include <freertos/queue.h>
#include "lora.h"
#include "auto_pumps.h"
#include "zone_widgets.h"

// Общее состояние программы полива.
int current_zone = 255;                  // Индекс активной зоны; 255 означает, что полив сейчас не идёт
bool pump_water_state;                   // Состояние водяного насоса (включён/выключен)
bool system_error_state = false;         // Авария связи с реле: логика полива остановлена
bool is_paused = false;                  // Программа на паузе (автоматической или ручной)
bool hand_paused = false;                // Пауза поставлена пользователем вручную
bool tank_empty = true;                  // Результат последнего опроса датчика бака
uint32_t program_pause_timer;            // Момент (millis), когда программа встала на паузу
static uint32_t program_zones_total = 0; // Всего зон в текущей программе
static uint32_t program_zones_done = 0;  // Сколько зон уже завершено
static uint32_t program_zones_mask = 0;  // Маска зон, участвующих в текущей программе
TaskHandle_t pultTaskHandle = NULL;      // Дескриптор задачи отправки статусов на пульт

/**
 * @brief Сбрасывает прогресс программы перед новым запуском.
 */
void program_progress_reset()
{
    program_zones_done = 0;
    program_zones_total = 0;
    program_zones_mask = 0;
}

/**
 * @brief Добавляет зону в текущую программу и увеличивает их общее количество.
 * @param zone Номер зоны.
 */
void program_progress_add_zone(uint8_t zone)
{
    if (zone >= PUMP_AMOUNT)
        return;
    program_zones_mask |= (1UL << zone);
    ++program_zones_total;
}

/**
 * @brief Отмечает завершение очередной зоны, не превышая общее их число.
 */
void program_progress_finish_zone()
{
    if (program_zones_done < program_zones_total)
        ++program_zones_done;
}

/**
 * @brief Проверяет, что все зоны текущей программы завершены.
 */
bool program_progress_is_complete()
{
    return program_zones_total > 0 && program_zones_done >= program_zones_total;
}

/**
 * @brief Проверяет, участвует ли зона в текущей программе.
 * @param zone Номер зоны.
 */
bool program_progress_zone_included(uint8_t zone)
{
    if (zone >= PUMP_AMOUNT)
        return false;
    return (program_zones_mask & (1UL << zone)) != 0;
}

/**
 * @brief Возвращает общее количество зон в текущей программе.
 */
uint32_t program_progress_total()
{
    return program_zones_total;
}

// Предварительное объявление нужно, чтобы передать адрес задачи в xTaskCreatePinnedToCore().
void send_message_to_pult(void *pvParameters);

/**
 * @brief Callback-функция анимации для изменения прозрачности объекта LVGL.
 * @param var Указатель на объект LVGL.
 * @param v Текущее значение прозрачности.
 */
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
}

// Флаг, что анимация мигания значка бака сейчас запущена.
static bool tank_icon_animation_enabled = false;

/**
 * @brief Запускает или останавливает мигание значка предупреждения о пустом баке.
 * @param enable Флаг включения (true) или выключения (false) анимации.
 */
static void set_tank_icon_animation(bool enable)
{
    if (enable)
    {
        if (!tank_icon_animation_enabled)
        {
            lv_anim_del(objects.tank_icon, NULL);

            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, objects.tank_icon);
            lv_anim_set_exec_cb(&a, anim_opa_cb);
            lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_40);
            lv_anim_set_duration(&a, 600);
            lv_anim_set_playback_duration(&a, 600);
            lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);

            lv_anim_start(&a);
            tank_icon_animation_enabled = true;
        }
    }
    else if (tank_icon_animation_enabled)
    {
        lv_anim_del(objects.tank_icon, NULL);
        lv_obj_set_style_opa(objects.tank_icon, LV_OPA_COVER, LV_PART_MAIN);
        tank_icon_animation_enabled = false;
    }
}

/**
 * @brief Обновляет единую карточку предупреждения о пустом баке.
 * @param visible Показывать ли карточку.
 * @param refilling Показывать ли строку «Наполняем бак», таймер и прогресс.
 */
void update_tank_card(bool visible, bool refilling)
{
    lv_obj_set_hidden(objects.tank, !visible);
    lv_obj_set_hidden(objects.tank_refill_label, !(visible && refilling));
    lv_obj_set_hidden(objects.tank_progress_row, !(visible && refilling));
    // При пустом баке запуск и продолжение полива недоступны.
    lv_obj_set_disabled(objects.pause_btn, tank_empty);
    // Кнопка «Старт» также блокируется, пока программа выполняется (видна кнопка «Стоп»).
    lv_obj_set_disabled(objects.start, tank_empty || !lv_obj_is_hidden(objects.stop));
    set_tank_icon_animation(visible);
}

/**
 * @brief Выводит текстовое сообщение в журнал событий (и в последовательный порт).
 * @param Message Текст сообщения для логирования.
 */
void MessageToLog(String Message)
{
    log_add(LOG_INFO, Message.c_str());
}

/**
 * @brief Выключает указанную зону полива.
 * @param i Индекс зоны (от 0 до PUMP_AMOUNT-1).
 */
void zone_off(int i)
{
    send_command(i, false);
    Serial.printf("выключена зона %d\n", i + 1);
}

/**
 * @brief Включает указанную зону полива.
 * @param i Индекс зоны (от 0 до PUMP_AMOUNT-1).
 */
void zone_on(int i)
{
    send_command(i, true);
    Serial.printf("включена зона %d\n", i + 1);
}

/**
 * @brief Включает водяной насос и отображает иконку в UI.
 */
void pump_on()
{
    pump_water_state = true;
    send_root_command(PUMP_RELAY, true);
    MessageToLog("подкормка старт");
    lv_obj_set_hidden(objects.pump, false);
}

/**
 * @brief Выключает водяной насос и скрывает иконку в UI.
 */
void pump_off()
{
    pump_water_state = false;
    send_root_command(PUMP_RELAY, false);
    MessageToLog("подкормка стоп");
    lv_obj_set_hidden(objects.pump, true);
}

/**
 * @brief Начальная настройка системы полива. Конфигурирует состояния зон и создает задачу связи с пультом.
 */
void pump_setup()
{
    // На старте все зоны считаются завершёнными, а реле — выключенными.
    // Конкретные зоны программа пометит незавершёнными при старте полива.
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        pump_finished[i] = true;
        pump_state[i] = !SWITCH_LEVEL;
    }
    update_zone_summary();
    pump_state[PUMP_RELAY] = !SWITCH_LEVEL; // выкл

    // Сетевую отправку выносим в отдельную задачу, чтобы не блокировать основной цикл.
    xTaskCreatePinnedToCore(send_message_to_pult /*Функция задачи*/, "SendMessagesToPult" /* Имя*/,
                            2048 /*Размер стека*/, NULL /*Параметры*/, 1 /*Приоритет*/, &pultTaskHandle /*Дескриптор задачи*/, 0);
    // Включаем внутренний подтягивающий резистор ESP32 к 3.3V.
    pinMode(LIMIT_SWITCH_PIN, INPUT_PULLUP);
    // По логике update_tank_sensor_debounced() HIGH соответствует пустому баку.
    tank_empty = digitalRead(LIMIT_SWITCH_PIN);
    update_tank_card(tank_empty, false);
}

/**
 * @brief Рассчитывает длительность фазы грязной воды в миллисекундах.
 */
uint32_t getDirtyWaterDurationMs(int zone)
{
    if (zone < 0 || zone >= PUMP_AMOUNT)
        return 0;
    // Приведение к uint64_t исключает переполнение при больших значениях dw_time и minutes,
    // а единый порядок операций с calculate_program_time() гарантирует совпадение суммы.
    return (uint64_t)dw_time[zone] * MS_PER_SECOND * minutes * k_dw_time / 100;
}

/**
 * @brief Проверяет таймеры и условия для начала полива зон по очереди.
 */
void periodTick()
{
    // Ищем первую незавершённую зону с заданным временем. После включения
    // now_pumping становится true, поэтому за один вызов стартует только одна зона.
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (dw_time[i] > 0       // время полива зоны не ноль
            && !pump_finished[i] // зона ещё не поливалась
            && !now_pumping      // никакая зона сейчас не включена
            && !tank_empty)      // пустой бак — старт запрещён
        {
            current_zone = i;
            pump_state[i] = SWITCH_LEVEL; // активный уровень реле: зона поливается
            pump_timers[i] = millis();    // сброс счётчика времени полива зоны
            now_pumping = true;           // идёт полив
            zone_on(i);
            log_addf(LOG_INFO, "Зона %d: старт", i + 1);
            update_progress_status(true);
        }
    }
}

/**
 * @brief Контролирует завершение полива зоны и переход к следующей.
 */
void flowTick()
{
    // Проверяем зоны, у которых истекло время полива.
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        uint32_t dw_t = getDirtyWaterDurationMs(i);
        if (dw_time[i] > 0                       // время полива зоны задано
            && millis() - pump_timers[i] >= dw_t // время полива вышло
            && pump_state[i] == SWITCH_LEVEL)    // зона сейчас поливается
        {
            pump_state[i] = !SWITCH_LEVEL; // переводим реле в неактивное состояние
            zone_off(i);
            now_pumping = false;
            zoneTimer = millis(); // фиксируем момент окончания зоны
            pump_finished[i] = true;
            program_progress_finish_zone();
            set_zone_card_finished(i);
            update_zone_summary();
            log_addf(LOG_INFO, "Зона %d: финиш", i + 1);

            // Если больше не осталось зон с ненулевым временем, завершаем программу.
            // Цикл доходит до последнего индекса только тогда, когда все зоны политы.
            for (byte n = 0; n < PUMP_AMOUNT; n++)
            {
                if (!pump_finished[n] && dw_time[n] > 0)
                    break;
                if (n == PUMP_AMOUNT - 1)
                {
                    lv_bar_set_value(objects.prog_bar, programm_time, LV_ANIM_OFF);
                    update_bars();
                    action_stop(NULL);
                }
            }
        }
    }
}

/**
 * @brief Задача FreeRTOS для отправки сообщений на пульт через ESP-NOW или LoRa.
 * @param pvParameters Параметры задачи (не используются).
 */
void send_message_to_pult(void *pvParameters)
{
    struct_message_pult message;

    // Даём WiFi и ESP-NOW время стабилизироваться после старта.
    vTaskDelay(pdMS_TO_TICKS(3000));

    while (true)
    {
        // Блокируемся на очереди: задача просыпается только при появлении нового статуса.
        if (xQueueReceive(esp_now_queue_to_pult, &message, portMAX_DELAY) == pdPASS)
        {
            if (esp_now)
                espnow_send_status(message);
            else
                lora_send_status(message);
        }
    }
}

/**
 * @brief Формирует и отправляет текущий статус системы в очередь для передачи на пульт.
 * @param msg Структура сообщения.
 */
void send_status_to_pult(struct_message_pult msg)
{
    static uint32_t ping_timer;

    if (!use_pult)
        return;
    // Ограничиваем частоту отправки: не чаще одного сообщения в секунду.
    if (millis() - ping_timer < 1000)
        return;

    // Значения по умолчанию, если функция вызвана без аргументов
    // (пустой time в сообщении служит признаком такой структуры).
    if (msg.sync == SYNC_WORD && msg.time == 0)
    {
        msg.state = false;
        msg.pump_state = pump_water_state;
        msg.osmos_state = !dryState;
        msg.k_dw_time = k_dw_time;
    }

    xQueueSend(esp_now_queue_to_pult, &msg, 0);
    ping_timer = millis();
}

/**
 * @brief Настраивает 3-сегментный градиент индикатора зоны в зависимости от настроек.
 * @param bar Индикатор зоны.
 * @param zone Индекс зоны.
 */
void update_zone_bar_style(lv_obj_t *bar, int zone)
{
    // LVGL хранит указатель на дескриптор градиента, поэтому для каждой зоны
    // нужен свой статический объект, живущий всё время работы программы.
    static lv_grad_dsc_t bars_grads[PUMP_AMOUNT];
    lv_grad_dsc_t *grad = &bars_grads[zone];

    grad->dir = LV_GRAD_DIR_HOR;
    grad->stops_count = 6;

    // Расчет границ сегментов в 255-масштабе LVGL:
    // активная часть (работа насоса) располагается по центру индикатора.
    uint8_t active_len = (uint8_t)(255 * pump_active_pct / 100);
    uint8_t idle_len = (255 - active_len) / 2;

    uint8_t start_active = idle_len;
    uint8_t end_active = idle_len + active_len;

    // 1-й сегмент: Покой (Blue)
    grad->stops[0].color = lv_color_hex(ZONE_BAR_COLOR_IDLE);
    grad->stops[0].frac = 0;
    grad->stops[0].opa = LV_OPA_COVER;
    grad->stops[1].color = lv_color_hex(ZONE_BAR_COLOR_IDLE);
    grad->stops[1].frac = start_active;
    grad->stops[1].opa = LV_OPA_COVER;

    // 2-й сегмент: Работа насоса (ZONE_BAR_COLOR_DW)
    grad->stops[2].color = lv_color_hex(ZONE_BAR_COLOR_DW);
    grad->stops[2].frac = start_active;
    grad->stops[2].opa = LV_OPA_COVER;
    grad->stops[3].color = lv_color_hex(ZONE_BAR_COLOR_DW);
    grad->stops[3].frac = end_active;
    grad->stops[3].opa = LV_OPA_COVER;

    // 3-й сегмент: Покой (Blue)
    grad->stops[4].color = lv_color_hex(ZONE_BAR_COLOR_IDLE);
    grad->stops[4].frac = end_active;
    grad->stops[4].opa = LV_OPA_COVER;
    grad->stops[5].color = lv_color_hex(ZONE_BAR_COLOR_IDLE);
    grad->stops[5].frac = 255;
    grad->stops[5].opa = LV_OPA_COVER;
    // Применение нового стиля
    lv_obj_set_style_bg_grad(bar, grad, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
}

/**
 * @brief Убирает градиент подкормки и возвращает индикатору обычный цвет.
 */
static void reset_zone_bar_style(lv_obj_t *bar)
{
    lv_obj_remove_local_style_prop(bar, LV_STYLE_BG_GRAD, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(ZONE_BAR_COLOR_IDLE), LV_PART_INDICATOR);
}

/**
 * @brief Применяет оформление индикаторов всех зон по текущей настройке подкормки.
 */
void update_zone_bar_styles()
{
    for (int i = 0; i < PUMP_AMOUNT; i++)
    {
        lv_obj_t *bar = get_zone_bar(i);
        if (plant_food)
            update_zone_bar_style(bar, i);
        else
            reset_zone_bar_style(bar);
    }
}

/**
 * @brief Проверяет наличие зон, которые ещё должны быть политы.
 */
static bool has_unfinished_zones()
{
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (dw_time[i] > 0 && !pump_finished[i])
            return true;
    }
    return false;
}

/**
 * @brief Рассчитывает оставшееся время всей программы с учётом паузы.
 *
 * Суммирует длительности всех незавершённых зон и вычитает время, уже
 * прошедшее в активной зоне. На паузе вместо текущего времени берётся
 * момент постановки на паузу, чтобы обратный отсчёт не уменьшался.
 */
static uint32_t get_program_remaining_ms()
{
    uint64_t total = 0;
    for (byte i = 0; i < PUMP_AMOUNT; i++)
    {
        if (dw_time[i] > 0 && !pump_finished[i])
            total += getDirtyWaterDurationMs(i);
    }

    if (now_pumping && current_zone >= 0 && current_zone < PUMP_AMOUNT && !pump_finished[current_zone])
    {
        uint32_t zone_total = getDirtyWaterDurationMs(current_zone);
        uint32_t now_ms = is_paused ? program_pause_timer : millis();
        uint32_t elapsed = now_ms - pump_timers[current_zone];
        if (elapsed > zone_total)
            elapsed = zone_total;
        total = elapsed >= total ? 0 : total - elapsed;
    }

    // Насыщаем результат под uint32_t, чтобы не переполнить таймеры интерфейса.
    if (total > UINT32_MAX)
        total = UINT32_MAX;
    return (uint32_t)total;
}

/**
 * @brief Форматирует длительность в строку вида Ч:ММ:СС.
 */
static void format_duration_ms(uint32_t duration_ms, char *buffer, size_t buffer_size)
{
    uint32_t total_seconds = duration_ms / 1000;
    uint32_t hours = total_seconds / 3600;
    uint32_t minutes = (total_seconds / 60) % 60;
    uint32_t seconds = total_seconds % 60;
    snprintf(buffer, buffer_size, "%lu:%02lu:%02lu",
             (unsigned long)hours, (unsigned long)minutes, (unsigned long)seconds);
}

// Единый снимок прогресса: из него одновременно обновляются шапка и строка статуса.
struct ProgramProgressSnapshot
{
    ZoneProgramState state;     // Состояние программы для индикатора в шапке
    uint32_t active_position;   // Номер активной или следующей зоны (с 1)
    uint32_t total;             // Всего зон в программе
    uint32_t remaining_minutes; // Оставшееся время в минутах (округление вверх)
    char status[64];            // Текстовая строка статуса
};

/**
 * @brief Рассчитывает снимок прогресса программы для шапки и строки статуса.
 */
static ProgramProgressSnapshot build_program_progress_snapshot()
{
    const bool waiting_for_water = is_paused && !hand_paused; // Автопауза из-за пустого бака
    const bool manually_paused = is_paused && hand_paused;    // Пауза пользователя
    const bool has_active_zone = now_pumping && current_zone >= 0 && current_zone < PUMP_AMOUNT &&
                                 !pump_finished[current_zone];
    const uint32_t remaining_ms = get_program_remaining_ms();

    char remaining[16];
    format_duration_ms(remaining_ms, remaining, sizeof(remaining));

    ProgramProgressSnapshot snapshot{};
    // Состояние определяем по флагам паузы: ожидание воды или ручная пауза.
    if (waiting_for_water)
        snapshot.state = ZoneProgramState::WaitingForWater;
    else if (manually_paused)
        snapshot.state = ZoneProgramState::Paused;
    else
        snapshot.state = ZoneProgramState::Running;

    // Пока программа не завершена, показываем следующую зону после завершённых.
    snapshot.active_position = program_zones_done < program_zones_total
                                   ? program_zones_done + 1
                                   : program_zones_total;
    snapshot.total = program_zones_total;
    snapshot.remaining_minutes = remaining_minutes_ceil(remaining_ms);

    if (waiting_for_water || manually_paused)
    {
        const char *phase = waiting_for_water ? "Ждём воду" : "Пауза";
        if (has_active_zone)
            snprintf(snapshot.status, sizeof(snapshot.status), "%s | зона %d | осталось %s",
                     phase, current_zone + 1, remaining);
        else
            snprintf(snapshot.status, sizeof(snapshot.status), "%s | осталось %s",
                     phase, remaining);
    }
    else if (!has_unfinished_zones())
    {
        strlcpy(snapshot.status, "Готово", sizeof(snapshot.status));
    }
    else if (has_active_zone)
    {
        snprintf(snapshot.status, sizeof(snapshot.status), "Зона %d | осталось %s",
                 current_zone + 1, remaining);
    }
    else
    {
        // Программа запущена, но первая зона ещё не начала полив.
        strlcpy(snapshot.status, "Запуск...", sizeof(snapshot.status));
    }

    return snapshot;
}

/**
 * @brief Возвращает оставшееся время активной зоны с учётом паузы.
 */
static uint32_t get_active_zone_remaining_ms()
{
    if (!now_pumping || current_zone < 0 || current_zone >= PUMP_AMOUNT || pump_finished[current_zone])
        return 0;
    const uint32_t zone_total = getDirtyWaterDurationMs(current_zone);
    const uint32_t now_ms = is_paused ? program_pause_timer : millis();
    const uint32_t elapsed = now_ms - pump_timers[current_zone];
    return elapsed >= zone_total ? 0 : zone_total - elapsed;
}

/**
 * @brief Формирует и обновляет явный статус выполнения программы.
 */
void update_progress_status(bool force)
{
    static uint32_t last_status_update = 0;
    static char last_status[64] = "";

    // Пока программа не запущена, кнопка «Стоп» скрыта — обновлять нечего.
    if (lv_obj_is_hidden(objects.stop))
        return;

    // Плановое обновление не чаще раза в секунду; force обновляет сразу.
    if (!force && millis() - last_status_update < 1000)
        return;
    last_status_update = millis();

    const ProgramProgressSnapshot snapshot = build_program_progress_snapshot();
    update_zone_program_progress(snapshot.state,
                                 snapshot.active_position,
                                 snapshot.total,
                                 snapshot.remaining_minutes);
    if (now_pumping && current_zone >= 0 && current_zone < PUMP_AMOUNT && !pump_finished[current_zone])
        update_zone_card_remaining(current_zone, get_active_zone_remaining_ms());

    // Текст метки меняем только при изменении, чтобы не вызывать лишнюю перерисовку.
    if (strcmp(snapshot.status, last_status) == 0)
        return;
    strlcpy(last_status, snapshot.status, sizeof(last_status));
    lv_label_set_text(objects.bar_label, snapshot.status);
}

/**
 * @brief Обновляет графические индикаторы (бары) зон и прогресса в UI, а также отправляет статус на пульт.
 * @param resetFlag Сбросить запомненную зону со стилем градиента (вызывается при старте новой программы).
 */
void update_bars(bool resetFlag)
{
    static int last_zone_styled = -1;   // Зона, для которой градиент уже применён
    static uint32_t last_ui_update = 0; // Момент последнего обновления интерфейса

    // Флаг сброса только стирает кэш стиля и не рисует кадр.
    if (resetFlag)
    {
        last_zone_styled = -1;
        return;
    }

    // Ограничение частоты обновления UI (20 Гц), чтобы не перегружать отрисовку.
    if (millis() - last_ui_update < 50)
    {
        return;
    }
    last_ui_update = millis();

    // Нет активной зоны или программа остановлена: обновляем только статус на пульте.
    // После завершения зоны current_zone ещё указывает на неё до запуска следующей,
    // поэтому завершённую карточку нельзя снова переводить в активное состояние.
    if (current_zone >= PUMP_AMOUNT || lv_obj_is_hidden(objects.stop) ||
        !now_pumping || pump_finished[current_zone])
    {
        send_status_to_pult();
        return;
    }

    // 1. Расчет таймингов
    uint32_t prog_pass = millis() - start_time;
    if (prog_pass > programm_time)
        prog_pass = programm_time;

    uint32_t time = getDirtyWaterDurationMs(current_zone);
    // Небольшой запас компенсирует шаг обновления, чтобы бар зоны успевал дойти до 100%.
    uint32_t time_pass = millis() - pump_timers[current_zone] + 50;
    if (time_pass > time)
        time_pass = time;

    // 2. Обновление UI Баров
    lv_obj_t *bar = get_zone_bar(current_zone);
    set_active_zone_card(current_zone);
    const uint32_t zone_remaining_ms = time > time_pass ? time - time_pass : 0;
    update_zone_card_remaining(current_zone, zone_remaining_ms);

    // Градиент подкормки применяем один раз при смене активной зоны.
    if (current_zone != last_zone_styled && plant_food)
    {
        update_zone_bar_style(bar, current_zone);
        last_zone_styled = current_zone;
    }

    lv_bar_set_value(bar, map(time_pass, 0, time, 0, 100), LV_ANIM_OFF);
    lv_bar_set_value(objects.prog_bar, prog_pass, LV_ANIM_OFF);

    // 3. Текстовая информация и синхронизация
    update_progress_status();

    // Пакет статуса для пульта: активная зона и прогресс по зоне и программе.
    struct_message_pult message1 = {SYNC_WORD, 1, (uint8_t)pump_water_state, (uint8_t)!dryState, (int32_t)current_zone,
                                    time_pass, time, prog_pass, programm_time, k_dw_time};
    send_status_to_pult(message1);
}

/**
 * @brief Обрабатывает входящие сообщения из очередей ESP-NOW (ошибки передачи и команды с пульта).
 */
void handle_messages()
{
    // Неблокирующее чтение очереди результатов отправки ESP-NOW.
    EnowStatusMessage msg;
    if (xQueueReceive(esp_now_queue, &msg, 0) == pdPASS)
    {
        if (msg.status == EnowMessage::SEND_FAIL)
        {
            // Уходим в ошибку только если не удалось достучаться до реле (игнорируем ошибки связи с пультом).
            bool is_relay1 = (memcmp(msg.mac, relay1Address, 6) == 0);
            bool is_relay2 = (memcmp(msg.mac, relay2Address, 6) == 0);

            // В отладочном режиме ошибки связи с реле не переводим систему в аварию.
            if ((is_relay1 || is_relay2) && minutes == REAL_TIME_MINUTES)
            {
                // Реакцию на ошибку выполняем один раз, повторные отчёты игнорируем.
                if (!system_error_state)
                {
                    system_error_state = true;
                    display_set_brightness(70); // Снижаем яркость подсветки

                    show_comm_error_card(is_relay1 ? "реле 1" : "реле 2");
                    lv_obj_set_hidden(objects.stop, true);
                    log_addf(LOG_ERROR, "Ошибка связи с %s", is_relay1 ? "relay1" : "relay2");
                }
            }
        }
    }

    // Команды от пульта принимаем только по ESP-NOW и при включённом пульте.
    QueuePultMessage qpMsg;
    if (xQueueReceive(esp_now_queue_from_pult, &qpMsg, 0) == pdPASS)
    {
        if (esp_now && use_pult)
        {
            if (qpMsg.type == EnowMessage::START)
                action_start(NULL);
            if (qpMsg.type == EnowMessage::STOP)
                action_stop(NULL);
            if (qpMsg.type == EnowMessage::SET_K)
            {
                k_dw_time = qpMsg.value;
                save_k_dw_time();
            }
        }
    }
}

/**
 * @brief Контролирует включение и выключение насоса в зависимости от прогресса полива зоны.
 *
 * Насос работает только часть времени зоны (pump_active_pct), причём активная
 * фаза расположена по центру: половина паузы до, работа, оставшаяся пауза после.
 */
void pump_control_tick()
{
    // Подкормка выключена, полив не идёт или зона невалидна — насос должен быть выключен.
    if (!plant_food || !now_pumping || current_zone < 0 || current_zone >= PUMP_AMOUNT)
    {
        if (pump_water_state)
            pump_off();
        return;
    }

    uint32_t total_t = getDirtyWaterDurationMs(current_zone);
    if (total_t == 0)
    {
        if (pump_water_state)
            pump_off();
        return;
    }

    uint32_t elapsed = millis() - pump_timers[current_zone];

    // Расчет времени работы насоса на основе процента.
    // 64-битное умножение защищает от переполнения при больших длительностях.
    uint32_t active_duration = (uint32_t)((uint64_t)total_t * pump_active_pct / 100);
    uint32_t off_duration_total = total_t - active_duration;
    uint32_t start_offset = off_duration_total / 2;

    // Команду подаём только при смене состояния насоса, чтобы не спамить реле и журнал.
    if (elapsed >= start_offset && elapsed < (start_offset + active_duration))
    {
        if (!pump_water_state)
            pump_on();
    }
    else
    {
        if (pump_water_state)
            pump_off();
    }
}

/**
 * @brief Приостанавливает программу полива.
 *
 * Флаги is_paused/hand_paused выставляет вызывающий код; функция переводит
 * оборудование и интерфейс в состояние паузы и запоминает её начало.
 * Если активной зоны нет (пауза между зонами), зону не выключаем:
 * после возобновления следующую зону запустит periodTick().
 */
void program_pause()
{
    lv_label_set_text(objects.pause_btn_label, "Продолжить");
    lv_obj_set_style_bg_color(objects.pause_btn, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(objects.prog_bar, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_INDICATOR);
    program_pause_timer = millis();
    if (now_pumping)
        zone_off(current_zone);
    // Насос выключаем только если он реально работает, иначе не шлём лишнюю
    // команду и не пишем в журнал «подкормка стоп» при обычной паузе.
    if (pump_water_state)
        pump_off();
    update_progress_status(true);
}

/**
 * @brief Возобновляет программу полива.
 */
void program_resume()
{
    lv_label_set_text(objects.pause_btn_label, "Пауза");
    lv_obj_set_style_bg_color(objects.pause_btn, lv_color_hex(0x263238), LV_PART_MAIN);
    lv_obj_remove_local_style_prop(objects.prog_bar, LV_STYLE_BG_COLOR, LV_PART_INDICATOR);
    // Сдвигаем отметки времени на длительность паузы, чтобы прогресс зоны
    // и программы не учитывал время простоя.
    const uint32_t pause_duration = millis() - program_pause_timer;
    start_time += pause_duration;
    if (now_pumping)
    {
        pump_timers[current_zone] += pause_duration;
        zone_on(current_zone);
    }
    update_progress_status(true);
}

/**
 * @brief Опрос датчика уровня воды с антидребезгом.
 * @return true, если бак пуст, иначе false.
 */
bool update_tank_sensor_debounced()
{
    static bool lastState = LOW;
    static bool stableState = HIGH;
    static unsigned long lastDebounceTime = 0;

    bool currentState = digitalRead(LIMIT_SWITCH_PIN);

    if (currentState != lastState)
        lastDebounceTime = millis();

    if ((millis() - lastDebounceTime) > TANK_DEBOUNCE_DELAY)
    {
        if (currentState != stableState)
            stableState = currentState;
    }

    lastState = currentState;
    return (stableState == HIGH); // true, если бак пуст
}

/**
 * @brief Обновление UI во время паузы (таймер).
 * @param pause_ms Длительность паузы до следующей попытки продолжить полив.
 * @param pause_pass Сколько времени паузы уже прошло.
 * @param force Обновить UI немедленно, не дожидаясь секундного ограничения.
 */
void update_tank_pause_ui(uint32_t pause_ms, uint32_t pause_pass, bool force = false)
{
    static uint32_t last_label_update = 0;
    // Обновляем таймер не чаще раза в секунду, кроме принудительного вызова.
    if (!force && millis() - last_label_update < 1000)
        return;
    last_label_update = millis();

    // После окончания паузы показываем 0:00:00, пока ждём наполнения бака.
    uint32_t remaining_ms = pause_pass < pause_ms ? pause_ms - pause_pass : 0;
    uint32_t allSeconds = remaining_ms / 1000;
    int H = (int)(allSeconds / 3600);
    int M = (int)((allSeconds / 60) % 60);
    int S = (int)(allSeconds % 60);
    lv_label_set_text_fmt(objects.tank_time, "%d:%02d:%02d",
                          H, M, S);
    // Прогресс-бар показывает прошедшую часть паузы.
    lv_bar_set_value(objects.pause_bar, pause_ms - remaining_ms, LV_ANIM_OFF);
}

/**
 * @brief Управление паузой полива при пустом баке.
 * @param tank_is_empty Текущее состояние датчика бака.
 */
void handle_tank_pause(bool tank_is_empty)
{
    // Бак опустел при запущенной программе (в том числе между зонами) —
    // ставим автоматическую паузу. Ручную паузу не перехватываем.
    if (tank_is_empty)
    {
        // Кнопка «Стоп» видна всё время выполнения программы, в том числе
        // в промежутке между зонами, поэтому по ней определяем запуск.
        if (!is_paused && !hand_paused && !lv_obj_is_hidden(objects.stop))
        {
            is_paused = true;
            program_pause();
            uint32_t pause_ms = (uint64_t)water_pause * MS_PER_SECOND * minutes;
            lv_bar_set_range(objects.pause_bar, 0, pause_ms);
            update_tank_pause_ui(pause_ms, 0, true);
            log_add(LOG_WARN, "Бак пуст - полив на паузе");
        }
    }

    // Автоматическая пауза из-за бака: ждём истечения water_pause и наполнения бака.
    if (is_paused && !hand_paused)
    {
        uint32_t pause_ms = (uint64_t)water_pause * MS_PER_SECOND * minutes;
        uint32_t pause_pass = millis() - program_pause_timer;

        if (pause_pass >= pause_ms && !tank_is_empty)
        {
            is_paused = false;
            program_resume();
            update_tank_card(false, false);
            log_add(LOG_INFO, "Бак наполнен - полив идёт");
        }
        else
        {
            // Пауза ещё идёт или бак всё ещё пуст: показываем обратный отсчёт.
            update_tank_card(true, true);
            update_tank_pause_ui(pause_ms, pause_pass);
        }
        return;
    }

    // Программа не на автопаузе — просто показываем карточку по состоянию бака.
    update_tank_card(tank_is_empty, false);
}

/**
 * @brief Основная функция опроса и обработки состояния датчика бака.
 */
void check_tank_sensor()
{
    // if (lv_obj_has_state(objects.debug, LV_STATE_CHECKED))
    // {
    //     tank_empty = false;
    //     return;
    // }

    tank_empty = update_tank_sensor_debounced();
    handle_tank_pause(tank_empty);
}

/**
 * @brief Основной цикл управления помпами. Выполняет логику полива, обновление UI и обработку сообщений.
 *
 * Вызывается из main loop. На паузе логика полива пропускается, но опрос
 * бака и обработка сообщений с пульта продолжают работать, чтобы вовремя
 * возобновить программу или остановить её.
 */
void pump_loop()
{
    if (system_error_state)
    {
        // В аварийном состоянии управление поливом полностью отключено;
        // интерфейс продолжает обслуживаться в loop_display().
        return;
    }
    // Состояние бака проверяем до выбора следующей зоны: при пустом баке
    // автоматическая пауза должна сработать раньше periodTick().
    check_tank_sensor();
    if (!is_paused)
    {
        // Порядок важен: сначала выбираем/завершаем зону, затем управляем
        // насосом подкормки и обновляем прогресс в UI.
        periodTick();
        flowTick();
        pump_control_tick();
        update_bars();
    }
    // Обрабатываем ошибки ESP-NOW и команды с пульта в конце итерации.
    handle_messages();
}
