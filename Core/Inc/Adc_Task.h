/*
 * ADC_Task.h
 *
 *  Created on: Oct 26, 2025
 *      Author: Auto Generated
 */
/**
  ******************************************************************************
  * @file           : ADC_Task.h
  * @brief          : ADC Task Header File
  * @author         : Auto Generated
  * @date           : 2025-10-26
  ******************************************************************************
  * @attention
  *
  * ADC Task for STM32G071KBT6
  * - CDS and Battery Voltage Monitoring
  * - FET Control for Power Management
  * - Interrupt-based ADC Conversion
  *
  ******************************************************************************
  */

#ifndef __ADC_TASK_H__
#define __ADC_TASK_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g0xx_hal.h"
#include "cmsis_os2.h"
#include <stdbool.h>
#include <stdint.h>

/* Exported types ------------------------------------------------------------*/

/**
 * @brief ADC 상태 코드
 */
typedef enum {
    ADC_OK              = 0,    // 성공
    ADC_ERROR           = 1,    // 에러
    ADC_TIMEOUT         = 2,    // 타임아웃
    ADC_NOT_READY       = 3,    // 준비 안됨
    ADC_INVALID_PARAM   = 4     // 잘못된 파라미터
} ADC_Status_t;

/**
 * @brief ADC 설정 구조체
 */
typedef struct {
    uint32_t read_interval_ms;      // 읽기 간격 (ms)
    uint8_t averaging_count;        // 평균화 횟수 (1~16)
} ADC_Config_t;

/**
 * @brief ADC 데이터 구조체
 */
typedef struct {
    uint32_t cds_raw;               // CDS 원시 ADC 값
    uint32_t battery_raw;           // 배터리 원시 ADC 값
    float cds_voltage;              // CDS 전압 (V)
    float battery_voltage;          // 배터리 전압 (V)
    uint32_t timestamp;             // 타임스탬프 (ms)
    bool valid;                     // 데이터 유효성
} ADC_Data_t;


typedef struct {
    float cds_voltage;          // CDS 전압 (V)
    float battery_voltage;      // 배터리 전압 (V)
    uint32_t cds_raw;           // CDS 원시 값
    uint32_t battery_raw;       // 배터리 원시 값
    uint32_t ts_ms;             // 타임스탬프
} adc_msg_t;


/* Exported constants --------------------------------------------------------*/

/**
 * @brief ADC 태스크 설정
 */
#define ADC_TASK_PRIORITY           (osPriority_t) osPriorityNormal
#define ADC_TASK_STACK_SIZE         256
#define ADC_TASK_TIME_BASE          10     // 100ms 기본 타임베이스

/**
 * @brief ADC 기본 설정
 */
#define ADC_DEFAULT_READ_INTERVAL   1000    // 5초

/**
 * @brief ADC 메시지 큐 핸들 (Coordinator_Task.h에서 extern 선언 필요)
 */
extern osMessageQueueId_t qAdcToCoordHandle;

/* Exported macro ------------------------------------------------------------*/

/* Exported functions prototypes ---------------------------------------------*/

/**
 * @brief ADC 초기화
 * @param hadc ADC 핸들 포인터
 * @param config 설정 구조체 포인터 (NULL이면 기본 설정 사용)
 * @return ADC_Status_t
 */
ADC_Status_t ADC_Init(ADC_HandleTypeDef *hadc, ADC_Config_t *config);

/**
 * @brief ADC 해제
 * @return ADC_Status_t
 */
ADC_Status_t ADC_DeInit(void);

/**
 * @brief CDS 전압 읽기
 * @param raw_value 원시 ADC 값 저장 포인터 (NULL 가능)
 * @param voltage 전압 값 저장 포인터 (NULL 가능)
 * @return ADC_Status_t
 */
ADC_Status_t ADC_ReadCDS(uint32_t *raw_value, float *voltage);

/**
 * @brief 배터리 전압 읽기
 * @param raw_value 원시 ADC 값 저장 포인터 (NULL 가능)
 * @param voltage 전압 값 저장 포인터 (NULL 가능)
 * @return ADC_Status_t
 */
ADC_Status_t ADC_ReadBattery(uint32_t *raw_value, float *voltage);

/**
 * @brief 모든 ADC 값 읽기
 * @param data ADC 데이터 구조체 포인터
 * @return ADC_Status_t
 */
ADC_Status_t ADC_ReadAll(ADC_Data_t *data);

/**
 * @brief 마지막 ADC 데이터 가져오기
 * @param data ADC 데이터 구조체 포인터
 * @return ADC_Status_t
 */
ADC_Status_t ADC_GetLastData(ADC_Data_t *data);

/**
 * @brief FreeRTOS 태스크 시작
 * @return ADC_Status_t
 */
ADC_Status_t ADC_StartTask(void);

/**
 * @brief FreeRTOS 태스크 중지
 * @return ADC_Status_t
 */
ADC_Status_t ADC_StopTask(void);

/**
 * @brief ADC 태스크 함수
 * @param argument 사용 안 함
 */
void ADC_Task(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* __ADC_TASK_H__ */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
