/**
 * @file    orione_modem.c
 * @brief   Implementazione driver modem SimCom A7663E per progetto ORIONE
 * @author  ORIONE Team
 * @version 3.0
 * @date    2024
 */

/* Includes ------------------------------------------------------------------*/
#include "orione_modem.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

/* Private defines -----------------------------------------------------------*/

/* Comandi AT base */
#define AT_CMD_TEST             "AT"
#define AT_CMD_ECHO_OFF         "ATE0"
#define AT_CMD_ERROR_NUMERIC    "AT+CMEE=1"
#define AT_CMD_GET_IMEI         "AT+CGSN"
#define AT_CMD_GET_ICCID        "AT+CCID"
#define AT_CMD_SIM_STATUS       "AT+CPIN?"
#define AT_CMD_SIGNAL           "AT+CSQ"
#define AT_CMD_REG_STATUS       "AT+CREG?"
#define AT_CMD_GPRS_REG_STATUS  "AT+CGREG?"
#define AT_CMD_ATTACH_GPRS      "AT+CGATT=1"
#define AT_CMD_DETACH_GPRS      "AT+CGATT=0"
#define AT_CMD_SET_APN          "AT+CGDCONT=1,\"IP\",\"%s\""
#define AT_CMD_SET_PIN			"AT+CPIN=%s"
#define AT_CMD_ACTIVATE_PDP     "AT+CGACT=1,1"
#define AT_CMD_DEACTIVATE_PDP   "AT+CGACT=0,1"
#define AT_CMD_GET_OPERATOR     "AT+COPS?"

/* Comandi SMS */
#define AT_CMD_SMS_FORMAT       "AT+CMGF=1"        /* Text mode */
#define AT_CMD_SMS_CHARSET      "AT+CSCS=\"GSM\""  /* GSM charset */
#define AT_CMD_SMS_SEND         "AT+CMGS=\"%s\""
#define AT_CMD_SMS_READ         "AT+CMGR=%d"
#define AT_CMD_SMS_DELETE_ALL   "AT+CMGD=1,4"      /* Delete all SMS */

/* Comandi HTTP */
#define AT_CMD_HTTP_INIT        "AT+HTTPINIT"
#define AT_CMD_HTTP_TERM        "AT+HTTPTERM"
#define AT_CMD_HTTP_PARA_URL    "AT+HTTPPARA=\"URL\",\"%s\""
#define AT_CMD_HTTP_PARA_CONTENT "AT+HTTPPARA=\"CONTENT\",\"application/json\""
#define AT_CMD_HTTP_DATA        "AT+HTTPDATA=%d,10000"
#define AT_CMD_HTTP_ACTION      "AT+HTTPACTION=1"  /* POST */
#define AT_CMD_HTTP_READ        "AT+HTTPREAD"

/* Comandi SSL/TLS e HTTPS avanzati (testati)*/
#define AT_CMD_SSL_VERSION      "AT+CSSLCFG=\"sslversion\",0,4"      /* TLS 1.2 */
#define AT_CMD_SSL_AUTHMODE     "AT+CSSLCFG=\"authmode\",0,0"       /* No cert verify */
#define AT_CMD_SSL_ENABLESNI    "AT+CSSLCFG=\"enableSNI\",0,1"      /* Enable SNI */
#define AT_CMD_HTTP_START       "AT+CCHSTART"                        /* Start HTTP service */
#define AT_CMD_HTTP_SSLCFG      "AT+CCHSSLCFG=0,0"                   /* Associate SSL to channel */
#define AT_CMD_HTTP_OPEN        "AT+CCHOPEN=0,\"%s\",%u,2"          /* Open HTTPS connection */
#define AT_CMD_HTTP_SEND        "AT+CCHSEND=0,%d"                    /* Send HTTP data */
#define AT_CMD_HTTP_RECV        "AT+CCHRECV=0,512"                   /* Receive HTTP response */
#define AT_CMD_HTTP_CLOSE       "AT+CCHCLOSE=0"                      /* Close HTTP connection */

/* Comandi SSL/TLS */
#define AT_CMD_SSL_CFG_VERSION      "AT+CSSLCFG=\"sslversion\",%d,%d"
#define AT_CMD_SSL_CFG_AUTHMODE     "AT+CSSLCFG=\"authmode\",%d,%d"
#define AT_CMD_SSL_CFG_SNI          "AT+CSSLCFG=\"enableSNI\",%d,%d"
#define AT_CMD_CCH_START            "AT+CCHSTART"
#define AT_CMD_CCH_STOP             "AT+CCHSTOP"
#define AT_CMD_CCH_SSL_CFG          "AT+CCHSSLCFG=%d,%d"
#define AT_CMD_CCH_OPEN             "AT+CCHOPEN=%d,\"%s\",%d,%d"
#define AT_CMD_CCH_CLOSE            "AT+CCHCLOSE=%d"
#define AT_CMD_CCH_SEND             "AT+CCHSEND=%d,%d"
#define AT_CMD_CCH_RECV             "AT+CCHRECV=%d,%d"

/* Risposte SSL */
#define AT_RESP_CCH_START           "+CCHSTART:"
#define AT_RESP_CCH_OPEN            "+CCHOPEN:"
#define AT_RESP_CCH_CLOSE           "+CCHCLOSE:"
#define AT_RESP_CCH_RECV            "+CCHRECV:"

/* Timeout SSL */
#define MODEM_SSL_HANDSHAKE_TIMEOUT 30000
#define MODEM_SSL_SEND_TIMEOUT      15000
#define MODEM_SSL_RECV_TIMEOUT      30000

/* Terminatori e risposte */
#define AT_TERMINATOR           "\r\n"
#define AT_RESP_OK              "OK"
#define AT_RESP_ERROR           "ERROR"
#define AT_RESP_READY           "READY"
#define AT_RESP_DOWNLOAD        "DOWNLOAD"
#define AT_RESP_PROMPT          ">"

/* Private function prototypes -----------------------------------------------*/
static modem_error_t send_at_command(modem_handle_t *handle, const char *cmd,
                                     uint32_t timeout_ms);
static bool wait_for_response(modem_handle_t *handle, const char *expected,
                              uint32_t timeout_ms);
static modem_error_t check_sim_status(modem_handle_t *handle);
static modem_error_t wait_network_registration(modem_handle_t *handle, uint32_t timeout_ms);
static int8_t parse_signal_strength(const char *response);
static modem_reg_status_t parse_registration_status(const char *response);

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Invia comando AT e attende risposta OK/ERROR
 */
