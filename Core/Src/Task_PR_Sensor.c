/*
 * Task_PR_Sensor_Improved.c
 *
 * 개선 사항:
 * 1. 명확한 데이터 흐름: Raw -> Converted -> Filtered -> Display
 * 2. 상태 관리 구조체로 통합
 * 3. 단계별 처리 함수 분리
 * 4. 주석으로 흐름 명시
 */

#include <Coordinator_Task.h>
#include "main.h"
#include "key.h"
#include <string.h>

/* ============================================================================
 * 필요한 상수 정의 (헤더 파일에서 가져와야 함)
 * ============================================================================ */

// 다음 상수들이 헤더 파일 (예: pr_sensor.h, main.h)에 정의되어 있어야 합니다:
// - PR_SENSOR_I2C_ADDR         : 센서 I2C 주소 (예: 0x6C << 1)
// - PR_SENSOR_I2C_TIMEOUT      : I2C 타임아웃 (예: 100)
// - PR_REG_CMD                 : 명령 레지스터 주소
// - PR_REG_DATA_MSB            : 데이터 레지스터 시작 주소
// - PR_REG_P_CONFIG            : 압력 설정 레지스터
// - PR_CMD_COMBINED_CONV       : 결합 변환 명령
// - PR_CMD_SLEEP_MODE          : 슬립 모드 명령
// - PR_CMD_SCO_BIT             : 변환 완료 비트
// - PR_POWERUP_DELAY_MS        : 전원 ON 후 대기 시간 (예: 50)
// - PR_CONVERSION_TIME_MS      : 변환 시간 (예: 100)
// - PR_DEFAULT_K_VALUE         : 기본 K 값 (예: 8192)
// - PR_DEFAULT_READ_INTERVAL   : 기본 읽기 주기 (예: 1000)
// - PR_TASK_PRIORITY           : Task 우선순위
// - PR_TASK_STACK_SIZE         : Task 스택 크기
// - PR_SENSOR_POWER_ON()       : 전원 ON 매크로 (예: HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET))
// - PR_SENSOR_POWER_OFF()      : 전원 OFF 매크로
// - SENSOR_TASK_TIME_BASE      : Task 실행 주기 (예: 100ms)

// 타입 정의 (헤더에 있어야 함)
// - PR_Sensor_Status_t         : 상태 enum (PR_SENSOR_OK, PR_SENSOR_ERROR 등)
// - PR_Sensor_Config_t         : 설정 구조체
// - PR_Sensor_Data_t           : 데이터 구조체
// - PR_Range_Type_t            : 압력 범위 enum
// - PR_OSR_t                   : OSR enum
// - pressure_msg_t             : 메시지 구조체
// - SW_t                       : 스위치 구조체

// extern 변수 (다른 파일에서 정의)
// - extern I2C_HandleTypeDef hi2c2;
// - extern osMessageQueueId_t qSensorToCoordHandle;
// - extern Sys_t Sys;

/* ============================================================================
 * Private Macros
 * ============================================================================ */

#define PR_IS_24BIT_NEGATIVE(val)   ((val) & 0x00800000)  // 24비트 부호 확인
#define PR_IS_16BIT_NEGATIVE(val)   ((val) & 0x8000)      // 16비트 부호 확인

/* ============================================================================
 * 기본 센서 핸들 구조체 (기존 코드 유지)
 * ============================================================================ */

/**
 * @brief 센서 핸들 구조체
 */
typedef struct {
    I2C_HandleTypeDef *hi2c;        // I2C 핸들
    PR_Sensor_Config_t config;      // 센서 설정
    PR_Sensor_Data_t last_data;     // 마지막 측정 데이터
    osThreadId_t task_handle;       // FreeRTOS 태스크 핸들
    osMutexId_t mutex_handle;       // 데이터 보호 뮤텍스
    bool initialized;               // 초기화 상태
    bool power_on;                  // 전원 상태
    bool task_running;              // 태스크 실행 상태
} PR_Sensor_Handle_t;

