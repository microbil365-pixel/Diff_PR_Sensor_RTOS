// gfx_external.h - 외부 플래시 폰트 지원 (External Flash Font Support)

#ifndef GFX_EXTERNAL_H
#define GFX_EXTERNAL_H

#include "gfx.h"
#include "flash_asset.h"

// ============================================================================
// 외부 플래시 폰트 함수 (External Flash Font Functions)
// ============================================================================

// 텍스트 (회전 지원) - 외부 플래시 폰트
void gfx_draw_char_external(int16_t x, int16_t y, char c, tFont_External *font,
                            uint8_t color, gfx_rotation_t rotation);
void gfx_draw_string_external(int16_t x, int16_t y, const char *str, tFont_External *font,
                              uint8_t color, gfx_rotation_t rotation);
uint16_t gfx_get_string_width_external(const char *str, tFont_External *font);

// 텍스트 박스 (단어 단위 회전, 정렬 지원) - 외부 플래시 폰트
void gfx_draw_textbox_external(int16_t x, int16_t y, uint16_t box_w, uint16_t box_h,
                               const char *text, tFont_External *font, uint8_t color,
                               gfx_rotation_t rotation, gfx_align_t align);

#endif // GFX_EXTERNAL_H
