/**
 * @file    app_main.c
 * @brief   Applicazione principale sistema ORIONE GPS Tracker
 * @version 1.0
 * @date    2024
 *
 * Modulo principale che gestisce l'inizializzazione del sistema,
 * la creazione dei task FreeRTOS e l'orchestrazione generale.
 */

/* ==================================================================== */
/*                              INCLUDES                               */
/* ==================================================================== */

#include "app_main.h"
#include "app_config.h"
#include "app_types.h"
#include "app_modes.h"
#include "app_menu.h"
#include "app_comm.h"

// HAL Drivers
#include "orione_hal.h"
#include "orione_sensors.h"
#include "orione_modem.h"
#include "orione_gnss.h"
#include "orione_camera.h"

// FreeRTOS
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "timers.h"

// Standard C
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ==================================================================== */
/*                         VARIABILI GLOBALI                           */
/* ==================================================================== */

// Stato globale applicazione
static app_state_t g_app_state = {
    .state = SYS_STATE_BOOT,
    .mode = MODE_IDLE,
    .active_alarm = ALARM_NONE,
    .modem_ready = false,
    .gps_ready = false,
    .camera_ready = false,
    .sensors_ready = false
};

// Configurazione sistema
static system_config_t g_system_config;

// Handle FreeRTOS
static TaskHandle_t hMainTask = NULL;
static TaskHandle_t hMenuTask = NULL;
static TaskHandle_t hModesTask = NULL;
static TaskHandle_t hSensorsTask = NULL;
static TaskHandle_t hCommTask = NULL;

static QueueHandle_t hEventQueue = NULL;
static QueueHandle_t hDataQueue = NULL;
static SemaphoreHandle_t hConfigMutex = NULL;
static SemaphoreHandle_t hStateMutex = NULL;
static TimerHandle_t hWatchdogTimer = NULL;

// Contatori e statistiche
static uint32_t g_boot_timestamp = 0;
static uint32_t g_error_count = 0;
static uint32_t g_last_transmission = 0;

/* ==================================================================== */
/*                         PROTOTIPI FUNZIONI                          */
/* ==================================================================== */

// Task FreeRTOS
static void MainTask(void *pvParameters);
static void MenuTask(void *pvParameters);
static void ModesTask(void *pvParameters);
static void SensorsTask(void *pvParameters);
static void CommTask(void *pvParameters);

// Funzioni di inizializzazione
static app_status_t App_InitHardware(void);
static app_status_t App_InitPeripherals(void);
static app_status_t App_InitRTOS(void);
static app_status_t App_LoadConfiguration(void);
static app_status_t App_SelfTest(void);

// Gestione eventi e allarmi
static void App_ProcessEvent(system_event_t event);
static void App_HandleAlarm(alarm_type_t alarm);
static void App_CheckSystemHealth(void);

// Timer callbacks
static void WatchdogTimerCallback(TimerHandle_t xTimer);

// Utility
static void App_PrintBanner(void);
static void App_EnterLowPower(void);
static void App_ExitLowPower(void);

/* ==================================================================== */
/*                     IMPLEMENTAZIONE FUNZIONI                        */
/* ==================================================================== */

/**
 * @brief Inizializzazione applicazione principale
 */
app_status_t App_Init(void)
{
    app_status_t ret;

    // Timestamp di boot
    g_boot_timestamp = HAL_GetTick();

    // Banner di avvio
    App_PrintBanner();

    DEBUG_PRINT("\r\n[APP] Inizializzazione sistema ORIONE...\r\n");

    // 1. Inizializzazione hardware di base
    ret = App_InitHardware();
    if (ret != APP_OK) {
        DEBUG_PRINT("[APP] ERRORE: Inizializzazione hardware fallita!\r\n");
        return ret;
    }

    // 2. Caricamento configurazione
    ret = App_LoadConfiguration();
    if (ret != APP_OK) {
        DEBUG_PRINT("[APP] WARNING: Configurazione default caricata\r\n");
        App_LoadDefaultConfig();
    }

    // 3. Inizializzazione periferiche
    ret = App_InitPeripherals();
    if (ret != APP_OK) {
        DEBUG_PRINT("[APP] WARNING: Alcune periferiche non disponibili\r\n");
    }

    // 4. Self-test se abilitato
    if (g_system_config.debug_enabled) {
        ret = App_SelfTest();
        if (ret != APP_OK) {
            DEBUG_PRINT("[APP] WARNING: Self-test parzialmente fallito\r\n");
        }
    }

    // 5. Inizializzazione RTOS
    ret = App_InitRTOS();
    if (ret != APP_OK) {
        DEBUG_PRINT("[APP] ERRORE: Inizializzazione RTOS fallita!\r\n");
        return ret;
    }

    g_app_state.state = SYS_STATE_INIT;
    DEBUG_PRINT("[APP] Inizializzazione completata\r\n");

    return APP_OK;
}

