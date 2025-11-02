// flash_uploader.c - UART/USB를 통한 외부 Flash 업로드 구현

#include "flash_uploader.h"
#include "flash_writer.h"
#include "main.h"
#include <string.h>

// UART 핸들 (main.c에 정의되어 있음)
extern UART_HandleTypeDef huart2;  // 사용 중인 UART로 변경

// ============================================================================
// 초기화
// ============================================================================

bool flash_uploader_init(flash_uploader_t *uploader, asset_manager_t *asset_mgr,
                         uint8_t *data_buffer, uint32_t buffer_size) {
    if (!uploader || !asset_mgr || !data_buffer) return false;

    uploader->asset_mgr = asset_mgr;
    uploader->state = UPLOAD_STATE_IDLE;
    uploader->header_received = 0;
    uploader->data_received = 0;
    uploader->data_buf = data_buffer;
    uploader->data_buf_size = buffer_size;

    return true;
}

// ============================================================================
// 응답 전송
// ============================================================================

void flash_uploader_send_response(flash_upload_resp_t resp, const uint8_t *data, uint32_t len) {
    // 응답 헤더
    flash_upload_header_t header;
    header.magic = FLASH_UPLOAD_MAGIC;
    header.version = FLASH_UPLOAD_VERSION;
    header.cmd = resp;
    header.reserved = 0;
    header.data_len = len;
    header.checksum = 0;

    if (len > 0 && data != NULL) {
        header.checksum = asset_calculate_checksum(data, len);
    }

    // 헤더 전송
    HAL_UART_Transmit(&huart2, (uint8_t *)&header, sizeof(header), HAL_MAX_DELAY);

    // 데이터 전송
    if (len > 0 && data != NULL) {
        HAL_UART_Transmit(&huart2, (uint8_t *)data, len, HAL_MAX_DELAY);
    }
}

void flash_uploader_send_simple_response(flash_upload_resp_t resp) {
    flash_uploader_send_response(resp, NULL, 0);
}

// ============================================================================
// 명령 처리
// ============================================================================

static bool flash_uploader_handle_ping(flash_uploader_t *uploader) {
    const char *msg = "PONG";
    flash_uploader_send_response(RESP_OK, (const uint8_t *)msg, strlen(msg));
    return true;
}

static bool flash_uploader_handle_get_info(flash_uploader_t *uploader) {
    flash_info_t info;

    w25qxx_t *flash = uploader->asset_mgr->flash;

    info.flash_size = flash->capacity_bytes;
    info.flash_id = w25qxx_read_jedec_id(flash);
    info.font_count = uploader->asset_mgr->font_table->count;
    info.image_count = uploader->asset_mgr->image_table->count;

    // 여유 공간 계산 (간단히 파티션 크기 - 사용량으로 계산)
    uint32_t font_used = 0;
    for (uint32_t i = 0; i < info.font_count; i++) {
        font_used += uploader->asset_mgr->font_table->assets[i].size;
    }
    info.font_free = FLASH_PARTITION_FONT_SIZE - font_used;

    uint32_t image_used = 0;
    for (uint32_t i = 0; i < info.image_count; i++) {
        image_used += uploader->asset_mgr->image_table->assets[i].size;
    }
    info.image_free = FLASH_PARTITION_IMAGE_SIZE - image_used;

    flash_uploader_send_response(RESP_OK, (const uint8_t *)&info, sizeof(info));
    return true;
}

static bool flash_uploader_handle_erase_partition(flash_uploader_t *uploader, uint8_t partition_type) {
    if (!asset_create_table(uploader->asset_mgr, partition_type)) {
        flash_uploader_send_simple_response(RESP_FLASH_ERROR);
        return false;
    }

    flash_uploader_send_simple_response(RESP_OK);
    return true;
}

