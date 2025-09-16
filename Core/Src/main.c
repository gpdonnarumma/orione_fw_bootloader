/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Orion IoT Device - Main program
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "orion_config.h"
#include "orion_types.h"
#include "orion_sensors.h"
#include "orion_modem.h"
#include "orion_power.h"
#include "orion_gnss.h"
#include "orion_gnss_integration.h"
#include "orion_camera.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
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
// Global system state
static orion_system_state_t g_system_state = ORION_STATE_BOOT;
static orion_system_config_t g_system_config = {0};

// FreeRTOS handles
static osThreadId cli_task_handle = NULL;
static osThreadId sensor_task_handle = NULL;
static osThreadId modem_task_handle = NULL;
static osThreadId power_task_handle = NULL;
static osThreadId gnss_task_handle = NULL;
static osThreadId camera_task_handle = NULL;

// Inter-task communication
static osMessageQId event_queue_handle = NULL;
static osSemaphoreId sensor_interrupt_sem = NULL;
static osSemaphoreId modem_request_sem = NULL;
static osSemaphoreId camera_request_sem = NULL;

// Sensor data storage
static orion_sensor_data_t g_sensor_data = {0};
static osMutexId sensor_data_mutex = NULL;

// GNSS data storage  //
static orion_gnss_position_t g_gnss_position = {0};
static osMutexId gnss_data_mutex = NULL;
static bool g_gnss_enabled = false;

// Camera data storage
static orion_camera_data_t g_camera_data = {0};
static osMutexId camera_data_mutex = NULL;
static bool g_camera_enabled = false;

// VARIABILI PER TRACKING INIZIALIZZAZIONE MODEM/GNSS ***
static bool g_modem_initialized = false;
static bool g_gnss_initialized = false;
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
// Task prototypes
static void CLI_Task(void const *argument);
static void Sensor_Task(void const *argument);
static void Modem_Task(void const *argument);
static void PowerMgr_Task(void const *argument);
static void GNSS_Task(void const *argument);
static void Camera_Task(void const *argument);

// System functions
static void Orion_SystemInit(void);
static void Orion_CreateTasks(void);
static void Orion_ConfigureInterrupts(void);
static void Orion_ConfigureLowPower(void);

// GNSS helper functions
static orion_gnss_position_t Orion_GetGNSSData(void);
static void Orion_SetGNSSData(const orion_gnss_position_t *position);

// Camera helper functions
static orion_camera_data_t Orion_GetCameraData(void);
static void Orion_SetCameraData(const orion_camera_data_t *data);