static modem_error_t send_at_command(modem_handle_t *handle, const char *cmd,
                                     uint32_t timeout_ms)
{
    if (!handle || !handle->uart || !cmd) {
        return MODEM_ERROR;
    }

    /* Pulisce buffer ricezione */
    Orion_UART_Clear(handle->uart);
    memset(handle->resp_buffer, 0, MODEM_RESP_BUFFER_SIZE);

    /* Prepara comando con terminatore */
    snprintf(handle->cmd_buffer, MODEM_CMD_BUFFER_SIZE, "%s%s", cmd, AT_TERMINATOR);
    Orion_UART_Clear(handle->uart);
    /* Invia comando */
    if (Orion_UART_SendString(handle->uart, handle->cmd_buffer) != HAL_OK) {
        handle->errors++;
        return MODEM_ERROR;
    }

    /* Attende risposta */
    uint32_t start = Orion_GetTick();
    uint16_t idx = 0;

    while ((Orion_GetTick() - start) < timeout_ms) {
        uint8_t byte;
        if (Orion_UART_Receive(handle->uart, &byte, 1, 10) == HAL_OK) {
            if (idx < MODEM_RESP_BUFFER_SIZE - 1) {
                handle->resp_buffer[idx++] = byte;
                handle->resp_buffer[idx] = '\0';

                /* Verifica se risposta completa */
                if (strstr(handle->resp_buffer, AT_RESP_OK)) {
                    handle->last_activity = Orion_GetTick();
                    return MODEM_OK;
                }
                if (strstr(handle->resp_buffer, AT_RESP_ERROR)) {
                    handle->errors++;
                    return MODEM_ERROR;
                }
            }
        }
    }

    handle->errors++;
    return MODEM_ERROR_TIMEOUT;
}

/**
 * @brief Attende una specifica risposta
 */
static bool wait_for_response(modem_handle_t *handle, const char *expected,
                              uint32_t timeout_ms)
{
    uint32_t start = Orion_GetTick();
    uint16_t idx = 0;

    memset(handle->resp_buffer, 0, MODEM_RESP_BUFFER_SIZE);

    while ((Orion_GetTick() - start) < timeout_ms) {
        uint8_t byte;
        if (Orion_UART_Receive(handle->uart, &byte, 1, 10) == HAL_OK) {
            if (idx < MODEM_RESP_BUFFER_SIZE - 1) {
                handle->resp_buffer[idx++] = byte;
                handle->resp_buffer[idx] = '\0';

                if (strstr(handle->resp_buffer, expected)) {
                    return true;
                }
            }
        }
    }
    return false;
}

/**
 * @brief Verifica stato SIM
 */
static modem_error_t check_sim_status(modem_handle_t *handle)
{
    modem_error_t err = send_at_command(handle, AT_CMD_SIM_STATUS, 2000);
    if (err != MODEM_OK) {
        return MODEM_ERROR_SIM;
    }

    handle->sim_info.present = false;
    handle->sim_info.ready = false;

    if (strstr(handle->resp_buffer, "READY")) {
        handle->sim_info.present = true;
        handle->sim_info.ready = true;
        strcpy(handle->sim_info.pin_status, "READY");
    } else if (strstr(handle->resp_buffer, "SIM PIN")) {
        handle->sim_info.present = true;
        strcpy(handle->sim_info.pin_status, "SIM PIN");
    } else if (strstr(handle->resp_buffer, "SIM PUK")) {
        handle->sim_info.present = true;
        strcpy(handle->sim_info.pin_status, "SIM PUK");
    } else {
        strcpy(handle->sim_info.pin_status, "NOT INSERTED");
        return MODEM_ERROR_SIM;
    }

    /* Se SIM pronta, legge ICCID */
    if (handle->sim_info.ready) {
        err = send_at_command(handle, AT_CMD_GET_ICCID, 2000);
        if (err == MODEM_OK) {
            char *start = strstr(handle->resp_buffer, "+CCID:");
            if (start) {
                start += 6;
                while (*start == ' ') start++;
                sscanf(start, "%19s", handle->sim_info.iccid);
            }
        }
    }

    return handle->sim_info.ready ? MODEM_OK : MODEM_ERROR_SIM;
}

/**
 * @brief Attende registrazione rete
 */
static modem_error_t wait_network_registration(modem_handle_t *handle, uint32_t timeout_ms)
{
    uint32_t start = Orion_GetTick();

    while ((Orion_GetTick() - start) < timeout_ms) {
        /* Controlla registrazione */
        modem_error_t err = send_at_command(handle, AT_CMD_REG_STATUS, 2000);
        if (err == MODEM_OK) {
            modem_reg_status_t status = parse_registration_status(handle->resp_buffer);
            handle->network_info.reg_status = status;

            if (status == MODEM_REG_HOME || status == MODEM_REG_ROAMING) {
                return MODEM_OK;
            }
        }

        Orion_Delay_ms(2000);
    }

    return MODEM_ERROR_NETWORK;
}

/**
 * @brief Parse livello segnale da risposta AT+CSQ
 */
static int8_t parse_signal_strength(const char *response)
{
    int rssi_raw = 99;
    char *pos = strstr(response, "+CSQ:");

    if (pos) {
        sscanf(pos, "+CSQ: %d", &rssi_raw);
    }

    /* Converti in dBm */
    if (rssi_raw == 0) return -113;
    if (rssi_raw == 1) return -111;
    if (rssi_raw >= 2 && rssi_raw <= 30) return -109 + (rssi_raw - 2) * 2;
    if (rssi_raw == 31) return -51;

    return -113; /* Unknown */
}

/**
 * @brief Parse stato registrazione da risposta AT+CREG
 */
static modem_reg_status_t parse_registration_status(const char *response)
{
    int n, stat;
    char *pos = strstr(response, "+CREG:");

    if (pos) {
        if (sscanf(pos, "+CREG: %d,%d", &n, &stat) == 2) {
            return (modem_reg_status_t)stat;
        }
    }

    return MODEM_REG_UNKNOWN;
}

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Inizializza il driver del modem
 */
modem_error_t Modem_Init(modem_handle_t *handle, OrionUART_t *uart)
{
    if (!handle || !uart) {
        return MODEM_ERROR;
    }

    /* Reset struttura */
    memset(handle, 0, sizeof(modem_handle_t));
    handle->state = MODEM_STATE_OFF;
    handle->uart = uart;

    /* Configura pin controllo modem (già fatto in orione_hal) */
    MDM_POWER_OFF();
    MDM_PWRKEY_LOW();

    handle->initialized = true;
    return MODEM_OK;
}

/**
 * @brief Accende il modem
 */