/* ============================================================================
 * 데이터 처리 파이프라인 구조체
 * ============================================================================ */

/**
 * @brief 압력 센서 데이터 처리 파이프라인
 *
 * 처리 순서:
 * 1. Raw ADC 값 읽기
 * 2. 물리값 변환 (Pa 단위)
 * 3. 필터링 (노이즈 제거)
 * 4. 오프셋 적용 (영점 조정)
 * 5. 디스플레이 값 결정
 */
typedef struct {
    // === Stage 1: Raw Data ===
    uint32_t raw_pressure_adc;      // 센서에서 읽은 원시 ADC 값 (24-bit)
    uint16_t raw_temperature_adc;   // 온도 원시 ADC 값 (16-bit)

    // === Stage 2: Converted Data ===
    int32_t  signed_pressure_adc;   // 부호 있는 압력 ADC (2의 보수 적용)
    float    pressure_Pa;           // 변환된 압력 (Pascal 단위)
    float    temperature_C;         // 변환된 온도 (섭씨)

    // === Stage 3: Filtered Data ===
    int32_t  filtered_adc;          // 필터링된 ADC 값 (노이즈 제거)

    // === Stage 4: Offset Applied ===
    int32_t  offset_adc;            // 영점 조정 오프셋
    float    final_pressure_Pa;     // 최종 압력 값 (오프셋 적용 후)

    // === Metadata ===
    uint32_t timestamp;             // 측정 시간
    bool     valid;                 // 데이터 유효성
} PR_Data_Pipeline_t;

/**
 * @brief 필터 상태 관리
 */
typedef struct {
    int32_t current_value;          // 현재 필터 출력 값
    bool    initialized;            // 필터 초기화 여부
} PR_Filter_State_t;

/* ============================================================================
 * Private Variables
 * ============================================================================ */

static PR_Sensor_Handle_t g_pr_sensor = {0};
static PR_Data_Pipeline_t g_pipeline = {0};
static PR_Filter_State_t  g_filter = {0};

static int32_t filtered_value = 0;  // ← 이 전역 변수!

static PR_Sensor_Status_t PR_StartConversion(void) ;
static PR_Sensor_Status_t PR_ReadRegisters(uint8_t reg, uint8_t *buffer, uint16_t length) ;
static PR_Sensor_Status_t PR_WaitConversionReady(uint32_t timeout_ms) ;
/* ============================================================================
 * Stage 1: Raw Data Reading
 * ============================================================================ */

/**
 * @brief [Stage 1] 센서에서 Raw ADC 값 읽기
 *
 * @param pipeline 데이터 파이프라인
 * @return PR_Sensor_Status_t 성공/실패
 */
static PR_Sensor_Status_t Stage1_ReadRawData(PR_Data_Pipeline_t *pipeline)
{
    PR_Sensor_Status_t status;
    uint8_t read_buffer[5];

    // 1.1 변환 시작 명령
    status = PR_StartConversion();
    if (status != PR_SENSOR_OK) {
        return status;
    }

    // 1.2 변환 완료 대기
    if (g_pr_sensor.config.low_power_mode) {
        osDelay(PR_CONVERSION_TIME_MS);
    } else {
        status = PR_WaitConversionReady(PR_CONVERSION_TIME_MS * 2);
        if (status != PR_SENSOR_OK) {
            return status;
        }
    }

    // 1.3 데이터 읽기 (5바이트: 압력 3바이트 + 온도 2바이트)
    status = PR_ReadRegisters(PR_REG_DATA_MSB, read_buffer, 5);
    if (status != PR_SENSOR_OK) {
        return status;
    }

    // 1.4 Raw 데이터 조립
    pipeline->raw_pressure_adc = ((uint32_t)read_buffer[0] << 16) |
                                  ((uint32_t)read_buffer[1] << 8) |
                                  ((uint32_t)read_buffer[2]);

    pipeline->raw_temperature_adc = ((uint16_t)read_buffer[3] << 8) |
                                    ((uint16_t)read_buffer[4]);

    pipeline->valid = true;
    pipeline->timestamp = osKernelGetTickCount();

    return PR_SENSOR_OK;
}

