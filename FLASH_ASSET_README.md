# 외부 Flash 폰트/이미지 시스템 사용 가이드

STM32G071KB의 제한된 Flash/RAM을 극복하기 위한 W25Qxx SPI Flash 기반 에셋 관리 시스템입니다.

## 📁 파일 구조

```
Core/
├── Inc/
│   ├── w25qxx.h              # W25Qxx SPI Flash 드라이버
│   ├── flash_asset.h         # Flash 에셋 관리 시스템
│   ├── flash_writer.h        # Flash 기록 도구 (개발용)
│   ├── gfx.h                 # 기본 GFX 라이브러리 (내부 폰트)
│   └── gfx_external.h        # 외부 Flash 폰트 지원
│
└── Src/
    ├── w25qxx.c
    ├── flash_asset.c
    ├── flash_writer.c
    ├── gfx.c
    └── flash_init_example.c  # 사용 예제

tools/
└── create_font_binary.py     # 폰트 바이너리 변환 도구 (PC용)
```

## 🚀 사용 방법

### 1단계: 하드웨어 연결

W25Qxx SPI Flash를 MCU에 연결:
```
W25Qxx    →    STM32G071KB
---------------------------------
VCC       →    3.3V
GND       →    GND
CS        →    PA4 (또는 다른 GPIO)
CLK       →    SPI1_SCK
MISO      →    SPI1_MISO
MOSI      →    SPI1_MOSI
```

### 2단계: 최초 1회 - 폰트 데이터를 외부 Flash에 기록

#### 방법 A: MCU 코드로 기록 (권장 - 개발 단계)

1. `EPD_Task.c` 또는 `main.c`에서 최초 1회만 실행:

```c
#include "flash_writer.h"

// 기존 폰트 (내부 Flash)
extern const tFont Font_roboto_36;
extern SPI_HandleTypeDef hspi1;

void setup_external_flash(void) {
    w25qxx_t flash;
    asset_manager_t asset_mgr;

    // 1. Flash 초기화
    w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4);

    // 2. Asset Manager 초기화
    asset_manager_init(&asset_mgr, &flash);

    // 3. Flash 파티션 초기화 (최초 1회만!)
    flash_writer_initialize_flash(&asset_mgr);

    // 4. 폰트 데이터 기록
    flash_writer_write_font(&asset_mgr, "roboto_36", &Font_roboto_36);

    // 5. 검증
    if (flash_writer_verify_all(&asset_mgr)) {
        // 성공! 이제 이 코드는 주석 처리하거나 삭제
    }

    asset_manager_deinit(&asset_mgr);
}
```

2. 빌드 & 실행 → Flash에 데이터 기록 완료
3. 위 코드를 주석 처리 또는 `#ifdef` 조건부로 비활성화

```c
#define FLASH_WRITE_INITIAL_DATA  // 최초 1회만 정의

#ifdef FLASH_WRITE_INITIAL_DATA
    setup_external_flash();
#endif
```

#### 방법 B: Python 도구로 바이너리 생성 (생산 단계)

1. `tools/create_font_binary.py` 실행
2. Font_roboto_36.c에서 데이터 추출
3. 바이너리 파일 생성 (`roboto_36.bin`, `flash_full.bin`)
4. Flash 프로그래머로 W25Qxx에 직접 기록

### 3단계: 외부 Flash 폰트 사용

매번 시스템 시작 시 또는 E-Paper 업데이트 시:

```c
#include "gfx_external.h"

void use_external_font(void) {
    static w25qxx_t flash;
    static asset_manager_t asset_mgr;
    static tFont_External ext_font;
    static uint8_t font_cache[512];  // 캐시 버퍼

    // 1. Flash 초기화
    w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4);

    // 2. Asset Manager 초기화
    asset_manager_init(&asset_mgr, &flash);

    // 3. 폰트 로드
    asset_load_font(&asset_mgr, "roboto_36", &ext_font,
                    font_cache, sizeof(font_cache));

    // 4. 외부 폰트로 텍스트 그리기
    gfx_clear(COLOR_WHITE);

    // 일반 문자열
    gfx_draw_string_external(50, 10, "0123", &ext_font,
                            COLOR_BLACK, GFX_ROTATE_90);

    // 텍스트 박스 (정렬 지원)
    gfx_draw_textbox_external(50, 8, 80, 100, "456", &ext_font,
                              COLOR_BLACK, GFX_ROTATE_90, GFX_ALIGN_CENTER);

    // 5. E-Paper 업데이트
    SSD1680_UpdateDisplay();

    // 6. 정리
    asset_unload_font(&ext_font);
    asset_manager_deinit(&asset_mgr);
}
```

