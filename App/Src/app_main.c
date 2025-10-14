/**
  ******************************************************************************
  * @file           app_main.c
  * @brief          Implementazione applicazione principale ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        1.0
  * @date           2024
  *
  * @details        Coordinatore centrale che:
  *                 - Inizializza tutti i driver e moduli
  *                 - Gestisce il loop principale
  *                 - Coordina menu, modalità operative e comunicazioni
  *                 - Gestisce comando QUIT da debug
  ******************************************************************************
  */

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include "app_main.h"
#include "app_menu.h"
#include "app_modes.h"
#include "app_comm.h"
#include "orione_hal.h"
#include "orione_sensors.h"
#include "orione_modem.h"
#include "orione_gnss.h"
#include "orione_camera.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Private defines                                                            */
/* -------------------------------------------------------------------------- */

#define APP_TASK_PERIOD_MS          100     // Periodo task principale
#define QUIT_COMMAND                "QUIT"
#define DEBUG_INPUT_BUFFER_SIZE     32

/* -------------------------------------------------------------------------- */
/* External variables                                                         */
/* -------------------------------------------------------------------------- */

/* Handle periferiche HAL (da main.c generato da CubeMX) */
extern UART_HandleTypeDef huart1;   // Debug UART
extern UART_HandleTypeDef huart2;   // Modem UART
extern UART_HandleTypeDef hlpuart1; // Camera LPUART
extern I2C_HandleTypeDef hi2c1;     // Sensori I2C

/* -------------------------------------------------------------------------- */
/* Global variables (usate da app_menu e altri moduli)                       */
/* -------------------------------------------------------------------------- */

modem_handle_t g_modem_handle = {0};
sensors_handle_t g_sensors_handle = {0};
gnss_handle_t g_gnss_handle = {0};
camera_handle_t g_camera_handle = {0};
system_config_t g_system_config = {0};

/* -------------------------------------------------------------------------- */
/* Private variables                                                          */
/* -------------------------------------------------------------------------- */

static app_state_t app_state = {0};
static OrionUART_t debug_uart = {0};
static OrionUART_t modem_uart = {0};
static OrionI2C_t sensors_i2c = {0};
static uint32_t last_task_tick = 0;
static char debug_input_buffer[DEBUG_INPUT_BUFFER_SIZE] = {0};
static volatile bool accel_interrupt_flag = false;
static volatile bool temp_interrupt_flag = false;

/* -------------------------------------------------------------------------- */
/* Private function prototypes                                                */
/* -------------------------------------------------------------------------- */

static app_status_t init_hardware(void);
static app_status_t init_drivers(void);
static app_status_t init_modules(void);
static void check_debug_input(void);
static void handle_mode_actions(mode_action_t action);
static void read_sensors_and_notify(void);
static void send_data_and_image(alarm_type_t alarm);

/* -------------------------------------------------------------------------- */
/* Public functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza l'applicazione completa
 */
app_status_t APP_Init(void)
{
    app_status_t status;

    /* Inizializza stato */
    memset(&app_state, 0, sizeof(app_state_t));
    app_state.state = SYS_STATE_INIT;
    app_state.mode = MODE_IDLE;
    app_state.active_alarm = ALARM_NONE;

    /* Delay iniziale per stabilizzazione */
    HAL_Delay(100);

    /* Inizializza hardware (UART, I2C wrappers) */
    status = init_hardware();
    if (status != APP_OK) {
        app_state.state = SYS_STATE_ERROR;
        return status;
    }

    /* Inizializza driver periferiche */
    status = init_drivers();
    if (status != APP_OK) {
        app_state.state = SYS_STATE_ERROR;
        return status;
    }

    /* Inizializza moduli applicativi */
    status = init_modules();
    if (status != APP_OK) {
        app_state.state = SYS_STATE_ERROR;
        return status;
    }

    /* Sistema pronto */
    app_state.state = SYS_STATE_IDLE;
    app_state.stats.boot_time = HAL_GetTick();

    /* Mostra banner e menu iniziale */
    Orion_UART_Send(&debug_uart, (uint8_t*)"\r\n\r\n", 4);
    Orion_UART_SendString(&debug_uart, "================================\r\n");
    Orion_UART_SendString(&debug_uart, "  ORIONE GPS TRACKER v1.0\r\n");
    Orion_UART_SendString(&debug_uart, "================================\r\n");
    Orion_UART_SendString(&debug_uart, "Sistema inizializzato.\r\n");

    return APP_OK;
}

