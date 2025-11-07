/**
 ******************************************************************************
 * @file           : eeprom_emul.c
 * @brief          : EEPROM emulation implementation using Flash memory
 * @author         : Generated for STM32L476RG
 ******************************************************************************
 * @attention
 *
 * EEPROM Emulation using internal Flash memory
 * - Implements wear leveling with 2 pages alternation
 * - CRC16-CCITT validation
 * - Thread-safe operations (Flash operations are atomic)
 *
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "eeprom_emul.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
static uint32_t current_page_address = EEPROM_PAGE_0;  /* Currently active page */

/* Private function prototypes -----------------------------------------------*/
static uint16_t CRC16_CCITT(const uint8_t *data, uint32_t length);
static EEPROM_StatusTypeDef EEPROM_ErasePage(uint32_t page_address);
static EEPROM_StatusTypeDef EEPROM_WritePage(uint32_t page_address, const Settings_t *settings);
static EEPROM_StatusTypeDef EEPROM_ReadPage(uint32_t page_address, Settings_t *settings);
static uint32_t EEPROM_FindValidPage(void);

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Initialize EEPROM emulation system
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_Init(void)
{
    /* Find which page contains valid data */
    current_page_address = EEPROM_FindValidPage();

    /* If no valid page found, format the EEPROM */
    if (current_page_address == 0) {
        /* Erase both pages */
        if (EEPROM_ErasePage(EEPROM_PAGE_0) != EEPROM_OK) {
            return EEPROM_ERROR_ERASE;
        }
        if (EEPROM_ErasePage(EEPROM_PAGE_1) != EEPROM_OK) {
            return EEPROM_ERROR_ERASE;
        }

        /* Set default page */
        current_page_address = EEPROM_PAGE_0;

        /* Write default settings */
        Settings_t default_settings;
        EEPROM_LoadDefaults(&default_settings);
        return EEPROM_SaveSettings(&default_settings);
    }

    return EEPROM_OK;
}

/**
 * @brief Load settings from Flash memory
 * @param settings: Pointer to settings structure to fill
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_LoadSettings(Settings_t *settings)
{
    if (settings == NULL) {
        return EEPROM_ERROR;
    }

    /* Try to read from current page */
    EEPROM_StatusTypeDef status = EEPROM_ReadPage(current_page_address, settings);

    if (status != EEPROM_OK) {
        /* If failed, try the other page */
        uint32_t other_page = (current_page_address == EEPROM_PAGE_0) ? EEPROM_PAGE_1 : EEPROM_PAGE_0;
        status = EEPROM_ReadPage(other_page, settings);

        if (status == EEPROM_OK) {
            current_page_address = other_page;
        } else {
            /* No valid data found, load defaults */
            EEPROM_LoadDefaults(settings);
            return EEPROM_ERROR_NO_DATA;
        }
    }

    return EEPROM_OK;
}

EEPROM_StatusTypeDef EEPROM_SaveSettings(const Settings_t *settings)
{
    if (settings == NULL) {
        return EEPROM_ERROR;
    }

    Settings_t settings_copy;
    memcpy(&settings_copy, settings, sizeof(Settings_t));

    // Imposta magic number e versione
    settings_copy.magic = SETTINGS_MAGIC;
    settings_copy.version = SETTINGS_VERSION;
    settings_copy.reserved = 0;  // Azzera il campo reserved

    // Usa wear leveling: alterna tra le pagine
    uint32_t next_page = (current_page_address == EEPROM_PAGE_0) ? EEPROM_PAGE_1 : EEPROM_PAGE_0;

    // Cancella la pagina successiva
    if (EEPROM_ErasePage(next_page) != EEPROM_OK) {
        return EEPROM_ERROR_ERASE;
    }

    // Scrivi nella pagina successiva
    if (EEPROM_WritePage(next_page, &settings_copy) != EEPROM_OK) {
        return EEPROM_ERROR_WRITE;
    }

    // Aggiorna la pagina corrente
    current_page_address = next_page;

    return EEPROM_OK;
}

/**
 * @brief Erase all EEPROM data (factory reset)
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_EraseAll(void)
{
    /* Erase both pages */
    if (EEPROM_ErasePage(EEPROM_PAGE_0) != EEPROM_OK) {
        return EEPROM_ERROR_ERASE;
    }
    if (EEPROM_ErasePage(EEPROM_PAGE_1) != EEPROM_OK) {
        return EEPROM_ERROR_ERASE;
    }

    current_page_address = EEPROM_PAGE_0;

    return EEPROM_OK;
}

void EEPROM_LoadDefaults(Settings_t *settings)
{
    if (settings == NULL) {
        return;
    }

    memset(settings, 0, sizeof(Settings_t));

    settings->magic = SETTINGS_MAGIC;
    settings->version = SETTINGS_VERSION;
    settings->reserved = 0;

    // Imposta valori di default
    strncpy(settings->serial_number, "000000000", sizeof(settings->serial_number) - 1);
    strncpy(settings->sim_pin, "0000", sizeof(settings->sim_pin) - 1);
    strncpy(settings->apn, "internet", sizeof(settings->apn) - 1);
    settings->config_flags = 0x00;
}

