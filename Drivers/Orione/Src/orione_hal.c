/**
 * @file    orione_hal.c
 * @brief   Hardware Abstraction Layer per progetto ORIONE - Implementazione
 * @author  ORIONE Team
 * @version 2.1
 * @date    2024
 *
 * @details Implementazione completa con gestione alimentazione sensori MEMS
 *          tramite pin VMEMS_EN (PA15)
 *          NO LED, NO PULSANTI nel sistema
 *          PC0/PC1 sono LPUART1 per camera ESP32
 */

/* Includes ------------------------------------------------------------------*/
#include "orione_hal.h"
#include <stdio.h>
#include <stdarg.h>

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
#define UART_RX_TIMEOUT_MS      100
#define I2C_DEFAULT_TIMEOUT_MS  100

/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
static bool hal_initialized = false;

/* Private function prototypes -----------------------------------------------*/
static void Orion_GPIO_ConfigureModem(void);
static void Orion_GPIO_ConfigureSensorsPower(void);
static void Orion_GPIO_ConfigureCamera(void);

/* Exported functions --------------------------------------------------------*/

/**
 * @brief  Inizializza l'Hardware Abstraction Layer
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_HAL_Init(void)
{
    if (hal_initialized) {
        return HAL_OK;
    }

    /* Inizializza GPIO */
    if (Orion_GPIO_Init() != HAL_OK) {
        return HAL_ERROR;
    }

    /* Imposta stato iniziale modem */
    MDM_POWER_OFF();
    MDM_PWRKEY_LOW();

    /* Imposta stato iniziale alimentazione sensori MEMS */
    SENSORS_POWER_OFF();

    hal_initialized = true;

    return HAL_OK;
}

/* --- Gestione GPIO --- */

/**
 * @brief  Inizializza tutti i GPIO del sistema
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_GPIO_Init(void)
{
    /* Abilita clock per tutte le porte GPIO utilizzate */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* Configura pin controllo modem */
    Orion_GPIO_ConfigureModem();

    /* Configura pin alimentazione sensori MEMS (VMEMS_EN) */
    Orion_GPIO_ConfigureSensorsPower();

    /* Configura pin camera */
    Orion_GPIO_ConfigureCamera();

    return HAL_OK;
}

/**
 * @brief  Configura i pin di controllo del modem
 */
