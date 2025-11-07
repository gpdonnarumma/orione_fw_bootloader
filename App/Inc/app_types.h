/**
 * @file    app_types.h
 * @brief   Definizioni tipi di dati per sistema ORIONE GPS Tracker
 * @version 1.0
 * @date    2024
 */

#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdint.h>
#include <stdbool.h>

/* ==================================================================== */
/*                          ENUMERAZIONI BASE                          */
/* ==================================================================== */

/**
 * @brief Codici di ritorno generici
 */
typedef enum {
    APP_OK = 0,
    APP_ERROR = -1,
    APP_TIMEOUT = -2,
    APP_BUSY = -3,
    APP_INVALID_PARAM = -4,
    APP_NO_MEMORY = -5,
    APP_NOT_READY = -6
} app_status_t;

/**
 * @brief Stati del sistema
 */
typedef enum {
    SYS_STATE_BOOT = 0,
    SYS_STATE_INIT,
    SYS_STATE_IDLE,
    SYS_STATE_MENU,
    SYS_STATE_OPERATIONAL,
    SYS_STATE_LOW_POWER,
    SYS_STATE_ERROR
} system_state_t;

/**
 * @brief Modalità operative (dalla business logic)
 */
typedef enum {
    MODE_IDLE = 0,
    MODE_VIAGGIO,
    MODE_ORARIO,
    MODE_VIBRAZIONI,
    MODE_AUTO
} operation_mode_t;

/**
 * @brief Tipi di allarme
 */
typedef enum {
    ALARM_NONE = 0,
    ALARM_INCLINAZIONE_ON,
    ALARM_INCLINAZIONE_OFF,
    ALARM_TEMPERATURA_ON,
    ALARM_TEMPERATURA_OFF
} alarm_type_t;

/**
 * @brief Eventi sistema per comunicazione inter-task
 */
typedef enum {
    EVENT_NONE = 0,
    EVENT_SENSOR_INTERRUPT,
    EVENT_TIMER_EXPIRED,
    EVENT_MODE_CHANGE,
    EVENT_ALARM_TRIGGERED,
    EVENT_GPS_FIX_ACQUIRED,
    EVENT_GPS_FIX_LOST,
    EVENT_TRANSMISSION_REQUEST,
    EVENT_TRANSMISSION_COMPLETE,
    EVENT_MENU_COMMAND,
    EVENT_LOW_BATTERY,
    EVENT_ERROR
} system_event_t;

/* ==================================================================== */
/*                        STRUTTURE DATI SENSORI                       */
/* ==================================================================== */

/**
 * @brief Dati accelerometro
 */
typedef struct {
    float x_g;              // Accelerazione X in g
    float y_g;              // Accelerazione Y in g
    float z_g;              // Accelerazione Z in g
    float tilt_x_deg;       // Inclinazione X in gradi
    float tilt_y_deg;       // Inclinazione Y in gradi
    float magnitude_g;      // Magnitudine accelerazione
    bool vibration;         // Flag vibrazione rilevata
} accel_data_t;

/**
 * @brief Dati temperatura
 */
typedef struct {
    float temperature_c;    // Temperatura in Celsius
    float max_temp_c;       // Massima registrata
    float min_temp_c;       // Minima registrata
    bool alarm_active;      // Allarme attivo
} temp_data_t;

/**
 * @brief Dati sensori aggregati
 */
typedef struct {
    accel_data_t accel;
    temp_data_t temp;
    float battery_v;
    uint32_t timestamp;
    bool valid;
} sensor_data_t;

/* ==================================================================== */
/*                          STRUTTURE DATI GPS                         */
/* ==================================================================== */

/**
 * @brief Singola posizione GPS
 */
typedef struct {
    double latitude;
    double longitude;
    float altitude_m;
    float speed_kmh;
    float course_deg;
    uint8_t satellites;
    uint8_t fix_quality;    // 0=invalid, 1=GPS, 2=DGPS
    float hdop;
    uint32_t timestamp;
    bool valid;
} gps_position_t;

/**
 * @brief Buffer posizioni GPS per modalità VIAGGIO
 */
typedef struct {
    gps_position_t positions[12];
    uint8_t count;
    uint8_t write_index;
    uint32_t last_movement_time;
} gps_buffer_t;

/* ==================================================================== */
/*                        STRUTTURE DATI CAMERA                        */
/* ==================================================================== */

/**
 * @brief Dati immagine camera
 */
typedef struct {
    uint8_t *jpeg_data;
    uint32_t jpeg_size;
    uint32_t timestamp;
    bool valid;
} camera_image_t;

/* ==================================================================== */
/*                     STRUTTURE CONFIGURAZIONE                        */
/* ==================================================================== */

