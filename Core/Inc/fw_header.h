/**
 ******************************************************************************
 * @file           : fw_header.h
 * @brief          : Firmware header structure for OTA dual-bank system
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 * @attention
 *
 * Firmware header placed at the beginning of each firmware bank:
 * - Bank A: 0x08006000 (application start)
 * - Bank B: 0x0807E000 (staging area)
 *
 * Header contains:
 * - Magic number for validation
 * - Firmware version (semantic versioning)
 * - Firmware size and CRC32 for integrity check
 * - Build timestamp
 * - Entry point address (Reset_Handler)
 *
 * Size: 128 bytes (aligned for Flash operations)
 *
 * Usage:
 * - Bootloader: reads header to verify firmware before boot
 * - OTA module: writes header when downloading new firmware
 * - Application: reads own header for version display
 *
 ******************************************************************************
 */

#ifndef FW_HEADER_H
#define FW_HEADER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Exported defines ----------------------------------------------------------*/

/* Firmware header magic number */
#define FW_HEADER_MAGIC             0x4F52494EU          /* "ORIN" in hex */
#define FW_HEADER_VERSION           0x0001U              /* Header structure version 1.0 */

/* Firmware header size */
#define FW_HEADER_SIZE              128U                 /* 128 bytes */

/* Firmware header locations */
#define FW_HEADER_BANK_A_ADDR       0x08006000U          /* Bank A start */
#define FW_HEADER_BANK_B_ADDR       0x0807E000U          /* Bank B start */

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Firmware header structure
 *
 * This structure is placed at the very beginning of each firmware image
 * (before the vector table). The bootloader reads this header to validate
 * and boot the correct firmware.
 *
 * Layout in Flash:
 *   Bank A: 0x08006000 = fw_header_t (128 bytes)
 *           0x08006080 = .isr_vector (vector table)
 *           0x08006xxx = .text (application code)
 *
 * Total size: 128 bytes (packed, no padding)
 */
typedef struct {
    /* Header identification (8 bytes) */
    uint32_t magic;                     /* Magic number: 0x4F52494E ("ORIN") */
    uint16_t header_version;            /* Header structure version */
    uint16_t reserved1;

    /* Firmware version (8 bytes) */
    uint16_t fw_version_major;          /* Major version (e.g., 1) */
    uint16_t fw_version_minor;          /* Minor version (e.g., 4) */
    uint16_t fw_version_patch;          /* Patch version (e.g., 0) */
    uint16_t reserved2;

    /* Firmware info (16 bytes) */
    uint32_t firmware_size;             /* Firmware size in bytes (excluding header) */
    uint32_t firmware_crc32;            /* CRC32 of firmware (excluding header) */
    uint32_t entry_point;               /* Entry point address (Reset_Handler) */
    uint32_t build_timestamp;           /* Unix timestamp of build */

    /* Reserved for future use (96 bytes) */
    uint8_t  reserved[96];              /* Padding to 128 bytes */

} __attribute__((packed)) FwHeader_t;

/**
 * @brief Firmware header operation result codes
 */
typedef enum {
    FW_HEADER_OK = 0,                   /* Operation successful */
    FW_HEADER_ERROR,                    /* Generic error */
    FW_HEADER_ERROR_INVALID,            /* Invalid header (bad magic/version) */
    FW_HEADER_ERROR_CRC,                /* CRC mismatch */
    FW_HEADER_ERROR_SIZE                /* Invalid firmware size */
} FwHeader_StatusTypeDef;

/* Exported functions prototypes ---------------------------------------------*/

/* ========================================================================== */
/*                          Header Validation                                 */
/* ========================================================================== */

/**
 * @brief Validate firmware header
 * @param header: Pointer to header structure
 * @retval true if valid (correct magic and header version), false otherwise
 *
 * @note Only checks header structure validity, not firmware CRC
 */
bool FwHeader_Validate(const FwHeader_t *header);

/**
 * @brief Verify firmware integrity (CRC check)
 * @param header: Pointer to header structure
 * @param firmware_start_addr: Start address of firmware (after header)
 * @retval true if CRC matches, false otherwise
 *
 * @note Calculates CRC32 of firmware and compares with header value
 * @note firmware_start_addr should be header_addr + FW_HEADER_SIZE
 */
bool FwHeader_VerifyFirmware(const FwHeader_t *header, uint32_t firmware_start_addr);

/* ========================================================================== */
/*                          Header Read/Write                                 */
/* ========================================================================== */

/**
 * @brief Read firmware header from Flash
 * @param address: Flash address where header is located
 * @param header: Pointer to header structure to fill
 * @retval FwHeader_StatusTypeDef: Operation status
 *
 * @note Reads from Bank A (0x08006000) or Bank B (0x0807E000)
 */
FwHeader_StatusTypeDef FwHeader_Read(uint32_t address, FwHeader_t *header);

/**
 * @brief Read firmware header from Bank A
 * @param header: Pointer to header structure to fill
 * @retval FwHeader_StatusTypeDef: Operation status
 */
FwHeader_StatusTypeDef FwHeader_ReadBankA(FwHeader_t *header);

/**
 * @brief Read firmware header from Bank B
 * @param header: Pointer to header structure to fill
 * @retval FwHeader_StatusTypeDef: Operation status
 */
FwHeader_StatusTypeDef FwHeader_ReadBankB(FwHeader_t *header);

/* ========================================================================== */
/*                          Header Creation                                   */
/* ========================================================================== */

/**
 * @brief Create firmware header structure
 * @param header: Pointer to header structure to fill
 * @param fw_size: Firmware size in bytes (excluding header)
 * @param fw_crc32: CRC32 of firmware (excluding header)
 * @param version_major: Major version
 * @param version_minor: Minor version
 * @param version_patch: Patch version
 * @param entry_point: Entry point address (Reset_Handler)
 * @param build_time: Build timestamp (Unix time)
 *
 * @note Sets magic number and header version automatically
 */
void FwHeader_Create(FwHeader_t *header,
                     uint32_t fw_size,
                     uint32_t fw_crc32,
                     uint16_t version_major,
                     uint16_t version_minor,
                     uint16_t version_patch,
                     uint32_t entry_point,
                     uint32_t build_time);

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Get firmware version string from header
 * @param header: Pointer to header structure
 * @param buffer: Output buffer (min 16 chars)
 * @param buffer_size: Size of output buffer
 *
 * @note Format: "vX.Y.Z" (e.g., "v1.4.0")
 */
void FwHeader_GetVersionString(const FwHeader_t *header, char *buffer, size_t buffer_size);

/**
 * @brief Compare two firmware versions
 * @param header1: First header
 * @param header2: Second header
 * @retval < 0 if header1 < header2, 0 if equal, > 0 if header1 > header2
 *
 * @note Compares major.minor.patch
 */
int FwHeader_CompareVersion(const FwHeader_t *header1, const FwHeader_t *header2);

/**
 * @brief Check if firmware size is valid
 * @param size: Firmware size to check
 * @retval true if valid (> 0 and <= max bank size), false otherwise
 */
bool FwHeader_IsValidSize(uint32_t size);

/**
 * @brief Get firmware start address (after header)
 * @param bank_start_addr: Bank start address (0x08006000 or 0x0807E000)
 * @retval Firmware start address (bank_start + FW_HEADER_SIZE)
 */
uint32_t FwHeader_GetFirmwareStartAddress(uint32_t bank_start_addr);

#ifdef __cplusplus
}
#endif

#endif /* FW_HEADER_H */
