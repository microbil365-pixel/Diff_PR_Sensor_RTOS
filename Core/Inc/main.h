/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g0xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "PR_Sensor_Task.h"
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define EP_DC_Pin GPIO_PIN_9
#define EP_DC_GPIO_Port GPIOB
#define EP_RST_Pin GPIO_PIN_14
#define EP_RST_GPIO_Port GPIOC
#define EP_BUSY_Pin GPIO_PIN_15
#define EP_BUSY_GPIO_Port GPIOC
#define EP_CS_Pin GPIO_PIN_4
#define EP_CS_GPIO_Port GPIOA
#define BAT_PWR_ON_Pin GPIO_PIN_5
#define BAT_PWR_ON_GPIO_Port GPIOA
#define MISO_PIN_Pin GPIO_PIN_6
#define MISO_PIN_GPIO_Port GPIOA
#define LED_Pin GPIO_PIN_7
#define LED_GPIO_Port GPIOA
#define DIP_M30PA_Pin GPIO_PIN_0
#define DIP_M30PA_GPIO_Port GPIOB
#define DIP_M50PA_Pin GPIO_PIN_1
#define DIP_M50PA_GPIO_Port GPIOB
#define DIP_50PA_Pin GPIO_PIN_2
#define DIP_50PA_GPIO_Port GPIOB
#define PR_PWR_ON_Pin GPIO_PIN_8
#define PR_PWR_ON_GPIO_Port GPIOA
#define CDS_PWR_ON_Pin GPIO_PIN_6
#define CDS_PWR_ON_GPIO_Port GPIOC
#define DIP_100PA_Pin GPIO_PIN_3
#define DIP_100PA_GPIO_Port GPIOB
#define DIP_250PA_Pin GPIO_PIN_4
#define DIP_250PA_GPIO_Port GPIOB
#define DIP_500PA_Pin GPIO_PIN_5
#define DIP_500PA_GPIO_Port GPIOB
#define DIP_UNIT_SEL_Pin GPIO_PIN_6
#define DIP_UNIT_SEL_GPIO_Port GPIOB
#define DIP_CAL_Pin GPIO_PIN_7
#define DIP_CAL_GPIO_Port GPIOB
#define ZERO_SW_Pin GPIO_PIN_8
#define ZERO_SW_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */
typedef struct
{
	float 	pressure_Pa ;
	int32_t pressure_x10_Pa ;
	float temperature ;
	float cds_voltage;
	float battery_voltage;

}SYSTEM_t;

extern SYSTEM_t Sys ;
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