//Helper functions
static HAL_StatusTypeDef Orion_InitModem(void);
static HAL_StatusTypeDef Orion_DeinitModem(void);
static orion_gnss_status_t Orion_InitGNSS(void);
static orion_gnss_status_t Orion_DeinitGNSS(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief Debug print function
 */
void Debug_Printf(const char *format, ...)
{
    char buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    HAL_UART_Transmit(&huart1, (uint8_t*)buffer, strlen(buffer), 1000);
}

/**
 * @brief Get current sensor data (thread-safe)
 */
orion_sensor_data_t Orion_GetSensorData(void)
{
    orion_sensor_data_t data = {0};

    if (osMutexWait(sensor_data_mutex, 100) == osOK) {
        data = g_sensor_data;
        osMutexRelease(sensor_data_mutex);
    }

    return data;
}

/**
 * @brief Set current sensor data (thread-safe)
 */
void Orion_SetSensorData(const orion_sensor_data_t *data)
{
    if (osMutexWait(sensor_data_mutex, 100) == osOK) {
        g_sensor_data = *data;
        osMutexRelease(sensor_data_mutex);
    }
}

/**
 * @brief Get/Set system state
 */
orion_system_state_t Orion_GetSystemState(void)
{
    return g_system_state;
}

void Orion_SetSystemState(orion_system_state_t state)
{
    g_system_state = state;
    Debug_Printf("[STATE] Changed to: %d\r\n", state);
}

/**
 * @brief Send event to system event queue
 */
osStatus Orion_SendEvent(orion_event_type_t event)
{
    return osMessagePut(event_queue_handle, (uint32_t)event, 0);
}

/**
 * @brief Get current GNSS data (thread-safe)
 */
static orion_gnss_position_t Orion_GetGNSSData(void)
{
    orion_gnss_position_t position = {0};

    if (osMutexWait(gnss_data_mutex, 100) == osOK) {
        position = g_gnss_position;
        osMutexRelease(gnss_data_mutex);
    }

    return position;
}

/**
 * @brief Set current GNSS data (thread-safe)
 */
static void Orion_SetGNSSData(const orion_gnss_position_t *position)
{
    if (osMutexWait(gnss_data_mutex, 100) == osOK) {
        g_gnss_position = *position;
        osMutexRelease(gnss_data_mutex);
    }
}


/**
 * @brief Get current camera data (thread-safe)
 */
static orion_camera_data_t Orion_GetCameraData(void)
{
    orion_camera_data_t data = {0};

    if (osMutexWait(camera_data_mutex, 100) == osOK) {
        data = g_camera_data;
        osMutexRelease(camera_data_mutex);
    }

    return data;
}

/**
 * @brief Set current camera data (thread-safe)
 */
static void Orion_SetCameraData(const orion_camera_data_t *data)
{
    if (osMutexWait(camera_data_mutex, 100) == osOK) {
        g_camera_data = *data;
        osMutexRelease(camera_data_mutex);
    }
}

/**
 * @brief Initialize modem on-demand
 */
static HAL_StatusTypeDef Orion_InitModem(void)
{
    if (g_modem_initialized) {
        Debug_Printf("[MODEM] Already initialized\r\n");
        return HAL_OK;
    }

    Debug_Printf("[MODEM] Initializing...\r\n");

    if (Orion_Modem_Init(&huart5) != HAL_OK) {
        Debug_Printf("[ERROR] Modem initialization failed\r\n");
        return HAL_ERROR;
    }

    g_modem_initialized = true;
    Debug_Printf("[MODEM] Initialized successfully\r\n");

    return HAL_OK;
}

/**
 * @brief Deinitialize modem
 */
static HAL_StatusTypeDef Orion_DeinitModem(void)
{
    if (!g_modem_initialized) {
        Debug_Printf("[MODEM] Already deinitialized\r\n");
        return HAL_OK;
    }

    Debug_Printf("[MODEM] Deinitializing...\r\n");

    if (Orion_Modem_DeInit() != HAL_OK) {
        Debug_Printf("[ERROR] Modem deinitialization failed\r\n");
        return HAL_ERROR;
    }

    g_modem_initialized = false;
    Debug_Printf("[MODEM] Deinitialized successfully\r\n");

    return HAL_OK;
}

/**
 * @brief Initialize GNSS on-demand
 */
static orion_gnss_status_t Orion_InitGNSS(void)
{
    if (g_gnss_initialized) {
        Debug_Printf("[GNSS] Already initialized\r\n");
        return ORION_GNSS_OK;
    }

    Debug_Printf("[GNSS] Initializing...\r\n");

    if (Orion_GNSS_Init(&huart2, &huart5) != ORION_GNSS_OK) {
        Debug_Printf("[ERROR] GNSS initialization failed\r\n");
        g_gnss_enabled = false;
        return ORION_GNSS_ERROR;
    }

    g_gnss_initialized = true;
    g_gnss_enabled = true;
    Debug_Printf("[GNSS] Initialized successfully\r\n");

    return ORION_GNSS_OK;
}

/**
 * @brief Deinitialize GNSS
 */
static orion_gnss_status_t Orion_DeinitGNSS(void)
{
    if (!g_gnss_initialized) {
        Debug_Printf("[GNSS] Already deinitialized\r\n");
        return ORION_GNSS_OK;
    }

    Debug_Printf("[GNSS] Deinitializing...\r\n");

    if (Orion_GNSS_DeInit() != ORION_GNSS_OK) {
        Debug_Printf("[ERROR] GNSS deinitialization failed\r\n");
        return ORION_GNSS_ERROR;
    }

    g_gnss_initialized = false;
    g_gnss_enabled = false;
    Debug_Printf("[GNSS] Deinitialized successfully\r\n");

    return ORION_GNSS_OK;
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
  // System initialization
  Orion_SystemInit();

  Debug_Printf("\r\n=== ORION IoT Device v1.0 ===\r\n");
  Debug_Printf("[BOOT] System initialization complete\r\n");
  /* USER CODE END 2 */

  /* USER CODE BEGIN RTOS_MUTEX */
  // Create mutex for sensor data protection
  osMutexDef(SensorDataMutex);
  sensor_data_mutex = osMutexCreate(osMutex(SensorDataMutex));

  // Create mutex for GNSS data protection
  osMutexDef(GNSSDataMutex);
  gnss_data_mutex = osMutexCreate(osMutex(GNSSDataMutex));

  // Create mutex for camera data protection
  osMutexDef(CameraDataMutex);
  camera_data_mutex = osMutexCreate(osMutex(CameraDataMutex));
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  // Create semaphores for interrupt signaling
  osSemaphoreDef(SensorInterruptSem);
  sensor_interrupt_sem = osSemaphoreCreate(osSemaphore(SensorInterruptSem), 1);

  osSemaphoreDef(ModemRequestSem);
  modem_request_sem = osSemaphoreCreate(osSemaphore(ModemRequestSem), 1);

  // Create semaphore for camera requests  // <-- AGGIUNTA SEMAFORO CAMERA
  osSemaphoreDef(CameraRequestSem);
  camera_request_sem = osSemaphoreCreate(osSemaphore(CameraRequestSem), 1);
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  // Create message queue for events
  osMessageQDef(EventQueue, 10, uint32_t);
  event_queue_handle = osMessageCreate(osMessageQ(EventQueue), NULL);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 128);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  Orion_CreateTasks();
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
  hlpuart1.Init.WordLength = UART_WORDLENGTH_7B;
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

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/**
 * @brief Alternative delay function usando busy-wait loop
 */
static void Delay_Loop(uint32_t ms)
{
    // Approssimazione per STM32L4 a 80MHz: ~80000 cicli per ms
    volatile uint32_t cycles = ms * 80000;

    for(volatile uint32_t i = 0; i < cycles; i++) {
        __NOP();
    }
}


/**
 * @brief System initialization
 */
static void Orion_SystemInit(void)
{
    Debug_Printf("[INIT] Starting system initialization...\r\n");

    // Initialize sensors (sempre necessari)
    Debug_Printf("[INIT] Powering up sensors...\r\n");
    HAL_GPIO_WritePin(VMEMS_EN_PORT, VMEMS_EN_PIN, GPIO_PIN_SET);

    Delay_Loop(50);

    if (Orion_Sensors_Init(&hi2c1) != HAL_OK) {
        Debug_Printf("[ERROR] Sensor initialization failed\r\n");
    } else {
        Debug_Printf("[INIT] Sensors initialized\r\n");
    }

    Delay_Loop(50);

    // *** RIMOSSE LE INIZIALIZZAZIONI AUTOMATICHE DI MODEM E GNSS ***
    // Ora modem e GNSS vengono inizializzati solo quando necessario
    Debug_Printf("[INIT] Modem and GNSS initialization deferred\r\n");

    // Reset dei flag di inizializzazione
    g_modem_initialized = false;
    g_gnss_initialized = false;
    g_gnss_enabled = false;  // Sarà impostato true quando GNSS viene inizializzato

    // Initialize Camera - VERSIONE CON DEBUG
    Debug_Printf("[INIT] Initializing camera...\r\n");

    // Power on camera
    HAL_GPIO_WritePin(CAM_PON_GPIO_Port, CAM_PON_Pin, GPIO_PIN_SET);
    Delay_Loop(50);

    if (Orion_Camera_Init(&hlpuart1) != HAL_OK) {
        Debug_Printf("[ERROR] Camera initialization failed\r\n");
        g_camera_enabled = false;
    } else {
        Debug_Printf("[INIT] Camera initialized\r\n");
        g_camera_enabled = true;

        // Perform self-test
        if (Orion_Camera_SelfTest() == HAL_OK) {
            Debug_Printf("[INIT] Camera self-test passed\r\n");
        } else {
            Debug_Printf("[WARNING] Camera self-test failed\r\n");
        }
    }

    // Configure interrupts
    Debug_Printf("[INIT] Configuring interrupts...\r\n");
    Orion_ConfigureInterrupts();

    // Set initial system configuration
    g_system_config.mode = ORION_MODE_AUTO;
    g_system_config.apn_configured = 0;
    g_system_config.transmission_count_8h = 0;
    g_system_config.last_transmission_time = 0;

    Debug_Printf("[INIT] System configuration complete\r\n");
}

/**
 * @brief Create application tasks
 */
static void Orion_CreateTasks(void)
{
    // CLI Task - High priority for user interaction
    osThreadDef(CLITask, CLI_Task, osPriorityHigh, 0, 512);
    cli_task_handle = osThreadCreate(osThread(CLITask), NULL);

    // Sensor Task - Normal priority for periodic monitoring
    osThreadDef(SensorTask, Sensor_Task, osPriorityNormal, 0, 384);
    sensor_task_handle = osThreadCreate(osThread(SensorTask), NULL);

    // Modem Task - Above normal priority for time-critical communication
    // *** SEMPRE CREATO MA CONTROLLERÀ g_modem_initialized ***
    osThreadDef(ModemTask, Modem_Task, osPriorityAboveNormal, 0, 512);
    modem_task_handle = osThreadCreate(osThread(ModemTask), NULL);

    // GNSS Task - Normal priority
    // *** SEMPRE CREATO MA CONTROLLERÀ g_gnss_initialized ***
    osThreadDef(GNSSTask, GNSS_Task, osPriorityNormal, 0, 1024);
    gnss_task_handle = osThreadCreate(osThread(GNSSTask), NULL);

    // Camera Task - Normal priority
    // *** CREAZIONE CONDIZIONALE BASATA SU INIZIALIZZAZIONE CAMERA ***
    if (g_camera_enabled) {
        osThreadDef(CameraTask, Camera_Task, osPriorityNormal, 0, 768);
        camera_task_handle = osThreadCreate(osThread(CameraTask), NULL);
    }

    // Power Management Task - Low priority background task
    osThreadDef(PowerTask, PowerMgr_Task, osPriorityLow, 0, 256);
    power_task_handle = osThreadCreate(osThread(PowerTask), NULL);

    Debug_Printf("[INIT] Tasks created successfully\r\n");
}

/**
 * @brief Configure hardware interrupts
 */
static void Orion_ConfigureInterrupts(void)
{
    // Configure PA0 (INT_1_XL) as EXTI interrupt
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = INT_1_XL_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(INT_1_XL_PORT, &GPIO_InitStruct);

    // Enable EXTI interrupt
    HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);

    // Configure RTC wakeup timer for periodic events
    HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, ORION_TIMER_5MIN/1000, RTC_WAKEUPCLOCK_CK_SPRE_16BITS);

    Debug_Printf("[INIT] Interrupts configured\r\n");
}

