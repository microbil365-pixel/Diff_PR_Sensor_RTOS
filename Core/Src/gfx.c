// gfx.c - E-paper 전용 (흑백) with Rotation Support
// FIXED: tImage dataSize 문제 해결

#include "gfx.h"
#include "gfx_external.h"
#include "ssd1680_driver.h"
#include <string.h>
#include <stdlib.h>

// 전역 변수
static uint16_t screen_width = 0;
static uint16_t screen_height = 0;

// ============================================================================
// 초기화
// ============================================================================
void gfx_init(uint16_t width, uint16_t height) {
    screen_width = width;
    screen_height = height;
}

// ============================================================================
// 픽셀 그리기 (드라이버의 SetPixel 사용)
// ============================================================================
void gfx_draw_pixel(int16_t x, int16_t y, uint8_t color) {
    SSD1680_SetPixel(x, y, color);
}

// ============================================================================
// 화면 지우기
// ============================================================================
void gfx_clear(uint8_t color) {
    SSD1680_Clear(color ? 0xFF : 0x00);
}

// ============================================================================
// 사각형 채우기
// ============================================================================
void gfx_fill_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t color) {
    // 경계 체크
    if (x >= screen_width || y >= screen_height) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > screen_width) w = screen_width - x;
    if (y + h > screen_height) h = screen_height - y;
    if (w <= 0 || h <= 0) return;

    // 사각형 그리기
    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++) {
            gfx_draw_pixel(x + i, y + j, color);
        }
    }
}

// ============================================================================
// 선 그리기 (Bresenham 알고리즘)
// ============================================================================
void gfx_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color) {
    int16_t dx = x1 - x0;
    int16_t dy = y1 - y0;

    int16_t sx = (dx > 0) ? 1 : -1;
    int16_t sy = (dy > 0) ? 1 : -1;

    dx = (dx > 0) ? dx : -dx;
    dy = (dy > 0) ? dy : -dy;

    int16_t err = dx - dy;

    while (1) {
        gfx_draw_pixel(x0, y0, color);

        if (x0 == x1 && y0 == y1) break;

        int16_t e2 = 2 * err;

        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }

        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

// ============================================================================
// 사각형 테두리
// ============================================================================
void gfx_draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t color) {
    gfx_draw_line(x, y, x + w - 1, y, color);           // 위
    gfx_draw_line(x, y + h - 1, x + w - 1, y + h - 1, color); // 아래
    gfx_draw_line(x, y, x, y + h - 1, color);           // 왼쪽
    gfx_draw_line(x + w - 1, y, x + w - 1, y + h - 1, color); // 오른쪽
}

// ============================================================================
// 회전된 좌표 계산 (로컬 좌표계 기준)
// ============================================================================
void gfx_rotate_point(int16_t x, int16_t y, int16_t cx, int16_t cy,
                      gfx_rotation_t rotation, int16_t *out_x, int16_t *out_y,
                      uint16_t width, uint16_t height) {
    int16_t rel_x = x - cx;
    int16_t rel_y = y - cy;

    switch (rotation) {
        case GFX_ROTATE_0:
            *out_x = cx + rel_x;
            *out_y = cy + rel_y;
            break;

        case GFX_ROTATE_90:  // 반시계방향 90도
            *out_x = cx - rel_y;
            *out_y = cy + rel_x;
            break;

        case GFX_ROTATE_180:
            *out_x = cx - rel_x;
            *out_y = cy - rel_y;
            break;

        case GFX_ROTATE_270:  // 반시계방향 270도 (시계방향 90도)
            *out_x = cx + rel_y;
            *out_y = cy - rel_x;
            break;

        default:
            *out_x = cx + rel_x;
            *out_y = cy + rel_y;
            break;
    }
}

