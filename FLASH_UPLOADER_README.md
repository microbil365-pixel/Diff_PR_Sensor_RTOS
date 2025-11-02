# Flash Uploader 시스템 - PC에서 MCU로 폰트/이미지 업로드

PC (Python GUI) ↔ UART/USB ↔ MCU ↔ SPI ↔ W25Qxx Flash

## 🎯 목적

- Flash 프로그래머 없이도 외부 Flash에 폰트/이미지 기록
- USB 케이블만으로 에셋 업데이트
- 생산 현장 및 개발 단계 모두 사용 가능

## 📁 파일 구조

```
Core/
├── Inc/
│   └── flash_uploader.h         # Uploader 프로토콜 헤더
│
└── Src/
    ├── flash_uploader.c         # Uploader 프로토콜 구현
    └── flash_uploader_example.c # MCU 측 사용 예제

tools/
├── flash_uploader_gui.py        # PC 측 GUI 업로더
└── create_font_binary.py        # 폰트 바이너리 변환 도구
```

## 🚀 사용 방법

### 1단계: MCU 펌웨어에 Uploader 모드 추가

#### 방법 A: 버튼으로 모드 전환 (권장)

```c
// main.c

#include "flash_uploader_example.h"

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_SPI1_Init();

    // BOOT 버튼 눌림 확인
    if (HAL_GPIO_ReadPin(BUTTON_GPIO_Port, BUTTON_Pin) == GPIO_PIN_RESET) {
        // Flash Uploader 모드
        flash_uploader_mode_start();  // 무한 루프
    }

    // 일반 모드
    osKernelInitialize();
    // Task 생성...
    osKernelStart();

    while (1) {}
}
```

#### 방법 B: 별도 빌드 설정

```c
// main.c

#ifdef FLASH_UPLOADER_MODE
    flash_uploader_mode_start();
#else
    // 일반 펌웨어
    osKernelInitialize();
    osKernelStart();
#endif
```

### 2단계: PC에서 폰트 바이너리 생성

기존 내부 Flash 폰트를 바이너리로 변환:

```python
# tools/create_font_binary.py 수정하여 사용

# 1. Font_roboto_36.c 에서 데이터 추출
# 2. 바이너리 파일 생성
python create_font_binary.py

# 출력: roboto_36.bin
```

**또는 기존 Font_roboto_36.c를 그대로 MCU에서 읽어서 변환 후 저장하는 방법도 가능**

### 3단계: PC 업로더 GUI 실행

```bash
cd tools
pip install pyserial
python flash_uploader_gui.py
```

### 4단계: 업로드

**PC 측 GUI 조작:**

1. **연결**
   - 포트 선택 (예: COM3)
   - "연결" 버튼 클릭
   - 연결 성공 시 Flash 정보 표시

2. **파티션 초기화** (최초 1회)
   - "폰트 파티션 지우기" 클릭

3. **폰트 업로드**
   - 파일: `roboto_36.bin` 선택
   - 이름: `roboto_36` 입력
   - 타입: `폰트` 선택
   - "업로드" 클릭

4. **검증**
   - 자동으로 CRC32 검증 수행
   - "업로드 및 검증 완료!" 메시지 확인

5. **MCU 재시작** (선택)
   - 일반 모드로 돌아가려면 MCU 리셋

### 5단계: 외부 Flash 폰트 사용

```c
#include "gfx_external.h"

void use_external_font(void) {
    static w25qxx_t flash;
    static asset_manager_t mgr;
    static tFont_External ext_font;
    static uint8_t cache[512];

    // 초기화
    w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4);
    asset_manager_init(&mgr, &flash);

    // 폰트 로드
    asset_load_font(&mgr, "roboto_36", &ext_font, cache, sizeof(cache));

    // 텍스트 그리기
    gfx_draw_string_external(50, 10, "0123", &ext_font,
                            COLOR_BLACK, GFX_ROTATE_90);

    // 정리
    asset_unload_font(&ext_font);
    asset_manager_deinit(&mgr);
}
```

## 📡 프로토콜

### 패킷 구조

```
[Header (16 bytes)]
┌──────────┬─────────┬──────┬─────────┬──────────┬──────────┐
│ Magic    │ Version │ CMD  │Reserved │ DataLen  │ Checksum │
│ (4B)     │ (2B)    │ (1B) │ (1B)    │ (4B)     │ (4B)     │
└──────────┴─────────┴──────┴─────────┴──────────┴──────────┘

[Data (variable)]
└──────────────────────────────────────────────────────────┘
```

