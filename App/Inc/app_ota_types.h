/**
 ******************************************************************************
 * @file           : app_ota_types.h
 * @brief          : Tipi e strutture dati per modulo OTA firmware update
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 * @attention
 *
 * Definizioni di tipi, strutture e costanti per il download e aggiornamento
 * firmware Over-The-Air (OTA) tramite HTTPS con modem cellulare.
 *
 ******************************************************************************
 */

#ifndef APP_OTA_TYPES_H
#define APP_OTA_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include "fw_header.h"
#include "orione_modem.h"

/* Exported defines ----------------------------------------------------------*/

/* Buffer sizes */
#define OTA_DOWNLOAD_BUFFER_SIZE    4096        /**< Buffer download Flash (4 KB) */
#define OTA_HTTP_BUFFER_SIZE        1024        /**< Buffer header HTTP */
#define OTA_URL_MAX_LENGTH          256         /**< Lunghezza massima URL */

/* Retry and timeout */
#define OTA_MAX_RETRIES             3           /**< Max tentativi download */
#define OTA_RETRY_DELAY_MS          10000       /**< Delay tra retry (10s) */
#define OTA_DOWNLOAD_TIMEOUT_MS     600000      /**< Timeout download (10 min) */
#define OTA_HTTP_TIMEOUT_MS         30000       /**< Timeout operazioni HTTP (30s) */
#define OTA_SSL_HANDSHAKE_TIMEOUT_MS 30000      /**< Timeout handshake SSL (30s) */

/* Download chunking */
#define OTA_CHUNK_SIZE              512         /**< Dimensione chunk ricezione (512 byte) */
#define OTA_PROGRESS_UPDATE_BYTES   4096        /**< Aggiorna progresso ogni 4 KB */

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Stati operativi del modulo OTA
 */
typedef enum {
    OTA_STATE_IDLE = 0,             /**< Inattivo, nessun download in corso */
    OTA_STATE_CHECKING,             /**< Verifica disponibilità aggiornamento */
    OTA_STATE_PREPARING,            /**< Preparazione Bank B (erase) */
    OTA_STATE_CONNECTING,           /**< Connessione HTTPS al server */
    OTA_STATE_DOWNLOADING,          /**< Download firmware in corso */
    OTA_STATE_VERIFYING,            /**< Verifica integrità firmware */
    OTA_STATE_READY,                /**< Firmware pronto, in attesa attivazione */
    OTA_STATE_ACTIVATING,           /**< Attivazione update in corso */
    OTA_STATE_ERROR                 /**< Errore durante operazione */
} ota_state_t;

/**
 * @brief Codici errore operazioni OTA
 */
typedef enum {
    OTA_OK = 0,                     /**< Operazione completata con successo */
    OTA_ERROR = -1,                 /**< Errore generico */
    OTA_ERROR_INVALID_PARAM = -2,   /**< Parametri non validi */
    OTA_ERROR_INVALID_STATE = -3,   /**< Stato non valido per operazione */
    OTA_ERROR_NETWORK = -4,         /**< Errore rete/connessione */
    OTA_ERROR_HTTP = -5,            /**< Errore protocollo HTTP */
    OTA_ERROR_SSL = -6,             /**< Errore handshake SSL/TLS */
    OTA_ERROR_FLASH = -7,           /**< Errore scrittura/lettura Flash */
    OTA_ERROR_CRC = -8,             /**< Errore verifica CRC32 */
    OTA_ERROR_SIZE = -9,            /**< Dimensione firmware non valida */
    OTA_ERROR_TIMEOUT = -10,        /**< Timeout operazione */
    OTA_ERROR_NO_SPACE = -11,       /**< Spazio insufficiente in Bank B */
    OTA_ERROR_PARSE_URL = -12,      /**< Errore parsing URL */
    OTA_ERROR_PARSE_HTTP = -13,     /**< Errore parsing risposta HTTP */
    OTA_ERROR_SERVER = -14,         /**< Errore server (status code 4xx/5xx) */
    OTA_ERROR_ABORTED = -15         /**< Download abortito da utente */
} ota_error_t;

/**
 * @brief Struttura URL parsed
 */
typedef struct {
    char protocol[8];               /**< Protocollo: "https" o "http" */
    char hostname[64];              /**< Hostname (es: "api.example.com") */
    uint16_t port;                  /**< Porta (443 per HTTPS, 80 per HTTP) */
    char path[128];                 /**< Path risorsa (es: "/firmware/v1.5.bin") */
} ota_url_t;

/**
 * @brief Struttura risposta HTTP parsed
 */
typedef struct {
    uint16_t status_code;           /**< Codice risposta HTTP (200, 404, 500, etc.) */
    uint32_t content_length;        /**< Dimensione contenuto (da Content-Length header) */
    char content_type[64];          /**< Tipo contenuto (es: "application/octet-stream") */
    bool chunked_encoding;          /**< Transfer-Encoding: chunked (non supportato) */
    uint16_t header_length;         /**< Lunghezza header HTTP completo */
} ota_http_response_t;

/**
 * @brief Informazioni progresso download
 */
typedef struct {
    uint32_t total_size;            /**< Dimensione totale firmware (byte) */
    uint32_t downloaded_size;       /**< Byte scaricati finora */
    uint8_t percentage;             /**< Percentuale completamento (0-100) */
    uint32_t elapsed_time_ms;       /**< Tempo trascorso dall'inizio (ms) */
    uint32_t estimated_time_ms;     /**< Tempo stimato rimanente (ms) */
    uint32_t download_speed_bps;    /**< Velocità download (byte/sec) */
} ota_progress_t;

/**
 * @brief Callback progresso download
 * @param progress: Puntatore a struttura progresso
 */
typedef void (*ota_progress_callback_t)(const ota_progress_t *progress);

/**
 * @brief Handle principale modulo OTA
 */
typedef struct {
    /* Stato */
    ota_state_t state;                          /**< Stato corrente */
    ota_error_t last_error;                     /**< Ultimo errore verificato */

    /* Collegamenti esterni */
    modem_handle_t *modem;                      /**< Puntatore handle modem */

    /* Informazioni download */
    ota_url_t url;                              /**< URL firmware parsed */
    ota_http_response_t http_response;          /**< Risposta HTTP parsed */
    ota_progress_t progress;                    /**< Progresso download */

    /* Buffer download */
    uint8_t download_buffer[OTA_DOWNLOAD_BUFFER_SIZE];  /**< Buffer accumulo dati */
    uint16_t buffer_index;                      /**< Indice corrente in buffer */

    /* Tracking scrittura Flash */
    uint32_t flash_write_address;               /**< Indirizzo corrente scrittura Flash */
    uint32_t total_written;                     /**< Totale byte scritti in Flash */

    /* Informazioni firmware */
    FwHeader_t fw_header;                       /**< Header firmware scaricato */

    /* Callback */
    ota_progress_callback_t progress_callback;  /**< Callback notifica progresso */

    /* Timestamp */
    uint32_t download_start_time;               /**< Timestamp inizio download */
    uint32_t last_progress_update;              /**< Timestamp ultimo update progresso */

} ota_handle_t;

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Ottiene stringa descrittiva stato OTA
 * @param state: Stato OTA
 * @retval Stringa descrittiva (es: "DOWNLOADING")
 */
const char* OTA_GetStateString(ota_state_t state);

/**
 * @brief Ottiene stringa descrittiva errore OTA
 * @param error: Codice errore
 * @retval Stringa descrittiva (es: "Network error")
 */
const char* OTA_GetErrorString(ota_error_t error);

#ifdef __cplusplus
}
#endif

#endif /* APP_OTA_TYPES_H */
