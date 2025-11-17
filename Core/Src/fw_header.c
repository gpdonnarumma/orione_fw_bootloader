/**
 ******************************************************************************
 * @file           : fw_header.c
 * @brief          : Firmware header implementation for OTA system
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "fw_header.h"
#include "flash_utils.h"
#include <stdio.h>

/* Private defines -----------------------------------------------------------*/
#define MAX_FIRMWARE_SIZE           (480 * 1024)        /* 480 KB max */

/* ========================================================================== */
/*                          Header Validation                                 */
/* ========================================================================== */

/**
 * @brief Validate firmware header
 */
bool FwHeader_Validate(const FwHeader_t *header)
{
    if (header == NULL) {
        return false;
    }

    /* Check magic number */
    if (header->magic != FW_HEADER_MAGIC) {
        return false;
    }

    /* Check header version */
    if (header->header_version != FW_HEADER_VERSION) {
        return false;
    }

    return true;
}

/**
 * @brief Verify firmware integrity (CRC check)
 */
bool FwHeader_VerifyFirmware(const FwHeader_t *header, uint32_t firmware_start_addr)
{
    if (header == NULL) {
        return false;
    }

    /* Validate header first */
    if (!FwHeader_Validate(header)) {
        return false;
    }

    /* Check firmware size is valid */
    if (!FwHeader_IsValidSize(header->firmware_size)) {
        return false;
    }

    /* Calculate CRC32 of firmware */
    uint32_t calculated_crc = FlashUtil_CalculateFlashCRC32(firmware_start_addr, header->firmware_size);

    /* Compare with header CRC */
    return (calculated_crc == header->firmware_crc32);
}

/* ========================================================================== */
/*                          Header Read/Write                                 */
/* ========================================================================== */

/**
 * @brief Read firmware header from Flash
 */
FwHeader_StatusTypeDef FwHeader_Read(uint32_t address, FwHeader_t *header)
{
    if (header == NULL) {
        return FW_HEADER_ERROR;
    }

    /* Read directly from Flash */
    const FwHeader_t *flash_header = (const FwHeader_t *)address;
    memcpy(header, flash_header, sizeof(FwHeader_t));

    /* Validate */
    if (!FwHeader_Validate(header)) {
        return FW_HEADER_ERROR_INVALID;
    }

    return FW_HEADER_OK;
}

/**
 * @brief Read firmware header from Bank A
 */
FwHeader_StatusTypeDef FwHeader_ReadBankA(FwHeader_t *header)
{
    return FwHeader_Read(FW_HEADER_BANK_A_ADDR, header);
}

/**
 * @brief Read firmware header from Bank B
 */
FwHeader_StatusTypeDef FwHeader_ReadBankB(FwHeader_t *header)
{
    return FwHeader_Read(FW_HEADER_BANK_B_ADDR, header);
}

/* ========================================================================== */
/*                          Header Creation                                   */
/* ========================================================================== */

/**
 * @brief Create firmware header structure
 */
void FwHeader_Create(FwHeader_t *header,
                     uint32_t fw_size,
                     uint32_t fw_crc32,
                     uint16_t version_major,
                     uint16_t version_minor,
                     uint16_t version_patch,
                     uint32_t entry_point,
                     uint32_t build_time)
{
    if (header == NULL) {
        return;
    }

    /* Clear structure */
    memset(header, 0, sizeof(FwHeader_t));

    /* Set header identification */
    header->magic = FW_HEADER_MAGIC;
    header->header_version = FW_HEADER_VERSION;

    /* Set firmware version */
    header->fw_version_major = version_major;
    header->fw_version_minor = version_minor;
    header->fw_version_patch = version_patch;

    /* Set firmware info */
    header->firmware_size = fw_size;
    header->firmware_crc32 = fw_crc32;
    header->entry_point = entry_point;
    header->build_timestamp = build_time;
}

/* ========================================================================== */
/*                          Utility Functions                                 */
/* ========================================================================== */

/**
 * @brief Get firmware version string from header
 */
void FwHeader_GetVersionString(const FwHeader_t *header, char *buffer, size_t buffer_size)
{
    if (header == NULL || buffer == NULL || buffer_size == 0) {
        return;
    }

    /* Format: "vX.Y.Z" */
    snprintf(buffer, buffer_size, "v%u.%u.%u",
             header->fw_version_major,
             header->fw_version_minor,
             header->fw_version_patch);
}

/**
 * @brief Compare two firmware versions
 */
int FwHeader_CompareVersion(const FwHeader_t *header1, const FwHeader_t *header2)
{
    if (header1 == NULL || header2 == NULL) {
        return 0;
    }

    /* Compare major version */
    if (header1->fw_version_major != header2->fw_version_major) {
        return (header1->fw_version_major > header2->fw_version_major) ? 1 : -1;
    }

    /* Compare minor version */
    if (header1->fw_version_minor != header2->fw_version_minor) {
        return (header1->fw_version_minor > header2->fw_version_minor) ? 1 : -1;
    }

    /* Compare patch version */
    if (header1->fw_version_patch != header2->fw_version_patch) {
        return (header1->fw_version_patch > header2->fw_version_patch) ? 1 : -1;
    }

    /* Versions are equal */
    return 0;
}

/**
 * @brief Check if firmware size is valid
 */
bool FwHeader_IsValidSize(uint32_t size)
{
    /* Size must be > 0 and <= max bank size */
    return (size > 0 && size <= MAX_FIRMWARE_SIZE);
}

/**
 * @brief Get firmware start address (after header)
 */
uint32_t FwHeader_GetFirmwareStartAddress(uint32_t bank_start_addr)
{
    return bank_start_addr + FW_HEADER_SIZE;
}

/************************ (C) COPYRIGHT ORIONE Team *****END OF FILE****/
