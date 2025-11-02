/*
 * EPD_Rask.c
 *
 *  Created on: Oct 13, 2025
 *      Author: Ryan.Hong
 */

#include <Coordinator_Task.h>
#include <ssd1680_driver.h>
#include "main.h"
#include "cmsis_os.h"
#include "UI.h"
#include "gfx_textbox.h"
#include "Adc_Task.h"


/* ============================================================================
 * example_usage.c
 * SSD1680 드라이버 및 GFX 라이브러리 사용 예제
 * ============================================================================ */

extern osMessageQueueId_t qCoordToEpdHandle; // Coordinator → EPD 명령용

// 외부 폰트 선언 예시 (실제 폰트 파일에서 정의됨)
// extern const tFont myFont16;
// extern const tImage myLogo;

/* ============================================================================
 * 초기화 예제
 * ============================================================================ */
void Example_Init(SPI_HandleTypeDef *hspi)
{
    // SSD1680 드라이버 초기화 (회전 모드 설정)
    SSD1680_Init(hspi, SSD1680_ROTATE_90);  // 세로 모드 (122x250)

    // GFX 라이브러리 초기화
    gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());

    // 화면 클리어 (흰색)
    gfx_clear(COLOR_WHITE);
}


void Example_RotatedImage(const tImage *logo)
{
    gfx_clear(COLOR_WHITE);

    // 0도
    gfx_draw_image(8, 8, logo, COLOR_BLACK, GFX_ROTATE_0);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    osDelay(1500);
    // 90도
    gfx_draw_image(122-8, 10, logo, COLOR_BLACK, GFX_ROTATE_90);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    osDelay(1500);
    // 180도
    gfx_draw_image(122-8, 250-8, logo, COLOR_BLACK, GFX_ROTATE_180);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    osDelay(1500);
    // 270도
    gfx_draw_image(8, 250-8, logo, COLOR_BLACK, GFX_ROTATE_270);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    osDelay(1500);
}



/* ============================================================================
 * 간단한 텍스트 테스트
 * ============================================================================ */
