/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body - ORIONE GPS Tracker v2.0
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
// App layer
#include "app_main.h"
#include "app_config.h"
#include "app_types.h"
#include "app_modes.h"
#include "app_menu.h"
#include "app_comm.h"

// HAL wrapper
#include "orione_hal.h"
#include "orione_sensors.h"
#include "orione_modem.h"
#include "orione_gnss.h"
#include "orione_camera.h"

// Boot config and OTA
#include "boot_config.h"
#include "app_ota.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Private defines -----------------------------------------------------------*/
#define TEST_ENDPOINT_URL    "https://www.beesmart.cloud/oe/orione/data.php"
#define TEST_APN             "iot.windtre"      // Configurare con il proprio APN
#define TEST_APN_USER        ""                 // Username se richiesto
#define TEST_APN_PASS        ""                 // Password se richiesta
#define GPS_FIX_TIMEOUT      60000              // 60 secondi per acquisire fix

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef hlpuart1;
UART_HandleTypeDef huart5;
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

QSPI_HandleTypeDef hqspi;

RTC_HandleTypeDef hrtc;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim8;
TIM_HandleTypeDef htim15;

osThreadId defaultTaskHandle;
/* USER CODE BEGIN PV */
/* Handle wrapper HAL ORIONE */
static OrionUART_t debug_uart;
static OrionUART_t modem_uart;
static OrionI2C_t sensors_i2c;

/* Handle driver ORIONE */
static sensors_handle_t sensors_handle;
static modem_handle_t modem_handle;
static gnss_handle_t gnss_handle;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_QUADSPI_Init(void);
static void MX_UART5_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_RTC_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM8_Init(void);
static void MX_TIM15_Init(void);
static void MX_LPUART1_UART_Init(void);
void StartDefaultTask(void const * argument);

/* USER CODE BEGIN PFP */
void Debug_Printf(const char *format, ...);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void Test_Init(void);
static void Test_Sensors(void);
static void Test_Modem(void);
static void Test_GPS(void);


/**
 * @brief Debug print function (global for all modules)
 */
void Debug_Printf(const char *format, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    HAL_UART_Transmit(&huart1, (uint8_t*)buffer, strlen(buffer), 100);
}



/**
 * @brief  Inizializza tutti i driver
 */
static void Test_Init(void)
{
    HAL_StatusTypeDef hal_status;
    sensors_error_t sens_err;
    modem_error_t modem_err;
    gnss_error_t gnss_err;

    /* Inizializza GPIO control (alimentazioni, reset, ecc.) */
    hal_status = Orion_HAL_Init();
    if (hal_status != HAL_OK) {
        Debug_Printf("[ERROR] Orion HAL Init fallito\r\n");
        Error_Handler();
    }

    /* Inizializza wrapper UART debug */
    hal_status = Orion_UART_Init(&debug_uart, &huart1);
    if (hal_status != HAL_OK) {
        Debug_Printf("[ERROR] Debug UART Init fallito\r\n");
        Error_Handler();
    }

    /* Inizializza wrapper UART modem */
    hal_status = Orion_UART_Init(&modem_uart, &huart5);
    if (hal_status != HAL_OK) {
        Debug_Printf("[ERROR] Modem UART Init fallito\r\n");
        Error_Handler();
    }

    /* Inizializza wrapper I2C sensori */
    hal_status = Orion_I2C_Init(&sensors_i2c, &hi2c1);
    if (hal_status != HAL_OK) {
        Debug_Printf("[ERROR] I2C Init fallito\r\n");
        Error_Handler();
    }

    /* Inizializza driver sensori (accende automaticamente VMEMS_EN) */
    sens_err = Sensors_Init(&sensors_handle, &sensors_i2c);
    if (sens_err != SENSORS_OK) {
        Debug_Printf("[ERROR] Sensors Init fallito (errore %d)\r\n", sens_err);
        Error_Handler();
    }
    Debug_Printf("[OK] Sensori inizializzati\r\n");

    /* Inizializza driver modem */
    modem_err = Modem_Init(&modem_handle, &modem_uart);
    if (modem_err != MODEM_OK) {
        Debug_Printf("[ERROR] Modem Init fallito (errore %d)\r\n", modem_err);
        Error_Handler();
    }
    Debug_Printf("[OK] Modem inizializzato\r\n");

    /* Inizializza driver GNSS (richiede modem inizializzato) */
    gnss_err = GNSS_Init(&gnss_handle, &modem_handle);
    //if (gnss_err != GNSS_OK) {
    //    Debug_Printf("[ERROR] GNSS Init fallito (errore %d)\r\n", gnss_err);
    //    Error_Handler();
    //}
    Debug_Printf("[OK] GNSS inizializzato\r\n");
}

