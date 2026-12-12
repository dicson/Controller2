#include <Arduino.h>
#include <lvgl.h>
#include <stdarg.h>
#include <string.h>
#include "log.h"
#include "ui/screens.h"
#include "ui/fonts.h"

namespace
{
// Одна запись журнала. text всегда завершён нулём.
struct LogEntry
{
    uint32_t uptime_ms;
    uint8_t level;
    char text[LOG_TEXT_LEN];
};

LogEntry entries[LOG_CAPACITY];
int oldest = 0;   // индекс самой старой записи
int entries_count = 0;
uint32_t change_counter = 0;
uint32_t rendered_counter = 0; // счётчик на момент последней отрисовки экрана

// Копирует строку с обрезанием до dst_size - 1 байт, не разрывая UTF-8.
void copy_truncated(char *dst, const char *src, size_t dst_size)
{
    size_t max_len = dst_size - 1;
    size_t len = strnlen(src, max_len);

    // Строка не влезла целиком: откатываемся к началу последнего символа,
    // иначе в конце останется «хвост» из байтов продолжения UTF-8.
    if (src[len] != '\0')
    {
        while (len > 0 && (src[len] & 0xC0) == 0x80)
            len--;
    }

    memcpy(dst, src, len);
    dst[len] = '\0';
}

const LogEntry &entry_at(int index)
{
    return entries[(oldest + index) % LOG_CAPACITY];
}

lv_color_t color_for(uint8_t level)
{
    switch (level)
    {
    case LOG_WARN:
        return lv_color_hex(0xFFA500);
    case LOG_ERROR:
        return lv_color_hex(0xFF5050);
    default:
        return lv_color_hex(0xFFFFFF);
    }
}

void render_entry(int index)
{
    const LogEntry &entry = entry_at(index);

    uint32_t seconds = entry.uptime_ms / 1000;
    char line[LOG_TEXT_LEN + 16];
    snprintf(line, sizeof(line), "%02u:%02u:%02u  %s",
             (unsigned)((seconds / 3600) % 24),
             (unsigned)((seconds / 60) % 60),
             (unsigned)(seconds % 60),
             entry.text);

    lv_obj_t *label = lv_label_create(objects.log_list);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_font(label, &ui_font_ubuntu_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, color_for(entry.level), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(label, line);
}
} // namespace

void log_add(LogLevel level, const char *text)
{
    if (text == nullptr)
        return;

    // Индекс для записи считаем до сдвига головы, иначе при полном буфере
    // запись затрёт не самую старую, а соседнюю ячейку.
    int write_index = (oldest + entries_count) % LOG_CAPACITY;
    if (entries_count == LOG_CAPACITY)
        oldest = (oldest + 1) % LOG_CAPACITY;
    else
        entries_count++;

    LogEntry &entry = entries[write_index];
    entry.uptime_ms = millis();
    entry.level = (uint8_t)level;
    copy_truncated(entry.text, text, LOG_TEXT_LEN);

    change_counter++;
    Serial.println(entry.text);
}

void log_addf(LogLevel level, const char *fmt, ...)
{
    if (fmt == nullptr)
        return;

    char buffer[LOG_TEXT_LEN];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    log_add(level, buffer);
}

void log_clear()
{
    oldest = 0;
    entries_count = 0;
    change_counter++;
}

uint32_t log_counter()
{
    return change_counter;
}

int log_count()
{
    return entries_count;
}

const char *log_text(int index)
{
    if (index < 0 || index >= entries_count)
        return "";
    return entry_at(index).text;
}

uint32_t log_uptime_ms(int index)
{
    if (index < 0 || index >= entries_count)
        return 0;
    return entry_at(index).uptime_ms;
}

LogLevel log_level(int index)
{
    if (index < 0 || index >= entries_count)
        return LOG_INFO;
    return (LogLevel)entry_at(index).level;
}

void log_screen_refresh()
{
    if (objects.log_list == nullptr)
        return;

    // lv_obj_clean() удаляет и метку-заглушку, поэтому указатель обнуляем.
    lv_obj_clean(objects.log_list);
    objects.log_empty = nullptr;

    lv_obj_set_layout(objects.log_list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(objects.log_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(objects.log_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(objects.log_list, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(objects.log_list, 2, LV_PART_MAIN);
    lv_obj_add_flag(objects.log_list, LV_OBJ_FLAG_SCROLLABLE);

    if (log_count() == 0)
    {
        lv_obj_t *label = lv_label_create(objects.log_list);
        lv_obj_set_style_text_font(label, &ui_font_ubuntu_20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(0x808080), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(label, "Журнал пуст");
    }
    else
    {
        for (int i = 0; i < log_count(); i++)
            render_entry(i);

        // Свежие записи внизу — прокручиваем к последней.
        lv_obj_update_layout(objects.log_list);
        lv_obj_scroll_to_y(objects.log_list, LV_COORD_MAX, LV_ANIM_OFF);
    }

    rendered_counter = change_counter;
}

void log_screen_tick()
{
    if (objects.log == nullptr || lv_screen_active() != objects.log)
        return;
    if (rendered_counter == change_counter)
        return;

    log_screen_refresh();
}