/**
 * @brief Task principale dell'applicazione
 */
void APP_Task(void)
{
    uint32_t current_tick = HAL_GetTick();

    /* Esegui task a intervalli regolari */
    if (current_tick - last_task_tick < APP_TASK_PERIOD_MS) {
        return;
    }
    last_task_tick = current_tick;

    /* 1. Controlla comando QUIT da debug */
    check_debug_input();

    /* 2. Gestisci menu se attivo */
    if (MENU_IsActive()) {
        MENU_Task();
        return;  // Se menu attivo, non processa modalità
    }

    /* 3. Processa modalità operative */
    mode_action_t action = MODES_Process(current_tick);

    /* 4. Gestisci azioni richieste dalle modalità */
    if (action != ACTION_NONE) {
        handle_mode_actions(action);
    }

    /* 5. Gestisci interrupt sensori se segnalati */
    if (accel_interrupt_flag) {
        accel_interrupt_flag = false;
        read_sensors_and_notify();
    }

    if (temp_interrupt_flag) {
        temp_interrupt_flag = false;
        read_sensors_and_notify();
    }

    /* Aggiorna statistiche */
    app_state.stats.uptime_s = (HAL_GetTick() - app_state.stats.boot_time) / 1000;
    app_state.mode = MODES_GetCurrentMode();
}

/**
 * @brief Ottiene stato globale dell'applicazione
 */
app_status_t APP_GetState(app_state_t *state)
{
    if (!state) {
        return APP_INVALID_PARAM;
    }

    memcpy(state, &app_state, sizeof(app_state_t));
    return APP_OK;
}

/**
 * @brief Handler interrupt accelerometro
 */
void APP_AccelInterruptHandler(void)
{
    /* Segnala evento per elaborazione nel task principale */
    accel_interrupt_flag = true;
}

/**
 * @brief Handler interrupt temperatura
 */
void APP_TempInterruptHandler(void)
{
    /* Segnala evento per elaborazione nel task principale */
    temp_interrupt_flag = true;
}

/* -------------------------------------------------------------------------- */
/* Private functions                                                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza wrapper hardware (UART, I2C)
 */
static app_status_t init_hardware(void)
{
    HAL_StatusTypeDef hal_status;

    /* Inizializza UART debug */
    hal_status = Orion_UART_Init(&debug_uart, &huart1);
    if (hal_status != HAL_OK) {
        return APP_ERROR;
    }

    /* Inizializza UART modem */
    hal_status = Orion_UART_Init(&modem_uart, &huart2);
    if (hal_status != HAL_OK) {
        return APP_ERROR;
    }

    /* Inizializza I2C sensori */
    hal_status = Orion_I2C_Init(&sensors_i2c, &hi2c1);
    if (hal_status != HAL_OK) {
        return APP_ERROR;
    }

    return APP_OK;
}

/**
 * @brief Inizializza driver periferiche
 */
static app_status_t init_drivers(void)
{
    /* Inizializza sensori MEMS */
    if (Sensors_Init(&g_sensors_handle, &sensors_i2c) != SENSORS_OK) {
        return APP_ERROR;
    }
    app_state.sensors_ready = true;

    /* Configura soglie temperatura per allarmi (50°C) */
    Sensors_SetTemperatureThresholds(&g_sensors_handle, 50.0f, -40.0f);

    /* Inizializza modem */
    if (Modem_Init(&g_modem_handle, &modem_uart) != MODEM_OK) {
        return APP_ERROR;
    }

    /* Accende e inizializza modem (può richiedere tempo) */
    if (Modem_PowerOn(&g_modem_handle) != MODEM_OK) {
        return APP_ERROR;
    }
    app_state.modem_ready = (Modem_GetState(&g_modem_handle) >= MODEM_STATE_READY);

    /* Inizializza GNSS (usa il modem) */
    if (GNSS_Init(&g_gnss_handle, &g_modem_handle) != GNSS_OK) {
        return APP_ERROR;
    }
    app_state.gps_ready = false;  // GPS non ancora acceso

    /* Inizializza camera */
    if (camera_init(&g_camera_handle) != CAMERA_OK) {
        app_state.camera_ready = false;  // Camera opzionale
    } else {
        app_state.camera_ready = true;
    }

    return APP_OK;
}

