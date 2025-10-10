/**
  ******************************************************************************
  * @file           app_comm.h
  * @brief          API per gestione comunicazioni HTTP/HTTPS
  * @author         ORIONE Team
  ******************************************************************************
  */

#ifndef APP_COMM_H
#define APP_COMM_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include <stdint.h>
#include <stdbool.h>

/* Le dimensioni e i default sono usati in app_comm.c.
 * Devono essere definiti (es. in app_config.h) PRIMA di usare queste API. */
#include "app_config.h"
#include "app_types.h"

#ifndef COMM_HOST_MAX_LEN
#error "COMM_HOST_MAX_LEN non definita (definirla, es. in app_config.h)"
#endif

#ifndef COMM_URL_MAX_LEN
#error "COMM_URL_MAX_LEN non definita (definirla, es. in app_config.h)"
#endif

#ifndef COMM_HTTP_RESPONSE_SIZE
#error "COMM_HTTP_RESPONSE_SIZE non definita (definirla, es. in app_config.h)"
#endif

/* -------------------------------------------------------------------------- */
/* Tipi pubblici                                                              */
/* -------------------------------------------------------------------------- */

/**
 * @brief Risultato delle operazioni HTTP.
 *        I nomi corrispondono a quelli gestiti nello switch di app_comm.c.
 */
typedef enum
{
    HTTP_RESULT_OK = 0,
    HTTP_RESULT_TIMEOUT,
    HTTP_RESULT_SERVER_ERROR,
    HTTP_RESULT_CONNECT_ERROR,
    HTTP_RESULT_SEND_ERROR,
    HTTP_RESULT_RECV_ERROR,
    HTTP_RESULT_MODEM_ERROR,
    HTTP_RESULT_INVALID_DATA
} HttpResult_t;

/**
 * @brief Flag di allarme usati nella costruzione del JSON sensori.
 *        I nomi corrispondono a quelli mappati da COMM_GetAlarmFlagString().
 */
typedef enum
{
    ALARM_FLAG_NONE = 0,
    ALARM_FLAG_TILT_ON,
    ALARM_FLAG_TILT_OFF,
    ALARM_FLAG_TEMP_ON,
    ALARM_FLAG_TEMP_OFF
} AlarmFlag_t;



/**
 * @brief Configurazione server usata dal modulo di comunicazione.
 *        I campi riflettono l’uso in app_comm.c (host/port/protocol e path).
 */
typedef struct
{
    char     host[COMM_HOST_MAX_LEN];
    uint16_t port;
    bool     use_https;
    char     sensor_path[COMM_URL_MAX_LEN];
    char     image_path[COMM_URL_MAX_LEN];
} ServerConfig_t;

/**
 * @brief Dati sensori impacchettati in JSON (vedi JSON_TEMPLATE_SENSOR in .c).
 *        device_id è una stringa fornita dall’applicazione chiamante.
 */
typedef struct
{
    const char *device_id;   /* usato come %s nel JSON */
    float       tilt_x;      /* "%.2f" */
    float       tilt_y;      /* "%.2f" */
    float       temperature_c;/* "%.2f" */
    double      latitude;    /* "%.6f" */
    double      longitude;   /* "%.6f" */
    AlarmFlag_t flag;        /* convertito in stringa da COMM_GetAlarmFlagString() */
} SensorData_t;

/* alias per compatibilità con la firma usata in app_comm.c */
typedef SensorData_t comm_sensor_data_t;

/**
 * @brief Singola posizione per il tracciato GPS.
 *        Formattata come {"lat":%.6f,"lng":%.6f,"time":%lu}
 */
typedef struct
{
    double        latitude;
    double        longitude;
    unsigned long timestamp; /* coerente con l'uso di %lu nello snprintf */
} GpsPosition_t;

/**
 * @brief Buffer di posizioni GPS da serializzare.
 *        `positions` è un array esterno di almeno `count` elementi.
 */
typedef struct
{
    uint16_t             count;
    const GpsPosition_t *positions;
} GpsTrackBuffer_t;

/**
 * @brief Struttura di risposta HTTP popolata dal parser interno.
 */
