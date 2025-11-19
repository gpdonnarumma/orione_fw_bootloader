/**
 * @file    orione_modem.h
 * @brief   Driver modem SimCom A7663E per progetto ORIONE GPS Tracker
 * @author  ORIONE Team
 * @version 3.0
 * @date    2024
 *
 * @details Driver ottimizzato per le sole funzionalità richieste dal progetto:
 *          - Connessione rete cellulare LTE/GSM
 *          - Invio dati JSON via HTTP POST
 *          - Gestione SMS per allarmi
 *          - Controllo stato SIM e rete
 */

#ifndef ORIONE_MODEM_H
#define ORIONE_MODEM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "orione_hal.h"

/* Exported constants --------------------------------------------------------*/

/* Configurazione UART modem */
#define MODEM_UART_BAUDRATE         115200
#define MODEM_CMD_BUFFER_SIZE       256
#define MODEM_RESP_BUFFER_SIZE      512

/* Tempi di attesa modem (ms) */
#define MODEM_POWER_ON_DELAY        3000
#define MODEM_POWER_OFF_DELAY       2000
#define MODEM_INIT_TIMEOUT          30000
#define MODEM_NETWORK_TIMEOUT       60000
#define MODEM_CMD_TIMEOUT           5000
#define MODEM_HTTP_TIMEOUT          30000

/* Lunghezze massime stringhe */
#define MODEM_IMEI_MAX_LEN          16
#define MODEM_ICCID_MAX_LEN         20
#define MODEM_APN_MAX_LEN           32
#define MODEM_URL_MAX_LEN           128
#define MODEM_SMS_MAX_LEN           160
#define MODEM_PHONE_MAX_LEN         20

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Stati operativi del modem
 */
typedef enum {
    MODEM_STATE_OFF = 0,           /**< Modem spento */
    MODEM_STATE_INITIALIZING,      /**< Inizializzazione in corso */
    MODEM_STATE_READY,             /**< Pronto, SIM OK */
    MODEM_STATE_REGISTERED,        /**< Registrato alla rete */
    MODEM_STATE_CONNECTED,         /**< PDP context attivo, pronto per dati */
    MODEM_STATE_ERROR              /**< Errore */
} modem_state_t;

/**
 * @brief Codici di errore
 */
typedef enum {
    MODEM_OK = 0,                  /**< Operazione completata */
    MODEM_ERROR = -1,              /**< Errore generico */
    MODEM_ERROR_TIMEOUT = -2,      /**< Timeout comunicazione */
    MODEM_ERROR_SIM = -3,          /**< Errore SIM card */
    MODEM_ERROR_NETWORK = -4,      /**< Errore registrazione rete */
    MODEM_ERROR_PDP = -5,          /**< Errore contesto PDP */
    MODEM_ERROR_HTTP = -6,         /**< Errore HTTP */
    MODEM_ERROR_BUSY = -7          /**< Modem occupato */
} modem_error_t;

/**
 * @brief Stato registrazione rete
 */
typedef enum {
    MODEM_REG_NOT_REGISTERED = 0,  /**< Non registrato */
    MODEM_REG_HOME = 1,            /**< Registrato rete home */
    MODEM_REG_SEARCHING = 2,       /**< Ricerca in corso */
    MODEM_REG_DENIED = 3,          /**< Registrazione negata */
    MODEM_REG_UNKNOWN = 4,         /**< Sconosciuto */
    MODEM_REG_ROAMING = 5          /**< In roaming */
} modem_reg_status_t;

/**
 * @brief Informazioni SIM card
 */
typedef struct {
    bool present;                          /**< SIM presente */
    bool ready;                            /**< SIM pronta */
    char iccid[MODEM_ICCID_MAX_LEN];     /**< ICCID */
    char pin_status[16];                   /**< Stato PIN (READY, SIM PIN, etc.) */
} modem_sim_info_t;

/**
 * @brief Informazioni di rete
 */
typedef struct {
    modem_reg_status_t reg_status;        /**< Stato registrazione */
    int8_t rssi;                          /**< RSSI in dBm (-113 to -51) */
    uint8_t ber;                          /**< Bit Error Rate (0-7, 99=unknown) */
    char operator_name[32];               /**< Nome operatore */
    bool gprs_attached;                   /**< GPRS/LTE attached */
} modem_network_info_t;

/**
 * @brief Configurazione APN
 */
typedef struct {
    char apn[MODEM_APN_MAX_LEN];         /**< Nome APN */
    char username[32];                    /**< Username (opzionale) */
    char password[32];                    /**< Password (opzionale) */
} modem_apn_config_t;

/**
 * @brief Struttura SMS
 */
typedef struct {
    char sender[MODEM_PHONE_MAX_LEN];    /**< Numero mittente */
    char message[MODEM_SMS_MAX_LEN];     /**< Testo messaggio */
    char timestamp[24];                    /**< Data/ora ricezione */
} modem_sms_t;

/**
 * @brief Parametri richiesta HTTP POST
 */
