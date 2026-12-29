/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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
#define R0_Pin GPIO_PIN_0
#define R0_GPIO_Port GPIOC
#define R1_Pin GPIO_PIN_1
#define R1_GPIO_Port GPIOC
#define R2_Pin GPIO_PIN_2
#define R2_GPIO_Port GPIOC
#define R3_Pin GPIO_PIN_3
#define R3_GPIO_Port GPIOC
#define RS_1_Pin GPIO_PIN_0
#define RS_1_GPIO_Port GPIOA
#define RW_1_Pin GPIO_PIN_1
#define RW_1_GPIO_Port GPIOA
#define E_1_Pin GPIO_PIN_2
#define E_1_GPIO_Port GPIOA
#define D4_1_Pin GPIO_PIN_3
#define D4_1_GPIO_Port GPIOA
#define D5_1_Pin GPIO_PIN_4
#define D5_1_GPIO_Port GPIOA
#define D6_1_Pin GPIO_PIN_5
#define D6_1_GPIO_Port GPIOA
#define D7_1_Pin GPIO_PIN_6
#define D7_1_GPIO_Port GPIOA
#define C0_Pin GPIO_PIN_4
#define C0_GPIO_Port GPIOC
#define C1_Pin GPIO_PIN_5
#define C1_GPIO_Port GPIOC
#define RS_2_Pin GPIO_PIN_0
#define RS_2_GPIO_Port GPIOB
#define RW_2_Pin GPIO_PIN_1
#define RW_2_GPIO_Port GPIOB
#define E_2_Pin GPIO_PIN_2
#define E_2_GPIO_Port GPIOB
#define D4_2_Pin GPIO_PIN_10
#define D4_2_GPIO_Port GPIOB
#define D5_2_Pin GPIO_PIN_12
#define D5_2_GPIO_Port GPIOB
#define D6_2_Pin GPIO_PIN_13
#define D6_2_GPIO_Port GPIOB
#define D7_2_Pin GPIO_PIN_14
#define D7_2_GPIO_Port GPIOB
#define C2_Pin GPIO_PIN_6
#define C2_GPIO_Port GPIOC
#define C3_Pin GPIO_PIN_7
#define C3_GPIO_Port GPIOC
#define Buzzer_Pin GPIO_PIN_14
#define Buzzer_GPIO_Port GPIOA
#define LED_Pin GPIO_PIN_15
#define LED_GPIO_Port GPIOA
#define Sine_Pin GPIO_PIN_11
#define Sine_GPIO_Port GPIOC
#define Sine_EXTI_IRQn EXTI15_10_IRQn
#define Cosine_Pin GPIO_PIN_12
#define Cosine_GPIO_Port GPIOC
#define Cosine_EXTI_IRQn EXTI15_10_IRQn
#define CS1_2_Pin GPIO_PIN_3
#define CS1_2_GPIO_Port GPIOB
#define CS2_2_Pin GPIO_PIN_4
#define CS2_2_GPIO_Port GPIOB
#define RST_2_Pin GPIO_PIN_5
#define RST_2_GPIO_Port GPIOB
#define D0_2_Pin GPIO_PIN_6
#define D0_2_GPIO_Port GPIOB
#define D1_2_Pin GPIO_PIN_7
#define D1_2_GPIO_Port GPIOB
#define D2_2_Pin GPIO_PIN_8
#define D2_2_GPIO_Port GPIOB
#define D3_2_Pin GPIO_PIN_9
#define D3_2_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
