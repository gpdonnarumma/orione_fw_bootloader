/**
  ******************************************************************************
  * @file           app_comm.c
  * @brief          Modulo di comunicazione applicativo (HTTP/HTTPS)
  * @author         ORIONE Team
  ******************************************************************************
  */

#include "app_comm.h"
#include "orione_modem.h"
#include "main.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

/* -------------------------------------------------------------------------- */
/* Variabili private                                                          */
/* -------------------------------------------------------------------------- */

static ServerConfig_t server_config;
static modem_handle_t g_modem;

/* -------------------------------------------------------------------------- */
/* Funzioni private                                                           */
/* -------------------------------------------------------------------------- */

static HttpResult_t comm_send_http_request(const char *url,
                                           const char *data,
                                           HttpResponse_t *response);

/* -------------------------------------------------------------------------- */
/* Funzioni pubbliche                                                         */
/* -------------------------------------------------------------------------- */

app_status_t COMM_Init(const ServerConfig_t *config)
{
    DEBUG_Info("COMM_Init");

    if (config != NULL)
    {
        memcpy(&server_config, config, sizeof(ServerConfig_t));
    }
    else
    {
        memset(&server_config, 0, sizeof(ServerConfig_t));
        snprintf(server_config.host, sizeof(server_config.host), "example.com");
        server_config.port = 80;
        server_config.use_https = false;
        snprintf(server_config.sensor_path, sizeof(server_config.sensor_path), "/api/sensor");
        snprintf(server_config.image_path, sizeof(server_config.image_path), "/api/image");
    }

    modem_error_t err = modem_init(&g_modem);
    if (err != MODEM_OK)
    {
        DEBUG_Error("COMM_Init: modem_init failed");
        return APP_INVALID_PARAM;
    }

    err = modem_power_on(&g_modem);
    if (err != MODEM_OK)
    {
        DEBUG_Error("COMM_Init: modem_power_on failed");
        return APP_INVALID_PARAM;
    }

    modem_apn_config_t apn = {
        .apn = "ibox.tim.it",
        .username = "",
        .password = "",
        .auth_type = 0
    };
    modem_set_apn(&g_modem, &apn);

    err = modem_connect(&g_modem, 60000);
    if (err != MODEM_OK)
    {
        DEBUG_Error("COMM_Init: modem_connect failed");
        return APP_INVALID_PARAM;
    }

    DEBUG_Info("COMM_Init: modem ready");
    return APP_OK;
}

app_status_t COMM_SetServer(const char *host, uint16_t port, bool use_https)
{
    if (!host)
        return APP_INVALID_PARAM;

    strncpy(server_config.host, host, sizeof(server_config.host) - 1);
    server_config.port = port;
    server_config.use_https = use_https;

    return APP_OK;
}

HttpResult_t COMM_SendSensorData(const SensorData_t *data, HttpResponse_t *response)
{
    if (!data)
        return HTTP_RESULT_INVALID_DATA;

    char json_buffer[512];
    uint16_t json_len = COMM_CreateSensorJson(data, json_buffer, sizeof(json_buffer));
    if (json_len == 0)
    {
        DEBUG_Error("COMM_SendSensorData: JSON build failed");
        return HTTP_RESULT_INVALID_DATA;
    }

    char full_url[256];
    snprintf(full_url, sizeof(full_url), "%s://%s:%u%s",
             server_config.use_https ? "https" : "http",
             server_config.host, server_config.port, server_config.sensor_path);

    /* === AGGIORNATO: usa API modem ufficiale === */
    modem_error_t err = modem_http_post(&g_modem,
                                        full_url,
                                        json_buffer,
                                        json_len,
                                        response->body,
                                        sizeof(response->body));
    if (err == MODEM_OK)
    {
        response->status_code = 200; /* modem_http_post controlla "+HTTPACTION: 1,200" */
        response->body_len = strlen(response->body);
        return HTTP_RESULT_OK;
    }

    DEBUG_Error("COMM_SendSensorData: HTTP POST failed (%d)", err);
    return HTTP_RESULT_SERVER_ERROR;
}

app_status_t COMM_SendImage(const char *device_id,
                            const uint8_t *image_data,
                            uint32_t image_size,
                            HttpResponse_t *response)
{
    if (!device_id || !image_data || image_size == 0)
        return APP_INVALID_PARAM;

    char full_url[256];
    snprintf(full_url, sizeof(full_url), "%s://%s:%u%s",
             server_config.use_https ? "https" : "http",
             server_config.host, server_config.port, server_config.image_path);

    /* === AGGIORNATO: usa API modem ufficiale === */
    modem_error_t err = modem_http_post(&g_modem,
                                        full_url,
                                        (const char *)image_data,
                                        (uint16_t)image_size,
                                        response->body,
                                        sizeof(response->body));
    if (err == MODEM_OK)
    {
        response->status_code = 200;
        response->body_len = strlen(response->body);
        return APP_OK;
    }

    DEBUG_Error("COMM_SendImage: HTTP POST failed (%d)", err);
    return APP_INVALID_PARAM;
}