void Test_SimpleText(const tFont *font)
{
    gfx_clear(COLOR_WHITE);

    // 테두리 (확인용)
    gfx_draw_rect(50, 10, 200, 50, COLOR_BLACK);

    // 텍스트
    gfx_draw_string(50, 10, "0123", font, COLOR_BLACK, GFX_ROTATE_90);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

// digit_num: 0 = 정수, 1 = 소수1자리, 2 = 소수2자리
// 공백(blank)이 될 상황은 없게 만들고, 항상 최소 "0" 혹은 "0.x" 형태를 보장.
const char* gfx_Counter(int32_t val, uint32_t digit_num)
{
    static char buf[32];               // 스레드 안전 X
    char *p = buf;
    const char *end = buf + sizeof(buf) - 1;

    if (digit_num > 2) digit_num = 2;  // 요청 범위에 맞춰 제한

    // 부호/절대값 처리 (INT32_MIN 안전 처리 위해 64비트 내부 사용)
    int neg = (val < 0);
    int64_t vv = neg ? -(int64_t)val : (int64_t)val;

    // 스케일 = 10^digit_num
    int32_t scale = (digit_num == 0) ? 1 : (digit_num == 1 ? 10 : 100);

    // 정수부/소수부
    int32_t ip = (int32_t)(vv / scale);          // 항상 양수
    int32_t fp = (int32_t)(vv % scale);          // 0 ~ 99

    // 부호 출력
    if (neg && p < end) *p++ = '-';

    // 정수부 출력: ip가 0이어도 반드시 '0'을 찍어서 ".00" 방지
    // (여기서만 %d 사용)
    {
        // ip == 0 → '0'
        if (ip == 0) {
            if (p < end) *p++ = '0';
        } else {
            // 간단한 역방향 버퍼로 수동 출력 (printf 최소화)
            char tmp[12];
            int ti = 0;
            while (ip > 0 && ti < (int)sizeof(tmp)) {
                tmp[ti++] = (char)('0' + (ip % 10));
                ip /= 10;
            }
            while (ti-- > 0 && p < end) *p++ = tmp[ti];
        }
    }

    // 소수부 출력
    if (digit_num == 1) {
        if (p < end) *p++ = '.';
        // 1자리: 0~9 그대로
        if (p < end) *p++ = (char)('0' + fp);         // fp == 0~9 보장됨
    } else if (digit_num == 2) {
        if (p < end) *p++ = '.';
        // 2자리: 0-패딩 수동
        if (p < end) *p++ = (char)('0' + (fp / 10));  // 십의 자리(0~9)
        if (p < end) *p++ = (char)('0' + (fp % 10));  // 일의 자리(0~9)
    }

    *p = '\0';

    // 혹시라도 비어 있으면(이론상 없지만) 공백 1칸으로 대체
    if (buf[0] == '\0') { buf[0] = ' '; buf[1] = '\0'; }

    return buf;
}


extern const tFont Icon_Battery  ;
extern const tFont Font_Unit_24 ;

#define BAT_ICON_SX 	(250-(48+4+4))
#define BAT_ICON_SY 	0

#define PR_VAL_SX 	(250-(40*6))
#define PR_VAL_SY 	38

#define UNIT_SX 	(250-(60+14+17+12))
#define UNIT_SY 	(122-32)



void EPD_Task(void *argument)
{
	(void)argument;
	const tFont *icon = &Icon_Battery ;
	const char *msg ;
	int32_t pressure_x10 = 0 ;
	static textbox_t pressure_box[2];
	// ========== 초기화 ==========
	SSD1680_Init(&hspi1, SSD1680_ROTATE_270);
	gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());


	gfx_clear(COLOR_WHITE);
	SSD1680_FlushFrameBuffer();
	SSD1680_Update(SSD1680_UPDATE_FULL);
	SSD1680_SyncBaseMap();

	msg = "0" ;
	gfx_draw_string( BAT_ICON_SX, BAT_ICON_SY, msg, icon, COLOR_BLACK, GFX_ROTATE_0);
	gfx_draw_string( UNIT_SX, UNIT_SY, "mmH2O", &Font_Unit_24, COLOR_BLACK, GFX_ROTATE_0);
	// 텍스트 박스 초기화 (한 번만)
	textbox_init(&pressure_box[0], 8, 38, &Font_Dseg_48, 999999, 1);
	pressure_box[0].align = ALIGN_RIGHT;
	textbox_update_decimal(&pressure_box[0], pressure_x10, 1, false);


	//extern PR_Sensor_Data_t sensor_data;
	// ========== 메인 루프 ==========
	// 카운터 표시
	for (;;)
	{
		epd_cmd_t cmd;

        // EPD 명령 수신 (별도 큐)
        if (osMessageQueueGet(qCoordToEpdHandle, &cmd, NULL, 0) == osOK)
        {
            SSD1680_Reset_RTOS(1);

            switch (cmd.type)
            {
                case EPD_CMD_UPDATE_VALUE:
                    pressure_x10 = cmd.pa_x10;
                    textbox_update_decimal(&pressure_box[0], pressure_x10, 1, false);
                    SSD1680_FlushFrameBuffer();
                    SSD1680_Update(SSD1680_UPDATE_PARTIAL);
                    break;

                case EPD_CMD_SHOW_ICON:
                    switch(cmd.icon_id) {
                        case 0x00: msg = "0"; break;
                        case 0x01: msg = "1"; break;
                        case 0x02: msg = "2"; break;
                        case 0x03: msg = "3"; break;
                        case 0x04: msg = "4"; break;
                        default:   msg = "0"; break;
                    }
                    gfx_draw_string(BAT_ICON_SX, BAT_ICON_SY, msg, icon, COLOR_BLACK, GFX_ROTATE_0);
                    SSD1680_FlushFrameBuffer();
                    SSD1680_Update(SSD1680_UPDATE_PARTIAL);
                    break;

                case EPD_CMD_FULL_REFRESH:
                    SSD1680_FlushFrameBuffer();
                    SSD1680_Update(SSD1680_UPDATE_FULL);
                    break;
            }

            SSD1680_Sleep();
        }
		osDelay(10);

	}
}

/* ============================================================================
 * 텍스트 박스 회전 예제
 * ============================================================================ */
//void Example_RotatedTextBox(const tFont *font)
//{
//    gfx_clear(COLOR_WHITE);
//
//    const char *text = "0123";
//
////    // 90도 회전 텍스트 박스 - 왼쪽 정렬
////    gfx_draw_textbox(50, 8, 80, 100, text, font, COLOR_BLACK, GFX_ROTATE_90, GFX_ALIGN_LEFT);
////    SSD1680_FlushFrameBuffer();
////       SSD1680_Update(SSD1680_UPDATE_FULL);
////       osDelay(1000);
////    // 90도 회전 텍스트 박스 - 중앙 정렬
////    gfx_draw_textbox(50, 8, 80, 100, "456", font, COLOR_BLACK, GFX_ROTATE_90, GFX_ALIGN_CENTER);
////    SSD1680_FlushFrameBuffer();
////       SSD1680_Update(SSD1680_UPDATE_FULL);
////       osDelay(1000);
//    // 90도 회전 텍스트 박스 - 오른쪽 정렬
//    gfx_draw_textbox(50, 8, 80, 100, "789", font, COLOR_BLACK, GFX_ROTATE_90, GFX_ALIGN_RIGHT);
//
//    SSD1680_FlushFrameBuffer();
//    SSD1680_Update(SSD1680_UPDATE_FULL);
//    osDelay(1000);
//    //SSD1680_Sleep();
//}