/**
 * @brief Avvio applicazione e scheduler FreeRTOS
 */
void App_Start(void)
{
    DEBUG_PRINT("[APP] Avvio scheduler FreeRTOS...\r\n");

    // Avvio scheduler - non ritorna mai
    vTaskStartScheduler();

    // Se arriviamo qui c'è un problema
    DEBUG_PRINT("[APP] ERRORE CRITICO: Scheduler terminato!\r\n");
    Error_Handler();
}

/**
 * @brief Inizializzazione hardware di base
 */
static app_status_t App_InitHardware(void)
{
    DEBUG_PRINT("[APP] Inizializzazione hardware...\r\n");

    // LED di debug
    HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_SET);

    // Abilitazione alimentazione sensori MEMS
    HAL_GPIO_WritePin(VMEMS_EN_PORT, VMEMS_EN_PIN, GPIO_PIN_SET);
    HAL_Delay(POWER_ON_DELAY_MS);

    // Reset iniziale periferiche
    HAL_GPIO_WritePin(MDM_PON_PORT, MDM_PON_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(CAM_PON_PORT, CAM_PON_PIN, GPIO_PIN_RESET);

    return APP_OK;
}

/**
 * @brief Inizializzazione periferiche
 */
static app_status_t App_InitPeripherals(void)
{
    int ret;

    DEBUG_PRINT("[APP] Inizializzazione periferiche...\r\n");

    // 1. Inizializzazione HAL wrapper
    ret = Orion_HAL_Init();
    if (ret != ORIONE_OK) {
        DEBUG_PRINT("[APP] Errore init HAL wrapper\r\n");
        return APP_ERROR;
    }

    // 2. Inizializzazione sensori
    DEBUG_PRINT("[APP] Init sensori...\r\n");
    ret = orione_sensors_init();
    if (ret == ORIONE_OK) {
        g_app_state.sensors_ready = true;
        DEBUG_PRINT("[APP] Sensori OK\r\n");
    } else {
        DEBUG_PRINT("[APP] Sensori non disponibili\r\n");
    }

    // 3. Inizializzazione modem (solo se non in low power)
    if (!g_system_config.low_power_enabled) {
        DEBUG_PRINT("[APP] Init modem...\r\n");
        ret = orione_modem_init();
        if (ret == ORIONE_OK) {
            // Configurazione modem
            modem_config_t modem_cfg = {

                .sim_pin = g_system_config.modem.sim_pin,
                .apn = g_system_config.modem.apn,
                //.apn_user = g_system_config.modem.apn_user,
                //.password = g_system_config.modem.apn_pass
            };

            ret = orione_modem_configure(&modem_cfg);
            if (ret == ORIONE_OK) {
                g_app_state.modem_ready = true;

                // Ottieni IMEI
                char imei[32];
                if (orione_modem_get_imei(imei, sizeof(imei)) == ORIONE_OK) {
                    strcpy(g_system_config.modem.device_id, imei);
                    DEBUG_PRINT("[APP] Modem OK - IMEI: %s\r\n", imei);
                }
            }
        } else {
            DEBUG_PRINT("[APP] Modem non disponibile\r\n");
        }
    }

    // 4. Inizializzazione GNSS (se modem pronto)
    if (g_app_state.modem_ready) {
        DEBUG_PRINT("[APP] Init GNSS...\r\n");
        ret = orione_gnss_init();
        if (ret == ORIONE_OK) {
            // Configurazione GNSS multi-costellazione
            gnss_config_t gnss_cfg = {
                .mode = GNSS_MODE_GPS_ONLY | GNSS_MODE_GPS_GLONASS | GNSS_MODE_GPS_BEIDOU,
                .update_rate_ms = 1000,  // 1 Hz
                .min_satellites = GPS_MIN_SATELLITES,
                .max_hdop = GPS_MIN_HDOP
            };

            ret = orione_gnss_configure(&gnss_cfg);
            if (ret == ORIONE_OK) {
                g_app_state.gps_ready = true;
                DEBUG_PRINT("[APP] GNSS OK\r\n");
            }
        } else {
            DEBUG_PRINT("[APP] GNSS non disponibile\r\n");
        }
    }

    // 5. Inizializzazione camera (opzionale)
    DEBUG_PRINT("[APP] Init camera...\r\n");
    ret = camera_init();
    if (ret == ORIONE_OK) {
        g_app_state.camera_ready = true;
        DEBUG_PRINT("[APP] Camera OK\r\n");
    } else {
        DEBUG_PRINT("[APP] Camera non disponibile\r\n");
    }

    return APP_OK;
}

