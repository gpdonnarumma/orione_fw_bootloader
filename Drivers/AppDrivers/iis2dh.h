/* IIS2DH Accelerometer Driver for STM32
 * Interface: I2C
 *
 * Header file copied from original project. Provides function
 * prototypes to initialize and read the IIS2DH accelerometer.
 */

#ifndef IIS2DH_H
#define IIS2DH_H

#include "stm32l4xx_hal.h"
#include <stdint.h>

// I2C address (SA0 = GND -> 0x18, SA0 = VDD -> 0x19)
#define IIS2DH_ADDR         (0x18 << 1)

// Register map
#define IIS2DH_REG_CTRL1    0x20
#define IIS2DH_REG_CTRL3    0x22
#define IIS2DH_REG_CTRL4    0x23
#define IIS2DH_REG_OUT_X_L  0x28
#define IIS2DH_REG_OUT_X_H  0x29
#define IIS2DH_REG_OUT_Y_L  0x2A
#define IIS2DH_REG_OUT_Y_H  0x2B
#define IIS2DH_REG_OUT_Z_L  0x2C
#define IIS2DH_REG_OUT_Z_H  0x2D

// Sensitivity, mg per LSB for ±2g full scale
#define IIS2DH_SENSITIVITY_MG   1.0f
#define IIS2DH_MG_TO_M_S2       0.00980665f  // 1 mg = ~0.00980665 m/s^2

void IIS2DH_SetI2C(I2C_HandleTypeDef *hi2c);

// Function prototypes
HAL_StatusTypeDef IIS2DH_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef IIS2DH_ReadXYZ(I2C_HandleTypeDef *hi2c, int16_t *x, int16_t *y, int16_t *z);
HAL_StatusTypeDef IIS2DH_ReadTilt(I2C_HandleTypeDef *hi2c, float *tilt_x_deg, float *tilt_y_deg);

#endif // IIS2DH_H
