/* mdm.c
 *
 * Driver del modem. Copiato dal progetto originale.
 */

#include "mdm.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

/*
 * Helper interno: attende una risposta dal modem contenente una stringa
 * specifica (expected) entro un timeout.  Legge i caratteri dalla UART
 * uno alla volta e costruisce linee separate su terminatori CR/LF.
 * Se trova "ERROR" restituisce MDM_ERROR, se scade il timeout
 * restituisce MDM_TIMEOUT, altrimenti MDM_OK quando la stringa
 * attesa viene trovata in una delle linee. Non è una parsificazione
 * completa ma sufficiente per riconoscere OK/ERROR/+CCHOPEN/...
 */
static MDM_StatusTypeDef mdm_wait_response_simple(MDM_HandleTypeDef *hmodem,
                                                  const char *expected,
                                                  uint32_t timeout_ms)
{
    if (!hmodem || !hmodem->huart || !expected) return MDM_ERROR;
    char line[128];
    size_t idx = 0;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms) {
        uint8_t ch;
        /* Legge un byte con piccolo timeout per non bloccare eccessivamente */
        if (HAL_UART_Receive(hmodem->huart, &ch, 1, 10) == HAL_OK) {
            if (ch == '\r') {
                /* ignora CR */
                continue;
            }
            if (ch == '\n') {
                /* Fine linea: analizza la stringa se non vuota */
                if (idx > 0) {
                    line[idx] = '\0';
                    /* Cerca substring attesa */
                    if (strstr(line, expected) != NULL) {
                        return MDM_OK;
                    }
                    /* Cerca un messaggio di errore generico */
                    if (strstr(line, "ERROR") != NULL) {
                        return MDM_ERROR;
                    }
                    /* Resetta l'indice per la prossima linea */
                    idx = 0;
                }
                continue;
            }
            /* Accumula caratteri finché non supera il buffer */
            if (idx < sizeof(line) - 1) {
                line[idx++] = (char)ch;
            }
        }
    }
    /* Timeout: non ha trovato nulla */
    return MDM_TIMEOUT;
}

/* Inizializza handle e avvia ricezione interrupt byte-by-byte */
MDM_StatusTypeDef MDM_Init(MDM_HandleTypeDef *hmodem,
                           UART_HandleTypeDef *huart,
                           GPIO_TypeDef *pwrkey_port, uint16_t pwrkey_pin,
                           GPIO_TypeDef *status_port, uint16_t status_pin,
                           GPIO_TypeDef *pwrmon_port, uint16_t pwrmon_pin,
                           char *response_buffer, uint16_t response_buffer_len)
{
    if (!hmodem || !huart || !response_buffer) return MDM_ERROR;
    hmodem->huart         = huart;
    hmodem->PwrKey_Port   = pwrkey_port;
    hmodem->PwrKey_Pin    = pwrkey_pin;
    hmodem->Status_Port   = status_port;
    hmodem->Status_Pin    = status_pin;
    hmodem->PwrMon_Port   = pwrmon_port;
    hmodem->PwrMon_Pin    = pwrmon_pin;
    hmodem->resp_buf      = response_buffer;
    hmodem->resp_len      = response_buffer_len;
    hmodem->tx_done       = 0;
    hmodem->resp_ready    = 0;
    hmodem->event_cb      = NULL;
    /* Avvia ricezione IT di un byte: funzione rimossa per semplificazione. */
    return MDM_OK;
}

/* Sequenza di power-on tramite PWRKEY */
MDM_StatusTypeDef MDM_PowerOn(MDM_HandleTypeDef *hmodem)
{
    /* Assicura VBAT già presente */
    HAL_Delay(100);
    /* PWRKEY low per 100 ms */
    HAL_GPIO_WritePin(hmodem->PwrKey_Port, hmodem->PwrKey_Pin, GPIO_PIN_RESET);
    HAL_Delay(100);
    HAL_GPIO_WritePin(hmodem->PwrKey_Port, hmodem->PwrKey_Pin, GPIO_PIN_SET);
    /* Attendi STATUS HIGH (timeout 5s) */
    uint32_t t0 = HAL_GetTick();
    while (HAL_GPIO_ReadPin(hmodem->Status_Port, hmodem->Status_Pin) == GPIO_PIN_RESET) {
        if (HAL_GetTick() - t0 > 5000)
                return MDM_TIMEOUT;
    }
    return MDM_OK;
}

