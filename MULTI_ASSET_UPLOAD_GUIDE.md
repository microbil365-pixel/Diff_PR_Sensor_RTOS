# 다중 에셋 업로드 시스템 사용 가이드

C 폰트 파일을 선택하면 자동으로 바이너리 변환 후 한 번에 업로드!

## 🎯 전체 흐름

```
1. C 폰트 파일 준비
   Font_roboto_36.c
   Font_gulim_24.c
   Font_arial_18.c

2. 패키징 (Python)
   → asset_packager.py 실행
   → 자동 바이너리 변환
   → partition_map.json 생성

3. 업로드 (GUI)
   → flash_uploader_gui_v2.py 실행
   → 패키지 폴더 선택
   → 체크박스로 선택
   → "선택 항목 업로드" 클릭

4. 완료!
   → 모든 폰트가 외부 Flash에 저장됨
```

## 📦 1단계: 폰트 패키징

### 명령줄에서 실행

```bash
cd tools

# 여러 폰트 파일을 한 번에 변환
python asset_packager.py Font_roboto_36.c Font_gulim_24.c Font_arial_18.c

# 또는 와일드카드 사용
python asset_packager.py ../Core/Src/Font_*.c

# 출력 디렉토리 지정
python asset_packager.py Font_*.c output_flash_package
```

### 출력 결과

```
flash_package/
├── roboto_36.bin        # 변환된 폰트 바이너리
├── gulim_24.bin
├── arial_18.bin
└── partition_map.json   # 파티션 정보
```

### partition_map.json 예제

```json
{
  "fonts": [
    {
      "name": "roboto_36",
      "file": "roboto_36.bin",
      "type": 1,
      "size": 18432,
      "checksum": "0xABCD1234",
      "source": "Font_roboto_36.c",
      "char_count": 11
    },
    {
      "name": "gulim_24",
      "file": "gulim_24.bin",
      "type": 1,
      "size": 12288,
      "checksum": "0x5678ABCD",
      "source": "Font_gulim_24.c",
      "char_count": 95
    }
  ],
  "images": []
}
```

## 🖥️ 2단계: GUI로 업로드

### GUI 실행

```bash
cd tools
python flash_uploader_gui_v2.py
```

### 사용 방법

**1. MCU 연결**
- MCU를 Uploader 모드로 리셋 (BOOT 버튼 누르고 리셋)
- 포트 선택 (예: COM3)
- "연결" 클릭

**2. 패키지 로드**
- "찾아보기" → `flash_package` 폴더 선택
- "패키지 로드" 클릭
- 에셋 목록에 폰트들이 표시됨

**3. 선택 & 업로드**
- 체크박스로 업로드할 폰트 선택 (또는 전체 선택)
- "선택 항목 업로드" 클릭
- 진행률 표시
- 완료 후 자동 검증

**4. 검증**
- "전체 검증" 클릭 → 모든 폰트 CRC 확인

## 🔧 3단계: MCU에서 사용

```c
#include "gfx_external.h"

void use_multiple_fonts(void) {
    static w25qxx_t flash;
    static asset_manager_t mgr;
    static tFont_External font1, font2;
    static uint8_t cache1[512], cache2[512];

    // 초기화
    w25qxx_init(&flash, &hspi1, GPIOA, GPIO_PIN_4);
    asset_manager_init(&mgr, &flash);

    // 폰트 1 로드 (roboto_36)
    asset_load_font(&mgr, "roboto_36", &font1, cache1, sizeof(cache1));

    // 폰트 2 로드 (gulim_24)
    asset_load_font(&mgr, "gulim_24", &font2, cache2, sizeof(cache2));

    // 사용
    gfx_draw_string_external(10, 10, "0123", &font1, ...);  // Roboto
    gfx_draw_string_external(10, 50, "한글", &font2, ...);   // Gulim

    // 정리
    asset_unload_font(&font1);
    asset_unload_font(&font2);
    asset_manager_deinit(&mgr);
}
```

## 📊 GUI 기능

| 기능 | 설명 |
|------|------|
| **패키지 로드** | partition_map.json 읽어서 에셋 목록 표시 |
| **선택 업로드** | 체크박스로 선택한 항목만 업로드 |
| **전체 검증** | 모든 에셋 CRC32 검증 |
| **파티션 지우기** | 폰트/이미지 파티션 초기화 |
| **진행률 표시** | 업로드 진행 상황 실시간 표시 |
| **상태 표시** | 각 에셋의 업로드 성공/실패 표시 |

