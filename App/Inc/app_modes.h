/**
  ******************************************************************************
  * @file           app_modes.h
  * @brief          Header per gestione modalità operative del sistema ORIONE
  * @author         ORIONE Team
  ******************************************************************************
  */

#ifndef APP_MODES_H
#define APP_MODES_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "app_types.h"
#include "app_comm.h"
#include <stdint.h>
#include <stdbool.h>

/* Exported constants --------------------------------------------------------*/
// Soglie inclinazione (gradi)
#define MODE_TILT_THRESHOLD_HIGH        20.0f   // Soglia per allarme/viaggio
#define MODE_TILT_THRESHOLD_LOW         5.0f    // Soglia per ritorno normale

// Soglia temperatura (°C)
#define MODE_TEMP_THRESHOLD_HIGH        50.0f   // Soglia allarme temperatura
#define MODE_TEMP_THRESHOLD_LOW         45.0f   // Isteresi ritorno normale

// Timer modalità VIAGGIO
#define MODE_GPS_SAMPLE_INTERVAL_MS     (5 * 60 * 1000)    // 5 minuti
#define MODE_GPS_NO_MOTION_TIMEOUT_MS   (20 * 60 * 1000)   // 20 minuti
#define MODE_GPS_POSITIONS_TO_SEND      12                  // Invio dopo 12 letture

// Timer modalità VIBRAZIONI
#define MODE_VIBRATION_TIMEOUT_MS       (90 * 60 * 1000)   // 90 minuti
#define MODE_VIBRATION_48H_TIMEOUT_MS   (48 * 60 * 60 * 1000) // 48 ore

// Timer modalità AUTO
#define MODE_AUTO_SEND_WINDOW_MS        (8 * 60 * 60 * 1000)  // 8 ore
#define MODE_AUTO_MAX_SENDS             3                      // Max 3 invii in 8 ore

// Timer modalità ORARIO
#define MODE_SCHEDULE_INTERVAL_MS       (24 * 60 * 60 * 1000) // 24 ore

/* Exported types ------------------------------------------------------------*/

/**
 * @brief Modalità operative del sistema
 */
typedef enum {
    SYSTEM_MODE_IDLE = 0,      // Sistema in attesa/menu
    SYSTEM_MODE_VIAGGIO,        // Modalità viaggio (GPS tracking)
    SYSTEM_MODE_ORARIO,         // Modalità orario (invio programmato)
    SYSTEM_MODE_VIBRAZIONI,     // Modalità vibrazioni
    SYSTEM_MODE_AUTO,           // Modalità automatica
    SYSTEM_MODE_TEST,           // Modalità test (per debug)
    SYSTEM_MODE_INSTALLATION,   // Modalità installazione
    SYSTEM_MODE_LOW_POWER      // Modalità basso consumo
} SystemMode_t;

/**
 * @brief Stato allarmi
 */
typedef struct {
    bool tilt_alarm_active;     // Allarme inclinazione attivo
    bool temp_alarm_active;     // Allarme temperatura attivo
    float last_tilt_x;          // Ultima inclinazione X registrata
    float last_tilt_y;          // Ultima inclinazione Y registrata
    float last_temperature;     // Ultima temperatura registrata
    uint32_t tilt_alarm_time;   // Timestamp attivazione allarme inclinazione
    uint32_t temp_alarm_time;   // Timestamp attivazione allarme temperatura
} AlarmState_t;

/**
 * @brief Stato modalità VIAGGIO
 */
typedef struct {
	gps_buffer_t gps_buffer;        // Buffer posizioni GPS
    uint32_t last_gps_sample_time;      // Ultimo campionamento GPS
    uint32_t last_motion_time;          // Ultima rilevazione movimento
    double last_latitude;                // Ultima latitudine per confronto
    double last_longitude;               // Ultima longitudine per confronto
    bool motion_detected;                // Flag movimento rilevato
} ViaggioState_t;

/**
 * @brief Stato modalità VIBRAZIONI
 */
typedef struct {
    uint32_t vibration_timer_start;     // Inizio timer 90 minuti
    uint32_t no_vibration_timer_start;  // Inizio timer 48 ore
    uint32_t last_vibration_time;       // Ultima vibrazione rilevata
    bool vibration_detected;            // Flag vibrazione rilevata
} VibrazioniState_t;

/**
 * @brief Stato modalità AUTO
 */
typedef struct {
    uint32_t send_window_start;         // Inizio finestra 8 ore
    uint32_t send_count;                 // Contatore invii nella finestra
    uint32_t last_send_time;            // Ultimo invio
    uint32_t vibration_timer_start;     // Timer 90 minuti
    uint32_t no_activity_timer_start;   // Timer 48 ore
    bool lockout_active;                 // Blocco ritorno vibrazioni dopo 3 invii
    uint32_t lockout_end_time;          // Fine blocco
} AutoState_t;

