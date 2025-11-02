// flash_uploader_example.c - Flash Uploader 사용 예제

#include "flash_uploader.h"
#include "main.h"

// UART 핸들 (main.c에 정의)
extern UART_HandleTypeDef huart2;  // 사용하는 UART로 변경
extern SPI_HandleTypeDef hspi1;    // 사용하는 SPI로 변경

// Flash 및 Uploader 전역 변수
static w25qxx_t flash_dev;
static asset_manager_t asset_mgr;
static flash_uploader_t uploader;
static uint8_t uploader_buffer[8192];  // 8KB 수신 버퍼

// UART 수신 버퍼 (인터럽트용)
static uint8_t uart_rx_buffer[256];
static volatile uint32_t uart_rx_head = 0;
static volatile uint32_t uart_rx_tail = 0;

// ============================================================================
// Flash Uploader 모드 초기화
// ============================================================================

/**
 * @brief Flash Uploader 모드 시작
 *
 * 사용법:
 * 1. main.c 또는 별도 Task에서 호출
 * 2. UART로 PC 도구와 통신하여 Flash에 폰트/이미지 기록
 * 3. 완료 후 일반 모드로 전환
 */
void flash_uploader_mode_start(void) {
    // 1. W25Qxx Flash 초기화
    if (!w25qxx_init(&flash_dev, &hspi1, GPIOA, GPIO_PIN_4)) {
        // Flash 초기화 실패
        return;
    }

    // 2. Asset Manager 초기화
    if (!asset_manager_init(&asset_mgr, &flash_dev)) {
        // Asset Manager 초기화 실패
        return;
    }

    // 3. Flash Uploader 초기화
    if (!flash_uploader_init(&uploader, &asset_mgr, uploader_buffer, sizeof(uploader_buffer))) {
        // Uploader 초기화 실패
        asset_manager_deinit(&asset_mgr);
        return;
    }

    // 4. UART 인터럽트 수신 시작
    HAL_UART_Receive_IT(&huart2, &uart_rx_buffer[uart_rx_head], 1);

    // 5. 메시지 출력
    const char *welcome = "\r\n=== Flash Uploader Mode ===\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t *)welcome, strlen(welcome), HAL_MAX_DELAY);

    // 6. 메인 루프
    while (1) {
        // UART 데이터 처리
        if (uart_rx_head != uart_rx_tail) {
            uint32_t tail = uart_rx_tail;
            uint32_t head = uart_rx_head;

            uint32_t available = (head >= tail) ? (head - tail) : (sizeof(uart_rx_buffer) - tail + head);

            if (available > 0) {
                // 데이터를 연속 버퍼로 복사
                uint8_t temp_buf[256];
                uint32_t copied = 0;

                while (tail != head && copied < sizeof(temp_buf)) {
                    temp_buf[copied++] = uart_rx_buffer[tail];
                    tail = (tail + 1) % sizeof(uart_rx_buffer);
                }

                // Uploader 처리
                flash_uploader_process(&uploader, temp_buf, copied);

                // tail 업데이트
                uart_rx_tail = tail;
            }
        }

        // LED 토글 (동작 표시)
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);  // LED 핀으로 변경
        HAL_Delay(500);
    }
}

// ============================================================================
// UART 인터럽트 콜백
// ============================================================================

/**
 * @brief UART 수신 완료 콜백
 *
 * main.c의 HAL_UART_RxCpltCallback에서 호출하거나,
 * 이 함수를 직접 오버라이드
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart == &huart2) {
        // 링 버퍼에 데이터 저장
        uint32_t next_head = (uart_rx_head + 1) % sizeof(uart_rx_buffer);

        if (next_head != uart_rx_tail) {
            // 버퍼에 여유 있음
            uart_rx_head = next_head;

            // 다음 바이트 수신
            HAL_UART_Receive_IT(&huart2, &uart_rx_buffer[uart_rx_head], 1);
        } else {
            // 버퍼 오버플로 - 경고 (실제로는 처리 필요)
            // 일단 데이터 버리고 계속 수신
            HAL_UART_Receive_IT(&huart2, &uart_rx_buffer[uart_rx_head], 1);
        }
    }
}

// ============================================================================
// main.c 또는 Task에서 사용하는 방법
// ============================================================================

/*

방법 1: main.c에서 직접 사용
================================

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_SPI1_Init();

    // Flash Uploader 모드 시작
    flash_uploader_mode_start();

    // 여기까지 오지 않음 (무한 루프)
}


방법 2: FreeRTOS Task에서 사용
=================================

void FlashUploaderTask(void *argument)
{
    // Flash Uploader 모드 시작
    flash_uploader_mode_start();

    // 종료 (실제로는 무한 루프)
    vTaskDelete(NULL);
}


방법 3: 버튼으로 모드 전환
============================

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_SPI1_Init();

    // 버튼 눌림 확인 (예: BOOT 버튼)
    if (HAL_GPIO_ReadPin(BUTTON_GPIO_Port, BUTTON_Pin) == GPIO_PIN_RESET) {
        // Flash Uploader 모드
        flash_uploader_mode_start();
    } else {
        // 일반 모드
        osKernelInitialize();
        // Task 생성...
        osKernelStart();
    }

    while (1) {
    }
}


방법 4: UART 명령으로 모드 전환
==================================

void EPD_Task(void *argument)
{
    for(;;)
    {
        // UART로 특정 명령 수신 시 Uploader 모드로 전환
        // 예: "UPLOAD_MODE" 문자열 수신

        // 일반 동작
        // ...

        osDelay(1000);
    }
}

*/