modem_error_t Modem_PowerOn(modem_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return MODEM_ERROR;
    }

    if (handle->state != MODEM_STATE_OFF) {
        return MODEM_OK;  /* Già acceso */
    }

    handle->state = MODEM_STATE_INITIALIZING;

    /* Sequenza accensione: impulso su PWRKEY */
    MDM_POWER_OFF();
    MDM_PWRKEY_HIGH();
    Orion_Delay_ms(500);
    MDM_POWER_ON();
    /* Attende avvio (3 secondi) */
    Orion_Delay_ms(MODEM_POWER_ON_DELAY);

    /* Test comunicazione AT */
    for (int i = 0; i < 5; i++) {
        if (send_at_command(handle, AT_CMD_TEST, 1000) == MODEM_OK) {
            break;
        }
        Orion_Delay_ms(500);
    }

    /* Configurazione base */
    send_at_command(handle, AT_CMD_ECHO_OFF, 1000);
    send_at_command(handle, AT_CMD_ERROR_NUMERIC, 1000);
    send_at_command(handle, AT_CMD_SMS_FORMAT, 1000);
    send_at_command(handle, AT_CMD_SMS_CHARSET, 1000);
    //sent_at_command(handle, "AT+CPIN=1881",1000 );
    char cmd[128];
    snprintf(cmd, sizeof(cmd), AT_CMD_SET_PIN, SIM_PIN);
    if (send_at_command(handle, cmd, 5000) != MODEM_OK) {
        return MODEM_ERROR_PDP;
    }

    Orion_UART_Clear(handle->uart);
    /* Ottiene IMEI */
    if (send_at_command(handle, AT_CMD_GET_IMEI, 2000) == MODEM_OK) {
        char *start = strchr(handle->resp_buffer, '\n');
        if (start) {
            start++;
            char *end = strchr(start, '\r');
            if (end) {
                int len = end - start;
                if (len < MODEM_IMEI_MAX_LEN) {
                    memcpy(handle->imei, start, len);
                    handle->imei[len] = '\0';
                }
            }
        }
    }

    /* Verifica SIM */
    //if (check_sim_status(handle) != MODEM_OK) {
    //    handle->state = MODEM_STATE_ERROR;
    //    return MODEM_ERROR_SIM;
    //}

    handle->state = MODEM_STATE_READY;
    return MODEM_OK;
}

/**
 * @brief Spegne il modem
 */
modem_error_t Modem_PowerOff(modem_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return MODEM_ERROR;
    }

    if (handle->state == MODEM_STATE_OFF) {
        return MODEM_OK;
    }

    /* Disconnette se connesso */
    if (handle->state == MODEM_STATE_CONNECTED) {
        Modem_DisconnectNetwork(handle);
    }

    /* Comando shutdown */
    send_at_command(handle, "AT+CPOF", 5000);
    Orion_Delay_ms(1000);

    /* Forza spegnimento hardware */
    MDM_PWRKEY_LOW();
    Orion_Delay_ms(2000);
    MDM_PWRKEY_HIGH();

    Orion_Delay_ms(MODEM_POWER_OFF_DELAY);

    handle->state = MODEM_STATE_OFF;
    return MODEM_OK;
}

/**
 * @brief Reset del modem
 */
modem_error_t Modem_Reset(modem_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return MODEM_ERROR;
    }

    /* Spegne e riaccende */
    Modem_PowerOff(handle);
    Orion_Delay_ms(1000);
    return Modem_PowerOn(handle);
}

/**
 * @brief Ottiene lo stato del modem
 */
modem_state_t Modem_GetState(const modem_handle_t *handle)
{
    if (!handle) {
        return MODEM_STATE_OFF;
    }
    return handle->state;
}

/**
 * @brief Configura l'APN
 */
modem_error_t Modem_SetAPN(modem_handle_t *handle, const char *apn,
                           const char *username, const char *password)
{
    if (!handle || !apn) {
        return MODEM_ERROR;
    }

    strncpy(handle->apn_config.apn, apn, MODEM_APN_MAX_LEN - 1);

    if (username) {
        strncpy(handle->apn_config.username, username, 31);
    }

    if (password) {
        strncpy(handle->apn_config.password, password, 31);
    }

    return MODEM_OK;
}

/**
 * @brief Connette alla rete dati
 */
modem_error_t Modem_ConnectNetwork(modem_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return MODEM_ERROR;
    }

    if (handle->state < MODEM_STATE_READY) {
        return MODEM_ERROR;
    }

    if (handle->state == MODEM_STATE_CONNECTED) {
        return MODEM_OK;  /* Già connesso */
    }

    /* Attende registrazione rete */
    if (wait_network_registration(handle, MODEM_NETWORK_TIMEOUT) != MODEM_OK) {
        return MODEM_ERROR_NETWORK;
    }

    handle->state = MODEM_STATE_REGISTERED;

    /* Configura APN */
    char cmd[128];
    snprintf(cmd, sizeof(cmd), AT_CMD_SET_APN, handle->apn_config.apn);
    if (send_at_command(handle, cmd, 5000) != MODEM_OK) {
        return MODEM_ERROR_PDP;
    }

    /* Attach GPRS */
    if (send_at_command(handle, AT_CMD_ATTACH_GPRS, 30000) != MODEM_OK) {
        return MODEM_ERROR_PDP;
    }

    /* Attiva contesto PDP */
    if (send_at_command(handle, AT_CMD_ACTIVATE_PDP, 30000) != MODEM_OK) {
        return MODEM_ERROR_PDP;
    }

    handle->network_info.gprs_attached = true;
    handle->state = MODEM_STATE_CONNECTED;

    return MODEM_OK;
}

/**
 * @brief Disconnette dalla rete dati
 */
modem_error_t Modem_DisconnectNetwork(modem_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return MODEM_ERROR;
    }

    if (handle->state < MODEM_STATE_CONNECTED) {
        return MODEM_OK;
    }

    /* Disattiva PDP */
    send_at_command(handle, AT_CMD_DEACTIVATE_PDP, 5000);

    /* Detach GPRS */
    send_at_command(handle, AT_CMD_DETACH_GPRS, 5000);

    handle->network_info.gprs_attached = false;
    handle->state = MODEM_STATE_REGISTERED;

    return MODEM_OK;
}

/**
 * @brief Ottiene informazioni di rete
 */
modem_error_t Modem_GetNetworkInfo(modem_handle_t *handle, modem_network_info_t *info)
{
    if (!handle || !info) {
        return MODEM_ERROR;
    }

    /* Stato registrazione */
    if (send_at_command(handle, AT_CMD_REG_STATUS, 2000) == MODEM_OK) {
        handle->network_info.reg_status = parse_registration_status(handle->resp_buffer);
    }

    /* Livello segnale */
    if (send_at_command(handle, AT_CMD_SIGNAL, 2000) == MODEM_OK) {
        handle->network_info.rssi = parse_signal_strength(handle->resp_buffer);

        /* Estrai BER */
        int rssi_raw, ber;
        if (sscanf(handle->resp_buffer, "+CSQ: %d,%d", &rssi_raw, &ber) == 2) {
            handle->network_info.ber = ber;
        }
    }

    /* Nome operatore */
    if (send_at_command(handle, AT_CMD_GET_OPERATOR, 2000) == MODEM_OK) {
        char *start = strstr(handle->resp_buffer, "\"");
        if (start) {
            start++;
            char *end = strchr(start, '\"');
            if (end) {
                int len = end - start;
                if (len < 32) {
                    memcpy(handle->network_info.operator_name, start, len);
                    handle->network_info.operator_name[len] = '\0';
                }
            }
        }
    }

    memcpy(info, &handle->network_info, sizeof(modem_network_info_t));
    return MODEM_OK;
}

