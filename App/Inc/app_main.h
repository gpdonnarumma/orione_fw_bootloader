/**
 * @file    app_main.h
 * @brief   Header dell'applicazione principale sistema ORIONE GPS Tracker
 * @version 2.0
 * @date    2024
 *
 * Definizioni e prototipi per il modulo principale dell'applicazione.
 * NOTA: Le definizioni dei tipi sono in app_types.h
 */

#ifndef APP_MAIN_H
#define APP_MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* ==================================================================== */
/*                              INCLUDES                               */
/* ==================================================================== */

#include "app_config.h"
#include "app_types.h"  // Contiene tutte le definizioni di tipi, enum e struct
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* ==================================================================== */
/*                              DEFINES                                */
/* ==================================================================== */

// Versione firmware - NOTA: potrebbe essere in conflitto con app_config.h
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION        "2.0.0"
#endif

#ifndef HARDWARE_VERSION
#define HARDWARE_VERSION        "ORIONEGP-V02"
#endif

// Configurazione PIN GPIO - Solo se non già definiti
#ifndef LED_STATUS_PIN
#define LED_STATUS_PIN          GPIO_PIN_8
#define LED_STATUS_PORT         GPIOC
#endif

#ifndef LED_ERROR_PIN
#define LED_ERROR_PIN           GPIO_PIN_9
#define LED_ERROR_PORT          GPIOC
#endif

#ifndef USER_BUTTON_PIN
#define USER_BUTTON_PIN         GPIO_PIN_13
#define USER_BUTTON_PORT        GPIOC
#endif

#ifndef VMEMS_EN_PIN
#define VMEMS_EN_PIN            GPIO_PIN_4
#define VMEMS_EN_PORT           GPIOA
#endif

// Configurazione Task - Solo se non già definiti in app_config.h
#ifndef TASK_MAIN_STACK
#define TASK_MAIN_STACK         512
#endif

#ifndef TASK_MODES_STACK
#define TASK_MODES_STACK        512
#endif

#ifndef TASK_SENSORS_STACK
#define TASK_SENSORS_STACK      384
#endif

#ifndef TASK_COMM_STACK
#define TASK_COMM_STACK         512
#endif

#ifndef TASK_MENU_STACK
#define TASK_MENU_STACK         256
#endif

// Priorità Task - Solo se non già definiti in app_config.h
#ifndef TASK_PRIO_MAIN
#define TASK_PRIO_MAIN          3
#endif

#ifndef TASK_PRIO_MODES
#define TASK_PRIO_MODES         2
#endif

#ifndef TASK_PRIO_SENSORS
#define TASK_PRIO_SENSORS       2
#endif

#ifndef TASK_PRIO_COMM
#define TASK_PRIO_COMM          2
#endif

#ifndef TASK_PRIO_MENU
#define TASK_PRIO_MENU          1
#endif

// Timeout generali
#ifndef SYSTEM_BOOT_TIMEOUT_MS
#define SYSTEM_BOOT_TIMEOUT_MS  10000
#endif

#ifndef SYSTEM_WATCHDOG_MS
#define SYSTEM_WATCHDOG_MS      30000
#endif

// Soglie operative - Solo se non già definiti in app_config.h
#ifndef INCLINATION_THRESHOLD
#define INCLINATION_THRESHOLD   15.0f  // gradi
#endif

#ifndef VIBRATION_THRESHOLD
#define VIBRATION_THRESHOLD     0.1f   // g
#endif

#ifndef TEMP_ALARM_HIGH
#define TEMP_ALARM_HIGH         50.0f  // °C
#endif

#ifndef TEMP_ALARM_LOW
#define TEMP_ALARM_LOW          -10.0f // °C
#endif

#ifndef GPS_MIN_HDOP
#define GPS_MIN_HDOP            2.0f
#endif

#ifndef GPS_MIN_SATELLITES
#define GPS_MIN_SATELLITES     4
#endif

// Configurazione SIM - Solo se non già definita in app_config.h
#ifndef SIM_PIN
#define SIM_PIN                 ""
#endif

#ifndef SIM_APN
#define SIM_APN                 "internet.it"
#endif

// Debug - Solo se non già definito in app_config.h
#ifndef DEBUG_ENABLED
#define DEBUG_ENABLED           true
#endif

#ifndef DEBUG_UART_BAUDRATE
#define DEBUG_UART_BAUDRATE     115200
#endif

/* ==================================================================== */
/*                       VARIABILI GLOBALI ESTERNE                     */
/* ==================================================================== */

// Handle periferiche (definiti in main.c)
extern UART_HandleTypeDef huart1;  // Debug/Menu
extern UART_HandleTypeDef huart2;  // GNSS
extern UART_HandleTypeDef huart3;  // Modem
extern UART_HandleTypeDef hlpuart1;  // Camera
extern I2C_HandleTypeDef hi2c1;    // Sensori
//extern SPI_HandleTypeDef hspi1;    // Espansione futura
extern ADC_HandleTypeDef hadc1;    // Batteria
extern RTC_HandleTypeDef hrtc;     // Real Time Clock
extern TIM_HandleTypeDef htim2;    // Timer generale

/* ==================================================================== */
/*                          PROTOTIPI FUNZIONI                         */
/* ==================================================================== */

/**
 * @brief Inizializza l'applicazione principale
 * @return APP_OK se successo
 */
app_status_t App_Init(void);

/**
 * @brief Avvia l'applicazione e lo scheduler FreeRTOS
 * @note Questa funzione non ritorna
 */
void App_Start(void);

/**
 * @brief Crea i task FreeRTOS
 */
void App_CreateTasks(void);

/**
 * @brief Carica configurazione di default
 * @return APP_OK se successo
 */
app_status_t App_LoadDefaultConfig(void);

/**
 * @brief Salva configurazione in EEPROM/Flash
 * @return APP_OK se successo
 */
app_status_t App_SaveConfig(void);

/**
 * @brief Ottiene lo stato corrente dell'applicazione
 * @return Puntatore allo stato (read-only)
 */
app_state_t* App_GetState(void);

/**
 * @brief Ottiene la configurazione sistema
 * @return Puntatore alla configurazione
 */
system_config_t* App_GetConfig(void);

/**
 * @brief Imposta nuovo stato sistema
 * @param new_state Nuovo stato
 * @return APP_OK se transizione valida
 */
app_status_t App_SetSystemState(system_state_t new_state);

/**
 * @brief Invia evento al sistema
 * @param event Evento da processare
 * @return APP_OK se evento inviato
 */
app_status_t App_SendEvent(system_event_t event);

/**
 * @brief Gestisce interrupt sensori
 */
void App_HandleSensorInterrupt(void);

/**
 * @brief Gestisce allarme RTC
 */
void App_HandleRtcAlarm(void);

/**
 * @brief Gestisce wakeup RTC
 */
void App_HandleRtcWakeup(void);

/**
 * @brief Task principale applicazione
 * @param argument Parametro task (non usato)
 */
void App_MainTask(void *argument);

/**
 * @brief Funzione di gestione errori critici
 * @note Questa funzione non ritorna
 */
void Error_Handler(void);

/**
 * @brief Funzione di assert per debug
 * @param file Nome del file
 * @param line Numero di linea
 */
void assert_failed(uint8_t *file, uint32_t line);

#ifdef __cplusplus
}
#endif

#endif /* APP_MAIN_H */
