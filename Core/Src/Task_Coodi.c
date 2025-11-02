/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : app_freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/

#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "Adc_Task.h"
#include "string.h"
#include "Coordinator_Task.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* --------- CubeMX가 만든 핸들들(main.c 등에서 extern) ---------- */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
#define SLEEP_INTERVAL_SEC 	3

extern osMessageQueueId_t qAdcToEpdHandle;   // ADC → EPD 직접 전달용
extern osMessageQueueId_t qCoordToEpdHandle; // Coordinator → EPD 명령용

extern RTC_HandleTypeDef hrtc;
osSemaphoreId_t rtcWakeupSemHandle;
HAL_StatusTypeDef RTC_SetWakeup(uint32_t seconds);
void Enter_StopMode_RTC(uint32_t seconds);
/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
// ==== 큐 핸들 ====


//
//
//// ==== Mailbox 넣기 유틸: 꽉 차면 오래된 것 버리고 덮기 ====
//static inline void Mailbox_PutLatest(osMessageQueueId_t q, const void* item, uint32_t size)
//{
//    if (osMessageQueuePut(q, item, 0, 0) == osErrorResource)
//    {
//        pressure_msg_t dump;
//        (void)osMessageQueueGet(q, &dump, NULL, 0);   // 오래된 1개 버림
//        (void)osMessageQueuePut(q, item, 0, 0);       // 재시도(성공)
//    }
//}

//static int32_t ema(int32_t prev, int32_t x, uint8_t alpha_q8)
//{
//    // y = (1-α)*prev + α*x,  α in Q8 (0..256)
//    return ( ( (256 - alpha_q8) * prev + alpha_q8 * x ) >> 8 );
//}


/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

void StartCoodinatortTask(void *arg)
{
    (void)arg;
    const uint32_t min_update_interval_ms = 500;  // e-paper 레이트리밋(≤2Hz)
    const int32_t  min_delta_x10 = 5;            // 0.5 Pa 이상 변할 때만 표시
 //   const uint8_t  alpha_q8 = 32;                // EMA α ≈ 0.125

    //int32_t y_ema = 0;
    int32_t last_shown = 0;
    uint32_t last_show_ts = 0;
    uint32_t last_full_ts = 0;
//    bool ema_initialized = false;

    adc_msg_t 		adc_msg;
    pressure_msg_t 	pressure_msg;
    epd_cmd_t cmd ;

    for (;;)
    {

        // 최신 값 1개를 받아서 처리(없으면 대기)

        if (osMessageQueueGet(qAdcToCoordHandle, &adc_msg, NULL, 0) == osOK)
        {
			   // CDS 센서 처리
			   if (adc_msg.cds_voltage < 0.5f)
			   {
				   // 어두움 감지 - LED ON 또는 다른 동작
				   //printf("Dark detected: %.2fV\n", adc_msg.cds_voltage);
			   }

			   // 배터리 전압 체크
			   if (adc_msg.battery_voltage < 3.0f)
			   {
				   // 저전압 경고
				  //printf("Low battery: %.2fV\n", adc_msg.battery_voltage);
			   }

			   // 전역 시스템 변수에 저장 (필요시)
			   Sys.cds_voltage 		= adc_msg.cds_voltage;
			   Sys.battery_voltage 	= adc_msg.battery_voltage;

			   // EPD에 배터리 아이콘 업데이트
			   cmd.type  		= EPD_CMD_SHOW_ICON ;
			   cmd.icon_id 	= 1 ;


			   (void)osMessageQueuePut(qCoordToEpdHandle, &cmd, 0, 0);
	    }

        if (osMessageQueueGet(qSensorToCoordHandle, &pressure_msg, NULL, 0) == osOK)
        {

            int32_t x = pressure_msg.pa_x10;

            uint32_t now = osKernelGetTickCount();
			int32_t delta = (x > last_shown) ? (x - last_shown) : (last_shown - x);


            // 변화량과 레이트리밋 체크
		   if ( pressure_msg.force_update||
				   ((now - last_show_ts) >= min_update_interval_ms && (delta >= min_delta_x10)))
		   {

			   cmd.type = EPD_CMD_UPDATE_VALUE;
			   cmd.pa_x10 = x;
			   Sys.pressure_x10_Pa = x ;
			   (void)osMessageQueuePut(qCoordToEpdHandle, &cmd, 0, 0);

			   last_shown = x;
			   last_show_ts = now;
		   }

		   if ((now - last_show_ts) >= 5000 )
		   {

			//   Enter_StopMode_RTC(SLEEP_INTERVAL_SEC);
			  		               // Wakeup 후 여기로 복귀
			//   last_activity_time = osKernelGetTickCount();
		   }



		   // 주기적 Full refresh (3분)
		   if ((now - last_full_ts) >= 180000 )
		   {
			   epd_cmd_t full = { .type = EPD_CMD_FULL_REFRESH };
			   (void)osMessageQueuePut(qCoordToEpdHandle, &full, 0, 0);
			   last_full_ts = now;
		   }
        }
    }
}
HAL_StatusTypeDef RTC_SetWakeup(uint32_t seconds)
{
    HAL_StatusTypeDef status;

    // 기존 Wakeup 타이머 비활성화
    if (HAL_RTCEx_DeactivateWakeUpTimer(&hrtc) != HAL_OK) {
        // 이미 비활성화 상태일 수 있음 (정상)
    }

    // Wakeup 타이머 설정
    // Clock = LSE/16 = 32768/16 = 2048 Hz
    // Period = 2048 * seconds - 1
    uint32_t wakeup_counter = (2048 * seconds) - 1;

    if (wakeup_counter > 0xFFFF) {
        // 최대값 초과 시 다른 prescaler 사용
        // ck_spre (1Hz) 사용
        status = HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, seconds - 1,
                                              RTC_WAKEUPCLOCK_CK_SPRE_16BITS);
    } else {
        status = HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, wakeup_counter,
                                              RTC_WAKEUPCLOCK_RTCCLK_DIV16);
    }

    return status;
}