///* ============================================================================
// * 카운터 예제 (텍스트 박스 사용)
// * ============================================================================ */
//void Example_YourRequirement(const tFont *font )
//{
//    static uint32_t counter = 0;
//
//    // 설정값
//    const uint32_t MAX_VALUE = 9999;
//    const int16_t TEXT_X = 10;
//    const int16_t TEXT_Y = 10;
//
//    // 텍스트 박스 초기화 (자릿수와 폰트 크기 자동 계산)
//    textbox_t box;
//    textbox_init(&box, TEXT_X, TEXT_Y, font, MAX_VALUE, 2);
//    box.align = ALIGN_RIGHT;
//
////    // 10번 반복
// //   for (int i = 0; i < 10; i++)
// //   {
//        counter++;
//        if (counter > MAX_VALUE)
//        	counter = 0;
//
//        // 텍스트 박스 영역에 숫자 그리기 (갱신은 안함)
//        textbox_update_number(&box, counter, false);
////    }
//
//    // 한번에 부분 갱신
//    SSD1680_FlushFrameBuffer();
//    SSD1680_Update(SSD1680_UPDATE_PARTIAL);
//    SSD1680_Sleep();
//}



#if 0
/* ============================================================================
 * 기본 그리기 예제
 * ============================================================================ */