/**
 * @brief Inizializza moduli applicativi
 */
static app_status_t init_modules(void)
{
    /* Inizializza modulo menu */
    if (MENU_Init() != APP_OK) {
        return APP_ERROR;
    }

    /* Inizializza modulo modalità operative */
    if (MODES_Init() != APP_OK) {
        return APP_ERROR;
    }

    /* Inizializza modulo comunicazioni */
    if (COMM_Init(&g_modem_handle) != APP_OK) {
        return APP_ERROR;
    }

    /* Configura orario default per modalità ORARIO */
    MODES_SetSchedule(DEFAULT_SEND_HOUR, DEFAULT_SEND_MINUTE);

    return APP_OK;
}

/**
 * @brief Controlla input da debug UART per comando QUIT
 */
static void check_debug_input(void)
{
    if (!Orion_UART_DataAvailable(&debug_uart)) {
        return;
    }

    /* Leggi caratteri disponibili */
    uint8_t ch;
    static uint8_t input_index = 0;

    while (Orion_UART_DataAvailable(&debug_uart)) {
        if (HAL_UART_Receive(debug_uart.huart, &ch, 1, 10) == HAL_OK) {
            if (ch == '\r' || ch == '\n') {
                if (input_index > 0) {
                    debug_input_buffer[input_index] = '\0';

                    /* Controlla se è comando QUIT */
                    if (strcmp(debug_input_buffer, QUIT_COMMAND) == 0) {
                        MENU_HandleQuit();
                    }

                    input_index = 0;
                }
            } else if (input_index < DEBUG_INPUT_BUFFER_SIZE - 1) {
                debug_input_buffer[input_index++] = (char)ch;
            }
        }
    }
}

/**
 * @brief Gestisce azioni richieste dalle modalità operative
 */
