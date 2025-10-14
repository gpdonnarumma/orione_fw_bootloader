/**
  ******************************************************************************
  * @file           app_modes.h
  * @brief          Gestione modalità operative per ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        2.0
  * @date           2024
  *
  * @details        Implementa la business logic delle modalità:
  *                 - IDLE: Menu principale
  *                 - VIAGGIO: Tracking GPS con inclinazione > 20°
  *                 - ORARIO: Invio programmato ogni 24 ore
  *                 - VIBRAZIONI: Timer 90min e 48h
  *                 - AUTO: Gestione complessa 3 invii in 8 ore
  *                 Gestisce inoltre gli allarmi inclinazione e temperatura
  ******************************************************************************
  */

#ifndef APP_MODES_H
#define APP_MODES_H

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include <stdint.h>
#include <stdbool.h>
#include "app_types.h"
#include "app_config.h"

/* -------------------------------------------------------------------------- */
/* Public Defines                                                             */
/* -------------------------------------------------------------------------- */

/* Costanti modalità AUTO */
#define MODE_AUTO_MAX_SENDS     3   /**< Max invii in finestra 8 ore */


/* -------------------------------------------------------------------------- */
/* Public Types                                                               */
/* -------------------------------------------------------------------------- */

/**
 * @brief Azioni richieste dalla modalità corrente
 */
typedef enum {
    ACTION_NONE = 0,
    ACTION_SEND_SENSORS,        /**< Invia dati sensori */
    ACTION_SEND_IMAGE,          /**< Invia immagine */
    ACTION_SEND_GPS_TRACK,      /**< Invia tracciato GPS */
    ACTION_SEND_ALL,            /**< Invia sensori + immagine */
    ACTION_POWER_ON_MODEM,      /**< Accendi modem */
    ACTION_POWER_OFF_MODEM,     /**< Spegni modem */
    ACTION_START_GPS,           /**< Attiva GPS */
    ACTION_STOP_GPS,            /**< Disattiva GPS */
    ACTION_ENTER_LOW_POWER      /**< Entra in low power */
} mode_action_t;

/**
 * @brief Stato modalità con informazioni per debug
 */
typedef struct {
    operation_mode_t current_mode;      /**< Modalità corrente */
    alarm_type_t active_alarm;          /**< Allarme attivo */
    bool modem_required;                /**< Modem deve essere acceso */
    bool gps_required;                   /**< GPS deve essere attivo */
    uint32_t next_action_time;          /**< Prossima azione (tick) */
    uint16_t gps_positions_count;       /**< Posizioni GPS nel buffer */
    uint8_t auto_send_count;            /**< Contatore invii modalità AUTO */
} mode_status_t;

/* -------------------------------------------------------------------------- */
/* Public Functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo modalità
 * @return APP_OK se successo
 */
app_status_t MODES_Init(void);

/**
 * @brief Processa la modalità corrente
 * @param tick_ms Tick corrente in millisecondi
 * @return Azione richiesta dalla modalità
 * @note Da chiamare periodicamente (es. ogni 100ms)
 */
mode_action_t MODES_Process(uint32_t tick_ms);

/**
 * @brief Gestisce evento dai sensori
 * @param data Dati sensori correnti
 * @return Azione richiesta in risposta all'evento
 */
mode_action_t MODES_HandleSensorData(const sensor_data_t *data);

/**
 * @brief Gestisce evento GPS
 * @param position Posizione GPS corrente
 * @return Azione richiesta
 */
mode_action_t MODES_HandleGpsData(const gps_position_t *position);

/**
 * @brief Cambia modalità operativa
 * @param new_mode Nuova modalità richiesta
 * @return APP_OK se cambio permesso
 */
app_status_t MODES_SetMode(operation_mode_t new_mode);

/**
 * @brief Ottiene modalità corrente
 * @return Modalità operativa corrente
 */
operation_mode_t MODES_GetCurrentMode(void);

/**
 * @brief Ottiene stato dettagliato
 * @param status Puntatore a struttura stato (output)
 * @return APP_OK se successo
 */
app_status_t MODES_GetStatus(mode_status_t *status);

/**
 * @brief Configura orario per modalità ORARIO
 * @param hour Ora (0-23)
 * @param minute Minuto (0-59)
 * @return APP_OK se configurazione valida
 */
app_status_t MODES_SetSchedule(uint8_t hour, uint8_t minute);

/**
 * @brief Notifica completamento azione
 * @param action Azione completata
 * @param success true se completata con successo
 */
void MODES_ActionComplete(mode_action_t action, bool success);

/**
 * @brief Ottiene buffer posizioni GPS per invio
 * @param buffer Puntatore al buffer GPS (output)
 * @return APP_OK se ci sono posizioni da inviare
 * @note Da chiamare quando ACTION_SEND_GPS_TRACK
 */
app_status_t MODES_GetGpsBuffer(gps_buffer_t *buffer);

/**
 * @brief Reset modalità a IDLE
 * @note Usato dal comando QUIT da debug
 */
void MODES_Reset(void);

/**
 * @brief Ottiene nome modalità per debug/display
 * @param mode Modalità da convertire
 * @return Stringa nome modalità
 */
const char* MODES_GetModeName(operation_mode_t mode);

/**
 * @brief Ottiene nome azione per debug/display
 * @param action Azione da convertire
 * @return Stringa nome azione
 */
const char* MODES_GetActionName(mode_action_t action);

#ifdef __cplusplus
}
#endif

#endif /* APP_MODES_H */
