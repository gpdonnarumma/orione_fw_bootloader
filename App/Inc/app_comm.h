/**
  ******************************************************************************
  * @file           app_comm.h
  * @brief          API per comunicazioni HTTP del progetto ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        3.0
  * @date           2024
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
#include "app_types.h"
#include "orione_modem.h"

/* -------------------------------------------------------------------------- */
/* Public Functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo comunicazioni
 * @param handle Puntatore all'handle del modem (già inizializzato)
 * @return APP_OK se successo
 */
app_status_t COMM_Init(modem_handle_t *handle);

/**
 * @brief Invia dati completi al server (sensori + GPS + allarme)
 *
 * Formato JSON:
 * {
 *   "id": "device_id",
 *   "tiltx": valore,
 *   "tilty": valore,
 *   "temperatura": valore,
 *   "lat": valore,
 *   "lng": valore,
 *   "gps_fix": true/false,
 *   "flag": "stringa_allarme"
 * }
 *
 * @param handle Handle del modem
 * @param sensors Dati sensori (contiene tilt e temperatura)
 * @param gps Posizione GPS (può essere NULL se non disponibile)
 * @param alarm Flag allarme corrente
 * @return APP_OK se invio riuscito
 */
app_status_t COMM_SendData(modem_handle_t *handle,
                           const sensor_data_t *sensors,
                           const gps_position_t *gps,
                           alarm_type_t alarm);

/**
 * @brief Invia immagine JPEG al server
 *
 * L'immagine viene inviata all'URL:
 * https://www.beesmart.cloud/oe/orione/image.php?id=[device_id]
 *
 * @param handle Handle del modem
 * @param image_data Puntatore ai dati JPEG
 * @param image_size Dimensione in byte dell'immagine
 * @return APP_OK se invio riuscito
 *
 * @note Attualmente restituisce APP_ERROR perché il driver modem
 *       supporta solo JSON, non upload binari
 */
app_status_t COMM_SendImage(modem_handle_t *handle,
                            const uint8_t *image_data,
                            uint32_t image_size);

/**
 * @brief Invia tracciato GPS (modalità VIAGGIO)
 *
 * Formato JSON:
 * {
 *   "id": "device_id",
 *   "positions": [
 *     {"lat": valore, "lng": valore, "time": timestamp, "fix": true/false},
 *     ...
 *   ]
 * }
 *
 * @param handle Handle del modem
 * @param buffer Buffer con le posizioni GPS
 * @return APP_OK se invio riuscito
 */
app_status_t COMM_SendGpsTrack(modem_handle_t *handle,
                               const gps_buffer_t *buffer);

/**
 * @brief Test connessione al server
 * @param handle Handle del modem
 * @return APP_OK se server raggiungibile
 */
app_status_t COMM_TestConnection(modem_handle_t *handle);

/**
 * @brief Ottiene ID dispositivo (IMEI)
 * @param handle Handle del modem
 * @param device_id Buffer per ID (min 32 byte)
 * @return APP_OK se successo
 */
app_status_t COMM_GetDeviceID(modem_handle_t *handle, char *device_id);

#ifdef __cplusplus
}
#endif

#endif /* APP_COMM_H */
