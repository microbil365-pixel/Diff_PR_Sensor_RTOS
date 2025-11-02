/*
 * led_task.c
 *
 *  Created on: Oct 9, 2025
 *      Author: Ryan.Hong
 */
#include "main.h"
#include "cmsis_os.h"

static inline void LED_ON(void){ HAL_GPIO_WritePin( LED_GPIO_Port, LED_Pin, GPIO_PIN_SET); }
static inline void LED_OFF(void){ HAL_GPIO_WritePin( LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET); }


void LED_Task(void *argument)
{

	for(;;)
	{
		LED_ON();
		osDelay(500);
		LED_OFF();
		osDelay(500);
	}
}
