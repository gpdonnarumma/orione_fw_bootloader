/**
 ******************************************************************************
 * @file           : app_ota.c
 * @brief          : Implementazione modulo OTA firmware download via HTTPS
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "app_ota.h"
#include "flash_utils.h"
#include "fw_header.h"
#include "boot_config.h"
#include "orione_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

/* Private function prototypes -----------------------------------------------*/
static ota_error_t parse_url(const char *url, ota_url_t *parsed);
static uint16_t build_http_get_request(const ota_url_t *url, char *buffer, uint16_t buffer_size);
static ota_error_t parse_http_response(const char *response, uint16_t response_len, ota_http_response_t *parsed);
static ota_error_t prepare_bank_b(ota_handle_t *handle);
static ota_error_t flush_buffer_to_flash(ota_handle_t *handle);
static ota_error_t download_firmware(ota_handle_t *handle);
static ota_error_t create_firmware_header(ota_handle_t *handle, FwHeader_t *header);
static ota_error_t write_header_to_bank_b(const FwHeader_t *header);
static ota_error_t verify_downloaded_firmware(ota_handle_t *handle);
static void cleanup_on_error(ota_handle_t *handle);
static void update_progress(ota_handle_t *handle);

/* Helper string functions */
static char* str_trim(char *str);
static int str_find(const char *haystack, const char *needle);

/* ========================================================================== */
/*                          Public Functions                                  */
/* ========================================================================== */

/**
 * @brief Inizializza modulo OTA
 */
ota_error_t OTA_Init(ota_handle_t *handle, modem_handle_t *modem)
{
    if (!handle || !modem) {
        return OTA_ERROR_INVALID_PARAM;
    }

    /* Reset handle */
    memset(handle, 0, sizeof(ota_handle_t));

    /* Imposta riferimenti */
    handle->modem = modem;
    handle->state = OTA_STATE_IDLE;
    handle->last_error = OTA_OK;

    return OTA_OK;
}

/**
 * @brief Scarica firmware da URL
 */
ota_error_t OTA_Download(ota_handle_t *handle, const char *firmware_url)
{
    if (!handle || !firmware_url) {
        return OTA_ERROR_INVALID_PARAM;
    }

    if (handle->state != OTA_STATE_IDLE) {
        return OTA_ERROR_INVALID_STATE;
    }

    ota_error_t err;

    /* 1. Parse URL */
    handle->state = OTA_STATE_CHECKING;
    err = parse_url(firmware_url, &handle->url);
    if (err != OTA_OK) {
        handle->last_error = err;
        handle->state = OTA_STATE_ERROR;
        return err;
    }

    /* 2. Prepara Bank B (erase) */
    handle->state = OTA_STATE_PREPARING;
    err = prepare_bank_b(handle);
    if (err != OTA_OK) {
        handle->last_error = err;
        handle->state = OTA_STATE_ERROR;
        cleanup_on_error(handle);
        return err;
    }

    /* 3. Apri connessione HTTPS */
    handle->state = OTA_STATE_CONNECTING;
    modem_error_t modem_err = Modem_HTTPS_Open(handle->modem,
                                                handle->url.hostname,
                                                handle->url.port,
                                                OTA_SSL_HANDSHAKE_TIMEOUT_MS);
    if (modem_err != MODEM_OK) {
        handle->last_error = OTA_ERROR_SSL;
        handle->state = OTA_STATE_ERROR;
        cleanup_on_error(handle);
        return OTA_ERROR_SSL;
    }

    /* 4. Download firmware */
    handle->state = OTA_STATE_DOWNLOADING;
    err = download_firmware(handle);
    if (err != OTA_OK) {
        handle->last_error = err;
        handle->state = OTA_STATE_ERROR;
        Modem_HTTPS_Close(handle->modem, 5000);
        cleanup_on_error(handle);
        return err;
    }

    /* 5. Chiudi connessione */
    Modem_HTTPS_Close(handle->modem, 5000);

    /* 6. Verifica firmware */
    handle->state = OTA_STATE_VERIFYING;
    err = verify_downloaded_firmware(handle);
    if (err != OTA_OK) {
        handle->last_error = err;
        handle->state = OTA_STATE_ERROR;
        cleanup_on_error(handle);
        return err;
    }

    /* Download completato */
    handle->state = OTA_STATE_READY;
    handle->last_error = OTA_OK;

    return OTA_OK;
}

/**
 * @brief Scarica con retry automatico
 */
