// flash_uploader.h - UART/USB를 통한 외부 Flash 업로드 프로토콜

#ifndef FLASH_UPLOADER_H
#define FLASH_UPLOADER_H

#include <stdint.h>
#include <stdbool.h>
#include "w25qxx.h"
#include "flash_asset.h"

// ============================================================================
// 프로토콜 정의
// ============================================================================

// 패킷 헤더
#define FLASH_UPLOAD_MAGIC      0x464C5348  // 'FLSH'
#define FLASH_UPLOAD_VERSION    0x0001

// 명령 코드
typedef enum {
    CMD_PING            = 0x01,  // 연결 확인
    CMD_GET_INFO        = 0x02,  // Flash 정보 조회
    CMD_ERASE_PARTITION = 0x03,  // 파티션 지우기
    CMD_WRITE_ASSET     = 0x04,  // 에셋 기록
    CMD_VERIFY_ASSET    = 0x05,  // 에셋 검증
    CMD_LIST_ASSETS     = 0x06,  // 에셋 목록
    CMD_RESET_MCU       = 0xFF   // MCU 재시작
} flash_upload_cmd_t;

// 응답 코드
typedef enum {
    RESP_OK             = 0x00,  // 성공
    RESP_ERROR          = 0x01,  // 일반 오류
    RESP_INVALID_CMD    = 0x02,  // 잘못된 명령
    RESP_INVALID_PARAM  = 0x03,  // 잘못된 파라미터
    RESP_FLASH_ERROR    = 0x04,  // Flash 오류
    RESP_CHECKSUM_ERROR = 0x05,  // 체크섬 오류
    RESP_BUSY           = 0x06   // 처리 중
} flash_upload_resp_t;

// 패킷 구조
typedef struct {
    uint32_t magic;         // FLASH_UPLOAD_MAGIC
    uint16_t version;       // 프로토콜 버전
    uint8_t cmd;            // 명령 코드
    uint8_t reserved;
    uint32_t data_len;      // 데이터 길이
    uint32_t checksum;      // 체크섬 (데이터 부분)
} __attribute__((packed)) flash_upload_header_t;

// CMD_GET_INFO 응답
typedef struct {
    uint32_t flash_size;        // Flash 크기 (bytes)
    uint32_t flash_id;          // JEDEC ID
    uint32_t font_count;        // 폰트 개수
    uint32_t image_count;       // 이미지 개수
    uint32_t font_free;         // 폰트 파티션 여유 공간
    uint32_t image_free;        // 이미지 파티션 여유 공간
} __attribute__((packed)) flash_info_t;

// CMD_WRITE_ASSET 요청
typedef struct {
    uint8_t asset_type;         // ASSET_TYPE_FONT or ASSET_TYPE_IMAGE
    uint8_t reserved[3];
    char name[16];              // 에셋 이름
    uint32_t data_size;         // 데이터 크기
    // 뒤에 실제 데이터가 따라옴
} __attribute__((packed)) flash_write_asset_req_t;

// ============================================================================
// Uploader 상태
// ============================================================================

typedef enum {
    UPLOAD_STATE_IDLE,
    UPLOAD_STATE_RECEIVING_HEADER,
    UPLOAD_STATE_RECEIVING_DATA,
    UPLOAD_STATE_PROCESSING
} upload_state_t;

typedef struct {
    asset_manager_t *asset_mgr;
    upload_state_t state;

    // 수신 버퍼
    uint8_t header_buf[sizeof(flash_upload_header_t)];
    uint32_t header_received;

    uint8_t *data_buf;
    uint32_t data_buf_size;
    uint32_t data_received;

    // 현재 명령
    flash_upload_header_t current_header;
} flash_uploader_t;

// ============================================================================
// 함수 선언
// ============================================================================

/**
 * @brief Flash Uploader 초기화
 * @param uploader Uploader 구조체
 * @param asset_mgr Asset Manager
 * @param data_buffer 데이터 수신 버퍼 (큰 버퍼 필요, 최소 4KB 권장)
 * @param buffer_size 버퍼 크기
 * @return 성공 여부
 */
bool flash_uploader_init(flash_uploader_t *uploader, asset_manager_t *asset_mgr,
                         uint8_t *data_buffer, uint32_t buffer_size);

/**
 * @brief 수신된 데이터 처리
 * @param uploader Uploader 구조체
 * @param data 수신 데이터
 * @param len 데이터 길이
 * @return 성공 여부
 */
bool flash_uploader_process(flash_uploader_t *uploader, const uint8_t *data, uint32_t len);

/**
 * @brief 응답 전송 (UART/USB)
 * @param resp 응답 코드
 * @param data 응답 데이터
 * @param len 데이터 길이
 */
void flash_uploader_send_response(flash_upload_resp_t resp, const uint8_t *data, uint32_t len);

/**
 * @brief 간단한 응답 전송
 * @param resp 응답 코드
 */
void flash_uploader_send_simple_response(flash_upload_resp_t resp);

// ============================================================================
// 내부 명령 처리 함수
// ============================================================================

static bool flash_uploader_handle_ping(flash_uploader_t *uploader);
static bool flash_uploader_handle_get_info(flash_uploader_t *uploader);
static bool flash_uploader_handle_erase_partition(flash_uploader_t *uploader, uint8_t partition_type);
static bool flash_uploader_handle_write_asset(flash_uploader_t *uploader, const uint8_t *data, uint32_t len);
static bool flash_uploader_handle_verify_asset(flash_uploader_t *uploader, const char *name, uint8_t type);
static bool flash_uploader_handle_list_assets(flash_uploader_t *uploader, uint8_t partition_type);

#endif // FLASH_UPLOADER_H