/**
 * @brief Ottiene informazioni SIM
 */
modem_error_t Modem_GetSIMInfo(modem_handle_t *handle, modem_sim_info_t *info)
{
    if (!handle || !info) {
        return MODEM_ERROR;
    }

    check_sim_status(handle);
    memcpy(info, &handle->sim_info, sizeof(modem_sim_info_t));

    return handle->sim_info.ready ? MODEM_OK : MODEM_ERROR_SIM;
}

/**
 * @brief Invia dati JSON via HTTP POST
 */
modem_error_t Modem_HTTPPost(modem_handle_t *handle, const char *url,
                             const char *json_data, uint16_t *response_code)
{
    if (!handle || !url || !json_data) {
        return MODEM_ERROR;
    }

    if (handle->state != MODEM_STATE_CONNECTED) {
        return MODEM_ERROR_NETWORK;
    }

    modem_error_t err;
    char cmd[256];

    /* Inizializza servizio HTTP */
    err = send_at_command(handle, AT_CMD_HTTP_INIT, 5000);
    if (err != MODEM_OK) {
        return MODEM_ERROR_HTTP;
    }

    /* Imposta URL */
    snprintf(cmd, sizeof(cmd), AT_CMD_HTTP_PARA_URL, url);
    err = send_at_command(handle, cmd, 5000);
    if (err != MODEM_OK) {
        goto http_cleanup;
    }

    /* Imposta Content-Type */
    err = send_at_command(handle, AT_CMD_HTTP_PARA_CONTENT, 2000);
    if (err != MODEM_OK) {
        goto http_cleanup;
    }

    /* Prepara invio dati */
    uint16_t data_len = strlen(json_data);
    snprintf(cmd, sizeof(cmd), AT_CMD_HTTP_DATA, data_len);

    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK ||
        Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        err = MODEM_ERROR_HTTP;
        goto http_cleanup;
    }

    /* Attende prompt DOWNLOAD */
    if (!wait_for_response(handle, AT_RESP_DOWNLOAD, 5000)) {
        err = MODEM_ERROR_HTTP;
        goto http_cleanup;
    }

    /* Invia dati JSON */
    if (Orion_UART_Send(handle->uart, (const uint8_t*)json_data, data_len) != HAL_OK) {
        err = MODEM_ERROR_HTTP;
        goto http_cleanup;
    }

    /* Attende OK */
    if (!wait_for_response(handle, AT_RESP_OK, 10000)) {
        err = MODEM_ERROR_HTTP;
        goto http_cleanup;
    }

    /* Esegue POST */
    err = send_at_command(handle, AT_CMD_HTTP_ACTION, MODEM_HTTP_TIMEOUT);
    if (err != MODEM_OK) {
        goto http_cleanup;
    }

    /* Parse response code */
    char *pos = strstr(handle->resp_buffer, "+HTTPACTION:");
    if (pos) {
        int method, code, len;
        if (sscanf(pos, "+HTTPACTION: %d,%d,%d", &method, &code, &len) == 3) {
            if (response_code) {
                *response_code = code;
            }
            if (code == 200 || code == 201) {
                handle->bytes_sent += data_len;
                err = MODEM_OK;
            } else {
                err = MODEM_ERROR_HTTP;
            }
        }
    }

http_cleanup:
    /* Termina servizio HTTP */
    send_at_command(handle, AT_CMD_HTTP_TERM, 2000);

    return err;
}

/**
 * @brief Invia dati JSON via HTTP POST utilizzando connessione TCP raw
 *
 * Questa funzione implementa il protocollo HTTP manualmente sopra TCP,
 * permettendo di bypassare le limitazioni HTTPS del modem A7663E.
 *
 * @param handle Handle del modem
 * @param url URL completo (http:// o https://)
 * @param json_data Dati JSON da inviare
 * @param response_code Puntatore per codice risposta HTTP (output)
 * @return MODEM_OK se successo
 */