### 명령 코드

| 명령 | 코드 | 기능 |
|------|------|------|
| PING | 0x01 | 연결 확인 |
| GET_INFO | 0x02 | Flash 정보 조회 |
| ERASE_PARTITION | 0x03 | 파티션 지우기 |
| WRITE_ASSET | 0x04 | 에셋 기록 |
| VERIFY_ASSET | 0x05 | 에셋 검증 |
| LIST_ASSETS | 0x06 | 에셋 목록 |
| RESET_MCU | 0xFF | MCU 재시작 |

### 응답 코드

| 응답 | 코드 | 의미 |
|------|------|------|
| OK | 0x00 | 성공 |
| ERROR | 0x01 | 일반 오류 |
| INVALID_CMD | 0x02 | 잘못된 명령 |
| INVALID_PARAM | 0x03 | 잘못된 파라미터 |
| FLASH_ERROR | 0x04 | Flash 오류 |
| CHECKSUM_ERROR | 0x05 | 체크섬 오류 |
| BUSY | 0x06 | 처리 중 |

## 🔧 설정

### UART 설정 (STM32CubeMX)

```
Baud Rate: 115200
Data Bits: 8
Stop Bits: 1
Parity: None
Flow Control: None

DMA (선택):
- TX: DMA2 Stream 6
- RX: DMA2 Stream 5
```

### flash_uploader.c 수정

```c
// 사용 중인 UART 핸들로 변경
extern UART_HandleTypeDef huart2;  // ← 여기 수정
```

### flash_uploader_example.c 수정

```c
// SPI 및 GPIO 핀 변경
extern SPI_HandleTypeDef hspi1;  // ← SPI 핸들
// ...
w25qxx_init(&flash_dev, &hspi1, GPIOA, GPIO_PIN_4);  // ← CS 핀
```

## 📊 성능

| 항목 | 수치 |
|------|------|
| UART 속도 | 115200 bps |
| 이론 전송 속도 | ~11.5 KB/s |
| 실제 전송 속도 | ~8-10 KB/s |
| 폰트 1개 (20KB) | ~2-3초 |
| Flash 기록 속도 | ~50-100 KB/s (SPI 클럭 의존) |

## ⚠️ 주의사항

1. **Uploader 모드에서는 일반 동작 안 됨**
   - Uploader 모드는 전용 모드
   - 완료 후 MCU 리셋 필요

2. **UART 충돌 방지**
   - Uploader 모드에서는 UART를 다른 용도로 사용하지 말 것
   - 디버그 출력도 비활성화

3. **전원 차단 주의**
   - Flash 기록 중 전원이 꺼지면 데이터 손상 가능
   - 중요 데이터는 백업

4. **버퍼 크기**
   - uploader_buffer 크기는 최대 에셋 크기보다 커야 함
   - 기본 8KB → 큰 폰트는 증가 필요

## 🐛 디버깅

### 연결 안 됨

1. UART 핀 확인 (TX ↔ RX 교차 확인)
2. Baud Rate 일치 확인
3. MCU가 Uploader 모드인지 확인

### 업로드 실패

1. Flash 연결 확인 (SPI 오실로스코프)
2. 체크섬 오류 → 데이터 손상, 재전송
3. Flash 오류 → W25Qxx 초기화 실패

### 검증 실패

1. 바이너리 파일이 올바른지 확인
2. Flash 읽기 테스트
3. CRC32 계산 확인

## 📝 예제 시나리오

### 시나리오 1: 개발 중 폰트 추가

```
1. PC에서 폰트 바이너리 생성
   → python create_font_binary.py

2. MCU를 Uploader 모드로 리셋
   → BOOT 버튼 누르고 리셋

3. PC GUI에서 업로드
   → flash_uploader_gui.py 실행
   → 파일 선택 & 업로드

4. MCU 재시작 (일반 모드)
   → 리셋 버튼

5. 외부 Flash 폰트 사용
   → gfx_draw_string_external()
```

### 시나리오 2: 생산 현장

```
1. 펌웨어 빌드 (Uploader 모드 포함)
2. MCU Flash 프로그래밍 (펌웨어만)
3. 조립 완료 후 USB 연결
4. PC GUI로 폰트/이미지 일괄 업로드
5. 완료 → 포장
```

## 🔍 참고

- UART 통신: `flash_uploader.c`
- 프로토콜: `flash_uploader.h`
- PC 도구: `flash_uploader_gui.py`
- 전체 시스템: `FLASH_ASSET_README.md`
