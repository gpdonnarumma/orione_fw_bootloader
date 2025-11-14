/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : OTA Bootloader main program
  * @author         : ORIONE Team - OTA Implementation
  ******************************************************************************
  * @attention
  *
  * OTA Bootloader for dual-bank firmware update system
  *
  * Boot sequence:
  * 1. Initialize HAL and system clock
  * 2. Load boot configuration from Flash
  * 3. Check if OTA update is pending
  * 4. If update pending:
  *    - Verify firmware in Bank B (header + CRC32)
  *    - Copy Bank B → Bank A
  *    - Update boot configuration
  * 5. Verify firmware in Bank A
  * 6. Jump to application @ 0x08006000
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "../../Core/Inc/boot_config.h"
#include "../../Core/Inc/fw_header.h"
#include "../../Core/Inc/flash_utils.h"

/* Private typedef -----------------------------------------------------------*/
typedef void (*pFunction)(void);

/* Private variables ---------------------------------------------------------*/

/* Private function prototypes -----------------------------------------------*/
static void SystemClock_Config(void);
static void JumpToApplication(uint32_t app_address);

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  BootConfig_StatusTypeDef boot_status;
  BootConfig_t boot_config;
  FwHeader_t fw_header;
  FwHeader_StatusTypeDef fw_status;
  uint32_t app_address;

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize boot configuration system */
  boot_status = BootConfig_Init();
  if (boot_status != BOOT_CONFIG_OK) {
    /* Boot config init failed - try to continue anyway */
  }

  /* Load boot configuration */
  boot_status = BootConfig_Load(&boot_config);
  if (boot_status != BOOT_CONFIG_OK) {
    /* Failed to load config - use defaults and continue */
  }

  /* Check if OTA update is pending */
  if (BootConfig_IsUpdatePending()) {

    /* Read firmware header from Bank B */
    fw_status = FwHeader_ReadBankB(&fw_header);

    if (fw_status == FW_HEADER_OK && FwHeader_Validate(&fw_header)) {

      /* Verify firmware integrity in Bank B */
      uint32_t bank_b_fw_start = FwHeader_GetFirmwareStartAddress(FW_HEADER_BANK_B_ADDR);

      if (FwHeader_VerifyFirmware(&fw_header, bank_b_fw_start)) {

        /* Firmware in Bank B is valid - copy to Bank A */
        FlashUtil_StatusTypeDef flash_status;
        uint32_t total_size = FW_HEADER_SIZE + fw_header.firmware_size;

        flash_status = FlashUtil_CopyBankBToA(total_size);

        if (flash_status == FLASH_UTIL_OK) {
          /* Update successful - update boot configuration */
          BootConfig_UpdateBankAInfo(fw_header.firmware_crc32,
                                     fw_header.firmware_size,
                                     fw_header.fw_version_major,
                                     fw_header.fw_version_minor,
                                     fw_header.fw_version_patch);

          /* Clear update pending flag */
          BootConfig_ClearUpdatePending();
        }
      }
    }

    /* Clear update pending even if failed (avoid boot loop) */
    BootConfig_ClearUpdatePending();
  }

  /* Verify firmware in Bank A before jumping */
  fw_status = FwHeader_ReadBankA(&fw_header);

  if (fw_status == FW_HEADER_OK && FwHeader_Validate(&fw_header)) {

    /* Verify firmware integrity */
    uint32_t bank_a_fw_start = FwHeader_GetFirmwareStartAddress(FW_HEADER_BANK_A_ADDR);

    if (FwHeader_VerifyFirmware(&fw_header, bank_a_fw_start)) {
      /* Firmware is valid - jump to application */
      app_address = FW_HEADER_BANK_A_ADDR;
      JumpToApplication(app_address);
    }
  }

  /* If we reach here, no valid firmware found - halt */
  Error_Handler();

  /* Infinite loop */
  while (1)
  {
  }
}

/**
  * @brief Jump to application
  * @param app_address: Application start address
  * @retval None
  */
static void JumpToApplication(uint32_t app_address)
{
  pFunction jump_to_app;
  uint32_t jump_address;

  /* Check if valid stack pointer (application vector table) */
  if (((*(__IO uint32_t*)app_address) & 0x2FFE0000) == 0x20000000) {

    /* Get jump address from application reset vector */
    jump_address = *(__IO uint32_t*)(app_address + 4);
    jump_to_app = (pFunction)jump_address;

    /* Initialize application's Stack Pointer */
    __set_MSP(*(__IO uint32_t*)app_address);

    /* Deinitialize HAL */
    HAL_DeInit();

    /* Disable all interrupts */
    __disable_irq();

    /* Set vector table offset to application */
    SCB->VTOR = app_address;

    /* Jump to application */
    jump_to_app();
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /* Configure the main internal regulator output voltage */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /* Initializes the RCC Oscillators according to the specified parameters */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /* Initializes the CPU, AHB and APB buses clocks */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* Disable all interrupts */
  __disable_irq();

  /* Infinite loop */
  while (1)
  {
  }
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
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
}
#endif /* USE_FULL_ASSERT */

/************************ (C) COPYRIGHT ORIONE Team *****END OF FILE****/