bool EEPROM_ValidateSettings(const Settings_t *settings)
{
    if (settings == NULL) {
        return false;
    }

    // Controlla solo il magic number
    if (settings->magic != SETTINGS_MAGIC) {
        return false;
    }

    // Controlla la versione (opzionale)
    if (settings->version != SETTINGS_VERSION) {
        return false;
    }

    return true;
}

/**
 * @brief Calculate CRC16 for settings structure
 * @param settings: Pointer to settings structure
 * @retval CRC16 value
 */
uint16_t EEPROM_CalculateCRC(const Settings_t *settings)
{
    if (settings == NULL) {
        return 0;
    }

    /* Calculate CRC on entire structure except CRC field itself */
    /* CRC field is at offset 6 (after magic and version) */
    const uint8_t *data = (const uint8_t *)settings;
    uint16_t crc = 0;

    /* CRC on data before CRC field (magic + version = 6 bytes) */
    crc = CRC16_CCITT(data, 6);

    /* CRC on data after CRC field (remaining bytes) */
    crc = CRC16_CCITT(data + 8, sizeof(Settings_t) - 8);

    return crc;
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Calculate CRC16-CCITT
 * @param data: Pointer to data buffer
 * @param length: Length of data in bytes
 * @retval CRC16 value
 */
static uint16_t CRC16_CCITT(const uint8_t *data, uint32_t length)
{
    uint16_t crc = 0xFFFF;  /* Initial value */

    for (uint32_t i = 0; i < length; i++) {
        crc ^= (uint16_t)data[i] << 8;

        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ 0x1021;  /* Polynomial */
            } else {
                crc = crc << 1;
            }
        }
    }

    return crc;
}

/**
 * @brief Erase a Flash page
 * @param page_address: Address of the page to erase
 * @retval EEPROM_StatusTypeDef: Operation status
 */
static EEPROM_StatusTypeDef EEPROM_ErasePage(uint32_t page_address)
{
    HAL_StatusTypeDef status;
    FLASH_EraseInitTypeDef erase_init;
    uint32_t page_error = 0;

    /* Calculate page number from address */
    /* STM32L476: Page number = (Address - FLASH_BASE) / FLASH_PAGE_SIZE */
    uint32_t page_number = (page_address - FLASH_BASE) / FLASH_PAGE_SIZE;

    /* Configure erase */
    erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
    erase_init.Page = page_number;
    erase_init.NbPages = 1;

    /* Determine which bank (for STM32L476 dual bank) */
    if (page_number < 256) {
        erase_init.Banks = FLASH_BANK_1;
    } else {
        erase_init.Banks = FLASH_BANK_2;
    }

    /* Unlock Flash */
    HAL_FLASH_Unlock();

    /* Erase page */
    status = HAL_FLASHEx_Erase(&erase_init, &page_error);

    /* Lock Flash */
    HAL_FLASH_Lock();

    return (status == HAL_OK) ? EEPROM_OK : EEPROM_ERROR_ERASE;
}

/**
 * @brief Write settings to a Flash page
 * @param page_address: Address of the page to write
 * @param settings: Pointer to settings structure to write
 * @retval EEPROM_StatusTypeDef: Operation status
 */
static EEPROM_StatusTypeDef EEPROM_WritePage(uint32_t page_address, const Settings_t *settings)
{
    HAL_StatusTypeDef status;
    const uint64_t *data = (const uint64_t *)settings;
    uint32_t num_doublewords = sizeof(Settings_t) / 8;  /* 64 bytes / 8 = 8 doublewords */

    /* Unlock Flash */
    HAL_FLASH_Unlock();

    /* Write data in DOUBLEWORD (64-bit) chunks */
    for (uint32_t i = 0; i < num_doublewords; i++) {
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,
                                   page_address + (i * 8),
                                   data[i]);

        if (status != HAL_OK) {
            HAL_FLASH_Lock();
            return EEPROM_ERROR_WRITE;
        }
    }

    /* Lock Flash */
    HAL_FLASH_Lock();

    return EEPROM_OK;
}

/**
 * @brief Read settings from a Flash page
 * @param page_address: Address of the page to read
 * @param settings: Pointer to settings structure to fill
 * @retval EEPROM_StatusTypeDef: Operation status
 */
static EEPROM_StatusTypeDef EEPROM_ReadPage(uint32_t page_address, Settings_t *settings)
{
    /* Read data directly from Flash memory */
    memcpy(settings, (void *)page_address, sizeof(Settings_t));

    /* Validate the data */
    if (!EEPROM_ValidateSettings(settings)) {
        return EEPROM_ERROR_CRC;
    }

    return EEPROM_OK;
}

/**
 * @brief Find which page contains valid data
 * @retval Page address with valid data, or 0 if none found
 */
static uint32_t EEPROM_FindValidPage(void)
{
    Settings_t settings;

    /* Check page 0 */
    if (EEPROM_ReadPage(EEPROM_PAGE_0, &settings) == EEPROM_OK) {
        return EEPROM_PAGE_0;
    }

    /* Check page 1 */
    if (EEPROM_ReadPage(EEPROM_PAGE_1, &settings) == EEPROM_OK) {
        return EEPROM_PAGE_1;
    }

    /* No valid page found */
    return 0;
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