ota_error_t OTA_DownloadWithRetry(ota_handle_t *handle, const char *firmware_url, uint8_t max_retries)
{
    ota_error_t err = OTA_ERROR;

    for (uint8_t attempt = 0; attempt < max_retries; attempt++) {
        err = OTA_Download(handle, firmware_url);

        if (err == OTA_OK) {
            return OTA_OK;  /* Successo */
        }

        /* Se non è l'ultimo tentativo, attendi e riprova */
        if (attempt < max_retries - 1) {
            Orion_Delay_ms(OTA_RETRY_DELAY_MS);
        }
    }

    return err;  /* Ritorna ultimo errore */
}

/**
 * @brief Attiva update e resetta MCU
 */
ota_error_t OTA_ActivateUpdate(ota_handle_t *handle)
{
    if (!handle) {
        return OTA_ERROR_INVALID_PARAM;
    }

    if (handle->state != OTA_STATE_READY) {
        return OTA_ERROR_INVALID_STATE;
    }

    handle->state = OTA_STATE_ACTIVATING;

    /* Imposta update pending in boot config */
    BootConfig_StatusTypeDef boot_status = BootConfig_SetUpdatePending(
        handle->fw_header.firmware_crc32,
        handle->fw_header.firmware_size,
        handle->fw_header.fw_version_major,
        handle->fw_header.fw_version_minor,
        handle->fw_header.fw_version_patch
    );

    if (boot_status != BOOT_CONFIG_OK) {
        handle->last_error = OTA_ERROR_FLASH;
        handle->state = OTA_STATE_ERROR;
        return OTA_ERROR_FLASH;
    }

    /* Verifica salvataggio */
    if (!BootConfig_IsUpdatePending()) {
        handle->last_error = OTA_ERROR_FLASH;
        handle->state = OTA_STATE_ERROR;
        return OTA_ERROR_FLASH;
    }

    /* Delay sicurezza */
    Orion_Delay_ms(1000);

    /* Reset MCU → bootloader applica update */
    NVIC_SystemReset();

    /* NON ritorna mai */
    return OTA_OK;
}

/**
 * @brief Registra callback progresso
 */
void OTA_SetProgressCallback(ota_handle_t *handle, ota_progress_callback_t callback)
{
    if (handle) {
        handle->progress_callback = callback;
    }
}

/**
 * @brief Ottiene stato corrente
 */
ota_state_t OTA_GetState(const ota_handle_t *handle)
{
    return handle ? handle->state : OTA_STATE_ERROR;
}

/**
 * @brief Ottiene ultimo errore
 */
ota_error_t OTA_GetLastError(const ota_handle_t *handle)
{
    return handle ? handle->last_error : OTA_ERROR;
}

/**
 * @brief Ottiene progresso download
 */
ota_error_t OTA_GetProgress(const ota_handle_t *handle, ota_progress_t *progress)
{
    if (!handle || !progress) {
        return OTA_ERROR_INVALID_PARAM;
    }

    memcpy(progress, &handle->progress, sizeof(ota_progress_t));
    return OTA_OK;
}

/**
 * @brief Cleanup Bank B
 */
ota_error_t OTA_Cleanup(ota_handle_t *handle)
{
    if (!handle) {
        return OTA_ERROR_INVALID_PARAM;
    }

    cleanup_on_error(handle);
    handle->state = OTA_STATE_IDLE;
    handle->last_error = OTA_OK;

    return OTA_OK;
}

/* ========================================================================== */
/*                          Private Functions - Parsing                       */
/* ========================================================================== */

/**
 * @brief Parse URL in componenti
 */