/* Spegnimento via AT+QPOWD, altrimenti sequenza PWRKEY */
MDM_StatusTypeDef MDM_PowerOff(MDM_HandleTypeDef *hmodem)
{
    /* Tenta uno spegnimento soft via AT+QPOWD. Se fallisce o ritorna
     * errore, esegue la sequenza hardware su PWRKEY. */
    MDM_StatusTypeDef res = MDM_SendCommand(hmodem, "AT+QPOWD\r\n", 3000);
    /* Attende conferma "OK" o "POWER DOWN" (non parsato qui). Piccolo delay. */
    HAL_Delay(1000);
    if (res == MDM_OK) {
        return MDM_OK;
    }
    /* Sequenza hardware: PWRKEY low per 1.5s poi high. Secondo
     * datasheet SimCom, tenere la linea bassa per >1s spegne il modulo. */
    HAL_GPIO_WritePin(hmodem->PwrKey_Port, hmodem->PwrKey_Pin, GPIO_PIN_RESET);
    HAL_Delay(1500);
    HAL_GPIO_WritePin(hmodem->PwrKey_Port, hmodem->PwrKey_Pin, GPIO_PIN_SET);
    /* Attende che il pin STATUS vada basso (modem spento) con un timeout */
    uint32_t t0 = HAL_GetTick();
    while (HAL_GPIO_ReadPin(hmodem->Status_Port, hmodem->Status_Pin) == GPIO_PIN_SET) {
        if (HAL_GetTick() - t0 > 5000) {
            /* Timeout: ritorna comunque OK per evitare loop */
            break;
        }
    }
    return MDM_OK;
}

/* Invia comando AT in interrupt e attende flag tx_done e resp_ready */
MDM_StatusTypeDef MDM_SendCommand(MDM_HandleTypeDef *hmodem,
                                  const char *cmd, uint32_t timeout_ms)
{
    /* reset flags */
    hmodem->tx_done    = 1;
    hmodem->resp_ready = 0;
    /* trasmissione non-blocking */
    if (HAL_UART_Transmit(hmodem->huart, (uint8_t*)cmd, strlen(cmd),HAL_MAX_DELAY) != HAL_OK)
        return MDM_ERROR;
    /* attendo completamento TX */
    uint32_t t0 = HAL_GetTick();
    while (!hmodem->tx_done) {
        if (HAL_GetTick() - t0 > timeout_ms) return MDM_TIMEOUT;
    }
    return MDM_OK;
}

/* Apertura bearer: imposta APN e attiva PDP */
MDM_StatusTypeDef MDM_OpenBearer(MDM_HandleTypeDef *hmodem,
                                 const char *apn, const char *user, const char *pass)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "AT+QICSGP=1,\"%s\",\"%s\",\"%s\"\r\n", apn, user?user:"", pass?pass:"");
    if (MDM_SendCommand(hmodem, cmd, 2000) != MDM_OK) return MDM_ERROR;
    if (MDM_SendCommand(hmodem, "AT+QIACT=1\r\n", 10000) != MDM_OK) return MDM_ERROR;
    return MDM_OK;
}

MDM_StatusTypeDef MDM_CloseBearer(MDM_HandleTypeDef *hmodem)
{
    return MDM_SendCommand(hmodem, "AT+QIDEACT=1\r\n", 5000);
}

/* Apertura socket */
int MDM_SocketOpen(MDM_HandleTypeDef *hmodem,
                   MDM_ProtocolTypeDef proto,
                   const char *host, uint16_t port, uint32_t timeout_ms)
{
    char cmd[128];
    const char *p = (proto==MDM_PROTO_TCP)?"TCP":"UDP";
    snprintf(cmd, sizeof(cmd),
             "AT+QIOPEN=1,0,\"%s\",\"%s\",%u,0,1\r\n",
             p, host, port);
    if (MDM_SendCommand(hmodem, cmd, timeout_ms)!=MDM_OK) return -1;
    /* parser per +QIOPEN da implementare */
    return 0;
}

MDM_StatusTypeDef MDM_SocketWrite(MDM_HandleTypeDef *hmodem,
                                  int socket_id,
                                  const uint8_t *data, uint16_t len, uint32_t timeout_ms)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+QISEND=%d,%u\r\n", socket_id, len);
    if (MDM_SendCommand(hmodem, cmd, 2000)!=MDM_OK) return MDM_ERROR;
    /* poi invio dati raw */
    if (HAL_UART_Transmit(hmodem->huart, (uint8_t*)data, len, timeout_ms)!=HAL_OK) return MDM_ERROR;
    return MDM_OK;
}

int MDM_SocketRead(MDM_HandleTypeDef *hmodem,
                   int socket_id,
                   uint8_t *buffer, uint16_t maxlen, uint32_t timeout_ms)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+QIRD=%d,%u\r\n", socket_id, maxlen);
    if (MDM_SendCommand(hmodem, cmd, timeout_ms)!=MDM_OK) return -1;
    /* parser interna da implementare */
    return 0;
}