/**
 * @brief Inizializzazione RTOS
 */
static app_status_t App_InitRTOS(void)
{
    DEBUG_PRINT("[APP] Creazione oggetti RTOS...\r\n");

    // Creazione mutex
    hConfigMutex = xSemaphoreCreateMutex();
    hStateMutex = xSemaphoreCreateMutex();

    if (hConfigMutex == NULL || hStateMutex == NULL) {
        return APP_NO_MEMORY;
    }

    // Creazione code
    hEventQueue = xQueueCreate(EVENT_QUEUE_SIZE, sizeof(system_event_t));
    hDataQueue = xQueueCreate(DATA_QUEUE_SIZE, sizeof(sensor_data_t));

    if (hEventQueue == NULL || hDataQueue == NULL) {
        return APP_NO_MEMORY;
    }

    // Creazione timer watchdog
    hWatchdogTimer = xTimerCreate("Watchdog",
                                  pdMS_TO_TICKS(30000),  // 30 secondi
                                  pdTRUE,                // Auto-reload
                                  NULL,
                                  WatchdogTimerCallback);

    // Creazione task principale
    if (xTaskCreate(MainTask, "Main",
                    TASK_MAIN_STACK, NULL,
                    TASK_PRIO_MAIN, &hMainTask) != pdPASS) {
        return APP_NO_MEMORY;
    }

    // Creazione task menu/CLI
    if (xTaskCreate(MenuTask, "Menu",
                    TASK_MENU_STACK, NULL,
                    TASK_PRIO_MENU, &hMenuTask) != pdPASS) {
        return APP_NO_MEMORY;
    }

    // Creazione task gestione modalità
    if (xTaskCreate(ModesTask, "Modes",
                    TASK_MODES_STACK, NULL,
                    TASK_PRIO_MODES, &hModesTask) != pdPASS) {
        return APP_NO_MEMORY;
    }

    // Creazione task sensori
    if (xTaskCreate(SensorsTask, "Sensors",
                    TASK_SENSORS_STACK, NULL,
                    TASK_PRIO_SENSORS, &hSensorsTask) != pdPASS) {
        return APP_NO_MEMORY;
    }

    // Creazione task comunicazioni
    if (xTaskCreate(CommTask, "Comm",
                    TASK_COMM_STACK, NULL,
                    TASK_PRIO_COMM, &hCommTask) != pdPASS) {
        return APP_NO_MEMORY;
    }

    DEBUG_PRINT("[APP] Task RTOS creati\r\n");
    return APP_OK;
}

/**
 * @brief Task principale di coordinamento
 */
