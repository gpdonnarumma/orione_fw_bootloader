/**
  ******************************************************************************
  * @file           app_modes.c
  * @brief          Implementazione gestione modalità operative ORIONE
  * @author         ORIONE Team
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "app_modes.h"
#include "app_config.h"
#include "app_comm.h"
#include "orione_sensors.h"
#include "orione_modem.h"
#include "orione_gnss.h"
#include "orione_camera.h"
#include "cmsis_os.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* Private defines -----------------------------------------------------------*/
#define GPS_MOTION_THRESHOLD    0.0001  // ~11 metri di movimento

/* Private variables ---------------------------------------------------------*/
static ModeContext_t g_mode_context = {
    .current_mode = SYSTEM_MODE_IDLE,
    .previous_mode = SYSTEM_MODE_IDLE,
    .low_power_enabled = false,
    .modem_powered = false,
    .sensors_active = true,
    .mode_changes = 0,
    .total_sends = 0,
    .last_mode_change_time = 0
};

static uint32_t g_system_start_time = 0;
static bool g_modes_initialized = false;

/* Private function prototypes -----------------------------------------------*/
static void modes_process_idle(void);
static void modes_process_viaggio(void);
static void modes_process_orario(void);
static void modes_process_vibrazioni(void);
static void modes_process_auto(void);
static bool modes_check_gps_motion(double lat1, double lon1, double lat2, double lon2);
static app_status_t modes_send_sensor_data(AlarmFlag_t flag);
static app_status_t modes_send_image_data(void);
static app_status_t modes_send_all_data(AlarmFlag_t flag);
static void modes_enter_low_power_internal(void);
static void modes_exit_low_power_internal(void);

/* Public functions ----------------------------------------------------------*/

/**
 * @brief Inizializza il modulo gestione modalità
 */
app_status_t MODES_Init(void)
{
    if (g_modes_initialized) {
        return APP_OK;
    }

    DEBUG_PRINT("MODES: Inizializzazione modulo modalità\n");

    // Reset contesto
    memset(&g_mode_context, 0, sizeof(ModeContext_t));
    g_mode_context.current_mode = SYSTEM_MODE_IDLE;
    g_mode_context.previous_mode = SYSTEM_MODE_IDLE;
    g_mode_context.sensors_active = true;

    // Salva tempo di avvio sistema
    g_system_start_time = HAL_GetTick();

    g_modes_initialized = true;

    DEBUG_PRINT("MODES: Inizializzazione completata\n");
    return APP_OK;
}

/**
 * @brief Task principale gestione modalità
 */
void MODES_Process(void)
{
    if (!g_modes_initialized) {
        return;
    }

    // Processa in base alla modalità corrente
    switch (g_mode_context.current_mode) {
        case SYSTEM_MODE_IDLE:
            modes_process_idle();
            break;

        case SYSTEM_MODE_VIAGGIO:
            modes_process_viaggio();
            break;

        case SYSTEM_MODE_ORARIO:
            modes_process_orario();
            break;

        case SYSTEM_MODE_VIBRAZIONI:
            modes_process_vibrazioni();
            break;

        case SYSTEM_MODE_AUTO:
            modes_process_auto();
            break;

        case SYSTEM_MODE_TEST:
        case SYSTEM_MODE_INSTALLATION:
            // Gestite altrove
            break;

        case SYSTEM_MODE_LOW_POWER:
            // In low power, solo controllo interrupt
            osDelay(1000);
            break;

        default:
            DEBUG_ERROR("MODES: Modalità sconosciuta %d\n", g_mode_context.current_mode);
            break;
    }
}

/**
 * @brief Cambia modalità operativa
 */
