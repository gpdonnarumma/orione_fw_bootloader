// IIS2DH Accelerometer Driver implementation

#include "iis2dh.h"
#include <math.h>
#include "stm32l4xx_hal.h"   // per HAL_StatusTypeDef, I2C_HandleTypeDef

static I2C_HandleTypeDef *s_hi2c = NULL;   // handle usato dal driver

void IIS2DH_SetI2C(I2C_HandleTypeDef *hi2c)
{
    s_hi2c = hi2c;
}

// Helper: risolve quale handle usare (interno oppure fallback sul parametro)
static inline I2C_HandleTypeDef *IIS2DH_SelectBus(I2C_HandleTypeDef *fallback)
{
	return fallback;

    //return (s_hi2c != NULL) ? s_hi2c : fallback;
}

// Write a single byte to a register
static HAL_StatusTypeDef IIS2DH_WriteReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t data) {
    return HAL_I2C_Mem_Write(hi2c, IIS2DH_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &data, 1, HAL_MAX_DELAY);
}

// Read multiple bytes starting at a register (with auto-increment)
static HAL_StatusTypeDef IIS2DH_ReadRegs(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t *buffer, uint16_t length) {
    return HAL_I2C_Mem_Read(hi2c, IIS2DH_ADDR, reg | 0x80, I2C_MEMADD_SIZE_8BIT, buffer, length, HAL_MAX_DELAY);
}

// -----------------------------------------------------------------------------
// Primitive di accesso registro (auto‑increment per letture multiple)
// -----------------------------------------------------------------------------
static HAL_StatusTypeDef IIS2DH_WriteRegBus(I2C_HandleTypeDef *bus, uint8_t reg, uint8_t data)
{
    if (bus == NULL) return HAL_ERROR;
    return HAL_I2C_Mem_Write(bus, IIS2DH_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &data, 1, HAL_MAX_DELAY);
}

static HAL_StatusTypeDef IIS2DH_ReadRegsBus(I2C_HandleTypeDef *bus, uint8_t reg,
                                            uint8_t *buffer, uint16_t length)
{
    if (bus == NULL) return HAL_ERROR;
    // bit7=1 per auto‑increment su IIS2DH
    return HAL_I2C_Mem_Read(bus, IIS2DH_ADDR, (uint16_t)(reg | 0x80),
                            I2C_MEMADD_SIZE_8BIT, buffer, length, HAL_MAX_DELAY);
}


// -----------------------------------------------------------------------------
// API pubbliche
// -----------------------------------------------------------------------------

// Initialize IIS2DH: 100 Hz data rate, all axes enabled, continuous update, ±2g full scale
HAL_StatusTypeDef IIS2DH_Init(I2C_HandleTypeDef *hi2c)
{
    I2C_HandleTypeDef *bus = IIS2DH_SelectBus(hi2c);
    if (bus == NULL) return HAL_ERROR;

    HAL_StatusTypeDef ret;
    uint8_t ctrl1 = 0x57; // ODR = 100Hz, XYZ enabled (0101 0111)
    uint8_t ctrl3 = 0x40; // DRDY on INT1 (0100 0000)
    uint8_t ctrl4 = 0x00; // Continuous update, LSB first, ±2g (0000 0000)

    ret = IIS2DH_WriteRegBus(bus, IIS2DH_REG_CTRL1, ctrl1);
    if (ret != HAL_OK) return ret;

    ret = IIS2DH_WriteRegBus(bus, IIS2DH_REG_CTRL3, ctrl3);
    if (ret != HAL_OK) return ret;

    ret = IIS2DH_WriteRegBus(bus, IIS2DH_REG_CTRL4, ctrl4);
    return ret;
}

// Read raw X, Y, Z axis values (16-bit two's complement)
HAL_StatusTypeDef IIS2DH_ReadXYZ(I2C_HandleTypeDef *hi2c, int16_t *x, int16_t *y, int16_t *z)
{
    if (x == NULL || y == NULL || z == NULL) return HAL_ERROR;

    I2C_HandleTypeDef *bus = IIS2DH_SelectBus(hi2c);
    if (bus == NULL) return HAL_ERROR;

    uint8_t buf[6];
    HAL_StatusTypeDef ret = IIS2DH_ReadRegsBus(bus, IIS2DH_REG_OUT_X_L, buf, 6);
    if (ret != HAL_OK) return ret;

    *x = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);
    *y = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);
    *z = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);

    return HAL_OK;
}

// Read tilt angles (degrees) on X and Y planes
HAL_StatusTypeDef IIS2DH_ReadTilt(I2C_HandleTypeDef *hi2c, float *tilt_x_deg, float *tilt_y_deg)
{
    if (tilt_x_deg == NULL || tilt_y_deg == NULL) return HAL_ERROR;

    I2C_HandleTypeDef *bus = IIS2DH_SelectBus(hi2c);
    if (bus == NULL) return HAL_ERROR;

    int16_t raw_x, raw_y, raw_z;
    HAL_StatusTypeDef ret = IIS2DH_ReadXYZ(bus, &raw_x, &raw_y, &raw_z);
    if (ret != HAL_OK) return ret;

    // Convert raw counts to acceleration in m/s^2
    float ax = (float)raw_x * IIS2DH_SENSITIVITY_MG * IIS2DH_MG_TO_M_S2;
    float ay = (float)raw_y * IIS2DH_SENSITIVITY_MG * IIS2DH_MG_TO_M_S2;
    float az = (float)raw_z * IIS2DH_SENSITIVITY_MG * IIS2DH_MG_TO_M_S2;

    // Compute tilt: angle between the gravity vector and axis
    float denom_x = sqrtf(ay * ay + az * az);
    float denom_y = sqrtf(ax * ax + az * az);

    *tilt_x_deg = atan2f(ax, denom_x) * (180.0f / (float)M_PI);
    *tilt_y_deg = atan2f(ay, denom_y) * (180.0f / (float)M_PI);

    return HAL_OK;
}