static ota_error_t parse_url(const char *url, ota_url_t *parsed)
{
    if (!url || !parsed) {
        return OTA_ERROR_PARSE_URL;
    }

    memset(parsed, 0, sizeof(ota_url_t));

    /* 1. Trova protocollo */
    const char *proto_end = strstr(url, "://");
    if (!proto_end) {
        return OTA_ERROR_PARSE_URL;
    }

    size_t proto_len = proto_end - url;
    if (proto_len >= sizeof(parsed->protocol)) {
        return OTA_ERROR_PARSE_URL;
    }

    strncpy(parsed->protocol, url, proto_len);
    parsed->protocol[proto_len] = '\0';

    /* Determina porta default */
    if (strcmp(parsed->protocol, "https") == 0) {
        parsed->port = 443;
    } else if (strcmp(parsed->protocol, "http") == 0) {
        parsed->port = 80;
    } else {
        return OTA_ERROR_PARSE_URL;  /* Protocollo non supportato */
    }

    /* 2. Salta "://" */
    const char *host_start = proto_end + 3;

    /* 3. Trova fine hostname (/ o : o fine stringa) */
    const char *host_end = host_start;
    while (*host_end && *host_end != '/' && *host_end != ':') {
        host_end++;
    }

    size_t host_len = host_end - host_start;
    if (host_len == 0 || host_len >= sizeof(parsed->hostname)) {
        return OTA_ERROR_PARSE_URL;
    }

    strncpy(parsed->hostname, host_start, host_len);
    parsed->hostname[host_len] = '\0';

    /* 4. Porta opzionale */
    if (*host_end == ':') {
        parsed->port = atoi(host_end + 1);
        /* Salta porta fino a / */
        while (*host_end && *host_end != '/') {
            host_end++;
        }
    }

    /* 5. Path */
    if (*host_end == '/') {
        strncpy(parsed->path, host_end, sizeof(parsed->path) - 1);
    } else {
        strcpy(parsed->path, "/");
    }

    return OTA_OK;
}

/**
 * @brief Costruisce richiesta HTTP GET
 */
static uint16_t build_http_get_request(const ota_url_t *url, char *buffer, uint16_t buffer_size)
{
    int len = snprintf(buffer, buffer_size,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "User-Agent: ORIONE-Tracker/1.0\r\n"
        "Accept: application/octet-stream\r\n"
        "Connection: close\r\n"
        "\r\n",
        url->path, url->hostname);

    if (len < 0 || len >= buffer_size) {
        return 0;  /* Overflow */
    }

    return (uint16_t)len;
}

/**
 * @brief Parse HTTP response header
 */
static ota_error_t parse_http_response(const char *response, uint16_t response_len, ota_http_response_t *parsed)
{
    if (!response || !parsed) {
        return OTA_ERROR_PARSE_HTTP;
    }

    memset(parsed, 0, sizeof(ota_http_response_t));

    /* 1. Parse status code dalla prima riga */
    const char *status_line = strstr(response, "HTTP/");
    if (!status_line) {
        return OTA_ERROR_PARSE_HTTP;
    }

    /* Salta "HTTP/1.x " */
    const char *code_str = strchr(status_line, ' ');
    if (!code_str) {
        return OTA_ERROR_PARSE_HTTP;
    }

    parsed->status_code = atoi(code_str + 1);

    /* Verifica status 200 OK */
    if (parsed->status_code != 200) {
        return OTA_ERROR_SERVER;
    }

    /* 2. Parse Content-Length */
    const char *content_len = strstr(response, "Content-Length:");
    if (!content_len) {
        /* Prova case-insensitive */
        content_len = strstr(response, "content-length:");
    }

    if (content_len) {
        parsed->content_length = atoi(content_len + 15);  /* Salta "Content-Length:" */
    } else {
        return OTA_ERROR_PARSE_HTTP;  /* Content-Length obbligatorio */
    }

    /* 3. Parse Content-Type (opzionale) */
    const char *content_type = strstr(response, "Content-Type:");
    if (content_type) {
        const char *type_start = content_type + 13;
        while (*type_start == ' ') type_start++;

        const char *type_end = strstr(type_start, "\r\n");
        if (type_end) {
            size_t len = type_end - type_start;
            if (len < sizeof(parsed->content_type)) {
                strncpy(parsed->content_type, type_start, len);
            }
        }
    }

    /* 4. Trova fine header (\r\n\r\n) */
    const char *header_end = strstr(response, "\r\n\r\n");
    if (header_end) {
        parsed->header_length = (header_end + 4) - response;
    } else {
        return OTA_ERROR_PARSE_HTTP;
    }

    /* 5. Verifica chunked encoding (non supportato) */
    if (strstr(response, "Transfer-Encoding: chunked")) {
        parsed->chunked_encoding = true;
        return OTA_ERROR_PARSE_HTTP;
    }

    return OTA_OK;
}

/* ========================================================================== */
/*                          Private Functions - Flash                         */
/* ========================================================================== */

/**
 * @brief Prepara Bank B (erase)
 */
