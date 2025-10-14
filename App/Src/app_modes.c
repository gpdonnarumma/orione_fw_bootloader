/**
  ******************************************************************************
  * @file           app_modes.c
  * @brief          Implementazione gestione modalità operative ORIONE
  * @author         ORIONE Team
  * @version        2.0
  * @date           2024
  ******************************************************************************
  */

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include "app_modes.h"
#include "orione_hal.h"
#include "orione_sensors.h"
#include "orione_gnss.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

/* -------------------------------------------------------------------------- */
/* Private defines                                                            */
/* -------------------------------------------------------------------------- */

/* Timer in millisecondi (usa macro da app_config.h) */
#define TIMER_5_MIN_MS          MINUTES_TO_MS(5)
#define TIMER_20_MIN_MS         MINUTES_TO_MS(20)
#define TIMER_90_MIN_MS         MINUTES_TO_MS(90)
#define TIMER_8_HOURS_MS        HOURS_TO_MS(8)
#define TIMER_24_HOURS_MS       HOURS_TO_MS(24)
#define TIMER_48_HOURS_MS       HOURS_TO_MS(48)

/* Calcolo distanza GPS per rilevamento movimento */
#define GPS_NO_MOVE_METERS      10.0f
#define EARTH_RADIUS_M          6371000.0

/* -------------------------------------------------------------------------- */
/* Private types                                                              */
/* -------------------------------------------------------------------------- */

/**
 * @brief Stato interno modalità VIAGGIO
 */
typedef struct {
    gps_buffer_t buffer;                  /* Buffer posizioni GPS */
    uint32_t last_gps_time;               /* Ultimo campionamento GPS */
    uint32_t no_movement_start;           /* Inizio periodo senza movimento */
    gps_position_t last_position;         /* Ultima posizione per confronto */
    bool has_last_position;               /* Flag posizione valida */
} viaggio_state_t;

/**
 * @brief Stato interno modalità ORARIO
 */
typedef struct {
    uint8_t send_hour;                    /* Ora invio (0-23) */
    uint8_t send_minute;                  /* Minuto invio (0-59) */
    uint32_t last_send_time;              /* Ultimo invio effettuato */
    bool sent_today;                      /* Flag invio giornaliero */
} orario_state_t;

/**
 * @brief Stato interno modalità VIBRAZIONI
 */
typedef struct {
    uint32_t timer_90min_start;           /* Start timer 90 minuti */
    uint32_t timer_48h_start;             /* Start timer 48 ore */
    uint32_t last_vibration_time;         /* Ultima vibrazione rilevata */
    bool vibration_detected;              /* Flag per vibrazione */
} vibration_state_t;

/**
 * @brief Stato interno modalità AUTO
 */
typedef struct {
    uint32_t timer_90min_start;           /* Start timer 90 minuti */
    uint32_t timer_48h_start;             /* Start timer 48 ore */
    uint32_t first_send_time;             /* Primo invio finestra 8h */
    uint8_t send_count_8h;                /* Contatore invii in 8h */
    uint32_t lock_until;                  /* Lock modalità fino a questo tempo */
    bool locked_to_orario;                /* Lock a ORARIO per 48h */
} auto_state_t;

/* -------------------------------------------------------------------------- */
/* Private variables                                                          */
/* -------------------------------------------------------------------------- */

/* Stato corrente */
static operation_mode_t current_mode = MODE_IDLE;
static alarm_type_t current_alarm = ALARM_NONE;

/* Stati specifici per modalità */
static viaggio_state_t viaggio_state;
static orario_state_t orario_state;
static vibration_state_t vibration_state;
static auto_state_t auto_state;

/* Ultima lettura sensori per confronti */
static sensor_data_t last_sensors;
static bool has_sensor_data = false;

/* Flag controllo risorse */
static bool modem_active = false;
static bool gps_active = false;

/* -------------------------------------------------------------------------- */
/* Private function prototypes                                                */
/* -------------------------------------------------------------------------- */

