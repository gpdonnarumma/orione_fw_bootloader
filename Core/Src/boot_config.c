/**
 ******************************************************************************
 * @file           : boot_config.c
 * @brief          : Boot configuration manager implementation
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "boot_config.h"
#include "flash_utils.h"
#include <stdio.h>

/* Private variables ---------------------------------------------------------*/
static BootConfig_t current_config;
static bool config_loaded = false;

/* ========================================================================== */
/*                          Initialization                                    */
/* ========================================================================== */

/**
 * @brief Initialize boot config system
 */
BootConfig_StatusTypeDef BootConfig_Init(void)
{
    BootConfig_StatusTypeDef status;

    /* Try to load existing config */
    status = BootConfig_Load(&current_config);

    if (status == BOOT_CONFIG_ERROR_NOT_FOUND || status == BOOT_CONFIG_ERROR_INVALID) {
        /* No valid config found, create default */
        BootConfig_LoadDefaults(&current_config);
        status = BootConfig_Save(&current_config);

        if (status != BOOT_CONFIG_OK) {
            return status;
        }
    }

    config_loaded = true;
    return BOOT_CONFIG_OK;
}

/* ========================================================================== */
/*                          Load/Save Configuration                           */
/* ========================================================================== */

/**
 * @brief Load boot configuration from Flash
 */
BootConfig_StatusTypeDef BootConfig_Load(BootConfig_t *config)
{
    if (config == NULL) {
        return BOOT_CONFIG_ERROR;
    }

    /* Read directly from Flash */
    const BootConfig_t *flash_config = (const BootConfig_t *)BOOT_CONFIG_ADDR;
    memcpy(config, flash_config, sizeof(BootConfig_t));

    /* Validate */
    if (!BootConfig_Validate(config)) {
        return BOOT_CONFIG_ERROR_INVALID;
    }

    return BOOT_CONFIG_OK;
}

/**
 * @brief Save boot configuration to Flash
 */
BootConfig_StatusTypeDef BootConfig_Save(const BootConfig_t *config)
{
    FlashUtil_StatusTypeDef flash_status;
    BootConfig_t config_copy;

    if (config == NULL) {
        return BOOT_CONFIG_ERROR;
    }

    /* Prepare config with magic and version */
    memcpy(&config_copy, config, sizeof(BootConfig_t));
    config_copy.magic = BOOT_CONFIG_MAGIC;
    config_copy.version = BOOT_CONFIG_VERSION;

    /* Erase config page (first page of config area) */
    flash_status = FlashUtil_EraseRegion(BOOT_CONFIG_ADDR, FLASH_PAGE_SIZE);
    if (flash_status != FLASH_UTIL_OK) {
        return BOOT_CONFIG_ERROR_FLASH;
    }

    /* Write config to Flash */
    flash_status = FlashUtil_Write(BOOT_CONFIG_ADDR, (const uint8_t *)&config_copy, sizeof(BootConfig_t));
    if (flash_status != FLASH_UTIL_OK) {
        return BOOT_CONFIG_ERROR_FLASH;
    }

    /* Update cached config */
    memcpy(&current_config, &config_copy, sizeof(BootConfig_t));
    config_loaded = true;

    return BOOT_CONFIG_OK;
}

/**
 * @brief Erase boot configuration (factory reset)
 */
BootConfig_StatusTypeDef BootConfig_Erase(void)
{
    FlashUtil_StatusTypeDef flash_status;

    /* Erase config page */
    flash_status = FlashUtil_EraseRegion(BOOT_CONFIG_ADDR, FLASH_PAGE_SIZE);
    if (flash_status != FLASH_UTIL_OK) {
        return BOOT_CONFIG_ERROR_FLASH;
    }

    config_loaded = false;
    return BOOT_CONFIG_OK;
}

/* ========================================================================== */
/*                          Update Management                                 */
/* ========================================================================== */

/**
 * @brief Set update pending flag (OTA update ready in Bank B)
 */
BootConfig_StatusTypeDef BootConfig_SetUpdatePending(uint32_t bank_b_crc,
                                                      uint32_t bank_b_size,
                                                      uint16_t major,
                                                      uint16_t minor,
                                                      uint16_t patch)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            BootConfig_LoadDefaults(&config);
        }
    }

    /* Set update pending */
    config.update_pending = 1;

    /* Update Bank B info */
    config.bank_b_crc = bank_b_crc;
    config.bank_b_size = bank_b_size;
    config.bank_b_version_major = major;
    config.bank_b_version_minor = minor;
    config.bank_b_version_patch = patch;

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/**
 * @brief Clear update pending flag
 */
BootConfig_StatusTypeDef BootConfig_ClearUpdatePending(void)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            return status;
        }
    }

    /* Clear flag */
    config.update_pending = 0;

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/**
 * @brief Check if OTA update is pending
 */
bool BootConfig_IsUpdatePending(void)
{
    if (config_loaded) {
        return (current_config.update_pending != 0);
    }

    BootConfig_t config;
    if (BootConfig_Load(&config) == BOOT_CONFIG_OK) {
        return (config.update_pending != 0);
    }

    return false;
}

