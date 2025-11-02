#pragma once
#include <stdint.h>

typedef struct
{
	union
	{
		uint32_t Val ;
		struct
		{
			uint32_t CUR_STATE ;
			uint32_t PRV_STATE ;
			uint32_t LONG_ON ;
			uint32_t LONG_EVENT ;
			uint32_t CHANGE_EVENT ;
			uint32_t PRESSED_EVENT ;
			uint32_t UNPRESSED_EVENT ;
		};
	};
	int32_t chat_time ;

}SW_t;

//typedef struct {
//
//	union
//	{
//		uint32_t Val ;
//		struct
//		{
//			uint32_t PA_M30_P30 	:1;
//			uint32_t PA_M50_P50 	:1;
//			uint32_t PA_M0_P50 		:1;
//			uint32_t PA_M0_P100 	:1;
//			uint32_t PA_M0_P250  	:1;
//			uint32_t PA_M0_P500 	:1;
//			uint32_t unused			:26;
//		};
//	}RANGE;
//	uint32_t DIP_SW_ERR_ON;
//	uint32_t CHANGE_EVENT;
//
//}DIP_t;

//extern DIP_t Dip ;


//extern SW_t SW_UNIT_SEL ;
//extern SW_t SW_CAL ;
//extern SW_t SW_DIP[6] ;


#define SENSOR_TASK_TIME_BASE 	5
#define KEY3_LONG_KEY_TIME  	2000
#define KEY3_SHORT_KEY_TIME  	10

static inline uint8_t Sw_Read(GPIO_TypeDef *port, uint16_t pin)
{
    return (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_RESET) ? 0 : 1u;
}

#define SW3_Read()  	 	Sw_Read(ZERO_SW_GPIO_Port,  		ZERO_SW_Pin)
//#define DIP_UNIT_Read()   	Sw_Read(DIP_UNIT_SEL_GPIO_Port,   	DIP_UNIT_SEL_Pin)
//#define DIP_CAL_Read()    	Sw_Read(DIP_CAL_GPIO_Port,        	DIP_CAL_Pin)
//#define DIP_0_Read()   		Sw_Read(DIP_M30PA_GPIO_Port,    	DIP_M30PA_Pin)
//#define DIP_1_Read()   		Sw_Read(DIP_M50PA_GPIO_Port,    	DIP_M50PA_Pin)
//#define DIP_2_Read()   		Sw_Read(DIP_50PA_GPIO_Port,    		DIP_50PA_Pin)
//#define DIP_3_Read()   		Sw_Read(DIP_100PA_GPIO_Port,    	DIP_100PA_Pin)
//#define DIP_4_Read()   		Sw_Read(DIP_250PA_GPIO_Port,   		DIP_250PA_Pin)
//#define DIP_5_Read()   		Sw_Read(DIP_500PA_GPIO_Port,    	DIP_500PA_Pin)


void SW_3( SW_t *sw3 ) ;