app_status_t MODES_SetMode(SystemMode_t new_mode)
{
    if (new_mode == g_mode_context.current_mode) {
        return APP_OK;
    }

    DEBUG_PRINT("MODES: Cambio modalità da %s a %s\n",
                MODES_GetModeName(g_mode_context.current_mode),
                MODES_GetModeName(new_mode));

    // Salva modalità precedente
    g_mode_context.previous_mode = g_mode_context.current_mode;

    // Cleanup modalità precedente
    switch (g_mode_context.current_mode) {
        case SYSTEM_MODE_VIAGGIO:
            // Se ci sono posizioni GPS da inviare, inviale
            if (g_mode_context.mode_data.viaggio.gps_buffer.count > 0) {
                COMM_SendGpsTrack(g_system_config.device_id,
                                 &g_mode_context.mode_data.viaggio.gps_buffer, NULL);
                g_mode_context.mode_data.viaggio.gps_buffer.count = 0;
            }
            break;

        case SYSTEM_MODE_LOW_POWER:
            modes_exit_low_power_internal();
            break;

        default:
            break;
    }

    // Inizializza nuova modalità
    switch (new_mode) {
        case SYSTEM_MODE_VIAGGIO:
            memset(&g_mode_context.mode_data.viaggio, 0, sizeof(ViaggioState_t));
            g_mode_context.mode_data.viaggio.last_motion_time = HAL_GetTick();
            // Invia lettura sensori all'attivazione
            modes_send_sensor_data(ALARM_NONE);
            break;

        case SYSTEM_MODE_ORARIO:
            memset(&g_mode_context.mode_data.orario, 0, sizeof(OrarioState_t));
            // Calcola prossimo invio
            if (g_mode_context.mode_data.orario.schedule_active) {
                // TODO: Calcolare prossimo orario basato su RTC
                g_mode_context.mode_data.orario.next_send_time =
                    HAL_GetTick() + MODE_SCHEDULE_INTERVAL_MS;
            }
            modes_enter_low_power_internal();
            break;

        case SYSTEM_MODE_VIBRAZIONI:
            memset(&g_mode_context.mode_data.vibrazioni, 0, sizeof(VibrazioniState_t));
            g_mode_context.mode_data.vibrazioni.vibration_timer_start = HAL_GetTick();
            g_mode_context.mode_data.vibrazioni.no_vibration_timer_start = HAL_GetTick();
            break;

        case SYSTEM_MODE_AUTO:
            memset(&g_mode_context.mode_data.auto_mode, 0, sizeof(AutoState_t));
            g_mode_context.mode_data.auto_mode.send_window_start = HAL_GetTick();
            g_mode_context.mode_data.auto_mode.vibration_timer_start = HAL_GetTick();
            g_mode_context.mode_data.auto_mode.no_activity_timer_start = HAL_GetTick();
            break;

        case SYSTEM_MODE_LOW_POWER:
            modes_enter_low_power_internal();
            break;

        case SYSTEM_MODE_IDLE:
            MODES_ResetAllTimers();
            break;

        default:
            break;
    }

    // Aggiorna modalità corrente
    g_mode_context.current_mode = new_mode;
    g_mode_context.mode_changes++;
    g_mode_context.last_mode_change_time = HAL_GetTick();

    return APP_OK;
}

/**
 * @brief Ottiene modalità corrente
 */
SystemMode_t MODES_GetCurrentMode(void)
{
    return g_mode_context.current_mode;
}

/**
 * @brief Ottiene stringa descrittiva modalità
 */
const char* MODES_GetModeName(SystemMode_t mode)
{
    switch (mode) {
        case SYSTEM_MODE_IDLE:         return "IDLE";
        case SYSTEM_MODE_VIAGGIO:      return "VIAGGIO";
        case SYSTEM_MODE_ORARIO:       return "ORARIO";
        case SYSTEM_MODE_VIBRAZIONI:   return "VIBRAZIONI";
        case SYSTEM_MODE_AUTO:         return "AUTO";
        case SYSTEM_MODE_TEST:         return "TEST";
        case SYSTEM_MODE_INSTALLATION: return "INSTALLAZIONE";
        case SYSTEM_MODE_LOW_POWER:    return "LOW_POWER";
        default:                       return "SCONOSCIUTA";
    }
}

/**
 * @brief Processa evento inclinazione
 */
void MODES_ProcessTiltEvent(float tilt_x, float tilt_y)
{
    float tilt_magnitude = sqrtf(tilt_x * tilt_x + tilt_y * tilt_y);

    // Aggiorna valori
    g_mode_context.alarms.last_tilt_x = tilt_x;
    g_mode_context.alarms.last_tilt_y = tilt_y;

    // Verifica soglie allarme
    if (tilt_magnitude > MODE_TILT_THRESHOLD_HIGH) {
        if (!g_mode_context.alarms.tilt_alarm_active) {
            // Attivazione allarme inclinazione
            DEBUG_PRINT("MODES: ALLARME_INCLINAZIONE_ON (%.1f°)\n", tilt_magnitude);
            g_mode_context.alarms.tilt_alarm_active = true;
            g_mode_context.alarms.tilt_alarm_time = HAL_GetTick();

            // Invia dati con flag allarme
            modes_send_all_data(ALARM_FLAG_TILT_ON);

            // Se in IDLE, passa in modalità VIAGGIO
            if (g_mode_context.current_mode == SYSTEM_MODE_IDLE ||
                g_mode_context.current_mode == SYSTEM_MODE_LOW_POWER) {
                MODES_SetMode(SYSTEM_MODE_VIAGGIO);
            }
        }
    } else if (tilt_magnitude < MODE_TILT_THRESHOLD_LOW) {
        if (g_mode_context.alarms.tilt_alarm_active) {
            // Disattivazione allarme inclinazione
            DEBUG_PRINT("MODES: ALLARME_INCLINAZIONE_OFF (%.1f°)\n", tilt_magnitude);
            g_mode_context.alarms.tilt_alarm_active = false;

            // Invia dati con flag allarme off
            modes_send_all_data(ALARM_FLAG_TILT_OFF);
        }
    }
}