modem_error_t Modem_HTTPPostViaTCP(modem_handle_t *handle, const char *url,
                                   const char *json_data, uint16_t *response_code)
{
    if (!handle || !url || !json_data) {
        return MODEM_ERROR;
    }

    if (handle->state != MODEM_STATE_CONNECTED) {
        return MODEM_ERROR_NETWORK;
    }

    modem_error_t err;
    char cmd[256];
    char host[128] = {0};
    char path[128] = {0};
    uint16_t port = 80;
    uint8_t link_num = 0;  // Utilizziamo il socket 0

    /* ===== 1. PARSING URL ===== */

    // Determina schema e porta
    const char *url_start = url;
    if (strncmp(url, "https://", 8) == 0) {
        port = 443;
        url_start += 8;
    } else if (strncmp(url, "http://", 7) == 0) {
        port = 80;
        url_start += 7;
    } else {
        // Nessuno schema specificato, assume HTTP
        port = 80;
    }

    // Estrae host e path
    const char *path_start = strchr(url_start, '/');
    if (path_start) {
        // Copia host
        size_t host_len = path_start - url_start;
        if (host_len >= sizeof(host)) host_len = sizeof(host) - 1;
        strncpy(host, url_start, host_len);
        host[host_len] = '\0';

        // Copia path
        strncpy(path, path_start, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    } else {
        // Nessun path specificato, usa root
        strncpy(host, url_start, sizeof(host) - 1);
        host[sizeof(host) - 1] = '\0';
        strcpy(path, "/");
    }

    // Rimuove eventuale porta dall'host (se presente nella forma host:port)
    char *port_separator = strchr(host, ':');
    if (port_separator) {
        *port_separator = '\0';
        port = atoi(port_separator + 1);
    }

    /* ===== 2. APERTURA SOCKET TCP ===== */

    // Verifica se il servizio socket è già attivo
    err = send_at_command(handle, "AT+NETOPEN?", 5000);
    if (err != MODEM_OK) {
        return MODEM_ERROR_NETWORK;
    }

    // Se +NETOPEN: 0, il servizio non è attivo, lo attiviamo
    if (strstr(handle->resp_buffer, "+NETOPEN: 0")) {
        err = send_at_command(handle, "AT+NETOPEN", 120000);
        if (err != MODEM_OK) {
            return MODEM_ERROR_NETWORK;
        }

        // Attende conferma apertura
        if (!wait_for_response(handle, "+NETOPEN: 0", 5000)) {
            return MODEM_ERROR_NETWORK;
        }
    }

    // Apre connessione TCP al server
    snprintf(cmd, sizeof(cmd), "AT+CIPOPEN=%d,\"TCP\",\"%s\",%d",
             link_num, host, port);

    err = send_at_command(handle, cmd, 120000);
    if (err != MODEM_OK) {
        goto tcp_cleanup;
    }

    // Attende conferma connessione
    if (!wait_for_response(handle, "+CIPOPEN: 0,0", 5000)) {
        err = MODEM_ERROR_NETWORK;
        goto tcp_cleanup;
    }

    /* ===== 3. COSTRUZIONE RICHIESTA HTTP ===== */

    uint16_t content_length = strlen(json_data);
    char http_request[1024];
    int http_request_len;

    http_request_len = snprintf(http_request, sizeof(http_request),
        "POST %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        path, host, content_length, json_data);

    if (http_request_len >= sizeof(http_request)) {
        err = MODEM_ERROR;
        goto tcp_cleanup;
    }

    /* ===== 4. INVIO RICHIESTA HTTP ===== */

    // Imposta modalità di ricezione manuale
    err = send_at_command(handle, "AT+CIPRXGET=1", 2000);
    if (err != MODEM_OK) {
        goto tcp_cleanup;
    }

    // Prepara invio dati
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d,%d", link_num, http_request_len);

    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK ||
        Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        err = MODEM_ERROR;
        goto tcp_cleanup;
    }

    // Attende prompt '>'
    if (!wait_for_response(handle, ">", 5000)) {
        err = MODEM_ERROR;
        goto tcp_cleanup;
    }

    // Invia richiesta HTTP
    if (Orion_UART_Send(handle->uart, (const uint8_t*)http_request,
                        http_request_len) != HAL_OK) {
        err = MODEM_ERROR;
        goto tcp_cleanup;
    }

    // Attende conferma invio
    uint32_t send_start = Orion_GetTick();
    memset(handle->resp_buffer, 0, MODEM_RESP_BUFFER_SIZE);
    uint16_t idx = 0;

    while ((Orion_GetTick() - send_start) < 10000) {
        uint8_t byte;
        if (Orion_UART_Receive(handle->uart, &byte, 1, 10) == HAL_OK) {
            if (idx < MODEM_RESP_BUFFER_SIZE - 1) {
                handle->resp_buffer[idx++] = byte;
                handle->resp_buffer[idx] = '\0';

                // Cerca +CIPSEND: link_num,req_len,cnf_len
                if (strstr(handle->resp_buffer, "+CIPSEND:")) {
                    char *cipsend = strstr(handle->resp_buffer, "+CIPSEND:");
                    int link, req_len, cnf_len;
                    if (sscanf(cipsend, "+CIPSEND: %d,%d,%d",
                              &link, &req_len, &cnf_len) == 3) {
                        if (cnf_len != http_request_len) {
                            err = MODEM_ERROR;
                            goto tcp_cleanup;
                        }
                        break;
                    }
                }
            }
        }
    }

    /* ===== 5. RICEZIONE RISPOSTA HTTP ===== */

    // Attende notifica di dati ricevuti (+CIPRXGET: 1,link_num)
    uint32_t recv_start = Orion_GetTick();
    bool data_available = false;

    while ((Orion_GetTick() - recv_start) < MODEM_HTTP_TIMEOUT) {
    	Orion_Delay_ms(100);  // Piccolo delay per dare tempo al server

        // Verifica se ci sono dati da leggere
        snprintf(cmd, sizeof(cmd), "AT+CIPRXGET=4,%d", link_num);
        err = send_at_command(handle, cmd, 5000);
        if (err == MODEM_OK) {
            // Cerca +CIPRXGET: 4,link_num,rest_len
            char *rxget = strstr(handle->resp_buffer, "+CIPRXGET: 4");
            if (rxget) {
                int link, rest_len;
                if (sscanf(rxget, "+CIPRXGET: 4,%d,%d", &link, &rest_len) == 2) {
                    if (rest_len > 0) {
                        data_available = true;
                        break;
                    }
                }
            }
        }
    }

    if (!data_available) {
        err = MODEM_ERROR_TIMEOUT;
        goto tcp_cleanup;
    }

    // Legge risposta HTTP
    snprintf(cmd, sizeof(cmd), "AT+CIPRXGET=2,%d,512", link_num);
    err = send_at_command(handle, cmd, 10000);
    if (err != MODEM_OK) {
        goto tcp_cleanup;
    }

    /* ===== 6. PARSING RISPOSTA HTTP ===== */

    // Cerca la status line HTTP (es: "HTTP/1.1 200 OK")
    char *http_response = strstr(handle->resp_buffer, "HTTP/");
    if (http_response) {
        // Salta "HTTP/1.x "
        char *status_code_str = strchr(http_response, ' ');
        if (status_code_str) {
            status_code_str++; // Salta lo spazio
            int code = atoi(status_code_str);

            if (response_code) {
                *response_code = (uint16_t)code;
            }

            // Considera successo codici 2xx
            if (code >= 200 && code < 300) {
                handle->bytes_sent += http_request_len;
                err = MODEM_OK;
            } else {
                err = MODEM_ERROR_HTTP;
            }
        } else {
            err = MODEM_ERROR_HTTP;
        }
    } else {
        err = MODEM_ERROR_HTTP;
    }

tcp_cleanup:
    /* ===== 7. CHIUSURA CONNESSIONE ===== */

    // Chiude il socket TCP
    snprintf(cmd, sizeof(cmd), "AT+CIPCLOSE=%d", link_num);
    send_at_command(handle, cmd, 10000);

    // Attende conferma chiusura
    Orion_Delay_ms(500);

    return err;
}

/**
 * @brief  Inizializza il servizio HTTPS con configurazione SSL/TLS
 */
modem_error_t Modem_InitHTTPS(modem_handle_t *handle)
{
    modem_error_t err;

    if (!handle || !handle->uart) {
        return MODEM_ERROR;
    }

    Debug_Printf("\n[MODEM] Inizializzazione HTTPS/SSL...\r\n");

    /* Configura versione SSL (TLS 1.2) */
    Debug_Printf("  Configurazione SSL version...\r\n");
    err = send_at_command(handle, AT_CMD_SSL_VERSION, 3000);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] CSSLCFG sslversion fallito\r\n");
        return err;
    }
    Orion_Delay_ms(200);

    /* Configura modalità autenticazione (no verifica certificato) */
    Debug_Printf("  Configurazione authmode...\r\n");
    err = send_at_command(handle, AT_CMD_SSL_AUTHMODE, 3000);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] CSSLCFG authmode fallito\r\n");
        return err;
    }
    Orion_Delay_ms(200);

    /* Abilita SNI (Server Name Indication) */
    Debug_Printf("  Abilitazione SNI...\r\n");
    err = send_at_command(handle, AT_CMD_SSL_ENABLESNI, 3000);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] CSSLCFG enableSNI fallito\r\n");
        return err;
    }
    Orion_Delay_ms(500);

    /* Avvia servizio HTTP */
    Debug_Printf("  Avvio servizio HTTP...\r\n");
    err = send_at_command(handle, AT_CMD_HTTP_START, 10000);
    if (err != MODEM_OK) {
        Debug_Printf("[WARNING] CCHSTART fallito, potrebbe essere già avviato\r\n");
        /* Non restituire errore, potrebbe essere già attivo */
    }
    Orion_Delay_ms(1000);

    /* Associa profilo SSL al canale HTTP 0 */
    Debug_Printf("  Associazione SSL al canale HTTP...\r\n");
    err = send_at_command(handle, AT_CMD_HTTP_SSLCFG, 5000);
    if (err != MODEM_OK) {
        Debug_Printf("[WARNING] CCHSSLCFG fallito\r\n");
        /* Non restituire errore */
    }
    Orion_Delay_ms(500);

    Debug_Printf("[OK] HTTPS/SSL inizializzato\r\n");
    return MODEM_OK;
}

