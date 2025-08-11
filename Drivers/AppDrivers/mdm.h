/* mdm.h
 *
 * Header del driver modem. Copiato dal progetto originale.
 */

#ifndef __MDM_H
#define __MDM_H

#include "stm32l4xx_hal.h"

/* Valori di ritorno generici */
typedef enum {
    MDM_OK       = 0,
    MDM_ERROR    = -1,
    MDM_TIMEOUT  = -2,
    MDM_BUSY     = -3,
    MDM_NO_RESP  = -4
} MDM_StatusTypeDef;

/* Protocollo socket */
typedef enum {
    MDM_PROTO_TCP = 0,
    MDM_PROTO_UDP
} MDM_ProtocolTypeDef;

/* Callback per eventi URC (es. dati su socket) */
typedef void (*MDM_EventCb_t)(void *context, const char *urc);

/* Handle principale */
typedef struct {
    UART_HandleTypeDef *huart;
    /* Pin di controllo */
    GPIO_TypeDef    *PwrKey_Port;
    uint16_t         PwrKey_Pin;
    GPIO_TypeDef    *Status_Port;
    uint16_t         Status_Pin;
    GPIO_TypeDef    *PwrMon_Port;
    uint16_t         PwrMon_Pin;
    /* RX single-byte interrupt */
    uint8_t          rx_byte;
    /* Flag interni */
    volatile uint8_t tx_done;
    volatile uint8_t resp_ready;
    /* Buffer di risposta */
    char            *resp_buf;
    uint16_t         resp_len;
    /* Callback URC */
    MDM_EventCb_t    event_cb;
    void            *event_ctx;
} MDM_HandleTypeDef;

/* Inizializzazione handle (memorizza puntatori, avvia RX_IT) */
MDM_StatusTypeDef MDM_Init(MDM_HandleTypeDef *hmodem,
                           UART_HandleTypeDef *huart,
                           GPIO_TypeDef *pwrkey_port, uint16_t pwrkey_pin,
                           GPIO_TypeDef *status_port, uint16_t status_pin,
                           GPIO_TypeDef *pwrmon_port, uint16_t pwrmon_pin,
                           char *response_buffer, uint16_t response_buffer_len);

/* Sequenza power-on/off */
MDM_StatusTypeDef MDM_PowerOn(MDM_HandleTypeDef *hmodem);
MDM_StatusTypeDef MDM_PowerOff(MDM_HandleTypeDef *hmodem);

/* Comandi AT sincroni */
MDM_StatusTypeDef MDM_SendCommand(MDM_HandleTypeDef *hmodem,
                                  const char *cmd, uint32_t timeout_ms);

/* Apertura bearer e socket */
MDM_StatusTypeDef MDM_OpenBearer(MDM_HandleTypeDef *hmodem,
                                 const char *apn, const char *user, const char *pass);
MDM_StatusTypeDef MDM_CloseBearer(MDM_HandleTypeDef *hmodem);

int MDM_SocketOpen(MDM_HandleTypeDef *hmodem,
                   MDM_ProtocolTypeDef proto,
                   const char *host, uint16_t port, uint32_t timeout_ms);

MDM_StatusTypeDef MDM_SocketWrite(MDM_HandleTypeDef *hmodem,
                                  int socket_id,
                                  const uint8_t *data, uint16_t len, uint32_t timeout_ms);

int MDM_SocketRead(MDM_HandleTypeDef *hmodem,
                   int socket_id,
                   uint8_t *buffer, uint16_t maxlen, uint32_t timeout_ms);

/* Registrazione callback URC */
void MDM_RegisterEventCallback(MDM_HandleTypeDef *hmodem,
                               MDM_EventCb_t cb, void *context);

void mdm_parser_feed(MDM_HandleTypeDef *hmodem, const uint8_t *data, uint16_t len);

// Scrive dati raw al modem (blocking)
MDM_StatusTypeDef MDM_WriteRaw(MDM_HandleTypeDef *hmodem, const uint8_t *data, uint16_t len, uint32_t timeout);

// Legge una linea dal buffer di risposta (line-based, CRLF terminato)
MDM_StatusTypeDef MDM_ReadLine(MDM_HandleTypeDef *hmodem, char *dest, uint16_t maxlen, uint32_t timeout);

MDM_StatusTypeDef MDM_HttpGet(
    MDM_HandleTypeDef *hmodem,
    const char *host,
    uint16_t port,
    const char *querystring,
    const char *paramstring,
    const char *method,
    char *response_buffer,
    uint16_t response_buffer_len);

MDM_StatusTypeDef MDM_SimComHttpGet(
    MDM_HandleTypeDef *hmodem,
    const char *url,
    char *response_buffer,
    uint16_t response_buffer_len);

#endif /* __MDM_H */