static bool flash_uploader_handle_write_asset(flash_uploader_t *uploader, const uint8_t *data, uint32_t len) {
    // 데이터 구조: flash_write_asset_req_t + asset_data
    if (len < sizeof(flash_write_asset_req_t)) {
        flash_uploader_send_simple_response(RESP_INVALID_PARAM);
        return false;
    }

    flash_write_asset_req_t *req = (flash_write_asset_req_t *)data;
    const uint8_t *asset_data = data + sizeof(flash_write_asset_req_t);
    uint32_t asset_data_len = len - sizeof(flash_write_asset_req_t);

    if (asset_data_len != req->data_size) {
        flash_uploader_send_simple_response(RESP_INVALID_PARAM);
        return false;
    }

    // Asset Header 생성
    asset_header_t asset_hdr;
    memset(&asset_hdr, 0, sizeof(asset_header_t));

    asset_hdr.magic = ASSET_MAGIC;
    asset_hdr.type = req->asset_type;
    strncpy(asset_hdr.name, req->name, sizeof(asset_hdr.name) - 1);
    asset_hdr.size = req->data_size;

    // 오프셋 계산 (간단히 테이블 끝부터 시작)
    if (req->asset_type == ASSET_TYPE_FONT) {
        asset_hdr.offset = sizeof(asset_table_t);
        for (uint32_t i = 0; i < uploader->asset_mgr->font_table->count; i++) {
            uint32_t end = uploader->asset_mgr->font_table->assets[i].offset +
                          uploader->asset_mgr->font_table->assets[i].size;
            if (end > asset_hdr.offset) {
                asset_hdr.offset = end;
            }
        }
        // 섹터 정렬
        if (asset_hdr.offset % W25QXX_SECTOR_SIZE != 0) {
            asset_hdr.offset = ((asset_hdr.offset / W25QXX_SECTOR_SIZE) + 1) * W25QXX_SECTOR_SIZE;
        }
    } else {
        asset_hdr.offset = sizeof(asset_table_t);
        for (uint32_t i = 0; i < uploader->asset_mgr->image_table->count; i++) {
            uint32_t end = uploader->asset_mgr->image_table->assets[i].offset +
                          uploader->asset_mgr->image_table->assets[i].size;
            if (end > asset_hdr.offset) {
                asset_hdr.offset = end;
            }
        }
        // 섹터 정렬
        if (asset_hdr.offset % W25QXX_SECTOR_SIZE != 0) {
            asset_hdr.offset = ((asset_hdr.offset / W25QXX_SECTOR_SIZE) + 1) * W25QXX_SECTOR_SIZE;
        }
    }

    asset_hdr.checksum = asset_calculate_checksum(asset_data, asset_data_len);

    // Flash에 데이터 기록
    if (!asset_write_data(uploader->asset_mgr, &asset_hdr, asset_data, asset_data_len)) {
        flash_uploader_send_simple_response(RESP_FLASH_ERROR);
        return false;
    }

    // Asset Table에 엔트리 추가
    if (!asset_add_entry(uploader->asset_mgr, req->asset_type, &asset_hdr)) {
        flash_uploader_send_simple_response(RESP_FLASH_ERROR);
        return false;
    }

    flash_uploader_send_simple_response(RESP_OK);
    return true;
}

static bool flash_uploader_handle_verify_asset(flash_uploader_t *uploader, const char *name, uint8_t type) {
    asset_header_t header;
    asset_table_t *table = (type == ASSET_TYPE_FONT) ?
                           uploader->asset_mgr->font_table :
                           uploader->asset_mgr->image_table;

    if (!asset_find_by_name(table, name, &header)) {
        flash_uploader_send_simple_response(RESP_ERROR);
        return false;
    }

    if (asset_verify_checksum(uploader->asset_mgr->flash, &header)) {
        flash_uploader_send_simple_response(RESP_OK);
        return true;
    } else {
        flash_uploader_send_simple_response(RESP_CHECKSUM_ERROR);
        return false;
    }
}

static bool flash_uploader_handle_list_assets(flash_uploader_t *uploader, uint8_t partition_type) {
    asset_table_t *table = (partition_type == ASSET_TYPE_FONT) ?
                           uploader->asset_mgr->font_table :
                           uploader->asset_mgr->image_table;

    // 간단히 테이블 전체를 전송
    flash_uploader_send_response(RESP_OK, (const uint8_t *)table, sizeof(asset_table_t));
    return true;
}

// ============================================================================
// 데이터 수신 처리
// ============================================================================

