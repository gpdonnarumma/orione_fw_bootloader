/* STTS22HTR Temperature Sensor Driver
 *
 * Header file copied from original project. Defines the register map,
 * control bits and API for the STTS22HTR sensor. The device
 * operates over I2C and supports one-shot temperature readings.
 */

#ifndef STTS22HTR_H
#define STTS22HTR_H

#include "stm32l4xx_hal.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* I2C 7-bit addresses based on ADDR pin connection */
// ADDR = VDD (pull-up to VDD)
#define STTS22HTR_I2C_ADDR_VDD        ((uint8_t)0x38)
// ADDR = 15 kΩ to VDD
#define STTS22HTR_I2C_ADDR_PULLUP15K  ((uint8_t)0x3C)
// ADDR = 56 kΩ to VDD
#define STTS22HTR_I2C_ADDR_PULLUP56K  ((uint8_t)0x3E)
// ADDR = GND
#define STTS22HTR_I2C_ADDR_GND        ((uint8_t)0x3F)

/* STTS22HTR register map */
#define STTS22HTR_REG_TEMP_OUT_L      ((uint8_t)0x06)
#define STTS22HTR_REG_TEMP_OUT_H      ((uint8_t)0x07)
#define STTS22HTR_REG_TEMP_H_LIMIT    ((uint8_t)0x02)
#define STTS22HTR_REG_TEMP_L_LIMIT    ((uint8_t)0x03)
#define STTS22HTR_REG_CTRL            ((uint8_t)0x04)
#define STTS22HTR_REG_STATUS          ((uint8_t)0x05)

/* SMBus Alert Response Address (ARA) */
#define STTS22HTR_ALERT_RESPONSE_ADDR ((uint8_t)0x0C)

/* CTRL register bit masks */
#define STTS22HTR_LOW_ODR_START    (1U << 7)
#define STTS22HTR_BDU              (1U << 6)
#define STTS22HTR_AVG1             (1U << 5)
#define STTS22HTR_AVG0             (1U << 4)
#define STTS22HTR_IF_ADD_INC       (1U << 3)
#define STTS22HTR_FREERUN          (1U << 2)
#define STTS22HTR_TIME_OUT_DIS     (1U << 1)
#define STTS22HTR_ONE_SHOT         (1U << 0)

/* STATUS register bit masks */
#define STTS22HTR_STATUS_BUSY      (1U << 0)
#define STTS22HTR_STATUS_OVER_TH   (1U << 1)
#define STTS22HTR_STATUS_UNDER_TL  (1U << 2)

/**
 * @brief  Handle structure for STTS22HTR device
 */
typedef struct {
    I2C_HandleTypeDef *hi2c;   /**< Pointer to HAL I2C handle */
    uint8_t            address;/**< 8-bit I2C address (7-bit << 1) */
} STTS22HTR_HandleTypeDef;

/* API functions */
HAL_StatusTypeDef STTS22HTR_Init(STTS22HTR_HandleTypeDef *dev,
                                 I2C_HandleTypeDef       *hi2c,
                                 uint8_t                  addr);
HAL_StatusTypeDef STTS22HTR_SetHighThreshold(STTS22HTR_HandleTypeDef *dev,
                                             float                    temp_degC);
HAL_StatusTypeDef STTS22HTR_ReadTemperature(STTS22HTR_HandleTypeDef *dev,
                                            float                   *temp_degC);
HAL_StatusTypeDef STTS22HTR_ClearAlert(STTS22HTR_HandleTypeDef *dev);

#ifdef __cplusplus
}
#endif

#endif /* STTS22HTR_H */
