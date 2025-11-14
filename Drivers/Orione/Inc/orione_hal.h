/**
 * @file    orione_hal.h
 * @brief   Hardware Abstraction Layer per progetto ORIONE
 * @author  ORIONE Team
 * @version 2.1
 * @date    2024
 *
 * @details Wrapper per semplificare l'accesso alle periferiche STM32
 *          Fornisce interfacce unificate per GPIO, UART, I2C
 *          Include gestione alimentazione sensori MEMS
 *          NO LED, NO PULSANTI nel sistema
 *          PC0/PC1 sono LPUART1 per comunicazione con camera ESP32
 */

#ifndef ORIONE_HAL_H
#define ORIONE_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"
#include "app_config.h"
#include "app_types.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Exported types ------------------------------------------------------------*/
#define UART_BUFFER_SIZE 255

/**
 * @brief Struttura per gestione UART semplificata
 */
typedef struct {
    UART_HandleTypeDef *huart;
    uint8_t rx_buffer[UART_BUFFER_SIZE];
    uint16_t rx_index;
    bool rx_complete;
    uint32_t last_rx_time;
} OrionUART_t;

/**
 * @brief Struttura per gestione I2C semplificata
 */
typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint32_t timeout;
    uint8_t last_error;
} OrionI2C_t;

/* Exported constants --------------------------------------------------------*/

/* === Modem Control Pin Definitions === */
#define MDM_PWRKEY_PORT     GPIOC    // Power Key (enable/disable modem)
#define MDM_PWRKEY_PIN      GPIO_PIN_10

#define MDM_PON_PORT        GPIOB    // Power On control
#define MDM_PON_PIN         GPIO_PIN_7

#define MDM_STATUS_PORT     GPIOB    // Modem status indicator
#define MDM_STATUS_PIN      GPIO_PIN_6

#define MDM_PWRMON_PORT     GPIOB    // Power Monitor (optional)
#define MDM_PWRMON_PIN      GPIO_PIN_2

#define MDM_RI_PORT         GPIOC    // Ring Indicator
#define MDM_RI_PIN          GPIO_PIN_11

#define MDM_RTS_PORT        GPIOB    // Request To Send
#define MDM_RTS_PIN         GPIO_PIN_4

#define MDM_CTS_PORT        GPIOB    // Clear To Send
#define MDM_CTS_PIN         GPIO_PIN_5

/* === Sensors Power Pin === */
#ifndef VMEMS_EN_PIN
	#define VMEMS_EN_PIN        GPIO_PIN_15
	#define VMEMS_EN_PORT       GPIOA
#endif

/* === Camera Data Pins === */
/* NOTA: PC0 e PC1 sono LPUART1_RX/TX per comunicazione con ESP32, NON sono dati camera */
#define CAM_D0_PIN          GPIO_PIN_0   /* PB0 */
#define CAM_D0_PORT         GPIOB
#define CAM_D1_PIN          GPIO_PIN_1   /* PB1 */
#define CAM_D1_PORT         GPIOB
#define CAM_D2_PIN          GPIO_PIN_2   /* PC2 */
#define CAM_D2_PORT         GPIOC
#define CAM_D3_PIN          GPIO_PIN_3   /* PC3 */
#define CAM_D3_PORT         GPIOC
#define CAM_D4_PIN          GPIO_PIN_4   /* PC4 */
#define CAM_D4_PORT         GPIOC
#define CAM_D5_PIN          GPIO_PIN_5   /* PC5 */
#define CAM_D5_PORT         GPIOC
#define CAM_D6_PIN          GPIO_PIN_6   /* PC6 */
#define CAM_D6_PORT         GPIOC
#define CAM_D7_PIN          GPIO_PIN_7   /* PC7 */
#define CAM_D7_PORT         GPIOC

/* === Camera Control Pins === */
#define CAM_HREF_PIN        GPIO_PIN_9   /* PC9 */
#define CAM_HREF_PORT       GPIOC
#define CAM_RST_PIN         GPIO_PIN_12  /* PA12 */
#define CAM_RST_PORT        GPIOA

/* === Camera UART pins (configurati da CubeMX come LPUART1) === */
#define CAM_LPUART_RX_PIN   GPIO_PIN_0   /* PC0 - LPUART1_RX */
#define CAM_LPUART_RX_PORT  GPIOC
#define CAM_LPUART_TX_PIN   GPIO_PIN_1   /* PC1 - LPUART1_TX */
#define CAM_LPUART_TX_PORT  GPIOC

/* Exported macro ------------------------------------------------------------*/

/* === Macro per controllo modem === */
#define MDM_POWER_ON()      HAL_GPIO_WritePin(MDM_PON_PORT, MDM_PON_PIN, GPIO_PIN_SET)
#define MDM_POWER_OFF()     HAL_GPIO_WritePin(MDM_PON_PORT, MDM_PON_PIN, GPIO_PIN_RESET)
#define MDM_PWRKEY_HIGH()   HAL_GPIO_WritePin(MDM_PWRKEY_PORT, MDM_PWRKEY_PIN, GPIO_PIN_SET)
#define MDM_PWRKEY_LOW()    HAL_GPIO_WritePin(MDM_PWRKEY_PORT, MDM_PWRKEY_PIN, GPIO_PIN_RESET)
#define MDM_IS_ON()         (HAL_GPIO_ReadPin(MDM_STATUS_PORT, MDM_STATUS_PIN) == GPIO_PIN_SET)