static mode_action_t process_idle(uint32_t tick_ms);
static mode_action_t process_viaggio(uint32_t tick_ms);
static mode_action_t process_orario(uint32_t tick_ms);
static mode_action_t process_vibration(uint32_t tick_ms);
static mode_action_t process_auto(uint32_t tick_ms);
static mode_action_t check_alarms(sensor_data_t *data);
static void enter_mode(operation_mode_t new_mode, uint32_t tick_ms);
static void exit_mode(operation_mode_t old_mode);
static bool detect_vibration(const sensor_data_t *data);
static float calculate_tilt_angle(const accel_data_t *accel);
static float gps_distance_meters(double lat1, double lon1, double lat2, double lon2);

/* -------------------------------------------------------------------------- */
/* Public functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo modalità
 */
app_status_t MODES_Init(void)
{
    /* Reset stati */
    memset(&viaggio_state, 0, sizeof(viaggio_state));
    memset(&orario_state, 0, sizeof(orario_state));
    memset(&vibration_state, 0, sizeof(vibration_state));
    memset(&auto_state, 0, sizeof(auto_state));

    /* Configurazione default orario */
    orario_state.send_hour = DEFAULT_SEND_HOUR;
    orario_state.send_minute = DEFAULT_SEND_MINUTE;

    /* Stato iniziale */
    current_mode = MODE_IDLE;
    current_alarm = ALARM_NONE;
    has_sensor_data = false;
    modem_active = false;
    gps_active = false;

    Orion_Debug_Print("[MODES] Module initialized\r\n");
    return APP_OK;
}

/**
 * @brief Processa la modalità corrente
 */
mode_action_t MODES_Process(uint32_t tick_ms)
{
    mode_action_t action = ACTION_NONE;

    /* Processa in base alla modalità corrente */
    switch (current_mode) {
        case MODE_IDLE:
            action = process_idle(tick_ms);
            break;

        case MODE_VIAGGIO:
            action = process_viaggio(tick_ms);
            break;

        case MODE_ORARIO:
            action = process_orario(tick_ms);
            break;

        case MODE_VIBRAZIONI:
            action = process_vibration(tick_ms);
            break;

        case MODE_AUTO:
            action = process_auto(tick_ms);
            break;

        default:
            break;
    }

    return action;
}

/**
 * @brief Gestisce evento dai sensori
 */
mode_action_t MODES_HandleSensorData(const sensor_data_t *data)
{
    if (!data) {
        return ACTION_NONE;
    }

    mode_action_t action = ACTION_NONE;

    /* Salva ultima lettura */
    memcpy(&last_sensors, data, sizeof(sensor_data_t));
    has_sensor_data = true;

    /* Verifica allarmi (hanno priorità) - passa una copia modificabile */
    sensor_data_t temp_data = *data;
    action = check_alarms(&temp_data);
    if (action != ACTION_NONE) {
        return action;
    }

    /* Calcola inclinazione usando i dati corretti dell'accelerometro */
    float tilt = calculate_tilt_angle(&data->accel);

    /* Transizione a VIAGGIO se inclinazione > 20° e non in allarme */
    if (current_mode != MODE_VIAGGIO && tilt > TILT_THRESHOLD_HIGH) {
        Orion_Debug_Print("[MODES] Tilt %.1f° > threshold, entering VIAGGIO\r\n", tilt);
        MODES_SetMode(MODE_VIAGGIO);
        return ACTION_SEND_SENSORS;
    }

    /* Rileva vibrazioni per modalità VIBRAZIONI/AUTO */
    if (detect_vibration(data)) {
        uint32_t now = Orion_GetTick();

        if (current_mode == MODE_VIBRAZIONI) {
            /* Reset timer 90 minuti */
            vibration_state.timer_90min_start = now;
            vibration_state.last_vibration_time = now;
            vibration_state.vibration_detected = true;
            Orion_Debug_Print("[MODES] Vibration detected, reset 90min timer\r\n");

        } else if (current_mode == MODE_AUTO) {
            /* Reset timer 90 minuti */
            auto_state.timer_90min_start = now;
            Orion_Debug_Print("[MODES] Vibration detected, reset 90min timer\r\n");

        } else if (current_mode == MODE_IDLE || current_mode == MODE_ORARIO) {
            /* Transizione a VIBRAZIONI o AUTO se non bloccato */
            if (!auto_state.locked_to_orario || now > auto_state.lock_until) {
                /* Per semplicità, usiamo VIBRAZIONI come default */
                Orion_Debug_Print("[MODES] Vibration detected, entering VIBRAZIONI\r\n");
                MODES_SetMode(MODE_VIBRAZIONI);
            }
        }
    }

    return ACTION_NONE;
}

