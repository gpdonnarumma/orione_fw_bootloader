/**
 ******************************************************************************
 * @file           : flash_utils.c
 * @brief          : Flash memory utilities implementation for OTA update
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "flash_utils.h"

/* Private defines -----------------------------------------------------------*/
#define COPY_BUFFER_SIZE        4096        /* 4 KB buffer for flash copy */

/* Private variables ---------------------------------------------------------*/
static uint8_t copy_buffer[COPY_BUFFER_SIZE];

/* Private function prototypes -----------------------------------------------*/
static uint32_t crc32_byte(uint32_t crc, uint8_t byte);

/* ========================================================================== */
/*                          CRC32 Functions                                   */
/* ========================================================================== */

/**
 * @brief Process one byte for CRC32 calculation
 */
static uint32_t crc32_byte(uint32_t crc, uint8_t byte)
{
    crc ^= byte;

    for (int i = 0; i < 8; i++) {
        if (crc & 1) {
            crc = (crc >> 1) ^ CRC32_POLYNOMIAL;
        } else {
            crc = crc >> 1;
        }
    }

    return crc;
}

/**
 * @brief Calculate CRC32 of a memory region
 */
uint32_t FlashUtil_CalculateCRC32(const uint8_t *data, uint32_t length)
{
    if (data == NULL || length == 0) {
        return 0;
    }

    uint32_t crc = CRC32_INITIAL_VALUE;

    for (uint32_t i = 0; i < length; i++) {
        crc = crc32_byte(crc, data[i]);
    }

    return ~crc;  /* Final XOR */
}

/**
 * @brief Calculate CRC32 of a Flash memory region
 */
uint32_t FlashUtil_CalculateFlashCRC32(uint32_t address, uint32_t length)
{
    if (length == 0) {
        return 0;
    }

    const uint8_t *flash_ptr = (const uint8_t *)address;
    return FlashUtil_CalculateCRC32(flash_ptr, length);
}

/**
 * @brief Verify CRC32 of a Flash memory region
 */
bool FlashUtil_VerifyCRC32(uint32_t address, uint32_t length, uint32_t expected_crc)
{
    uint32_t calculated_crc = FlashUtil_CalculateFlashCRC32(address, length);
    return (calculated_crc == expected_crc);
}

/* ========================================================================== */
/*                          Flash Erase Functions                             */
/* ========================================================================== */

/**
 * @brief Erase a Flash memory region by address range
 */
FlashUtil_StatusTypeDef FlashUtil_EraseRegion(uint32_t start_addr, uint32_t size)
{
    HAL_StatusTypeDef hal_status;
    FLASH_EraseInitTypeDef erase_init;
    uint32_t page_error = 0;

    /* Validate address range */
    if (start_addr < FLASH_BASE_ADDR ||
        start_addr + size > FLASH_BASE_ADDR + FLASH_TOTAL_SIZE) {
        return FLASH_UTIL_ERROR_RANGE;
    }

    /* Check alignment */
    if ((start_addr % FLASH_PAGE_SIZE) != 0) {
        return FLASH_UTIL_ERROR_ALIGNMENT;
    }

    /* Calculate number of pages to erase */
    uint32_t num_pages = (size + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE;
    uint32_t start_page = FlashUtil_GetPageNumber(start_addr);

    /* Configure erase operation */
    erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
    erase_init.Page = start_page;
    erase_init.NbPages = num_pages;
    erase_init.Banks = FlashUtil_GetHALBankNumber(start_addr);

    /* Unlock Flash */
    hal_status = HAL_FLASH_Unlock();
    if (hal_status != HAL_OK) {
        return FLASH_UTIL_ERROR_LOCKED;
    }

    /* Erase pages */
    hal_status = HAL_FLASHEx_Erase(&erase_init, &page_error);

    /* Lock Flash */
    HAL_FLASH_Lock();

    if (hal_status != HAL_OK) {
        return FLASH_UTIL_ERROR_ERASE;
    }

    return FLASH_UTIL_OK;
}

/**
 * @brief Erase an entire firmware bank
 */
FlashUtil_StatusTypeDef FlashUtil_EraseBank(FlashUtil_BankTypeDef bank)
{
    uint32_t start_addr;
    uint32_t size;

    if (bank == FLASH_BANK_A) {
        start_addr = BANK_A_START_ADDR;
        size = BANK_A_SIZE;
    } else if (bank == FLASH_BANK_B) {
        start_addr = BANK_B_START_ADDR;
        size = BANK_B_SIZE;
    } else {
        return FLASH_UTIL_ERROR_RANGE;
    }

    return FlashUtil_EraseRegion(start_addr, size);
}

/**
 * @brief Erase config area
 */
FlashUtil_StatusTypeDef FlashUtil_EraseConfigArea(void)
{
    return FlashUtil_EraseRegion(CONFIG_AREA_START_ADDR, CONFIG_AREA_SIZE);
}

/* ========================================================================== */
/*                          Flash Write Functions                             */
/* ========================================================================== */

/**
 * @brief Write data to Flash memory
 */
FlashUtil_StatusTypeDef FlashUtil_Write(uint32_t address, const uint8_t *data, uint32_t length)
{
    HAL_StatusTypeDef hal_status;

    /* Validate inputs */
    if (data == NULL || length == 0) {
        return FLASH_UTIL_ERROR;
    }

    /* Check address alignment */
    if (!FlashUtil_IsAddressAligned(address)) {
        return FLASH_UTIL_ERROR_ALIGNMENT;
    }

    /* Validate address range */
    if (address < FLASH_BASE_ADDR ||
        address + length > FLASH_BASE_ADDR + FLASH_TOTAL_SIZE) {
        return FLASH_UTIL_ERROR_RANGE;
    }

    /* Unlock Flash */
    hal_status = HAL_FLASH_Unlock();
    if (hal_status != HAL_OK) {
        return FLASH_UTIL_ERROR_LOCKED;
    }

    /* Write data in DOUBLEWORD (64-bit) chunks */
    uint32_t num_doublewords = length / FLASH_WRITE_ALIGNMENT;
    const uint64_t *data64 = (const uint64_t *)data;

    for (uint32_t i = 0; i < num_doublewords; i++) {
        hal_status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,
                                       address + (i * FLASH_WRITE_ALIGNMENT),
                                       data64[i]);

        if (hal_status != HAL_OK) {
            HAL_FLASH_Lock();
            return FLASH_UTIL_ERROR_WRITE;
        }
    }

    /* Lock Flash */
    HAL_FLASH_Lock();

    return FLASH_UTIL_OK;
}

