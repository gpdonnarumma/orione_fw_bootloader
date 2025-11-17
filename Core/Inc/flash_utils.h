/**
 ******************************************************************************
 * @file           : flash_utils.h
 * @brief          : Flash memory utilities for OTA firmware update
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 * @attention
 *
 * Flash utilities for dual-bank OTA update system:
 * - CRC32 calculation for firmware integrity verification
 * - Flash bank erase operations
 * - Flash bank copy operations
 * - Flash write operations with doubleword alignment
 *
 * Memory Layout:
 *   0x08000000 - 0x08005FFF  (24 KB)  : Bootloader
 *   0x08006000 - 0x0807DFFF  (480 KB) : Firmware Bank A (Active)
 *   0x0807E000 - 0x080F5FFF  (480 KB) : Firmware Bank B (Staging)
 *   0x080F6000 - 0x080FEFFF  (36 KB)  : Config Area
 *   0x080FF000 - 0x080FFFFF  (4 KB)   : EEPROM Emulation
 *
 ******************************************************************************
 */

#ifndef FLASH_UTILS_H
#define FLASH_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Exported defines ----------------------------------------------------------*/

/* Flash Memory Map for OTA */
#define FLASH_BASE_ADDR             0x08000000U
#define FLASH_TOTAL_SIZE            (1024 * 1024)       /* 1024 KB */
#ifndef FLASH_PAGE_SIZE
#define FLASH_PAGE_SIZE             2048U               /* 2 KB per page */
#endif

/* Bootloader */
#define BOOTLOADER_START_ADDR       0x08000000U
#define BOOTLOADER_SIZE             (24 * 1024)         /* 24 KB */
#define BOOTLOADER_END_ADDR         (BOOTLOADER_START_ADDR + BOOTLOADER_SIZE - 1)

/* Firmware Bank A (Active Application) */
#define BANK_A_START_ADDR           0x08006000U
#define BANK_A_SIZE                 (480 * 1024)        /* 480 KB */
#define BANK_A_END_ADDR             (BANK_A_START_ADDR + BANK_A_SIZE - 1)

/* Firmware Bank B (Staging for OTA) */
#define BANK_B_START_ADDR           0x0807E000U
#define BANK_B_SIZE                 (480 * 1024)        /* 480 KB */
#define BANK_B_END_ADDR             (BANK_B_START_ADDR + BANK_B_SIZE - 1)

/* Config Area (Boot flags, etc.) */
#define CONFIG_AREA_START_ADDR      0x080F6000U
#define CONFIG_AREA_SIZE            (36 * 1024)         /* 36 KB */
#define CONFIG_AREA_END_ADDR        (CONFIG_AREA_START_ADDR + CONFIG_AREA_SIZE - 1)

/* EEPROM Emulation (existing) */
#define EEPROM_START_ADDR           0x080FF000U
#define EEPROM_SIZE                 (4 * 1024)          /* 4 KB */
#define EEPROM_END_ADDR             (EEPROM_START_ADDR + EEPROM_SIZE - 1)

/* Flash write alignment */
#define FLASH_WRITE_ALIGNMENT       8U                  /* DOUBLEWORD = 8 bytes */

/* CRC32 Configuration */
#define CRC32_INITIAL_VALUE         0xFFFFFFFFU
#define CRC32_POLYNOMIAL            0xEDB88320U         /* IEEE 802.3 polynomial */

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Flash operation result codes
 */
typedef enum {
    FLASH_UTIL_OK = 0,              /* Operation successful */
    FLASH_UTIL_ERROR,               /* Generic error */
    FLASH_UTIL_ERROR_ERASE,         /* Flash erase failed */
    FLASH_UTIL_ERROR_WRITE,         /* Flash write failed */
    FLASH_UTIL_ERROR_VERIFY,        /* Flash verify failed */
    FLASH_UTIL_ERROR_ALIGNMENT,     /* Address/size alignment error */
    FLASH_UTIL_ERROR_RANGE,         /* Address out of valid range */
    FLASH_UTIL_ERROR_LOCKED,        /* Flash is locked */
    FLASH_UTIL_ERROR_TIMEOUT        /* Operation timeout */
} FlashUtil_StatusTypeDef;

