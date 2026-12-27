#ifndef ZONE_SUMMARY_H
#define ZONE_SUMMARY_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "constants.h"

struct ZoneSummary {
    uint32_t configured;
    uint32_t total_minutes;
    uint32_t queued;
    uint32_t queued_minutes;
};

inline uint32_t scale_summary_minutes(uint64_t minutes, uint32_t k_dw_time)
{
    // Округление до ближайшей целой минуты: +50 — половина делителя 100.
    return (uint32_t)((minutes * k_dw_time + 50) / 100);
}

// Сводка по настроенным зонам. Время учитывает коэффициент k_dw_time,
// как и calculate_program_time(), и округляется до целых минут.
// Зоны в очереди — настроенные зоны с pump_finished == false.
inline ZoneSummary calculate_zone_summary(const uint32_t *durations, const bool *finished, uint32_t k_dw_time)
{
    uint32_t configured = 0;
    uint32_t queued = 0;
    uint64_t configured_minutes = 0;
    uint64_t queued_minutes = 0;
    for (int i = 0; i < PUMP_AMOUNT; ++i)
    {
        if (durations[i] > 0)
        {
            ++configured;
            configured_minutes += durations[i];
            if (finished == nullptr || !finished[i])
            {
                ++queued;
                queued_minutes += durations[i];
            }
        }
    }

    return {
        configured,
        scale_summary_minutes(configured_minutes, k_dw_time),
        queued,
        scale_summary_minutes(queued_minutes, k_dw_time),
    };
}

inline void format_duration_minutes(uint32_t minutes, char *buffer, size_t size)
{
    const uint32_t hours = minutes / 60;
    const uint32_t remaining = minutes % 60;
    if (hours == 0)
        snprintf(buffer, size, "%lu мин", (unsigned long)remaining);
    else if (remaining == 0)
        snprintf(buffer, size, "%lu ч", (unsigned long)hours);
    else
        snprintf(buffer, size, "%lu ч %lu мин", (unsigned long)hours, (unsigned long)remaining);
}

// Остаток программы в минутах для шапки: округляем вверх,
// чтобы 0:00:01 отображалась как 1 мин, а не 0 мин.
inline uint32_t remaining_minutes_ceil(uint32_t remaining_ms)
{
    return (remaining_ms + 59999u) / 60000u;
}

inline void format_configured_zones(uint32_t count, char *buffer, size_t size)
{
    const uint32_t mod10 = count % 10;
    const uint32_t mod100 = count % 100;
    if (mod10 == 1 && mod100 != 11)
        snprintf(buffer, size, "Настроена %lu зона", (unsigned long)count);
    else if (mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14))
        snprintf(buffer, size, "Настроено %lu зоны", (unsigned long)count);
    else
        snprintf(buffer, size, "Настроено %lu зон", (unsigned long)count);
}

inline void format_zone_count(uint32_t count, char *buffer, size_t size)
{
    const uint32_t mod10 = count % 10;
    const uint32_t mod100 = count % 100;
    if (mod10 == 1 && mod100 != 11)
        snprintf(buffer, size, "%lu зона", (unsigned long)count);
    else if (mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14))
        snprintf(buffer, size, "%lu зоны", (unsigned long)count);
    else
        snprintf(buffer, size, "%lu зон", (unsigned long)count);
}

inline void format_zone_summary(const ZoneSummary &summary, char *buffer, size_t size, bool multiline)
{
    char duration[32];
    format_duration_minutes(summary.total_minutes, duration, sizeof(duration));
    if (multiline)
    {
        char configured[48];
        format_configured_zones(summary.configured, configured, sizeof(configured));
        snprintf(buffer, size, "%s\nОбщее время:\n%s", configured, duration);
    }
    else
    {
        char count[24];
        format_zone_count(summary.configured, count, sizeof(count));
        snprintf(buffer, size, "%s | %s", count, duration);
    }
}

inline void format_queue_summary(const ZoneSummary &summary, char *buffer, size_t size)
{
    char duration[32];
    format_duration_minutes(summary.queued_minutes, duration, sizeof(duration));
    snprintf(buffer, size, "В очереди: %s", duration);
}

#endif // ZONE_SUMMARY_H