/**
 * @brief Gestisce evento GPS
 */
mode_action_t MODES_HandleGpsData(const gps_position_t *position)
{
    if (!position || current_mode != MODE_VIAGGIO) {
        return ACTION_NONE;
    }

    uint32_t now = Orion_GetTick();

    /* Aggiungi posizione al buffer se è ora */
    if (now - viaggio_state.last_gps_time >= TIMER_5_MIN_MS) {
        /* Aggiungi al buffer circolare */
        uint8_t idx = viaggio_state.buffer.write_index;
        viaggio_state.buffer.positions[idx] = *position;
        viaggio_state.buffer.write_index = (idx + 1) % 12;

        if (viaggio_state.buffer.count < 12) {
            viaggio_state.buffer.count++;
        }

        viaggio_state.last_gps_time = now;
        Orion_Debug_Print("[MODES] GPS position added to buffer (%u positions)\r\n",
                          viaggio_state.buffer.count);

        /* Verifica movimento */
        if (viaggio_state.has_last_position) {
            float distance = gps_distance_meters(
                viaggio_state.last_position.latitude,
                viaggio_state.last_position.longitude,
                position->latitude,
                position->longitude
            );

            if (distance < GPS_NO_MOVE_METERS) {
                /* Non si muove */
                if (viaggio_state.no_movement_start == 0) {
                    viaggio_state.no_movement_start = now;
                } else if (now - viaggio_state.no_movement_start >= TIMER_20_MIN_MS) {
                    /* 20 minuti senza movimento */
                    Orion_Debug_Print("[MODES] No movement for 20min, sending track and switching to ORARIO\r\n");
                    viaggio_state.has_last_position = false;
                    MODES_SetMode(MODE_ORARIO);
                    return ACTION_SEND_GPS_TRACK;
                }
            } else {
                /* Si muove, reset timer */
                viaggio_state.no_movement_start = 0;
            }
        }

        /* Salva posizione per confronto */
        viaggio_state.last_position = *position;
        viaggio_state.has_last_position = true;

        /* Se buffer pieno (12 posizioni), invia */
        if (viaggio_state.buffer.count >= 12) {
            Orion_Debug_Print("[MODES] GPS buffer full, sending track\r\n");
            return ACTION_SEND_GPS_TRACK;
        }
    }

    return ACTION_NONE;
}

/**
 * @brief Cambia modalità operativa
 */
app_status_t MODES_SetMode(operation_mode_t new_mode)
{
    if (new_mode == current_mode) {
        return APP_OK;
    }

    /* Verifica transizioni permesse */
    if (auto_state.locked_to_orario && new_mode == MODE_VIBRAZIONI) {
        Orion_Debug_Print("[MODES] Cannot enter VIBRAZIONI, locked to ORARIO for 48h\r\n");
        return APP_BUSY;
    }

    uint32_t now = Orion_GetTick();

    Orion_Debug_Print("[MODES] Mode change: %s -> %s\r\n",
                      MODES_GetModeName(current_mode),
                      MODES_GetModeName(new_mode));

    /* Esci dalla modalità corrente */
    exit_mode(current_mode);

    /* Entra nella nuova modalità */
    enter_mode(new_mode, now);

    current_mode = new_mode;
    return APP_OK;
}

/**
 * @brief Ottiene modalità corrente
 */
operation_mode_t MODES_GetCurrentMode(void)
{
    return current_mode;
}

/**
 * @brief Ottiene stato dettagliato
 */
