/**
 * @file    orione_sensors.h
 * @brief   Driver sensori IIS2DH e STTS22H per progetto ORIONE GPS Tracker
 * @author  ORIONE Team
 * @version 3.0
 * @date    2024
 *
 * @details Driver ottimizzato per le sole funzionalità richieste:
 *          - IIS2DH: Lettura inclinazione per allarmi
 *          - STTS22H: Lettura temperatura con soglie
 *          Gestione alimentazione tramite pin VMEMS_EN
 */

#ifndef ORIONE_SENSORS_H
#define ORIONE_SENSORS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "orione_hal.h"

/* Exported constants --------------------------------------------------------*/

/* === IIS2DH Accelerometer === */
#define IIS2DH_I2C_ADDR_GND         0x18   /* SA0 = GND */
#define IIS2DH_I2C_ADDR_VDD         0x19   /* SA0 = VDD */
#define IIS2DH_DEFAULT_ADDR         IIS2DH_I2C_ADDR_GND

/* IIS2DH Registers */
#define IIS2DH_REG_WHO_AM_I         0x0F
#define IIS2DH_REG_CTRL1            0x20
#define IIS2DH_REG_CTRL2            0x21
#define IIS2DH_REG_CTRL3            0x22
#define IIS2DH_REG_CTRL4            0x23
#define IIS2DH_REG_STATUS           0x27
#define IIS2DH_REG_OUT_X_L          0x28
#define IIS2DH_REG_OUT_X_H          0x29
#define IIS2DH_REG_OUT_Y_L          0x2A
#define IIS2DH_REG_OUT_Y_H          0x2B
#define IIS2DH_REG_OUT_Z_L          0x2C
#define IIS2DH_REG_OUT_Z_H          0x2D

/* IIS2DH Constants */
#define IIS2DH_WHO_AM_I_VALUE       0x33
#define IIS2DH_SENSITIVITY_2G       1.0f    /* mg/LSB for ±2g */
#define IIS2DH_MG_TO_G              0.001f  /* Conversion factor */

/* === STTS22H Temperature Sensor === */
#define STTS22H_I2C_ADDR_GND        0x3F   /* ADDR = GND */
#define STTS22H_I2C_ADDR_VDD        0x38   /* ADDR = VDD */
#define STTS22H_DEFAULT_ADDR        STTS22H_I2C_ADDR_VDD

/* STTS22H Registers */
#define STTS22H_REG_WHO_AM_I        0x01
#define STTS22H_REG_TEMP_H_LIMIT    0x02
#define STTS22H_REG_TEMP_L_LIMIT    0x03
#define STTS22H_REG_CTRL            0x04
#define STTS22H_REG_STATUS          0x05
#define STTS22H_REG_TEMP_OUT_L      0x06
#define STTS22H_REG_TEMP_OUT_H      0x07

/* STTS22H Constants */
#define STTS22H_WHO_AM_I_VALUE      0xA0
#define STTS22H_TEMP_SENS           100.0f  /* LSB/°C */

/* Control bits */
#define STTS22H_ONE_SHOT            0x01
#define STTS22H_STATUS_BUSY         0x01
#define STTS22H_STATUS_OVER_TH      0x02
#define STTS22H_STATUS_UNDER_TL     0x04

/* CTRL register bit masks */
#define STTS22HTR_LOW_ODR_START    (1U << 7)
#define STTS22HTR_BDU              (1U << 6)
#define STTS22HTR_AVG1             (1U << 5)
#define STTS22HTR_AVG0             (1U << 4)
#define STTS22HTR_IF_ADD_INC       (1U << 3)
#define STTS22HTR_FREERUN          (1U << 2)
#define STTS22HTR_TIME_OUT_DIS     (1U << 1)
#define STTS22HTR_ONE_SHOT         (1U << 0)

/* Timing constants (ms) */
#define SENSORS_POWER_ON_DELAY      50
#define IIS2DH_STARTUP_TIME         10
#define STTS22H_CONVERSION_TIME     50

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Codici di errore sensori
 */
typedef enum {
    SENSORS_OK = 0,                /**< Operazione completata */
    SENSORS_ERROR = -1,            /**< Errore generico */
    SENSORS_ERROR_COMM = -2,       /**< Errore comunicazione I2C */
    SENSORS_ERROR_TIMEOUT = -3,    /**< Timeout operazione */
    SENSORS_ERROR_NOT_FOUND = -4,  /**< Sensore non trovato */
    SENSORS_ERROR_POWER = -5       /**< Errore alimentazione */
} sensors_error_t;

/**
 * @brief Dati inclinazione da accelerometro
 */
typedef struct {
    float tilt_x_deg;              /**< Inclinazione asse X in gradi */
    float tilt_y_deg;              /**< Inclinazione asse Y in gradi */
    int16_t raw_x;                 /**< Valore raw asse X */
    int16_t raw_y;                 /**< Valore raw asse Y */
    int16_t raw_z;                 /**< Valore raw asse Z */
    uint32_t timestamp;            /**< Timestamp lettura */
} sensors_tilt_data_t;

/**
 * @brief Dati temperatura
 */
typedef struct {
    float temperature_c;           /**< Temperatura in °C */
    bool over_threshold;           /**< Flag superamento soglia alta */
    bool under_threshold;          /**< Flag superamento soglia bassa */
    uint32_t timestamp;            /**< Timestamp lettura */
} sensors_temp_data_t;