/**
 * @brief Configure system for low power operation
 */
static void Orion_ConfigureLowPower(void)
{
    // Enable PWR clock
    __HAL_RCC_PWR_CLK_ENABLE();

    // Configure flash latency for low power
    __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_1);

    // Enable low power mode for peripherals when idle
    HAL_PWREx_EnableLowPowerRunMode();

    // Configure STOP mode settings
    HAL_PWR_EnableWakeUpPin(PWR_WAKEUP_PIN1); // PA0

    Debug_Printf("[INIT] Low power configuration complete\r\n");
}

/**
 * @brief CLI Task - Handles user interface and menu system with setup and AT console modes
 * VERSIONE CON INIT/DEINIT ON-DEMAND
 */
static void CLI_Task(void const *argument)
{
    uint32_t cli_timeout = 0;
    char input_buffer[64] = {0};
    uint8_t menu_active = 1;
    uint8_t setup_mode = 0;
    uint8_t at_console_mode = 0;
    uint32_t last_sensor_read = 0;
    char at_command_buffer[128] = {0};
    uint8_t at_buffer_index = 0;

    Debug_Printf("\r\n=== MENU PRINCIPALE ===\r\n");
    Debug_Printf("1. Setup dispositivo\r\n");
    Debug_Printf("2. Console comandi AT\r\n");
    Debug_Printf("3. Installazione (messa in opera)\r\n");
    Debug_Printf("4. Avvio funzionamento\r\n");
    Debug_Printf("Selezione automatica in 10 secondi...\r\n");

    cli_timeout = osKernelSysTick() + ORION_CLI_TIMEOUT;

    for (;;) {
        orion_system_state_t current_state = Orion_GetSystemState();

        // Handle main menu
        if (menu_active) {
            // Check for user input
            if (HAL_UART_Receive(&huart1, (uint8_t*)input_buffer, 1, 100) == HAL_OK) {
                switch (input_buffer[0]) {
                    case '1':
                        Debug_Printf("[CLI] Setup dispositivo selezionato\r\n");

                        // *** INIT MODEM E GNSS PER SETUP MODE ***
                        Debug_Printf("[CLI] Inizializzazione modem e GNSS per setup...\r\n");
                        Orion_InitModem();
                        Orion_InitGNSS();

                        Debug_Printf("=== MODALITA' SETUP ===\r\n");
                        Debug_Printf("Monitoraggio sensori attivo. Premere 'q' per uscire.\r\n\r\n");
                        Orion_SetSystemState(ORION_STATE_SETUP);
                        menu_active = 0;
                        setup_mode = 1;
                        last_sensor_read = 0; // Force immediate read
                        break;

                    case '2':
                        Debug_Printf("[CLI] Console comandi AT selezionata\r\n");

                        // *** INIT SOLO MODEM PER AT CONSOLE ***
                        Debug_Printf("[CLI] Inizializzazione modem per console AT...\r\n");
                        if (Orion_InitModem() != HAL_OK) {
                            Debug_Printf("[ERROR] Impossibile inizializzare modem per console AT\r\n");
                            break;
                        }

                        Debug_Printf("=== MODALITA' CONSOLE AT ===\r\n");
                        Debug_Printf("Accensione modem...\r\n");

                        // Power on modem
                        Orion_Modem_PowerOn();
                        osDelay(2000); // Wait for modem startup

                        Debug_Printf("Bridge UART attivo. Digitare 'QUIT' per uscire.\r\n");
                        Debug_Printf("Tutti i comandi vengono inviati direttamente al modem.\r\n\r\n");

                        menu_active = 0;
                        at_console_mode = 1;
                        at_buffer_index = 0;
                        memset(at_command_buffer, 0, sizeof(at_command_buffer));
                        break;

                    case '3':
                        Debug_Printf("[CLI] Installazione selezionata\r\n");

                        // *** INIT MODEM E GNSS PER INSTALLAZIONE ***
                        Debug_Printf("[CLI] Inizializzazione modem e GNSS per installazione...\r\n");
                        Orion_InitModem();
                        Orion_InitGNSS();

                        Orion_SetSystemState(ORION_STATE_INSTALLATION);
                        menu_active = 0;
                        break;

                    case '4':
                        Debug_Printf("[CLI] Avvio funzionamento selezionato\r\n");

                        // *** INIT MODEM E GNSS PER FUNZIONAMENTO NORMALE ***
                        Debug_Printf("[CLI] Inizializzazione modem e GNSS per funzionamento...\r\n");
                        Orion_InitModem();
                        Orion_InitGNSS();

                        Orion_SetSystemState(ORION_STATE_OPERATIONAL);
                        menu_active = 0;
                        break;

                    default:
                        Debug_Printf("[CLI] Selezione non valida\r\n");
                        break;
                }
            }

            // Check timeout
            if (osKernelSysTick() >= cli_timeout) {
                Debug_Printf("[CLI] Timeout - Avvio automatico modalità operativa\r\n");

                // *** INIT AUTOMATICO PER TIMEOUT ***
                Debug_Printf("[CLI] Inizializzazione automatica modem e GNSS...\r\n");
                Orion_InitModem();
                Orion_InitGNSS();

                Orion_SetSystemState(ORION_STATE_OPERATIONAL);
                menu_active = 0;
            }
        }

        // Handle setup mode - continuous sensor monitoring
        else if (setup_mode && current_state == ORION_STATE_SETUP) {
            // Check for quit command with longer timeout
            if (HAL_UART_Receive(&huart1, (uint8_t*)input_buffer, 1, 100) == HAL_OK) {
                if (input_buffer[0] == 'q' || input_buffer[0] == 'Q' ||
                    input_buffer[0] == '\r' || input_buffer[0] == '\n') {

                    // Check if 'q' was pressed (handle both 'q' alone and 'q' + enter)
                    static uint8_t quit_requested = 0;
                    if (input_buffer[0] == 'q' || input_buffer[0] == 'Q') {
                        quit_requested = 1;
                    }
                    if (quit_requested && (input_buffer[0] == '\r' || input_buffer[0] == '\n' ||
                                          input_buffer[0] == 'q' || input_buffer[0] == 'Q')) {

                        Debug_Printf("\r\n[CLI] Uscita da modalità setup\r\n");

                        // *** DEINIT MODEM E GNSS ALL'USCITA DA SETUP ***
                        Debug_Printf("[CLI] Spegnimento modem e GNSS...\r\n");
                        Orion_DeinitModem();
                        Orion_DeinitGNSS();

                        setup_mode = 0;
                        menu_active = 1;
                        quit_requested = 0;
                        cli_timeout = osKernelSysTick() + ORION_CLI_TIMEOUT;

                        // Show menu again
                        Debug_Printf("\r\n=== MENU PRINCIPALE ===\r\n");
                        Debug_Printf("1. Setup dispositivo\r\n");
                        Debug_Printf("2. Console comandi AT\r\n");
                        Debug_Printf("3. Installazione (messa in opera)\r\n");
                        Debug_Printf("4. Avvio funzionamento\r\n");
                        Debug_Printf("Selezione automatica in 10 secondi...\r\n");
                    }
                }
            }

            // Update sensor readings every 2 seconds
            if ((HAL_GetTick() - last_sensor_read) >= 2000) {
                orion_sensor_data_t sensor_data;
                orion_gnss_position_t gnss_data;

                // Read sensors
                if (Orion_Sensors_Read(&sensor_data) == HAL_OK) {
                    // Get GNSS data if available
                    gnss_data = Orion_GetGNSSData();

                    // Display current values (without ANSI sequences)
                    Debug_Printf("--- SENSOR STATUS ---\r\n");
                    Debug_Printf("TiltX: %.2f degree\r\n", sensor_data.tilt_x);
                    Debug_Printf("TiltY: %.2f degree\r\n", sensor_data.tilt_y);
                    Debug_Printf("Temp: %.1f degC\r\n", sensor_data.temperature);

                    // GNSS Status
                    if (g_gnss_enabled) {
                        if (gnss_data.valid && gnss_data.quality > 0) {
                            Debug_Printf("GNSS_Status: FIXED (%d sats)\r\n", gnss_data.satellites_used);
                            Debug_Printf("GNSS Position: %.6f, %.6f\r\n", gnss_data.latitude, gnss_data.longitude);
                        } else {
                            Debug_Printf("GNSS_Status: SEARCHING...\r\n");
                            Debug_Printf("GNSS Position: N/A\r\n");
                        }
                    } else {
                        Debug_Printf("GNSS_Status: DISABLED\r\n");
                        Debug_Printf("GNSS Position: N/A\r\n");
                    }

                    Debug_Printf("Premere 'q' + ENTER per uscire\r\n");
                    Debug_Printf("--------------------\r\n\r\n");

                } else {
                    Debug_Printf("Errore lettura sensori\r\n");
                }

                last_sensor_read = HAL_GetTick();
            }
        }

        // Handle AT Console mode - UART bridge
        else if (at_console_mode) {

            // Read from console (UART1) and forward to modem (UART5)
            if (HAL_UART_Receive(&huart1, (uint8_t*)input_buffer, 1, 10) == HAL_OK) {

                // Add character to command buffer for QUIT detection
                if (at_buffer_index < sizeof(at_command_buffer) - 1) {
                    at_command_buffer[at_buffer_index++] = input_buffer[0];
                    at_command_buffer[at_buffer_index] = '\0';
                }

                // Check for QUIT command
                if (strstr(at_command_buffer, "QUIT") != NULL) {
                    Debug_Printf("\r\n[CLI] QUIT ricevuto - Uscita da modalità AT\r\n");
                    Debug_Printf("Spegnimento modem...\r\n");

                    // Power off modem
                    Orion_Modem_PowerOff();
                    osDelay(1000);

                    // *** DEINIT MODEM ALL'USCITA DA AT CONSOLE ***
                    Debug_Printf("[CLI] Deinitializzazione modem...\r\n");
                    Orion_DeinitModem();

                    at_console_mode = 0;
                    menu_active = 1;
                    cli_timeout = osKernelSysTick() + ORION_CLI_TIMEOUT;

                    // Show menu again
                    Debug_Printf("\r\n=== MENU PRINCIPALE ===\r\n");
                    Debug_Printf("1. Setup dispositivo\r\n");
                    Debug_Printf("2. Console comandi AT\r\n");
                    Debug_Printf("3. Installazione (messa in opera)\r\n");
                    Debug_Printf("4. Avvio funzionamento\r\n");
                    Debug_Printf("Selezione automatica in 10 secondi...\r\n");
                } else {
                    // Forward character to modem
                    HAL_UART_Transmit(&huart5, (uint8_t*)input_buffer, 1, 100);

                    // Reset buffer on newline/carriage return
                    if (input_buffer[0] == '\r' || input_buffer[0] == '\n') {
                        at_buffer_index = 0;
                        memset(at_command_buffer, 0, sizeof(at_command_buffer));
                    }
                }
            }

            // Read from modem (UART5) and forward to console (UART1)
            if (HAL_UART_Receive(&huart5, (uint8_t*)input_buffer, 1, 10) == HAL_OK) {
                HAL_UART_Transmit(&huart1, (uint8_t*)input_buffer, 1, 100);
            }
        }

        // For other states, suspend the task
        else if (!menu_active && !setup_mode && !at_console_mode) {
            Debug_Printf("[CLI] Menu task suspended\r\n");
            osThreadSuspend(cli_task_handle);
        }

        osDelay(10); // Reduced delay for better AT console responsiveness
    }
}