app_status_t MODES_GetStatus(mode_status_t *status)
{
    if (!status) {
        return APP_INVALID_PARAM;
    }

    status->current_mode = current_mode;
    status->active_alarm = current_alarm;
    status->modem_required = modem_active;
    status->gps_required = gps_active;
    status->gps_positions_count = viaggio_state.buffer.count;
    status->auto_send_count = auto_state.send_count_8h;

    /* Calcola prossima azione in base alla modalità */
    //uint32_t now = Orion_GetTick();
    status->next_action_time = 0;

    switch (current_mode) {
        case MODE_VIAGGIO:
            status->next_action_time = viaggio_state.last_gps_time + TIMER_5_MIN_MS;
            break;
        case MODE_ORARIO:
            /* TODO: Calcola prossimo orario programmato quando RTC disponibile */
            break;
        case MODE_VIBRAZIONI:
            status->next_action_time = vibration_state.timer_90min_start + TIMER_90_MIN_MS;
            break;
        case MODE_AUTO:
            status->next_action_time = auto_state.timer_90min_start + TIMER_90_MIN_MS;
            break;
        default:
            break;
    }

    return APP_OK;
}

/**
 * @brief Configura orario per modalità ORARIO
 */
app_status_t MODES_SetSchedule(uint8_t hour, uint8_t minute)
{
    if (hour > 23 || minute > 59) {
        return APP_INVALID_PARAM;
    }

    orario_state.send_hour = hour;
    orario_state.send_minute = minute;
    orario_state.sent_today = false;

    Orion_Debug_Print("[MODES] Schedule set to %02u:%02u\r\n", hour, minute);
    return APP_OK;
}

/**
 * @brief Notifica completamento azione
 */
void MODES_ActionComplete(mode_action_t action, bool success)
{
    uint32_t now = Orion_GetTick();

    if (!success) {
        Orion_Debug_Print("[MODES] Action %s failed\r\n", MODES_GetActionName(action));
        return;
    }

    /* Gestisci completamento in base alla modalità */
    switch (current_mode) {
        case MODE_VIAGGIO:
            if (action == ACTION_SEND_GPS_TRACK) {
                /* Svuota buffer */
                viaggio_state.buffer.count = 0;
                viaggio_state.buffer.write_index = 0;
                Orion_Debug_Print("[MODES] GPS track sent, buffer cleared\r\n");
            }
            break;

        case MODE_ORARIO:
            if (action == ACTION_SEND_ALL) {
                orario_state.last_send_time = now;
                orario_state.sent_today = true;
                Orion_Debug_Print("[MODES] Scheduled send completed\r\n");
            }
            break;

        case MODE_VIBRAZIONI:
            if (action == ACTION_SEND_ALL) {
                /* Reset timer */
                vibration_state.timer_90min_start = now;
                Orion_Debug_Print("[MODES] Vibration send completed, timer reset\r\n");
            }
            break;

        case MODE_AUTO:
            if (action == ACTION_SEND_ALL) {
                /* Incrementa contatore e gestisci logica 3 invii in 8 ore */
                if (auto_state.send_count_8h == 0) {
                    auto_state.first_send_time = now;
                }
                auto_state.send_count_8h++;
                auto_state.timer_90min_start = now;

                Orion_Debug_Print("[MODES] AUTO send %u/3 in window\r\n",
                                  auto_state.send_count_8h);

                if (auto_state.send_count_8h >= MODE_AUTO_MAX_SENDS) {
                    /* 3 invii in 8 ore, blocca a ORARIO per 48h */
                    Orion_Debug_Print("[MODES] 3 sends in 8h, locking to ORARIO for 48h\r\n");
                    auto_state.locked_to_orario = true;
                    auto_state.lock_until = now + TIMER_48_HOURS_MS;
                    MODES_SetMode(MODE_ORARIO);
                }
            }
            break;

        default:
            break;
    }
}

/**
 * @brief Ottiene buffer posizioni GPS
 */
app_status_t MODES_GetGpsBuffer(gps_buffer_t *buffer)
{
    if (!buffer) {
        return APP_INVALID_PARAM;
    }

    if (viaggio_state.buffer.count == 0) {
        return APP_NOT_READY;
    }

    /* Copia buffer */
    memcpy(buffer, &viaggio_state.buffer, sizeof(gps_buffer_t));
    return APP_OK;
}