/* === Macro per controllo alimentazione sensori === */
#define SENSORS_POWER_ON()  HAL_GPIO_WritePin(VMEMS_EN_PORT, VMEMS_EN_PIN, GPIO_PIN_SET)
#define SENSORS_POWER_OFF() HAL_GPIO_WritePin(VMEMS_EN_PORT, VMEMS_EN_PIN, GPIO_PIN_RESET)
#define SENSORS_IS_ON()     (HAL_GPIO_ReadPin(VMEMS_EN_PORT, VMEMS_EN_PIN) == GPIO_PIN_SET)

/* === Macro per controllo antenna GPS === */
#define GPS_LNA_POWER_ON()  HAL_GPIO_WritePin(GPS_LNA_EN_GPIO_Port, GPS_LNA_EN_Pin, GPIO_PIN_SET)
#define GPS_LNA_POWER_OFF() HAL_GPIO_WritePin(GPS_LNA_EN_GPIO_Port, GPS_LNA_EN_Pin, GPIO_PIN_RESET)
#define GPS_LNA_IS_ON()     (HAL_GPIO_ReadPin(GPS_LNA_EN_GPIO_Port, GPS_LNA_EN_Pin) == GPIO_PIN_SET)

/* === Macro per controllo camera === */
#define CAM_RESET_HIGH()    HAL_GPIO_WritePin(CAM_RST_PORT, CAM_RST_PIN, GPIO_PIN_SET)
#define CAM_RESET_LOW()     HAL_GPIO_WritePin(CAM_RST_PORT, CAM_RST_PIN, GPIO_PIN_RESET)

/* Exported functions prototypes ---------------------------------------------*/

/* --- Inizializzazione generale --- */
HAL_StatusTypeDef Orion_HAL_Init(void);

/* --- Gestione GPIO --- */
HAL_StatusTypeDef Orion_GPIO_Init(void);

/* --- Gestione UART --- */
HAL_StatusTypeDef Orion_UART_Init(OrionUART_t *uart, UART_HandleTypeDef *huart);
HAL_StatusTypeDef Orion_UART_Send(OrionUART_t *uart, const uint8_t *data, uint16_t len);
HAL_StatusTypeDef Orion_UART_SendString(OrionUART_t *uart, const char *str);
HAL_StatusTypeDef Orion_UART_Receive(OrionUART_t *uart, uint8_t *data, uint16_t len, uint32_t timeout);
HAL_StatusTypeDef Orion_UART_ReceiveLine(OrionUART_t *uart, char *buffer, uint16_t max_len, uint32_t timeout);
void Orion_UART_Clear(OrionUART_t *uart);
bool Orion_UART_DataAvailable(OrionUART_t *uart);

/* --- Gestione I2C --- */
HAL_StatusTypeDef Orion_I2C_Init(OrionI2C_t *i2c, I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef Orion_I2C_Write(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr,
                                   const uint8_t *data, uint16_t len);
HAL_StatusTypeDef Orion_I2C_Read(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr,
                                  uint8_t *data, uint16_t len);
HAL_StatusTypeDef Orion_I2C_WriteByte(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr, uint8_t data);
HAL_StatusTypeDef Orion_I2C_ReadByte(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr, uint8_t *data);
bool Orion_I2C_IsDeviceReady(OrionI2C_t *i2c, uint8_t dev_addr);

/* --- Gestione ADC --- */
HAL_StatusTypeDef Orion_ADC_ReadBattery(uint32_t *adc_value);
float Orion_ADC_ConvertToVoltage(uint32_t adc_value);

/* --- Gestione Timer e Delay --- */
void Orion_Delay_ms(uint32_t milliseconds);
void Orion_Delay_us(uint32_t microseconds);
uint32_t Orion_GetTick(void);
uint32_t Orion_GetElapsedTime(uint32_t start_tick);

/* --- Gestione Power e Sleep --- */
void Orion_EnterSleepMode(void);
void Orion_EnterStopMode(void);
void Orion_SystemReset(void);

/* --- Utilità di Debug --- */
void Orion_Debug_Print(const char *format, ...);
void Orion_Debug_PrintHex(const uint8_t *data, uint16_t len);
void Orion_Assert_Failed(const char *file, uint32_t line);

/* --- Gestione Interrupt --- */
void Orion_EnableInterrupts(void);
void Orion_DisableInterrupts(void);

/* Exported variables --------------------------------------------------------*/

/* Handle globali per periferiche (definiti in main.c) */
extern UART_HandleTypeDef huart1;   // Debug - usato in Orion_Debug_Print
extern UART_HandleTypeDef huart2;   // GPS
extern UART_HandleTypeDef huart5;   // Modem
extern UART_HandleTypeDef hlpuart1; // Camera ESP32 (PC0/PC1)
extern I2C_HandleTypeDef hi2c1;     // Sensori
extern ADC_HandleTypeDef hadc1;     // ADC
extern RTC_HandleTypeDef hrtc;      // RTC
extern TIM_HandleTypeDef htim1;     // PWM
extern TIM_HandleTypeDef htim8;     // Input Capture
extern TIM_HandleTypeDef htim15;    // General Purpose

#ifdef __cplusplus
}
#endif

#endif /* ORIONE_HAL_H */
