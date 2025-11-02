/*
 * gfx_textbox.c
 *
 *  Created on: Oct 22, 2025
 *      Author: Ryan.Hong
 */


/* ============================================================================
 * gfx_textbox.c
 * 텍스트 박스 헬퍼 함수 구현
 * ============================================================================ */

#include "gfx_textbox.h"
#include "ssd1680_driver.h"
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * 유틸리티 함수
 * ============================================================================ */

uint8_t textbox_get_digit_count(uint32_t number)
{
    if (number == 0) return 1;

    uint8_t digits = 0;
    uint32_t temp = number;
    while (temp > 0) {
        digits++;
        temp /= 10;
    }
    return digits;
}

uint8_t textbox_get_max_digits(uint32_t max_value)
{
    return textbox_get_digit_count(max_value);
}

/* ============================================================================
 * 텍스트 박스 초기화
 * ============================================================================ */

void textbox_init(textbox_t *box, int16_t x, int16_t y, const tFont *font,
                  uint32_t max_value, uint8_t padding)
{
    if (!box || !font) return;

    box->x = x;
    box->y = y;
    box->font = font;
    box->max_value = max_value;
    box->padding = padding;
    box->align = ALIGN_CENTER;
    box->show_border = false;

    // 크기 자동 계산
    uint16_t char_height = gfx_get_string_height(font);
    uint8_t max_digits = textbox_get_max_digits(max_value);
    uint16_t digit_width = gfx_get_string_width("0", font);

    box->width = digit_width * max_digits + (padding * 2);
    box->height = char_height + (padding * 2);
}

/* ============================================================================
 * 텍스트 박스 테두리 그리기
 * ============================================================================ */

void textbox_draw_border(const textbox_t *box, uint8_t color)
{
    if (!box) return;

    gfx_draw_rect(box->x, box->y, box->width, box->height, color);
}

/* ============================================================================
 * 텍스트 박스 지우기
 * ============================================================================ */

void textbox_clear(const textbox_t *box)
{
    if (!box) return;

    // 테두리 안쪽만 지우기
    if (box->show_border) {
        gfx_fill_rect(box->x + 1, box->y + 1,
                     box->width - 2, box->height - 2, COLOR_WHITE);
    } else {
        gfx_fill_rect(box->x, box->y, box->width, box->height, COLOR_WHITE);
    }
}

/* ============================================================================
 * 텍스트 박스에 숫자 업데이트
 * ============================================================================ */

void textbox_update_number(const textbox_t *box, uint32_t number, bool do_refresh)
{
    if (!box || !box->font) return;

    // 박스 지우기
    textbox_clear(box);

    // 숫자를 문자열로 변환
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%lu", (unsigned long)number);

    // 텍스트 너비 계산
    uint16_t text_width = gfx_get_string_width(buffer, box->font);
    uint16_t text_height = gfx_get_string_height(box->font);

    // 정렬에 따른 X 위치 계산
    int16_t text_x;
    switch (box->align) {
        case ALIGN_LEFT:
            text_x = box->x + box->padding;
            break;

        case ALIGN_CENTER:
            text_x = box->x + (box->width - text_width) / 2;
            break;

        case ALIGN_RIGHT:
            text_x = box->x + box->width - text_width - box->padding;
            break;

        default:
            text_x = box->x + box->padding;
            break;
    }

    // Y 위치 (중앙 정렬)
    int16_t text_y = box->y + (box->height - text_height) / 2;

    // 텍스트 그리기
    gfx_draw_string(text_x, text_y, buffer, box->font, COLOR_BLACK, GFX_ROTATE_0);

    // 필요시 화면 갱신
    if (do_refresh) {
        SSD1680_FlushFrameBuffer();
        SSD1680_Update(SSD1680_UPDATE_PARTIAL);
    }
}

/* ============================================================================
 * 텍스트 박스에 소수점 숫자 업데이트 (폰트 크기 자동 계산)
 * ============================================================================ */