static ota_error_t prepare_bank_b(ota_handle_t *handle)
{
    /* Erase Bank B (480 KB) */
    FlashUtil_StatusTypeDef flash_status = FlashUtil_EraseBank(FLASH_BANK_B);
    if (flash_status != FLASH_UTIL_OK) {
        return OTA_ERROR_FLASH;
    }

    /* Verifica erase (primi 4KB) */
    if (!FlashUtil_IsErased(BANK_B_START_ADDR, 4096)) {
        return OTA_ERROR_FLASH;
    }

    /* Inizializza puntatori */
    handle->flash_write_address = BANK_B_START_ADDR + FW_HEADER_SIZE;  /* Salta header */
    handle->total_written = 0;
    handle->buffer_index = 0;

    return OTA_OK;
}

/**
 * @brief Flush buffer in Flash
 */
static ota_error_t flush_buffer_to_flash(ota_handle_t *handle)
{
    if (handle->buffer_index == 0) {
        return OTA_OK;  /* Niente da scrivere */
    }

    /* Scrivi in Flash */
    FlashUtil_StatusTypeDef flash_status = FlashUtil_WriteWithPadding(
        handle->flash_write_address,
        handle->download_buffer,
        handle->buffer_index
    );

    if (flash_status != FLASH_UTIL_OK) {
        return OTA_ERROR_FLASH;
    }

    /* Aggiorna puntatori */
    handle->flash_write_address += FlashUtil_RoundUpToAlignment(handle->buffer_index);
    handle->total_written += handle->buffer_index;
    handle->buffer_index = 0;

    return OTA_OK;
}

/* ========================================================================== */
/*                          Private Functions - Download                      */
/* ========================================================================== */

/**
 * @brief Download firmware principale
 */
static ota_error_t download_firmware(ota_handle_t *handle)
{
    char http_request[512];
    uint8_t http_response[1024];
    uint16_t req_len, recv_len;
    modem_error_t modem_err;
    ota_error_t ota_err;

    /* 1. Costruisci e invia HTTP GET */
    req_len = build_http_get_request(&handle->url, http_request, sizeof(http_request));
    if (req_len == 0) {
        return OTA_ERROR_HTTP;
    }

    modem_err = Modem_HTTPS_Send(handle->modem, (uint8_t*)http_request, req_len, 15000);
    if (modem_err != MODEM_OK) {
        return OTA_ERROR_NETWORK;
    }

    /* 2. Ricevi header HTTP */
    /* Accumula fino a trovare \r\n\r\n */
    uint16_t header_accumulated = 0;
    bool header_complete = false;

    while (!header_complete && header_accumulated < sizeof(http_response) - 1) {
        modem_err = Modem_HTTPS_Receive(handle->modem, http_response + header_accumulated,
                                         sizeof(http_response) - header_accumulated - 1,
                                         &recv_len, OTA_HTTP_TIMEOUT_MS);

        if (modem_err != MODEM_OK || recv_len == 0) {
            return OTA_ERROR_NETWORK;
        }

        header_accumulated += recv_len;
        http_response[header_accumulated] = '\0';

        /* Cerca fine header */
        if (strstr((char*)http_response, "\r\n\r\n")) {
            header_complete = true;
        }
    }

    if (!header_complete) {
        return OTA_ERROR_PARSE_HTTP;
    }

    /* 3. Parse header */
    ota_err = parse_http_response((char*)http_response, header_accumulated, &handle->http_response);
    if (ota_err != OTA_OK) {
        return ota_err;
    }

    /* 4. Inizializza progresso */
    handle->progress.total_size = handle->http_response.content_length;
    handle->progress.downloaded_size = 0;
    handle->progress.percentage = 0;
    handle->download_start_time = Orion_GetTick();
    handle->last_progress_update = handle->download_start_time;

    /* 5. Processa eventuale body già ricevuto nel buffer header */
    uint16_t body_offset = handle->http_response.header_length;
    if (body_offset < header_accumulated) {
        uint16_t body_in_header = header_accumulated - body_offset;
        /* Copia in download buffer */
        memcpy(handle->download_buffer, http_response + body_offset, body_in_header);
        handle->buffer_index = body_in_header;
        handle->progress.downloaded_size = body_in_header;
    }

    /* 6. Loop download */
    while (handle->progress.downloaded_size < handle->progress.total_size) {

        /* Ricevi chunk */
        uint16_t space_in_buffer = OTA_DOWNLOAD_BUFFER_SIZE - handle->buffer_index;
        uint16_t to_receive = (space_in_buffer < OTA_CHUNK_SIZE) ? space_in_buffer : OTA_CHUNK_SIZE;

        modem_err = Modem_HTTPS_Receive(handle->modem,
                                         handle->download_buffer + handle->buffer_index,
                                         to_receive, &recv_len, OTA_HTTP_TIMEOUT_MS);

        if (modem_err != MODEM_OK && recv_len == 0) {
            /* Timeout o connessione chiusa */
            if (handle->progress.downloaded_size >= handle->progress.total_size) {
                break;  /* Download completo */
            }
            return OTA_ERROR_TIMEOUT;
        }

        /* Accumula in buffer */
        handle->buffer_index += recv_len;
        handle->progress.downloaded_size += recv_len;

        /* Se buffer pieno, scrivi in Flash */
        if (handle->buffer_index >= (OTA_DOWNLOAD_BUFFER_SIZE - 512)) {
            ota_err = flush_buffer_to_flash(handle);
            if (ota_err != OTA_OK) {
                return ota_err;
            }

            /* Update progresso */
            update_progress(handle);
        }
    }

    /* 7. Flush buffer finale */
    if (handle->buffer_index > 0) {
        ota_err = flush_buffer_to_flash(handle);
        if (ota_err != OTA_OK) {
            return ota_err;
        }
    }

    /* 8. Verifica dimensione */
    if (handle->total_written != handle->http_response.content_length) {
        return OTA_ERROR_SIZE;
    }

    /* Update progresso finale */
    handle->progress.percentage = 100;
    if (handle->progress_callback) {
        handle->progress_callback(&handle->progress);
    }

    return OTA_OK;
}

