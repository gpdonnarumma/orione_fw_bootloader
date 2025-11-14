/**
 ******************************************************************************
 * @file           : boot_config.h
 * @brief          : Boot configuration manager for OTA dual-bank system
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 * @attention
 *
 * Boot configuration stored in Flash CONFIG area:
 * - Manages boot flags and firmware version info
 * - Tracks active bank (A or B)
 * - Handles update pending state
 * - Provides rollback mechanism (boot failure counter)
 *
 * Storage Location: 0x080F6000 (CONFIG_AREA_START_ADDR)
 * Size: 256 bytes (stored in first page of CONFIG area)
 *
 ******************************************************************************
 */

#ifndef BOOT_CONFIG_H
#define BOOT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Exported defines ----------------------------------------------------------*/

/* Boot config magic numbers */
#define BOOT_CONFIG_MAGIC           0x424F4F54U         /* "BOOT" in hex */
#define BOOT_CONFIG_VERSION         0x0001U             /* Version 1.0 */

/* Boot config storage location */
#define BOOT_CONFIG_ADDR            0x080F6000U         /* First page of CONFIG area */
#define BOOT_CONFIG_SIZE            256U                /* 256 bytes */

/* Boot failure threshold */
#define BOOT_MAX_FAIL_COUNT         3                   /* Max consecutive boot failures before rollback */

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Firmware bank identifier
 */
typedef enum {
    BOOT_BANK_A = 0,                /* Bank A (active application) */
    BOOT_BANK_B = 1                 /* Bank B (staging area) */
} BootConfig_BankTypeDef;

/**
 * @brief Boot configuration structure
 *
 * This structure is stored in Flash CONFIG area and contains:
 * - Boot state flags
 * - Active/staging bank information
 * - Firmware version info for both banks
 * - Boot failure counter for rollback
 *
 * Total size: 256 bytes (aligned for Flash write)
 */
typedef struct {
    /* Header (8 bytes) */
    uint32_t magic;                     /* Magic number: 0x424F4F54 ("BOOT") */
    uint16_t version;                   /* Config structure version */
    uint8_t  update_pending;            /* 1 = OTA update ready in Bank B, apply on next boot */
    uint8_t  active_bank;               /* 0 = Bank A, 1 = Bank B */

    /* Boot management (8 bytes) */
    uint8_t  boot_count;                /* Consecutive boot failure counter */
    uint8_t  reserved1[7];              /* Reserved for future use */

    /* Bank A info (16 bytes) */
    uint32_t bank_a_crc;                /* CRC32 of firmware in Bank A */
    uint32_t bank_a_size;               /* Firmware size in bytes */
    uint16_t bank_a_version_major;      /* Major version (e.g., 1) */
    uint16_t bank_a_version_minor;      /* Minor version (e.g., 4) */
    uint16_t bank_a_version_patch;      /* Patch version (e.g., 0) */
    uint16_t reserved2;

    /* Bank B info (16 bytes) */
    uint32_t bank_b_crc;                /* CRC32 of firmware in Bank B */
    uint32_t bank_b_size;               /* Firmware size in bytes */
    uint16_t bank_b_version_major;      /* Major version */
    uint16_t bank_b_version_minor;      /* Minor version */
    uint16_t bank_b_version_patch;      /* Patch version */
    uint16_t reserved3;

    /* Padding to 256 bytes */
    uint8_t  reserved4[208];            /* Reserved for future expansion */

} __attribute__((packed)) BootConfig_t;

/**
 * @brief Boot config operation result codes
 */
typedef enum {
    BOOT_CONFIG_OK = 0,                 /* Operation successful */
    BOOT_CONFIG_ERROR,                  /* Generic error */
    BOOT_CONFIG_ERROR_FLASH,            /* Flash operation failed */
    BOOT_CONFIG_ERROR_INVALID,          /* Invalid config (bad magic/CRC) */
    BOOT_CONFIG_ERROR_NOT_FOUND         /* No valid config found in Flash */
} BootConfig_StatusTypeDef;

/* Exported functions prototypes ---------------------------------------------*/

/* ========================================================================== */
/*                          Initialization                                    */
/* ========================================================================== */

/**
 * @brief Initialize boot config system
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note If no valid config found in Flash, creates default config
 * @note Default: Bank A active, no update pending
 */
BootConfig_StatusTypeDef BootConfig_Init(void);

/* ========================================================================== */
/*                          Load/Save Configuration                           */
/* ========================================================================== */

/**
 * @brief Load boot configuration from Flash
 * @param config: Pointer to config structure to fill
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Validates magic number before returning
 */
