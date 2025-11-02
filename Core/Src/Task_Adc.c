/*
 * ADC_Task.c
 *
 *  Created on: Oct 26, 2025
 *      Author: Auto Generated
 */
/**
  ******************************************************************************
  * @file           : ADC_Task.c
  * @brief          : ADC Task Implementation for CDS and Battery Monitoring
  * @author         : Auto Generated
  * @date           : 2025-10-26
  ******************************************************************************
  * @attention
  *
  * ADC Task for STM32G071KBT6
  * - PA0 (ADC1_IN0): CDS Voltage
  * - PA4 (ADC1_IN3): Battery Voltage
  * - PA5: Battery FET Control (Power Enable)
  * - PC6: CDS FET Control (Power Enable)
  * - Interrupt-based conversion completion
  * - FreeRTOS V2 Implementation
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "ADC_Task.h"
#include "Coordinator_Task.h"
#include <string.h>


/**
 * @brief ADC 메시지 구조체 (Coordinator로 전송)
 */

/**
 * @brief ADC 상태 열거형
 */
typedef enum {
    ADC_STATE_IDLE = 0,
    ADC_STATE_CDS_READING,
    ADC_STATE_CDS_COMPLETE,
    ADC_STATE_BATTERY_READING,
    ADC_STATE_BATTERY_COMPLETE
} ADC_State_t;

/**
 * @brief ADC 핸들 구조체
 */
typedef struct {
    ADC_HandleTypeDef *hadc;            // ADC 핸들
    ADC_Config_t config;                // ADC 설정
    ADC_Data_t last_data;               // 마지막 측정 데이터
    osThreadId_t task_handle;           // FreeRTOS 태스크 핸들
    osMutexId_t mutex_handle;           // 데이터 보호 뮤텍스
    osSemaphoreId_t conv_complete_sem;  // 변환 완료 세마포어
    ADC_State_t state;                  // 현재 상태
    bool initialized;                   // 초기화 상태
    bool task_running;                  // 태스크 실행 상태
} ADC_Handle_t;

/* Private define ------------------------------------------------------------*/

#define ADC_CDS_CHANNEL         ADC_CHANNEL_0      // PA0
#define ADC_BATTERY_CHANNEL     ADC_CHANNEL_3      // PA3

#define CDS_FET_PORT			GPIOC
#define CDS_FET_PIN				GPIO_PIN_6


#define BATTERY_FET_PORT        GPIOA
#define BATTERY_FET_PIN         GPIO_PIN_5




/* Private typedef -----------------------------------------------------------*/
#define PR_SENSOR_POWER_ON()        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET)
#define PR_SENSOR_POWER_OFF()       HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET)

#define CDS_FET_ON()           		HAL_GPIO_WritePin(CDS_FET_PORT, CDS_FET_PIN, GPIO_PIN_SET)
#define CDS_FET_OFF()           	HAL_GPIO_WritePin(CDS_FET_PORT, CDS_FET_PIN, GPIO_PIN_RESET)

#define BATTERY_FET_ON()        	HAL_GPIO_WritePin(BATTERY_FET_PORT, BATTERY_FET_PIN, GPIO_PIN_SET)
#define BATTERY_FET_OFF()       	HAL_GPIO_WritePin(BATTERY_FET_PORT, BATTERY_FET_PIN, GPIO_PIN_RESET)

#define ADC_STABILIZATION_MS    10      // FET ON 후 안정화 시간
#define ADC_TIMEOUT_MS          100     // ADC 변환 타임아웃

/* Private macro -------------------------------------------------------------*/

/* Private variables ---------------------------------------------------------*/

/* ADC 핸들 전역 변수 */
static ADC_Handle_t g_adc_handle = {0};

/* 태스크 속성 */
static const osThreadAttr_t adc_task_attributes = {
    .name = "ADC_Task",
    .priority = ADC_TASK_PRIORITY,
    .stack_size = ADC_TASK_STACK_SIZE * 4
};

/* 뮤텍스 속성 */
static const osMutexAttr_t adc_mutex_attributes = {
    .name = "ADC_Mutex"
};

/* 세마포어 속성 */
static const osSemaphoreAttr_t adc_sem_attributes = {
    .name = "ADC_ConvSem"
};

/* Private function prototypes -----------------------------------------------*/

static ADC_Status_t ADC_ConfigureChannel(uint32_t channel);
static ADC_Status_t ADC_StartConversion(void);
static void ADC_ConvertRawData(uint32_t cds_raw, uint32_t battery_raw, ADC_Data_t *data);

/* Private functions ---------------------------------------------------------*/