// gfx_Counter 함수 외부 선언
extern const char* gfx_Counter(int32_t val, uint32_t digit_num);

void textbox_update_decimal(const textbox_t *box, int32_t value, uint8_t decimal_places, bool do_refresh)
{
    if (!box || !box->font) return;

    // 소수점 포맷팅 (gfx_Counter 사용)
    const char *text = gfx_Counter(value, decimal_places);

    // 텍스트 크기 계산 (폰트에 따라 자동)
    uint16_t text_width = gfx_get_string_width(text, box->font);
    uint16_t text_height = gfx_get_string_height(box->font);

    // 고정된 박스 영역 지우기 (textbox_init에서 계산된 크기 사용)
    gfx_fill_rect(box->x, box->y, box->width, box->height, COLOR_WHITE);

    // 정렬에 따른 X 위치 계산 (고정된 박스 너비 기준)
    int16_t text_x;
    switch (box->align) {
        case ALIGN_LEFT:
            text_x = box->x + box->padding;
            break;

        case ALIGN_CENTER:
            text_x = box->x + (box->width - text_width) / 2;
            break;

        case ALIGN_RIGHT:
            text_x = box->x + box->width - text_width - box->padding;
            break;

        default:
            text_x = box->x + box->padding;
            break;
    }

    // Y 위치 (중앙 정렬)
    int16_t text_y = box->y + (box->height - text_height) / 2;

    // 텍스트 그리기
    gfx_draw_string(text_x, text_y, text, box->font, COLOR_BLACK, GFX_ROTATE_0);

    // 필요시 화면 갱신
    if (do_refresh) {
        SSD1680_FlushFrameBuffer();
        SSD1680_Update(SSD1680_UPDATE_PARTIAL);
    }
}

/* ============================================================================
 * 텍스트 박스에 문자열 업데이트
 * ============================================================================ */

void textbox_update_string(const textbox_t *box, const char *text, bool do_refresh)
{
    if (!box || !box->font || !text) return;

    // 박스 지우기
    textbox_clear(box);

    // 텍스트 크기 계산
    uint16_t text_width = gfx_get_string_width(text, box->font);
    uint16_t text_height = gfx_get_string_height(box->font);

    // 박스를 넘어가면 잘라내기
    if (text_width > box->width - (box->padding * 2)) {
        // TODO: 텍스트 잘라내기 구현
    }

    // 정렬에 따른 X 위치 계산
    int16_t text_x;
    switch (box->align) {
        case ALIGN_LEFT:
            text_x = box->x + box->padding;
            break;

        case ALIGN_CENTER:
            text_x = box->x + (box->width - text_width) / 2;
            break;

        case ALIGN_RIGHT:
            text_x = box->x + box->width - text_width - box->padding;
            break;

        default:
            text_x = box->x + box->padding;
            break;
    }

    // Y 위치 (중앙 정렬)
    int16_t text_y = box->y + (box->height - text_height) / 2;

    // 텍스트 그리기
    gfx_draw_string(text_x, text_y, text, box->font, COLOR_BLACK, GFX_ROTATE_0);

    // 필요시 화면 갱신
    if (do_refresh) {
        SSD1680_FlushFrameBuffer();
        SSD1680_Update(SSD1680_UPDATE_PARTIAL);
    }
}

/* ============================================================================
 * 그룹 초기화
 * ============================================================================ */

void textbox_group_init(textbox_group_t *group, textbox_t *boxes,
                       uint32_t *values, uint8_t count)
{
    if (!group) return;

    group->boxes = boxes;
    group->values = values;
    group->count = count;
}

/* ============================================================================
 * 그룹 전체 업데이트
 * ============================================================================ */

void textbox_group_update(textbox_group_t *group)
{
    if (!group || !group->boxes || !group->values) return;

    // 모든 박스 업데이트 (갱신은 마지막에 한번만)
    for (uint8_t i = 0; i < group->count; i++) {
        textbox_update_number(&group->boxes[i], group->values[i], false);
    }

    // 한번에 갱신
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_PARTIAL);
}