/* ============================================================================
 * Stage 2: Data Conversion
 * ============================================================================ */

/**
 * @brief [Stage 2] Raw ADC를 물리값으로 변환
 *
 * @param pipeline 데이터 파이프라인
 */
static void Stage2_ConvertToPhysical(PR_Data_Pipeline_t *pipeline)
{
    // 2.1 압력 ADC: 24비트 부호 있는 정수로 변환 (2의 보수)
    if (PR_IS_24BIT_NEGATIVE(pipeline->raw_pressure_adc)) {
        // 음수: 상위 8비트를 0xFF로 채움
        pipeline->signed_pressure_adc = (int32_t)(pipeline->raw_pressure_adc | 0xFF000000);
    } else {
        // 양수: 그대로 사용
        pipeline->signed_pressure_adc = (int32_t)pipeline->raw_pressure_adc;
    }

    // 2.2 압력 물리값 변환 (Pascal 단위)
    // Formula: Pressure(Pa) = ADC_value / K_value
    pipeline->pressure_Pa = (float)pipeline->signed_pressure_adc /
                            (float)g_pr_sensor.config.k_value;

    // 2.3 온도 변환 (섭씨)
    if (PR_IS_16BIT_NEGATIVE(pipeline->raw_temperature_adc)) {
        int16_t signed_temp = (int16_t)pipeline->raw_temperature_adc;
        pipeline->temperature_C = (float)signed_temp / 256.0f;
    } else {
        pipeline->temperature_C = (float)pipeline->raw_temperature_adc / 256.0f;
    }
}

/* ============================================================================
 * Stage 3: Filtering
 * ============================================================================ */

/**
 * @brief [Stage 3] 적응형 필터 적용 (노이즈 제거)
 *
 * 필터 전략:
 * - 큰 변화: 빠른 응답 (alpha = 0.75)
 * - 작은 변화: 느린 응답 (alpha = 0.125) - 안정적
 *
 * @param pipeline 데이터 파이프라인
 * @param filter 필터 상태
 */
static void Stage3_ApplyFilter(PR_Data_Pipeline_t *pipeline, PR_Filter_State_t *filter)
{
    // 3.1 필터 초기화 (첫 실행)
    if (!filter->initialized)
    {
        filter->current_value = pipeline->signed_pressure_adc ;
        filter->initialized = true;
        pipeline->filtered_adc = filter->current_value;
        return;
    }

    // 3.2 변화량 계산
    int32_t change = pipeline->signed_pressure_adc - filter->current_value;
    if (change < 0)
    	change = -change;

    // 3.3 변화량에 따른 적응형 필터링
    #define LARGE_CHANGE_THRESHOLD  10000

    if (change > LARGE_CHANGE_THRESHOLD)
    {
        // 급격한 변화: 빠른 응답 (alpha = 0.75 = 3/4)
        filter->current_value = (pipeline->signed_pressure_adc * 3 + filter->current_value) >> 2;
    } else {
        // 완만한 변화: 느린 응답 (alpha = 0.125 = 1/8) - 노이즈 제거
        filter->current_value = (pipeline->signed_pressure_adc + filter->current_value * 7) >> 3;
    }

    pipeline->filtered_adc = filter->current_value;
}

/* ============================================================================
 * Stage 4: Offset Application
 * ============================================================================ */

/**
 * @brief [Stage 4] 영점 조정 (오프셋 적용)
 *
 * @param pipeline 데이터 파이프라인
 */