//// ==== Mailbox 넣기 유틸: 꽉 차면 오래된 것 버리고 덮기 ====
//static inline void Mailbox_PutLatest(osMessageQueueId_t q, const void* item, uint32_t size)
//{
//    if (osMessageQueuePut(q, item, 0, 0) == osErrorResource) {
//        adc_msg_t dump;
//        (void)osMessageQueueGet(q, &dump, NULL, 0);   // 오래된 1개 버림
//        (void)osMessageQueuePut(q, item, 0, 0);       // 재시도(성공)
//    }
//}

/**
 * @brief ADC 채널 설정
 */
static ADC_Status_t ADC_ConfigureChannel(uint32_t channel)
{
    ADC_ChannelConfTypeDef sConfig = {0};
    
    sConfig.Channel = channel;
    sConfig.Rank = ADC_REGULAR_RANK_1;
    sConfig.SamplingTime = ADC_SAMPLINGTIME_COMMON_1;
    
    if (HAL_ADC_ConfigChannel(g_adc_handle.hadc, &sConfig) != HAL_OK) {
        return ADC_ERROR;
    }
    
    return ADC_OK;
}

/**
 * @brief ADC 변환 시작 (인터럽트 모드)
 */
static ADC_Status_t ADC_StartConversion(void)
{
    if (HAL_ADC_Start_IT(g_adc_handle.hadc) != HAL_OK) {
        return ADC_ERROR;
    }
    
    return ADC_OK;
}

/**
 * @brief 원시 데이터를 실제 값으로 변환
 */
static void ADC_ConvertRawData(uint32_t cds_raw, uint32_t battery_raw, ADC_Data_t *data)
{
    // CDS 전압 계산 (12-bit ADC, 3.3V 기준)
    data->cds_voltage = ((float)cds_raw / 4095.0f) * 3.3f;
    
    // 배터리 전압 계산 (12-bit ADC, 3.3V 기준)
    // 실제 배터리 전압은 분압비를 고려해야 함
    data->battery_voltage = ((float)battery_raw / 4095.0f) * 3.3f;
    
    // 배터리 분압비 적용 (예: R1=10K, R2=10K -> 2배)
    data->battery_voltage *= 2.0f;
    
    data->cds_raw = cds_raw;
    data->battery_raw = battery_raw;
    data->timestamp = osKernelGetTickCount();
    data->valid = true;
}

/* Exported functions --------------------------------------------------------*/

/**
 * @brief ADC 초기화
 */
ADC_Status_t ADC_Init(ADC_HandleTypeDef *hadc, ADC_Config_t *config)
{
    if (hadc == NULL) {
        return ADC_INVALID_PARAM;
    }
    
    if (g_adc_handle.initialized) {
        return ADC_OK;  // 이미 초기화됨
    }
    
    // 핸들 초기화
    memset(&g_adc_handle, 0, sizeof(ADC_Handle_t));
    g_adc_handle.hadc = hadc;
    g_adc_handle.state = ADC_STATE_IDLE;
    
    // 설정 초기화
    if (config != NULL) {
        memcpy(&g_adc_handle.config, config, sizeof(ADC_Config_t));
    } else {
        // 기본 설정
        g_adc_handle.config.read_interval_ms = ADC_DEFAULT_READ_INTERVAL;
        g_adc_handle.config.averaging_count = 1;
    }
    
    // 뮤텍스 생성
    g_adc_handle.mutex_handle = osMutexNew(&adc_mutex_attributes);
    if (g_adc_handle.mutex_handle == NULL) {
        return ADC_ERROR;
    }
    
    // 세마포어 생성 (변환 완료 신호용)
    g_adc_handle.conv_complete_sem = osSemaphoreNew(1, 0, &adc_sem_attributes);
    if (g_adc_handle.conv_complete_sem == NULL) {
        osMutexDelete(g_adc_handle.mutex_handle);
        return ADC_ERROR;
    }
    
    // GPIO 초기화 (FET 제어 핀)
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    // PA5: Battery FET Control
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitStruct.Pin = BATTERY_FET_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BATTERY_FET_PORT, &GPIO_InitStruct);
    BATTERY_FET_OFF();
    
    // PC6: CDS FET Control
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitStruct.Pin = CDS_FET_PIN;
    HAL_GPIO_Init(CDS_FET_PORT, &GPIO_InitStruct);
    CDS_FET_OFF();
    
    // ADC 캘리브레이션
    if (HAL_ADCEx_Calibration_Start(g_adc_handle.hadc) != HAL_OK) {
        return ADC_ERROR;
    }
    
    g_adc_handle.initialized = true;
    
    return ADC_OK;
}

/**
 * @brief ADC 해제
 */
