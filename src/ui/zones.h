#ifndef ZONES_H
#define ZONES_H

#include <lvgl.h>
#include "constants.h"
#include "zone_summary.h"
#include "zone_widgets.h"

lv_obj_t *get_zone_bar(int zone);
lv_obj_t *get_zone_card(int zone);
void update_zone_card_time(int zone, uint32_t minutes);
void set_active_zone_card(int zone);
void set_zone_program_summary(const ZoneSummary &summary);
void set_zone_program_running(bool running);
void update_zone_program_progress(ZoneProgramState state,
                                  uint32_t position,
                                  uint32_t total,
                                  uint32_t remaining_minutes);
void show_comm_error_card(const char *relay_name);
void create_zones_widgets();

#endif // ZONES_H
