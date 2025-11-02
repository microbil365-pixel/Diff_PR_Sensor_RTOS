// flash_writer.c - 외부 Flash에 폰트/이미지 기록 구현

#include "flash_writer.h"
#include <string.h>

// ============================================================================
// Private Functions
// ============================================================================

static uint32_t next_font_offset = 0x1000;    // 폰트 파티션: 테이블 다음부터 시작
static uint32_t next_image_offset = 0x1000;   // 이미지 파티션: 테이블 다음부터 시작

// ============================================================================
// Flash 초기화
// ============================================================================

bool flash_writer_initialize_flash(asset_manager_t *mgr) {
    if (!mgr || !mgr->initialized) return false;

    // 폰트 파티션 초기화
    if (!asset_create_table(mgr, ASSET_TYPE_FONT)) {
        return false;
    }

    // 이미지 파티션 초기화
    if (!asset_create_table(mgr, ASSET_TYPE_IMAGE)) {
        return false;
    }

    // 오프셋 초기화
    next_font_offset = sizeof(asset_table_t);
    next_image_offset = sizeof(asset_table_t);

    return true;
}

// ============================================================================
// 폰트 기록
// ============================================================================

bool flash_writer_write_font(asset_manager_t *mgr, const char *font_name, const tFont *font) {
    if (!mgr || !mgr->initialized || !font_name || !font) return false;

    // 1. 외부 Flash 형식으로 변환할 데이터 준비
    uint32_t total_size = 0;

    // Font Header 크기
    total_size += sizeof(tFont_External_Header);

    // Character Array 크기
    total_size += font->length * sizeof(tChar_External);

    // Image Data 크기 계산
    for (int i = 0; i < font->length; i++) {
        uint32_t bytes_per_row = (font->chars[i].char_width + 7) / 8;
        uint32_t image_size = bytes_per_row * font->chars[i].char_height;
        total_size += image_size;
    }

    // 2. 메모리 할당
    uint8_t *buffer = (uint8_t *)malloc(total_size);
    if (!buffer) return false;

    uint32_t write_pos = 0;

    // 3. Font Header 작성
    tFont_External_Header *header = (tFont_External_Header *)buffer;
    header->length = font->length;
    header->chars_offset = sizeof(tFont_External_Header);
    write_pos += sizeof(tFont_External_Header);

    // 4. Character Array 작성
    tChar_External *chars = (tChar_External *)(buffer + write_pos);
    uint32_t image_offset = sizeof(tFont_External_Header) + (font->length * sizeof(tChar_External));

    for (int i = 0; i < font->length; i++) {
        chars[i].code = font->chars[i].code;
        chars[i].image_offset = image_offset;
        chars[i].image_left = font->chars[i].image_left;
        chars[i].image_top = font->chars[i].image_top;
        chars[i].char_width = font->chars[i].char_width;
        chars[i].char_height = font->chars[i].char_height;

        // 이미지 크기 계산
        uint32_t bytes_per_row = (font->chars[i].char_width + 7) / 8;
        uint32_t image_size = bytes_per_row * font->chars[i].char_height;
        image_offset += image_size;
    }
    write_pos += font->length * sizeof(tChar_External);

    // 5. Image Data 복사
    for (int i = 0; i < font->length; i++) {
        uint32_t bytes_per_row = (font->chars[i].char_width + 7) / 8;
        uint32_t image_size = bytes_per_row * font->chars[i].char_height;

        memcpy(buffer + write_pos, font->chars[i].image->data, image_size);
        write_pos += image_size;
    }

    // 6. Asset Header 생성
    asset_header_t asset_hdr;
    memset(&asset_hdr, 0, sizeof(asset_header_t));

    asset_hdr.magic = ASSET_MAGIC;
    asset_hdr.type = ASSET_TYPE_FONT;
    strncpy(asset_hdr.name, font_name, sizeof(asset_hdr.name) - 1);
    asset_hdr.size = total_size;
    asset_hdr.offset = next_font_offset;
    asset_hdr.checksum = asset_calculate_checksum(buffer, total_size);

    // 7. Flash에 데이터 기록
    bool result = asset_write_data(mgr, &asset_hdr, buffer, total_size);

    if (result) {
        // 8. Asset Table에 엔트리 추가
        result = asset_add_entry(mgr, ASSET_TYPE_FONT, &asset_hdr);

        if (result) {
            // 다음 에셋을 위해 오프셋 업데이트
            next_font_offset += total_size;

            // 섹터 정렬 (4KB)
            if (next_font_offset % W25QXX_SECTOR_SIZE != 0) {
                next_font_offset = ((next_font_offset / W25QXX_SECTOR_SIZE) + 1) * W25QXX_SECTOR_SIZE;
            }
        }
    }

    free(buffer);
    return result;
}