static void Stage4_ApplyOffset(PR_Data_Pipeline_t *pipeline)
{
    // 4.1 오프셋을 적용한 최종 압력 계산
    int32_t offset_applied_adc = pipeline->filtered_adc - pipeline->offset_adc;

    // 4.2 물리값으로 변환
    pipeline->final_pressure_Pa = (float)offset_applied_adc /
                                  (float)g_pr_sensor.config.k_value;
}

/* ============================================================================
 * Public Interface Functions
 * ============================================================================ */

/**
 * @brief 영점 조정 (Zero Calibration)
 *
 * 사용 시점: 사용자가 버튼을 눌러 현재 값을 0으로 설정
 */
void PR_Sensor_SetZeroOffset(void)
{
    g_pipeline.offset_adc = g_pipeline.filtered_adc;

    g_filter.current_value = 0;
    g_filter.initialized = true;  // 필터가 이미 초기화되어 있음을 유지
}

/**
 * @brief 전체 데이터 파이프라인 실행
 *
 * 처리 순서:
 * Stage 1: Raw 데이터 읽기
 * Stage 2: 물리값 변환
 * Stage 3: 필터링
 * Stage 4: 오프셋 적용
 *
 * @param data 출력 데이터 (호환성 유지)
 * @return PR_Sensor_Status_t 성공/실패
 */
PR_Sensor_Status_t PR_Sensor_ReadData(PR_Sensor_Data_t *data)
{
    if (!g_pr_sensor.initialized || data == NULL) {
        return PR_SENSOR_INVALID_PARAM;
    }

    if (!g_pr_sensor.power_on) {
        return PR_SENSOR_NOT_READY;
    }

    PR_Sensor_Status_t status;

    // ========================================
    // Stage 1: Raw Data Reading
    // ========================================
    status = Stage1_ReadRawData(&g_pipeline);
    if (status != PR_SENSOR_OK) {
        return status;
    }

    // ========================================
    // Stage 2: Physical Conversion
    // ========================================
    Stage2_ConvertToPhysical(&g_pipeline);

    // ========================================
    // Stage 3: Adaptive Filtering
    // ========================================
    Stage3_ApplyFilter(&g_pipeline, &g_filter);

    // ========================================
    // Stage 4: Offset Application
    // ========================================
    Stage4_ApplyOffset(&g_pipeline);

    // ========================================
    // 결과를 기존 구조체로 복사 (호환성)
    // ========================================
    data->pressure_adc 			= g_pipeline.raw_pressure_adc;
    data->temperature_adc 		= g_pipeline.raw_temperature_adc;
    data->signed_pressure_adc 	= g_pipeline.signed_pressure_adc;
    data->pressure_Pa 			= g_pipeline.final_pressure_Pa;  // 최종값
    data->temperature_C 		= g_pipeline.temperature_C;
    data->pressure_adc_filtered = g_pipeline.filtered_adc;
    data->pressure_adc_offset 	= g_pipeline.offset_adc;
    data->timestamp				= g_pipeline.timestamp;
    data->valid 				= g_pipeline.valid;

    // 마지막 데이터 저장 (뮤텍스 보호)
    if (osMutexAcquire(g_pr_sensor.mutex_handle, osWaitForever) == osOK)
    {
        memcpy(&g_pr_sensor.last_data, data, sizeof(PR_Sensor_Data_t));
        osMutexRelease(g_pr_sensor.mutex_handle);
    }

    return PR_SENSOR_OK;
}

/* ============================================================================
 * Task Implementation
 * ============================================================================ */

/**
 * @brief 압력 센서 Task (간소화 버전)
 *
 * 주요 흐름:
 * 1. 버튼 체크 (영점 조정)
 * 2. 센서 읽기 (10초마다)
 * 3. 메시지 전송
 */
static volatile bool g_force_update = false;