/**
 * @brief Reset modalità a IDLE
 */
void MODES_Reset(void)
{
    Orion_Debug_Print("[MODES] Reset to IDLE (QUIT command)\r\n");

    /* Pulisci tutti i timer e stati */
    exit_mode(current_mode);

    /* Reset stati */
    memset(&viaggio_state, 0, sizeof(viaggio_state));
    memset(&vibration_state, 0, sizeof(vibration_state));
    memset(&auto_state, 0, sizeof(auto_state));
    orario_state.sent_today = false;

    current_mode = MODE_IDLE;
    current_alarm = ALARM_NONE;
}

/**
 * @brief Ottiene nome modalità per debug
 */
const char* MODES_GetModeName(operation_mode_t mode)
{
    switch (mode) {
        case MODE_IDLE:       return "IDLE";
        case MODE_VIAGGIO:    return "VIAGGIO";
        case MODE_ORARIO:     return "ORARIO";
        case MODE_VIBRAZIONI: return "VIBRAZIONI";
        case MODE_AUTO:       return "AUTO";
        default:              return "UNKNOWN";
    }
}

/**
 * @brief Ottiene nome azione per debug
 */
const char* MODES_GetActionName(mode_action_t action)
{
    switch (action) {
        case ACTION_NONE:              return "NONE";
        case ACTION_SEND_SENSORS:      return "SEND_SENSORS";
        case ACTION_SEND_IMAGE:        return "SEND_IMAGE";
        case ACTION_SEND_GPS_TRACK:    return "SEND_GPS_TRACK";
        case ACTION_SEND_ALL:          return "SEND_ALL";
        case ACTION_POWER_ON_MODEM:    return "POWER_ON_MODEM";
        case ACTION_POWER_OFF_MODEM:   return "POWER_OFF_MODEM";
        case ACTION_START_GPS:         return "START_GPS";
        case ACTION_STOP_GPS:          return "STOP_GPS";
        case ACTION_ENTER_LOW_POWER:   return "ENTER_LOW_POWER";
        default:                       return "UNKNOWN";
    }
}

/* -------------------------------------------------------------------------- */
/* Private functions - Processamento modalità                                */
/* -------------------------------------------------------------------------- */

/**
 * @brief Processa modalità IDLE
 */
static mode_action_t process_idle(uint32_t tick_ms)
{
    /* In IDLE non facciamo nulla, aspettiamo comandi dal menu */
    (void)tick_ms;
    return ACTION_NONE;
}

/**
 * @brief Processa modalità VIAGGIO
 */
static mode_action_t process_viaggio(uint32_t tick_ms)
{
    /* GPS viene gestito in HandleGpsData */
    (void)tick_ms;
    return ACTION_NONE;
}

/**
 * @brief Processa modalità ORARIO
 */
static mode_action_t process_orario(uint32_t tick_ms)
{
    /* TODO: Quando RTC sarà disponibile, usare ora reale */
    /* Per ora simuliamo con tick */
    uint32_t seconds_since_midnight = (tick_ms / 1000) % 86400;
    uint8_t current_hour = (seconds_since_midnight / 3600) % 24;
    uint8_t current_minute = (seconds_since_midnight / 60) % 60;

    /* Verifica se è ora di inviare */
    if (!orario_state.sent_today &&
        current_hour == orario_state.send_hour &&
        current_minute >= orario_state.send_minute) {

        Orion_Debug_Print("[MODES] Scheduled time reached %02u:%02u\r\n",
                          current_hour, current_minute);
        return ACTION_SEND_ALL;
    }

    /* Reset flag giornaliero a mezzanotte */
    if (current_hour == 0 && current_minute == 0) {
        orario_state.sent_today = false;
    }

    return ACTION_NONE;
}

/**
 * @brief Processa modalità VIBRAZIONI
 */