/**
 * @brief  Test 1: Lettura sensori
 */
sensors_tilt_data_t tilt_data;
sensors_temp_data_t temp_data;
sensors_battery_data_t battery_data;  // AGGIUNTO

static void Test_Sensors(void)
{
    sensors_error_t err;

    Debug_Printf("\n[TEST] Accensione sensori...\r\n");

    /* Verifica che sensori siano accesi */
    err = Sensors_PowerOn(&sensors_handle);
    if (err != SENSORS_OK) {
        Debug_Printf("[ERROR] Power On sensori fallito (errore %d)\r\n", err);
        return;
    }
    Debug_Printf("[OK] Sensori alimentati (VMEMS_EN attivo)\r\n");
    HAL_Delay(100);

    /* Lettura inclinazione dall'accelerometro IIS2DH */
    Debug_Printf("\n[TEST] Lettura accelerometro IIS2DH...\r\n");
    err = Sensors_ReadTilt(&sensors_handle, &tilt_data);
    if (err != SENSORS_OK) {
        Debug_Printf("[ERROR] Lettura inclinazione fallita (errore %d)\r\n", err);
    } else {
        Debug_Printf("[OK] Lettura accelerometro completata:\r\n");
        Debug_Printf("  - Inclinazione X: %.2f gradi\r\n", tilt_data.tilt_x_deg);
        Debug_Printf("  - Inclinazione Y: %.2f gradi\r\n", tilt_data.tilt_y_deg);
        Debug_Printf("  - Raw X: %d\r\n", tilt_data.raw_x);
        Debug_Printf("  - Raw Y: %d\r\n", tilt_data.raw_y);
        Debug_Printf("  - Raw Z: %d\r\n", tilt_data.raw_z);
        Debug_Printf("  - Timestamp: %lu ms\r\n", tilt_data.timestamp);
    }

    HAL_Delay(500);

    /* Lettura temperatura dal sensore STTS22H */
    Debug_Printf("\n[TEST] Lettura sensore temperatura STTS22H...\r\n");
    err = Sensors_ReadTemperature(&sensors_handle, &temp_data);
    if (err != SENSORS_OK) {
        Debug_Printf("[ERROR] Lettura temperatura fallita (errore %d)\r\n", err);
    } else {
        Debug_Printf("[OK] Lettura temperatura completata:\r\n");
        Debug_Printf("  - Temperatura: %.2f °C\r\n", temp_data.temperature_c);
        Debug_Printf("  - Allarme soglia alta: %s\r\n",
                    temp_data.over_threshold ? "SI" : "NO");
        Debug_Printf("  - Allarme soglia bassa: %s\r\n",
                    temp_data.under_threshold ? "SI" : "NO");
        Debug_Printf("  - Timestamp: %lu ms\r\n", temp_data.timestamp);
    }

    HAL_Delay(500);

    /* === AGGIUNTO: Lettura tensione batteria === */
    Debug_Printf("\n[TEST] Lettura tensione batteria...\r\n");
    err = Sensors_ReadBattery(&sensors_handle, &battery_data);
    if (err != SENSORS_OK) {
        Debug_Printf("[ERROR] Lettura batteria fallita (errore %d)\r\n", err);
    } else {
        Debug_Printf("[OK] Lettura batteria completata:\r\n");
        Debug_Printf("  - Tensione: %.2f V\r\n", battery_data.voltage_v);
        Debug_Printf("  - ADC Raw: %lu\r\n", battery_data.raw_adc);
        Debug_Printf("  - Timestamp: %lu ms\r\n", battery_data.timestamp);
    }

    Debug_Printf("\n[COMPLETATO] Test sensori terminato\r\n");
}

