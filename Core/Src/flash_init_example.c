// flash_init_example.c - 외부 Flash 초기화 및 폰트 기록 예제

#include "flash_writer.h"
#include "gfx_external.h"

// 기존 내부 폰트 (Font_roboto_36.c에 정의되어 있음)
extern const tFont Font_roboto_36;

// 외부 SPI 핸들 (main.c에 정의되어 있음)
extern SPI_HandleTypeDef hspi1;

// ============================================================================
// 외부 Flash 초기화 및 폰트 기록
// ============================================================================

/**
 * @brief 외부 Flash 초기화 및 폰트 데이터 기록 (최초 1회만 실행)
 *
 * 사용법:
 * 1. 최초 1회만 이 함수를 호출하여 폰트 데이터를 외부 Flash에 기록
 * 2. 기록 후에는 이 함수를 주석 처리하거나 호출하지 않음
 * 3. 이후에는 flash_init_and_load_fonts() 함수만 사용
 */
void flash_write_initial_fonts(void) {
    w25qxx_t flash;
    asset_manager_t asset_mgr;

    // 1. W25Qxx Flash 초기화
    if (!w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4)) {
        // Flash 초기화 실패
        return;
    }

    // Flash 칩 정보 확인
    uint32_t jedec_id = w25qxx_read_jedec_id(&flash);
    // jedec_id 확인: 0xEF4016 = W25Q32, 0xEF4017 = W25Q64

    // 2. Asset Manager 초기화
    if (!asset_manager_init(&asset_mgr, &flash)) {
        // Asset Manager 초기화 실패
        return;
    }

    // 3. Flash 파티션 초기화 (기존 데이터 삭제!)
    if (!flash_writer_initialize_flash(&asset_mgr)) {
        // 초기화 실패
        asset_manager_deinit(&asset_mgr);
        return;
    }

    // 4. 폰트 데이터 기록
    if (!flash_writer_write_font(&asset_mgr, "roboto_36", &Font_roboto_36)) {
        // 폰트 기록 실패
        asset_manager_deinit(&asset_mgr);
        return;
    }

    // 추가 폰트가 있다면 여기서 기록
    // flash_writer_write_font(&asset_mgr, "other_font", &Font_other);

    // 5. 검증
    if (!flash_writer_verify_all(&asset_mgr)) {
        // 검증 실패
        asset_manager_deinit(&asset_mgr);
        return;
    }

    // 6. 정리
    asset_manager_deinit(&asset_mgr);

    // 성공!
    // 이제 이 함수는 더 이상 호출하지 않아도 됩니다.
}

// ============================================================================
// 외부 Flash 폰트 로드 및 사용
// ============================================================================

/**
 * @brief 외부 Flash에서 폰트 로드 및 사용 (매번 실행)
 *
 * 사용법:
 * 1. 시스템 시작 시 또는 E-Paper 업데이트 전에 호출
 * 2. 외부 Flash에서 폰트를 로드
 * 3. 로드된 폰트로 텍스트 그리기
 */
void flash_init_and_use_fonts(void) {
    static w25qxx_t flash;
    static asset_manager_t asset_mgr;
    static tFont_External ext_font;
    static uint8_t font_cache[512];  // 폰트 캐시 버퍼

    // 1. W25Qxx Flash 초기화
    if (!w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4)) {
        return;
    }

    // 2. Asset Manager 초기화
    if (!asset_manager_init(&asset_mgr, &flash)) {
        return;
    }

    // 3. 외부 폰트 로드
    if (!asset_load_font(&asset_mgr, "roboto_36", &ext_font, font_cache, sizeof(font_cache))) {
        asset_manager_deinit(&asset_mgr);
        return;
    }

    // 4. 외부 폰트로 텍스트 그리기
    gfx_init(200, 200);  // E-Paper 크기
    gfx_clear(COLOR_WHITE);

    // 외부 Flash의 폰트 사용
    gfx_draw_string_external(50, 10, "0123", &ext_font, COLOR_BLACK, GFX_ROTATE_90);

    // 텍스트 박스 (정렬 지원)
    gfx_draw_textbox_external(50, 8, 80, 100, "456", &ext_font,
                              COLOR_BLACK, GFX_ROTATE_90, GFX_ALIGN_CENTER);

    // 5. E-Paper 업데이트
    // SSD1680_UpdateDisplay();

    // 6. 정리
    asset_unload_font(&ext_font);
    asset_manager_deinit(&asset_mgr);
}

// ============================================================================
// EPD_Task.c 또는 main.c에서 사용하는 방법
// ============================================================================

/*
// EPD_Task.c 예제:

void EPD_Task(void *argument)
{
    // 최초 1회만 실행 (폰트 데이터 기록)
    #ifdef FLASH_WRITE_INITIAL_DATA
    flash_write_initial_fonts();
    #endif

    // 일반적인 사용 (매번 실행)
    for(;;)
    {
        // 외부 Flash 폰트 사용
        flash_init_and_use_fonts();

        osDelay(1000);
    }
}
*/

// ============================================================================
// 내부 Flash와 외부 Flash 폰트 비교
// ============================================================================

/*
// 내부 Flash 폰트 사용 (기존 방식)
#include "gfx.h"
extern const tFont Font_roboto_36;

gfx_draw_string(50, 10, "0123", &Font_roboto_36, COLOR_BLACK, GFX_ROTATE_90);


// 외부 Flash 폰트 사용 (새로운 방식)
#include "gfx_external.h"

tFont_External ext_font;
uint8_t font_cache[512];

asset_load_font(&asset_mgr, "roboto_36", &ext_font, font_cache, sizeof(font_cache));
gfx_draw_string_external(50, 10, "0123", &ext_font, COLOR_BLACK, GFX_ROTATE_90);
asset_unload_font(&ext_font);
*/
