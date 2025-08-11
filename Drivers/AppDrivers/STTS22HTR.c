/* STTS22HTR Temperature Sensor Driver implementation
 *
 * Implementation copied from the original project. Provides functions
 * to initialize the sensor in one-shot mode, set thresholds,
 * perform one-shot temperature measurement and clear alerts.
 */

#include "STTS22HTR.h"


/**
 * @brief  Initialize STTS22HTR in one-shot mode
 * @param  dev   Pointer to device handle
 * @param  hi2c  Pointer to HAL I2C handle
 * @param  addr  7-bit device address (one of STTS22HTR_I2C_ADDR_*)
 * @retval HAL status
 */
HAL_StatusTypeDef STTS22HTR_Init(STTS22HTR_HandleTypeDef *dev,
                                 I2C_HandleTypeDef       *hi2c,
                                 uint8_t                  addr)
{
    dev->hi2c    = hi2c;
    dev->address = (uint8_t)(addr << 1); // 8-bit address for HAL

    // Wait for boot time (min. 12 ms)
    HAL_Delay(12);

    // Enable Block Data Update and address auto-increment
    uint8_t ctrl = STTS22HTR_BDU | STTS22HTR_IF_ADD_INC;
    return HAL_I2C_Mem_Write(dev->hi2c,
                             dev->address,
                             STTS22HTR_REG_CTRL,
                             I2C_MEMADD_SIZE_8BIT,
                             &ctrl,
                             1,
                             HAL_MAX_DELAY);
}

/**
 * @brief  Set the high temperature alert threshold
 * @param  dev        Pointer to device handle
 * @param  temp_degC  Threshold in °C
 * @retval HAL status
 */
HAL_StatusTypeDef STTS22HTR_SetHighThreshold(STTS22HTR_HandleTypeDef *dev,
                                             float                    temp_degC)
{
    float value = (temp_degC / 0.64f) + 63.0f;

    if (value < 0.0f)
        value = 0.0f;
    else if (value > 255.0f)
        value = 255.0f;

    uint8_t reg = (uint8_t)(value + 0.5f);

    return HAL_I2C_Mem_Write(dev->hi2c,
                             dev->address,
                             STTS22HTR_REG_TEMP_H_LIMIT,
                             I2C_MEMADD_SIZE_8BIT,
                             &reg,
                             1,
                             HAL_MAX_DELAY);
}

/**
 * @brief  Trigger one-shot conversion and read temperature
 * @param  dev         Pointer to device handle
 * @param  temp_degC   Pointer to float to receive temperature in °C
 * @retval HAL status
 */
HAL_StatusTypeDef STTS22HTR_ReadTemperature(STTS22HTR_HandleTypeDef *dev,
                                            float                   *temp_degC)
{
    HAL_StatusTypeDef status;
    uint8_t ctrl = STTS22HTR_BDU | STTS22HTR_IF_ADD_INC | STTS22HTR_ONE_SHOT;

    status = HAL_I2C_Mem_Write(dev->hi2c,
                               dev->address,
                               STTS22HTR_REG_CTRL,
                               I2C_MEMADD_SIZE_8BIT,
                               &ctrl,
                               1,
                               HAL_MAX_DELAY);
    if (status != HAL_OK)
        return status;

    // Poll BUSY bit until conversion completes
    uint8_t stat;
    do
    {
        status = HAL_I2C_Mem_Read(dev->hi2c,
                                  dev->address,
                                  STTS22HTR_REG_STATUS,
                                  I2C_MEMADD_SIZE_8BIT,
                                  &stat,
                                  1,
                                  HAL_MAX_DELAY);
        if (status != HAL_OK)
            return status;
    }
    while (stat & STTS22HTR_STATUS_BUSY);

    // Read temperature output registers
    uint8_t buf[2];
    status = HAL_I2C_Mem_Read(dev->hi2c,
                              dev->address,
                              STTS22HTR_REG_TEMP_OUT_L,
                              I2C_MEMADD_SIZE_8BIT,
                              buf,
                              2,
                              HAL_MAX_DELAY);
    if (status != HAL_OK)
        return status;

    int16_t raw = (int16_t)((buf[1] << 8) | buf[0]);
    *temp_degC  = raw * 0.01f;  // Convert to °C

    return HAL_OK;
}

/**
 * @brief  Clear any pending alert via SMBus Alert Response Address
 * @param  dev  Pointer to device handle
 * @retval HAL status
 */
HAL_StatusTypeDef STTS22HTR_ClearAlert(STTS22HTR_HandleTypeDef *dev)
{
    uint8_t ara   = (uint8_t)(STTS22HTR_ALERT_RESPONSE_ADDR << 1);
    uint8_t dummy = 0;

    return HAL_I2C_Master_Receive(dev->hi2c,
                                  ara,
                                  &dummy,
                                  1,
                                  HAL_MAX_DELAY);
}
