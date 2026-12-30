#ifndef ZONE_WIDGETS_H
#define ZONE_WIDGETS_H

#include <lvgl.h>
#include <stdint.h>

#include "zone_summary.h"

// Доступ к элементам карточек зон на главном экране.
// Карточки создаются в рукописном src/ui/zones.cpp, поэтому обращения
// из логики идут через эти функции, а не по индексу в bars_panel.
lv_obj_t *get_zone_bar(int zone);
lv_obj_t *get_zone_card(int zone);

// Обновляет подпись времени в карточке зоны.
void update_zone_card_time(int zone, uint32_t minutes);

// Подсвечивает карточку активной зоны; -1 сбрасывает подсветку.
void set_active_zone_card(int zone);
// Отмечает карточку зоны как завершённую и возвращает её в очередь ожидания.
void set_zone_card_finished(int zone);
void set_zone_card_queued(int zone);
// Обновляет оставшееся время на карточке активной зоны.
void update_zone_card_remaining(int zone, uint32_t remaining_ms);

// Сводка по настроенным зонам в заголовке панели.
void set_zone_program_summary(const ZoneSummary &summary);

// Состояние текущей программы в заголовке панели.
enum class ZoneProgramState : uint8_t {
    Running,
    Paused,
    WaitingForWater,
};

void set_zone_program_running(bool running);
void update_zone_program_progress(ZoneProgramState state,
                                  uint32_t position,
                                  uint32_t total,
                                  uint32_t remaining_minutes);

// Карточка ошибки связи с блоком реле; сама карточка создаётся в EEZ Studio.
void show_comm_error_card(const char *relay_name);

// Строка итога завершённой или остановленной программы на месте шкалы прогресса.
// zones_done — число политых зон, zones_total — всего настроено зон,
// minutes_done — расчётное время политых зон в минутах.
void show_zone_program_status(bool completed,
                              uint32_t zones_done,
                              uint32_t zones_total,
                              uint32_t minutes_done);
void hide_zone_program_status();

#endif // ZONE_WIDGETS_H