static mode_action_t process_vibration(uint32_t tick_ms)
{
    /* Timer 90 minuti */
    if (tick_ms - vibration_state.timer_90min_start >= TIMER_90_MIN_MS) {
        Orion_Debug_Print("[MODES] 90min timer expired, sending all\r\n");
        return ACTION_SEND_ALL;
    }

    /* Timer 48 ore */
    if (tick_ms - vibration_state.timer_48h_start >= TIMER_48_HOURS_MS) {
        Orion_Debug_Print("[MODES] 48h timer expired, sending all and switching to ORARIO\r\n");
        MODES_SetMode(MODE_ORARIO);
        return ACTION_SEND_ALL;
    }

    return ACTION_NONE;
}

/**
 * @brief Processa modalità AUTO
 */
static mode_action_t process_auto(uint32_t tick_ms)
{
    /* Verifica finestra 8 ore */
    if (auto_state.send_count_8h > 0 &&
        tick_ms - auto_state.first_send_time >= TIMER_8_HOURS_MS) {
        /* Finestra 8 ore scaduta, reset contatore */
        Orion_Debug_Print("[MODES] 8h window expired, reset counter\r\n");
        auto_state.send_count_8h = 0;
    }

    /* Timer 90 minuti */
    if (tick_ms - auto_state.timer_90min_start >= TIMER_90_MIN_MS) {
        Orion_Debug_Print("[MODES] AUTO 90min timer expired\r\n");
        return ACTION_SEND_ALL;
    }

    /* Timer 48 ore */
    if (tick_ms - auto_state.timer_48h_start >= TIMER_48_HOURS_MS) {
        if (auto_state.send_count_8h < MODE_AUTO_MAX_SENDS) {
            /* Non ha fatto 3 invii in 8 ore */
            Orion_Debug_Print("[MODES] 48h expired without 3 sends, switching to ORARIO\r\n");
            MODES_SetMode(MODE_ORARIO);
            return ACTION_SEND_ALL;
        }
    }

    return ACTION_NONE;
}

/* -------------------------------------------------------------------------- */
/* Private functions - Gestione allarmi                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief Verifica e gestisce allarmi
 */
static mode_action_t check_alarms(sensor_data_t *data)
{
    float tilt = calculate_tilt_angle(&data->accel);
    float temp = data->temp.temperature_c;
    mode_action_t action = ACTION_NONE;
    alarm_type_t new_alarm = current_alarm;

    /* Allarme inclinazione con isteresi */
    if (current_alarm != ALARM_INCLINAZIONE_ON && tilt > TILT_THRESHOLD_HIGH) {
        new_alarm = ALARM_INCLINAZIONE_ON;
        Orion_Debug_Print("[MODES] ALARM: Tilt ON (%.1f°)\r\n", tilt);
        action = ACTION_SEND_ALL;
    }
    else if (current_alarm == ALARM_INCLINAZIONE_ON && tilt < TILT_THRESHOLD_LOW) {
        new_alarm = ALARM_INCLINAZIONE_OFF;
        Orion_Debug_Print("[MODES] ALARM: Tilt OFF (%.1f°)\r\n", tilt);
        action = ACTION_SEND_ALL;
    }

    /* Allarme temperatura con isteresi */
    if (current_alarm != ALARM_TEMPERATURA_ON && temp > TEMP_THRESHOLD_HIGH) {
        new_alarm = ALARM_TEMPERATURA_ON;
        Orion_Debug_Print("[MODES] ALARM: Temperature ON (%.1f°C)\r\n", temp);
        action = ACTION_SEND_ALL;
    }
    else if (current_alarm == ALARM_TEMPERATURA_ON && temp < TEMP_THRESHOLD_LOW) {
        new_alarm = ALARM_TEMPERATURA_OFF;
        Orion_Debug_Print("[MODES] ALARM: Temperature OFF (%.1f°C)\r\n", temp);
        action = ACTION_SEND_ALL;
    }

    /* Se non ci sono più allarmi, resetta */
    if (tilt < TILT_THRESHOLD_LOW && temp < TEMP_THRESHOLD_LOW) {
        new_alarm = ALARM_NONE;
    }

    current_alarm = new_alarm;
    return action;
}

/* -------------------------------------------------------------------------- */
/* Private functions - Utilità                                               */
/* -------------------------------------------------------------------------- */

/**
 * @brief Entra in una modalità
 */