/**
 * @brief Write data to Flash with automatic padding
 */
FlashUtil_StatusTypeDef FlashUtil_WriteWithPadding(uint32_t address, const uint8_t *data, uint32_t length)
{
    if (data == NULL || length == 0) {
        return FLASH_UTIL_ERROR;
    }

    /* Calculate padded length */
    uint32_t padded_length = FlashUtil_RoundUpToAlignment(length);

    /* If already aligned, use direct write */
    if (padded_length == length) {
        return FlashUtil_Write(address, data, length);
    }

    /* Create padded buffer */
    uint8_t padded_buffer[padded_length];
    memcpy(padded_buffer, data, length);

    /* Fill padding with 0xFF */
    memset(padded_buffer + length, 0xFF, padded_length - length);

    return FlashUtil_Write(address, padded_buffer, padded_length);
}

/* ========================================================================== */
/*                          Flash Copy Functions                              */
/* ========================================================================== */

/**
 * @brief Copy data from one Flash region to another
 */
FlashUtil_StatusTypeDef FlashUtil_Copy(uint32_t src_addr, uint32_t dst_addr, uint32_t length)
{
    FlashUtil_StatusTypeDef status;
    uint32_t remaining = length;
    uint32_t offset = 0;

    /* Validate inputs */
    if (length == 0) {
        return FLASH_UTIL_ERROR;
    }

    /* Copy in chunks to manage RAM usage */
    while (remaining > 0) {
        uint32_t chunk_size = (remaining > COPY_BUFFER_SIZE) ? COPY_BUFFER_SIZE : remaining;

        /* Read from source */
        const uint8_t *src_ptr = (const uint8_t *)(src_addr + offset);
        memcpy(copy_buffer, src_ptr, chunk_size);

        /* Round up to alignment if this is the last chunk */
        uint32_t write_size = chunk_size;
        if (remaining <= COPY_BUFFER_SIZE) {
            write_size = FlashUtil_RoundUpToAlignment(chunk_size);

            /* Pad with 0xFF if needed */
            if (write_size > chunk_size) {
                memset(copy_buffer + chunk_size, 0xFF, write_size - chunk_size);
            }
        }

        /* Write to destination */
        status = FlashUtil_Write(dst_addr + offset, copy_buffer, write_size);
        if (status != FLASH_UTIL_OK) {
            return status;
        }

        offset += chunk_size;
        remaining -= chunk_size;
    }

    return FLASH_UTIL_OK;
}

/**
 * @brief Copy firmware from Bank B to Bank A
 */
FlashUtil_StatusTypeDef FlashUtil_CopyBankBToA(uint32_t length)
{
    FlashUtil_StatusTypeDef status;

    /* Validate length */
    if (length == 0 || length > BANK_A_SIZE) {
        return FLASH_UTIL_ERROR_RANGE;
    }

    /* Erase Bank A */
    status = FlashUtil_EraseBank(FLASH_BANK_A);
    if (status != FLASH_UTIL_OK) {
        return status;
    }

    /* Copy from Bank B to Bank A */
    status = FlashUtil_Copy(BANK_B_START_ADDR, BANK_A_START_ADDR, length);
    if (status != FLASH_UTIL_OK) {
        return status;
    }

    return FLASH_UTIL_OK;
}

/**
 * @brief Copy firmware from Bank A to Bank B (for backup)
 */
