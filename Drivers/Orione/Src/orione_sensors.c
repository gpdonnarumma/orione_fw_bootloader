/**
 * @file    orione_sensors.c
 * @brief   Implementazione driver sensori IIS2DH e STTS22H per progetto ORIONE
 * @author  ORIONE Team
 * @version 3.0
 * @date    2024
 */

/* Includes ------------------------------------------------------------------*/
#include "orione_sensors.h"
#include <string.h>
#include <math.h>

/* Private defines -----------------------------------------------------------*/
#define I2C_TIMEOUT_MS              100
#define ACCEL_AUTO_INCREMENT        0x80   /* Bit per auto-increment registri IIS2DH */

/* Private function prototypes -----------------------------------------------*/
static sensors_error_t iis2dh_init(sensors_handle_t *handle);
static sensors_error_t iis2dh_read_raw(sensors_handle_t *handle,
                                       int16_t *x, int16_t *y, int16_t *z);
static sensors_error_t stts22h_init(sensors_handle_t *handle);
static sensors_error_t stts22h_read_raw(sensors_handle_t *handle, int16_t *temp_raw);
static sensors_error_t stts22h_set_thresholds(sensors_handle_t *handle,
                                              float high_c, float low_c);
static float calculate_tilt(int16_t accel_mg, int16_t z_mg);

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Inizializza accelerometro IIS2DH
 */