/**
 * @brief Processa evento temperatura
 */
void MODES_ProcessTemperatureEvent(float temperature)
{
    g_mode_context.alarms.last_temperature = temperature;

    // Verifica soglie allarme con isteresi
    if (temperature > MODE_TEMP_THRESHOLD_HIGH) {
        if (!g_mode_context.alarms.temp_alarm_active) {
            // Attivazione allarme temperatura
            DEBUG_PRINT("MODES: ALLARME_TEMPERATURA_ON (%.1f°C)\n", temperature);
            g_mode_context.alarms.temp_alarm_active = true;
            g_mode_context.alarms.temp_alarm_time = HAL_GetTick();

            // Invia dati con flag allarme
            modes_send_all_data(ALARM_FLAG_TEMP_ON);
        }
    } else if (temperature < MODE_TEMP_THRESHOLD_LOW) {
        if (g_mode_context.alarms.temp_alarm_active) {
            // Disattivazione allarme temperatura
            DEBUG_PRINT("MODES: ALLARME_TEMPERATURA_OFF (%.1f°C)\n", temperature);
            g_mode_context.alarms.temp_alarm_active = false;

            // Invia dati con flag allarme off
            modes_send_all_data(ALARM_FLAG_TEMP_OFF);
        }
    }
}

/**
 * @brief Processa evento vibrazione
 */
void MODES_ProcessVibrationEvent(float acceleration)
{
    uint32_t now = HAL_GetTick();

    switch (g_mode_context.current_mode) {
        case SYSTEM_MODE_VIBRAZIONI:
            g_mode_context.mode_data.vibrazioni.last_vibration_time = now;
            g_mode_context.mode_data.vibrazioni.vibration_timer_start = now;
            g_mode_context.mode_data.vibrazioni.vibration_detected = true;
            DEBUG_PRINT("MODES: Vibrazione rilevata, reset timer 90 minuti\n");
            break;

        case SYSTEM_MODE_AUTO:
            g_mode_context.mode_data.auto_mode.vibration_timer_start = now;
            DEBUG_PRINT("MODES: Vibrazione rilevata in AUTO, reset timer\n");
            break;

        case SYSTEM_MODE_IDLE:
        case SYSTEM_MODE_ORARIO:
            // Potenziale passaggio a modalità VIBRAZIONI o AUTO
            DEBUG_PRINT("MODES: Vibrazione rilevata, valutazione cambio modalità\n");
            // La logica specifica dipende dai requisiti
            break;

        default:
            break;
    }
}

/**
 * @brief Processa posizione GPS
 */
