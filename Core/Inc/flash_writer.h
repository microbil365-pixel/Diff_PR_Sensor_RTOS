// flash_writer.h - 외부 Flash에 폰트/이미지 기록 (개발용)

#ifndef FLASH_WRITER_H
#define FLASH_WRITER_H

#include <stdint.h>
#include <stdbool.h>
#include "w25qxx.h"
#include "gfx.h"
#include "flash_asset.h"

// ============================================================================
// Flash Writer Functions (개발/디버그용)
// ============================================================================

/**
 * @brief 내부 폰트를 외부 Flash로 복사
 * @param mgr Asset manager
 * @param font_name 폰트 이름
 * @param font 내부 폰트 구조체
 * @return 성공 여부
 */
bool flash_writer_write_font(asset_manager_t *mgr, const char *font_name, const tFont *font);

/**
 * @brief 내부 이미지를 외부 Flash로 복사
 * @param mgr Asset manager
 * @param image_name 이미지 이름
 * @param image 내부 이미지 구조체
 * @return 성공 여부
 */
bool flash_writer_write_image(asset_manager_t *mgr, const char *image_name, const tImage *image);

/**
 * @brief Flash 전체 초기화 및 테이블 생성
 * @param mgr Asset manager
 * @return 성공 여부
 */
bool flash_writer_initialize_flash(asset_manager_t *mgr);

/**
 * @brief 모든 에셋 검증
 * @param mgr Asset manager
 * @return 성공 여부
 */
bool flash_writer_verify_all(asset_manager_t *mgr);

#endif // FLASH_WRITER_H
