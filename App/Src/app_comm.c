/**
  ******************************************************************************
  * @file           app_comm.c
  * @brief          Implementazione comunicazioni HTTP per ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        3.0
  * @date           2024
  ******************************************************************************
  */

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include "app_comm.h"
#include "app_config.h"
#include "orione_hal.h"
#include <stdio.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Private defines                                                            */
/* -------------------------------------------------------------------------- */



/* -------------------------------------------------------------------------- */
/* Private function prototypes                                                */
/* -------------------------------------------------------------------------- */

static const char* alarm_to_string(alarm_type_t alarm);

/* -------------------------------------------------------------------------- */
/* Private variables                                                          */
/* -------------------------------------------------------------------------- */

/* Cache device ID per evitare letture ripetute */
static char cached_device_id[32] = {0};
static bool device_id_cached = false;

/* -------------------------------------------------------------------------- */
/* Public functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo comunicazioni
 */
app_status_t COMM_Init(modem_handle_t *handle)
{
    if (!handle) {
        return APP_INVALID_PARAM;
    }

    /* Verifica che il modem sia almeno registrato alla rete */
    if (Modem_GetState(handle) < MODEM_STATE_REGISTERED) {
        DEBUG_Error("COMM: Modem not registered to network");
        return APP_NOT_READY;
    }

    /* Pre-carica device ID */
    if (!device_id_cached) {
        if (Modem_GetIMEI(handle, cached_device_id) == MODEM_OK) {
            device_id_cached = true;
            DEBUG_Info("COMM: Device ID: %s", cached_device_id);
        }
    }

    DEBUG_Info("COMM: Module initialized");
    return APP_OK;
}

/**
 * @brief Invia dati completi al server (sensori + GPS + allarme)
 */
app_status_t COMM_SendData(modem_handle_t *handle,
                           const sensor_data_t *sensors,
                           const gps_position_t *gps,
                           alarm_type_t alarm)
{
    if (!handle || !sensors) {
        return APP_INVALID_PARAM;
    }

    char json_buffer[JSON_BUFFER_SIZE];
    char url[URL_BUFFER_SIZE];

    /* Ottieni device ID (usa cache se disponibile) */
    if (!device_id_cached) {
        if (Modem_GetIMEI(handle, cached_device_id) != MODEM_OK) {
            DEBUG_Error("COMM: Failed to get device ID");
            return APP_ERROR;
        }
        device_id_cached = true;
    }

    /* Prepara valori GPS (default se NULL) */
    double latitude = 0.0;
    double longitude = 0.0;
    bool gps_fix = false;

    if (gps && gps->valid) {
        latitude = gps->latitude;
        longitude = gps->longitude;
        gps_fix = true;
    }

    /* Costruisci JSON secondo formato richiesto dalla business logic:
     * {
     *   "id": "device_id",
     *   "tiltx": valore_tiltx,
     *   "tilty": valore_tilty,
     *   "temperatura": valore_temperatura,
     *   "lat": valore_latitudine,
     *   "lng": valore_longitudine,
     *   "gps_fix": valore_gps_fix,
     *   "flag": "eventuale_allarme"
     * }
     */
    int len = snprintf(json_buffer, sizeof(json_buffer),
                       "{"
                       "\"id\":\"%s\","
                       "\"tiltx\":%.2f,"
                       "\"tilty\":%.2f,"
                       "\"temperatura\":%.1f,"
                       "\"lat\":%.6f,"
                       "\"lng\":%.6f,"
                       "\"gps_fix\":%s,"
                       "\"flag\":\"%s\""
                       "}",
                       cached_device_id,
                       sensors->accel.tilt_x_deg,    /* Usa i campi corretti! */
                       sensors->accel.tilt_y_deg,    /* Usa i campi corretti! */
                       sensors->temp.temperature_c,   /* Usa i campi corretti! */
                       latitude,
                       longitude,
                       gps_fix ? "true" : "false",
                       alarm_to_string(alarm));

    if (len <= 0 || len >= sizeof(json_buffer)) {
        DEBUG_Error("COMM: JSON buffer overflow");
        return APP_NO_MEMORY;
    }

    /* Costruisci URL - NOTA: SERVER_PORT=443 è HTTPS ma Modem_HTTPPost potrebbe non supportarlo */
    snprintf(url, sizeof(url), "http%s://%s:%u%s",
             (SERVER_PORT == 443) ? "s" : "",
             SERVER_URL,
             SERVER_PORT,
             ENDPOINT_DATA);

    DEBUG_Info("COMM: Sending data to %s", url);
    DEBUG_Debug("COMM: JSON: %s", json_buffer);

    /* Invia tramite HTTP POST */
    uint16_t response_code = 0;
    modem_error_t err = Modem_HTTPPost(handle, url, json_buffer, &response_code);

    if (err != MODEM_OK) {
        DEBUG_Error("COMM: HTTP POST failed: %d", err);
        return APP_ERROR;
    }

    if (response_code != 200 && response_code != 201) {
        DEBUG_Warning("COMM: Server returned code: %u", response_code);
        return APP_ERROR;
    }

    DEBUG_Info("COMM: Data sent successfully");
    return APP_OK;
}

