// gfx.h - E-paper 전용 (흑백) with Rotation Support

#ifndef GFX_H
#define GFX_H

#include <stdint.h>
#include "ssd1680_driver.h"

// ============================================================================
// 폰트 구조체
// ============================================================================
typedef struct {
    const uint8_t *data;
    uint16_t width;
    uint16_t height;
    uint16_t dataSize;
} tImage;

typedef struct {
    long int code;
    const tImage *image;
    const int image_left;
    const int image_top;
    const int char_width;
    const int char_height;
} tChar;

typedef struct {
    int length;
    const tChar *chars;
} tFont;

// ============================================================================
// 회전 모드
// ============================================================================
typedef enum {
    GFX_ROTATE_0 = 0,
    GFX_ROTATE_90 = 1,
    GFX_ROTATE_180 = 2,
    GFX_ROTATE_270 = 3
} gfx_rotation_t;

// ============================================================================
// 정렬 모드
// ============================================================================
typedef enum {
    GFX_ALIGN_LEFT = 0,    // 왼쪽 정렬
    GFX_ALIGN_CENTER = 1,  // 중앙 정렬
    GFX_ALIGN_RIGHT = 2    // 오른쪽 정렬
} gfx_align_t;

// ============================================================================
// 색상 정의 (흑백)
// ============================================================================
#define COLOR_BLACK   0
#define COLOR_WHITE   1

// ============================================================================
// 함수 선언
// ============================================================================

// 초기화
void gfx_init(uint16_t width, uint16_t height);

// 기본 그리기
void gfx_draw_pixel(int16_t x, int16_t y, uint8_t color);
void gfx_clear(uint8_t color);
void gfx_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
void gfx_draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t color);
void gfx_fill_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t color);

// 텍스트 (회전 지원) - 내부 폰트
void gfx_draw_char(int16_t x, int16_t y, char c, const tFont *font, uint8_t color, gfx_rotation_t rotation);
void gfx_draw_string(int16_t x, int16_t y, const char *str, const tFont *font, uint8_t color, gfx_rotation_t rotation);
uint16_t gfx_get_string_width(const char *str, const tFont *font);
uint16_t gfx_get_string_height(const tFont *font);

// 텍스트 박스 (단어 단위 회전, 정렬 지원) - 내부 폰트
void gfx_draw_textbox(int16_t x, int16_t y, uint16_t box_w, uint16_t box_h,
                      const char *text, const tFont *font, uint8_t color,
                      gfx_rotation_t rotation, gfx_align_t align);

// 이미지 (회전 지원)
void gfx_draw_image(int16_t x, int16_t y, const tImage *image, uint8_t color, gfx_rotation_t rotation);

// 회전된 좌표 계산 (내부 사용)
void gfx_rotate_point(int16_t x, int16_t y, int16_t cx, int16_t cy,
                      gfx_rotation_t rotation, int16_t *out_x, int16_t *out_y,
                      uint16_t width, uint16_t height);

#endif // GFX_H
