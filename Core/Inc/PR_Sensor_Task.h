/*/**
  ******************************************************************************
  * @file           : PR_Sensor_Task.h
  * @brief          : XGZP6899D Pressure Sensor Driver Header
  * @author         : Auto Generated
  * @date           : 2025-10-25
  ******************************************************************************
  * @attention
  *
  * XGZP6899D I2C Pressure Sensor Driver for STM32G071KBT6
  * - I2C2 Interface
  * - Power Control via PA8
  * - Low Power Operation Support
  * - FreeRTOS Task Implementation
  *
  ******************************************************************************
  */

#ifndef __PR_SENSOR_TASK_H
#define __PR_SENSOR_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include <stdint.h>
#include <stdbool.h>

/* Exported types ------------------------------------------------------------*/

/**
 * @brief 압력 센서 상태 열거형
 */
typedef enum {
    PR_SENSOR_OK = 0,
    PR_SENSOR_ERROR,
    PR_SENSOR_TIMEOUT,
    PR_SENSOR_NOT_READY,
    PR_SENSOR_INVALID_PARAM
} PR_Sensor_Status_t;

/**
 * @brief 압력 범위 타입 (K 값 결정용)
 */
typedef enum {
    PR_RANGE_0_5_KPA = 0,      // -0.5~0.5 kPa, K=8192
    PR_RANGE_1_KPA,             // -1~1 kPa, K=4096
    PR_RANGE_2_5_KPA,           // -2.5~2.5 kPa, K=2048
    PR_RANGE_5_KPA,             // -5~5 kPa, K=1024
    PR_RANGE_10_KPA,            // -10~10 kPa, K=512
    PR_RANGE_20_KPA,            // -20~20 kPa, K=256
    PR_RANGE_40_KPA,            // -40~40 kPa, K=128
    PR_RANGE_100_KPA,           // -100~100 kPa, K=64
    PR_RANGE_200_KPA            // -100~200 kPa, K=32
} PR_Range_Type_t;

/**
 * @brief OSR (Over Sampling Ratio) 설정
 */
typedef enum {
    PR_OSR_256X = 4,
    PR_OSR_512X = 5,
    PR_OSR_1024X = 0,
    PR_OSR_2048X = 1,
    PR_OSR_4096X = 2,
    PR_OSR_8192X = 3,
    PR_OSR_16384X = 6,
    PR_OSR_32768X = 7
} PR_OSR_t;

/**
 * @brief 센서 데이터 구조체
 */
typedef struct {
    float pressure_Pa;          // 압력 (Pa)
    float temperature_C;        // 온도 (°C)
    int32_t  pressure_adc_filtered   ; // raw data
    uint32_t pressure_adc;      // 압력 ADC 원시 값
    int32_t  signed_pressure_adc ; // 부호확장 adc 값
    int32_t  pressure_adc_offset ; // 0  점 오프셋
    int32_t  offseted_pressure_adc ;
    uint16_t temperature_adc;   // 온도 ADC 원시 값
    uint32_t timestamp;         // 측정 시각 (tick)
    bool valid;                 // 데이터 유효성
} PR_Sensor_Data_t;

/**
 * @brief 센서 설정 구조체
 */
typedef struct {
    PR_Range_Type_t range_type; // 압력 범위
    PR_OSR_t osr;               // Over Sampling Ratio
    uint16_t k_value;           // 압력 변환 K 값
    uint32_t read_interval_ms;  // 읽기 주기 (ms)
    bool low_power_mode;        // 저전력 모드 활성화
} PR_Sensor_Config_t;

/* Exported constants --------------------------------------------------------*/
extern I2C_HandleTypeDef hi2c2;
/* I2C 관련 상수 */
#define PR_SENSOR_I2C_ADDR          (0x6D << 1)  // 7비트 주소를 8비트로 변환
#define PR_SENSOR_I2C_TIMEOUT       100          // I2C 타임아웃 (ms)

/* 레지스터 주소 */
#define PR_REG_DATA_MSB             0x06         // 압력 데이터 상위 바이트
#define PR_REG_DATA_CSB             0x07         // 압력 데이터 중간 바이트
#define PR_REG_DATA_LSB             0x08         // 압력 데이터 하위 바이트
#define PR_REG_TEMP_MSB             0x09         // 온도 데이터 상위 바이트
#define PR_REG_TEMP_LSB             0x0A         // 온도 데이터 하위 바이트
#define PR_REG_CMD                  0x30         // 측정 명령 레지스터
#define PR_REG_SYS_CONFIG           0xA5         // 시스템 설정 레지스터
#define PR_REG_P_CONFIG             0xA6         // 압력 설정 레지스터