/**
 * @brief Sensor Task - Monitors sensors and handles periodic readings
 */
static void Sensor_Task(void const *argument)
{
    orion_sensor_data_t sensor_data;
    uint32_t last_check_time = 0;

    for (;;) {
        // Wait for timer or interrupt
        osEvent evt = osMessageGet(event_queue_handle, 5000);

        if (evt.status == osEventMessage) {
            orion_event_type_t event = (orion_event_type_t)evt.value.v;

            switch (event) {
                case ORION_EVENT_TIMER_5MIN:
                case ORION_EVENT_SENSOR_INTERRUPT:
                    // Read sensors
                    if (Orion_Sensors_Read(&sensor_data) == HAL_OK) {
                        sensor_data.timestamp = HAL_GetTick();
                        sensor_data.valid = 1;

                        Orion_SetSensorData(&sensor_data);

                        Debug_Printf("[SENSOR] T:%.1f°C, Tilt:%.1f°,%.1f°\r\n",
                                   sensor_data.temperature,
                                   sensor_data.tilt_x,
                                   sensor_data.tilt_y);

                        // Check alarm conditions
                        if (sensor_data.temperature > ORION_TEMP_THRESHOLD ||
                            fabsf(sensor_data.tilt_x) > ORION_TILT_HIGH_THRESH ||
                            fabsf(sensor_data.tilt_y) > ORION_TILT_HIGH_THRESH) {

                            Debug_Printf("[ALARM] Threshold exceeded - requesting transmission\r\n");

                            // Request photo capture on alarm
							if (g_camera_enabled) {
								osSemaphoreRelease(camera_request_sem);
							}

                            osSemaphoreRelease(modem_request_sem);
                        }
                    }
                    break;

                default:
                    break;
            }
        } else {
            // Periodic check every 5 minutes if no events
            uint32_t current_time = HAL_GetTick();
            if (current_time - last_check_time >= ORION_TIMER_5MIN) {
                Orion_SendEvent(ORION_EVENT_TIMER_5MIN);
                last_check_time = current_time;
            }
        }

        osDelay(100);
    }
}

