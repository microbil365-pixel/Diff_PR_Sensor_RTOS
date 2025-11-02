/* ============================================================================
 * ssd1680_driver.c (개선된 버전)
 * SSD1680 E-Paper 디스플레이 드라이버 구현
 *
 * 주요 개선사항:
 * 1. 0x26 RAM (Base/Previous RAM) 동기화 기능 추가
 * 2. PARTIAL update 성능 개선
 * 3. 더 진한 표시를 위한 0x26 RAM 관리
 * ============================================================================ */

#include "ssd1680_driver.h"
#include <string.h>

/* ===== 핀 매크로 ===== */
#define EPD_CS_LOW()    HAL_GPIO_WritePin(EP_CS_GPIO_Port, EP_CS_Pin, GPIO_PIN_RESET)
#define EPD_CS_HIGH()   HAL_GPIO_WritePin(EP_CS_GPIO_Port, EP_CS_Pin, GPIO_PIN_SET)
#define EPD_DC_CMD()    HAL_GPIO_WritePin(EP_DC_GPIO_Port, EP_DC_Pin, GPIO_PIN_RESET)
#define EPD_DC_DATA()   HAL_GPIO_WritePin(EP_DC_GPIO_Port, EP_DC_Pin, GPIO_PIN_SET)
#define EPD_RST_LOW()   HAL_GPIO_WritePin(EP_RST_GPIO_Port, EP_RST_Pin, GPIO_PIN_RESET)
#define EPD_RST_HIGH()  HAL_GPIO_WritePin(EP_RST_GPIO_Port, EP_RST_Pin, GPIO_PIN_SET)
#define EPD_IS_BUSY()   (HAL_GPIO_ReadPin(EP_BUSY_GPIO_Port, EP_BUSY_Pin) == GPIO_PIN_SET)

/* ===== 전역 핸들 ===== */
ssd1680_handle_t g_epd;

/* ===== 저수준 SPI 함수 ===== */

void SSD1680_WriteCommand(uint8_t cmd)
{
    EPD_CS_LOW();
    EPD_DC_CMD();
    HAL_SPI_Transmit(g_epd.hspi, &cmd, 1, HAL_MAX_DELAY);
    EPD_CS_HIGH();
}

void SSD1680_WriteData(uint8_t data)
{
    EPD_CS_LOW();
    EPD_DC_DATA();
    HAL_SPI_Transmit(g_epd.hspi, &data, 1, HAL_MAX_DELAY);
    EPD_CS_HIGH();
}

void SSD1680_WriteDataBuf(const uint8_t *buf, uint16_t len)
{
    if (!buf || len == 0) return;

    EPD_CS_LOW();
    EPD_DC_DATA();

    while (len > 0) {
        uint16_t chunk = (len > 0xFFFF) ? 0xFFFF : len;
        HAL_SPI_Transmit(g_epd.hspi, (uint8_t*)buf, chunk, HAL_MAX_DELAY);
        buf += chunk;
        len -= chunk;
    }

    EPD_CS_HIGH();
}

void SSD1680_Spi_WriteByte(unsigned char TxData)
{
	HAL_SPI_Transmit( g_epd.hspi, &TxData, 1, HAL_MAX_DELAY);
}


void SSD1680_BusyWait(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    while (EPD_IS_BUSY()) {
        if (timeout_ms && (HAL_GetTick() - start > timeout_ms)) {
            break;
        }
    }
}

/* ===== 하드웨어 리셋 ===== */

void SSD1680_Reset(void)
{
    EPD_RST_LOW();
    HAL_Delay(10);
    EPD_RST_HIGH();
    HAL_Delay(10);
}

void SSD1680_Reset_RTOS(int ms )
{
    EPD_RST_LOW();
    osDelay(ms);
    EPD_RST_HIGH();
    osDelay(ms);
    SSD1680_BusyWait(500);
    SSD1680_WriteCommand(0x3C); //BorderWavefrom
    SSD1680_WriteData(0x80);
}
//void SSD1680_SetRAMValue_BaseMap( const unsigned char datas)
//{
//	unsigned int i;
//
//
//	SSD1680_WriteCommand(0x24);   //Write Black and White image to RAM
//
//
//
//   for(i=0;i<4000;i++)
//   {
//	   SSD1680_WriteData(datas);
//
//   }
//
//   SSD1680_WriteCommand(0x26);   //Write Black and White image to RAM
//	HAL_GPIO_WritePin( EP_CS_GPIO_Port,EP_CS_Pin, GPIO_PIN_RESET);
//	HAL_GPIO_WritePin( EP_DC_GPIO_Port, EP_DC_Pin, GPIO_PIN_SET);
//	for(i=0;i<4000;i++)
//	{
//	 //Epaper_Write_Data(datas);
//		SSD1680_WriteData(datas);
//	}
//
//	HAL_GPIO_WritePin( EP_CS_GPIO_Port,EP_CS_Pin, GPIO_PIN_SET);
//	SSD1680_WriteCommand(0x22);
//	SSD1680_WriteData(0xF7);  // Full update
//	SSD1680_WriteCommand(0x20);  // Master Activation
//	SSD1680_BusyWait(5000);
//
//}
/* ===== 초기화 ===== */