/**
 * @brief  Parsing URL per estrarre host, porta e path
 */
static modem_error_t Parse_URL(const char *url, char *host, size_t host_size,
                               uint16_t *port, char *path, size_t path_size)
{
    const char *p = url;
    const char *host_start, *host_end;
    const char *port_start = NULL;
    const char *path_start;

    /* Salta schema (http:// o https://) */
    if (strncmp(p, "https://", 8) == 0) {
        p += 8;
        *port = 443;
    } else if (strncmp(p, "http://", 7) == 0) {
        p += 7;
        *port = 80;
    } else {
        *port = 443;
    }

    host_start = p;

    /* Cerca fine hostname */
    host_end = strpbrk(p, ":/?");
    if (!host_end) {
        host_end = p + strlen(p);
    }

    /* Copia hostname */
    size_t host_len = host_end - host_start;
    if (host_len >= host_size) {
        return MODEM_ERROR;
    }
    strncpy(host, host_start, host_len);
    host[host_len] = '\0';

    p = host_end;

    /* Controlla porta specificata */
    if (*p == ':') {
        port_start = ++p;
        while (*p >= '0' && *p <= '9') p++;
        *port = atoi(port_start);
    }

    /* Cerca path */
    path_start = strchr(p, '/');
    if (path_start) {
        strncpy(path, path_start, path_size - 1);
        path[path_size - 1] = '\0';
    } else {
        strncpy(path, "/", path_size - 1);
    }

    return MODEM_OK;
}

/**
 * @brief  Invia HTTP POST tramite SSL/TLS
 */
modem_error_t Modem_HTTPPostViaSSL(modem_handle_t *handle,
                                   const char *url,
                                   const char *json_data,
                                   uint16_t *response_code)
{
    char host[128] = {0};
    uint16_t port = 443;
    char path[128] = {0};
    char cmd[256];
    char http_request[1024];
    int json_len, request_len;
    modem_error_t err;

    if (!handle || !handle->uart || !url || !json_data) {
        return MODEM_ERROR;
    }

    Debug_Printf("\n[MODEM] HTTP POST via SSL\r\n");

    /* 1. Parse URL */
    err = Parse_URL(url, host, sizeof(host), &port, path, sizeof(path));
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] Parsing URL fallito\r\n");
        return err;
    }

    Debug_Printf("  Host: %s\r\n", host);
    Debug_Printf("  Port: %u\r\n", port);
    Debug_Printf("  Path: %s\r\n", path);

    /* 2. Calcola lunghezza JSON */
    json_len = strlen(json_data);
    Debug_Printf("  JSON length: %d bytes\r\n", json_len);

    /* 3. Costruisci richiesta HTTP completa */
    request_len = snprintf(http_request, sizeof(http_request),
        "POST %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        path, host, json_len, json_data);

    Debug_Printf("  HTTP request length: %d bytes\r\n", request_len);

    /* 4. Apri connessione HTTPS */
    Debug_Printf("  Apertura connessione SSL...\r\n");
    snprintf(cmd, sizeof(cmd), AT_CMD_HTTP_OPEN, host, port);

    err = send_at_command(handle, cmd, 25000);
    if (err != MODEM_OK) {
        Debug_Printf("[ERROR] CCHOPEN fallito\r\n");
        return err;
    }

    /* 5. Attendi stabilizzazione connessione SSL */
    Orion_Delay_ms(3000);

    /* 6. Invia comando CCHSEND */
    Debug_Printf("  Invio comando CCHSEND...\r\n");
    snprintf(cmd, sizeof(cmd), AT_CMD_HTTP_SEND, request_len);

    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK) {
        Debug_Printf("[ERROR] Invio CCHSEND fallito\r\n");
        send_at_command(handle, AT_CMD_HTTP_CLOSE, 5000);
        return MODEM_ERROR_TIMEOUT;
    }
    if (Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        Debug_Printf("[ERROR] Invio CRLF fallito\r\n");
        send_at_command(handle, AT_CMD_HTTP_CLOSE, 5000);
        return MODEM_ERROR_TIMEOUT;
    }

    /* 7. Attendi prompt '>' */
    Orion_Delay_ms(1500);

    /* 8. Invia richiesta HTTP completa */
    Debug_Printf("  Invio dati HTTP POST...\r\n");
    if (Orion_UART_Send(handle->uart, (const uint8_t*)http_request, request_len) != HAL_OK) {
        Debug_Printf("[ERROR] Invio dati HTTP fallito\r\n");
        send_at_command(handle, AT_CMD_HTTP_CLOSE, 5000);
        return MODEM_ERROR_TIMEOUT;
    }

    /* 9. Attendi risposta server */
    Debug_Printf("  Attesa risposta server...\r\n");
    Orion_Delay_ms(5000);

    /* 10. Leggi risposta */
    Debug_Printf("  Lettura risposta...\r\n");
    char response[512] = {0};

    err = send_at_command(handle, AT_CMD_HTTP_RECV, 5000);
    if (err == MODEM_OK) {
        strncpy(response, handle->resp_buffer, sizeof(response) - 1);
    }

    /* 11. Estrai codice risposta HTTP */
    if (response_code) {
        *response_code = 0;
        char *http_pos = strstr(response, "HTTP/1.");
        if (http_pos) {
            http_pos = strchr(http_pos, ' ');
            if (http_pos) {
                *response_code = atoi(http_pos + 1);
                Debug_Printf("  Response code: %u\r\n", *response_code);
            }
        }
    }

    Orion_Delay_ms(1000);

    /* 12. Chiudi connessione */
    Debug_Printf("  Chiusura connessione...\r\n");
    send_at_command(handle, AT_CMD_HTTP_CLOSE, 5000);
    Orion_Delay_ms(500);

    Debug_Printf("[OK] HTTP POST completato\r\n");
    return MODEM_OK;
}



/**
 * @brief Invia SMS
 */