/**
 * @brief Invia immagine al server
 */
app_status_t COMM_SendImage(modem_handle_t *handle,
                            const uint8_t *image_data,
                            uint32_t image_size)
{
    if (!handle || !image_data || image_size == 0) {
        return APP_INVALID_PARAM;
    }

    /* Verifica dimensione immagine */
    if (image_size > 150000) {
        DEBUG_Error("COMM: Image too large: %lu bytes", (unsigned long)image_size);
        return APP_INVALID_PARAM;
    }

    char url[URL_BUFFER_SIZE];

    /* Usa device ID cached */
    if (!device_id_cached) {
        if (Modem_GetIMEI(handle, cached_device_id) != MODEM_OK) {
            DEBUG_Error("COMM: Failed to get device ID");
            return APP_ERROR;
        }
        device_id_cached = true;
    }

    /* Costruisci URL con parametro ID */
    snprintf(url, sizeof(url), "http%s://%s:%u%s?id=%s",
             (SERVER_PORT == 443) ? "s" : "",
             SERVER_URL,
             SERVER_PORT,
             ENDPOINT_IMAGE,
             cached_device_id);

    DEBUG_Info("COMM: Sending image to %s (%lu bytes)", url, (unsigned long)image_size);

    /* NOTA: Il driver modem attuale (Modem_HTTPPost) accetta solo stringhe JSON.
     * Per inviare dati binari (immagine JPEG) servirebbero:
     * 1. Estensione del driver per supportare POST binario
     * 2. O codifica Base64 dell'immagine in JSON
     *
     * Per ora segnaliamo la limitazione
     */

    DEBUG_Warning("COMM: Binary image upload not supported by current modem driver");
    DEBUG_Warning("COMM: Modem_HTTPPost only supports JSON strings");

    /* Restituiamo errore non supportato */
    return APP_ERROR;
}

/**
 * @brief Invia tracciato GPS (modalità VIAGGIO)
 */
app_status_t COMM_SendGpsTrack(modem_handle_t *handle,
                               const gps_buffer_t *buffer)
{
    if (!handle || !buffer || buffer->count == 0) {
        return APP_INVALID_PARAM;
    }

    /* Buffer più grande per tracciato GPS */
    static char json_buffer[GPS_JSON_BUFFER_SIZE];
    char url[URL_BUFFER_SIZE];

    /* Usa device ID cached */
    if (!device_id_cached) {
        if (Modem_GetIMEI(handle, cached_device_id) != MODEM_OK) {
            DEBUG_Error("COMM: Failed to get device ID");
            return APP_ERROR;
        }
        device_id_cached = true;
    }

    /* Costruisci JSON con array di posizioni:
     * {
     *   "id": "device_id",
     *   "positions": [
     *     {"lat": lat, "lng": lng, "time": timestamp, "fix": fix},
     *     ...
     *   ]
     * }
     */
    int offset = snprintf(json_buffer, sizeof(json_buffer),
                         "{\"id\":\"%s\",\"positions\":[", cached_device_id);

    if (offset <= 0 || offset >= sizeof(json_buffer)) {
        return APP_NO_MEMORY;
    }

    /* Aggiungi ogni posizione (max 12 come da business logic) */
    uint8_t max_positions = (buffer->count > GPS_BUFFER_SIZE) ? GPS_BUFFER_SIZE : buffer->count;

    for (uint8_t i = 0; i < max_positions; i++) {
        if (i > 0) {
            json_buffer[offset++] = ',';
            if (offset >= sizeof(json_buffer)) {
                return APP_NO_MEMORY;
            }
        }

        int pos_len = snprintf(json_buffer + offset, sizeof(json_buffer) - offset,
                              "{\"lat\":%.6f,\"lng\":%.6f,\"time\":%lu,\"fix\":%s}",
                              buffer->positions[i].latitude,
                              buffer->positions[i].longitude,
                              (unsigned long)buffer->positions[i].timestamp,
                              buffer->positions[i].valid ? "true" : "false");

        if (pos_len <= 0 || offset + pos_len >= sizeof(json_buffer)) {
            DEBUG_Error("COMM: GPS JSON buffer overflow at position %u", i);
            return APP_NO_MEMORY;
        }

        offset += pos_len;
    }

    /* Chiudi array e oggetto JSON */
    int end_len = snprintf(json_buffer + offset, sizeof(json_buffer) - offset, "]}");
    if (end_len <= 0 || offset + end_len >= sizeof(json_buffer)) {
        return APP_NO_MEMORY;
    }

    /* Costruisci URL - usa /api/track per tracciato GPS */
    snprintf(url, sizeof(url), "http%s://%s:%u/api/track",
             (SERVER_PORT == 443) ? "s" : "",
             SERVER_URL,
             SERVER_PORT);

    DEBUG_Info("COMM: Sending GPS track to %s (%u positions)", url, max_positions);
    DEBUG_Debug("COMM: JSON length: %d bytes", offset + end_len);

    /* Invia tramite HTTP POST */
    uint16_t response_code = 0;
    modem_error_t err = Modem_HTTPPost(handle, url, json_buffer, &response_code);

    if (err != MODEM_OK) {
        DEBUG_Error("COMM: GPS track POST failed: %d", err);
        return APP_ERROR;
    }

    if (response_code != 200 && response_code != 201) {
        DEBUG_Warning("COMM: Server returned code: %u", response_code);
        return APP_ERROR;
    }

    DEBUG_Info("COMM: GPS track sent successfully");
    return APP_OK;
}