static void Orion_GPIO_ConfigureModem(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Pin di output */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    /* PWRKEY */
    GPIO_InitStruct.Pin = MDM_PWRKEY_PIN;
    HAL_GPIO_Init(MDM_PWRKEY_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(MDM_PWRKEY_PORT, MDM_PWRKEY_PIN, GPIO_PIN_RESET);

    /* PON */
    GPIO_InitStruct.Pin = MDM_PON_PIN;
    HAL_GPIO_Init(MDM_PON_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(MDM_PON_PORT, MDM_PON_PIN, GPIO_PIN_RESET);

    /* Pin di input */
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;

    /* STATUS */
    GPIO_InitStruct.Pin = MDM_STATUS_PIN;
    HAL_GPIO_Init(MDM_STATUS_PORT, &GPIO_InitStruct);

    /* RI (Ring Indicator) */
    GPIO_InitStruct.Pin = MDM_RI_PIN;
    HAL_GPIO_Init(MDM_RI_PORT, &GPIO_InitStruct);

    /* RTS (Request To Send) - se utilizzato */
    GPIO_InitStruct.Pin = MDM_RTS_PIN;
    HAL_GPIO_Init(MDM_RTS_PORT, &GPIO_InitStruct);

    /* CTS (Clear To Send) - se utilizzato */
    GPIO_InitStruct.Pin = MDM_CTS_PIN;
    HAL_GPIO_Init(MDM_CTS_PORT, &GPIO_InitStruct);

    /* PWRMON (Power Monitor) - se utilizzato */
    GPIO_InitStruct.Pin = MDM_PWRMON_PIN;
    HAL_GPIO_Init(MDM_PWRMON_PORT, &GPIO_InitStruct);
}

/**
 * @brief  Configura il pin di alimentazione sensori MEMS (VMEMS_EN)
 * @note   VMEMS_EN = PA15 controlla l'alimentazione di IIS2DH e STTS22H
 */
static void Orion_GPIO_ConfigureSensorsPower(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* VMEMS_EN (PA15) - Output push-pull per controllo alimentazione sensori MEMS */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Pin = VMEMS_EN_PIN;  // GPIO_PIN_15
    HAL_GPIO_Init(VMEMS_EN_PORT, &GPIO_InitStruct);  // GPIOA

    /* Inizialmente spegni alimentazione sensori per risparmio energetico */
    HAL_GPIO_WritePin(VMEMS_EN_PORT, VMEMS_EN_PIN, GPIO_PIN_RESET);
}

/**
 * @brief  Configura i pin della camera ESP32
 * @note   PC0 = CAM_LPUART1_RX, PC1 = CAM_LPUART1_TX (configurati da CubeMX)
 *         PB0/PB1 e PC2-PC7 sono dati camera
 *         PC9 = HREF, PA12 = RST
 */
static void Orion_GPIO_ConfigureCamera(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Pin dati camera (input) - Solo PB0/PB1 e PC2-PC7 */
    /* PC0/PC1 sono ora LPUART1 per comunicazione con ESP32 */
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;

    /* D0-D1 su PORTB */
    GPIO_InitStruct.Pin = CAM_D0_PIN | CAM_D1_PIN;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* D2-D7 su PORTC (PC2-PC7) */
    GPIO_InitStruct.Pin = CAM_D2_PIN | CAM_D3_PIN | CAM_D4_PIN |
                         CAM_D5_PIN | CAM_D6_PIN | CAM_D7_PIN;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* HREF (PC9) */
    GPIO_InitStruct.Pin = CAM_HREF_PIN;
    HAL_GPIO_Init(CAM_HREF_PORT, &GPIO_InitStruct);

    /* RST (PA12) - output */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pin = CAM_RST_PIN;
    HAL_GPIO_Init(CAM_RST_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(CAM_RST_PORT, CAM_RST_PIN, GPIO_PIN_RESET);

    /* NOTA: PC0 (CAM_LPUART1_RX) e PC1 (CAM_LPUART1_TX)
     * sono configurati come LPUART1 da CubeMX per comunicazione seriale con ESP32 */
}

/* --- Gestione UART --- */

/**
 * @brief  Inizializza una struttura UART
 * @param  uart: puntatore alla struttura OrionUART_t
 * @param  huart: handle HAL UART
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_UART_Init(OrionUART_t *uart, UART_HandleTypeDef *huart)
{
    if (uart == NULL || huart == NULL) {
        return HAL_ERROR;
    }

    uart->huart = huart;
    uart->rx_index = 0;
    uart->rx_complete = false;
    uart->last_rx_time = 0;
    memset(uart->rx_buffer, 0, UART_BUFFER_SIZE);

    return HAL_OK;
}

/**
 * @brief  Invia dati via UART
 * @param  uart: struttura UART
 * @param  data: dati da inviare
 * @param  len: lunghezza dati
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_UART_Send(OrionUART_t *uart, const uint8_t *data, uint16_t len)
{
    if (uart == NULL || uart->huart == NULL || data == NULL || len == 0) {
        return HAL_ERROR;
    }

    return HAL_UART_Transmit(uart->huart, (uint8_t*)data, len, HAL_MAX_DELAY);
}

/**
 * @brief  Invia stringa via UART
 * @param  uart: struttura UART
 * @param  str: stringa da inviare
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_UART_SendString(OrionUART_t *uart, const char *str)
{
    if (uart == NULL || str == NULL) {
        return HAL_ERROR;
    }

    return Orion_UART_Send(uart, (const uint8_t*)str, strlen(str));
}

/**
 * @brief  Riceve dati via UART
 * @param  uart: struttura UART
 * @param  data: buffer per dati ricevuti
 * @param  len: lunghezza da ricevere
 * @param  timeout: timeout in ms
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_UART_Receive(OrionUART_t *uart, uint8_t *data, uint16_t len, uint32_t timeout)
{
    if (uart == NULL || uart->huart == NULL || data == NULL || len == 0) {
        return HAL_ERROR;
    }

    return HAL_UART_Receive(uart->huart, data, len, timeout);
}

/**
 * @brief  Riceve una linea terminata da \n o \r\n
 * @param  uart: struttura UART
 * @param  buffer: buffer per stringa ricevuta
 * @param  max_len: lunghezza massima
 * @param  timeout: timeout in ms
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_UART_ReceiveLine(OrionUART_t *uart, char *buffer, uint16_t max_len, uint32_t timeout)
{
    if (uart == NULL || buffer == NULL || max_len == 0) {
        return HAL_ERROR;
    }

    uint32_t start_tick = HAL_GetTick();
    uint16_t index = 0;
    uint8_t byte;

    while (index < max_len - 1) {
        if ((HAL_GetTick() - start_tick) > timeout) {
            return HAL_TIMEOUT;
        }

        if (HAL_UART_Receive(uart->huart, &byte, 1, 1) == HAL_OK) {
            if (byte == '\n' || byte == '\r') {
                buffer[index] = '\0';
                return HAL_OK;
            }
            buffer[index++] = byte;
        }
    }

    buffer[index] = '\0';
    return HAL_OK;
}

/**
 * @brief  Pulisce il buffer di ricezione
 * @param  uart: struttura UART
 */
void Orion_UART_Clear(OrionUART_t *uart)
{
    if (uart != NULL) {
    	while(Orion_UART_DataAvailable(uart))
    	{
    		uint8_t dummy = 0;
    		Orion_UART_Receive(uart,&dummy,1,100);
    		HAL_Delay(10);
    	}
        uart->rx_index = 0;
        uart->rx_complete = false;
        memset(uart->rx_buffer, 0, UART_BUFFER_SIZE);
    }
}

/**
 * @brief  Verifica se ci sono dati disponibili
 * @param  uart: struttura UART
 * @retval true se ci sono dati, false altrimenti
 */
bool Orion_UART_DataAvailable(OrionUART_t *uart)
{
    if (uart == NULL || uart->huart == NULL) {
        return false;
    }

    return __HAL_UART_GET_FLAG(uart->huart, UART_FLAG_RXNE);
}

/* --- Gestione I2C --- */

/**
 * @brief  Inizializza una struttura I2C
 * @param  i2c: puntatore alla struttura OrionI2C_t
 * @param  hi2c: handle HAL I2C
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_I2C_Init(OrionI2C_t *i2c, I2C_HandleTypeDef *hi2c)
{
    if (i2c == NULL || hi2c == NULL) {
        return HAL_ERROR;
    }

    i2c->hi2c = hi2c;
    i2c->timeout = I2C_DEFAULT_TIMEOUT_MS;
    i2c->last_error = 0;

    return HAL_OK;
}

/**
 * @brief  Scrive dati su dispositivo I2C
 * @param  i2c: struttura I2C
 * @param  dev_addr: indirizzo dispositivo (7-bit)
 * @param  reg_addr: indirizzo registro
 * @param  data: dati da scrivere
 * @param  len: lunghezza dati
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_I2C_Write(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr,
                                   const uint8_t *data, uint16_t len)
{
    if (i2c == NULL || i2c->hi2c == NULL || data == NULL) {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Write(i2c->hi2c, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT,
                             (uint8_t*)data, len, i2c->timeout);
}

/**
 * @brief  Legge dati da dispositivo I2C
 * @param  i2c: struttura I2C
 * @param  dev_addr: indirizzo dispositivo (7-bit)
 * @param  reg_addr: indirizzo registro
 * @param  data: buffer per dati letti
 * @param  len: lunghezza da leggere
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_I2C_Read(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr,
                                  uint8_t *data, uint16_t len)
{
    if (i2c == NULL || i2c->hi2c == NULL || data == NULL) {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Read(i2c->hi2c, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT,
                            data, len, i2c->timeout);
}

/**
 * @brief  Scrive un byte su dispositivo I2C
 * @param  i2c: struttura I2C
 * @param  dev_addr: indirizzo dispositivo (7-bit)
 * @param  reg_addr: indirizzo registro
 * @param  data: byte da scrivere
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_I2C_WriteByte(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr, uint8_t data)
{
    return Orion_I2C_Write(i2c, dev_addr, reg_addr, &data, 1);
}

/**
 * @brief  Legge un byte da dispositivo I2C
 * @param  i2c: struttura I2C
 * @param  dev_addr: indirizzo dispositivo (7-bit)
 * @param  reg_addr: indirizzo registro
 * @param  data: puntatore per byte letto
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_I2C_ReadByte(OrionI2C_t *i2c, uint8_t dev_addr, uint8_t reg_addr, uint8_t *data)
{
    return Orion_I2C_Read(i2c, dev_addr, reg_addr, data, 1);
}

/**
 * @brief  Verifica se un dispositivo I2C è pronto
 * @param  i2c: struttura I2C
 * @param  dev_addr: indirizzo dispositivo (7-bit)
 * @retval true se pronto, false altrimenti
 */
bool Orion_I2C_IsDeviceReady(OrionI2C_t *i2c, uint8_t dev_addr)
{
    if (i2c == NULL || i2c->hi2c == NULL) {
        return false;
    }

    return HAL_I2C_IsDeviceReady(i2c->hi2c, dev_addr << 1, 3, i2c->timeout) == HAL_OK;
}

/* --- Gestione ADC --- */

/**
 * @brief  Legge il valore ADC dal pin batteria (PA1 - ADC1_IN6)
 * @param  adc_value: Puntatore dove salvare il valore ADC letto
 * @retval HAL_StatusTypeDef
 */
HAL_StatusTypeDef Orion_ADC_ReadBattery(uint32_t *adc_value)
{
    if (adc_value == NULL) {
        return HAL_ERROR;
    }

    /* Avvia conversione ADC */
    if (HAL_ADC_Start(&hadc1) != HAL_OK) {
        return HAL_ERROR;
    }

    /* Attendi fine conversione (timeout 10ms) */
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return HAL_ERROR;
    }

    /* Leggi valore convertito */
    *adc_value = HAL_ADC_GetValue(&hadc1);

    /* Ferma ADC */
    HAL_ADC_Stop(&hadc1);

    return HAL_OK;
}

/**
 * @brief  Converte il valore ADC grezzo in tensione della batteria
 * @param  adc_value: Valore ADC grezzo (0-4095)
 * @retval Tensione in Volt (float)
 * @note   Formula di conversione da calibrare con coefficienti reali
 *         Attualmente usa Vref = 3.3V e risoluzione 12-bit
 */
float Orion_ADC_ConvertToVoltage(uint32_t adc_value)
{
    /* TODO: Inserire qui i coefficienti di conversione reali forniti dall'utente
     *
     * Esempio generico (da sostituire):
     * - ADC a 12-bit: 0-4095
     * - Vref = 3.3V
     * - Se c'è un partitore resistivo, bisogna moltiplicare per il fattore di scala
     *
     * Formula base: V = (adc_value / 4095.0f) * Vref * fattore_partitore
     */

    const float ADC_RESOLUTION = 4095.0f;  /* 12-bit ADC */
    const float VREF = 3.3f;               /* Tensione di riferimento ADC */

    /* PLACEHOLDER: Sostituire con la formula corretta quando disponibili i coefficienti */
    float voltage = (adc_value / ADC_RESOLUTION) * VREF;

    /* Se c'è un partitore resistivo, moltiplicare per il fattore:
     * float voltage = ((adc_value / ADC_RESOLUTION) * VREF) * fattore_partitore;
     * Esempio: fattore_partitore = (R1 + R2) / R2
     */

    return voltage;
}

/* --- Gestione Timer e Delay --- */

/**
 * @brief  Delay in millisecondi
 * @param  milliseconds: millisecondi da attendere
 */
void Orion_Delay_ms(uint32_t milliseconds)
{
    HAL_Delay(milliseconds);
}

/**
 * @brief  Delay in microsecondi (approssimato)
 * @param  microseconds: microsecondi da attendere
 * @note   Per STM32L4, usa cicli NOP calibrati
 */
void Orion_Delay_us(uint32_t microseconds)
{
    /* Per STM32L4 a 80MHz, calibrato empiricamente */
    /* Ogni iterazione del loop impiega circa 1us a 80MHz */
    uint32_t count = microseconds * (SystemCoreClock / 4000000U);
    while(count--) {
        __NOP();
    }
}

/**
 * @brief  Ottiene il tick di sistema corrente
 * @retval Tick corrente in ms
 */
uint32_t Orion_GetTick(void)
{
    return HAL_GetTick();
}

/**
 * @brief  Calcola il tempo trascorso
 * @param  start_tick: tick di partenza
 * @retval Tempo trascorso in ms
 */
uint32_t Orion_GetElapsedTime(uint32_t start_tick)
{
    return HAL_GetTick() - start_tick;
}

/* --- Gestione Power e Sleep --- */

/**
 * @brief  Entra in modalità sleep
 */
void Orion_EnterSleepMode(void)
{
    HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);
}

/**
 * @brief  Entra in modalità stop
 */
void Orion_EnterStopMode(void)
{
    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
}

/**
 * @brief  Reset del sistema
 */
void Orion_SystemReset(void)
{
    NVIC_SystemReset();
}

/* --- Utilità di Debug --- */

/**
 * @brief  Stampa debug su UART1
 * @param  format: stringa di formato stile printf
 * @note   Richiede che DEBUG_ENABLED sia definito in app_config.h
 */
void Orion_Debug_Print(const char *format, ...)
{
    #ifdef DEBUG_ENABLED
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    HAL_UART_Transmit(&huart1, (uint8_t*)buffer, strlen(buffer), HAL_MAX_DELAY);
    #else
    /* Debug disabilitato - non fare nulla */
    (void)format;
    #endif
}

/**
 * @brief  Stampa dati in formato esadecimale
 * @param  data: dati da stampare
 * @param  len: lunghezza dati
 */
void Orion_Debug_PrintHex(const uint8_t *data, uint16_t len)
{
    #ifdef DEBUG_ENABLED
    char buffer[8];

    for (uint16_t i = 0; i < len; i++) {
        snprintf(buffer, sizeof(buffer), "%02X ", data[i]);
        HAL_UART_Transmit(&huart1, (uint8_t*)buffer, strlen(buffer), HAL_MAX_DELAY);

        if ((i + 1) % 16 == 0) {
            HAL_UART_Transmit(&huart1, (uint8_t*)"\r\n", 2, HAL_MAX_DELAY);
        }
    }

    if (len % 16 != 0) {
        HAL_UART_Transmit(&huart1, (uint8_t*)"\r\n", 2, HAL_MAX_DELAY);
    }
    #else
    /* Debug disabilitato */
    (void)data;
    (void)len;
    #endif
}

/**
 * @brief  Gestione assert falliti
 * @param  file: nome del file
 * @param  line: numero di linea
 */
void Orion_Assert_Failed(const char *file, uint32_t line)
{
    #ifdef DEBUG_ENABLED
    Orion_Debug_Print("ASSERT FAILED: %s:%lu\r\n", file, line);
    #else
    (void)file;
    (void)line;
    #endif

    /* Disabilita interrupt per evitare ulteriori problemi */
    __disable_irq();

    /* Loop infinito in caso di assert */
    while (1) {
        __NOP();
    }
}

/* --- Gestione Interrupt --- */

/**
 * @brief  Abilita tutti gli interrupt
 */
void Orion_EnableInterrupts(void)
{
    __enable_irq();
}

/**
 * @brief  Disabilita tutti gli interrupt
 */
void Orion_DisableInterrupts(void)
{
    __disable_irq();
}

/* End of file ---------------------------------------------------------------*/
