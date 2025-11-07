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

/* End of file ---------------------------------------------------------------*/