void SSD1680_Init(SPI_HandleTypeDef *hspi, ssd1680_rotation_t rotation)
{
    g_epd.hspi = hspi;
    g_epd.rotation = rotation;
    g_epd.dma_busy = false;

    // 회전에 따른 논리적 크기 설정
    if (rotation == SSD1680_ROTATE_90 || rotation == SSD1680_ROTATE_270) {
        g_epd.width = SSD1680_PHY_HEIGHT;
        g_epd.height = SSD1680_PHY_WIDTH;
    } else {
        g_epd.width = SSD1680_PHY_WIDTH;
        g_epd.height = SSD1680_PHY_HEIGHT;
    }

    memset(g_epd.ram_buffer, 0xFF, SSD1680_RAM_SIZE);

    // 하드웨어 리셋
    SSD1680_Reset();

    // 소프트웨어 리셋
    SSD1680_WriteCommand(0x12);
    SSD1680_BusyWait(500);

    // Driver Output Control
    SSD1680_WriteCommand(0x01);
    SSD1680_WriteData((SSD1680_PHY_HEIGHT - 1) & 0xFF);
    SSD1680_WriteData(((SSD1680_PHY_HEIGHT - 1) >> 8) & 0xFF);
    SSD1680_WriteData(0x00);  // GD = 0, SM = 0, TB = 0

    // Data Entry Mode: X increment, Y increment
    SSD1680_WriteCommand(0x11);
    SSD1680_WriteData(0x03);

    // Set RAM X address: 0 ~ 15 (128 bits = 16 bytes)
    SSD1680_WriteCommand(0x44);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x0F);

    // Set RAM Y address: 0 ~ 249
    SSD1680_WriteCommand(0x45);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData((SSD1680_PHY_HEIGHT - 1) & 0xFF);
    SSD1680_WriteData(((SSD1680_PHY_HEIGHT - 1) >> 8) & 0xFF);

    // Border Waveform Control
    SSD1680_WriteCommand(0x3C);
    SSD1680_WriteData(0x05);

    // Display Update Control
    SSD1680_WriteCommand(0x21);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x80);

    // Temperature Sensor
    SSD1680_WriteCommand(0x18);
    SSD1680_WriteData(0x80);

    // 초기 위치 설정
    SSD1680_WriteCommand(0x4E);
    SSD1680_WriteData(0x00);

    SSD1680_WriteCommand(0x4F);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x00);
}

/* ===== 회전 설정 ===== */

void SSD1680_SetRotation(ssd1680_rotation_t rotation)
{
    g_epd.rotation = rotation;

    // 회전에 따른 논리적 크기 재설정
    if (rotation == SSD1680_ROTATE_90 || rotation == SSD1680_ROTATE_270) {
        g_epd.width = SSD1680_PHY_HEIGHT;
        g_epd.height = SSD1680_PHY_WIDTH;
    } else {
        g_epd.width = SSD1680_PHY_WIDTH;
        g_epd.height = SSD1680_PHY_HEIGHT;
    }
}

/* ===== 슬립/웨이크업 ===== */

void SSD1680_Sleep(void)
{
    SSD1680_WriteCommand(0x10);  // Deep Sleep
    SSD1680_WriteData(0x01);
    osDelay(10);
}

void SSD1680_WakeUp(void)
{
    SSD1680_Reset();
    SSD1680_WriteCommand(0x12);  // SW Reset
    SSD1680_BusyWait(500);
}

/* ===== 화면 클리어 ===== */

void SSD1680_Clear(uint8_t color)
{
    memset(g_epd.ram_buffer, color, SSD1680_RAM_SIZE);
}

/* ===== 프레임버퍼 접근 ===== */

uint8_t* SSD1680_GetFrameBuffer(void)
{
    return g_epd.ram_buffer;
}

uint16_t SSD1680_GetWidth(void)
{
    return g_epd.width;
}

uint16_t SSD1680_GetHeight(void)
{
    return g_epd.height;
}

/* ===== 좌표 변환 ===== */

ssd1680_point_t SSD1680_TransformPoint(int16_t x, int16_t y)
{
    ssd1680_point_t result;

    switch (g_epd.rotation) {
        case SSD1680_ROTATE_0:
            result.x = x;
            result.y = y;
            break;

        case SSD1680_ROTATE_90:
            result.x = SSD1680_PHY_WIDTH - 1 - y;
            result.y = x;
            break;

        case SSD1680_ROTATE_180:
            result.x = SSD1680_PHY_WIDTH - 1 - x;
            result.y = SSD1680_PHY_HEIGHT - 1 - y;
            break;

        case SSD1680_ROTATE_270:
            result.x = y;
            result.y = SSD1680_PHY_HEIGHT - 1 - x;
            break;

        default:
            result.x = x;
            result.y = y;
            break;
    }

    return result;
}