/**
 * @brief  Test 2: Modem e connessione HTTP
 */
char imei[32] = {0};
static void Test_Modem(void)
{
    modem_error_t err;
    uint16_t response_code = 0;

    Debug_Printf("\n[TEST] Accensione modem...\r\n");

    /* Accendi modem (sequenza power-on con PWRKEY) */
    err = Modem_PowerOn(&modem_handle);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Power On modem fallito (errore %d)\r\n", err);
        return;
    }
    Debug_Printf("[OK] Modem acceso e inizializzato\r\n");

    /* Leggi IMEI (ID univoco dispositivo) */
    Debug_Printf("\n[TEST] Lettura IMEI dispositivo...\r\n");
    err = Modem_GetIMEI(&modem_handle, imei);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Lettura IMEI fallita (errore %d)\r\n", err);
        strncpy(imei, "UNKNOWN", sizeof(imei) - 1);
    } else {
        Debug_Printf("[OK] IMEI: %s\r\n", imei);
    }

    /* Configura APN per connessione dati */
    Debug_Printf("\n[TEST] Configurazione APN...\r\n");
    Debug_Printf("  APN: %s\r\n", TEST_APN);
    err = Modem_SetAPN(&modem_handle, TEST_APN, TEST_APN_USER, TEST_APN_PASS);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Configurazione APN fallita (errore %d)\r\n", err);
        return;
    }
    Debug_Printf("[OK] APN configurato\r\n");

    /* Connetti alla rete cellulare */
    Debug_Printf("\n[TEST] Connessione alla rete cellulare...\r\n");
    Debug_Printf("  (Questa operazione può richiedere 30-60 secondi)\r\n");
    err = Modem_ConnectNetwork(&modem_handle);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Connessione rete fallita (errore %d)\r\n", err);
        Debug_Printf("  Verificare:\r\n");
        Debug_Printf("  - SIM inserita correttamente\r\n");
        Debug_Printf("  - APN corretto per l'operatore\r\n");
        Debug_Printf("  - Copertura rete disponibile\r\n");
        return;
    }
    Debug_Printf("[OK] Connesso alla rete dati\r\n");

    /* Verifica stato modem */
    modem_state_t state = Modem_GetState(&modem_handle);
    Debug_Printf("  Stato modem: ");
    switch(state) {
        case MODEM_STATE_OFF:         Debug_Printf("OFF\r\n"); break;
        case MODEM_STATE_INITIALIZING: Debug_Printf("INITIALIZING\r\n"); break;
        case MODEM_STATE_READY:       Debug_Printf("READY\r\n"); break;
        case MODEM_STATE_REGISTERED:  Debug_Printf("REGISTERED\r\n"); break;
        case MODEM_STATE_CONNECTED:   Debug_Printf("CONNECTED\r\n"); break;
        case MODEM_STATE_ERROR:       Debug_Printf("ERROR\r\n"); break;
        default:                      Debug_Printf("UNKNOWN\r\n"); break;
    }



    Debug_Printf("\n[COMPLETATO] Test modem terminato\r\n");
}

/**
 * @brief  Test 3: GPS
 */