bool flash_uploader_process(flash_uploader_t *uploader, const uint8_t *data, uint32_t len) {
    if (!uploader || !data || len == 0) return false;

    uint32_t offset = 0;

    while (offset < len) {
        switch (uploader->state) {
            case UPLOAD_STATE_IDLE:
            case UPLOAD_STATE_RECEIVING_HEADER: {
                // 헤더 수신
                uint32_t header_remaining = sizeof(flash_upload_header_t) - uploader->header_received;
                uint32_t to_copy = (len - offset < header_remaining) ? (len - offset) : header_remaining;

                memcpy(uploader->header_buf + uploader->header_received, data + offset, to_copy);
                uploader->header_received += to_copy;
                offset += to_copy;

                if (uploader->header_received == sizeof(flash_upload_header_t)) {
                    // 헤더 완성
                    memcpy(&uploader->current_header, uploader->header_buf, sizeof(flash_upload_header_t));

                    // Magic 확인
                    if (uploader->current_header.magic != FLASH_UPLOAD_MAGIC) {
                        uploader->state = UPLOAD_STATE_IDLE;
                        uploader->header_received = 0;
                        flash_uploader_send_simple_response(RESP_INVALID_CMD);
                        return false;
                    }

                    // 데이터가 있으면 수신 상태로
                    if (uploader->current_header.data_len > 0) {
                        if (uploader->current_header.data_len > uploader->data_buf_size) {
                            uploader->state = UPLOAD_STATE_IDLE;
                            uploader->header_received = 0;
                            flash_uploader_send_simple_response(RESP_INVALID_PARAM);
                            return false;
                        }
                        uploader->state = UPLOAD_STATE_RECEIVING_DATA;
                        uploader->data_received = 0;
                    } else {
                        // 데이터 없음 - 바로 처리
                        uploader->state = UPLOAD_STATE_PROCESSING;
                    }
                }
                break;
            }

            case UPLOAD_STATE_RECEIVING_DATA: {
                // 데이터 수신
                uint32_t data_remaining = uploader->current_header.data_len - uploader->data_received;
                uint32_t to_copy = (len - offset < data_remaining) ? (len - offset) : data_remaining;

                memcpy(uploader->data_buf + uploader->data_received, data + offset, to_copy);
                uploader->data_received += to_copy;
                offset += to_copy;

                if (uploader->data_received == uploader->current_header.data_len) {
                    // 데이터 완성 - 체크섬 확인
                    uint32_t checksum = asset_calculate_checksum(uploader->data_buf, uploader->data_received);
                    if (checksum != uploader->current_header.checksum) {
                        uploader->state = UPLOAD_STATE_IDLE;
                        uploader->header_received = 0;
                        flash_uploader_send_simple_response(RESP_CHECKSUM_ERROR);
                        return false;
                    }

                    uploader->state = UPLOAD_STATE_PROCESSING;
                }
                break;
            }

            case UPLOAD_STATE_PROCESSING: {
                // 명령 처리
                bool result = false;

                switch (uploader->current_header.cmd) {
                    case CMD_PING:
                        result = flash_uploader_handle_ping(uploader);
                        break;

                    case CMD_GET_INFO:
                        result = flash_uploader_handle_get_info(uploader);
                        break;

                    case CMD_ERASE_PARTITION:
                        if (uploader->data_received >= 1) {
                            result = flash_uploader_handle_erase_partition(uploader, uploader->data_buf[0]);
                        } else {
                            flash_uploader_send_simple_response(RESP_INVALID_PARAM);
                        }
                        break;

                    case CMD_WRITE_ASSET:
                        result = flash_uploader_handle_write_asset(uploader, uploader->data_buf, uploader->data_received);
                        break;

                    case CMD_VERIFY_ASSET:
                        if (uploader->data_received >= 17) {  // type(1) + name(16)
                            result = flash_uploader_handle_verify_asset(uploader, (const char *)(uploader->data_buf + 1), uploader->data_buf[0]);
                        } else {
                            flash_uploader_send_simple_response(RESP_INVALID_PARAM);
                        }
                        break;

                    case CMD_LIST_ASSETS:
                        if (uploader->data_received >= 1) {
                            result = flash_uploader_handle_list_assets(uploader, uploader->data_buf[0]);
                        } else {
                            flash_uploader_send_simple_response(RESP_INVALID_PARAM);
                        }
                        break;

                    case CMD_RESET_MCU:
                        flash_uploader_send_simple_response(RESP_OK);
                        HAL_Delay(100);
                        NVIC_SystemReset();
                        break;

                    default:
                        flash_uploader_send_simple_response(RESP_INVALID_CMD);
                        break;
                }

                // 다음 명령 대기
                uploader->state = UPLOAD_STATE_IDLE;
                uploader->header_received = 0;
                uploader->data_received = 0;
                break;
            }
        }
    }

    return true;
}