/**
 * @brief Soglie temperatura per allarmi
 */
typedef struct {
    float high_threshold_c;        /**< Soglia alta in °C */
    float low_threshold_c;         /**< Soglia bassa in °C */
    bool enabled;                  /**< Abilita controllo soglie */
} sensors_temp_thresholds_t;

/**
 * @brief Dati tensione batteria
 */
typedef struct {
    float voltage_v;               /**< Tensione in Volt */
    uint32_t raw_adc;              /**< Valore ADC grezzo (0-4095) */
    uint32_t timestamp;            /**< Timestamp lettura */
} sensors_battery_data_t;

/**
 * @brief Handle dei sensori
 */
typedef struct {
    /* I2C */
    OrionI2C_t *i2c;              /**< Puntatore interfaccia I2C */

    /* Indirizzi */
    uint8_t accel_addr;           /**< Indirizzo I2C accelerometro */
    uint8_t temp_addr;            /**< Indirizzo I2C temperatura */

    /* Stato */
    bool initialized;             /**< Driver inizializzato */
    bool power_on;               /**< Alimentazione attiva */
    bool accel_found;            /**< Accelerometro trovato */
    bool temp_found;             /**< Sensore temp trovato */

    /* Configurazione */
    sensors_temp_thresholds_t temp_thresholds;  /**< Soglie temperatura */

    /* Ultimi valori letti */
    sensors_tilt_data_t last_tilt;
    sensors_temp_data_t last_temp;
    sensors_battery_data_t last_battery;  /**< Ultima lettura batteria */
} sensors_handle_t;

/* Exported functions --------------------------------------------------------*/

/* === Inizializzazione e controllo === */

/**
 * @brief Inizializza i sensori
 * @param handle Handle dei sensori
 * @param i2c Puntatore interfaccia I2C già inizializzata
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_Init(sensors_handle_t *handle, OrionI2C_t *i2c);

/**
 * @brief Deinizializza i sensori e spegne alimentazione
 * @param handle Handle dei sensori
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_DeInit(sensors_handle_t *handle);

/**
 * @brief Accende alimentazione sensori (VMEMS_EN)
 * @param handle Handle dei sensori
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_PowerOn(sensors_handle_t *handle);

/**
 * @brief Spegne alimentazione sensori
 * @param handle Handle dei sensori
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_PowerOff(sensors_handle_t *handle);

/* === Accelerometro IIS2DH === */

/**
 * @brief Legge l'inclinazione corrente
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_ReadTilt(sensors_handle_t *handle, sensors_tilt_data_t *data);

/**
 * @brief Verifica se c'è stata una variazione significativa di inclinazione
 * @param handle Handle dei sensori
 * @param threshold_deg Soglia in gradi per rilevare variazione
 * @return true se variazione rilevata
 */
bool Sensors_IsTiltChanged(sensors_handle_t *handle, float threshold_deg);

/* === Sensore temperatura STTS22H === */

/**
 * @brief Legge la temperatura corrente
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_ReadTemperature(sensors_handle_t *handle, sensors_temp_data_t *data);

/**
 * @brief Imposta le soglie di temperatura per allarmi
 * @param handle Handle dei sensori
 * @param high_c Soglia alta in °C
 * @param low_c Soglia bassa in °C
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_SetTemperatureThresholds(sensors_handle_t *handle,
                                                 float high_c, float low_c);

/**
 * @brief Verifica se la temperatura è fuori soglia
 * @param handle Handle dei sensori
 * @param over_high true se sopra soglia alta (output)
 * @param under_low true se sotto soglia bassa (output)
 * @return SENSORS_OK se successo
 */
sensors_error_t Sensors_CheckTemperatureAlarm(sensors_handle_t *handle,
                                              bool *over_high, bool *under_low);

/* === Utility === */

/**
 * @brief Verifica la presenza dei sensori sul bus I2C
 * @param handle Handle dei sensori
 * @return SENSORS_OK se entrambi trovati
 */
sensors_error_t Sensors_Detect(sensors_handle_t *handle);

/**
 * @brief Ottiene l'ultima lettura di inclinazione (senza nuova lettura)
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se disponibile
 */
sensors_error_t Sensors_GetLastTilt(const sensors_handle_t *handle,
                                    sensors_tilt_data_t *data);

/**
 * @brief Ottiene l'ultima lettura di temperatura (senza nuova lettura)
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se disponibile
 */
sensors_error_t Sensors_GetLastTemperature(const sensors_handle_t *handle,
                                           sensors_temp_data_t *data);

/* === Lettura tensione batteria === */

/**
 * @brief Legge la tensione della batteria
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se successo
 * @note La lettura viene effettuata tramite ADC1_IN6 (PA1)
 */
sensors_error_t Sensors_ReadBattery(sensors_handle_t *handle,
                                    sensors_battery_data_t *data);

/**
 * @brief Ottiene l'ultima lettura di tensione (senza nuova lettura)
 * @param handle Handle dei sensori
 * @param data Puntatore struttura dati (output)
 * @return SENSORS_OK se disponibile
 */
sensors_error_t Sensors_GetLastBattery(const sensors_handle_t *handle,
                                       sensors_battery_data_t *data);

#ifdef __cplusplus
}
#endif

#endif /* ORIONE_SENSORS_H */