ADC_Status_t ADC_DeInit(void)
{
    if (!g_adc_handle.initialized) {
        return ADC_OK;
    }
    
    // 태스크 중지
    if (g_adc_handle.task_running) {
        ADC_StopTask();
    }
    
    // FET OFF
    CDS_FET_OFF();
    BATTERY_FET_OFF();
    
    // 세마포어 삭제
    if (g_adc_handle.conv_complete_sem != NULL) {
        osSemaphoreDelete(g_adc_handle.conv_complete_sem);
        g_adc_handle.conv_complete_sem = NULL;
    }
    
    // 뮤텍스 삭제
    if (g_adc_handle.mutex_handle != NULL) {
        osMutexDelete(g_adc_handle.mutex_handle);
        g_adc_handle.mutex_handle = NULL;
    }
    
    g_adc_handle.initialized = false;
    
    return ADC_OK;
}

/**
 * @brief CDS 전압 읽기
 */
ADC_Status_t ADC_ReadCDS(uint32_t *raw_value, float *voltage)
{
    if (!g_adc_handle.initialized) {
        return ADC_NOT_READY;
    }
    
    ADC_Status_t status;
    
    // CDS FET ON
    CDS_FET_ON();
    osDelay(ADC_STABILIZATION_MS);
    
    // 채널 설정
    status = ADC_ConfigureChannel(ADC_CDS_CHANNEL);
    if (status != ADC_OK) {
        CDS_FET_OFF();
        return status;
    }
    
    // 상태 설정
    g_adc_handle.state = ADC_STATE_CDS_READING;
    
    // 변환 시작
    status = ADC_StartConversion();
    if (status != ADC_OK) {
        CDS_FET_OFF();
        return status;
    }
    
    // 변환 완료 대기
    if (osSemaphoreAcquire(g_adc_handle.conv_complete_sem, ADC_TIMEOUT_MS) != osOK) {
        CDS_FET_OFF();
        return ADC_TIMEOUT;
    }
    
    // CDS FET OFF
    CDS_FET_OFF();
    
    // 결과 저장
    if (raw_value != NULL) {
        *raw_value = g_adc_handle.last_data.cds_raw;
    }
    if (voltage != NULL) {
        *voltage = g_adc_handle.last_data.cds_voltage;
    }
    
    g_adc_handle.state = ADC_STATE_IDLE;
    
    return ADC_OK;
}

/**
 * @brief 배터리 전압 읽기
 */
ADC_Status_t ADC_ReadBattery(uint32_t *raw_value, float *voltage)
{
    if (!g_adc_handle.initialized) {
        return ADC_NOT_READY;
    }
    
    ADC_Status_t status;
    
    // Battery FET ON
    BATTERY_FET_ON();
    osDelay(ADC_STABILIZATION_MS);
    
    // 채널 설정
    status = ADC_ConfigureChannel(ADC_BATTERY_CHANNEL);
    if (status != ADC_OK) {
        BATTERY_FET_OFF();
        return status;
    }
    
    // 상태 설정
    g_adc_handle.state = ADC_STATE_BATTERY_READING;
    
    // 변환 시작
    status = ADC_StartConversion();
    if (status != ADC_OK) {
        BATTERY_FET_OFF();
        return status;
    }
    
    // 변환 완료 대기
    if (osSemaphoreAcquire(g_adc_handle.conv_complete_sem, ADC_TIMEOUT_MS) != osOK) {
        BATTERY_FET_OFF();
        return ADC_TIMEOUT;
    }
    
    // Battery FET OFF
    BATTERY_FET_OFF();
    
    // 결과 저장
    if (raw_value != NULL) {
        *raw_value = g_adc_handle.last_data.battery_raw;
    }
    if (voltage != NULL) {
        *voltage = g_adc_handle.last_data.battery_voltage;
    }
    
    g_adc_handle.state = ADC_STATE_IDLE;
    
    return ADC_OK;
}

/**
 * @brief 모든 ADC 값 읽기
 */
ADC_Status_t ADC_ReadAll(ADC_Data_t *data)
{
    if (!g_adc_handle.initialized || data == NULL) {
        return ADC_INVALID_PARAM;
    }
    
    ADC_Status_t status;
    uint32_t cds_raw = 0;
    uint32_t battery_raw = 0;
    float cds_voltage = 0;
    float battery_voltage = 0;
    
    // CDS 읽기
    status = ADC_ReadCDS(&cds_raw, &cds_voltage);
    if (status != ADC_OK) {
        return status;
    }
    
    // 배터리 읽기
    status = ADC_ReadBattery(&battery_raw, &battery_voltage);
    if (status != ADC_OK) {
        return status;
    }
    
    // 데이터 변환 및 저장
    ADC_ConvertRawData(cds_raw, battery_raw, data);
    
    // 마지막 데이터 저장 (뮤텍스 사용)
    if (osMutexAcquire(g_adc_handle.mutex_handle, osWaitForever) == osOK) {
        memcpy(&g_adc_handle.last_data, data, sizeof(ADC_Data_t));
        osMutexRelease(g_adc_handle.mutex_handle);
    }
    
    return ADC_OK;
}