HttpResult_t COMM_SendGpsTrack(const char *device_id,
                               const GpsTrackBuffer_t *buffer,
                               HttpResponse_t *response)
{
    if (!device_id || !buffer)
        return HTTP_RESULT_INVALID_DATA;

    char json_buffer[512];
    uint16_t json_len = COMM_CreateGpsTrackJson(device_id, buffer, json_buffer, sizeof(json_buffer));
    if (json_len == 0)
    {
        DEBUG_Error("COMM_SendGpsTrack: JSON build failed");
        return HTTP_RESULT_INVALID_DATA;
    }

    char full_url[256];
    snprintf(full_url, sizeof(full_url), "%s://%s:%u%s",
             server_config.use_https ? "https" : "http",
             server_config.host, server_config.port, "/api/gps");

    /* === AGGIORNATO: usa API modem ufficiale === */
    modem_error_t err = modem_http_post(&g_modem,
                                        full_url,
                                        json_buffer,
                                        json_len,
                                        response->body,
                                        sizeof(response->body));
    if (err == MODEM_OK)
    {
        response->status_code = 200;
        response->body_len = strlen(response->body);
        return HTTP_RESULT_OK;
    }

    DEBUG_Error("COMM_SendGpsTrack: HTTP POST failed (%d)", err);
    return HTTP_RESULT_SERVER_ERROR;
}

uint16_t COMM_CreateSensorJson(const comm_sensor_data_t *data,
                               char *json_buffer,
                               uint16_t buffer_size)
{
    if (!data || !json_buffer || buffer_size < 100)
        return 0;

    int len = snprintf(json_buffer, buffer_size,
                       "{\"id\":\"%s\",\"tiltx\":%.2f,\"tilty\":%.2f,"
                       "\"temperatura\":%.2f,\"lat\":%.6f,\"lng\":%.6f,"
                       "\"gps_fix\":true,\"flag\":\"%s\"}",
                       data->device_id,
                       data->tilt_x,
                       data->tilt_y,
                       data->temperature_c,
                       data->latitude,
                       data->longitude,
                       COMM_GetAlarmFlagString(data->flag));

    if (len <= 0 || len >= buffer_size)
        return 0;

    return (uint16_t)len;
}

uint16_t COMM_CreateGpsTrackJson(const char *device_id,
                                 const GpsTrackBuffer_t *buffer,
                                 char *json_buffer,
                                 uint16_t buffer_size)
{
    if (!device_id || !buffer || !json_buffer)
        return 0;

    int len = snprintf(json_buffer, buffer_size,
                       "{\"id\":\"%s\",\"track\":[", device_id);

    for (uint16_t i = 0; i < buffer->count; i++)
    {
        const GpsPosition_t *pos = &buffer->positions[i];
        len += snprintf(json_buffer + len, buffer_size - len,
                        "{\"lat\":%.6f,\"lng\":%.6f,\"time\":%lu}%s",
                        pos->latitude, pos->longitude, pos->timestamp,
                        (i < buffer->count - 1) ? "," : "");
    }

    len += snprintf(json_buffer + len, buffer_size - len, "]}");

    if (len <= 0 || len >= buffer_size)
        return 0;

    return (uint16_t)len;
}

bool COMM_TestConnection(uint32_t timeout_ms)
{
    char response[256];
    modem_error_t err = modem_http_get(&g_modem,
                                       "http://example.com",
                                       response,
                                       sizeof(response));
    return (err == MODEM_OK);
}

void COMM_GetServerConfig(ServerConfig_t *config)
{
    if (config)
        memcpy(config, &server_config, sizeof(ServerConfig_t));
}

const char *COMM_GetAlarmFlagString(AlarmFlag_t flag)
{
    switch (flag)
    {
    case ALARM_FLAG_NONE:
        return "NONE";
    case ALARM_FLAG_TILT_ON:
        return "ALLARME_TILT_ON";
    case ALARM_FLAG_TILT_OFF:
        return "ALLARME_TILT_OFF";
    case ALARM_FLAG_TEMP_ON:
        return "ALLARME_TEMP_ON";
    case ALARM_FLAG_TEMP_OFF:
        return "ALLARME_TEMP_OFF";
    default:
        return "UNKNOWN";
    }
}

const char *COMM_GetResultString(HttpResult_t result)
{
    switch (result)
    {
    case HTTP_RESULT_OK:
        return "OK";
    case HTTP_RESULT_TIMEOUT:
        return "TIMEOUT";
    case HTTP_RESULT_SERVER_ERROR:
        return "SERVER_ERROR";
    case HTTP_RESULT_CONNECT_ERROR:
        return "CONNECT_ERROR";
    case HTTP_RESULT_SEND_ERROR:
        return "SEND_ERROR";
    case HTTP_RESULT_RECV_ERROR:
        return "RECV_ERROR";
    case HTTP_RESULT_MODEM_ERROR:
        return "MODEM_ERROR";
    case HTTP_RESULT_INVALID_DATA:
        return "INVALID_DATA";
    default:
        return "UNKNOWN";
    }
}

/* -------------------------------------------------------------------------- */
/* Funzione interna (eventualmente usata da codice legacy)                    */
/* -------------------------------------------------------------------------- */

static HttpResult_t comm_send_http_request(const char *url,
                                           const char *data,
                                           HttpResponse_t *response)
{
    /* Funzione mantenuta per compatibilità,
       ma ora reindirizza a modem_http_post() */
    modem_error_t err = modem_http_post(&g_modem,
                                        url,
                                        data,
                                        strlen(data),
                                        response->body,
                                        sizeof(response->body));
    if (err == MODEM_OK)
    {
        response->status_code = 200;
        response->body_len = strlen(response->body);
        return HTTP_RESULT_OK;
    }
    return HTTP_RESULT_SERVER_ERROR;
}