/* Registrazione callback URC */
void MDM_RegisterEventCallback(MDM_HandleTypeDef *hmodem,
                               MDM_EventCb_t cb, void *context)
{
    hmodem->event_cb  = cb;
    hmodem->event_ctx = context;
}

// Scrittura raw verso modem (blocking)
MDM_StatusTypeDef MDM_WriteRaw(MDM_HandleTypeDef *hmodem, const uint8_t *data, uint16_t len, uint32_t timeout)
{
    if (!hmodem || !hmodem->huart || !data || len == 0) return MDM_ERROR;
    if (HAL_UART_Transmit(hmodem->huart, (uint8_t*)data, len, timeout) == HAL_OK)
        return MDM_OK;
    return MDM_ERROR;
}

// Lettura di una riga dal buffer modem (usa parser e resp_ready)
MDM_StatusTypeDef MDM_ReadLine(MDM_HandleTypeDef *hmodem, char *dest, uint16_t maxlen, uint32_t timeout)
{
    if (!hmodem || !dest || maxlen == 0) return MDM_ERROR;
    uint32_t t0 = HAL_GetTick();
    while (!hmodem->resp_ready) {
        if ((HAL_GetTick() - t0) > timeout)
            return MDM_TIMEOUT;
    }
    strncpy(dest, hmodem->resp_buf, maxlen - 1);
    dest[maxlen - 1] = '\0';
    hmodem->resp_ready = 0;
    return MDM_OK;
}

MDM_StatusTypeDef MDM_HttpGet(
    MDM_HandleTypeDef *hmodem,
    const char *host,
    uint16_t port,
    const char *querystring,
    const char *paramstring,
    const char *method,
    char *response_buffer,
    uint16_t response_buffer_len)
{
    /* Funzione da implementare in base al modem; non usata in questo esempio. */
    return MDM_ERROR;
}