/**
 * @brief Firmware bank identifier
 */
typedef enum {
    FLASH_BANK_A = 0,               /* Active firmware bank */
    FLASH_BANK_B = 1                /* Staging firmware bank */
} FlashUtil_BankTypeDef;

/* Exported functions prototypes ---------------------------------------------*/

/* ========================================================================== */
/*                          CRC32 Functions                                   */
/* ========================================================================== */

/**
 * @brief Calculate CRC32 of a memory region
 * @param data: Pointer to data buffer
 * @param length: Length of data in bytes
 * @retval CRC32 value
 *
 * @note Uses software CRC32 calculation (IEEE 802.3 polynomial)
 * @note For large regions, consider using hardware CRC peripheral (CRC unit)
 */
uint32_t FlashUtil_CalculateCRC32(const uint8_t *data, uint32_t length);

/**
 * @brief Calculate CRC32 of a Flash memory region
 * @param address: Start address in Flash
 * @param length: Length in bytes
 * @retval CRC32 value
 *
 * @note Reads directly from Flash memory
 */
uint32_t FlashUtil_CalculateFlashCRC32(uint32_t address, uint32_t length);

/**
 * @brief Verify CRC32 of a Flash memory region
 * @param address: Start address in Flash
 * @param length: Length in bytes
 * @param expected_crc: Expected CRC32 value
 * @retval true if CRC matches, false otherwise
 */
bool FlashUtil_VerifyCRC32(uint32_t address, uint32_t length, uint32_t expected_crc);

/* ========================================================================== */
/*                          Flash Erase Functions                             */
/* ========================================================================== */

/**
 * @brief Erase a Flash memory region by address range
 * @param start_addr: Start address (must be page-aligned)
 * @param size: Size in bytes (will be rounded up to page boundary)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Address must be page-aligned (2 KB)
 * @note Size will be rounded up to nearest page boundary
 * @note Operation is blocking (can take several seconds for large regions)
 */
FlashUtil_StatusTypeDef FlashUtil_EraseRegion(uint32_t start_addr, uint32_t size);

/**
 * @brief Erase an entire firmware bank
 * @param bank: Bank identifier (FLASH_BANK_A or FLASH_BANK_B)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Erases 480 KB (takes ~10-15 seconds)
 * @note Blocks execution during erase
 */
FlashUtil_StatusTypeDef FlashUtil_EraseBank(FlashUtil_BankTypeDef bank);

/**
 * @brief Erase config area
 * @retval FlashUtil_StatusTypeDef: Operation status
 */
FlashUtil_StatusTypeDef FlashUtil_EraseConfigArea(void);

/* ========================================================================== */
/*                          Flash Write Functions                             */
/* ========================================================================== */

/**
 * @brief Write data to Flash memory
 * @param address: Destination address in Flash (must be 8-byte aligned)
 * @param data: Pointer to source data
 * @param length: Length in bytes (will be rounded up to 8-byte boundary)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Address must be 8-byte aligned (DOUBLEWORD)
 * @note Length will be padded to 8-byte boundary (padding filled with 0xFF)
 * @note Flash must be erased before writing (0xFF state)
 */
FlashUtil_StatusTypeDef FlashUtil_Write(uint32_t address, const uint8_t *data, uint32_t length);

/**
 * @brief Write data to Flash with automatic padding
 * @param address: Destination address in Flash (must be 8-byte aligned)
 * @param data: Pointer to source data
 * @param length: Length in bytes (any size, will be padded)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Automatically pads data to 8-byte boundary with 0xFF
 */
FlashUtil_StatusTypeDef FlashUtil_WriteWithPadding(uint32_t address, const uint8_t *data, uint32_t length);

/* ========================================================================== */
/*                          Flash Copy Functions                              */
/* ========================================================================== */