// ============================================================================
// 문자 출력 (회전 지원) - dataSize 문제 수정
// ============================================================================
void gfx_draw_char(int16_t x, int16_t y, char c, const tFont *font, uint8_t color, gfx_rotation_t rotation) {
    if (!font || !font->chars) return;

    // 폰트에서 문자 찾기
    const tChar *ch = NULL;
    for (int i = 0; i < font->length; i++) {
        if (font->chars[i].code == (long int)c) {
            ch = &font->chars[i];
            break;
        }
    }

    if (!ch || !ch->image || !ch->image->data) return;

    const tImage *img = ch->image;
    int16_t char_width = ch->char_width;
    int16_t char_height = ch->char_height;

    // 회전 중심점 계산
    int16_t cx = x;
    int16_t cy = y;

    // 수정: 실제 데이터 크기 계산 (tImage의 dataSize가 잘못된 경우 대비)
    uint32_t bytes_per_row = (char_width + 7) / 8;
    uint32_t total_bytes = bytes_per_row * char_height;

    // 문자 렌더링
    for (int16_t j = 0; j < char_height; j++) {
        for (int16_t i = 0; i < char_width; i++) {
            // 비트맵에서 픽셀 읽기
            uint32_t byte_index = j * bytes_per_row + (i / 8);
            uint8_t bit_index = 7 - (i % 8);

            // 수정: img->dataSize 대신 계산된 total_bytes 사용
            if (byte_index < total_bytes) {
                uint8_t byte = img->data[byte_index];
                uint8_t pixel = (byte >> bit_index) & 0x01;

                // 픽셀이 0이면 전경색으로 그리기 (폰트가 0=전경색)
                if (!pixel) {
                    int16_t rot_x, rot_y;
                    gfx_rotate_point(i, j, 0, 0, rotation, &rot_x, &rot_y, char_width, char_height);
                    gfx_draw_pixel(cx + rot_x, cy + rot_y, color);
                }
            }
        }
    }
}

// ============================================================================
// 문자열 출력 (회전 지원)
// ============================================================================
void gfx_draw_string(int16_t x, int16_t y, const char *str, const tFont *font, uint8_t color, gfx_rotation_t rotation) {
    if (!str || !font) return;

    int16_t cursor_x = x;
    int16_t cursor_y = y;

    while (*str) {
        // 폰트에서 문자 찾기
        const tChar *ch = NULL;
        for (int i = 0; i < font->length; i++) {
            if (font->chars[i].code == (long int)*str) {
                ch = &font->chars[i];
                break;
            }
        }

        if (ch) {
            gfx_draw_char(cursor_x, cursor_y, *str, font, color, rotation);

            // 회전에 따라 커서 이동
            switch (rotation) {
                case GFX_ROTATE_0:
                    cursor_x += ch->char_width;
                    break;
                case GFX_ROTATE_90:
                    cursor_y += ch->char_width;
                    break;
                case GFX_ROTATE_180:
                    cursor_x -= ch->char_width;
                    break;
                case GFX_ROTATE_270:
                    cursor_y -= ch->char_width;
                    break;
            }
        }

        str++;
    }
}

// ============================================================================
// 문자열 너비 계산
// ============================================================================
uint16_t gfx_get_string_width(const char *str, const tFont *font) {
    if (!str || !font) return 0;

    uint16_t width = 0;

    while (*str) {
        for (int i = 0; i < font->length; i++) {
            if (font->chars[i].code == (long int)*str) {
                width += font->chars[i].char_width;
                break;
            }
        }
        str++;
    }

    return width;
}

// ============================================================================
// 문자열 높이 계산
// ============================================================================
uint16_t gfx_get_string_height(const tFont *font) {
    if (!font || !font->chars || font->length == 0) return 0;
    return font->chars[0].char_height;
}