/* ========================================================================== */
/*                          Bank Management                                   */
/* ========================================================================== */

/**
 * @brief Get active bank
 */
BootConfig_BankTypeDef BootConfig_GetActiveBank(void)
{
    if (config_loaded) {
        return (current_config.active_bank == 1) ? BOOT_BANK_B : BOOT_BANK_A;
    }

    BootConfig_t config;
    if (BootConfig_Load(&config) == BOOT_CONFIG_OK) {
        return (config.active_bank == 1) ? BOOT_BANK_B : BOOT_BANK_A;
    }

    return BOOT_BANK_A;  /* Default */
}

/**
 * @brief Set active bank
 */
BootConfig_StatusTypeDef BootConfig_SetActiveBank(BootConfig_BankTypeDef bank)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            BootConfig_LoadDefaults(&config);
        }
    }

    /* Set active bank */
    config.active_bank = (bank == BOOT_BANK_B) ? 1 : 0;

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/**
 * @brief Update Bank A info after successful boot
 */
BootConfig_StatusTypeDef BootConfig_UpdateBankAInfo(uint32_t crc,
                                                     uint32_t size,
                                                     uint16_t major,
                                                     uint16_t minor,
                                                     uint16_t patch)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            BootConfig_LoadDefaults(&config);
        }
    }

    /* Update Bank A info */
    config.bank_a_crc = crc;
    config.bank_a_size = size;
    config.bank_a_version_major = major;
    config.bank_a_version_minor = minor;
    config.bank_a_version_patch = patch;

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/* ========================================================================== */
/*                          Boot Failure Handling                             */
/* ========================================================================== */

/**
 * @brief Increment boot failure counter
 */
BootConfig_StatusTypeDef BootConfig_IncrementBootCount(void)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            BootConfig_LoadDefaults(&config);
        }
    }

    /* Increment counter (with overflow protection) */
    if (config.boot_count < 255) {
        config.boot_count++;
    }

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/**
 * @brief Reset boot failure counter (successful boot)
 */
BootConfig_StatusTypeDef BootConfig_ResetBootCount(void)
{
    BootConfig_t config;

    /* Load current config */
    if (config_loaded) {
        memcpy(&config, &current_config, sizeof(BootConfig_t));
    } else {
        BootConfig_StatusTypeDef status = BootConfig_Load(&config);
        if (status != BOOT_CONFIG_OK) {
            BootConfig_LoadDefaults(&config);
        }
    }

    /* Reset counter */
    config.boot_count = 0;

    /* Save to Flash */
    return BootConfig_Save(&config);
}

/**
 * @brief Get current boot failure counter
 */
uint8_t BootConfig_GetBootCount(void)
{
    if (config_loaded) {
        return current_config.boot_count;
    }

    BootConfig_t config;
    if (BootConfig_Load(&config) == BOOT_CONFIG_OK) {
        return config.boot_count;
    }

    return 0;
}

/**
 * @brief Check if boot failure threshold exceeded
 */
bool BootConfig_IsBootFailureThresholdExceeded(void)
{
    return (BootConfig_GetBootCount() >= BOOT_MAX_FAIL_COUNT);
}

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Validate boot configuration structure
 */
bool BootConfig_Validate(const BootConfig_t *config)
{
    if (config == NULL) {
        return false;
    }

    /* Check magic number */
    if (config->magic != BOOT_CONFIG_MAGIC) {
        return false;
    }

    /* Check version (optional - for future compatibility) */
    if (config->version != BOOT_CONFIG_VERSION) {
        return false;
    }

    return true;
}

/**
 * @brief Load default boot configuration
 */
void BootConfig_LoadDefaults(BootConfig_t *config)
{
    if (config == NULL) {
        return;
    }

    /* Clear structure */
    memset(config, 0, sizeof(BootConfig_t));

    /* Set magic and version */
    config->magic = BOOT_CONFIG_MAGIC;
    config->version = BOOT_CONFIG_VERSION;

    /* Default: Bank A active, no update pending */
    config->update_pending = 0;
    config->active_bank = 0;  /* Bank A */
    config->boot_count = 0;

    /* Bank A: no firmware info yet (all zeros) */
    config->bank_a_crc = 0;
    config->bank_a_size = 0;
    config->bank_a_version_major = 0;
    config->bank_a_version_minor = 0;
    config->bank_a_version_patch = 0;

    /* Bank B: no firmware info yet (all zeros) */
    config->bank_b_crc = 0;
    config->bank_b_size = 0;
    config->bank_b_version_major = 0;
    config->bank_b_version_minor = 0;
    config->bank_b_version_patch = 0;
}

/**
 * @brief Get firmware version string
 */
void BootConfig_GetVersionString(uint16_t major, uint16_t minor, uint16_t patch,
                                 char *buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0) {
        return;
    }

    /* Format: "vX.Y.Z" */
    snprintf(buffer, buffer_size, "v%u.%u.%u", major, minor, patch);
}

/************************ (C) COPYRIGHT ORIONE Team *****END OF FILE****/