gnss_position_t position;
static void Test_GPS(void)
{
    gnss_error_t err;

    uint32_t start_time;
    uint32_t elapsed_time;

    Debug_Printf("\n[TEST] Accensione modulo GNSS...\r\n");

    /* Accendi GPS (comando AT+CGNSSP WR=1,1) */
    err = GNSS_PowerOn(&gnss_handle);
    if (err != GNSS_OK) {
        Debug_Printf("[ERROR] Power On GPS fallito (errore %d)\r\n", err);
        return;
    }
    Debug_Printf("[OK] GNSS acceso\r\n");

    /* Attendi acquisizione fix GPS */
    Debug_Printf("\n[TEST] Attesa acquisizione fix GPS...\r\n");
    Debug_Printf("  Timeout: %d secondi\r\n", GPS_FIX_TIMEOUT / 1000);
    Debug_Printf("  NOTA: Il primo fix può richiedere 30-60 secondi\r\n");
    Debug_Printf("  Assicurarsi di essere all'aperto con visuale del cielo\r\n\r\n");

    start_time = HAL_GetTick();

    /* Attendi fix con timeout */
    err = GNSS_WaitForFix(&gnss_handle, GPS_FIX_TIMEOUT);

    elapsed_time = HAL_GetTick() - start_time;

    if (err == GNSS_ERROR_TIMEOUT) {
        Debug_Printf("[WARNING] Timeout acquisizione fix GPS\r\n");
        Debug_Printf("  Tempo trascorso: %lu secondi\r\n", elapsed_time / 1000);
        Debug_Printf("  Possibili cause:\r\n");
        Debug_Printf("  - Antenna non collegata\r\n");
        Debug_Printf("  - Dispositivo in ambiente chiuso\r\n");
        Debug_Printf("  - Scarsa visibilità satelliti\r\n");

        /* Prova comunque a leggere la posizione */
        Debug_Printf("\n[TEST] Tentativo lettura posizione senza fix...\r\n");
        err = GNSS_GetPosition(&gnss_handle, &position);

    } else if (err == GNSS_OK) {
        Debug_Printf("[OK] Fix GPS acquisito!\r\n");
        Debug_Printf("  Tempo per primo fix: %lu secondi\r\n\r\n", elapsed_time / 1000);

        /* Leggi posizione corrente */
        err = GNSS_GetPosition(&gnss_handle, &position);
    } else {
        Debug_Printf("[ERROR] Errore durante attesa fix (errore %d)\r\n", err);
        return;
    }

    /* Mostra dati posizione */
    Debug_Printf("\n[TEST] Lettura posizione GPS (comando AT+CGPSINFO)...\r\n");

    if (err != GNSS_OK) {
        Debug_Printf("[ERROR] Lettura posizione fallita (errore %d)\r\n", err);
    } else {
        Debug_Printf("[OK] Dati GPS ricevuti:\r\n\r\n");

        Debug_Printf("  Fix valido: %s\r\n", position.valid ? "SI" : "NO");

        if (position.valid) {
            Debug_Printf("  Latitudine:  %.6f°\r\n", position.latitude);
            Debug_Printf("  Longitudine: %.6f°\r\n", position.longitude);
            Debug_Printf("  Altitudine:  %.1f m\r\n", position.altitude);
            Debug_Printf("  Velocità:    %.1f km/h\r\n", position.speed_kmh);
            Debug_Printf("  Direzione:   %.1f°\r\n", position.course);
            Debug_Printf("  Satelliti:   %u\r\n", position.satellites);
            Debug_Printf("  Tipo fix:    ");
            switch(position.fix_type) {
                case GNSS_FIX_NONE: Debug_Printf("NESSUNO\r\n"); break;
                case GNSS_FIX_2D:   Debug_Printf("2D\r\n"); break;
                case GNSS_FIX_3D:   Debug_Printf("3D\r\n"); break;
                default:            Debug_Printf("SCONOSCIUTO\r\n"); break;
            }
            Debug_Printf("  Timestamp:   %lu ms\r\n", position.timestamp);

            /* Link Google Maps per verifica */
            Debug_Printf("\n  Verifica posizione su Google Maps:\r\n");
            Debug_Printf("  https://www.google.com/maps?q=%.6f,%.6f\r\n",
                        position.latitude, position.longitude);
        } else {
            Debug_Printf("  Posizione non valida - attendere fix GPS\r\n");
        }
    }

    Debug_Printf("\n[COMPLETATO] Test GPS terminato\r\n");
}