/**
 * @brief Test connessione al server
 */
app_status_t COMM_TestConnection(modem_handle_t *handle)
{
    if (!handle) {
        return APP_INVALID_PARAM;
    }

    /* Verifica stato modem */
    if (Modem_GetState(handle) < MODEM_STATE_CONNECTED) {
        DEBUG_Error("COMM: Modem not connected");
        return APP_NOT_READY;
    }

    /* JSON di test minimo */
    char test_json[] = "{\"test\":\"connection\"}";
    char url[URL_BUFFER_SIZE];

    snprintf(url, sizeof(url), "http%s://%s:%u/api/test",
             (SERVER_PORT == 443) ? "s" : "",
             SERVER_URL,
             SERVER_PORT);

    DEBUG_Info("COMM: Testing connection to %s", url);

    uint16_t response_code = 0;
    modem_error_t err = Modem_HTTPPost(handle, url, test_json, &response_code);

    if (err == MODEM_OK && response_code > 0) {
        DEBUG_Info("COMM: Connection test OK (response: %u)", response_code);
        return APP_OK;
    }

    DEBUG_Error("COMM: Connection test failed");
    return APP_ERROR;
}

/**
 * @brief Ottiene ID dispositivo (IMEI)
 */
app_status_t COMM_GetDeviceID(modem_handle_t *handle, char *device_id)
{
    if (!handle || !device_id) {
        return APP_INVALID_PARAM;
    }

    /* Se abbiamo la cache, usa quella */
    if (device_id_cached) {
        strcpy(device_id, cached_device_id);
        return APP_OK;
    }

    /* Altrimenti leggi dal modem */
    modem_error_t err = Modem_GetIMEI(handle, device_id);
    if (err != MODEM_OK) {
        DEBUG_Error("COMM: Failed to get IMEI: %d", err);
        return APP_ERROR;
    }

    /* Aggiorna cache */
    strcpy(cached_device_id, device_id);
    device_id_cached = true;

    return APP_OK;
}

/* -------------------------------------------------------------------------- */
/* Private functions                                                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief Converte tipo allarme in stringa per JSON
 */
static const char* alarm_to_string(alarm_type_t alarm)
{
    switch (alarm) {
        case ALARM_NONE:
            return "NONE";
        case ALARM_INCLINAZIONE_ON:
            return "ALLARME_INCLINAZIONE_ON";
        case ALARM_INCLINAZIONE_OFF:
            return "ALLARME_INCLINAZIONE_OFF";
        case ALARM_TEMPERATURA_ON:
            return "ALLARME_TEMPERATURA_ON";
        case ALARM_TEMPERATURA_OFF:
            return "ALLARME_TEMPERATURA_OFF";
        default:
            return "UNKNOWN";
    }
}
