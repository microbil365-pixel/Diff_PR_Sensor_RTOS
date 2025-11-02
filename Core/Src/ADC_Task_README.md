# ADC Task 사용 가이드

## 개요
STM32G071KBT6용 FreeRTOS V2 기반 ADC 태스크 구현

## 하드웨어 구성
- **PA0 (ADC1_IN0)**: CDS 전압 측정
- **PA4 (ADC1_IN3)**: 배터리 전압 측정
- **PA5**: 배터리 FET 제어 (1=ON, 0=OFF)
- **PC6**: CDS FET 제어 (1=ON, 0=OFF)

## 주요 기능
- 인터럽트 기반 ADC 변환
- FET를 통한 전력 관리
- 뮤텍스를 통한 스레드 안전성
- 세마포어를 통한 변환 완료 동기화

## 파일 구성
```
ADC_Task.c      - 구현 파일
ADC_Task.h      - 헤더 파일
```

## CubeMX 설정

### 1. ADC1 설정
```
Analog > ADC1
- IN0 (PA0): Single-ended
- IN4 (PA4): Single-ended  (주의: IN3가 아니라 IN4입니다. PA4 = ADC1_IN4)
- 12-bit resolution
- Continuous Conversion Mode: Disabled
- DMA: Disabled
- Interrupt: Enabled (EOC - End of Conversion)
```

### 2. GPIO 설정
```
PA5: GPIO_Output (Battery FET Control)
PC6: GPIO_Output (CDS FET Control)
초기 상태: Low
```

### 3. NVIC 설정
```
ADC1 interrupt: Enabled
Priority: 적절한 값 설정 (예: 5)
```

## 사용 방법

### 1. 초기화
```c
#include "ADC_Task.h"

// main.c에서
extern ADC_HandleTypeDef hadc1;

void app_init(void)
{
    // ADC 초기화 (기본 설정)
    if (ADC_Init(&hadc1, NULL) != ADC_OK) {
        Error_Handler();
    }
    
    // 또는 사용자 설정으로 초기화
    ADC_Config_t config;
    config.read_interval_ms = 3000;  // 3초마다 읽기
    config.averaging_count = 4;       // 4회 평균
    
    if (ADC_Init(&hadc1, &config) != ADC_OK) {
        Error_Handler();
    }
    
    // 태스크 시작
    ADC_StartTask();
}
```

### 2. 인터럽트 콜백 추가
```c
// stm32g0xx_it.c 또는 main.c에
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    // ADC_Task.c에 정의된 콜백이 자동으로 호출됨
    // 추가 처리가 필요한 경우 여기에 작성
}
```

### 3. 개별 값 읽기
```c
// CDS 전압만 읽기
float cds_voltage;
if (ADC_ReadCDS(NULL, &cds_voltage) == ADC_OK) {
    printf("CDS: %.2fV\n", cds_voltage);
}

// 배터리 전압만 읽기
float battery_voltage;
if (ADC_ReadBattery(NULL, &battery_voltage) == ADC_OK) {
    printf("Battery: %.2fV\n", battery_voltage);
}
```

### 4. 모든 값 읽기
```c
ADC_Data_t adc_data;

if (ADC_ReadAll(&adc_data) == ADC_OK) {
    if (adc_data.valid) {
        printf("CDS: %.2fV (raw: %lu)\n", 
               adc_data.cds_voltage, adc_data.cds_raw);
        printf("Battery: %.2fV (raw: %lu)\n", 
               adc_data.battery_voltage, adc_data.battery_raw);
    }
}
```

### 5. 마지막 측정값 가져오기
```c
ADC_Data_t last_data;

// 다른 태스크에서 마지막 측정값 조회
if (ADC_GetLastData(&last_data) == ADC_OK) {
    if (last_data.valid) {
        printf("Last CDS: %.2fV\n", last_data.cds_voltage);
        printf("Last Battery: %.2fV\n", last_data.battery_voltage);
    }
}
```

## 동작 시퀀스

### CDS 전압 읽기
```
1. PC6 = 1 (CDS FET ON)
2. 10ms 안정화 대기
3. ADC1_IN0 채널 선택
4. ADC 변환 시작 (인터럽트 모드)
5. 변환 완료 인터럽트 대기 (세마포어)
6. PC6 = 0 (CDS FET OFF)
7. 결과 반환
```

### 배터리 전압 읽기
```
1. PA5 = 1 (Battery FET ON)
2. 10ms 안정화 대기
3. ADC1_IN4 채널 선택
4. ADC 변환 시작 (인터럽트 모드)
5. 변환 완료 인터럽트 대기 (세마포어)
6. PA5 = 0 (Battery FET OFF)
7. 결과 반환
```

## 전압 계산

### CDS 전압
```c
V_cds = (ADC_raw / 4095) × 3.3V
```

### 배터리 전압
```c
V_adc = (ADC_raw / 4095) × 3.3V
V_battery = V_adc × 2.0  // 분압비 R1:R2 = 1:1 가정
```

**주의**: 실제 회로의 분압비에 맞게 수정 필요!

## 타이밍 특성
- **FET 안정화 시간**: 10ms
- **ADC 변환 시간**: ~수십 us (샘플링 시간 + 변환 시간)
- **전체 읽기 시간**: ~20ms (CDS + Battery)

## 주의사항

1. **ADC 채널 확인**
   - PA4 = ADC1_IN4 (ADC1_IN3가 아님!)
   - CubeMX에서 올바른 채널 선택 필수

2. **분압비 확인**
   - 배터리 전압 측정 회로의 실제 분압비 확인
   - `ADC_ConvertRawData()` 함수에서 분압비 수정

3. **FET 제어**
   - FET ON 후 충분한 안정화 시간 필요
   - 측정 완료 후 반드시 FET OFF

4. **인터럽트 우선순위**
   - ADC 인터럽트 우선순위를 적절히 설정
   - FreeRTOS syscall 우선순위보다 낮게 설정

5. **전력 소모**
   - FET는 측정 시에만 ON
   - 불필요한 전력 소모 방지

## 통합 예제

### Coordinator Task에 통합
```c
// Coordinator_Task.c에서
extern ADC_Data_t g_adc_data;

void Coordinator_Task(void *argument)
{
    ADC_Data_t adc_data;
    
    while(1) {
        // ADC 데이터 가져오기
        if (ADC_GetLastData(&adc_data) == ADC_OK) {
            // 배터리 전압 체크
            if (adc_data.battery_voltage < 3.0f) {
                // 저전압 경고
            }
            
            // CDS 센서 값에 따라 동작
            if (adc_data.cds_voltage < 0.5f) {
                // 어두움 - LED ON 등
            }
        }
        
        osDelay(1000);
    }
}
```

## 트러블슈팅

### 1. ADC 값이 0으로 나옴
- FET 제어 핀 확인 (PA5, PC6)
- ADC 채널 설정 확인
- 인터럽트 활성화 확인

### 2. 변환 완료 타임아웃
- ADC 인터럽트 활성화 확인
- NVIC 설정 확인
- HAL_ADC_ConvCpltCallback 호출 확인

### 3. 전압이 부정확함
- 분압비 확인 및 수정
- ADC 레퍼런스 전압 확인 (3.3V)
- 안정화 시간 증가

## 라이선스
STMicroelectronics

---
Created on: Oct 26, 2025