void PR_Sensor_Task(void *argument)
{
    (void)argument;

    SW_t SW3;
    uint32_t update_counter = 0;
    PR_Sensor_Data_t sensor_data;

    // ==========================================
    // 1. 센서 초기화
    // ==========================================
    PR_Sensor_Config_t config = {
        .range_type = PR_RANGE_0_5_KPA,
        .osr = PR_OSR_1024X,
        .k_value = PR_DEFAULT_K_VALUE,
        .read_interval_ms = 100,
        .low_power_mode = true
    };

    if (PR_Sensor_Init(&hi2c2, &config) != PR_SENSOR_OK) {
        Error_Handler();
    }

    // ==========================================
    // 2. 메인 루프
    // ==========================================
    while (1)
    {
        // ------------------------------------------
        // 2.1 버튼 체크 (영점 조정)
        // ------------------------------------------
        SW_3(&SW3);
        if (SW3.PRESSED_EVENT == 1) {
            SW3.PRESSED_EVENT = 0;
            PR_Sensor_SetZeroOffset();  // 명확한 함수명
            g_force_update = true;

        }

        // ------------------------------------------
        // 2.2 주기적 센서 읽기 (10초마다)
        // ------------------------------------------
        if (++update_counter >= SENSOR_TASK_TIME_BASE * 10  || (g_force_update == true) )
        {
            update_counter = 0;
            g_force_update = false;  // 플래그 리셋
            // 전체 파이프라인 실행 (Stage 1~4)
            if (PR_Sensor_ReadData(&sensor_data) == PR_SENSOR_OK)
            {
                if (sensor_data.valid)
                {
                    // 전역 시스템 상태 업데이트
                    Sys.pressure_Pa = sensor_data.pressure_Pa;
                    Sys.temperature = sensor_data.temperature_C;

                    // Coordinator에 메시지 전송
                    pressure_msg_t msg = {
                        .pa_x10 = (int32_t)(sensor_data.pressure_Pa * 10),
                        .ts_ms = osKernelGetTickCount(),
						.force_update = g_force_update  // ← 플래그 추가
                    };

                    Mailbox_PutLatest(qSensorToCoordHandle, &msg, sizeof(msg));
                }
            }
        }

        osDelay(SENSOR_TASK_TIME_BASE);
    }
}

/* ============================================================================
 * 기존 함수 유지 (하위 호환성)
 * ============================================================================ */

// PR_WriteRegister, PR_ReadRegister, PR_StartConversion 등
// 기존 Helper 함수들은 그대로 유지...
// (생략 - 원본 코드 참조)


/* ============================================================================
 * Helper Functions (기존 코드 유지)
 * ============================================================================ */

/**
 * @brief I2C 레지스터 쓰기
 */
static PR_Sensor_Status_t PR_WriteRegister(uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};
    HAL_StatusTypeDef status;

    status = HAL_I2C_Master_Transmit(g_pr_sensor.hi2c, PR_SENSOR_I2C_ADDR,
                                     data, 2, PR_SENSOR_I2C_TIMEOUT);

    return (status == HAL_OK) ? PR_SENSOR_OK : PR_SENSOR_ERROR;
}

/**
 * @brief I2C 레지스터 읽기 (1바이트)
 */
static PR_Sensor_Status_t PR_ReadRegister(uint8_t reg, uint8_t *value)
{
    HAL_StatusTypeDef status;

    status = HAL_I2C_Master_Transmit(g_pr_sensor.hi2c, PR_SENSOR_I2C_ADDR,
                                     &reg, 1, PR_SENSOR_I2C_TIMEOUT);
    if (status != HAL_OK) {
        return PR_SENSOR_ERROR;
    }

    status = HAL_I2C_Master_Receive(g_pr_sensor.hi2c, PR_SENSOR_I2C_ADDR,
                                    value, 1, PR_SENSOR_I2C_TIMEOUT);

    return (status == HAL_OK) ? PR_SENSOR_OK : PR_SENSOR_ERROR;
}