static void MainTask(void *pvParameters)
{
    system_event_t event;
    TickType_t last_health_check = 0;

    DEBUG_PRINT("[MAIN] Task avviato\r\n");

    // Avvio timer watchdog
    xTimerStart(hWatchdogTimer, 0);

    // Transizione a stato IDLE
    g_app_state.state = SYS_STATE_IDLE;

    // Notifica menu task
    event = EVENT_MENU_COMMAND;
    xQueueSend(hEventQueue, &event, 0);

    while (1) {
        // Attendi eventi con timeout
        if (xQueueReceive(hEventQueue, &event, pdMS_TO_TICKS(1000)) == pdTRUE) {
            App_ProcessEvent(event);
        }

        // Health check periodico
        if (xTaskGetTickCount() - last_health_check > pdMS_TO_TICKS(10000)) {
            App_CheckSystemHealth();
            last_health_check = xTaskGetTickCount();
        }

        // Gestione LED di stato
        if (g_app_state.state == SYS_STATE_OPERATIONAL) {
            HAL_GPIO_TogglePin(LED_RED_PORT, LED_RED_PIN);
        }

        // Reset watchdog
        xTimerReset(hWatchdogTimer, 0);
    }
}

/**
 * @brief Task gestione menu CLI
 */
static void MenuTask(void *pvParameters)
{
    DEBUG_PRINT("[MENU] Task avviato\r\n");

    while (1) {
        // Gestione menu implementata in app_menu.c
        Menu_Process();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/**
 * @brief Task gestione modalità operative
 */
static void ModesTask(void *pvParameters)
{
    DEBUG_PRINT("[MODES] Task avviato\r\n");

    while (1) {
        // Gestione modalità implementata in app_modes.c
        Modes_Process(g_app_state.mode, &g_app_state.mode_ctx);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/**
 * @brief Task lettura sensori
 */
static void SensorsTask(void *pvParameters)
{
    sensor_data_t sensor_data;
    TickType_t last_read = 0;
    const TickType_t period = pdMS_TO_TICKS(1000); // 1 Hz

    DEBUG_PRINT("[SENSORS] Task avviato\r\n");

    while (1) {
        // Attendi periodo campionamento
        vTaskDelayUntil(&last_read, period);

        if (!g_app_state.sensors_ready) {
            continue;
        }

        // Lettura sensori
        memset(&sensor_data, 0, sizeof(sensor_data));
        sensor_data.timestamp = HAL_GetTick();

        // Lettura accelerometro/inclinazione
        accel_data_t accel;
        if (orione_sensors_read_accel(&accel) == ORIONE_OK) {
            sensor_data.accel.x_g = accel.x_g;
            sensor_data.accel.y_g = accel.y_g;
            sensor_data.accel.z_g = accel.z_g;
            sensor_data.accel.tilt_x_deg = accel.tilt_x_deg;
            sensor_data.accel.tilt_y_deg = accel.tilt_y_deg;
            sensor_data.accel.vibration = (accel.magnitude_g > VIBRATION_THRESHOLD);

            // Controllo soglia inclinazione
            if (ABS(accel.tilt_x_deg) > TILT_THRESHOLD_HIGH ||
                ABS(accel.tilt_y_deg) > TILT_THRESHOLD_HIGH) {
                if (g_app_state.active_alarm != ALARM_INCLINAZIONE_ON) {
                    App_HandleAlarm(ALARM_INCLINAZIONE_ON);
                }
            } else if (ABS(accel.tilt_x_deg) < TILT_THRESHOLD_LOW &&
                      ABS(accel.tilt_y_deg) < TILT_THRESHOLD_LOW) {
                if (g_app_state.active_alarm == ALARM_INCLINAZIONE_ON) {
                    App_HandleAlarm(ALARM_INCLINAZIONE_OFF);
                }
            }
        }

        // Lettura temperatura
        float temp;
        if (orione_sensors_read_temp(&temp) == ORIONE_OK) {
            sensor_data.temp.temperature_c = temp;

            // Controllo soglia temperatura
            if (temp > TEMP_THRESHOLD_HIGH) {
                if (g_app_state.active_alarm != ALARM_TEMPERATURA_ON) {
                    App_HandleAlarm(ALARM_TEMPERATURA_ON);
                }
            } else if (temp < TEMP_THRESHOLD_LOW) {
                if (g_app_state.active_alarm == ALARM_TEMPERATURA_ON) {
                    App_HandleAlarm(ALARM_TEMPERATURA_OFF);
                }
            }
        }

        sensor_data.valid = true;

        // Aggiorna stato globale
        xSemaphoreTake(hStateMutex, portMAX_DELAY);
        memcpy(&g_app_state.last_sensors, &sensor_data, sizeof(sensor_data));
        xSemaphoreGive(hStateMutex);

        // Invia ai task interessati
        xQueueSend(hDataQueue, &sensor_data, 0);
    }
}

/**
 * @brief Task gestione comunicazioni
 */
static void CommTask(void *pvParameters)
{
    system_event_t event;

    DEBUG_PRINT("[COMM] Task avviato\r\n");

    while (1) {
        // Attendi richiesta trasmissione
        if (xQueueReceive(hEventQueue, &event, portMAX_DELAY) == pdTRUE) {
            if (event == EVENT_TRANSMISSION_REQUEST) {
                // Gestione comunicazioni implementata in app_comm.c
                if (Comm_SendTelemetry(&g_app_state) == APP_OK) {
                    g_app_state.stats.transmissions_ok++;
                    g_last_transmission = HAL_GetTick();
                } else {
                    g_app_state.stats.transmissions_fail++;
                }
            }
        }
    }
}

/**
 * @brief Gestione eventi sistema
 */
static void App_ProcessEvent(system_event_t event)
{
    switch (event) {
        case EVENT_MODE_CHANGE:
            DEBUG_PRINT("[APP] Cambio modalità: %d\r\n", g_app_state.mode);
            g_app_state.stats.mode_changes++;
            break;

        case EVENT_ALARM_TRIGGERED:
            DEBUG_PRINT("[APP] Allarme attivato: %d\r\n", g_app_state.active_alarm);
            g_app_state.stats.alarms_triggered++;
            break;

        case EVENT_GPS_FIX_ACQUIRED:
            DEBUG_PRINT("[APP] GPS fix acquisito\r\n");
            g_app_state.gps_ready = true;
            break;

        case EVENT_GPS_FIX_LOST:
            DEBUG_PRINT("[APP] GPS fix perso\r\n");
            g_app_state.gps_ready = false;
            break;

        case EVENT_LOW_BATTERY:
            DEBUG_PRINT("[APP] WARNING: Batteria bassa!\r\n");
            // Attiva modalità low power
            if (g_system_config.low_power_enabled) {
                App_EnterLowPower();
            }
            break;

        case EVENT_ERROR:
            DEBUG_PRINT("[APP] ERRORE sistema!\r\n");
            g_error_count++;
            if (g_error_count > 10) {
                // Reset sistema dopo troppi errori
                NVIC_SystemReset();
            }
            break;

        default:
            break;
    }
}

/**
 * @brief Gestione allarmi
 */
static void App_HandleAlarm(alarm_type_t alarm)
{
    system_event_t event;

    g_app_state.active_alarm = alarm;

    switch (alarm) {
        case ALARM_INCLINAZIONE_ON:
            DEBUG_PRINT("[ALARM] Inclinazione rilevata!\r\n");
            // Passa in modalità VIAGGIO
            g_app_state.mode = MODE_VIAGGIO;
            event = EVENT_MODE_CHANGE;
            xQueueSend(hEventQueue, &event, 0);
            // Richiedi trasmissione immediata
            event = EVENT_TRANSMISSION_REQUEST;
            xQueueSend(hEventQueue, &event, 0);
            break;

        case ALARM_INCLINAZIONE_OFF:
            DEBUG_PRINT("[ALARM] Inclinazione rientrata\r\n");
            break;

        case ALARM_TEMPERATURA_ON:
            DEBUG_PRINT("[ALARM] Temperatura alta rilevata!\r\n");
            // Richiedi trasmissione immediata
            event = EVENT_TRANSMISSION_REQUEST;
            xQueueSend(hEventQueue, &event, 0);
            break;

        case ALARM_TEMPERATURA_OFF:
            DEBUG_PRINT("[ALARM] Temperatura rientrata\r\n");
            break;

        default:
            break;
    }

    event = EVENT_ALARM_TRIGGERED;
    xQueueSend(hEventQueue, &event, 0);
}

/**
 * @brief Controllo salute sistema
 */
static void App_CheckSystemHealth(void)
{
    static uint32_t check_count = 0;
    check_count++;

    // Calcola uptime
    g_app_state.stats.uptime_s = (HAL_GetTick() - g_boot_timestamp) / 1000;

    // Controlla stato modem
    if (g_app_state.modem_ready) {
        orione_modem_status_t status;
        if (orione_modem_get_status(&status) != ORIONE_OK) {
            DEBUG_PRINT("[HEALTH] WARNING: Modem non risponde\r\n");
            g_app_state.modem_ready = false;
        }
    }

    // Controlla memoria disponibile
    size_t free_heap = xPortGetFreeHeapSize();
    if (free_heap < 1024) {
        DEBUG_PRINT("[HEALTH] WARNING: Heap bassa: %d bytes\r\n", free_heap);
    }

    // Report periodico
    if ((check_count % 60) == 0) {  // Ogni 10 minuti
        DEBUG_PRINT("[HEALTH] Uptime: %lu s, TX OK: %lu, TX Fail: %lu, Heap: %d\r\n",
                   g_app_state.stats.uptime_s,
                   g_app_state.stats.transmissions_ok,
                   g_app_state.stats.transmissions_fail,
                   free_heap);
    }
}

/**
 * @brief Caricamento configurazione da flash
 */
static app_status_t App_LoadConfiguration(void)
{
    // TODO: Implementare lettura da flash
    // Per ora usa configurazione di default
    return App_LoadDefaultConfig();
}

/**
 * @brief Carica configurazione di default
 */
app_status_t App_LoadDefaultConfig(void)
{
    memset(&g_system_config, 0, sizeof(g_system_config));

    // Modem config
    strcpy(g_system_config.modem.sim_pin, SIM_PIN);
    strcpy(g_system_config.modem.apn, APN_DEFAULT);
    strcpy(g_system_config.modem.apn_user, APN_USER);
    strcpy(g_system_config.modem.apn_pass, APN_PASS);

    // Schedule config
    g_system_config.schedule.send_hour = DEFAULT_SEND_HOUR;
    g_system_config.schedule.send_minute = DEFAULT_SEND_MINUTE;
    g_system_config.schedule.enabled = false;

    // System config
    g_system_config.default_mode = MODE_IDLE;
    g_system_config.debug_enabled = DEBUG_ENABLED;
    g_system_config.low_power_enabled = false;

    return APP_OK;
}

/**
 * @brief Self-test sistema
 */
static app_status_t App_SelfTest(void)
{
    DEBUG_PRINT("\r\n[TEST] Avvio self-test...\r\n");

    uint8_t test_pass = 0;
    uint8_t test_total = 4;

    // Test 1: Sensori
    DEBUG_PRINT("[TEST] 1. Sensori: ");
    if (g_app_state.sensors_ready) {
        accel_data_t accel;
        float temp;
        if (orione_sensors_read_accel(&accel) == ORIONE_OK &&
            orione_sensors_read_temp(&temp) == ORIONE_OK) {
            DEBUG_PRINT("OK (T=%.1f°C, Tilt X=%.1f°, Y=%.1f°)\r\n",
                       temp, accel.tilt_x_deg, accel.tilt_y_deg);
            test_pass++;
        } else {
            DEBUG_PRINT("FAIL\r\n");
        }
    } else {
        DEBUG_PRINT("NON DISPONIBILI\r\n");
    }

    // Test 2: Modem
    DEBUG_PRINT("[TEST] 2. Modem: ");
    if (g_app_state.modem_ready) {
        orione_modem_status_t status;
        if (orione_modem_get_status(&status) == ORIONE_OK) {
            DEBUG_PRINT("OK (CSQ=%d, Rete=%s)\r\n",
                       status.signal_quality,
                       status.network_registered ? "SI" : "NO");
            test_pass++;
        } else {
            DEBUG_PRINT("FAIL\r\n");
        }
    } else {
        DEBUG_PRINT("NON DISPONIBILE\r\n");
    }

    // Test 3: GPS
    DEBUG_PRINT("[TEST] 3. GPS: ");
    if (g_app_state.gps_ready) {
        gnss_data_t gps;
        if (gnss_get_position(&gps) == ORIONE_OK) {
            DEBUG_PRINT("OK (Sat=%d, HDOP=%.1f)\r\n",
                       gps.gps_satellites, gps.dop);
            test_pass++;
        } else {
            DEBUG_PRINT("NO FIX\r\n");
        }
    } else {
        DEBUG_PRINT("NON DISPONIBILE\r\n");
    }

    // Test 4: Camera
    DEBUG_PRINT("[TEST] 4. Camera: ");
    if (g_app_state.camera_ready) {
    	camera_image_info_t info;
        if (orione_camera_get_info(&info) == ORIONE_OK) {
            DEBUG_PRINT("OK (%d x %d)\r\n",info.width, info.height);
            test_pass++;
        } else {
            DEBUG_PRINT("FAIL\r\n");
        }
    } else {
        DEBUG_PRINT("NON DISPONIBILE\r\n");
    }

    DEBUG_PRINT("[TEST] Risultato: %d/%d test superati\r\n\r\n",
               test_pass, test_total);

    return (test_pass > 0) ? APP_OK : APP_ERROR;
}

/**
 * @brief Entra in modalità low power
 */
static void App_EnterLowPower(void)
{
    DEBUG_PRINT("[PWR] Entrata in low power mode\r\n");

    // Spegni modem
    if (g_app_state.modem_ready) {
        orione_modem_power_off();
        g_app_state.modem_ready = false;
    }

    // Spegni camera
    if (g_app_state.camera_ready) {
        orione_camera_power_off();
        g_app_state.camera_ready = false;
    }

    // Configura wake-up su interrupt sensori
    orione_sensors_enable_interrupt(true);

    g_app_state.state = SYS_STATE_LOW_POWER;
}

/**
 * @brief Esce dalla modalità low power
 */
static void App_ExitLowPower(void)
{
    DEBUG_PRINT("[PWR] Uscita da low power mode\r\n");

    g_app_state.state = SYS_STATE_OPERATIONAL;

    // Riaccendi modem se necessario
    if (!g_app_state.modem_ready && !g_system_config.low_power_enabled) {
        if (modem_power_on() == ORIONE_OK) {
            g_app_state.modem_ready = true;
        }
    }
}

/**
 * @brief Callback timer watchdog
 */
static void WatchdogTimerCallback(TimerHandle_t xTimer)
{
    static uint32_t wdt_count = 0;
    wdt_count++;

    // Dopo 3 timeout consecutivi, reset
    if (wdt_count > 3) {
        DEBUG_PRINT("[WDT] TIMEOUT! Reset sistema...\r\n");
        NVIC_SystemReset();
    }
}

/**
 * @brief Stampa banner di avvio
 */
static void App_PrintBanner(void)
{
    printf("\r\n");
    printf("=====================================\r\n");
    printf("       ORIONE GPS TRACKER V02       \r\n");
    printf("=====================================\r\n");
    printf("Firmware: %s\r\n", FIRMWARE_VERSION);
    printf("Build:    %s %s\r\n", __DATE__, __TIME__);
    printf("=====================================\r\n");
}

/**
 * @brief Ottieni stato applicazione
 */
app_state_t* App_GetState(void)
{
    return &g_app_state;
}

/**
 * @brief Ottieni configurazione sistema
 */
system_config_t* App_GetConfig(void)
{
    return &g_system_config;
}

/**
 * @brief Error handler
 */
void Error_Handler(void)
{
    __disable_irq();

    // LED rosso fisso
    HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_SET);

    while (1) {
        // Loop infinito
    }
}