// ============================================================================
// 텍스트 박스 (단어 단위 회전 지원)
// ============================================================================
void gfx_draw_textbox(int16_t x, int16_t y, uint16_t box_w, uint16_t box_h,
                      const char *text, const tFont *font, uint8_t color,
                      gfx_rotation_t rotation, gfx_align_t align) {
    if (!text || !font) return;

    int16_t cursor_x = x;
    int16_t cursor_y = y;
    uint16_t line_height = gfx_get_string_height(font) + 2;

    // 공백이 없는 경우 전체 텍스트를 바로 그리기 (정렬 적용)
    const char *space_pos = strchr(text, ' ');
    if (space_pos == NULL) {
        uint16_t text_width = gfx_get_string_width(text, font);

        // 정렬에 따라 시작 위치 조정
        switch (rotation) {
            case GFX_ROTATE_0:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_x = x + (box_w - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_x = x + box_w - text_width;
                }
                break;
            case GFX_ROTATE_90:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_y = y + (box_h - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_y = y + box_h - text_width;
                }
                break;
            case GFX_ROTATE_180:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_x = x - (box_w - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_x = x - box_w + text_width;
                }
                break;
            case GFX_ROTATE_270:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_y = y - (box_h - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_y = y - box_h + text_width;
                }
                break;
        }

        // 공백 없음 - 전체 문자열 그리기
        gfx_draw_string(cursor_x, cursor_y, text, font, color, rotation);
        return;
    }

    // 공백이 있는 경우 - 기존 단어 단위 처리
    char buffer[256];
    strncpy(buffer, text, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';

    char *word = strtok(buffer, " ");

    while (word != NULL) {
        uint16_t word_width = gfx_get_string_width(word, font);
        uint16_t space_width = gfx_get_string_width(" ", font);

        // 회전에 따른 줄바꿈 처리
        bool need_newline = false;

        switch (rotation) {
            case GFX_ROTATE_0:
                if (cursor_x + word_width > x + box_w) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_90:
                if (cursor_y + word_width > y + box_h) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_180:
                if (cursor_x - word_width < x - box_w) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_270:
                if (cursor_y - word_width < y - box_h) {
                    need_newline = true;
                }
                break;
        }

        if (need_newline) {
            // 다음 줄로 이동
            switch (rotation) {
                case GFX_ROTATE_0:
                    cursor_x = x;
                    cursor_y += line_height;
                    if (cursor_y + line_height > y + box_h) return;  // 박스 초과
                    break;
                case GFX_ROTATE_90:
                    cursor_y = y;
                    cursor_x -= line_height;
                    if (cursor_x < x - box_w) return;
                    break;
                case GFX_ROTATE_180:
                    cursor_x = x;
                    cursor_y -= line_height;
                    if (cursor_y < y - box_h) return;
                    break;
                case GFX_ROTATE_270:
                    cursor_y = y;
                    cursor_x += line_height;
                    if (cursor_x > x + box_w) return;
                    break;
            }
        }

        // 단어 그리기
        gfx_draw_string(cursor_x, cursor_y, word, font, color, rotation);

        // 커서 이동
        switch (rotation) {
            case GFX_ROTATE_0:
                cursor_x += word_width + space_width;
                break;
            case GFX_ROTATE_90:
                cursor_y += word_width + space_width;
                break;
            case GFX_ROTATE_180:
                cursor_x -= word_width + space_width;
                break;
            case GFX_ROTATE_270:
                cursor_y -= word_width + space_width;
                break;
        }

        word = strtok(NULL, " ");
    }
}

// ============================================================================
// 이미지 그리기 (회전 지원) - dataSize 문제 수정
// ============================================================================
void gfx_draw_image(int16_t x, int16_t y, const tImage *image, uint8_t color, gfx_rotation_t rotation) {
    if (!image || !image->data) return;

    uint16_t img_width = image->width;
    uint16_t img_height = image->height;

    // 회전 중심점
    int16_t cx = x;
    int16_t cy = y;

    // 수정: 실제 데이터 크기 계산
    uint32_t bytes_per_row = (img_width + 7) / 8;
    uint32_t total_bytes = bytes_per_row * img_height;

    for (uint16_t j = 0; j < img_height; j++) {
        for (uint16_t i = 0; i < img_width; i++) {
            // 비트맵에서 픽셀 읽기
            uint32_t byte_index = j * bytes_per_row + (i / 8);
            uint8_t bit_index = 7 - (i % 8);

            // 수정: image->dataSize 대신 계산된 total_bytes 사용
            if (byte_index < total_bytes) {
                uint8_t byte = image->data[byte_index];
                uint8_t pixel = (byte >> bit_index) & 0x01;

                // 픽셀이 0이면 전경색으로 그리기
                if (!pixel) {
                    int16_t rot_x, rot_y;
                    gfx_rotate_point(i, j, 0, 0, rotation, &rot_x, &rot_y, img_width, img_height);
                    gfx_draw_pixel(cx + rot_x, cy + rot_y, color);
                }
            }
        }
    }
}

// ============================================================================
// 외부 플래시 폰트 지원 (External Flash Font Support)
// ============================================================================

// ============================================================================
// 문자 출력 (회전 지원) - 외부 플래시 폰트
// ============================================================================
void gfx_draw_char_external(int16_t x, int16_t y, char c, tFont_External *font,
                            uint8_t color, gfx_rotation_t rotation) {
    if (!font || !font->flash) return;

    // 외부 플래시에서 문자 정보 가져오기
    tChar_External ch;
    if (!asset_get_external_char(font, c, &ch)) {
        return; // 문자를 찾지 못함
    }

    // 문자 이미지 데이터 크기 계산
    uint32_t bytes_per_row = (ch.char_width + 7) / 8;
    uint32_t image_size = bytes_per_row * ch.char_height;

    // 캐시 버퍼 사용 가능 여부 확인
    if (image_size > font->cache_size) {
        return; // 캐시 버퍼가 너무 작음
    }

    // 문자 이미지 데이터 로드
    if (!asset_load_char_image(font, &ch, font->cache_buffer, font->cache_size)) {
        return;
    }

    // 회전 중심점
    int16_t cx = x;
    int16_t cy = y;

    // 문자 렌더링
    for (int16_t j = 0; j < ch.char_height; j++) {
        for (int16_t i = 0; i < ch.char_width; i++) {
            // 비트맵에서 픽셀 읽기
            uint32_t byte_index = j * bytes_per_row + (i / 8);
            uint8_t bit_index = 7 - (i % 8);

            if (byte_index < image_size) {
                uint8_t byte = font->cache_buffer[byte_index];
                uint8_t pixel = (byte >> bit_index) & 0x01;

                // 픽셀이 0이면 전경색으로 그리기
                if (!pixel) {
                    int16_t rot_x, rot_y;
                    gfx_rotate_point(i, j, 0, 0, rotation, &rot_x, &rot_y, ch.char_width, ch.char_height);
                    gfx_draw_pixel(cx + rot_x, cy + rot_y, color);
                }
            }
        }
    }
}

// ============================================================================
// 문자열 출력 (회전 지원) - 외부 플래시 폰트
// ============================================================================
void gfx_draw_string_external(int16_t x, int16_t y, const char *str, tFont_External *font,
                              uint8_t color, gfx_rotation_t rotation) {
    if (!str || !font || !font->flash) return;

    int16_t cursor_x = x;
    int16_t cursor_y = y;

    while (*str) {
        // 외부 플래시에서 문자 정보 가져오기
        tChar_External ch;
        if (asset_get_external_char(font, *str, &ch)) {
            gfx_draw_char_external(cursor_x, cursor_y, *str, font, color, rotation);

            // 회전에 따라 커서 이동
            switch (rotation) {
                case GFX_ROTATE_0:
                    cursor_x += ch.char_width;
                    break;
                case GFX_ROTATE_90:
                    cursor_y += ch.char_width;
                    break;
                case GFX_ROTATE_180:
                    cursor_x -= ch.char_width;
                    break;
                case GFX_ROTATE_270:
                    cursor_y -= ch.char_width;
                    break;
            }
        }

        str++;
    }
}

// ============================================================================
// 문자열 너비 계산 - 외부 플래시 폰트
// ============================================================================
uint16_t gfx_get_string_width_external(const char *str, tFont_External *font) {
    if (!str || !font || !font->flash) return 0;

    uint16_t width = 0;

    while (*str) {
        tChar_External ch;
        if (asset_get_external_char(font, *str, &ch)) {
            width += ch.char_width;
        }
        str++;
    }

    return width;
}

// ============================================================================
// 텍스트 박스 (단어 단위 회전 지원) - 외부 플래시 폰트
// ============================================================================
void gfx_draw_textbox_external(int16_t x, int16_t y, uint16_t box_w, uint16_t box_h,
                               const char *text, tFont_External *font, uint8_t color,
                               gfx_rotation_t rotation, gfx_align_t align) {
    if (!text || !font || !font->flash) return;

    int16_t cursor_x = x;
    int16_t cursor_y = y;

    // 첫 번째 문자에서 높이 얻기
    tChar_External first_ch;
    uint16_t line_height = 0;
    if (asset_get_external_char(font, text[0], &first_ch)) {
        line_height = first_ch.char_height + 2;
    } else {
        line_height = 20; // 기본값
    }

    // 공백이 없는 경우 전체 텍스트를 바로 그리기 (정렬 적용)
    const char *space_pos = strchr(text, ' ');
    if (space_pos == NULL) {
        uint16_t text_width = gfx_get_string_width_external(text, font);

        // 정렬에 따라 시작 위치 조정
        switch (rotation) {
            case GFX_ROTATE_0:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_x = x + (box_w - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_x = x + box_w - text_width;
                }
                break;
            case GFX_ROTATE_90:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_y = y + (box_h - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_y = y + box_h - text_width;
                }
                break;
            case GFX_ROTATE_180:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_x = x - (box_w - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_x = x - box_w + text_width;
                }
                break;
            case GFX_ROTATE_270:
                if (align == GFX_ALIGN_CENTER) {
                    cursor_y = y - (box_h - text_width) / 2;
                } else if (align == GFX_ALIGN_RIGHT) {
                    cursor_y = y - box_h + text_width;
                }
                break;
        }

        // 공백 없음 - 전체 문자열 그리기
        gfx_draw_string_external(cursor_x, cursor_y, text, font, color, rotation);
        return;
    }

    // 공백이 있는 경우 - 단어 단위 처리
    char buffer[256];
    strncpy(buffer, text, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';

    char *word = strtok(buffer, " ");

    while (word != NULL) {
        uint16_t word_width = gfx_get_string_width_external(word, font);
        uint16_t space_width = 4; // 기본 공백 너비

        // 회전에 따른 줄바꿈 처리
        bool need_newline = false;

        switch (rotation) {
            case GFX_ROTATE_0:
                if (cursor_x + word_width > x + box_w) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_90:
                if (cursor_y + word_width > y + box_h) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_180:
                if (cursor_x - word_width < x - box_w) {
                    need_newline = true;
                }
                break;
            case GFX_ROTATE_270:
                if (cursor_y - word_width < y - box_h) {
                    need_newline = true;
                }
                break;
        }

        if (need_newline) {
            // 다음 줄로 이동
            switch (rotation) {
                case GFX_ROTATE_0:
                    cursor_x = x;
                    cursor_y += line_height;
                    if (cursor_y + line_height > y + box_h) return;
                    break;
                case GFX_ROTATE_90:
                    cursor_y = y;
                    cursor_x -= line_height;
                    if (cursor_x < x - box_w) return;
                    break;
                case GFX_ROTATE_180:
                    cursor_x = x;
                    cursor_y -= line_height;
                    if (cursor_y < y - box_h) return;
                    break;
                case GFX_ROTATE_270:
                    cursor_y = y;
                    cursor_x += line_height;
                    if (cursor_x > x + box_w) return;
                    break;
            }
        }

        // 단어 그리기
        gfx_draw_string_external(cursor_x, cursor_y, word, font, color, rotation);

        // 커서 이동
        switch (rotation) {
            case GFX_ROTATE_0:
                cursor_x += word_width + space_width;
                break;
            case GFX_ROTATE_90:
                cursor_y += word_width + space_width;
                break;
            case GFX_ROTATE_180:
                cursor_x -= word_width + space_width;
                break;
            case GFX_ROTATE_270:
                cursor_y -= word_width + space_width;
                break;
        }

        word = strtok(NULL, " ");
    }
}