void SSD1680_SetPixel(int16_t x, int16_t y, uint8_t color)
{
    // 논리적 좌표 범위 확인
    if (x < 0 || x >= g_epd.width || y < 0 || y >= g_epd.height) {
        return;
    }

    // 물리적 좌표로 변환
    ssd1680_point_t phys = SSD1680_TransformPoint(x, y);

    // 물리적 좌표가 범위를 벗어나면 리턴
    if (phys.x < 0 || phys.x >= SSD1680_PHY_WIDTH ||
        phys.y < 0 || phys.y >= SSD1680_PHY_HEIGHT) {
        return;
    }

    // RAM 버퍼에 쓰기
    uint32_t byte_index = (phys.y * SSD1680_RAM_BYTES) + (phys.x / 8);
    uint8_t bit_index = 7 - (phys.x % 8);

    if (byte_index < SSD1680_RAM_SIZE) {
        if (color) {
            g_epd.ram_buffer[byte_index] |= (1 << bit_index);   // 흰색
        } else {
            g_epd.ram_buffer[byte_index] &= ~(1 << bit_index);  // 검은색
        }
    }
}



void SSD1680_SyncBaseMap(void)
{
    unsigned int i;
    uint8_t *framebuffer = SSD1680_GetFrameBuffer();  // 현재 프레임버퍼 얻기

    SSD1680_WriteCommand(0x26);   // Base RAM 선택
    HAL_GPIO_WritePin(EP_CS_GPIO_Port, EP_CS_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(EP_DC_GPIO_Port, EP_DC_Pin, GPIO_PIN_SET);

//    for(i = 0; i < 4000; i++)
//    {
//    	SSD1680_Spi_WriteByte(framebuffer[i]);
//    }
    g_epd.dma_busy = true;

   HAL_StatusTypeDef status = HAL_SPI_Transmit_DMA(g_epd.hspi, framebuffer, SSD1680_RAM_SIZE);
   if (status != HAL_OK) {
	   g_epd.dma_busy = false;
	   EPD_CS_HIGH();
   }

   // DMA 완료 대기
   uint32_t timeout = HAL_GetTick() + 2000;
   while (g_epd.dma_busy && HAL_GetTick() < timeout) {
	   osDelay(1);
   }
    HAL_GPIO_WritePin(EP_CS_GPIO_Port, EP_CS_Pin, GPIO_PIN_SET);
}


/* ===== 프레임버퍼 플러시 (DMA) ===== */

void SSD1680_FlushFrameBuffer(void)
{
    // DMA가 사용 중이면 대기
    while (g_epd.dma_busy) {
       osDelay(1);
    }

    // Set window
    SSD1680_WriteCommand(0x44);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x0F);

    SSD1680_WriteCommand(0x45);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData((SSD1680_PHY_HEIGHT - 1) & 0xFF);
    SSD1680_WriteData(((SSD1680_PHY_HEIGHT - 1) >> 8) & 0xFF);

    // Set cursor
    SSD1680_WriteCommand(0x4E);
    SSD1680_WriteData(0x00);

    SSD1680_WriteCommand(0x4F);
    SSD1680_WriteData(0x00);
    SSD1680_WriteData(0x00);

    // Write to 0x24 RAM (Current image)
    SSD1680_WriteCommand(0x24);

    // DMA 전송 시작
    EPD_CS_LOW();
    EPD_DC_DATA();
    g_epd.dma_busy = true;

    HAL_StatusTypeDef status = HAL_SPI_Transmit_DMA(g_epd.hspi, g_epd.ram_buffer, SSD1680_RAM_SIZE);
    if (status != HAL_OK) {
        g_epd.dma_busy = false;
        EPD_CS_HIGH();
    }

    // DMA 완료 대기
    uint32_t timeout = HAL_GetTick() + 2000;
    while (g_epd.dma_busy && HAL_GetTick() < timeout) {
        osDelay(1);
    }
}

/* ===== 화면 갱신 (개선된 버전) ===== */

void SSD1680_Update(ssd1680_update_mode_t mode)
{
    if (mode == SSD1680_UPDATE_FULL) {
        // FULL refresh: 0x26 RAM도 자동으로 업데이트됨
        SSD1680_WriteCommand(0x22);
        SSD1680_WriteData(0xF7);  // Full update
        SSD1680_WriteCommand(0x20);  // Master Activation
        SSD1680_BusyWait(5000);
    } else {
        // PARTIAL refresh: 0x26 RAM을 수동으로 동기화해야 함
        // 먼저 0x26 RAM에 현재 이미지를 복사 (다음 PARTIAL update의 기준)


        // PARTIAL update 실행
        SSD1680_WriteCommand(0x22);
        SSD1680_WriteData(0xFF);  // Partial update
        SSD1680_WriteCommand(0x20);  // Master Activation
        SSD1680_BusyWait(5000);
    }
}

/* ===== DMA 콜백 ===== */

void SSD1680_DMA_TxCpltCallback(void)
{
    if (g_epd.dma_busy) {
        g_epd.dma_busy = false;
        EPD_CS_HIGH();
    }
}

/* ===== HAL 콜백 연결 ===== */

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
    if (hspi == g_epd.hspi) {
        SSD1680_DMA_TxCpltCallback();
    }
}