typedef struct {
    char url[MODEM_URL_MAX_LEN];         /**< URL completo */
    const char *json_data;                /**< Dati JSON da inviare */
    uint16_t data_len;                    /**< Lunghezza dati */
    uint16_t response_code;               /**< Codice risposta HTTP */
} modem_http_request_t;

/**
 * @brief Handle principale del modem
 */
typedef struct {
    /* Stato */
    modem_state_t state;
    bool initialized;

    /* Informazioni */
    char imei[MODEM_IMEI_MAX_LEN];
    modem_sim_info_t sim_info;
    modem_network_info_t network_info;
    modem_apn_config_t apn_config;

    /* Buffer comunicazione */
    char cmd_buffer[MODEM_CMD_BUFFER_SIZE];
    char resp_buffer[MODEM_RESP_BUFFER_SIZE];

    /* UART */
    OrionUART_t *uart;

    /* Timestamp */
    uint32_t last_activity;

    /* Statistiche */
    uint32_t bytes_sent;
    uint32_t bytes_received;
    uint32_t sms_sent;
    uint32_t errors;
} modem_handle_t;

/* Exported functions --------------------------------------------------------*/

/* --- Inizializzazione e controllo --- */

/**
 * @brief Inizializza il driver del modem
 * @param handle Handle del modem
 * @param uart Puntatore alla struttura UART già inizializzata
 * @return MODEM_OK se successo
 */
modem_error_t Modem_Init(modem_handle_t *handle, OrionUART_t *uart);

/**
 * @brief Accende il modem
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_PowerOn(modem_handle_t *handle);

/**
 * @brief Spegne il modem
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_PowerOff(modem_handle_t *handle);

/**
 * @brief Reset del modem
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_Reset(modem_handle_t *handle);

/**
 * @brief Ottiene lo stato corrente del modem
 * @param handle Handle del modem
 * @return Stato del modem
 */
modem_state_t Modem_GetState(const modem_handle_t *handle);

/* --- Gestione rete --- */

/**
 * @brief Configura l'APN per la connessione dati
 * @param handle Handle del modem
 * @param apn Nome APN
 * @param username Username (NULL se non richiesto)
 * @param password Password (NULL se non richiesta)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_SetAPN(modem_handle_t *handle, const char *apn,
                           const char *username, const char *password);

/**
 * @brief Connette alla rete dati cellulare
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_ConnectNetwork(modem_handle_t *handle);

/**
 * @brief Disconnette dalla rete dati
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_DisconnectNetwork(modem_handle_t *handle);

/**
 * @brief Ottiene informazioni sulla rete
 * @param handle Handle del modem
 * @param info Puntatore alla struttura info (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_GetNetworkInfo(modem_handle_t *handle, modem_network_info_t *info);

/**
 * @brief Verifica lo stato della SIM
 * @param handle Handle del modem
 * @param info Puntatore alla struttura info (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_GetSIMInfo(modem_handle_t *handle, modem_sim_info_t *info);

/* --- Comunicazione dati --- */

/**
 * @brief Invia dati JSON via HTTP POST
 * @param handle Handle del modem
 * @param url URL del server
 * @param json_data Stringa JSON da inviare
 * @param response_code Puntatore per codice risposta HTTP (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_HTTPPost(modem_handle_t *handle, const char *url,
                             const char *json_data, uint16_t *response_code);

/**
 * @brief Invia dati JSON via HTTP POST utilizzando connessione TCP raw
 *
 * Questa funzione implementa il protocollo HTTP manualmente sopra TCP,
 * permettendo di bypassare le limitazioni HTTPS del modem A7663E.
 *
 * ATTENZIONE: Anche se l'URL specifica https://, la connessione TCP
 * sulla porta 443 NON sarà cifrata (no TLS/SSL). Funziona solo con
 * server che accettano connessioni in chiaro.
 *
 * @param handle Handle del modem
 * @param url URL completo (http:// o https://)
 * @param json_data Stringa JSON da inviare
 * @param response_code Puntatore per codice risposta HTTP (output)
 * @return MODEM_OK se successo
 *
 * @note La porta viene determinata automaticamente:
 *       - http:// -> porta 80
 *       - https:// -> porta 443 (ma senza TLS!)
 *
 * @example
 * uint16_t response_code;
 * modem_error_t err = Modem_HTTPPostViaTCP(&modem,
 *                                          "http://api.example.com/data",
 *                                          "{\"temperature\":25.3}",
 *                                          &response_code);
 * if (err == MODEM_OK && response_code == 200) {
 *     // Successo!
 * }
 */
modem_error_t Modem_HTTPPostViaTCP(modem_handle_t *handle, const char *url,
                                   const char *json_data, uint16_t *response_code);

/**
 * @brief  Inizializza il servizio HTTPS con configurazione SSL/TLS
 * @param  handle: Puntatore all'handle del modem
 * @retval modem_error_t: MODEM_OK se successo
 */
modem_error_t Modem_InitHTTPS(modem_handle_t *handle);