/**
 * @brief Modem Task - Handles data transmission
 */
/**
 * @brief Modem Task - Handles data transmission
 * VERSIONE CON VERIFICA INIZIALIZZAZIONE
 */
static void Modem_Task(void const *argument)
{
    for (;;) {
        // Wait for transmission request
        if (osSemaphoreWait(modem_request_sem, osWaitForever) == osOK) {

            Debug_Printf("[MODEM] Transmission requested\r\n");

            // *** VERIFICA INIZIALIZZAZIONE MODEM ***
            if (!g_modem_initialized) {
                Debug_Printf("[MODEM] ERROR: Modem not initialized, skipping transmission\r\n");
                osDelay(100);
                continue;
            }

            // Get current sensor data
            orion_sensor_data_t data = Orion_GetSensorData();

            // Get current GNSS position
            orion_gnss_position_t position = Orion_GetGNSSData();

            // Get current camera data
            orion_camera_data_t camera_data = Orion_GetCameraData();

            if (data.valid) {
                // Power on modem
                Orion_Modem_PowerOn();

                // Send data (potentially extended with GPS data)
                HAL_StatusTypeDef result = Orion_Modem_SendData(&data);

                // INVIA FOTO SE DISPONIBILE
                if (result == HAL_OK && camera_data.valid && camera_data.image_data != NULL) {
                    Debug_Printf("[MODEM] Sending photo data (%lu bytes)\r\n", camera_data.image_size);

                    // Nota: BISOGNA AGGIUNGERE LA FUNZIONE PER INVIARE I DATI TRAMITE MODEM
                    // QUALCOSA TIPO
                    // result = Orion_Modem_SendImage(&camera_data);
                }

                // Log GPS position with transmission
                if (position.valid) {
                    Debug_Printf("[MODEM] Position: %.6f, %.6f sent with data\r\n",
                               position.latitude, position.longitude);
                }

                if (result == HAL_OK) {
                    Debug_Printf("[MODEM] Data sent successfully\r\n");
                    g_system_config.transmission_count_8h++;
                    g_system_config.last_transmission_time = HAL_GetTick();
                } else {
                    Debug_Printf("[MODEM] Transmission failed\r\n");
                }

                // Power off modem
                Orion_Modem_PowerOff();

                // *** GESTIONE DEINIT PER MODALITA' INSTALLAZIONE ***
                orion_system_state_t current_state = Orion_GetSystemState();
                if (current_state == ORION_STATE_INSTALLATION) {
                    Debug_Printf("[MODEM] Installazione completata - deinitializzazione modem e GNSS\r\n");
                    osDelay(1000); // Breve pausa per completare operazioni

                    Orion_DeinitModem();
                    Orion_DeinitGNSS();
                }
            }
        }

        osDelay(100);
    }
}