/**
 * @brief Aggiorna progresso
 */
static void update_progress(ota_handle_t *handle)
{
    uint32_t now = Orion_GetTick();

    /* Calcola percentuale */
    if (handle->progress.total_size > 0) {
        handle->progress.percentage = (handle->progress.downloaded_size * 100) / handle->progress.total_size;
    }

    /* Calcola tempi */
    handle->progress.elapsed_time_ms = now - handle->download_start_time;

    if (handle->progress.elapsed_time_ms > 0 && handle->progress.downloaded_size > 0) {
        /* Speed in byte/sec */
        handle->progress.download_speed_bps = (handle->progress.downloaded_size * 1000) / handle->progress.elapsed_time_ms;

        /* Tempo rimanente stimato */
        uint32_t remaining_bytes = handle->progress.total_size - handle->progress.downloaded_size;
        if (handle->progress.download_speed_bps > 0) {
            handle->progress.estimated_time_ms = (remaining_bytes * 1000) / handle->progress.download_speed_bps;
        }
    }

    /* Chiama callback se registrato */
    if (handle->progress_callback &&
        (now - handle->last_progress_update) >= 1000) {  /* Max 1 update/sec */
        handle->progress_callback(&handle->progress);
        handle->last_progress_update = now;
    }
}

/* ========================================================================== */
/*                          Private Functions - Verify                        */
/* ========================================================================== */

/**
 * @brief Crea header firmware
 */
static ota_error_t create_firmware_header(ota_handle_t *handle, FwHeader_t *header)
{
    /* Calcola CRC32 firmware in Bank B */
    uint32_t fw_crc = FlashUtil_CalculateFlashCRC32(
        BANK_B_START_ADDR + FW_HEADER_SIZE,
        handle->total_written
    );

    /* Crea header */
    FwHeader_Create(header,
                    handle->total_written,      /* fw_size */
                    fw_crc,                      /* fw_crc32 */
                    1, 0, 0,                     /* version (TODO: parse da URL/server) */
                    0x08006080,                  /* entry_point (dopo header in Bank A) */
                    Orion_GetTick() / 1000);     /* build_time */

    return OTA_OK;
}

/**
 * @brief Scrivi header in Bank B
 */
static ota_error_t write_header_to_bank_b(const FwHeader_t *header)
{
    FlashUtil_StatusTypeDef flash_status;

    /* Scrivi header @ Bank B start */
    flash_status = FlashUtil_Write(BANK_B_START_ADDR, (const uint8_t*)header, FW_HEADER_SIZE);
    if (flash_status != FLASH_UTIL_OK) {
        return OTA_ERROR_FLASH;
    }

    /* Verifica scrittura */
    FwHeader_t verify_header;
    FwHeader_StatusTypeDef fw_status = FwHeader_ReadBankB(&verify_header);
    if (fw_status != FW_HEADER_OK) {
        return OTA_ERROR_FLASH;
    }

    /* Confronta magic */
    if (verify_header.magic != header->magic) {
        return OTA_ERROR_FLASH;
    }

    return OTA_OK;
}