/**
 * @brief  Invia HTTP POST tramite SSL/TLS
 * @param  handle: Puntatore all'handle del modem
 * @param  url: URL completo (es. "https://example.com/api/data")
 * @param  json_data: Stringa JSON da inviare
 * @param  response_code: Puntatore per codice risposta HTTP (output)
 * @retval modem_error_t: MODEM_OK se successo
 */
modem_error_t Modem_HTTPPostViaSSL(modem_handle_t *handle,
                                   const char *url,
                                   const char *json_data,
                                   uint16_t *response_code);

/* --- Funzioni HTTPS raw per OTA download --- */

/**
 * @brief Apre connessione HTTPS raw (per download firmware OTA)
 * @param handle: Puntatore handle modem
 * @param hostname: Hostname server (es: "api.example.com")
 * @param port: Porta (443 per HTTPS, 80 per HTTP)
 * @param timeout_ms: Timeout connessione (raccomandato: 30000 ms per handshake SSL)
 * @retval modem_error_t: MODEM_OK se successo
 *
 * @note Esegue handshake SSL/TLS completo
 * @note Usa channel 0 per la connessione
 */
modem_error_t Modem_HTTPS_Open(modem_handle_t *handle,
                               const char *hostname,
                               uint16_t port,
                               uint32_t timeout_ms);

/**
 * @brief Invia dati raw su connessione HTTPS
 * @param handle: Puntatore handle modem
 * @param data: Buffer dati da inviare
 * @param length: Lunghezza dati (max ~2048 byte)
 * @param timeout_ms: Timeout invio
 * @retval modem_error_t: MODEM_OK se successo
 *
 * @note Usa per inviare richiesta HTTP GET manuale
 */
modem_error_t Modem_HTTPS_Send(modem_handle_t *handle,
                               const uint8_t *data,
                               uint16_t length,
                               uint32_t timeout_ms);

/**
 * @brief Riceve dati raw da connessione HTTPS
 * @param handle: Puntatore handle modem
 * @param buffer: Buffer ricezione (output)
 * @param max_length: Dimensione massima buffer (max 512 byte per comando)
 * @param received_length: Byte effettivamente ricevuti (output)
 * @param timeout_ms: Timeout ricezione
 * @retval modem_error_t: MODEM_OK se successo, MODEM_ERROR se connessione chiusa
 *
 * @note Modem A7663E ritorna max 512 byte per comando CCHRECV
 * @note Se connessione chiusa da server: ritorna MODEM_ERROR con received_length=0
 */
modem_error_t Modem_HTTPS_Receive(modem_handle_t *handle,
                                  uint8_t *buffer,
                                  uint16_t max_length,
                                  uint16_t *received_length,
                                  uint32_t timeout_ms);

/**
 * @brief Chiude connessione HTTPS
 * @param handle: Puntatore handle modem
 * @param timeout_ms: Timeout chiusura
 * @retval modem_error_t: MODEM_OK se successo
 */
modem_error_t Modem_HTTPS_Close(modem_handle_t *handle, uint32_t timeout_ms);

/* --- Gestione SMS --- */

/**
 * @brief Invia un SMS
 * @param handle Handle del modem
 * @param phone_number Numero destinatario (formato internazionale)
 * @param message Testo del messaggio
 * @return MODEM_OK se successo
 */
modem_error_t Modem_SendSMS(modem_handle_t *handle, const char *phone_number,
                            const char *message);

/**
 * @brief Legge un SMS dalla memoria
 * @param handle Handle del modem
 * @param index Indice SMS (1-based)
 * @param sms Puntatore alla struttura SMS (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_ReadSMS(modem_handle_t *handle, uint16_t index, modem_sms_t *sms);

/**
 * @brief Elimina tutti gli SMS letti
 * @param handle Handle del modem
 * @return MODEM_OK se successo
 */
modem_error_t Modem_DeleteAllSMS(modem_handle_t *handle);

/* --- Utility --- */

/**
 * @brief Invia comando AT e attende risposta
 * @param handle Handle del modem
 * @param cmd Comando AT (senza \r\n)
 * @param response Buffer per risposta (può essere NULL)
 * @param response_size Dimensione buffer risposta
 * @param timeout_ms Timeout in millisecondi
 * @return MODEM_OK se successo
 */
modem_error_t Modem_SendATCommand(modem_handle_t *handle, const char *cmd,
                                  char *response, size_t response_size,
                                  uint32_t timeout_ms);

/**
 * @brief Ottiene l'IMEI del modem
 * @param handle Handle del modem
 * @param imei Buffer per IMEI (min 16 caratteri)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_GetIMEI(modem_handle_t *handle, char *imei);

/**
 * @brief Ottiene il livello del segnale
 * @param handle Handle del modem
 * @param rssi Puntatore per RSSI in dBm (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_GetSignalStrength(modem_handle_t *handle, int8_t *rssi);

#ifdef __cplusplus
}
#endif

#endif /* ORIONE_MODEM_H */