/**
 * @brief GNSS Task - Handles GPS positioning
 */
/**
 * @brief GNSS Task - Handles GPS positioning
 * VERSIONE CON VERIFICA INIZIALIZZAZIONE
 */
static void GNSS_Task(void const *argument)
{
    orion_gnss_position_t position;
    uint32_t last_position_log = 0;
    bool gnss_started = false;

    Debug_Printf("[GNSS] Task started\r\n");

    for (;;) {
        orion_system_state_t state = Orion_GetSystemState();

        // *** VERIFICA INIZIALIZZAZIONE GNSS ***
        if (!g_gnss_initialized) {
            // GNSS non inizializzato, salta tutte le operazioni
            osDelay(1000); // Sleep più lungo quando non inizializzato
            gnss_started = false; // Reset flag
            continue;
        }

        // Start GNSS in operational mode only
        if (state == ORION_STATE_OPERATIONAL && !gnss_started) {
            if (Orion_GNSS_Start() == ORION_GNSS_OK) {
                Debug_Printf("[GNSS] Positioning started\r\n");
                gnss_started = true;
            } else {
                Debug_Printf("[GNSS] Failed to start positioning\r\n");
                osDelay(5000); // Wait before retry
                continue;
            }
        }

        // *** GESTIONE START/STOP PER ALTRE MODALITA' ***
        if ((state == ORION_STATE_SETUP || state == ORION_STATE_INSTALLATION) && !gnss_started) {
            // Avvia GNSS anche in modalità setup e installazione
            if (Orion_GNSS_Start() == ORION_GNSS_OK) {
                Debug_Printf("[GNSS] Positioning started for %s mode\r\n",
                           (state == ORION_STATE_SETUP) ? "SETUP" : "INSTALLATION");
                gnss_started = true;
            } else {
                Debug_Printf("[GNSS] Failed to start positioning\r\n");
                osDelay(5000);
                continue;
            }
        }

        // Stop GNSS if not in supported modes
        if (gnss_started &&
            (state != ORION_STATE_OPERATIONAL &&
             state != ORION_STATE_SETUP &&
             state != ORION_STATE_INSTALLATION)) {

            Debug_Printf("[GNSS] Stopping positioning (unsupported state: %d)\r\n", state);
            Orion_GNSS_Stop();
            gnss_started = false;
        }

        // Check for position updates
        if (gnss_started && g_gnss_initialized && Orion_GNSS_GetPosition(&position) == ORION_GNSS_OK) {
            if (position.valid && position.updated) {
                // Store position data
                Orion_SetGNSSData(&position);

                // Log position periodically (every 5 minutes)
                if ((HAL_GetTick() - last_position_log) > 300000) {
                    Debug_Printf("[GNSS] Position: %.6f, %.6f (%.1fm, %d sats)\r\n",
                               position.latitude, position.longitude,
                               position.altitude, position.satellites_used);
                    last_position_log = HAL_GetTick();
                }

                // Trigger modem transmission if significant movement detected
                if (position.speed_kmh > 5.0f && g_modem_initialized) {
                    Debug_Printf("[GNSS] Movement detected - requesting transmission\r\n");
                    osSemaphoreRelease(modem_request_sem);
                }
            }
        }

        // *** GESTIONE RESET DATI QUANDO GNSS VIENE DEINITIALIZZATO ***
        if (!g_gnss_initialized && gnss_started) {
            // GNSS è stato deinitializzato, reset dello stato locale
            Debug_Printf("[GNSS] GNSS deinitialized, resetting local state\r\n");
            gnss_started = false;

            // Clear position data
            orion_gnss_position_t empty_pos = {0};
            Orion_SetGNSSData(&empty_pos);
        }

        // Sleep for 10 seconds
        osDelay(10000);
    }
}