/**
 * @brief I2C 레지스터 읽기 (다중 바이트)
 */
static PR_Sensor_Status_t PR_ReadRegisters(uint8_t reg, uint8_t *buffer, uint16_t length)
{
    HAL_StatusTypeDef status;

    status = HAL_I2C_Master_Transmit(g_pr_sensor.hi2c, PR_SENSOR_I2C_ADDR,
                                     &reg, 1, PR_SENSOR_I2C_TIMEOUT);
    if (status != HAL_OK) {
        return PR_SENSOR_ERROR;
    }

    status = HAL_I2C_Master_Receive(g_pr_sensor.hi2c, PR_SENSOR_I2C_ADDR,
                                    buffer, length, PR_SENSOR_I2C_TIMEOUT);

    return (status == HAL_OK) ? PR_SENSOR_OK : PR_SENSOR_ERROR;
}

/**
 * @brief 변환 시작
 */
static PR_Sensor_Status_t PR_StartConversion(void)
{
    return PR_WriteRegister(PR_REG_CMD, PR_CMD_COMBINED_CONV);
}

/**
 * @brief 변환 완료 대기
 */
static PR_Sensor_Status_t PR_WaitConversionReady(uint32_t timeout_ms)
{
    uint32_t start_tick = osKernelGetTickCount();
    uint8_t cmd_reg;

    while ((osKernelGetTickCount() - start_tick) < timeout_ms) {
        if (PR_ReadRegister(PR_REG_CMD, &cmd_reg) == PR_SENSOR_OK) {
            // SCO 비트가 0이면 변환 완료
            if ((cmd_reg & PR_CMD_SCO_BIT) == 0) {
                return PR_SENSOR_OK;
            }
        }
        osDelay(1);
    }

    return PR_SENSOR_TIMEOUT;
}

/**
 * @brief 압력 범위에 따른 K 값 가져오기
 */
static uint16_t PR_GetKValue(PR_Range_Type_t range_type)
{
    /* K 값 테이블 (압력 범위별) */
    static const uint16_t PR_K_VALUE_TABLE[] = {
        8192,   // PR_RANGE_0_5_KPA
        4096,   // PR_RANGE_1_KPA
        2048,   // PR_RANGE_2_5_KPA
        1024,   // PR_RANGE_5_KPA
        512,    // PR_RANGE_10_KPA
        256,    // PR_RANGE_20_KPA
        128,    // PR_RANGE_40_KPA
        64,     // PR_RANGE_100_KPA
        32      // PR_RANGE_200_KPA
    };

    if (range_type < sizeof(PR_K_VALUE_TABLE) / sizeof(PR_K_VALUE_TABLE[0]))
    {
        return PR_K_VALUE_TABLE[range_type];
    }
    return PR_DEFAULT_K_VALUE;
}

/* ============================================================================
 * Initialization Functions (기존 코드 유지)
 * ============================================================================ */

/**
 * @brief 압력 센서 초기화
 */
PR_Sensor_Status_t PR_Sensor_Init(I2C_HandleTypeDef *hi2c, PR_Sensor_Config_t *config)
{
    if (hi2c == NULL) {
        return PR_SENSOR_INVALID_PARAM;
    }

    if (g_pr_sensor.initialized) {
        return PR_SENSOR_OK;  // 이미 초기화됨
    }

    // 핸들 초기화
    memset(&g_pr_sensor, 0, sizeof(PR_Sensor_Handle_t));
    g_pr_sensor.hi2c = hi2c;

    // 설정 초기화
    if (config != NULL)
    {
        memcpy(&g_pr_sensor.config, config, sizeof(PR_Sensor_Config_t));
    } else {
        // 기본 설정
        g_pr_sensor.config.range_type = PR_RANGE_0_5_KPA;
        g_pr_sensor.config.osr = PR_OSR_8192X;
        g_pr_sensor.config.k_value = PR_DEFAULT_K_VALUE;
        g_pr_sensor.config.read_interval_ms = PR_DEFAULT_READ_INTERVAL;
        g_pr_sensor.config.low_power_mode = false;
    }

    // K 값 자동 설정
    g_pr_sensor.config.k_value = PR_GetKValue(g_pr_sensor.config.range_type);

    // 뮤텍스 생성
    const osMutexAttr_t pr_mutex_attributes = {
        .name = "PR_Mutex"
    };

    g_pr_sensor.mutex_handle = osMutexNew(&pr_mutex_attributes);
    if (g_pr_sensor.mutex_handle == NULL) {
        return PR_SENSOR_ERROR;
    }

    // PA8 핀 초기화 (전원 제어)
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    // 센서 전원 켜기
    PR_SENSOR_POWER_ON();
    g_pr_sensor.power_on = true;
    osDelay(PR_POWERUP_DELAY_MS);

    g_pr_sensor.initialized = true;

    return PR_SENSOR_OK;
}

