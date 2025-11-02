/* ============================================================================
 * ssd1680_driver.h
 * SSD1680 E-Paper 디스플레이 드라이버 (Low-Level)
 * ============================================================================ */

#ifndef __SSD1680_DRIVER_H__
#define __SSD1680_DRIVER_H__

#include <stdint.h>
#include <stdbool.h>
#include "main.h"

/* ===== 하드웨어 정의 ===== */
// 물리 디스플레이 크기
#define SSD1680_PHY_WIDTH      122
#define SSD1680_PHY_HEIGHT     250

// RAM 구조
#define SSD1680_RAM_WIDTH      128  // bits
#define SSD1680_RAM_BYTES      16   // bytes per line
#define SSD1680_RAM_SIZE       4000 // 16 * 250

/* ===== 회전 모드 ===== */
typedef enum {
    SSD1680_ROTATE_0,      // 세로 모드 (122x250) - 원점: 좌상단, X→, Y↓
    SSD1680_ROTATE_90,     // 가로 모드 (250x122) - 원점: 우상단, Y←, X↓ (CCW 90)
    SSD1680_ROTATE_180,    // 세로 모드 (122x250) - 원점: 우하단, X←, Y↑
    SSD1680_ROTATE_270     // 가로 모드 (250x122) - 원점: 좌하단, Y→, X↑ (CCW 270)
} ssd1680_rotation_t;

/* ===== 갱신 모드 ===== */
typedef enum {
    SSD1680_UPDATE_FULL,    // 전체 갱신 (깨끗함, 느림)
    SSD1680_UPDATE_PARTIAL  // 부분 갱신 (빠름, 잔상 가능)
} ssd1680_update_mode_t;

/* ===== 드라이버 핸들 ===== */
typedef struct {
    SPI_HandleTypeDef *hspi;
    ssd1680_rotation_t rotation;
    volatile bool dma_busy;
    uint8_t ram_buffer[SSD1680_RAM_SIZE];  // 프레임버퍼
    uint16_t width;   // 회전 적용된 논리적 너비
    uint16_t height;  // 회전 적용된 논리적 높이
} ssd1680_handle_t;

/* ===== 좌표 변환 구조체 ===== */
typedef struct {
    int16_t x;
    int16_t y;
} ssd1680_point_t;

/* ===== 외부 변수 ===== */
extern ssd1680_handle_t g_epd;

/* ===== 초기화 및 제어 ===== */
void SSD1680_Init(SPI_HandleTypeDef *hspi, ssd1680_rotation_t rotation);
void SSD1680_Sleep(void);
void SSD1680_WakeUp(void);
void SSD1680_Reset(void);
void SSD1680_Reset_RTOS(int ms );
void SSD1680_SetRotation(ssd1680_rotation_t rotation);

/* ===== 화면 갱신 ===== */
void SSD1680_Update(ssd1680_update_mode_t mode);
void SSD1680_Clear(uint8_t color);  // 0x00=black, 0xFF=white

/* ===== 프레임버퍼 직접 접근 ===== */
uint8_t* SSD1680_GetFrameBuffer(void);
void SSD1680_FlushFrameBuffer(void);  // 프레임버퍼 → RAM 전송 (DMA)
uint16_t SSD1680_GetWidth(void);
uint16_t SSD1680_GetHeight(void);

/* ===== 좌표 변환 ===== */
ssd1680_point_t SSD1680_TransformPoint(int16_t x, int16_t y);
void SSD1680_SetPixel(int16_t x, int16_t y, uint8_t color);
//void SSD1680_SetRAMValue_BaseMap( const unsigned char datas) ;
void SSD1680_SyncBaseMap(void);
/* ===== DMA 콜백 ===== */
void SSD1680_DMA_TxCpltCallback(void);

/* ===== 저수준 함수 (내부용) ===== */
void SSD1680_WriteCommand(uint8_t cmd);
void SSD1680_WriteData(uint8_t data);
void SSD1680_WriteDataBuf(const uint8_t *buf, uint16_t len);
void SSD1680_BusyWait(uint32_t timeout_ms);

#endif /* __SSD1680_DRIVER_H__ */