static void enter_mode(operation_mode_t new_mode, uint32_t tick_ms)
{
    switch (new_mode) {
        case MODE_IDLE:
            modem_active = false;
            gps_active = false;
            break;

        case MODE_VIAGGIO:
            /* Reset stato viaggio */
            memset(&viaggio_state, 0, sizeof(viaggio_state));
            viaggio_state.last_gps_time = tick_ms;
            modem_active = true;
            gps_active = true;
            break;

        case MODE_ORARIO:
            orario_state.sent_today = false;
            modem_active = false;  /* Acceso solo per invio */
            gps_active = false;
            break;

        case MODE_VIBRAZIONI:
            vibration_state.timer_90min_start = tick_ms;
            vibration_state.timer_48h_start = tick_ms;
            vibration_state.last_vibration_time = tick_ms;
            vibration_state.vibration_detected = false;
            modem_active = false;  /* Acceso solo per invio */
            gps_active = false;
            break;

        case MODE_AUTO:
            auto_state.timer_90min_start = tick_ms;
            auto_state.timer_48h_start = tick_ms;
            /* Mantieni contatore se dentro finestra 8h */
            if (tick_ms - auto_state.first_send_time >= TIMER_8_HOURS_MS) {
                auto_state.send_count_8h = 0;
            }
            modem_active = false;  /* Acceso solo per invio */
            gps_active = false;
            break;
    }
}

/**
 * @brief Esce da una modalità
 */
static void exit_mode(operation_mode_t old_mode)
{
    switch (old_mode) {
        case MODE_VIAGGIO:
            /* Se ci sono posizioni nel buffer, dovremmo inviarle */
            if (viaggio_state.buffer.count > 0) {
                Orion_Debug_Print("[MODES] Exiting VIAGGIO with %u positions in buffer\r\n",
                                  viaggio_state.buffer.count);
            }
            break;
        default:
            break;
    }
}

/**
 * @brief Rileva vibrazioni dall'accelerometro
 */
static bool detect_vibration(const sensor_data_t *data)
{
    if (!has_sensor_data) {
        return false;
    }

    /* Usa il flag vibration già calcolato dal driver sensori */
    if (data->accel.vibration) {
        return true;
    }

    /* Calcolo alternativo basato su variazione */
    float delta_x = fabsf(data->accel.x_g - last_sensors.accel.x_g);
    float delta_y = fabsf(data->accel.y_g - last_sensors.accel.y_g);
    float delta_z = fabsf(data->accel.z_g - last_sensors.accel.z_g);

    /* Vibrazione se variazione supera soglia */
    return (delta_x > VIBRATION_THRESHOLD ||
            delta_y > VIBRATION_THRESHOLD ||
            delta_z > VIBRATION_THRESHOLD);
}

/**
 * @brief Calcola angolo di inclinazione dall'accelerometro
 */
static float calculate_tilt_angle(const accel_data_t *accel)
{
    /* Usa i valori di inclinazione già calcolati dal driver */
    float max_tilt = fabsf(accel->tilt_x_deg);
    if (fabsf(accel->tilt_y_deg) > max_tilt) {
        max_tilt = fabsf(accel->tilt_y_deg);
    }

    return max_tilt;
}

/**
 * @brief Calcola distanza tra due coordinate GPS (formula Haversine)
 */
static float gps_distance_meters(double lat1, double lon1, double lat2, double lon2)
{
    double lat1_rad = DEG_TO_RAD2 * (lat1);
    double lat2_rad = DEG_TO_RAD2 * (lat2);
    double delta_lat = DEG_TO_RAD2 * (lat2 - lat1);
    double delta_lon = DEG_TO_RAD2 *(lon2 - lon1);

    /* Formula di Haversine */
    double a = sin(delta_lat/2) * sin(delta_lat/2) +
               cos(lat1_rad) * cos(lat2_rad) *
               sin(delta_lon/2) * sin(delta_lon/2);

    double c = 2 * atan2(sqrt(a), sqrt(1-a));

    return (float)(EARTH_RADIUS_M * c);
}

/* End of file ---------------------------------------------------------------*/