/**
 * @brief Camera Task - Handles photo capture operations  // <-- AGGIUNTA TASK CAMERA
 */
static void Camera_Task(void const *argument)
{
    orion_camera_data_t camera_data;
    uint32_t last_photo_time = 0;

    Debug_Printf("[CAMERA] Task started\r\n");

    for (;;) {
        // Wait for camera capture request or timeout
        osStatus sem_status = osSemaphoreWait(camera_request_sem, 30000); // 30 second timeout

        if (sem_status == osOK ||
            (HAL_GetTick() - last_photo_time) > 3600000) { // Force photo every hour

            orion_system_state_t state = Orion_GetSystemState();

            // Only capture in operational mode
            if (state == ORION_STATE_OPERATIONAL && Orion_Camera_IsReady()) {

                Debug_Printf("[CAMERA] Capturing photo...\r\n");

                // Enable IR strobe if configured
                orion_camera_config_t config;
                if (Orion_Camera_GetConfig(&config) == HAL_OK && config.strobe_enabled) {
                    HAL_GPIO_WritePin(IR_STROBE_OUT_GPIO_Port, IR_STROBE_OUT_Pin, GPIO_PIN_SET);
                    Delay_Loop(10); // Brief strobe
                }

                // Capture photo
                HAL_StatusTypeDef result = Orion_Camera_Snap(&camera_data);

                // Disable strobe
                HAL_GPIO_WritePin(IR_STROBE_OUT_GPIO_Port, IR_STROBE_OUT_Pin, GPIO_PIN_RESET);

                if (result == HAL_OK) {
                    // Store photo data
                    Orion_SetCameraData(&camera_data);

                    Debug_Printf("[CAMERA] Photo captured: %lu bytes\r\n", camera_data.image_size);

                    // Request modem transmission to send photo
                    osSemaphoreRelease(modem_request_sem);

                    last_photo_time = HAL_GetTick();

                } else {
                    Debug_Printf("[CAMERA] Photo capture failed: %d\r\n", result);

                    // Try camera reset on repeated failures
                    static uint8_t failure_count = 0;
                    if (++failure_count >= 3) {
                        Debug_Printf("[CAMERA] Multiple failures - resetting camera\r\n");

                        // Power cycle camera
                        HAL_GPIO_WritePin(CAM_PON_GPIO_Port, CAM_PON_Pin, GPIO_PIN_RESET);
                        Delay_Loop(100);
                        HAL_GPIO_WritePin(CAM_PON_GPIO_Port, CAM_PON_Pin, GPIO_PIN_SET);
                        Delay_Loop(100);

                        // Reinitialize
                        if (Orion_Camera_Init(&hlpuart1) == HAL_OK) {
                            failure_count = 0;
                            Debug_Printf("[CAMERA] Reset successful\r\n");
                        }
                    }
                }
            }
        }

        // Brief delay
        osDelay(100);
    }
}

