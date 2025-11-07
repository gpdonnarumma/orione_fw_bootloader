/**
 ******************************************************************************
 * @file           : eeprom_emul.h
 * @brief          : Header for EEPROM emulation using Flash memory
 * @author         : Generated for STM32L476RG
 ******************************************************************************
 * @attention
 *
 * EEPROM Emulation using internal Flash memory
 * - Uses last 2 pages of Flash (4KB total)
 * - Page size: 2048 bytes
 * - Wear leveling with 2 pages alternation
 * - CRC16 validation
 *
 ******************************************************************************
 */

#ifndef EEPROM_EMUL_H
#define EEPROM_EMUL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Exported defines ----------------------------------------------------------*/
// *********************** ESEMPIO DI UTILIZZO ********************************
///**
// * @brief Esempio di funzione per modificare e salvare le impostazioni
// * @note Questa funzione può essere chiamata quando vuoi aggiornare i parametri
// */
//void Example_UpdateSettings(void)
//{
//    PrintDebugPort("\r\n=== Updating Settings ===\r\n");
//
//    // Modifica alcuni parametri
//    strncpy(device_settings.serial_number, "123456789", sizeof(device_settings.serial_number) - 1);
//    strncpy(device_settings.sim_pin, "1234", sizeof(device_settings.sim_pin) - 1);
//    strncpy(device_settings.apn, "iot.wind3.it", sizeof(device_settings.apn) - 1);
//    device_settings.config_flags = 0xAB;
//
//    // Salva in Flash
//    EEPROM_StatusTypeDef status = EEPROM_SaveSettings(&device_settings);
//
//    if (status == EEPROM_OK) {
//        PrintDebugPort("Settings saved successfully!\r\n");
//        PrintDebugPort("New Serial Number: %s\r\n", device_settings.serial_number);
//        PrintDebugPort("New SIM PIN: %s\r\n", device_settings.sim_pin);
//        PrintDebugPort("New APN: %s\r\n", device_settings.apn);
//        PrintDebugPort("New Config Flags: 0x%02X\r\n", device_settings.config_flags);
//    } else {
//        PrintDebugPort("ERROR saving settings: %d\r\n", status);
//    }
//
//    PrintDebugPort("========================\r\n\r\n");
//}
//
///**
// * @brief Esempio di factory reset - cancella tutte le impostazioni
// */
//void Example_FactoryReset(void)
//{
//    PrintDebugPort("\r\n=== Factory Reset ===\r\n");
//
//    EEPROM_StatusTypeDef status = EEPROM_EraseAll();
//
//    if (status == EEPROM_OK) {
//        PrintDebugPort("Factory reset completed!\r\n");
//
//        // Ricarica i default
//        EEPROM_LoadDefaults(&device_settings);
//        status = EEPROM_SaveSettings(&device_settings);
//
//        if (status == EEPROM_OK) {
//            PrintDebugPort("Default settings restored\r\n");
//        }
//    } else {
//        PrintDebugPort("ERROR during factory reset: %d\r\n", status);
//    }
//
//    PrintDebugPort("====================\r\n\r\n");
//}

// *********************** CODICE NEL MAIN ***************************
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
//   /* Inizializzazione EEPROM emulation */
//     PrintDebugPort("\r\n=== EEPROM Init ===\r\n");
//     EEPROM_StatusTypeDef eeprom_status = EEPROM_Init();
//
//     if (eeprom_status == EEPROM_OK) {
//         PrintDebugPort("EEPROM Init: OK\r\n");
//
//         // Carica le impostazioni salvate
//         eeprom_status = EEPROM_LoadSettings(&device_settings);
//
//         if (eeprom_status == EEPROM_OK) {
//             PrintDebugPort("Settings loaded successfully\r\n");
//             PrintDebugPort("Serial Number: %s\r\n", device_settings.serial_number);
//             PrintDebugPort("SIM PIN: %s\r\n", device_settings.sim_pin);
//             PrintDebugPort("APN: %s\r\n", device_settings.apn);
//             PrintDebugPort("Config Flags: 0x%02X\r\n", device_settings.config_flags);
//         } else if (eeprom_status == EEPROM_ERROR_NO_DATA) {
//             PrintDebugPort("No valid data found - using defaults\r\n");
//         } else {
//             PrintDebugPort("Error loading settings: %d\r\n", eeprom_status);
//         }
//     } else {
//         PrintDebugPort("EEPROM Init FAILED: %d\r\n", eeprom_status);
//     }
//     PrintDebugPort("===================\r\n\r\n");
// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