void Enter_StopMode_RTC(uint32_t seconds)
{
    // RTC Wakeup 설정
    if (RTC_SetWakeup(seconds) != HAL_OK) {
        Error_Handler();
    }

    // 모든 태스크 일시정지 (선택사항)
    vTaskSuspendAll();

    // 주변장치 저전력 설정
    // E-Paper Sleep
    extern void SSD1680_Sleep(void);
    SSD1680_Sleep();

    // 센서 전원 OFF
    PR_SENSOR_POWER_OFF();
   // CDS_FET_OFF();
    //BATTERY_FET_OFF();

    // GPIO를 Analog로 변경 (최소 전류)
    // (선택사항 - 필요한 핀만)

    // SysTick 비활성화
    HAL_SuspendTick();

    // STOP2 모드 진입 (가장 낮은 전력)
    //HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);

    HAL_SuspendTick();
	HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

    // === 여기서 RTC Wakeup 대기 ===

    // Wakeup 후 시스템 클럭 재설정
	extern void SystemClock_Config(void);
    SystemClock_Config();

    // SysTick 재활성화
    HAL_ResumeTick();

    // 주변장치 재활성화
    PR_SENSOR_POWER_ON();
    osDelay(10);  // 안정화 대기

    // 태스크 재개
    xTaskResumeAll();
}
// RTC Wakeup 콜백
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *hrtc)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    // 세마포어로 태스크 깨우기
    if (rtcWakeupSemHandle != NULL) {
        osSemaphoreRelease(rtcWakeupSemHandle);
    }

    // 컨텍스트 스위칭 (인터럽트에서 돌아올 때)
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void Debug_EnableLowPowerDebug(void)
{
    // STM32G0 시리즈

    // DBG 클럭 활성화 (STM32G0)
    __HAL_RCC_DBGMCU_CLK_ENABLE();

    // STOP/STANDBY 모드에서 디버그 활성 유지
    HAL_DBGMCU_EnableDBGStopMode();      // STOP 모드
    HAL_DBGMCU_EnableDBGStandbyMode();   // STANDBY 모드

}


/* USER CODE END Application */

