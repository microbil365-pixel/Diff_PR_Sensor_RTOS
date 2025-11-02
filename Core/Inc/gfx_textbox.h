/* ============================================================================
 * gfx_textbox.h
 * 텍스트 박스 헬퍼 함수
 * ============================================================================ */

#ifndef GFX_TEXTBOX_H
#define GFX_TEXTBOX_H

#include <stdint.h>
#include <stdbool.h>
#include "gfx.h"

/* ============================================================================
 * 텍스트 박스 구조체
 * ============================================================================ */
typedef enum {
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT
} text_align_t;

typedef struct {
    int16_t x;              // 박스 위치 X
    int16_t y;              // 박스 위치 Y
    uint16_t width;         // 박스 너비 (자동 계산)
    uint16_t height;        // 박스 높이 (자동 계산)
    const tFont *font;      // 사용할 폰트
    uint32_t max_value;     // 최대값 (자릿수 계산용)
    uint8_t padding;        // 내부 여백 (픽셀)
    text_align_t align;     // 텍스트 정렬
    bool show_border;       // 테두리 표시 여부
} textbox_t;

/* ============================================================================
 * 유틸리티 함수
 * ============================================================================ */

// 숫자의 자릿수 계산
uint8_t textbox_get_digit_count(uint32_t number);

// 최대값의 자릿수 계산
uint8_t textbox_get_max_digits(uint32_t max_value);

/* ============================================================================
 * 텍스트 박스 함수
 * ============================================================================ */

// 텍스트 박스 초기화 (크기 자동 계산)
void textbox_init(textbox_t *box, int16_t x, int16_t y, const tFont *font,
                  uint32_t max_value, uint8_t padding);

// 텍스트 박스 그리기 (테두리만)
void textbox_draw_border(const textbox_t *box, uint8_t color);

// 텍스트 박스 지우기
void textbox_clear(const textbox_t *box);

// 텍스트 박스에 숫자 업데이트 (부분 갱신 포함)
void textbox_update_number(const textbox_t *box, uint32_t number, bool do_refresh);

// 텍스트 박스에 소수점 숫자 업데이트 (예: 99999 -> 999.99, 폰트 크기 자동 계산)
void textbox_update_decimal(const textbox_t *box, int32_t value, uint8_t decimal_places, bool do_refresh);

// 텍스트 박스에 문자열 업데이트
void textbox_update_string(const textbox_t *box, const char *text, bool do_refresh);

/* ============================================================================
 * 고급 기능
 * ============================================================================ */

// 여러 텍스트 박스를 한번에 업데이트
typedef struct {
    textbox_t *boxes;       // 텍스트 박스 배열
    uint32_t *values;       // 값 배열
    uint8_t count;          // 박스 개수
} textbox_group_t;

// 그룹 초기화
void textbox_group_init(textbox_group_t *group, textbox_t *boxes,
                       uint32_t *values, uint8_t count);

// 그룹 전체 업데이트 (한번에 갱신)
void textbox_group_update(textbox_group_t *group);

#endif /* GFX_TEXTBOX_H */