// ============================================================================
// 이미지 기록
// ============================================================================

bool flash_writer_write_image(asset_manager_t *mgr, const char *image_name, const tImage *image) {
    if (!mgr || !mgr->initialized || !image_name || !image) return false;

    // 1. 외부 Flash 형식으로 변환
    tImage_External_Header img_header;
    img_header.width = image->width;
    img_header.height = image->height;
    img_header.data_offset = sizeof(tImage_External_Header);

    // 이미지 데이터 크기 계산
    uint32_t bytes_per_row = (image->width + 7) / 8;
    uint32_t data_size = bytes_per_row * image->height;
    img_header.data_size = data_size;

    uint32_t total_size = sizeof(tImage_External_Header) + data_size;

    // 2. 메모리 할당
    uint8_t *buffer = (uint8_t *)malloc(total_size);
    if (!buffer) return false;

    // 3. 헤더 복사
    memcpy(buffer, &img_header, sizeof(tImage_External_Header));

    // 4. 이미지 데이터 복사
    memcpy(buffer + sizeof(tImage_External_Header), image->data, data_size);

    // 5. Asset Header 생성
    asset_header_t asset_hdr;
    memset(&asset_hdr, 0, sizeof(asset_header_t));

    asset_hdr.magic = ASSET_MAGIC;
    asset_hdr.type = ASSET_TYPE_IMAGE;
    strncpy(asset_hdr.name, image_name, sizeof(asset_hdr.name) - 1);
    asset_hdr.size = total_size;
    asset_hdr.offset = next_image_offset;
    asset_hdr.checksum = asset_calculate_checksum(buffer, total_size);

    // 6. Flash에 데이터 기록
    bool result = asset_write_data(mgr, &asset_hdr, buffer, total_size);

    if (result) {
        // 7. Asset Table에 엔트리 추가
        result = asset_add_entry(mgr, ASSET_TYPE_IMAGE, &asset_hdr);

        if (result) {
            // 다음 에셋을 위해 오프셋 업데이트
            next_image_offset += total_size;

            // 섹터 정렬 (4KB)
            if (next_image_offset % W25QXX_SECTOR_SIZE != 0) {
                next_image_offset = ((next_image_offset / W25QXX_SECTOR_SIZE) + 1) * W25QXX_SECTOR_SIZE;
            }
        }
    }

    free(buffer);
    return result;
}

// ============================================================================
// 검증
// ============================================================================

bool flash_writer_verify_all(asset_manager_t *mgr) {
    if (!mgr || !mgr->initialized) return false;

    // 폰트 테이블 검증
    for (uint32_t i = 0; i < mgr->font_table->count; i++) {
        asset_header_t *hdr = &mgr->font_table->assets[i];

        if (!asset_verify_checksum(mgr->flash, hdr)) {
            return false;
        }
    }

    // 이미지 테이블 검증
    for (uint32_t i = 0; i < mgr->image_table->count; i++) {
        asset_header_t *hdr = &mgr->image_table->assets[i];

        if (!asset_verify_checksum(mgr->flash, hdr)) {
            return false;
        }
    }

    return true;
}