/**
 * @brief 마지막 ADC 데이터 가져오기
 */
ADC_Status_t ADC_GetLastData(ADC_Data_t *data)
{
    if (!g_adc_handle.initialized || data == NULL) {
        return ADC_INVALID_PARAM;
    }
    
    if (osMutexAcquire(g_adc_handle.mutex_handle, osWaitForever) == osOK) {
        memcpy(data, &g_adc_handle.last_data, sizeof(ADC_Data_t));
        osMutexRelease(g_adc_handle.mutex_handle);
        return ADC_OK;
    }
    
    return ADC_ERROR;
}

/**
 * @brief FreeRTOS 태스크 생성 및 시작
 */
ADC_Status_t ADC_StartTask(void)
{
    // ADC 초기화 (기본 설정)
	extern ADC_HandleTypeDef hadc1;

    if (ADC_Init(&hadc1, NULL) != ADC_OK) {
        Error_Handler();
    }

    // 또는 사용자 설정으로 초기화
    ADC_Config_t config;
    config.read_interval_ms = 3000;  // 3초마다 읽기
    config.averaging_count = 4;       // 4회 평균
    g_adc_handle.initialized = false ;
    if (ADC_Init(&hadc1, &config) != ADC_OK) {
        Error_Handler();
    }


    if (!g_adc_handle.initialized) {
        return ADC_NOT_READY;
    }
    
    if (g_adc_handle.task_running) {
        return ADC_OK;  // 이미 실행 중
    }
    
    // 태스크 생성
    g_adc_handle.task_handle = osThreadNew(ADC_Task, NULL, &adc_task_attributes);
    if (g_adc_handle.task_handle == NULL) {
        return ADC_ERROR;
    }
    
    g_adc_handle.task_running = true;
    
    return ADC_OK;
}

/**
 * @brief FreeRTOS 태스크 중지
 */
ADC_Status_t ADC_StopTask(void)
{
    if (!g_adc_handle.task_running) {
        return ADC_OK;
    }
    
    // 태스크 종료
    g_adc_handle.task_running = false;
    
    if (g_adc_handle.task_handle != NULL) {
        osThreadTerminate(g_adc_handle.task_handle);
        g_adc_handle.task_handle = NULL;
    }
    
    return ADC_OK;
}

/**
 * @brief ADC 변환 완료 콜백 (HAL 인터럽트에서 호출)
 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    if (hadc == g_adc_handle.hadc) {
        uint32_t adc_value = HAL_ADC_GetValue(hadc);
        
        // 상태에 따라 데이터 저장
        switch (g_adc_handle.state)

        {
            case ADC_STATE_CDS_READING:
                g_adc_handle.last_data.cds_raw = adc_value;
                g_adc_handle.last_data.cds_voltage = ((float)adc_value / 4095.0f) * 3.3f;
                g_adc_handle.state = ADC_STATE_CDS_COMPLETE;
                break;
                
            case ADC_STATE_BATTERY_READING:
                g_adc_handle.last_data.battery_raw = adc_value;
                g_adc_handle.last_data.battery_voltage = ((float)adc_value / 4095.0f) * 3.3f * 2.0f;
                g_adc_handle.state = ADC_STATE_BATTERY_COMPLETE;
                break;
                
            default:
                break;
        }
        
        // 세마포어 릴리즈 (대기 중인 태스크 깨우기)
        osSemaphoreRelease(g_adc_handle.conv_complete_sem);
    }
}

/**
 * @brief ADC 태스크 함수
 */
void ADC_Task(void *argument)
{
    (void)argument;
    
    ADC_Data_t adc_data;
    uint32_t update_counter = 0;
    
    // 초기 딜레이
    osDelay(1000);
    
    // 메인 루프
    while (1)
    {
        if (++update_counter >= ADC_TASK_TIME_BASE )
        {
            update_counter = 0;

            // 모든 ADC 값 읽기
            if (ADC_ReadAll(&adc_data) == ADC_OK)
            {
                if (adc_data.valid)
                {
                    // Coordinator로 메시지 전송
                    adc_msg_t m = {0};
                    m.cds_voltage 		= adc_data.cds_voltage;
                    m.battery_voltage 	= adc_data.battery_voltage;
                    m.cds_raw 			= adc_data.cds_raw;
                    m.battery_raw 		= adc_data.battery_raw;
                    m.ts_ms 			= osKernelGetTickCount();

                    // 메시지 큐가 존재하면 전송
                    if (qAdcToCoordHandle != NULL) {
                        Mailbox_PutLatest(qAdcToCoordHandle, &m, sizeof(m));
                    }
                }
            }
        }
        
        // 설정된 간격만큼 대기
        osDelay(10);
    }
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