## 🎨 예제 시나리오

### 시나리오 1: 새 프로젝트 시작

```bash
# 1. 폰트 파일 준비
cd Core/Src
ls Font_*.c
# Font_roboto_36.c
# Font_gulim_24.c

# 2. 패키징
cd ../../tools
python asset_packager.py ../Core/Src/Font_*.c

# 3. GUI 업로드
python flash_uploader_gui_v2.py
```

### 시나리오 2: 폰트 추가

```bash
# 새로운 폰트 Font_arial_18.c 추가됨

# 1. 기존 폰트와 함께 다시 패키징
python asset_packager.py Font_roboto_36.c Font_gulim_24.c Font_arial_18.c

# 2. GUI에서 새 폰트만 선택해서 업로드
#    (기존 폰트는 체크 해제)
```

### 시나리오 3: 생산 환경

```bash
# 1. 개발 PC에서 패키지 생성
python asset_packager.py Font_*.c production_package

# 2. production_package/ 폴더를 USB로 생산 PC에 복사

# 3. 생산 PC에서 GUI 실행
python flash_uploader_gui_v2.py

# 4. production_package 선택 & 업로드
```

## ⚙️ 고급 설정

### 사용자 정의 패키징

```python
# custom_packager.py

from asset_packager import AssetPackager

packager = AssetPackager()

# C 파일 추가
packager.add_font_from_c_file('Font_custom.c', 'my_font')

# 바이너리 직접 추가
packager.add_binary_file('logo.bin', AssetPackager.ASSET_TYPE_IMAGE, 'logo')

# 패키지 생성
packager.create_package('custom_output')
```

### partition_map.json 수동 편집

```json
{
  "fonts": [
    {
      "name": "roboto_36",
      "file": "roboto_36.bin",
      "type": 1,
      "size": 18432,
      "checksum": "0xABCD1234",
      "description": "Roboto 36pt, 숫자 전용"
    }
  ]
}
```

## 🐛 문제 해결

### C 파일 파싱 실패

```
오류: tFont 변수를 찾을 수 없습니다
```

**원인:** C 파일 형식이 다름

**해결:**
1. Font_roboto_36.c 파일 열기
2. `const tFont Font_XXX = {...}` 형식 확인
3. 형식이 다르면 수동으로 바이너리 생성

### 업로드 실패

```
✗ roboto_36 업로드 실패
```

**원인:** Flash 공간 부족 또는 통신 오류

**해결:**
1. Flash 정보에서 여유 공간 확인
2. 파티션 지우기
3. UART 연결 확인

### 검증 실패

```
✗ roboto_36 검증 실패
```

**원인:** CRC 불일치

**해결:**
1. 재업로드
2. 바이너리 파일 재생성
3. Flash 읽기 테스트

## 📝 체크리스트

### 개발 단계

- [ ] Font_*.c 파일 준비
- [ ] `asset_packager.py` 실행
- [ ] `flash_package/` 폴더 확인
- [ ] `partition_map.json` 확인
- [ ] MCU를 Uploader 모드로 전환
- [ ] GUI로 업로드
- [ ] 검증 수행
- [ ] MCU 리셋 (일반 모드)
- [ ] 외부 폰트 사용 테스트

### 생산 단계

- [ ] 최종 폰트 패키지 생성
- [ ] USB로 생산 PC에 복사
- [ ] 펌웨어 프로그래밍
- [ ] 조립 완료
- [ ] USB 연결
- [ ] GUI로 일괄 업로드
- [ ] 검증 수행
- [ ] 동작 테스트

## 🔍 참고 파일

| 파일 | 역할 |
|------|------|
| `font_parser.py` | C 파일 파싱 |
| `asset_packager.py` | 다중 에셋 패키징 |
| `flash_uploader_gui_v2.py` | 개선된 업로더 GUI |
| `partition_map.json` | 파티션 정보 (자동 생성) |

## 💡 팁

1. **와일드카드 사용**
   ```bash
   python asset_packager.py Font_*.c
   ```

2. **출력 폴더 이름 지정**
   ```bash
   python asset_packager.py Font_*.c my_package
   ```

3. **GUI에서 일부만 업로드**
   - 체크박스로 필요한 것만 선택

4. **partition_map.json 백업**
   - 버전 관리 (Git)에 포함

5. **에셋 이름 규칙**
   - `Font_` 접두사 자동 제거
   - `Font_roboto_36.c` → `roboto_36`