/**
 * @brief Stato modalità ORARIO
 */
typedef struct {
    uint32_t next_send_time;            // Prossimo invio programmato
    uint8_t send_hour;                   // Ora di invio (0-23)
    uint8_t send_minute;                 // Minuti di invio (0-59)
    bool schedule_active;                // Programmazione attiva
} OrarioState_t;

/**
 * @brief Contesto completo delle modalità
 */
typedef struct {
    SystemMode_t current_mode;           // Modalità corrente
    SystemMode_t previous_mode;          // Modalità precedente
    AlarmState_t alarms;                 // Stato allarmi

    // Stati specifici per modalità
    union {
        ViaggioState_t viaggio;
        VibrazioniState_t vibrazioni;
        AutoState_t auto_mode;
        OrarioState_t orario;
    } mode_data;

    // Flags globali
    bool low_power_enabled;              // Basso consumo abilitato
    bool modem_powered;                  // Modem acceso
    bool sensors_active;                 // Sensori attivi

    // Statistiche
    uint32_t mode_changes;               // Numero cambi modalità
    uint32_t total_sends;                // Totale invii effettuati
    uint32_t last_mode_change_time;     // Ultimo cambio modalità
} ModeContext_t;

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Inizializza il modulo gestione modalità
 * @return APP_OK se successo
 */
app_status_t MODES_Init(void);

/**
 * @brief Task principale gestione modalità (da chiamare nel loop)
 */
void MODES_Process(void);

/**
 * @brief Cambia modalità operativa
 * @param new_mode Nuova modalità
 * @return APP_OK se cambio riuscito
 */
app_status_t MODES_SetMode(SystemMode_t new_mode);

/**
 * @brief Ottiene modalità corrente
 * @return Modalità corrente
 */
SystemMode_t MODES_GetCurrentMode(void);

/**
 * @brief Ottiene stringa descrittiva modalità
 * @param mode Modalità
 * @return Stringa descrittiva
 */
const char* MODES_GetModeName(SystemMode_t mode);

/**
 * @brief Processa evento inclinazione
 * @param tilt_x Inclinazione asse X
 * @param tilt_y Inclinazione asse Y
 */
void MODES_ProcessTiltEvent(float tilt_x, float tilt_y);

/**
 * @brief Processa evento temperatura
 * @param temperature Temperatura in °C
 */
void MODES_ProcessTemperatureEvent(float temperature);

/**
 * @brief Processa evento vibrazione (da accelerometro)
 * @param acceleration Valore accelerazione
 */
void MODES_ProcessVibrationEvent(float acceleration);

/**
 * @brief Processa posizione GPS
 * @param latitude Latitudine
 * @param longitude Longitudine
 * @param fix Stato fix GPS
 */
void MODES_ProcessGpsPosition(double latitude, double longitude, uint8_t fix);

/**
 * @brief Imposta orario invio programmato
 * @param hour Ora (0-23)
 * @param minute Minuti (0-59)
 * @return APP_OK se valido
 */
app_status_t MODES_SetScheduleTime(uint8_t hour, uint8_t minute);

/**
 * @brief Forza invio immediato dati
 * @param include_image Se true invia anche immagine
 * @return APP_OK se invio riuscito
 */
app_status_t MODES_ForceSendData(bool include_image);

/**
 * @brief Entra in modalità basso consumo
 */
void MODES_EnterLowPower(void);

/**
 * @brief Esce dalla modalità basso consumo
 */
void MODES_ExitLowPower(void);

/**
 * @brief Resetta tutti i timer e contatori
 */
void MODES_ResetAllTimers(void);

/**
 * @brief Ottiene stato allarmi
 * @param state Buffer per stato allarmi
 */
void MODES_GetAlarmState(AlarmState_t *state);

/**
 * @brief Ottiene contesto completo modalità
 * @return Puntatore al contesto (read-only)
 */
const ModeContext_t* MODES_GetContext(void);

/**
 * @brief Gestisce comando QUIT da debug
 */
void MODES_HandleQuitCommand(void);

/**
 * @brief Verifica se è necessario un invio dati
 * @return true se invio necessario
 */
bool MODES_IsDataSendRequired(void);

/**
 * @brief Ottiene statistiche modalità
 * @param mode_changes Numero cambi modalità
 * @param total_sends Totale invii
 * @param uptime_ms Tempo operativo totale
 */
void MODES_GetStatistics(uint32_t *mode_changes,
                         uint32_t *total_sends,
                         uint32_t *uptime_ms);

#ifdef __cplusplus
}
#endif

#endif /* APP_MODES_H */