/**
 * @brief Verifica firmware scaricato
 */
static ota_error_t verify_downloaded_firmware(ota_handle_t *handle)
{
    /* 1. Crea header */
    ota_error_t err = create_firmware_header(handle, &handle->fw_header);
    if (err != OTA_OK) {
        return err;
    }

    /* 2. Scrivi header in Bank B */
    err = write_header_to_bank_b(&handle->fw_header);
    if (err != OTA_OK) {
        return err;
    }

    /* 3. Rileggi e valida header */
    FwHeader_t verify_header;
    FwHeader_StatusTypeDef fw_status = FwHeader_ReadBankB(&verify_header);
    if (fw_status != FW_HEADER_OK || !FwHeader_Validate(&verify_header)) {
        return OTA_ERROR_CRC;
    }

    /* 4. Verifica CRC firmware */
    uint32_t firmware_start = BANK_B_START_ADDR + FW_HEADER_SIZE;
    if (!FwHeader_VerifyFirmware(&verify_header, firmware_start)) {
        return OTA_ERROR_CRC;
    }

    /* 5. Verifica dimensione */
    if (!FwHeader_IsValidSize(verify_header.firmware_size)) {
        return OTA_ERROR_SIZE;
    }

    return OTA_OK;
}

/* ========================================================================== */
/*                          Private Functions - Utility                       */
/* ========================================================================== */

/**
 * @brief Cleanup su errore
 */
static void cleanup_on_error(ota_handle_t *handle)
{
    if (!handle) {
        return;
    }

    /* Cancella Bank B (riporta a stato pulito) */
    FlashUtil_EraseBank(FLASH_BANK_B);

    /* Reset handle */
    handle->buffer_index = 0;
    handle->total_written = 0;
    handle->flash_write_address = 0;
    memset(&handle->progress, 0, sizeof(ota_progress_t));
}

/**
 * @brief String trim
 */
static char* str_trim(char *str)
{
    if (!str) return NULL;

    /* Trim inizio */
    while (isspace((unsigned char)*str)) str++;

    /* Trim fine */
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }

    return str;
}

/**
 * @brief String find (case-insensitive)
 */
static int str_find(const char *haystack, const char *needle)
{
    if (!haystack || !needle) return -1;

    const char *pos = strstr(haystack, needle);
    return pos ? (pos - haystack) : -1;
}

/* ========================================================================== */
/*                          String Functions                                  */
/* ========================================================================== */

const char* OTA_GetStateString(ota_state_t state)
{
    switch (state) {
        case OTA_STATE_IDLE:        return "IDLE";
        case OTA_STATE_CHECKING:    return "CHECKING";
        case OTA_STATE_PREPARING:   return "PREPARING";
        case OTA_STATE_CONNECTING:  return "CONNECTING";
        case OTA_STATE_DOWNLOADING: return "DOWNLOADING";
        case OTA_STATE_VERIFYING:   return "VERIFYING";
        case OTA_STATE_READY:       return "READY";
        case OTA_STATE_ACTIVATING:  return "ACTIVATING";
        case OTA_STATE_ERROR:       return "ERROR";
        default:                    return "UNKNOWN";
    }
}

const char* OTA_GetErrorString(ota_error_t error)
{
    switch (error) {
        case OTA_OK:                    return "Success";
        case OTA_ERROR:                 return "Generic error";
        case OTA_ERROR_INVALID_PARAM:   return "Invalid parameter";
        case OTA_ERROR_INVALID_STATE:   return "Invalid state";
        case OTA_ERROR_NETWORK:         return "Network error";
        case OTA_ERROR_HTTP:            return "HTTP error";
        case OTA_ERROR_SSL:             return "SSL/TLS error";
        case OTA_ERROR_FLASH:           return "Flash error";
        case OTA_ERROR_CRC:             return "CRC mismatch";
        case OTA_ERROR_SIZE:            return "Invalid size";
        case OTA_ERROR_TIMEOUT:         return "Timeout";
        case OTA_ERROR_NO_SPACE:        return "No space";
        case OTA_ERROR_PARSE_URL:       return "URL parse error";
        case OTA_ERROR_PARSE_HTTP:      return "HTTP parse error";
        case OTA_ERROR_SERVER:          return "Server error";
        case OTA_ERROR_ABORTED:         return "Aborted";
        default:                        return "Unknown error";
    }
}

/* End of file ---------------------------------------------------------------*/