/**
 * @brief Configurazione modem/connettività
 */
typedef struct {
    char device_id[32];     // IMEI o ID univoco
    char sim_pin[8];
    char apn[64];
    char apn_user[32];
    char apn_pass[32];
    bool sim_ready;
    bool network_ready;
} modem_config_t;

/**
 * @brief Configurazione modalità ORARIO
 */
typedef struct {
    uint8_t send_hour;      // 0-23
    uint8_t send_minute;    // 0-59
    bool enabled;
} schedule_config_t;

/**
 * @brief Configurazione sistema completa
 */
typedef struct {
    modem_config_t modem;
    schedule_config_t schedule;
    operation_mode_t default_mode;
    bool debug_enabled;
    bool low_power_enabled;
} system_config_t;

/* ==================================================================== */
/*                     STRUTTURE GESTIONE MODALITA'                    */
/* ==================================================================== */

/**
 * @brief Contesto modalità VIAGGIO
 */
typedef struct {
    gps_buffer_t gps_buffer;
    uint32_t start_time;
    uint32_t last_gps_read;
    uint32_t no_movement_timer;
} viaggio_context_t;

/**
 * @brief Contesto modalità VIBRAZIONI
 */
typedef struct {
    uint32_t timer_90min;
    uint32_t timer_48h;
    uint32_t last_vibration;
    uint8_t vibration_count;
} vibration_context_t;

/**
 * @brief Contesto modalità AUTO
 */
typedef struct {
    uint32_t timer_90min;
    uint32_t timer_48h;
    uint32_t first_send_time;
    uint8_t send_count_8h;
    bool locked_48h;
    uint32_t lock_expire_time;
} auto_context_t;

/**
 * @brief Contesto unificato modalità
 */
typedef union {
    viaggio_context_t viaggio;
    vibration_context_t vibration;
    auto_context_t auto_mode;
} mode_context_t;

/* ==================================================================== */
/*                    STRUTTURE COMUNICAZIONE DATI                     */
/* ==================================================================== */

/**
 * @brief Payload JSON per invio dati sensori
 */
typedef struct {
    char device_id[32];
    float tiltx;
    float tilty;
    float temperatura;
    float batteria;         // Tensione batteria in Volt
    double lat;
    double lng;
    uint8_t gps_fix;
    char flag[32];          // Stringa allarme
} json_payload_t;

/**
 * @brief Richiesta HTTP
 */
typedef struct {
    char method[8];         // GET/POST
    char endpoint[128];
    char content_type[32];
    uint8_t *body;
    uint32_t body_len;
} http_request_t;

/* ==================================================================== */
/*                      STRUTTURE STATO RUNTIME                        */
/* ==================================================================== */

/**
 * @brief Statistiche runtime
 */
typedef struct {
    uint32_t boot_time;
    uint32_t uptime_s;
    uint32_t transmissions_ok;
    uint32_t transmissions_fail;
    uint32_t mode_changes;
    uint32_t alarms_triggered;
    uint32_t last_error_code;
} runtime_stats_t;

/**
 * @brief Stato globale applicazione
 */
typedef struct {
    system_state_t state;
    operation_mode_t mode;
    alarm_type_t active_alarm;
    mode_context_t mode_ctx;
    sensor_data_t last_sensors;
    gps_position_t last_gps;
    runtime_stats_t stats;
    bool modem_ready;
    bool gps_ready;
    bool camera_ready;
    bool sensors_ready;
} app_state_t;

/* ==================================================================== */
/*                          STRUTTURE MENU/CLI                         */
/* ==================================================================== */

#if 0
/**
 * @brief Comando menu
 */
typedef struct {
    char cmd[32];
    char args[128];
    uint8_t argc;
} menu_command_t;
#endif
/**
 * @brief Voce di menu
 */
typedef struct {
    uint8_t id;
    const char *label;
    void (*handler)(void);
} menu_item_t;

/* ==================================================================== */
/*                            MACRO UTILITY                            */
/* ==================================================================== */

/* Conversioni */
//#define DEG_TO_RAD(deg)     ((deg) * 3.14159265359f / 180.0f)
//#define RAD_TO_DEG(rad)     ((rad) * 180.0f / 3.14159265359f)
#define G_TO_MS2(g)         ((g) * 9.80665f)

/* Controllo bit */
//#define SET_BIT(reg, bit)   ((reg) |= (bit))
//#define CLEAR_BIT(reg, bit) ((reg) &= ~(bit))
//#define CHECK_BIT(reg, bit) ((reg) & (bit))
//#define TOGGLE_BIT(reg, bit)((reg) ^= (bit))

#endif /* APP_TYPES_H */