/* Flash memory configuration */
#define FLASH_PAGE_SIZE         2048U                    /* STM32L476 page size in bytes */
#define EEPROM_START_ADDRESS    0x080FF000U              /* Start of EEPROM area (last 4KB) */
#define EEPROM_PAGE_0           0x080FF000U              /* First EEPROM page */
#define EEPROM_PAGE_1           0x080FF800U              /* Second EEPROM page */
#define EEPROM_PAGES            2U                       /* Number of pages used */

/* Magic number and version */
#define SETTINGS_MAGIC          0x4F52494FU              /* "ORIO" in hex */
#define SETTINGS_VERSION        0x0001U                  /* Version 1.0 */

/* Settings size */
#define SETTINGS_DATA_SIZE      64U                      /* Total size with padding */

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Settings structure - stores all configuration parameters
 * @note Total size: 64 bytes (aligned to 8 bytes for Flash DOUBLEWORD write)
 */
typedef struct {
    uint32_t magic;              // Validazione (0x4F52494F)
    uint16_t version;            // Versione struttura
    uint16_t reserved;           // Riservato per futuro uso

    char serial_number[11];      // Numero di serie
    char sim_pin[6];             // PIN SIM
    char apn[33];                // APN
    uint8_t config_flags;        // Flag configurazione

    uint8_t padding[6];          // Padding allineamento
} Settings_t;

/**
 * @brief EEPROM operation result codes
 */
typedef enum {
    EEPROM_OK = 0,               /* Operation successful */
    EEPROM_ERROR,                /* Generic error */
    EEPROM_ERROR_ERASE,          /* Flash erase error */
    EEPROM_ERROR_WRITE,          /* Flash write error */
    EEPROM_ERROR_CRC,            /* CRC validation failed */
    EEPROM_ERROR_MAGIC,          /* Magic number validation failed */
    EEPROM_ERROR_NO_DATA         /* No valid data found */
} EEPROM_StatusTypeDef;

/* Exported functions prototypes ---------------------------------------------*/

/**
 * @brief Initialize EEPROM emulation system
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_Init(void);

/**
 * @brief Load settings from Flash memory
 * @param settings: Pointer to settings structure to fill
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_LoadSettings(Settings_t *settings);

/**
 * @brief Save settings to Flash memory
 * @param settings: Pointer to settings structure to save
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_SaveSettings(const Settings_t *settings);

/**
 * @brief Erase all EEPROM data (factory reset)
 * @retval EEPROM_StatusTypeDef: Operation status
 */
EEPROM_StatusTypeDef EEPROM_EraseAll(void);

/**
 * @brief Load default settings (factory defaults)
 * @param settings: Pointer to settings structure to fill with defaults
 * @retval None
 */
void EEPROM_LoadDefaults(Settings_t *settings);

/**
 * @brief Validate settings structure (check magic and CRC)
 * @param settings: Pointer to settings structure to validate
 * @retval true if valid, false otherwise
 */
bool EEPROM_ValidateSettings(const Settings_t *settings);

/**
 * @brief Calculate CRC16 for settings structure
 * @param settings: Pointer to settings structure
 * @retval CRC16 value
 */
uint16_t EEPROM_CalculateCRC(const Settings_t *settings);

/* Exported macros -----------------------------------------------------------*/

/**
 * @brief Get the page number of an address (0 or 1)
 */
#define EEPROM_GET_PAGE(addr) (((addr) == EEPROM_PAGE_0) ? 0 : 1)

#ifdef __cplusplus
}
#endif

#endif /* EEPROM_EMUL_H */