typedef struct
{
    int       status_code;                               /* es. 200, 404, ... */
    uint16_t  body_len;                                  /* lunghezza valida */
    char      body[COMM_HTTP_RESPONSE_SIZE];             /* buffer risposta */
} HttpResponse_t;

/* -------------------------------------------------------------------------- */
/* API pubbliche                                                              */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo comunicazioni.
 * @param config  Configurazione server (può essere NULL per usare i default interni).
 * @return APP_OK o codice di errore.
 */
app_status_t COMM_Init(const ServerConfig_t *config);

/**
 * @brief Imposta host/porta/protocollo del server.
 * @param host      Nome host o IP (lunghezza < COMM_HOST_MAX_LEN).
 * @param port      Porta.
 * @param use_https true per HTTPS, false per HTTP.
 * @return APP_OK o APP_ERROR_INVALID_PARAM se input non valido.
 */
app_status_t COMM_SetServer(const char *host, uint16_t port, bool use_https);

/**
 * @brief Invia i dati sensori al server come JSON.
 * @param data      Dati sensori.
 * @param response  (opzionale) Struttura per ricevere status e body.
 * @return Risultato HTTP dell’operazione.
 */
HttpResult_t COMM_SendSensorData(const SensorData_t *data, HttpResponse_t *response);

/**
 * @brief Invia un’immagine (JPEG) al server per un dato device_id.
 * @param device_id   Identificativo dispositivo.
 * @param image_data  Puntatore ai dati immagine.
 * @param image_size  Dimensione in byte.
 * @param response    (opzionale) Struttura per ricevere status e body.
 * @return Stato generico (coerente con la firma implementata in .c).
 */
app_status_t COMM_SendImage(const char *device_id,
                            const uint8_t *image_data,
                            uint32_t image_size,
                            HttpResponse_t *response);

/**
 * @brief Invia un tracciato GPS al server come JSON.
 * @param device_id  Identificativo dispositivo.
 * @param buffer     Buffer posizioni (count + array positions).
 * @param response   (opzionale) Struttura per ricevere status e body.
 * @return Risultato HTTP dell’operazione.
 */
HttpResult_t COMM_SendGpsTrack(const char *device_id,
                               const GpsTrackBuffer_t *buffer,
                               HttpResponse_t *response);

/**
 * @brief Crea il JSON dei sensori in un buffer chiamante.
 * @param data         Dati sensori.
 * @param json_buffer  Buffer destinazione.
 * @param buffer_size  Dimensione del buffer.
 * @return Lunghezza JSON generato (>0) oppure 0 su errore.
 */
uint16_t COMM_CreateSensorJson(const comm_sensor_data_t *data,
                               char *json_buffer,
                               uint16_t buffer_size);

/**
 * @brief Crea il JSON del tracciato GPS in un buffer chiamante.
 * @param device_id    Identificativo dispositivo.
 * @param buffer       Buffer posizioni.
 * @param json_buffer  Buffer destinazione.
 * @param buffer_size  Dimensione del buffer.
 * @return Lunghezza JSON generato (>0) oppure 0 su errore.
 */
uint16_t COMM_CreateGpsTrackJson(const char *device_id,
                                 const GpsTrackBuffer_t *buffer,
                                 char *json_buffer,
                                 uint16_t buffer_size);

/**
 * @brief Verifica la raggiungibilità del server con timeout.
 * @param timeout_ms Timeout in millisecondi.
 * @return true se il test ha successo, altrimenti false.
 */
bool COMM_TestConnection(uint32_t timeout_ms);

/**
 * @brief Restituisce la configurazione server attuale.
 * @param config  Out-param dove copiare la configurazione corrente.
 */
void COMM_GetServerConfig(ServerConfig_t *config);

/**
 * @brief Converte il flag di allarme in stringa (per JSON sensori).
 * @param flag  Flag d’allarme.
 * @return Stringa costante (es. "NONE", "ALLARME_...").
 */
const char* COMM_GetAlarmFlagString(AlarmFlag_t flag);

/**
 * @brief Converte un HttpResult_t in stringa descrittiva (per log/diagnostica).
 * @param result Codice risultato.
 * @return Stringa costante descrittiva.
 */
const char* COMM_GetResultString(HttpResult_t result);

#ifdef __cplusplus
}
#endif

#endif /* APP_COMM_H */