## 📊 메모리 사용량

### 내부 Flash 폰트 (기존 방식)
```
Font_roboto_36 ('0123456789-', 11문자, 36pt)
= 약 15-20KB 내부 Flash 사용
```

### 외부 Flash 폰트 (새로운 방식)
```
폰트 데이터: 외부 Flash (W25Q32 = 4MB)
캐시 버퍼: 512 bytes RAM (문자 1개 로드 시)
코드 크기: 약 3-4KB 내부 Flash (드라이버 + 관리 코드)
```

**절약 효과:**
- 내부 Flash: 15-20KB → 3-4KB (약 80% 절약)
- RAM: 추가 512 bytes만 필요
- 외부 Flash에 수십 개의 폰트/이미지 저장 가능

## 🔧 파티션 레이아웃 (W25Q32 = 4MB)

```
0x000000 - 0x0FFFFF : 폰트 영역 (1MB)
  └─ 0x000000        : Font Asset Table
  └─ 0x001000~       : 폰트 데이터 (roboto_36, ...)

0x100000 - 0x2FFFFF : 이미지 영역 (2MB)
  └─ 0x100000        : Image Asset Table
  └─ 0x101000~       : 이미지 데이터 (logo, icons, ...)

0x300000 - 0x3FFFFF : 설정 영역 (1MB)
  └─ 사용자 설정, 보정 데이터 등
```

## 📋 API 비교

### 내부 Flash 폰트 (기존)
```c
#include "gfx.h"
extern const tFont Font_roboto_36;

gfx_draw_string(x, y, "0123", &Font_roboto_36, COLOR_BLACK, GFX_ROTATE_90);
```

### 외부 Flash 폰트 (신규)
```c
#include "gfx_external.h"

tFont_External ext_font;
uint8_t cache[512];

asset_load_font(&mgr, "roboto_36", &ext_font, cache, sizeof(cache));
gfx_draw_string_external(x, y, "0123", &ext_font, COLOR_BLACK, GFX_ROTATE_90);
asset_unload_font(&ext_font);
```

## ⚠️ 주의사항

1. **최초 Flash 기록은 1회만 실행**
   - `flash_writer_initialize_flash()` 호출 시 기존 데이터 삭제됨
   - 기록 완료 후 해당 코드는 비활성화할 것

2. **캐시 버퍼 크기**
   - 폰트 1문자의 최대 크기보다 커야 함
   - Roboto 36pt: 약 180 bytes/문자 → 512 bytes 버퍼 권장

3. **SPI 속도**
   - 읽기 성능: 약 1-2MB/s (SPI 클럭에 따름)
   - 문자 1개 로드: 약 0.1-0.5ms

4. **전원 차단 보호**
   - Flash 기록 중 전원이 꺼지면 데이터 손상 가능
   - 중요 데이터는 CRC32 검증 수행

## 🧪 테스트 방법

### 1. Flash 칩 감지 확인
```c
w25qxx_t flash;
w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4);

uint32_t jedec_id = w25qxx_read_jedec_id(&flash);
// 0xEF4016 = W25Q32
// 0xEF4017 = W25Q64
```

### 2. 폰트 로드 테스트
```c
asset_manager_t mgr;
asset_manager_init(&mgr, &flash);

// 폰트 테이블 확인
if (mgr.font_table->count > 0) {
    // 첫 번째 폰트 이름 출력
    char *name = mgr.font_table->assets[0].name;
}
```

### 3. 데이터 무결성 확인
```c
if (flash_writer_verify_all(&mgr)) {
    // 모든 에셋 검증 성공
}
```

## 📝 예제 코드

자세한 사용 예제는 다음 파일 참조:
- `Core/Src/flash_init_example.c` - 초기화 및 사용 예제
- `EPD_Task.c` - 실제 적용 예제

## 🔍 디버깅

### Flash 읽기/쓰기 실패 시
1. SPI 연결 확인 (오실로스코프)
2. CS 핀 확인 (LOW = 선택됨)
3. JEDEC ID 읽기 테스트
4. 전원 전압 확인 (3.3V ±10%)

### 폰트 로드 실패 시
1. Asset Table 확인 (`mgr.font_table->count`)
2. 폰트 이름 확인 (대소문자 구분)
3. CRC32 검증 수행
4. 캐시 버퍼 크기 확인

## 📚 참고 문서

- W25Q32 Datasheet
- STM32 HAL SPI Reference
- flash_asset.h - API 문서