static void Test_Send()
{
    modem_error_t err;

    char json_data[512];  // MODIFICATO: buffer più grande per JSON completo
    uint16_t response_code = 0;

    /* === MODIFICATO: Prepara JSON completo con tutti i dati sensori === */
    Debug_Printf("\n[TEST] Preparazione JSON con dati sensori...\r\n");

    /* Costruisci JSON con: id, tiltX, tiltY, temperatura, batteria, timestamp */
    snprintf(json_data, sizeof(json_data),
             "{"
             "\"id\":\"%s\","
             "\"tiltX\":%.2f,"
             "\"tiltY\":%.2f,"
             "\"temperatura\":%.2f,"
             "\"batteria\":%.2f,"
			 "\"lat\":%f,"
			 "\"lng\":%f,"
             "\"timestamp\":%lu"
             "}",
             imei,
             tilt_data.tilt_x_deg,
             tilt_data.tilt_y_deg,
             temp_data.temperature_c,
             battery_data.voltage_v,
			 position.latitude,
			 position.longitude,
             HAL_GetTick());

    Debug_Printf("  JSON generato (%d bytes):\r\n%s\r\n", strlen(json_data), json_data);

    /* === MODIFICATO: Inizializza HTTPS/SSL === */
    Debug_Printf("\n[TEST] Inizializzazione HTTPS/SSL...\r\n");
    err = Modem_InitHTTPS(&modem_handle);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Inizializzazione HTTPS fallita (errore %d)\r\n", err);
        return;
    }
    Debug_Printf("[OK] HTTPS/SSL inizializzato\r\n");

    /* === MODIFICATO: Invia HTTP POST via SSL === */
    Debug_Printf("\n[TEST] Invio HTTP POST via SSL...\r\n");
    Debug_Printf("  URL: %s\r\n", TEST_ENDPOINT_URL);

    err = Modem_HTTPPostViaSSL(&modem_handle, TEST_ENDPOINT_URL,
                               json_data, &response_code);

    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] HTTP POST via SSL fallito (errore %d)\r\n", err);
        Debug_Printf("  Possibili cause:\r\n");
        Debug_Printf("  - Certificato SSL non valido\r\n");
        Debug_Printf("  - Server non raggiungibile\r\n");
        Debug_Printf("  - Timeout connessione\r\n");
    } else {
        Debug_Printf("[OK] HTTP POST inviato con successo\r\n");
        Debug_Printf("  Response Code: %u\r\n", response_code);

        if (response_code == 200 || response_code == 201) {
            Debug_Printf("  [SUCCESS] Server ha accettato la richiesta\r\n");
        } else if (response_code >= 400 && response_code < 500) {
            Debug_Printf("  [WARNING] Errore client (4xx)\r\n");
        } else if (response_code >= 500) {
            Debug_Printf("  [WARNING] Errore server (5xx)\r\n");
        } else {
            Debug_Printf("  [INFO] Response code: %u\r\n", response_code);
        }
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_QUADSPI_Init();
  MX_UART5_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_ADC1_Init();
  MX_RTC_Init();
  MX_TIM1_Init();
  MX_TIM8_Init();
  MX_TIM15_Init();
  MX_LPUART1_UART_Init();
  /* USER CODE BEGIN 2 */

  // Initialize Orione HAL (GPIO control)
  if (Orion_HAL_Init() != HAL_OK) {
      Debug_Printf("ERROR: Orion HAL Init failed\r\n");
      Error_Handler();
  }

  /* Delay per stabilizzazione hardware */
      HAL_Delay(100);

      /* Banner iniziale */
      Debug_Printf("\r\n\r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf("   ORIONE GPS TRACKER - TEST FIRMWARE  \r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf("Versione: 1.0\r\n");
      Debug_Printf("Data: 2025\r\n\r\n");

      /* Inizializza driver */
      Debug_Printf("[INIT] Inizializzazione driver...\r\n");
      Test_Init();
      Debug_Printf("[INIT] Inizializzazione completata\r\n\r\n");

      /* Reset boot count (segnala avvio corretto al bootloader) */
      BootConfig_ResetBootCount();
      Debug_Printf("[BOOT] Boot count resettato - avvio applicazione confermato\r\n\r\n");

      HAL_Delay(1000);

      /* TEST 2: Modem e HTTP */
      Debug_Printf("\r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf(" TEST 2: MODEM E CONNESSIONE\r\n");
      Debug_Printf("========================================\r\n");
      Test_Modem();
      HAL_Delay(2000);

      /* TEST 3: GPS */
      Debug_Printf("\r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf(" TEST 3: LETTURA GPS\r\n");
      Debug_Printf("========================================\r\n");
      Test_GPS();
      HAL_Delay(2000);

      /* TEST 1: Sensori */
      Debug_Printf("\r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf(" TEST 1: LETTURA SENSORI\r\n");
      Debug_Printf("========================================\r\n");
      Test_Sensors();
      HAL_Delay(2000);


      /* TEST 4: HTTP send */
		Debug_Printf("\r\n");
		Debug_Printf("========================================\r\n");
		Debug_Printf(" TEST 3: HTTP SEND\r\n");
		Debug_Printf("========================================\r\n");
		Test_Modem();
		HAL_Delay(2000);
      Test_Send();

      /* Test completato */
      Debug_Printf("\r\n");
      Debug_Printf("========================================\r\n");
      Debug_Printf(" TEST COMPLETATO CON SUCCESSO\r\n");
      Debug_Printf("========================================\r\n\r\n");

  /* USER CODE END 2 */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 128);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  HAL_Delay(1000);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI|RCC_OSCILLATORTYPE_LSE
                              |RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 40;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }

  /** Enable MSI Auto calibration
  */
  HAL_RCCEx_EnableMSIPLLMode();
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_6;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_2CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x00503D58;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief LPUART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_LPUART1_UART_Init(void)
{

  /* USER CODE BEGIN LPUART1_Init 0 */

  /* USER CODE END LPUART1_Init 0 */

  /* USER CODE BEGIN LPUART1_Init 1 */

  /* USER CODE END LPUART1_Init 1 */
  hlpuart1.Instance = LPUART1;
  hlpuart1.Init.BaudRate = 115200;
  hlpuart1.Init.WordLength = UART_WORDLENGTH_8B;
  hlpuart1.Init.StopBits = UART_STOPBITS_1;
  hlpuart1.Init.Parity = UART_PARITY_NONE;
  hlpuart1.Init.Mode = UART_MODE_TX_RX;
  hlpuart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  hlpuart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  hlpuart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&hlpuart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN LPUART1_Init 2 */

  /* USER CODE END LPUART1_Init 2 */

}

/**
  * @brief UART5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_UART5_Init(void)
{

  /* USER CODE BEGIN UART5_Init 0 */

  /* USER CODE END UART5_Init 0 */

  /* USER CODE BEGIN UART5_Init 1 */

  /* USER CODE END UART5_Init 1 */
  huart5.Instance = UART5;
  huart5.Init.BaudRate = 115200;
  huart5.Init.WordLength = UART_WORDLENGTH_8B;
  huart5.Init.StopBits = UART_STOPBITS_1;
  huart5.Init.Parity = UART_PARITY_NONE;
  huart5.Init.Mode = UART_MODE_TX_RX;
  huart5.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart5.Init.OverSampling = UART_OVERSAMPLING_16;
  huart5.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart5.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_SWAP_INIT;
  huart5.AdvancedInit.Swap = UART_ADVFEATURE_SWAP_ENABLE;
  if (HAL_UART_Init(&huart5) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN UART5_Init 2 */

  /* USER CODE END UART5_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_SWAP_INIT;
  huart1.AdvancedInit.Swap = UART_ADVFEATURE_SWAP_ENABLE;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief QUADSPI Initialization Function
  * @param None
  * @retval None
  */
static void MX_QUADSPI_Init(void)
{

  /* USER CODE BEGIN QUADSPI_Init 0 */

  /* USER CODE END QUADSPI_Init 0 */

  /* USER CODE BEGIN QUADSPI_Init 1 */

  /* USER CODE END QUADSPI_Init 1 */
  /* QUADSPI parameter configuration*/
  hqspi.Instance = QUADSPI;
  hqspi.Init.ClockPrescaler = 255;
  hqspi.Init.FifoThreshold = 1;
  hqspi.Init.SampleShifting = QSPI_SAMPLE_SHIFTING_NONE;
  hqspi.Init.FlashSize = 1;
  hqspi.Init.ChipSelectHighTime = QSPI_CS_HIGH_TIME_1_CYCLE;
  hqspi.Init.ClockMode = QSPI_CLOCK_MODE_0;
  if (HAL_QSPI_Init(&hqspi) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN QUADSPI_Init 2 */

  /* USER CODE END QUADSPI_Init 2 */

}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};
  RTC_AlarmTypeDef sAlarm = {0};

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 127;
  hrtc.Init.SynchPrediv = 255;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutRemap = RTC_OUTPUT_REMAP_NONE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN Check_RTC_BKUP */

  /* USER CODE END Check_RTC_BKUP */

  /** Initialize RTC and set the Time and Date
  */
  sTime.Hours = 0x0;
  sTime.Minutes = 0x0;
  sTime.Seconds = 0x0;
  sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sTime.StoreOperation = RTC_STOREOPERATION_RESET;
  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BCD) != HAL_OK)
  {
    Error_Handler();
  }
  sDate.WeekDay = RTC_WEEKDAY_MONDAY;
  sDate.Month = RTC_MONTH_JANUARY;
  sDate.Date = 0x1;
  sDate.Year = 0x0;

  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BCD) != HAL_OK)
  {
    Error_Handler();
  }

  /** Enable the Alarm A
  */
  sAlarm.AlarmTime.Hours = 0x0;
  sAlarm.AlarmTime.Minutes = 0x0;
  sAlarm.AlarmTime.Seconds = 0x0;
  sAlarm.AlarmTime.SubSeconds = 0x0;
  sAlarm.AlarmTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sAlarm.AlarmTime.StoreOperation = RTC_STOREOPERATION_RESET;
  sAlarm.AlarmMask = RTC_ALARMMASK_NONE;
  sAlarm.AlarmSubSecondMask = RTC_ALARMSUBSECONDMASK_ALL;
  sAlarm.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_DATE;
  sAlarm.AlarmDateWeekDay = 0x1;
  sAlarm.Alarm = RTC_ALARM_A;
  if (HAL_RTC_SetAlarm(&hrtc, &sAlarm, RTC_FORMAT_BCD) != HAL_OK)
  {
    Error_Handler();
  }

  /** Enable the WakeUp
  */
  if (HAL_RTCEx_SetWakeUpTimer(&hrtc, 0, RTC_WAKEUPCLOCK_RTCCLK_DIV16) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterOutputTrigger2 = TIM_TRGO2_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_4) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.BreakFilter = 0;
  sBreakDeadTimeConfig.Break2State = TIM_BREAK2_DISABLE;
  sBreakDeadTimeConfig.Break2Polarity = TIM_BREAK2POLARITY_HIGH;
  sBreakDeadTimeConfig.Break2Filter = 0;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */
  HAL_TIM_MspPostInit(&htim1);

}