/**
 * @brief 압력 센서 해제
 */
PR_Sensor_Status_t PR_Sensor_DeInit(void)
{
    if (!g_pr_sensor.initialized) {
        return PR_SENSOR_OK;
    }

    // 태스크 중지
    if (g_pr_sensor.task_running) {
        PR_Sensor_StopTask();
    }

    // 센서 전원 끄기
    PR_SENSOR_POWER_OFF();
    g_pr_sensor.power_on = false;

    // 뮤텍스 삭제
    if (g_pr_sensor.mutex_handle != NULL) {
        osMutexDelete(g_pr_sensor.mutex_handle);
        g_pr_sensor.mutex_handle = NULL;
    }

    g_pr_sensor.initialized = false;

    return PR_SENSOR_OK;
}

/* ============================================================================
 * Additional Functions (기존 호환성 유지)
 * ============================================================================ */

/**
 * @brief 압력만 읽기 (빠른 읽기)
 */
PR_Sensor_Status_t PR_Sensor_ReadPressure(float *pressure_Pa)
{
    if (pressure_Pa == NULL) {
        return PR_SENSOR_INVALID_PARAM;
    }

    PR_Sensor_Data_t data;
    PR_Sensor_Status_t status = PR_Sensor_ReadData(&data);

    if (status == PR_SENSOR_OK) {
        *pressure_Pa = data.pressure_Pa;
    }

    return status;
}

/**
 * @brief 온도만 읽기
 */
PR_Sensor_Status_t PR_Sensor_ReadTemperature(float *temperature_C)
{
    if (temperature_C == NULL) {
        return PR_SENSOR_INVALID_PARAM;
    }

    PR_Sensor_Data_t data;
    PR_Sensor_Status_t status = PR_Sensor_ReadData(&data);

    if (status == PR_SENSOR_OK) {
        *temperature_C = data.temperature_C;
    }

    return status;
}

/**
 * @brief OSR (Over Sampling Ratio) 설정
 */
PR_Sensor_Status_t PR_Sensor_SetOSR(PR_OSR_t osr)
{
    if (!g_pr_sensor.initialized)
    {
        return PR_SENSOR_NOT_READY;
    }

    uint8_t p_config = (osr & 0x07);
    PR_Sensor_Status_t status = PR_WriteRegister(PR_REG_P_CONFIG, p_config);

    if (status == PR_SENSOR_OK)
    {
        g_pr_sensor.config.osr = osr;
    }

    return status;
}

/**
 * @brief 저전력 모드 활성화/비활성화
 */
PR_Sensor_Status_t PR_Sensor_SetLowPowerMode(bool enable)
{
    if (!g_pr_sensor.initialized)
    {
        return PR_SENSOR_NOT_READY;
    }

    g_pr_sensor.config.low_power_mode = enable;

    if (enable)
    {
        return PR_WriteRegister(PR_REG_CMD, PR_CMD_SLEEP_MODE);
    }
    else
    {
        return PR_WriteRegister(PR_REG_CMD, PR_CMD_COMBINED_CONV);
    }
}