/* 명령 비트 */
#define PR_CMD_COMBINED_CONV        0x0A         // 결합 변환 (온도 + 압력)
#define PR_CMD_SLEEP_MODE           0x0B         // 슬립 모드 변환
#define PR_CMD_SCO_BIT              0x08         // 변환 시작 비트

/* 기본 설정 값 */
#define PR_DEFAULT_K_VALUE          8192           // 기본 K 값 (100kPa 범위)
#define PR_DEFAULT_READ_INTERVAL    1000         // 기본 읽기 주기 (1초)
#define PR_POWERUP_DELAY_MS         50           // 전원 투입 후 대기 시간
#define PR_CONVERSION_TIME_MS       20           // 변환 완료 대기 시간

/* FreeRTOS 태스크 설정 */
#define PR_TASK_STACK_SIZE          256          // 스택 크기 (words)
#define PR_TASK_PRIORITY            (osPriorityNormal)

/* Exported macro ------------------------------------------------------------*/

/**
 * @brief PA8 핀을 통한 센서 전원 제어 매크로
 */
#define PR_SENSOR_POWER_ON()        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET)
#define PR_SENSOR_POWER_OFF()       HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET)
// CDS_FET_OFF();
 //BATTERY_FET_OFF();

/* Exported functions prototypes ---------------------------------------------*/

/**
 * @brief 압력 센서 초기화
 * @param hi2c I2C 핸들 포인터 (I2C2)
 * @param config 센서 설정 구조체 포인터 (NULL 시 기본값 사용)
 * @return PR_Sensor_Status_t 초기화 상태
 */
PR_Sensor_Status_t PR_Sensor_Init(I2C_HandleTypeDef *hi2c, PR_Sensor_Config_t *config);

/**
 * @brief 압력 센서 해제
 * @return PR_Sensor_Status_t 해제 상태
 */
PR_Sensor_Status_t PR_Sensor_DeInit(void);

/**
 * @brief 압력 및 온도 데이터 읽기
 * @param data 읽은 데이터를 저장할 구조체 포인터
 * @return PR_Sensor_Status_t 읽기 상태
 */
PR_Sensor_Status_t PR_Sensor_ReadData(PR_Sensor_Data_t *data);

/**
 * @brief 압력만 읽기 (빠른 읽기)
 * @param pressure_Pa 압력 값 저장 포인터 (Pa)
 * @return PR_Sensor_Status_t 읽기 상태
 */
PR_Sensor_Status_t PR_Sensor_ReadPressure(float *pressure_Pa);

/**
 * @brief 온도만 읽기
 * @param temperature_C 온도 값 저장 포인터 (°C)
 * @return PR_Sensor_Status_t 읽기 상태
 */
PR_Sensor_Status_t PR_Sensor_ReadTemperature(float *temperature_C);

/**
 * @brief OSR (Over Sampling Ratio) 설정
 * @param osr OSR 값
 * @return PR_Sensor_Status_t 설정 상태
 */
PR_Sensor_Status_t PR_Sensor_SetOSR(PR_OSR_t osr);

/**
 * @brief 저전력 모드 활성화/비활성화
 * @param enable true: 활성화, false: 비활성화
 * @return PR_Sensor_Status_t 설정 상태
 */
PR_Sensor_Status_t PR_Sensor_SetLowPowerMode(bool enable);

/**
 * @brief 센서 전원 제어
 * @param power_on true: 전원 켜기, false: 전원 끄기
 * @return PR_Sensor_Status_t 제어 상태
 */
PR_Sensor_Status_t PR_Sensor_PowerControl(bool power_on);

/**
 * @brief 센서 설정 변경
 * @param config 새로운 설정 구조체 포인터
 * @return PR_Sensor_Status_t 설정 상태
 */
PR_Sensor_Status_t PR_Sensor_Configure(PR_Sensor_Config_t *config);

/**
 * @brief 현재 센서 데이터 가져오기 (마지막 측정값)
 * @param data 데이터를 저장할 구조체 포인터
 * @return PR_Sensor_Status_t 가져오기 상태
 */
PR_Sensor_Status_t PR_Sensor_GetLastData(PR_Sensor_Data_t *data);

/**
 * @brief FreeRTOS 태스크 생성 및 시작
 * @return PR_Sensor_Status_t 태스크 생성 상태
 */
PR_Sensor_Status_t PR_Sensor_StartTask(void);

/**
 * @brief FreeRTOS 태스크 중지
 * @return PR_Sensor_Status_t 태스크 중지 상태
 */
PR_Sensor_Status_t PR_Sensor_StopTask(void);

/**
 * @brief 압력 센서 태스크 함수 (내부 사용)
 * @param argument 태스크 인자
 */
void PR_Sensor_Task(void *argument);



#ifdef __cplusplus
}
#endif

#endif /* __PR_SENSOR_TASK_H */