BootConfig_StatusTypeDef BootConfig_Load(BootConfig_t *config);

/**
 * @brief Save boot configuration to Flash
 * @param config: Pointer to config structure to save
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Erases config page before writing
 * @note Automatically sets magic number and version
 */
BootConfig_StatusTypeDef BootConfig_Save(const BootConfig_t *config);

/**
 * @brief Erase boot configuration (factory reset)
 * @retval BootConfig_StatusTypeDef: Operation status
 */
BootConfig_StatusTypeDef BootConfig_Erase(void);

/* ========================================================================== */
/*                          Update Management                                 */
/* ========================================================================== */

/**
 * @brief Set update pending flag (OTA update ready in Bank B)
 * @param bank_b_crc: CRC32 of firmware in Bank B
 * @param bank_b_size: Size of firmware in Bank B
 * @param major: Major version number
 * @param minor: Minor version number
 * @param patch: Patch version number
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Bootloader will apply update on next boot
 * @note This function is called by OTA update module after successful download
 */
BootConfig_StatusTypeDef BootConfig_SetUpdatePending(uint32_t bank_b_crc,
                                                      uint32_t bank_b_size,
                                                      uint16_t major,
                                                      uint16_t minor,
                                                      uint16_t patch);

/**
 * @brief Clear update pending flag
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Called by bootloader after successfully applying update
 */
BootConfig_StatusTypeDef BootConfig_ClearUpdatePending(void);

/**
 * @brief Check if OTA update is pending
 * @retval true if update pending, false otherwise
 */
bool BootConfig_IsUpdatePending(void);

/* ========================================================================== */
/*                          Bank Management                                   */
/* ========================================================================== */

/**
 * @brief Get active bank
 * @retval Active bank identifier (BOOT_BANK_A or BOOT_BANK_B)
 */
BootConfig_BankTypeDef BootConfig_GetActiveBank(void);

/**
 * @brief Set active bank
 * @param bank: Bank to set as active
 * @retval BootConfig_StatusTypeDef: Operation status
 */
BootConfig_StatusTypeDef BootConfig_SetActiveBank(BootConfig_BankTypeDef bank);

/**
 * @brief Update Bank A info after successful boot
 * @param crc: CRC32 of firmware
 * @param size: Firmware size in bytes
 * @param major: Major version
 * @param minor: Minor version
 * @param patch: Patch version
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Called by bootloader after copying Bank B → Bank A
 */
BootConfig_StatusTypeDef BootConfig_UpdateBankAInfo(uint32_t crc,
                                                     uint32_t size,
                                                     uint16_t major,
                                                     uint16_t minor,
                                                     uint16_t patch);

/* ========================================================================== */
/*                          Boot Failure Handling                             */
/* ========================================================================== */

/**
 * @brief Increment boot failure counter
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Bootloader increments this on each failed boot attempt
 * @note If counter reaches BOOT_MAX_FAIL_COUNT, triggers rollback
 */
BootConfig_StatusTypeDef BootConfig_IncrementBootCount(void);

/**
 * @brief Reset boot failure counter (successful boot)
 * @retval BootConfig_StatusTypeDef: Operation status
 *
 * @note Application should call this early in main() to indicate successful boot
 */
BootConfig_StatusTypeDef BootConfig_ResetBootCount(void);

/**
 * @brief Get current boot failure counter
 * @retval Boot failure count (0-255)
 */
uint8_t BootConfig_GetBootCount(void);

/**
 * @brief Check if boot failure threshold exceeded
 * @retval true if too many boot failures, false otherwise
 */
bool BootConfig_IsBootFailureThresholdExceeded(void);

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Validate boot configuration structure
 * @param config: Pointer to config structure
 * @retval true if valid (correct magic), false otherwise
 */
bool BootConfig_Validate(const BootConfig_t *config);

/**
 * @brief Load default boot configuration
 * @param config: Pointer to config structure to fill with defaults
 *
 * @note Default: Bank A active, no update pending, all versions = 0.0.0
 */
void BootConfig_LoadDefaults(BootConfig_t *config);

/**
 * @brief Get firmware version string
 * @param major: Major version
 * @param minor: Minor version
 * @param patch: Patch version
 * @param buffer: Output buffer (min 16 chars)
 * @param buffer_size: Size of output buffer
 *
 * @note Format: "vX.Y.Z" (e.g., "v1.4.0")
 */
void BootConfig_GetVersionString(uint16_t major, uint16_t minor, uint16_t patch,
                                 char *buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_CONFIG_H */