static void handle_mode_actions(mode_action_t action)
{
    switch (action) {

        case ACTION_SEND_SENSORS:
            /* Leggi sensori e invia */
            read_sensors_and_notify();
            {
                app_status_t result = COMM_SendData(&g_modem_handle,
                                                    &app_state.last_sensors,
                                                    app_state.last_gps.valid ? &app_state.last_gps : NULL,
                                                    app_state.active_alarm);
                if (result == APP_OK) {
                    app_state.stats.transmissions_ok++;
                } else {
                    app_state.stats.transmissions_fail++;
                }
                MODES_ActionComplete(ACTION_SEND_SENSORS, (result == APP_OK));
            }
            break;

        case ACTION_SEND_IMAGE:
            /* Cattura e invia immagine */
            if (app_state.camera_ready) {
                if (camera_capture(&g_camera_handle) == CAMERA_OK) {
                    uint8_t *img_data;
                    uint32_t img_size;
                    camera_get_last_image(&g_camera_handle, &img_data, &img_size);

                    app_status_t result = COMM_SendImage(&g_modem_handle, img_data, img_size);
                    MODES_ActionComplete(ACTION_SEND_IMAGE, (result == APP_OK));
                } else {
                    MODES_ActionComplete(ACTION_SEND_IMAGE, false);
                }
            } else {
                MODES_ActionComplete(ACTION_SEND_IMAGE, false);
            }
            break;

        case ACTION_SEND_ALL:
            /* Invia sia dati che immagine */
            send_data_and_image(app_state.active_alarm);
            MODES_ActionComplete(ACTION_SEND_ALL, true);
            break;

        case ACTION_SEND_GPS_TRACK:
            /* Invia tracciato GPS (modalità VIAGGIO) */
            {
                gps_buffer_t gps_buffer;
                if (MODES_GetGpsBuffer(&gps_buffer) == APP_OK) {
                    app_status_t result = COMM_SendGpsTrack(&g_modem_handle, &gps_buffer);
                    MODES_ActionComplete(ACTION_SEND_GPS_TRACK, (result == APP_OK));
                } else {
                    MODES_ActionComplete(ACTION_SEND_GPS_TRACK, false);
                }
            }
            break;

        case ACTION_POWER_ON_MODEM:
            /* Accende modem se spento */
            if (Modem_GetState(&g_modem_handle) == MODEM_STATE_OFF) {
                Modem_PowerOn(&g_modem_handle);
            }
            app_state.modem_ready = (Modem_GetState(&g_modem_handle) >= MODEM_STATE_READY);
            MODES_ActionComplete(ACTION_POWER_ON_MODEM, app_state.modem_ready);
            break;

        case ACTION_POWER_OFF_MODEM:
            /* Spegne modem */
            if (Modem_GetState(&g_modem_handle) != MODEM_STATE_OFF) {
                Modem_PowerOff(&g_modem_handle);
            }
            app_state.modem_ready = false;
            MODES_ActionComplete(ACTION_POWER_OFF_MODEM, true);
            break;

        case ACTION_START_GPS:
            /* Accende GPS */
            if (!app_state.gps_ready) {
                if (GNSS_PowerOn(&g_gnss_handle) == GNSS_OK) {
                    app_state.gps_ready = true;
                }
            }
            MODES_ActionComplete(ACTION_START_GPS, app_state.gps_ready);
            break;

        case ACTION_STOP_GPS:
            /* Spegne GPS */
            if (app_state.gps_ready) {
                GNSS_PowerOff(&g_gnss_handle);
                app_state.gps_ready = false;
            }
            MODES_ActionComplete(ACTION_STOP_GPS, true);
            break;

        case ACTION_ENTER_LOW_POWER:
            /* TODO: Implementare low power mode */
            MODES_ActionComplete(ACTION_ENTER_LOW_POWER, false);
            break;

        case ACTION_NONE:
        default:
            break;
    }
}

/**
 * @brief Legge sensori e notifica al sistema modalità
 */
static void read_sensors_and_notify(void)
{
    sensors_tilt_data_t tilt;
    sensors_temp_data_t temp;

    /* Leggi inclinazione */
    if (Sensors_ReadTilt(&g_sensors_handle, &tilt) == SENSORS_OK) {
        app_state.last_sensors.accel.tilt_x_deg = tilt.tilt_x_deg;
        app_state.last_sensors.accel.tilt_y_deg = tilt.tilt_y_deg;
        app_state.last_sensors.valid = true;
        app_state.last_sensors.timestamp = HAL_GetTick();
    }

    /* Leggi temperatura */
    if (Sensors_ReadTemperature(&g_sensors_handle, &temp) == SENSORS_OK) {
        app_state.last_sensors.temp.temperature_c = temp.temperature_c;
        app_state.last_sensors.temp.alarm_active = temp.over_threshold;
    }

    /* Notifica al sistema modalità */
    MODES_HandleSensorData(&app_state.last_sensors);
}

/**
 * @brief Invia dati sensori E immagine
 */
static void send_data_and_image(alarm_type_t alarm)
{
    /* Invia dati sensori */
    app_status_t result = COMM_SendData(&g_modem_handle,
                                        &app_state.last_sensors,
                                        app_state.last_gps.valid ? &app_state.last_gps : NULL,
                                        alarm);
    if (result == APP_OK) {
        app_state.stats.transmissions_ok++;
    } else {
        app_state.stats.transmissions_fail++;
    }

    /* Invia immagine se camera disponibile */
    if (app_state.camera_ready) {
        if (camera_capture(&g_camera_handle) == CAMERA_OK) {
            uint8_t *img_data;
            uint32_t img_size;
            camera_get_last_image(&g_camera_handle, &img_data, &img_size);
            COMM_SendImage(&g_modem_handle, img_data, img_size);
        }
    }
}

/* End of file ---------------------------------------------------------------*/
