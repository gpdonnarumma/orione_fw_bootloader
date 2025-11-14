/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file (Bootloader)
  * @author         : ORIONE Team - OTA Bootloader
  ******************************************************************************
  * @attention
  *
  * OTA Bootloader for STM32L476RG
  *
  * Responsibilities:
  * - Load boot configuration from Flash
  * - Verify firmware integrity (CRC32)
  * - Apply OTA update (copy Bank B → Bank A)
  * - Jump to application
  *
  ******************************************************************************
  */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

/************************ (C) COPYRIGHT ORIONE Team *****END OF FILE****/