static sensors_error_t iis2dh_init(sensors_handle_t *handle)
{
    uint8_t who_am_i = 0;

    /* Verifica WHO_AM_I */
    if (Orion_I2C_ReadByte(handle->i2c, handle->accel_addr,
                          IIS2DH_REG_WHO_AM_I, &who_am_i) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    if (who_am_i != IIS2DH_WHO_AM_I_VALUE) {
        return SENSORS_ERROR_NOT_FOUND;
    }

    /* CTRL_REG1: 100Hz, Normal mode, XYZ enabled */
    uint8_t ctrl1 = 0x57;  /* 0101 0111 = 100Hz, Normal, XYZ on */
    if (Orion_I2C_WriteByte(handle->i2c, handle->accel_addr,
                           IIS2DH_REG_CTRL1, ctrl1) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    /* CTRL_REG4: ±2g, High resolution */
    uint8_t ctrl4 = 0x08;  /* 0000 1000 = ±2g, HR */
    if (Orion_I2C_WriteByte(handle->i2c, handle->accel_addr,
                           IIS2DH_REG_CTRL4, ctrl4) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    handle->accel_found = true;
    return SENSORS_OK;
}

/**
 * @brief Legge valori raw accelerometro
 */
static sensors_error_t iis2dh_read_raw(sensors_handle_t *handle,
                                       int16_t *x, int16_t *y, int16_t *z)
{
    uint8_t data[6];

    /* Legge 6 bytes a partire da OUT_X_L con auto-increment */
    if (Orion_I2C_Read(handle->i2c, handle->accel_addr,
                      IIS2DH_REG_OUT_X_L | ACCEL_AUTO_INCREMENT,
                      data, 6) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    /* Combina bytes (little-endian) e shifta di 4 bit (12-bit resolution) */
    *x = (int16_t)((data[1] << 8) | data[0]) >> 4;
    *y = (int16_t)((data[3] << 8) | data[2]) >> 4;
    *z = (int16_t)((data[5] << 8) | data[4]) >> 4;

    return SENSORS_OK;
}

/**
 * @brief Inizializza sensore temperatura STTS22H
 */
static sensors_error_t stts22h_init(sensors_handle_t *handle)
{
    uint8_t who_am_i = 0;

    /* Verifica WHO_AM_I */
    if (Orion_I2C_ReadByte(handle->i2c, handle->temp_addr,
                          STTS22H_REG_WHO_AM_I, &who_am_i) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    if (who_am_i != STTS22H_WHO_AM_I_VALUE) {
        return SENSORS_ERROR_NOT_FOUND;
    }

    /* CTRL: One-shot mode, no averaging */
    uint8_t ctrl = 0x00;  /* One-shot mode di default */
    if (Orion_I2C_WriteByte(handle->i2c, handle->temp_addr,
                           STTS22H_REG_CTRL, ctrl) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    handle->temp_found = true;
    return SENSORS_OK;
}

/**
 * @brief Legge valore raw temperatura
 */
static sensors_error_t stts22h_read_raw(sensors_handle_t *handle, int16_t *temp_raw)
{
    uint8_t ctrl, status;
    uint32_t timeout;

    /* Avvia conversione one-shot */
    //ctrl = STTS22H_ONE_SHOT;
    ctrl = STTS22HTR_BDU | STTS22HTR_IF_ADD_INC | STTS22HTR_ONE_SHOT;
    if (Orion_I2C_WriteByte(handle->i2c, handle->temp_addr,
                           STTS22H_REG_CTRL, ctrl) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    /* Attende fine conversione (max 50ms) */
    timeout = Orion_GetTick() + STTS22H_CONVERSION_TIME;
    do {
        if (Orion_I2C_ReadByte(handle->i2c, handle->temp_addr,
                              STTS22H_REG_STATUS, &status) != HAL_OK) {
            return SENSORS_ERROR_COMM;
        }

        if ((status & STTS22H_STATUS_BUSY) == 0) {
            break;  /* Conversione completata */
        }

        Orion_Delay_ms(5);
    } while (Orion_GetTick() < timeout);

    if (status & STTS22H_STATUS_BUSY) {
        return SENSORS_ERROR_TIMEOUT;
    }

    /* Legge valore temperatura */
    uint8_t data[2];
    if (Orion_I2C_Read(handle->i2c, handle->temp_addr,
                      STTS22H_REG_TEMP_OUT_L, data, 2) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    *temp_raw = (int16_t)((data[1] << 8) | data[0]);

    /* Aggiorna flags soglie */
    handle->last_temp.over_threshold = (status & STTS22H_STATUS_OVER_TH) != 0;
    handle->last_temp.under_threshold = (status & STTS22H_STATUS_UNDER_TL) != 0;

    return SENSORS_OK;
}

/**
 * @brief Imposta soglie temperatura hardware
 */
static sensors_error_t stts22h_set_thresholds(sensors_handle_t *handle,
                                              float high_c, float low_c)
{
    /* Converti in formato registro (offset da -40°C con risoluzione 0.64°C) */
    uint8_t high_reg = (uint8_t)((high_c + 40.0f) / 0.64f);
    uint8_t low_reg = (uint8_t)((low_c + 40.0f) / 0.64f);

    /* Scrivi soglia alta */
    if (Orion_I2C_WriteByte(handle->i2c, handle->temp_addr,
                           STTS22H_REG_TEMP_H_LIMIT, high_reg) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    /* Scrivi soglia bassa */
    if (Orion_I2C_WriteByte(handle->i2c, handle->temp_addr,
                           STTS22H_REG_TEMP_L_LIMIT, low_reg) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    return SENSORS_OK;
}

/**
 * @brief Calcola inclinazione da accelerazione
 * @param accel_mg Accelerazione in millig
 * @param z_mg Accelerazione asse Z in millig
 * @return Angolo in gradi
 */
static float calculate_tilt(int16_t accel_mg, int16_t z_mg)
{
    /* Limita il valore a ±1000mg (±1g) per evitare errori asin */
    float g_normalized = (float)accel_mg / 1000.0f;
    if (g_normalized > 1.0f) g_normalized = 1.0f;
    if (g_normalized < -1.0f) g_normalized = -1.0f;

    /* Calcola angolo usando arcoseno */
    float angle_rad = asinf(g_normalized);
    float angle_deg = angle_rad * 180.0f / M_PI;

    /* Correggi segno basato su Z per gestire inclinazioni >90° */
    if (z_mg < 0) {
        if (angle_deg > 0) {
            angle_deg = 180.0f - angle_deg;
        } else {
            angle_deg = -180.0f - angle_deg;
        }
    }

    return angle_deg;
}

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Inizializza i sensori
 */
sensors_error_t Sensors_Init(sensors_handle_t *handle, OrionI2C_t *i2c)
{
    if (!handle || !i2c) {
        return SENSORS_ERROR;
    }

    /* Reset struttura */
    memset(handle, 0, sizeof(sensors_handle_t));
    handle->i2c = i2c;

    /* Imposta indirizzi di default */
    handle->accel_addr = IIS2DH_DEFAULT_ADDR;
    handle->temp_addr = STTS22H_DEFAULT_ADDR;

    /* Accendi alimentazione sensori */
    sensors_error_t err = Sensors_PowerOn(handle);
    if (err != SENSORS_OK) {
        return err;
    }

    /* Inizializza accelerometro */
    err = iis2dh_init(handle);
    if (err != SENSORS_OK) {
        Sensors_PowerOff(handle);
        return err;
    }

    /* Inizializza sensore temperatura */
    err = stts22h_init(handle);
    if (err != SENSORS_OK) {
        Sensors_PowerOff(handle);
        return err;
    }

    /* Imposta soglie di default (es. -10°C a +60°C) */
    handle->temp_thresholds.high_threshold_c = 60.0f;
    handle->temp_thresholds.low_threshold_c = -10.0f;
    handle->temp_thresholds.enabled = true;
    stts22h_set_thresholds(handle, 60.0f, -10.0f);

    handle->initialized = true;
    return SENSORS_OK;
}

/**
 * @brief Deinizializza i sensori
 */
sensors_error_t Sensors_DeInit(sensors_handle_t *handle)
{
    if (!handle) {
        return SENSORS_ERROR;
    }

    /* Spegni alimentazione */
    Sensors_PowerOff(handle);

    /* Reset struttura */
    handle->initialized = false;
    handle->accel_found = false;
    handle->temp_found = false;

    return SENSORS_OK;
}

/**
 * @brief Accende alimentazione sensori
 */
sensors_error_t Sensors_PowerOn(sensors_handle_t *handle)
{
    if (!handle) {
        return SENSORS_ERROR;
    }

    if (handle->power_on) {
        return SENSORS_OK;  /* Già accesi */
    }

    /* Attiva VMEMS_EN */
    SENSORS_POWER_ON();

    /* Attendi stabilizzazione alimentazione */
    Orion_Delay_ms(SENSORS_POWER_ON_DELAY);

    handle->power_on = true;

    /* Se già inizializzati, re-inizializza */
    if (handle->initialized && handle->accel_found) {
        iis2dh_init(handle);
    }
    if (handle->initialized && handle->temp_found) {
        stts22h_init(handle);
        if (handle->temp_thresholds.enabled) {
            stts22h_set_thresholds(handle,
                                  handle->temp_thresholds.high_threshold_c,
                                  handle->temp_thresholds.low_threshold_c);
        }
    }

    return SENSORS_OK;
}

/**
 * @brief Spegne alimentazione sensori
 */
sensors_error_t Sensors_PowerOff(sensors_handle_t *handle)
{
    if (!handle) {
        return SENSORS_ERROR;
    }

    /* Disattiva VMEMS_EN */
    SENSORS_POWER_OFF();

    handle->power_on = false;

    return SENSORS_OK;
}

/**
 * @brief Legge inclinazione corrente
 */
sensors_error_t Sensors_ReadTilt(sensors_handle_t *handle, sensors_tilt_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (!handle->initialized || !handle->power_on || !handle->accel_found) {
        return SENSORS_ERROR_POWER;
    }

    /* Legge valori raw */
    int16_t x_raw, y_raw, z_raw;
    sensors_error_t err = iis2dh_read_raw(handle, &x_raw, &y_raw, &z_raw);
    if (err != SENSORS_OK) {
        return err;
    }

    /* Salva valori raw */
    data->raw_x = x_raw;
    data->raw_y = y_raw;
    data->raw_z = z_raw;

    /* Converti in millig (per ±2g range, 1mg/LSB) */
    float x_mg = (float)x_raw * IIS2DH_SENSITIVITY_2G;
    float y_mg = (float)y_raw * IIS2DH_SENSITIVITY_2G;
    float z_mg = (float)z_raw * IIS2DH_SENSITIVITY_2G;

    /* Calcola inclinazione */
    data->tilt_x_deg = calculate_tilt(x_mg, z_mg);
    data->tilt_y_deg = calculate_tilt(y_mg, z_mg);

    /* Timestamp */
    data->timestamp = Orion_GetTick();

    /* Salva ultima lettura */
    memcpy(&handle->last_tilt, data, sizeof(sensors_tilt_data_t));

    return SENSORS_OK;
}

/**
 * @brief Verifica variazione inclinazione
 */
bool Sensors_IsTiltChanged(sensors_handle_t *handle, float threshold_deg)
{
    if (!handle || !handle->initialized) {
        return false;
    }

    sensors_tilt_data_t current;
    if (Sensors_ReadTilt(handle, &current) != SENSORS_OK) {
        return false;
    }

    /* Calcola differenza con ultima lettura */
    float diff_x = fabsf(current.tilt_x_deg - handle->last_tilt.tilt_x_deg);
    float diff_y = fabsf(current.tilt_y_deg - handle->last_tilt.tilt_y_deg);

    return (diff_x > threshold_deg || diff_y > threshold_deg);
}

/**
 * @brief Legge temperatura corrente
 */
sensors_error_t Sensors_ReadTemperature(sensors_handle_t *handle, sensors_temp_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (!handle->initialized || !handle->power_on || !handle->temp_found) {
        return SENSORS_ERROR_POWER;
    }

    /* Legge valore raw */
    int16_t temp_raw;
    sensors_error_t err = stts22h_read_raw(handle, &temp_raw);
    if (err != SENSORS_OK) {
        return err;
    }

    /* Converti in °C */
    data->temperature_c = (float)temp_raw / STTS22H_TEMP_SENS;

    /* Flags soglie già aggiornati da stts22h_read_raw */
    data->over_threshold = handle->last_temp.over_threshold;
    data->under_threshold = handle->last_temp.under_threshold;

    /* Timestamp */
    data->timestamp = Orion_GetTick();

    /* Salva ultima lettura */
    memcpy(&handle->last_temp, data, sizeof(sensors_temp_data_t));

    return SENSORS_OK;
}

/**
 * @brief Imposta soglie temperatura
 */
sensors_error_t Sensors_SetTemperatureThresholds(sensors_handle_t *handle,
                                                 float high_c, float low_c)
{
    if (!handle) {
        return SENSORS_ERROR;
    }

    if (high_c <= low_c) {
        return SENSORS_ERROR;  /* Soglie invalide */
    }

    /* Salva configurazione */
    handle->temp_thresholds.high_threshold_c = high_c;
    handle->temp_thresholds.low_threshold_c = low_c;
    handle->temp_thresholds.enabled = true;

    /* Applica se sensore attivo */
    if (handle->initialized && handle->power_on && handle->temp_found) {
        return stts22h_set_thresholds(handle, high_c, low_c);
    }

    return SENSORS_OK;
}

/**
 * @brief Verifica allarme temperatura
 */
sensors_error_t Sensors_CheckTemperatureAlarm(sensors_handle_t *handle,
                                              bool *over_high, bool *under_low)
{
    if (!handle || !over_high || !under_low) {
        return SENSORS_ERROR;
    }

    if (!handle->temp_thresholds.enabled) {
        *over_high = false;
        *under_low = false;
        return SENSORS_OK;
    }

    /* Legge temperatura aggiornata */
    sensors_temp_data_t temp;
    sensors_error_t err = Sensors_ReadTemperature(handle, &temp);
    if (err != SENSORS_OK) {
        return err;
    }

    /* Ritorna flags */
    *over_high = temp.over_threshold;
    *under_low = temp.under_threshold;

    return SENSORS_OK;
}

/**
 * @brief Rileva presenza sensori
 */
sensors_error_t Sensors_Detect(sensors_handle_t *handle)
{
    if (!handle || !handle->i2c) {
        return SENSORS_ERROR;
    }

    uint8_t who_am_i;

    /* Verifica accelerometro */
    if (Orion_I2C_ReadByte(handle->i2c, handle->accel_addr,
                          IIS2DH_REG_WHO_AM_I, &who_am_i) == HAL_OK) {
        handle->accel_found = (who_am_i == IIS2DH_WHO_AM_I_VALUE);
    } else {
        handle->accel_found = false;
    }

    /* Verifica sensore temperatura */
    if (Orion_I2C_ReadByte(handle->i2c, handle->temp_addr,
                          STTS22H_REG_WHO_AM_I, &who_am_i) == HAL_OK) {
        handle->temp_found = (who_am_i == STTS22H_WHO_AM_I_VALUE);
    } else {
        handle->temp_found = false;
    }

    if (handle->accel_found && handle->temp_found) {
        return SENSORS_OK;
    } else if (!handle->accel_found && !handle->temp_found) {
        return SENSORS_ERROR_NOT_FOUND;
    } else {
        return SENSORS_ERROR_COMM;  /* Solo uno trovato */
    }
}

/**
 * @brief Ottiene ultima lettura inclinazione
 */
sensors_error_t Sensors_GetLastTilt(const sensors_handle_t *handle,
                                    sensors_tilt_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (handle->last_tilt.timestamp == 0) {
        return SENSORS_ERROR;  /* Nessuna lettura disponibile */
    }

    memcpy(data, &handle->last_tilt, sizeof(sensors_tilt_data_t));
    return SENSORS_OK;
}

/**
 * @brief Ottiene ultima lettura temperatura
 */
sensors_error_t Sensors_GetLastTemperature(const sensors_handle_t *handle,
                                           sensors_temp_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (handle->last_temp.timestamp == 0) {
        return SENSORS_ERROR;  /* Nessuna lettura disponibile */
    }

    memcpy(data, &handle->last_temp, sizeof(sensors_temp_data_t));
    return SENSORS_OK;
}

/* === Lettura tensione batteria === */

/**
 * @brief Legge la tensione della batteria
 */
sensors_error_t Sensors_ReadBattery(sensors_handle_t *handle,
                                    sensors_battery_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (!handle->initialized) {
        return SENSORS_ERROR_POWER;
    }

    /* Leggi valore ADC dal pin batteria */
    uint32_t adc_raw;
    if (Orion_ADC_ReadBattery(&adc_raw) != HAL_OK) {
        return SENSORS_ERROR_COMM;
    }

    /* Popola struttura dati */
    data->raw_adc = adc_raw;
    data->voltage_v = Orion_ADC_ConvertToVoltage(adc_raw);
    data->timestamp = Orion_GetTick();

    /* Salva ultima lettura */
    memcpy(&handle->last_battery, data, sizeof(sensors_battery_data_t));

    return SENSORS_OK;
}

/**
 * @brief Ottiene ultima lettura batteria
 */
sensors_error_t Sensors_GetLastBattery(const sensors_handle_t *handle,
                                       sensors_battery_data_t *data)
{
    if (!handle || !data) {
        return SENSORS_ERROR;
    }

    if (handle->last_battery.timestamp == 0) {
        return SENSORS_ERROR;  /* Nessuna lettura disponibile */
    }

    memcpy(data, &handle->last_battery, sizeof(sensors_battery_data_t));
    return SENSORS_OK;
}

/* End of file ---------------------------------------------------------------*/
