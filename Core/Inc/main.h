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
#include "stm32l4xx_hal.h"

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

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define MDM_RI_Pin GPIO_PIN_13
#define MDM_RI_GPIO_Port GPIOC
#define DBG_LED_RED_Pin GPIO_PIN_0
#define DBG_LED_RED_GPIO_Port GPIOH
#define CAM_LPUART1_RX_Pin GPIO_PIN_0
#define CAM_LPUART1_RX_GPIO_Port GPIOC
#define CAM_LPUART1_TX_Pin GPIO_PIN_1
#define CAM_LPUART1_TX_GPIO_Port GPIOC
#define CAM_D2_Pin GPIO_PIN_2
#define CAM_D2_GPIO_Port GPIOC
#define CAM_D3_Pin GPIO_PIN_3
#define CAM_D3_GPIO_Port GPIOC
#define INT_1_XL_Pin GPIO_PIN_0
#define INT_1_XL_GPIO_Port GPIOA
#define ADC_VIN_Pin GPIO_PIN_1
#define ADC_VIN_GPIO_Port GPIOA
#define GNSS_TXD_Pin GPIO_PIN_2
#define GNSS_TXD_GPIO_Port GPIOA
#define GNSS_RXD_Pin GPIO_PIN_3
#define GNSS_RXD_GPIO_Port GPIOA
#define VMEMS_EN_Pin GPIO_PIN_4
#define VMEMS_EN_GPIO_Port GPIOA
#define QSPI_ON_Pin GPIO_PIN_5
#define QSPI_ON_GPIO_Port GPIOA
#define CAM_D4_Pin GPIO_PIN_4
#define CAM_D4_GPIO_Port GPIOC
#define CAM_D5_Pin GPIO_PIN_5
#define CAM_D5_GPIO_Port GPIOC
#define MDM_PWRMON_Pin GPIO_PIN_2
#define MDM_PWRMON_GPIO_Port GPIOB
#define IR_STROBE_OUT_Pin GPIO_PIN_12
#define IR_STROBE_OUT_GPIO_Port GPIOB
#define CAM_PON_Pin GPIO_PIN_13
#define CAM_PON_GPIO_Port GPIOB
#define INT_2_XL_Pin GPIO_PIN_14
#define INT_2_XL_GPIO_Port GPIOB
#define CAM_PCLK_Pin GPIO_PIN_15
#define CAM_PCLK_GPIO_Port GPIOB
#define CAM_D6_Pin GPIO_PIN_6
#define CAM_D6_GPIO_Port GPIOC
#define CAM_D7_Pin GPIO_PIN_7
#define CAM_D7_GPIO_Port GPIOC
#define INIT_Pin GPIO_PIN_8
#define INIT_GPIO_Port GPIOC
#define CAM_HREF_Pin GPIO_PIN_9
#define CAM_HREF_GPIO_Port GPIOC
#define GPS_LNA_EN_Pin GPIO_PIN_8
#define GPS_LNA_EN_GPIO_Port GPIOA
#define DEBUG_TXD_Pin GPIO_PIN_9
#define DEBUG_TXD_GPIO_Port GPIOA
#define DEBUG_RXD_Pin GPIO_PIN_10
#define DEBUG_RXD_GPIO_Port GPIOA
#define CAM_XCLK_Pin GPIO_PIN_11
#define CAM_XCLK_GPIO_Port GPIOA
#define CAM_VSINK_Pin GPIO_PIN_12
#define CAM_VSINK_GPIO_Port GPIOA
#define MDM_DCD_Pin GPIO_PIN_15
#define MDM_DCD_GPIO_Port GPIOA
#define MDM_PWRKEY_Pin GPIO_PIN_10
#define MDM_PWRKEY_GPIO_Port GPIOC
#define MDM_RIC11_Pin GPIO_PIN_11
#define MDM_RIC11_GPIO_Port GPIOC
#define MDM_TXD_Pin GPIO_PIN_12
#define MDM_TXD_GPIO_Port GPIOC
#define MDM_RXD_Pin GPIO_PIN_2
#define MDM_RXD_GPIO_Port GPIOD
#define MDM_DTR_Pin GPIO_PIN_3
#define MDM_DTR_GPIO_Port GPIOB
#define MDM_RTS_Pin GPIO_PIN_4
#define MDM_RTS_GPIO_Port GPIOB
#define MDM_CTS_Pin GPIO_PIN_5
#define MDM_CTS_GPIO_Port GPIOB
#define MDM_STATUS_Pin GPIO_PIN_6
#define MDM_STATUS_GPIO_Port GPIOB
#define MDM_PON_Pin GPIO_PIN_7
#define MDM_PON_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