/**
 * @brief 센서 전원 제어
 */
PR_Sensor_Status_t PR_Sensor_PowerControl(bool power_on)
{
    if (!g_pr_sensor.initialized)
    {
        return PR_SENSOR_NOT_READY;
    }

    if (power_on) {
        PR_SENSOR_POWER_ON();
        osDelay(PR_POWERUP_DELAY_MS);
        g_pr_sensor.power_on = true;
    } else {
        PR_SENSOR_POWER_OFF();
        g_pr_sensor.power_on = false;
    }

    return PR_SENSOR_OK;
}

/**
 * @brief 센서 설정 변경
 */
PR_Sensor_Status_t PR_Sensor_Configure(PR_Sensor_Config_t *config)
{
    if (!g_pr_sensor.initialized || config == NULL)
    {
        return PR_SENSOR_INVALID_PARAM;
    }

    // K 값 업데이트
    config->k_value = PR_GetKValue(config->range_type);

    // 설정 복사
    memcpy(&g_pr_sensor.config, config, sizeof(PR_Sensor_Config_t));

    // OSR 재설정
    return PR_Sensor_SetOSR(config->osr);
}

/**
 * @brief 현재 센서 데이터 가져오기 (마지막 측정값)
 */
PR_Sensor_Status_t PR_Sensor_GetLastData(PR_Sensor_Data_t *data)
{
    if (!g_pr_sensor.initialized || data == NULL) {
        return PR_SENSOR_INVALID_PARAM;
    }

    if (osMutexAcquire(g_pr_sensor.mutex_handle, osWaitForever) == osOK) {
        memcpy(data, &g_pr_sensor.last_data, sizeof(PR_Sensor_Data_t));
        osMutexRelease(g_pr_sensor.mutex_handle);
        return PR_SENSOR_OK;
    }

    return PR_SENSOR_ERROR;
}

/**
 * @brief FreeRTOS 태스크 생성 및 시작
 */
PR_Sensor_Status_t PR_Sensor_StartTask(void)
{
    if (!g_pr_sensor.initialized) {
        return PR_SENSOR_NOT_READY;
    }

    if (g_pr_sensor.task_running) {
        return PR_SENSOR_OK;  // 이미 실행 중
    }

    // 태스크 생성
    const osThreadAttr_t pr_task_attributes = {
        .name = "PR_Sensor",
        .priority = PR_TASK_PRIORITY,
        .stack_size = PR_TASK_STACK_SIZE * 4
    };

    g_pr_sensor.task_handle = osThreadNew(PR_Sensor_Task, NULL, &pr_task_attributes);
    if (g_pr_sensor.task_handle == NULL) {
        return PR_SENSOR_ERROR;
    }

    g_pr_sensor.task_running = true;

    return PR_SENSOR_OK;
}

/**
 * @brief FreeRTOS 태스크 중지
 */
PR_Sensor_Status_t PR_Sensor_StopTask(void)
{
    if (!g_pr_sensor.task_running) {
        return PR_SENSOR_OK;
    }

    // 태스크 종료
    g_pr_sensor.task_running = false;

    if (g_pr_sensor.task_handle != NULL) {
        osThreadTerminate(g_pr_sensor.task_handle);
        g_pr_sensor.task_handle = NULL;
    }

    return PR_SENSOR_OK;
}

//// Mailbox 헬퍼 함수
//static inline void Mailbox_PutLatest(osMessageQueueId_t q, const void* item, uint32_t size)
//{
//    if (osMessageQueuePut(q, item, 0, 0) == osErrorResource)
//    {
//        pressure_msg_t dump;
//        (void)osMessageQueueGet(q, &dump, NULL, 0);
//        (void)osMessageQueuePut(q, item, 0, 0);
//    }
//}
