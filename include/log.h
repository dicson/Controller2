#ifndef LOG_H
#define LOG_H

#include <stdint.h>

// Кольцевой буфер событий: 64 записи по 64 байта (около 4,5 КБ статической памяти).
constexpr int LOG_CAPACITY = 64;
constexpr int LOG_TEXT_LEN = 64;

// Уровень записи: от информационной до ошибки. Используется для окраски строки.
enum LogLevel : uint8_t
{
    LOG_INFO = 0,
    LOG_WARN = 1,
    LOG_ERROR = 2
};

// Добавляет запись с текущим временем работы (millis) и дублирует её в Serial.
void log_add(LogLevel level, const char *text);

// То же самое, но с форматированием в стиле printf.
void log_addf(LogLevel level, const char *fmt, ...);

// Полностью очищает журнал.
void log_clear();

// Счётчик изменений: растёт при каждой добавленной записи и при очистке.
uint32_t log_counter();

// Текущее число записей (0..LOG_CAPACITY), 0 — самая старая.
int log_count();

const char *log_text(int index);
uint32_t log_uptime_ms(int index);
LogLevel log_level(int index);

// Перерисовывает содержимое открытого экрана журнала.
void log_screen_refresh();

// Вызывается из loop_display(): обновляет экран, если журнал изменился.
void log_screen_tick();

#endif // LOG_H