void MODES_ProcessGpsPosition(double latitude, double longitude, uint8_t fix)
{
    if (g_mode_context.current_mode != SYSTEM_MODE_VIAGGIO) {
        return;
    }

    ViaggioState_t *viaggio = &g_mode_context.mode_data.viaggio;
    uint32_t now = HAL_GetTick();

    // Verifica se è tempo di campionare
    if ((now - viaggio->last_gps_sample_time) >= MODE_GPS_SAMPLE_INTERVAL_MS) {
        // Aggiungi posizione al buffer
        if (viaggio->gps_buffer.count < MODE_GPS_POSITIONS_TO_SEND) {
            GpsPosition_t *pos = &viaggio->gps_buffer.positions[viaggio->gps_buffer.next_index];
            pos->latitude = latitude;
            pos->longitude = longitude;
            pos->timestamp = now / 1000;  // Converti in secondi

            viaggio->gps_buffer.next_index = (viaggio->gps_buffer.next_index + 1) % MODE_GPS_POSITIONS_TO_SEND;
            if (viaggio->gps_buffer.count < MODE_GPS_POSITIONS_TO_SEND) {
                viaggio->gps_buffer.count++;
            }

            DEBUG_PRINT("MODES: GPS salvato [%d/%d]: %.6f, %.6f\n",
                       viaggio->gps_buffer.count, MODE_GPS_POSITIONS_TO_SEND,
                       latitude, longitude);
        }

        // Verifica movimento
        if (modes_check_gps_motion(latitude, longitude,
                                   viaggio->last_latitude, viaggio->last_longitude)) {
            viaggio->last_motion_time = now;
            viaggio->motion_detected = true;
        }

        viaggio->last_latitude = latitude;
        viaggio->last_longitude = longitude;
        viaggio->last_gps_sample_time = now;

        // Se buffer pieno, invia
        if (viaggio->gps_buffer.count >= MODE_GPS_POSITIONS_TO_SEND) {
            DEBUG_PRINT("MODES: Invio %d posizioni GPS\n", viaggio->gps_buffer.count);
            COMM_SendGpsTrack(g_system_config.device_id, &viaggio->gps_buffer, NULL);
            viaggio->gps_buffer.count = 0;
            viaggio->gps_buffer.next_index = 0;
        }
    }

    // Verifica timeout no-motion
    if ((now - viaggio->last_motion_time) > MODE_GPS_NO_MOTION_TIMEOUT_MS) {
        DEBUG_PRINT("MODES: Nessun movimento per 20 minuti, passaggio a ORARIO\n");

        // Invia posizioni rimanenti
        if (viaggio->gps_buffer.count > 0) {
            COMM_SendGpsTrack(g_system_config.device_id, &viaggio->gps_buffer, NULL);
        }

        // Passa a modalità ORARIO
        MODES_SetMode(SYSTEM_MODE_ORARIO);
    }
}

/**
 * @brief Imposta orario invio programmato
 */
app_status_t MODES_SetScheduleTime(uint8_t hour, uint8_t minute)
{
    if (hour > 23 || minute > 59) {
        return APP_ERROR_INVALID_PARAM;
    }

    g_mode_context.mode_data.orario.send_hour = hour;
    g_mode_context.mode_data.orario.send_minute = minute;
    g_mode_context.mode_data.orario.schedule_active = true;

    DEBUG_PRINT("MODES: Orario invio impostato: %02d:%02d\n", hour, minute);

    // TODO: Calcolare prossimo invio basato su RTC

    return APP_OK;
}

/**
 * @brief Forza invio immediato dati
 */
app_status_t MODES_ForceSendData(bool include_image)
{
	app_status_t status;

    if (include_image) {
        status = modes_send_all_data(ALARM_FLAG_NONE);
    } else {
        status = modes_send_sensor_data(ALARM_FLAG_NONE);
    }

    if (status == APP_OK) {
        g_mode_context.total_sends++;
    }

    return status;
}

/**
 * @brief Gestisce comando QUIT da debug
 */