modem_error_t Modem_SendSMS(modem_handle_t *handle, const char *phone_number,
                            const char *message)
{
    if (!handle || !phone_number || !message) {
        return MODEM_ERROR;
    }

    if (handle->state < MODEM_STATE_REGISTERED) {
        return MODEM_ERROR_NETWORK;
    }

    char cmd[64];
    snprintf(cmd, sizeof(cmd), AT_CMD_SMS_SEND, phone_number);

    /* Invia comando */
    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK ||
        Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* Attende prompt '>' */
    if (!wait_for_response(handle, AT_RESP_PROMPT, 5000)) {
        return MODEM_ERROR;
    }

    /* Invia messaggio */
    if (Orion_UART_SendString(handle->uart, message) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* Invia CTRL+Z per terminare */
    uint8_t ctrl_z = 0x1A;
    if (Orion_UART_Send(handle->uart, &ctrl_z, 1) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* Attende conferma invio */
    if (!wait_for_response(handle, "+CMGS:", 30000)) {
        return MODEM_ERROR;
    }

    handle->sms_sent++;
    return MODEM_OK;
}

/**
 * @brief Legge SMS
 */
modem_error_t Modem_ReadSMS(modem_handle_t *handle, uint16_t index, modem_sms_t *sms)
{
    if (!handle || !sms || index == 0) {
        return MODEM_ERROR;
    }

    char cmd[32];
    snprintf(cmd, sizeof(cmd), AT_CMD_SMS_READ, index);

    if (send_at_command(handle, cmd, 5000) != MODEM_OK) {
        return MODEM_ERROR;
    }

    /* Parse SMS (formato semplificato) */
    char *pos = strstr(handle->resp_buffer, "+CMGR:");
    if (pos) {
        /* Estrai numero mittente */
        char *num_start = strchr(pos, '"');
        if (num_start) {
            num_start = strchr(num_start + 1, '"');
            if (num_start) {
                num_start++;
                char *num_end = strchr(num_start, '"');
                if (num_end) {
                    int len = num_end - num_start;
                    if (len < MODEM_PHONE_MAX_LEN) {
                        memcpy(sms->sender, num_start, len);
                        sms->sender[len] = '\0';
                    }
                }
            }
        }

        /* Estrai messaggio (nella riga successiva) */
        char *msg_start = strchr(pos, '\n');
        if (msg_start) {
            msg_start++;
            char *msg_end = strstr(msg_start, AT_RESP_OK);
            if (msg_end) {
                int len = msg_end - msg_start;
                if (len > 0 && len < MODEM_SMS_MAX_LEN) {
                    memcpy(sms->message, msg_start, len);
                    sms->message[len] = '\0';
                    /* Rimuovi trailing \r\n */
                    char *trim = sms->message + len - 1;
                    while (trim > sms->message && (*trim == '\r' || *trim == '\n')) {
                        *trim-- = '\0';
                    }
                }
            }
        }

        return MODEM_OK;
    }

    return MODEM_ERROR;
}

/**
 * @brief Elimina tutti gli SMS
 */
modem_error_t Modem_DeleteAllSMS(modem_handle_t *handle)
{
    if (!handle) {
        return MODEM_ERROR;
    }

    return send_at_command(handle, AT_CMD_SMS_DELETE_ALL, 5000);
}

/**
 * @brief Invia comando AT generico
 */
modem_error_t Modem_SendATCommand(modem_handle_t *handle, const char *cmd,
                                  char *response, size_t response_size,
                                  uint32_t timeout_ms)
{
    if (!handle || !cmd) {
        return MODEM_ERROR;
    }

    modem_error_t err = send_at_command(handle, cmd, timeout_ms);

    if (err == MODEM_OK && response && response_size > 0) {
        strncpy(response, handle->resp_buffer, response_size - 1);
        response[response_size - 1] = '\0';
    }

    return err;
}

/**
 * @brief Ottiene IMEI
 */
modem_error_t Modem_GetIMEI(modem_handle_t *handle, char *imei)
{
    if (!handle || !imei) {
        return MODEM_ERROR;
    }

    strcpy(imei, handle->imei);
    return MODEM_OK;
}

/**
 * @brief Ottiene livello segnale
 */
modem_error_t Modem_GetSignalStrength(modem_handle_t *handle, int8_t *rssi)
{
    if (!handle || !rssi) {
        return MODEM_ERROR;
    }

    if (send_at_command(handle, AT_CMD_SIGNAL, 2000) == MODEM_OK) {
        *rssi = parse_signal_strength(handle->resp_buffer);
        return MODEM_OK;
    }

    return MODEM_ERROR;
}

/* ========================================================================== */
/*                   Funzioni HTTPS raw per OTA download                      */
/*        Usa TCP/IP con SSL (CIPOPEN + SSL) per download firmware           */
/* ========================================================================== */

#define OTA_LINK_NUM  1  /**< Link number dedicato per OTA (0 usato per HTTP POST) */

/**
 * @brief Apre connessione HTTPS (TCP con SSL)
 */
modem_error_t Modem_HTTPS_Open(modem_handle_t *handle,
                               const char *hostname,
                               uint16_t port,
                               uint32_t timeout_ms)
{
    if (!handle || !handle->uart || !hostname) {
        return MODEM_ERROR;
    }

    modem_error_t err;
    char cmd[MODEM_CMD_BUFFER_SIZE];

    /* 1. Verifica/Apri servizio network */
    err = send_at_command(handle, "AT+NETOPEN?", 5000);
    if (err != MODEM_OK) {
        return MODEM_ERROR_NETWORK;
    }

    /* Se network chiuso, aprilo */
    if (strstr(handle->resp_buffer, "+NETOPEN: 0")) {
        err = send_at_command(handle, "AT+NETOPEN", 120000);
        if (err != MODEM_OK) {
            return MODEM_ERROR_NETWORK;
        }

        if (!wait_for_response(handle, "+NETOPEN: 0", 5000)) {
            return MODEM_ERROR_NETWORK;
        }
    }

    /* 2. Configura SSL context 1 per OTA */
    /* TLS 1.2 */
    snprintf(cmd, sizeof(cmd), "AT+CSSLCFG=\"sslversion\",1,4");
    err = send_at_command(handle, cmd, 5000);
    if (err != MODEM_OK) {
        return err;
    }

    /* Disabilita verifica certificato (per semplicità) */
    snprintf(cmd, sizeof(cmd), "AT+CSSLCFG=\"authmode\",1,0");
    err = send_at_command(handle, cmd, 5000);
    if (err != MODEM_OK) {
        return err;
    }

    /* Enable SNI (Server Name Indication) */
    snprintf(cmd, sizeof(cmd), "AT+CSSLCFG=\"enableSNI\",1,1");
    err = send_at_command(handle, cmd, 5000);
    if (err != MODEM_OK) {
        return err;
    }

    /* 3. Apri connessione TCP con SSL */
    /* Formato: AT+CIPOPEN=link,"TCP",host,port,ssl_ctx_id */
    snprintf(cmd, sizeof(cmd), "AT+CIPOPEN=%d,\"TCP\",\"%s\",%d,1",
             OTA_LINK_NUM, hostname, port);

    err = send_at_command(handle, cmd, timeout_ms);
    if (err != MODEM_OK) {
        return err;
    }

    /* Attende +CIPOPEN: link,0 (0=success) */
    char expected[32];
    snprintf(expected, sizeof(expected), "+CIPOPEN: %d,0", OTA_LINK_NUM);
    if (!wait_for_response(handle, expected, timeout_ms)) {
        return MODEM_ERROR;
    }

    /* 4. Imposta modalità ricezione manuale */
    err = send_at_command(handle, "AT+CIPRXGET=1", 2000);
    if (err != MODEM_OK) {
        return err;
    }

    return MODEM_OK;
}

/**
 * @brief Invia dati raw su connessione HTTPS
 */
modem_error_t Modem_HTTPS_Send(modem_handle_t *handle,
                               const uint8_t *data,
                               uint16_t length,
                               uint32_t timeout_ms)
{
    if (!handle || !handle->uart || !data || length == 0) {
        return MODEM_ERROR;
    }

    char cmd[MODEM_CMD_BUFFER_SIZE];

    /* Prepara comando CIPSEND */
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d,%d", OTA_LINK_NUM, length);

    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK ||
        Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* Attende prompt '>' */
    if (!wait_for_response(handle, ">", 5000)) {
        return MODEM_ERROR_TIMEOUT;
    }

    /* Invia dati raw (senza terminatori) */
    if (Orion_UART_Send(handle->uart, (uint8_t*)data, length) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* Attende conferma: +CIPSEND: link,req_len,cnf_len */
    uint32_t start = Orion_GetTick();
    memset(handle->resp_buffer, 0, MODEM_RESP_BUFFER_SIZE);
    uint16_t idx = 0;

    while ((Orion_GetTick() - start) < timeout_ms) {
        uint8_t byte;
        if (Orion_UART_Receive(handle->uart, &byte, 1, 10) == HAL_OK) {
            if (idx < MODEM_RESP_BUFFER_SIZE - 1) {
                handle->resp_buffer[idx++] = byte;
                handle->resp_buffer[idx] = '\0';

                if (strstr(handle->resp_buffer, "+CIPSEND:")) {
                    int link, req_len, cnf_len;
                    if (sscanf(handle->resp_buffer, "+CIPSEND: %d,%d,%d",
                              &link, &req_len, &cnf_len) == 3) {
                        if (cnf_len == length) {
                            handle->bytes_sent += length;
                            return MODEM_OK;
                        }
                    }
                }

                if (strstr(handle->resp_buffer, AT_RESP_ERROR)) {
                    return MODEM_ERROR;
                }
            }
        }
    }

    return MODEM_ERROR_TIMEOUT;
}

/**
 * @brief Riceve dati raw da connessione HTTPS
 */
modem_error_t Modem_HTTPS_Receive(modem_handle_t *handle,
                                  uint8_t *buffer,
                                  uint16_t max_length,
                                  uint16_t *received_length,
                                  uint32_t timeout_ms)
{
    if (!handle || !handle->uart || !buffer || !received_length) {
        return MODEM_ERROR;
    }

    *received_length = 0;
    char cmd[MODEM_CMD_BUFFER_SIZE];

    /* 1. Controlla se ci sono dati disponibili */
    /* AT+CIPRXGET=4,link ritorna rest_len (byte disponibili) */
    uint32_t start = Orion_GetTick();
    int rest_len = 0;

    while ((Orion_GetTick() - start) < timeout_ms) {
        snprintf(cmd, sizeof(cmd), "AT+CIPRXGET=4,%d", OTA_LINK_NUM);
        modem_error_t err = send_at_command(handle, cmd, 5000);

        if (err == MODEM_OK) {
            /* Parse +CIPRXGET: 4,link,rest_len */
            char *rxget = strstr(handle->resp_buffer, "+CIPRXGET: 4");
            if (rxget) {
                int link;
                if (sscanf(rxget, "+CIPRXGET: 4,%d,%d", &link, &rest_len) == 2) {
                    if (rest_len > 0) {
                        break;  /* Dati disponibili */
                    }
                }
            }
        }

        /* Piccolo delay prima di riprovare */
        Orion_Delay_ms(100);
    }

    /* Se nessun dato disponibile dopo timeout */
    if (rest_len == 0) {
        *received_length = 0;
        return MODEM_ERROR_TIMEOUT;
    }

    /* 2. Leggi dati (max 512 byte per volta) */
    uint16_t to_read = (rest_len > max_length) ? max_length : rest_len;
    if (to_read > 512) {
        to_read = 512;  /* Limite modem */
    }

    snprintf(cmd, sizeof(cmd), "AT+CIPRXGET=2,%d,%d", OTA_LINK_NUM, to_read);

    Orion_UART_Clear(handle->uart);
    if (Orion_UART_SendString(handle->uart, cmd) != HAL_OK ||
        Orion_UART_SendString(handle->uart, AT_TERMINATOR) != HAL_OK) {
        return MODEM_ERROR;
    }

    /* 3. Parse risposta: +CIPRXGET: 2,link,read_len,rest_len */
    start = Orion_GetTick();
    memset(handle->resp_buffer, 0, MODEM_RESP_BUFFER_SIZE);
    uint16_t idx = 0;
    bool header_found = false;
    uint16_t data_len = 0;

    while ((Orion_GetTick() - start) < 10000) {
        uint8_t byte;
        if (Orion_UART_Receive(handle->uart, &byte, 1, 10) == HAL_OK) {

            if (!header_found) {
                /* Cerca header +CIPRXGET: 2 */
                if (idx < MODEM_RESP_BUFFER_SIZE - 1) {
                    handle->resp_buffer[idx++] = byte;
                    handle->resp_buffer[idx] = '\0';

                    char *rxget = strstr(handle->resp_buffer, "+CIPRXGET: 2");
                    if (rxget) {
                        int link, read_len, remaining;
                        if (sscanf(rxget, "+CIPRXGET: 2,%d,%d,%d",
                                  &link, &read_len, &remaining) == 3) {
                            data_len = read_len;
                            header_found = true;
                            idx = 0;

                            /* Se 0 byte → connessione chiusa */
                            if (data_len == 0) {
                                *received_length = 0;
                                return MODEM_ERROR;
                            }
                        }
                    }
                }
            } else {
                /* Ricevi dati raw */
                if (idx < data_len && idx < max_length) {
                    buffer[idx++] = byte;
                }

                /* Tutti i dati ricevuti */
                if (idx >= data_len) {
                    *received_length = data_len;
                    handle->bytes_received += data_len;

                    /* Attende OK finale */
                    wait_for_response(handle, AT_RESP_OK, 2000);

                    return MODEM_OK;
                }
            }
        }
    }

    return MODEM_ERROR_TIMEOUT;
}

/**
 * @brief Chiude connessione HTTPS
 */
modem_error_t Modem_HTTPS_Close(modem_handle_t *handle, uint32_t timeout_ms)
{
    if (!handle || !handle->uart) {
        return MODEM_ERROR;
    }

    char cmd[MODEM_CMD_BUFFER_SIZE];

    /* Chiudi socket TCP/SSL */
    snprintf(cmd, sizeof(cmd), "AT+CIPCLOSE=%d", OTA_LINK_NUM);
    send_at_command(handle, cmd, timeout_ms);

    /* Piccolo delay per stabilizzazione */
    Orion_Delay_ms(500);

    return MODEM_OK;
}

/* End of file ---------------------------------------------------------------*/