/**
 * @brief Power Management Task - Handles system power states
 */
static void PowerMgr_Task(void const *argument)
{
    for (;;) {
        // Monitor system state and manage power accordingly
        orion_system_state_t state = Orion_GetSystemState();

        switch (state) {
            case ORION_STATE_OPERATIONAL:
                // In operational mode, allow system to enter low power
                //Orion_Power_EnterStopMode();
                break;

            case ORION_STATE_SETUP:
            case ORION_STATE_INSTALLATION:
                // Keep system active during setup/installation
                osDelay(1000);
                break;

            default:
                osDelay(1000);
                break;
        }
    }
}

/**
 * @brief EXTI interrupt handler for sensor interrupts
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == INT_1_XL_PIN) {
        // Signal sensor interrupt
        osSemaphoreRelease(sensor_interrupt_sem);
        Orion_SendEvent(ORION_EVENT_SENSOR_INTERRUPT);
    }
}

/**
 * @brief RTC wakeup interrupt handler
 */
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *hrtc)
{
    // Send periodic timer event
    Orion_SendEvent(ORION_EVENT_TIMER_5MIN);
}


/**
 * @brief UART RX complete callback - Versione per interrupt normale
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) {  // USART2 per GNSS NMEA data
        Orion_GNSS_UartRxCallback(huart);
    }

    // Camera callback (LPUART1)
    Orion_Camera_UartRxCallback(huart);
}

/**
 * @brief UART error callback
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) {  // USART2 per GNSS
        Orion_GNSS_UartErrorCallback(huart);
    }

    // Camera error callback
    Orion_Camera_UartErrorCallback(huart);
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
    osDelay(1);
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
  while (1)
  {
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
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