FlashUtil_StatusTypeDef FlashUtil_CopyBankAToB(uint32_t length)
{
    FlashUtil_StatusTypeDef status;

    /* Validate length */
    if (length == 0 || length > BANK_B_SIZE) {
        return FLASH_UTIL_ERROR_RANGE;
    }

    /* Erase Bank B */
    status = FlashUtil_EraseBank(FLASH_BANK_B);
    if (status != FLASH_UTIL_OK) {
        return status;
    }

    /* Copy from Bank A to Bank B */
    status = FlashUtil_Copy(BANK_A_START_ADDR, BANK_B_START_ADDR, length);
    if (status != FLASH_UTIL_OK) {
        return status;
    }

    return FLASH_UTIL_OK;
}

/* ========================================================================== */
/*                          Flash Verify Functions                            */
/* ========================================================================== */

/**
 * @brief Verify that a Flash region matches expected data
 */
bool FlashUtil_Verify(uint32_t address, const uint8_t *expected_data, uint32_t length)
{
    if (expected_data == NULL || length == 0) {
        return false;
    }

    const uint8_t *flash_ptr = (const uint8_t *)address;

    return (memcmp(flash_ptr, expected_data, length) == 0);
}

/**
 * @brief Check if a Flash region is erased (all 0xFF)
 */
bool FlashUtil_IsErased(uint32_t address, uint32_t length)
{
    if (length == 0) {
        return true;
    }

    const uint8_t *flash_ptr = (const uint8_t *)address;

    for (uint32_t i = 0; i < length; i++) {
        if (flash_ptr[i] != 0xFF) {
            return false;
        }
    }

    return true;
}

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Get start address of a firmware bank
 */
uint32_t FlashUtil_GetBankStartAddress(FlashUtil_BankTypeDef bank)
{
    if (bank == FLASH_BANK_A) {
        return BANK_A_START_ADDR;
    } else if (bank == FLASH_BANK_B) {
        return BANK_B_START_ADDR;
    }

    return 0;
}

/**
 * @brief Get size of a firmware bank
 */
uint32_t FlashUtil_GetBankSize(FlashUtil_BankTypeDef bank)
{
    if (bank == FLASH_BANK_A) {
        return BANK_A_SIZE;
    } else if (bank == FLASH_BANK_B) {
        return BANK_B_SIZE;
    }

    return 0;
}

/**
 * @brief Check if an address is within a valid bank range
 */
bool FlashUtil_IsAddressInBank(uint32_t address, FlashUtil_BankTypeDef bank)
{
    uint32_t start_addr = FlashUtil_GetBankStartAddress(bank);
    uint32_t size = FlashUtil_GetBankSize(bank);

    if (start_addr == 0 || size == 0) {
        return false;
    }

    return (address >= start_addr && address < start_addr + size);
}

/**
 * @brief Check if an address is properly aligned for Flash write
 */
bool FlashUtil_IsAddressAligned(uint32_t address)
{
    return ((address % FLASH_WRITE_ALIGNMENT) == 0);
}

/**
 * @brief Round up size to nearest 8-byte boundary
 */
uint32_t FlashUtil_RoundUpToAlignment(uint32_t size)
{
    return ((size + FLASH_WRITE_ALIGNMENT - 1) / FLASH_WRITE_ALIGNMENT) * FLASH_WRITE_ALIGNMENT;
}

/* ========================================================================== */
/*                          Low-Level HAL Wrappers                            */
/* ========================================================================== */

/**
 * @brief Unlock Flash for write/erase operations
 */
FlashUtil_StatusTypeDef FlashUtil_Unlock(void)
{
    HAL_StatusTypeDef status = HAL_FLASH_Unlock();
    return (status == HAL_OK) ? FLASH_UTIL_OK : FLASH_UTIL_ERROR_LOCKED;
}

/**
 * @brief Lock Flash after write/erase operations
 */
FlashUtil_StatusTypeDef FlashUtil_Lock(void)
{
    HAL_StatusTypeDef status = HAL_FLASH_Lock();
    return (status == HAL_OK) ? FLASH_UTIL_OK : FLASH_UTIL_ERROR_LOCKED;
}

/**
 * @brief Get Flash page number from address
 */
uint32_t FlashUtil_GetPageNumber(uint32_t address)
{
    /* STM32L476: Page number = (Address - FLASH_BASE) / Page_Size */
    return (address - FLASH_BASE) / FLASH_PAGE_SIZE;
}

/**
 * @brief Get Flash bank number from address (for STM32L4 dual-bank mode)
 */
uint32_t FlashUtil_GetHALBankNumber(uint32_t address)
{
    /* STM32L476RG has 512 pages total (256 per bank in dual-bank mode) */
    /* Bank 1: pages 0-255, Bank 2: pages 256-511 */
    uint32_t page_number = FlashUtil_GetPageNumber(address);

    if (page_number < 256) {
        return FLASH_BANK_1;
    } else {
        return FLASH_BANK_2;
    }
}

/************************ (C) COPYRIGHT ORIONE Team *****END OF FILE****/
