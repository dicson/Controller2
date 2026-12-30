/**
 * @file instruction.cpp
 * @brief Аккордеон экрана «Инструкция»: разделы с заголовками и раскрываемым текстом.
 */

#include "instruction.h"
#include "instruction_text.h"
#include "ui/screens.h"
#include "ui/fonts.h"

namespace
{
    constexpr uint32_t HEADER_BG = 0x142026;
    constexpr uint32_t HEADER_OPEN_BG = 0x19303B;
    constexpr uint32_t HEADER_BORDER = 0x273B46;
    constexpr uint32_t HEADER_OPEN_BORDER = 0x42A5F5;
    constexpr uint32_t ICON_BG = 0x1B2A33;
    constexpr uint32_t ICON_BORDER = 0x2F4652;
    constexpr uint32_t ICON_OPEN_BG = 0x2196F3;
    constexpr uint32_t ICON_OPEN_BORDER = 0x42A5F5;
    constexpr uint32_t TITLE_COLOR = 0xFFFFFF;
    constexpr uint32_t BODY_COLOR = 0xECEFF0;
    constexpr uint32_t ICON_COLOR = 0x42A5F5;
    constexpr uint32_t ICON_OPEN_COLOR = 0xFFFFFF;
    constexpr int HEADER_HEIGHT = 52;
    constexpr int HEADER_PAD_LEFT = 16;
    constexpr int HEADER_PAD_RIGHT = 8;
    constexpr int ICON_SIZE = 44;
    constexpr int BODY_PAD_X = 16;
    // Roboto 20 имеет высоту строки 24 px; добавка 4 px даёт интервал 28 px (1,4).
    constexpr int BODY_LINE_SPACE = 4;

    lv_obj_t *headers[instruction_sections_count];
    lv_obj_t *icon_buttons[instruction_sections_count];
    lv_obj_t *bodies[instruction_sections_count];
    lv_obj_t *indicators[instruction_sections_count];
    int open_section = -1;

    void apply_section_state(int index, bool open)
    {
        lv_obj_set_style_bg_color(headers[index], lv_color_hex(open ? HEADER_OPEN_BG : HEADER_BG), LV_PART_MAIN);
        lv_obj_set_style_border_color(headers[index], lv_color_hex(open ? HEADER_OPEN_BORDER : HEADER_BORDER), LV_PART_MAIN);
        lv_obj_set_style_bg_color(icon_buttons[index], lv_color_hex(open ? ICON_OPEN_BG : ICON_BG), LV_PART_MAIN);
        lv_obj_set_style_border_color(icon_buttons[index], lv_color_hex(open ? ICON_OPEN_BORDER : ICON_BORDER), LV_PART_MAIN);
        lv_obj_set_style_text_color(indicators[index], lv_color_hex(open ? ICON_OPEN_COLOR : ICON_COLOR), LV_PART_MAIN);
        lv_obj_set_hidden(bodies[index], !open);
        lv_label_set_text_static(indicators[index], open ? "–" : "+");
    }

    void header_clicked(lv_event_t *e)
    {
        const int index = (int)(intptr_t)lv_event_get_user_data(e);
        if (index < 0 || index >= instruction_sections_count)
            return;

        if (open_section == index)
        {
            apply_section_state(index, false);
            open_section = -1;
        }
        else
        {
            if (open_section >= 0)
                apply_section_state(open_section, false);
            open_section = index;
            apply_section_state(index, true);
        }
        lv_obj_update_layout(objects.instruction_list);
        if (open_section == index)
            lv_obj_scroll_to_y(objects.instruction_list,
                               lv_obj_get_y(lv_obj_get_parent(headers[index])),
                               LV_ANIM_OFF);
    }

