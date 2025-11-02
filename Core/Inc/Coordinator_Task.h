#ifndef INC_COORDINATOR_TASK_H_
#define INC_COORDINATOR_TASK_H_

#include "main.h"


// ==== 메시지/명령 구조 ====
typedef struct {
    int32_t pa_x10;     // 센서 값 (0.1 Pa 단위 예시)
    uint32_t ts_ms;     // 타임스탬프(옵션)
    bool force_update;  // ← 추가
} pressure_msg_t;

typedef enum {
    EPD_CMD_UPDATE_VALUE,
    EPD_CMD_SHOW_ICON,
    EPD_CMD_FULL_REFRESH
} epd_cmd_type_t;

typedef struct {
    epd_cmd_type_t type;

	int32_t pa_x10;     // 값 갱신
	uint8_t icon_id;    // 아이콘 변경
	//bool force_update;  // ← 추가
} epd_cmd_t;

extern osMessageQueueId_t qSensorToCoordHandle;  // depth=1 (mailbox)
extern osMessageQueueId_t qCoordToEpdHandle;     // depth=N (명령 큐)

static inline osStatus_t Mailbox_PutLatest(osMessageQueueId_t q,
                                           const void* item,
                                           uint32_t item_size)
{
    osStatus_t status = osMessageQueuePut(q, item, 0, 0);

    if (status == osErrorResource)  // 큐가 가득 찬 경우
    {
        uint8_t dump_buffer[64];  // 최대 메시지 크기에 맞게 조정

        // 오래된 메시지 1개 제거
        (void)osMessageQueueGet(q, dump_buffer, NULL, 0);

        // 새 메시지 재시도
        status = osMessageQueuePut(q, item, 0, 0);
    }

    return status;
}
#endif /* INC_COORDINATOR_TASK_H_ */