/**
 * @brief Copy data from one Flash region to another
 * @param src_addr: Source address in Flash
 * @param dst_addr: Destination address in Flash (must be erased)
 * @param length: Length in bytes
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Destination must be already erased
 * @note Copies in 4 KB chunks to manage RAM buffer
 */
FlashUtil_StatusTypeDef FlashUtil_Copy(uint32_t src_addr, uint32_t dst_addr, uint32_t length);

/**
 * @brief Copy firmware from Bank B to Bank A
 * @param length: Length in bytes (firmware size)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Automatically erases Bank A before copying
 * @note This is the main function used by bootloader for OTA update
 */
FlashUtil_StatusTypeDef FlashUtil_CopyBankBToA(uint32_t length);

/**
 * @brief Copy firmware from Bank A to Bank B (for backup)
 * @param length: Length in bytes (firmware size)
 * @retval FlashUtil_StatusTypeDef: Operation status
 *
 * @note Automatically erases Bank B before copying
 */
FlashUtil_StatusTypeDef FlashUtil_CopyBankAToB(uint32_t length);

/* ========================================================================== */
/*                          Flash Verify Functions                            */
/* ========================================================================== */

/**
 * @brief Verify that a Flash region matches expected data
 * @param address: Flash address to verify
 * @param expected_data: Expected data buffer
 * @param length: Length in bytes
 * @retval true if data matches, false otherwise
 */
bool FlashUtil_Verify(uint32_t address, const uint8_t *expected_data, uint32_t length);

/**
 * @brief Check if a Flash region is erased (all 0xFF)
 * @param address: Flash address to check
 * @param length: Length in bytes
 * @retval true if erased, false otherwise
 */
bool FlashUtil_IsErased(uint32_t address, uint32_t length);

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Get start address of a firmware bank
 * @param bank: Bank identifier
 * @retval Start address of the bank
 */
uint32_t FlashUtil_GetBankStartAddress(FlashUtil_BankTypeDef bank);

/**
 * @brief Get size of a firmware bank
 * @param bank: Bank identifier
 * @retval Size of the bank in bytes
 */
uint32_t FlashUtil_GetBankSize(FlashUtil_BankTypeDef bank);

/**
 * @brief Check if an address is within a valid bank range
 * @param address: Address to check
 * @param bank: Bank identifier
 * @retval true if address is within bank range, false otherwise
 */
bool FlashUtil_IsAddressInBank(uint32_t address, FlashUtil_BankTypeDef bank);

/**
 * @brief Check if an address is properly aligned for Flash write
 * @param address: Address to check
 * @retval true if aligned to 8 bytes, false otherwise
 */
bool FlashUtil_IsAddressAligned(uint32_t address);

/**
 * @brief Round up size to nearest 8-byte boundary
 * @param size: Size in bytes
 * @retval Rounded size
 */
uint32_t FlashUtil_RoundUpToAlignment(uint32_t size);

/* ========================================================================== */
/*                          Low-Level HAL Wrappers                            */
/* ========================================================================== */

/**
 * @brief Unlock Flash for write/erase operations
 * @retval FlashUtil_StatusTypeDef: Operation status
 */
FlashUtil_StatusTypeDef FlashUtil_Unlock(void);

/**
 * @brief Lock Flash after write/erase operations
 * @retval FlashUtil_StatusTypeDef: Operation status
 */
FlashUtil_StatusTypeDef FlashUtil_Lock(void);

/**
 * @brief Get Flash page number from address
 * @param address: Flash address
 * @retval Page number (0-511 for STM32L476)
 */
uint32_t FlashUtil_GetPageNumber(uint32_t address);

/**
 * @brief Get Flash bank number from address (for STM32L4 dual-bank mode)
 * @param address: Flash address
 * @retval Bank number: FLASH_BANK_1 or FLASH_BANK_2
 */
uint32_t FlashUtil_GetHALBankNumber(uint32_t address);

#ifdef __cplusplus
}
#endif

#endif /* FLASH_UTILS_H */