    lv_obj_t *create_section(int index)
    {
        lv_obj_t *section = lv_obj_create(objects.instruction_list);
        lv_obj_set_width(section, lv_pct(100));
        lv_obj_set_height(section, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(section, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(section, 0, LV_PART_MAIN);
        lv_obj_set_style_radius(section, 0, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(section, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(section, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_row(section, 4, LV_PART_MAIN);
        lv_obj_set_style_layout(section, LV_LAYOUT_FLEX, LV_PART_MAIN);
        lv_obj_set_style_flex_flow(section, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN);
        lv_obj_set_style_flex_main_place(section, LV_FLEX_ALIGN_START, LV_PART_MAIN);
        lv_obj_set_style_flex_cross_place(section, LV_FLEX_ALIGN_START, LV_PART_MAIN);
        lv_obj_remove_flag(section, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(section, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t *header = lv_obj_create(section);
        lv_obj_set_width(header, lv_pct(100));
        lv_obj_set_height(header, HEADER_HEIGHT);
        lv_obj_set_style_bg_color(header, lv_color_hex(HEADER_BG), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(header, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(header, lv_color_hex(HEADER_BORDER), LV_PART_MAIN);
        lv_obj_set_style_border_width(header, 1, LV_PART_MAIN);
        lv_obj_set_style_border_opa(header, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_radius(header, 10, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(header, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_top(header, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(header, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_left(header, HEADER_PAD_LEFT, LV_PART_MAIN);
        lv_obj_set_style_pad_right(header, HEADER_PAD_RIGHT, LV_PART_MAIN);
        lv_obj_set_style_pad_column(header, 12, LV_PART_MAIN);
        lv_obj_set_style_layout(header, LV_LAYOUT_FLEX, LV_PART_MAIN);
        lv_obj_set_style_flex_flow(header, LV_FLEX_FLOW_ROW, LV_PART_MAIN);
        lv_obj_set_style_flex_main_place(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_PART_MAIN);
        lv_obj_set_style_flex_cross_place(header, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_flex_track_place(header, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(header, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t *title = lv_label_create(header);
        lv_obj_set_flex_grow(title, 1);
        lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(title, &ui_font_roboto_bold_24, LV_PART_MAIN);
        lv_obj_set_style_text_color(title, lv_color_hex(TITLE_COLOR), LV_PART_MAIN);
        lv_label_set_text_static(title, instruction_sections[index].title);

        lv_obj_t *icon_button = lv_button_create(header);
        lv_obj_set_size(icon_button, ICON_SIZE, ICON_SIZE);
        lv_obj_set_style_bg_color(icon_button, lv_color_hex(ICON_BG), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(icon_button, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_border_color(icon_button, lv_color_hex(ICON_BORDER), LV_PART_MAIN);
        lv_obj_set_style_border_width(icon_button, 1, LV_PART_MAIN);
        lv_obj_set_style_border_opa(icon_button, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_radius(icon_button, 10, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(icon_button, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_all(icon_button, 0, LV_PART_MAIN);
        lv_obj_set_style_layout(icon_button, LV_LAYOUT_FLEX, LV_PART_MAIN);
        lv_obj_set_style_flex_flow(icon_button, LV_FLEX_FLOW_ROW, LV_PART_MAIN);
        lv_obj_set_style_flex_main_place(icon_button, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_flex_cross_place(icon_button, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_flex_track_place(icon_button, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN);

        lv_obj_t *indicator = lv_label_create(icon_button);
        lv_obj_set_style_text_font(indicator, &ui_font_roboto_bold_24, LV_PART_MAIN);
        lv_obj_set_style_text_color(indicator, lv_color_hex(ICON_COLOR), LV_PART_MAIN);
        lv_label_set_text_static(indicator, "+");

        lv_obj_t *body = lv_label_create(section);
        lv_obj_set_width(body, lv_pct(100));
        lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(body, &ui_font_roboto_20, LV_PART_MAIN);
        lv_obj_set_style_text_color(body, lv_color_hex(BODY_COLOR), LV_PART_MAIN);
        lv_obj_set_style_text_line_space(body, BODY_LINE_SPACE, LV_PART_MAIN);
        lv_obj_set_style_pad_left(body, BODY_PAD_X, LV_PART_MAIN);
        lv_obj_set_style_pad_right(body, BODY_PAD_X, LV_PART_MAIN);
        lv_obj_set_style_pad_top(body, 4, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(body, 4, LV_PART_MAIN);
        lv_label_set_text_static(body, instruction_sections[index].text);
        lv_obj_set_hidden(body, true);

        lv_obj_add_event_cb(icon_button, header_clicked, LV_EVENT_RELEASED, (void *)(intptr_t)index);

        headers[index] = header;
        icon_buttons[index] = icon_button;
        bodies[index] = body;
        indicators[index] = indicator;
        return section;
    }
} // namespace

/**
 * @brief Создаёт аккордеон инструкции в списке instruction_list.
 */
void create_instruction_widgets()
{
    if (objects.instruction_list == nullptr)
        return;

    for (int i = 0; i < instruction_sections_count; i++)
        create_section(i);

    if (instruction_sections_count > 0)
    {
        open_section = 0;
        apply_section_state(0, true);
    }
    lv_obj_update_layout(objects.instruction_list);
}