/**
  * @brief TIM8 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM8_Init(void)
{

  /* USER CODE BEGIN TIM8_Init 0 */

  /* USER CODE END TIM8_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM8_Init 1 */

  /* USER CODE END TIM8_Init 1 */
  htim8.Instance = TIM8;
  htim8.Init.Prescaler = 0;
  htim8.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim8.Init.Period = 65535;
  htim8.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim8.Init.RepetitionCounter = 0;
  htim8.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_IC_Init(&htim8) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterOutputTrigger2 = TIM_TRGO2_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim8, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim8, &sConfigIC, TIM_CHANNEL_4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM8_Init 2 */

  /* USER CODE END TIM8_Init 2 */

}

/**
  * @brief TIM15 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM15_Init(void)
{

  /* USER CODE BEGIN TIM15_Init 0 */

  /* USER CODE END TIM15_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM15_Init 1 */

  /* USER CODE END TIM15_Init 1 */
  htim15.Instance = TIM15;
  htim15.Init.Prescaler = 0;
  htim15.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim15.Init.Period = 65535;
  htim15.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim15.Init.RepetitionCounter = 0;
  htim15.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_IC_Init(&htim15) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim15, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim15, &sConfigIC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM15_Init 2 */

  /* USER CODE END TIM15_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DBG_LED_RED_GPIO_Port, DBG_LED_RED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, VMEMS_EN_Pin|QSPI_ON_Pin|GPS_LNA_EN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, IR_STROBE_OUT_Pin|CAM_PON_Pin|MDM_DTR_Pin|MDM_PON_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(MDM_PWRKEY_GPIO_Port, MDM_PWRKEY_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : MDM_RI_Pin CAM_D2_Pin CAM_D3_Pin CAM_D4_Pin
                           CAM_D5_Pin CAM_D6_Pin CAM_D7_Pin INIT_Pin
                           MDM_RIC11_Pin */
  GPIO_InitStruct.Pin = MDM_RI_Pin|CAM_D2_Pin|CAM_D3_Pin|CAM_D4_Pin
                          |CAM_D5_Pin|CAM_D6_Pin|CAM_D7_Pin|INIT_Pin
                          |MDM_RIC11_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : DBG_LED_RED_Pin */
  GPIO_InitStruct.Pin = DBG_LED_RED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DBG_LED_RED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PH1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOH, &GPIO_InitStruct);

  /*Configure GPIO pins : VMEMS_EN_Pin QSPI_ON_Pin GPS_LNA_EN_Pin */
  GPIO_InitStruct.Pin = VMEMS_EN_Pin|QSPI_ON_Pin|GPS_LNA_EN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : MDM_PWRMON_Pin INT_2_XL_Pin MDM_STATUS_Pin */
  GPIO_InitStruct.Pin = MDM_PWRMON_Pin|INT_2_XL_Pin|MDM_STATUS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : IR_STROBE_OUT_Pin CAM_PON_Pin MDM_DTR_Pin MDM_PON_Pin */
  GPIO_InitStruct.Pin = IR_STROBE_OUT_Pin|CAM_PON_Pin|MDM_DTR_Pin|MDM_PON_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : CAM_VSINK_Pin */
  GPIO_InitStruct.Pin = CAM_VSINK_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(CAM_VSINK_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : MDM_DCD_Pin */
  GPIO_InitStruct.Pin = MDM_DCD_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(MDM_DCD_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : MDM_PWRKEY_Pin */
  GPIO_InitStruct.Pin = MDM_PWRKEY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(MDM_PWRKEY_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  // Configure INT_1_XL (PA0) as EXTI interrupt for accelerometer
  GPIO_InitStruct.Pin = INT_1_XL_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(INT_1_XL_GPIO_Port, &GPIO_InitStruct);

  // Enable EXTI0 interrupt
  HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/**
 * @brief EXTI interrupt callback
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == INT_1_XL_Pin) {
        // Accelerometer interrupt - notify App layer
        APP_AccelInterruptHandler();
    }

    if (GPIO_Pin == CAM_VSINK_Pin) {
        // Camera VSYNC interrupt if needed
    }
}

/**
 * @brief UART Rx complete callback
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart1) {
        // Debug UART - gestito da menu
    } else if (huart == &huart5) {
        // Modem UART - gestito da driver modem
    } else if (huart == &hlpuart1) {
        // Camera UART - gestito da driver camera
    }
}

/**
 * @brief RTC alarm callback
 */
void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc)
{
    // Scheduled transmission event
    // TODO: Notify App layer when needed
}

/**
 * @brief RTC wakeup timer callback
 */
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *hrtc)
{
    // Periodic wakeup event
    // TODO: Notify App layer when needed
}

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void const * argument)
{
  /* USER CODE BEGIN 5 */
  /* Infinite loop */
  for(;;)
  {
    // Run application main task
    APP_Task();

    // Small delay to prevent CPU hogging
    osDelay(10);
  }
  /* USER CODE END 5 */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();

  // Blink red LED to signal error
  while (1)
  {
    //HAL_GPIO_TogglePin(DBG_LED_RED_GPIO_Port, DBG_LED_RED_Pin);
    HAL_Delay(200);
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  Debug_Printf("Assert failed: %s:%lu\r\n", file, line);
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
