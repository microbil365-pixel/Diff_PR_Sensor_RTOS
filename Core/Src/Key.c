/*
 * Key.c
 *
 *  Created on: Oct 25, 2025
 *      Author: Ryan.Hong
 */

#include "main.h"
#include "key.h"




void SW_3( SW_t *sw3 )
{
	if( SW3_Read() == 0)
	{

		sw3->chat_time++ ;

		if( sw3->chat_time >= (KEY3_LONG_KEY_TIME/SENSOR_TASK_TIME_BASE) )
		{
			sw3->chat_time = (KEY3_LONG_KEY_TIME/SENSOR_TASK_TIME_BASE) ;
			if( sw3->LONG_ON == false )
			{
				sw3->LONG_ON = true ;
				sw3->PRESSED_EVENT = 0 ;
				sw3->LONG_EVENT = true ;
			}
		}
		else if( sw3->chat_time >= (KEY3_SHORT_KEY_TIME/SENSOR_TASK_TIME_BASE) )
		{

			sw3->CUR_STATE = 1 ;
		}
		else ;
	}
	else
	{
		sw3->chat_time = 0 ;
		sw3->CUR_STATE = 0 ;
	}

	if( sw3->PRV_STATE != sw3->CUR_STATE )
	{
		if( sw3->CUR_STATE == 1 )
		{
			sw3->PRESSED_EVENT = 1 ;
		}
		else
		{
			if( sw3->LONG_ON == true )
			{
				sw3->LONG_ON = false ;
				sw3->UNPRESSED_EVENT = 0 ;
			}
			else
			{
				sw3->UNPRESSED_EVENT = 1 ;
			}
		}
		sw3->PRV_STATE =  sw3->CUR_STATE ;
	}
}