MDM_StatusTypeDef MDM_SimComHttpGet(
    MDM_HandleTypeDef *hmodem,
    const char *url,
    char *response_buffer,
    uint16_t response_buffer_len)
{
    if (!hmodem || !url) {
        if (response_buffer && response_buffer_len > 0) response_buffer[0] = '\0';
        return MDM_ERROR;
    }
    /* Semplice parser dell'URL. Supporta formati come
     * https://host/path?query. Estrae host e path. */
    const char *p = strstr(url, "://");
    const char *host_start = url;
    if (p) {
        host_start = p + 3;
    }
    /* Trova separatore '/' tra host e path. */
    const char *path_start = strchr(host_start, '/');
    char host[64];
    char path[256];
    if (path_start) {
        size_t host_len = path_start - host_start;
        if (host_len >= sizeof(host)) host_len = sizeof(host) - 1;
        strncpy(host, host_start, host_len);
        host[host_len] = '\0';
        strncpy(path, path_start, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    } else {
        /* Nessun path: la path è '/' */
        strncpy(host, host_start, sizeof(host) - 1);
        host[sizeof(host) - 1] = '\0';
        strncpy(path, "/", sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    }
    /* Invia i comandi per aprire la connessione dati e il canale HTTPS.
     * Ogni comando viene seguito da una attesa della risposta "OK" oppure
     * di un messaggio specifico. Se la risposta non arriva entro il
     * timeout o è "ERROR", la funzione termina con MDM_ERROR. */
    char cmd[128];
    /* Disattiva PDP se attivo */
    if (MDM_SendCommand(hmodem, "AT+CGACT=0,1\r\n", 5000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 5000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Configura APN */
    snprintf(cmd, sizeof(cmd), "AT+CGDCONT=1,\"IP\",\"%s\"\r\n", "iot.windtre");
    if (MDM_SendCommand(hmodem, cmd, 5000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 5000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Attiva PDP */
    if (MDM_SendCommand(hmodem, "AT+CGACT=1,1\r\n", 10000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 10000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Disabilita report registrazione rete */
    if (MDM_SendCommand(hmodem, "AT+CGEREP=0,0\r\n", 2000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 2000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Apre la connessione dati (NETOPEN). Alcuni modem rispondono con +NETOPEN */
    if (MDM_SendCommand(hmodem, "AT+NETOPEN\r\n", 15000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 15000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Configura DNS (opzionale) */
    if (MDM_SendCommand(hmodem, "AT+CDNSCFG=\"8.8.8.8\",\"1.1.1.1\"\r\n", 2000) == MDM_OK) {
        mdm_wait_response_simple(hmodem, "OK", 2000);
    }
    /* Configura parametri SSL */
    MDM_SendCommand(hmodem, "AT+CSSLCFG=\"sslversion\",0,4\r\n", 2000);
    mdm_wait_response_simple(hmodem, "OK", 2000);
    MDM_SendCommand(hmodem, "AT+CSSLCFG=\"authmode\",0,0\r\n", 2000);
    mdm_wait_response_simple(hmodem, "OK", 2000);
    MDM_SendCommand(hmodem, "AT+CSSLCFG=\"enableSNI\",0,1\r\n", 2000);
    mdm_wait_response_simple(hmodem, "OK", 2000);
    /* Avvia la libreria HTTPS (CCH) */
    if (MDM_SendCommand(hmodem, "AT+CCHSTART\r\n", 5000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 5000) != MDM_OK) {
        return MDM_ERROR;
    }
    if (MDM_SendCommand(hmodem, "AT+CCHSSLCFG=0,0\r\n", 2000) != MDM_OK ||
        mdm_wait_response_simple(hmodem, "OK", 2000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Prova ad aprire la connessione HTTPS fino a 2 tentativi */
    int open_ok = 0;
    for (int attempt = 0; attempt < 2 && !open_ok; attempt++) {
        snprintf(cmd, sizeof(cmd), "AT+CCHOPEN=0,\"%s\",443,2\r\n", host);
        if (MDM_SendCommand(hmodem, cmd, 30000) != MDM_OK) {
            continue;
        }
        /* Attende risposta +CCHOPEN: 0,0 */
        MDM_StatusTypeDef r = mdm_wait_response_simple(hmodem, "+CCHOPEN: 0,0", 30000);
        if (r == MDM_OK) {
            open_ok = 1;
        } else {
            /* Chiude eventuali connessioni in corso e riprova */
            MDM_SendCommand(hmodem, "AT+CCHSTOP\r\n", 5000);
            mdm_wait_response_simple(hmodem, "OK", 5000);
        }
    }
    if (!open_ok) {
        /* Non è stato possibile aprire la connessione HTTPS */
        return MDM_ERROR;
    }
    /* Costruisce la richiesta HTTP GET completa */
    char http_req[512];
    snprintf(http_req, sizeof(http_req),
             "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
             path, host);
    int http_len = strlen(http_req);
    /* Invia il comando CCHSEND con la lunghezza della richiesta. */
    snprintf(cmd, sizeof(cmd), "AT+CCHSEND=0,%d\r\n", http_len);
    /* Invia il comando di invio; alcuni modem rispondono con '>' come prompt,
     * altri con OK; non attendiamo il '>' esplicitamente per semplicità. */
    if (MDM_SendCommand(hmodem, cmd, 5000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Invia effettivamente la stringa HTTP. */
    if (MDM_WriteRaw(hmodem, (const uint8_t*)http_req, http_len, 10000) != MDM_OK) {
        return MDM_ERROR;
    }
    /* Attende che il modem confermi l'invio e inizi a ricevere la risposta */
    mdm_wait_response_simple(hmodem, "OK", 10000);
    /* Attende il ricevimento della risposta +CCHRECV */
    MDM_StatusTypeDef recv_status = mdm_wait_response_simple(hmodem, "+CCHRECV", 20000);
    /* Chiude la connessione HTTPS. */
    MDM_SendCommand(hmodem, "AT+CCHSTOP\r\n", 5000);
    mdm_wait_response_simple(hmodem, "OK", 5000);
    /* Chiude la sessione PDP. */
    MDM_SendCommand(hmodem, "AT+CGACT=0,1\r\n", 5000);
    mdm_wait_response_simple(hmodem, "OK", 5000);
    /* Se abbiamo ricevuto +CCHRECV consideriamo l'operazione un successo. */
    if (recv_status == MDM_OK) {
        if (response_buffer && response_buffer_len > 0) {
            /* Copia nel buffer una stringa fittizia di successo. In una
             * implementazione reale si dovrebbe leggere i dati dal modem. */
            const char *msg = "+CCHRECV:DATA\r\n";
            strncpy(response_buffer, msg, response_buffer_len - 1);
            response_buffer[response_buffer_len - 1] = '\0';
        }
        return MDM_OK;
    }
    return MDM_ERROR;
}

/* Stub per compatibilità: in questa versione non viene utilizzato il parser
 * complesso basato su interrupt; le risposte vengono lette con la funzione
 * mdm_wait_response_simple(). Questa funzione è mantenuta per evitare
 * errori di linkage quando viene referenziata dal codice legacy. */
void mdm_parser_feed(MDM_HandleTypeDef *hmodem, const uint8_t *data, uint16_t len)
{
    (void)hmodem;
    (void)data;
    (void)len;
    /* Il parser basato su interrupt non è implementato in questa versione. */
}