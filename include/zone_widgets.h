#ifndef ZONE_WIDGETS_H
#define ZONE_WIDGETS_H

#include <lvgl.h>
#include <stdint.h>

#include "zone_summary.h"

// Доступ к элементам карточек зон на главном экране.
// Карточки создаются в рукописном src/ui/zones.h, поэтому обращения
// из логики идут через эти функции, а не по индексу в bars_panel.
lv_obj_t *get_zone_bar(int zone);
lv_obj_t *get_zone_card(int zone);

// Обновляет подпись времени в карточке зоны.
void update_zone_card_time(int zone, uint32_t minutes);

// Подсвечивает карточку активной зоны; -1 сбрасывает подсветку.
void set_active_zone_card(int zone);

// Сводка по настроенным зонам в заголовке панели.
void set_zone_program_summary(const ZoneSummary &summary);
void set_zone_program_summary_visible(bool visible);

#endif // ZONE_WIDGETS_H