void MODES_HandleQuitCommand(void)
{
    DEBUG_PRINT("MODES: Ricevuto comando QUIT, ritorno a IDLE\n");
    MODES_SetMode(SYSTEM_MODE_IDLE);
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Processa modalità IDLE
 */
static void modes_process_idle(void)
{
    // In IDLE non fa nulla, attende comandi dal menu
    osDelay(100);
}

/**
 * @brief Processa modalità VIAGGIO
 */
static void modes_process_viaggio(void)
{
    // Il GPS viene processato da ProcessGpsPosition()
    // Qui solo delay per non bloccare
    osDelay(1000);
}

/**
 * @brief Processa modalità ORARIO
 */
static void modes_process_orario(void)
{
    uint32_t now = HAL_GetTick();
    OrarioState_t *orario = &g_mode_context.mode_data.orario;

    if (orario->schedule_active && now >= orario->next_send_time) {
        DEBUG_PRINT("MODES: Invio programmato ORARIO\n");

        // Esce temporaneamente dal low power per inviare
        modes_exit_low_power_internal();

        // Invia dati e immagine
        modes_send_all_data(ALARM_FLAG_NONE);

        // Programma prossimo invio (24 ore dopo)
        orario->next_send_time = now + MODE_SCHEDULE_INTERVAL_MS;

        // Rientra in low power
        modes_enter_low_power_internal();
    }

    osDelay(60000);  // Check ogni minuto
}

/**
 * @brief Processa modalità VIBRAZIONI
 */
static void modes_process_vibrazioni(void)
{
    uint32_t now = HAL_GetTick();
    VibrazioniState_t *vibr = &g_mode_context.mode_data.vibrazioni;

    // Timer 90 minuti senza vibrazioni
    if ((now - vibr->vibration_timer_start) >= MODE_VIBRATION_TIMEOUT_MS) {
        DEBUG_PRINT("MODES: 90 minuti senza vibrazioni, invio dati\n");
        modes_send_all_data(ALARM_FLAG_NONE);
        vibr->vibration_timer_start = now;
    }

    // Timer 48 ore
    if ((now - vibr->no_vibration_timer_start) >= MODE_VIBRATION_48H_TIMEOUT_MS) {
        DEBUG_PRINT("MODES: 48 ore scadute, passaggio a ORARIO\n");
        modes_send_all_data(ALARM_FLAG_NONE);
        MODES_SetMode(SYSTEM_MODE_ORARIO);
    }

    osDelay(1000);
}

/**
 * @brief Processa modalità AUTO
 */
static void modes_process_auto(void)
{
    uint32_t now = HAL_GetTick();
    AutoState_t *auto_mode = &g_mode_context.mode_data.auto_mode;

    // Verifica lockout attivo
    if (auto_mode->lockout_active && now >= auto_mode->lockout_end_time) {
        auto_mode->lockout_active = false;
        DEBUG_PRINT("MODES: Fine lockout 48 ore\n");
    }

    // Timer 90 minuti senza vibrazioni
    if ((now - auto_mode->vibration_timer_start) >= MODE_VIBRATION_TIMEOUT_MS) {
        DEBUG_PRINT("MODES: AUTO - 90 minuti senza vibrazioni, invio dati\n");
        modes_send_all_data(ALARM_FLAG_NONE);

        auto_mode->last_send_time = now;
        auto_mode->send_count++;
        auto_mode->vibration_timer_start = now;

        // Verifica 3 invii in 8 ore
        if ((now - auto_mode->send_window_start) <= MODE_AUTO_SEND_WINDOW_MS) {
            if (auto_mode->send_count >= MODE_AUTO_MAX_SENDS) {
                DEBUG_PRINT("MODES: 3 invii in 8 ore, passaggio a ORARIO con lockout 48h\n");
                auto_mode->lockout_active = true;
                auto_mode->lockout_end_time = now + MODE_VIBRATION_48H_TIMEOUT_MS;
                MODES_SetMode(SYSTEM_MODE_ORARIO);
                return;
            }
        } else {
            // Reset finestra 8 ore
            auto_mode->send_window_start = now;
            auto_mode->send_count = 1;
        }
    }

    // Timer 48 ore senza invii
    if ((now - auto_mode->no_activity_timer_start) >= MODE_VIBRATION_48H_TIMEOUT_MS) {
        if (auto_mode->send_count < MODE_AUTO_MAX_SENDS) {
            DEBUG_PRINT("MODES: 48 ore senza 3 invii, passaggio a ORARIO\n");
            MODES_SetMode(SYSTEM_MODE_ORARIO);
        }
    }

    osDelay(1000);
}

/**
 * @brief Verifica movimento GPS
 */
static bool modes_check_gps_motion(double lat1, double lon1, double lat2, double lon2)
{
    double dlat = fabs(lat1 - lat2);
    double dlon = fabs(lon1 - lon2);

    return (dlat > GPS_MOTION_THRESHOLD || dlon > GPS_MOTION_THRESHOLD);
}

/**
 * @brief Invia dati sensori
 */
static app_status_t modes_send_sensor_data(alarm_type_t flag)
{
    SensorData_t sensor_data;
    SensorReadings_t readings;
    GnssData_t gnss;

    // Leggi sensori
    if (SENSORS_ReadAll(&readings) != SENSOR_OK) {
        DEBUG_ERROR("MODES: Errore lettura sensori\n");
        return APP_ERROR_HARDWARE;
    }

    // Leggi GPS
    if (GNSS_GetPosition(&gnss) != GNSS_OK) {
        // GPS potrebbe non avere fix, continua comunque
        gnss.latitude = 0.0;
        gnss.longitude = 0.0;
        gnss.fix_status = 0;
    }

    // Prepara dati
    strncpy(sensor_data.device_id, g_system_config.device_id, sizeof(sensor_data.device_id));
    sensor_data.tilt_x = readings.tilt_x;
    sensor_data.tilt_y = readings.tilt_y;
    sensor_data.temperature = readings.temperature;
    sensor_data.latitude = gnss.latitude;
    sensor_data.longitude = gnss.longitude;
    sensor_data.gps_fix = gnss.fix_status;
    sensor_data.flag = flag;

    // Invia
    HttpResult_t result = COMM_SendSensorData(&sensor_data, NULL);

    if (result == HTTP_RESULT_OK) {
        DEBUG_PRINT("MODES: Dati sensori inviati con successo\n");
        return APP_OK;
    } else {
        DEBUG_ERROR("MODES: Errore invio dati: %s\n", COMM_GetResultString(result));
        return APP_ERROR_COMM;
    }
}

/**
 * @brief Invia immagine
 */
static app_status_t modes_send_image_data(void)
{
    uint8_t *image_buffer;
    uint32_t image_size;

    // Cattura immagine
    if (CAMERA_CaptureImage(&image_buffer, &image_size) != CAMERA_OK) {
        DEBUG_ERROR("MODES: Errore cattura immagine\n");
        return APP_ERROR_HARDWARE;
    }

    // Invia
    HttpResult_t result = COMM_SendImage(g_system_config.device_id,
                                         image_buffer, image_size, NULL);

    // Libera buffer
    CAMERA_ReleaseBuffer(image_buffer);

    if (result == HTTP_RESULT_OK) {
        DEBUG_PRINT("MODES: Immagine inviata con successo\n");
        return APP_OK;
    } else {
        DEBUG_ERROR("MODES: Errore invio immagine: %s\n", COMM_GetResultString(result));
        return APP_ERROR_COMM;
    }
}

/**
 * @brief Invia tutti i dati (sensori + immagine)
 */
static app_status_t modes_send_all_data(AlarmFlag_t flag)
{
	app_status_t status;

    // Accendi modem se spento
    if (!g_mode_context.modem_powered) {
        MODEM_PowerOn();
        g_mode_context.modem_powered = true;
        osDelay(5000);  // Attendi inizializzazione
    }

    // Invia dati sensori
    status = modes_send_sensor_data(flag);
    if (status != APP_OK) {
        DEBUG_ERROR("MODES: Fallito invio sensori\n");
    }

    // Invia immagine
    status = modes_send_image_data();
    if (status != APP_OK) {
        DEBUG_ERROR("MODES: Fallito invio immagine\n");
    }

    g_mode_context.total_sends++;

    // Spegni modem se in modalità low power
    if (g_mode_context.low_power_enabled) {
        MODEM_PowerOff();
        g_mode_context.modem_powered = false;
    }

    return APP_OK;
}

/**
 * @brief Entra in modalità basso consumo
 */
static void modes_enter_low_power_internal(void)
{
    DEBUG_PRINT("MODES: Entrata in basso consumo\n");

    g_mode_context.low_power_enabled = true;

    // Spegni modem
    if (g_mode_context.modem_powered) {
        MODEM_PowerOff();
        g_mode_context.modem_powered = false;
    }

    // Configura sensori per interrupt only
    SENSORS_ConfigureForInterrupt();

    // TODO: Configurare MCU per low power
}

/**
 * @brief Esce dalla modalità basso consumo
 */
static void modes_exit_low_power_internal(void)
{
    DEBUG_PRINT("MODES: Uscita da basso consumo\n");

    g_mode_context.low_power_enabled = false;

    // Riattiva sensori
    SENSORS_ConfigureNormal();

    // Il modem viene acceso quando necessario
}

/* Public utility functions --------------------------------------------------*/

void MODES_EnterLowPower(void)
{
    modes_enter_low_power_internal();
}

void MODES_ExitLowPower(void)
{
    modes_exit_low_power_internal();
}

void MODES_ResetAllTimers(void)
{
    memset(&g_mode_context.mode_data, 0, sizeof(g_mode_context.mode_data));
    DEBUG_PRINT("MODES: Tutti i timer resettati\n");
}

void MODES_GetAlarmState(AlarmState_t *state)
{
    if (state) {
        memcpy(state, &g_mode_context.alarms, sizeof(AlarmState_t));
    }
}

const ModeContext_t* MODES_GetContext(void)
{
    return &g_mode_context;
}

bool MODES_IsDataSendRequired(void)
{
    // Logica per determinare se è necessario un invio
    return false;  // TODO: Implementare logica
}

void MODES_GetStatistics(uint32_t *mode_changes, uint32_t *total_sends, uint32_t *uptime_ms)
{
    if (mode_changes) *mode_changes = g_mode_context.mode_changes;
    if (total_sends) *total_sends = g_mode_context.total_sends;
    if (uptime_ms) *uptime_ms = HAL_GetTick() - g_system_start_time;
}