void Example_BasicDrawing(void)
{
    // 화면 클리어
    gfx_clear(COLOR_WHITE);

    // 픽셀 그리기
    gfx_draw_pixel(10, 10, COLOR_BLACK);

    // 선 그리기
    gfx_draw_line(20, 20, 100, 100, COLOR_BLACK);

    // 사각형 테두리
    gfx_draw_rect(10, 120, 100, 60, COLOR_BLACK);

    // 사각형 채우기
    gfx_fill_rect(15, 125, 90, 50, COLOR_BLACK);

    // 프레임버퍼를 디스플레이로 전송 (DMA)
    SSD1680_FlushFrameBuffer();

    // 화면 갱신 (전체 갱신)
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 텍스트 출력 예제 (회전 없음)
 * ============================================================================ */
void Example_Text(const tFont *font)
{
    gfx_clear(COLOR_WHITE);

    // 회전 없이 텍스트 출력
    gfx_draw_string(10, 10, "Hello World!", font, COLOR_BLACK, GFX_ROTATE_0);
    gfx_draw_string(10, 30, "E-Paper Display", font, COLOR_BLACK, GFX_ROTATE_0);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 텍스트 회전 예제
 * ============================================================================ */
void Example_RotatedText(const tFont *font)
{
    gfx_clear(COLOR_WHITE);

    // 0도 (기본)
    gfx_draw_string(10, 10, "0 deg", font, COLOR_BLACK, GFX_ROTATE_0);

    // 90도 반시계방향
    gfx_draw_string(50, 10, "90 deg", font, COLOR_BLACK, GFX_ROTATE_90);

    // 180도
    gfx_draw_string(110, 100, "180 deg", font, COLOR_BLACK, GFX_ROTATE_180);

    // 270도 반시계방향
    gfx_draw_string(50, 200, "270 deg", font, COLOR_BLACK, GFX_ROTATE_270);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 텍스트 박스 예제 (단어 단위 줄바꿈)
 * ============================================================================ */
void Example_TextBox(const tFont *font)
{
    gfx_clear(COLOR_WHITE);

    const char *longText = "This is a long text that will be wrapped automatically within the text box boundaries word by word";

    // 회전 0도 텍스트 박스
    gfx_draw_rect(5, 5, 110, 100, COLOR_BLACK);
    gfx_draw_textbox(10, 10, 100, 90, longText, font, COLOR_BLACK, GFX_ROTATE_0);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 텍스트 박스 회전 예제
 * ============================================================================ */
void Example_RotatedTextBox(const tFont *font)
{
    gfx_clear(COLOR_WHITE);

    const char *text = "Rotated text box example with word wrapping";

    // 90도 회전 텍스트 박스
    gfx_draw_textbox(50, 10, 80, 200, text, font, COLOR_BLACK, GFX_ROTATE_90);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 이미지 출력 예제 (회전 없음)
 * ============================================================================ */
void Example_Image(const tImage *logo)
{
    gfx_clear(COLOR_WHITE);

    // 이미지 그리기 (회전 없음)
    gfx_draw_image(10, 10, logo, COLOR_BLACK, GFX_ROTATE_0);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 이미지 회전 예제
 * ============================================================================ */
void Example_RotatedImage(const tImage *logo)
{
    gfx_clear(COLOR_WHITE);

    // 0도
    gfx_draw_image(10, 10, logo, COLOR_BLACK, GFX_ROTATE_0);

    // 90도
    gfx_draw_image(80, 10, logo, COLOR_BLACK, GFX_ROTATE_90);

    // 180도
    gfx_draw_image(10, 150, logo, COLOR_BLACK, GFX_ROTATE_180);

    // 270도
    gfx_draw_image(80, 150, logo, COLOR_BLACK, GFX_ROTATE_270);

    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 화면 회전 예제
 * ============================================================================ */
void Example_ScreenRotation(const tFont *font)
{
    // 세로 모드 (0도)
    SSD1680_SetRotation(SSD1680_ROTATE_0);
    gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 10, "Portrait", font, COLOR_BLACK, GFX_ROTATE_0);
    gfx_draw_rect(0, 0, SSD1680_GetWidth()-1, SSD1680_GetHeight()-1, COLOR_BLACK);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    HAL_Delay(2000);

    // 가로 모드 (90도)
    SSD1680_SetRotation(SSD1680_ROTATE_90);
    gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 10, "Landscape 90", font, COLOR_BLACK, GFX_ROTATE_0);
    gfx_draw_rect(0, 0, SSD1680_GetWidth()-1, SSD1680_GetHeight()-1, COLOR_BLACK);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    HAL_Delay(2000);

    // 역 세로 모드 (180도)
    SSD1680_SetRotation(SSD1680_ROTATE_180);
    gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 10, "Portrait 180", font, COLOR_BLACK, GFX_ROTATE_0);
    gfx_draw_rect(0, 0, SSD1680_GetWidth()-1, SSD1680_GetHeight()-1, COLOR_BLACK);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
    HAL_Delay(2000);

    // 역 가로 모드 (270도)
    SSD1680_SetRotation(SSD1680_ROTATE_270);
    gfx_init(SSD1680_GetWidth(), SSD1680_GetHeight());
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 10, "Landscape 270", font, COLOR_BLACK, GFX_ROTATE_0);
    gfx_draw_rect(0, 0, SSD1680_GetWidth()-1, SSD1680_GetHeight()-1, COLOR_BLACK);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 부분 갱신 예제 (빠른 업데이트)
 * ============================================================================ */
void Example_PartialUpdate(const tFont *font)
{
    static uint32_t counter = 0 ;
	// 첫 번째 전체 갱신
    gfx_clear(COLOR_WHITE);
//    gfx_draw_string(10, 10, "Counter:", font, COLOR_BLACK, GFX_ROTATE_0);
//    SSD1680_FlushFrameBuffer();
//    SSD1680_Update(SSD1680_UPDATE_FULL);

    // 부분 갱신으로 카운터 표시
    char buffer[16];
    for (int i = 0; i < 10; i++) {
        // 숫자 영역만 지우고 다시 그리기
        gfx_fill_rect(8, 8, 40, 20, COLOR_WHITE);

        snprintf(buffer, sizeof(buffer), "%d", i);
        gfx_draw_string(8, 8, buffer, font, COLOR_BLACK, GFX_ROTATE_0);

        SSD1680_FlushFrameBuffer();



    }
    SSD1680_Update(SSD1680_UPDATE_PARTIAL);  // 부분 갱신 (빠름)
}

/* ============================================================================
 * 슬립/웨이크업 예제
 * ============================================================================ */
void Example_SleepWakeup(const tFont *font)
{
    // 화면에 메시지 표시
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 100, "Going to sleep...", font, COLOR_BLACK, GFX_ROTATE_0);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);

    HAL_Delay(2000);

    // 슬립 모드 진입
    SSD1680_Sleep();

    // 슬립 상태 유지
    HAL_Delay(5000);

    // 웨이크업
    SSD1680_WakeUp();

    // 화면 복구
    gfx_clear(COLOR_WHITE);
    gfx_draw_string(10, 100, "Woke up!", font, COLOR_BLACK, GFX_ROTATE_0);
    SSD1680_FlushFrameBuffer();
    SSD1680_Update(SSD1680_UPDATE_FULL);
}

/* ============================================================================
 * 메인 예제 함수
 * ============================================================================ */
void Run_Examples(SPI_HandleTypeDef *hspi, const tFont *font, const tImage *logo)
{
    // 초기화
    Example_Init(hspi);

    // 기본 그리기
    Example_BasicDrawing();
    HAL_Delay(3000);

    // 텍스트 출력
    if (font) {
        Example_Text(font);
        HAL_Delay(3000);

        Example_RotatedText(font);
        HAL_Delay(3000);

        Example_TextBox(font);
        HAL_Delay(3000);

        Example_RotatedTextBox(font);
        HAL_Delay(3000);

        Example_ScreenRotation(font);

        Example_PartialUpdate(font);

        Example_SleepWakeup(font);
    }

    // 이미지 출력
    if (logo) {
        Example_Image(logo);
        HAL_Delay(3000);

        Example_RotatedImage(logo);
        HAL_Delay(3000);
    }
}
#endif
