/**
  ******************************************************************************
  * @file           app_menu.c
  * @brief          Implementazione menu interattivo CLI per ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        1.0
  * @date           2024
  ******************************************************************************
  */

/* -------------------------------------------------------------------------- */
/* Includes                                                                   */
/* -------------------------------------------------------------------------- */

#include "app_menu.h"
#include "app_modes.h"
#include "app_comm.h"
#include "app_ota.h"
#include "orione_hal.h"
#include "orione_sensors.h"
#include "orione_modem.h"
#include "orione_gnss.h"
#include "orione_camera.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>

/* -------------------------------------------------------------------------- */
/* Private defines                                                            */
/* -------------------------------------------------------------------------- */

#define MENU_PROMPT                 "\r\n> "
#define MENU_CLEAR_SCREEN          "\033[2J\033[H"
#define MENU_LINE_SEPARATOR        "================================================"

/* -------------------------------------------------------------------------- */
/* Private types                                                              */
/* -------------------------------------------------------------------------- */

typedef struct {
    menu_state_t state;
    setup_state_t setup_state;
    char input_buffer[MENU_INPUT_BUFFER_SIZE];
    uint16_t input_index;
    uint32_t last_activity_time;
    bool waiting_for_key;

    /* Configurazioni temporanee durante setup */
    char temp_pin[8];
    char temp_apn[64];
    uint8_t temp_hour;
    uint8_t temp_minute;
} menu_context_t;

/* -------------------------------------------------------------------------- */
/* Private variables                                                          */
/* -------------------------------------------------------------------------- */

static menu_context_t menu_ctx = {0};
static OrionUART_t debug_uart;  /* UART per CLI */

/* Handle globali per accesso ai moduli */
extern modem_handle_t g_modem_handle;
extern sensors_handle_t g_sensors_handle;
extern gnss_handle_t g_gnss_handle;
extern camera_handle_t g_camera_handle;
extern system_config_t g_system_config;

/* -------------------------------------------------------------------------- */
/* Private function prototypes                                                */
/* -------------------------------------------------------------------------- */

static void print_header(void);
static void clear_input_buffer(void);
static bool is_valid_pin(const char *pin);
static bool is_valid_apn(const char *apn);
static bool is_valid_time(uint8_t hour, uint8_t minute);
static void process_menu_selection(uint8_t selection);
static menu_result_t setup_modem_pin(void);
static menu_result_t setup_modem_apn(void);
static menu_result_t setup_schedule_time(void);
//static const char* get_alarm_string(alarm_type_t alarm);

/* -------------------------------------------------------------------------- */
/* Public functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo menu
 */
app_status_t MENU_Init(void)
{
    /* Reset contesto */
    memset(&menu_ctx, 0, sizeof(menu_ctx));
    menu_ctx.state = MENU_STATE_IDLE;

    /* Inizializza UART debug */
    extern UART_HandleTypeDef huart1;
    if (Orion_UART_Init(&debug_uart, &huart1) != HAL_OK) {
        return APP_ERROR;
    }

    /* Clear console */
    MENU_Printf(MENU_CLEAR_SCREEN);

    return APP_OK;
}

/**
 * @brief Task principale del menu
 */
void MENU_Task(void)
{
    /* Se modalità operativa attiva, controlla solo comando QUIT */
    if (MODES_GetCurrentMode() != MODE_IDLE) {
        /* Controlla input per comando QUIT */
        if (Orion_UART_DataAvailable(&debug_uart)) {
            char ch;
            if (HAL_UART_Receive(debug_uart.huart, (uint8_t*)&ch, 1, 0) == HAL_OK) {
                menu_ctx.input_buffer[menu_ctx.input_index++] = ch;

                if (ch == '\n' || ch == '\r') {
                    menu_ctx.input_buffer[menu_ctx.input_index-1] = '\0';

                    /* Controlla comando QUIT */
                    if (strcasecmp(menu_ctx.input_buffer, "QUIT") == 0) {
                        MENU_HandleQuit();
                    }
                    clear_input_buffer();
                }

                /* Previeni overflow */
                if (menu_ctx.input_index >= MENU_INPUT_BUFFER_SIZE - 1) {
                    clear_input_buffer();
                }
            }
        }
        return;
    }

    /* Gestione menu principale */
    switch (menu_ctx.state) {
        case MENU_STATE_IDLE:
            /* Mostra menu principale */
            MENU_ShowMain();
            menu_ctx.state = MENU_STATE_MAIN;
            break;

        case MENU_STATE_MAIN:
        case MENU_STATE_WAITING_INPUT:
            /* Attende e processa input */
            if (Orion_UART_DataAvailable(&debug_uart)) {
                char ch;
                if (HAL_UART_Receive(debug_uart.huart, (uint8_t*)&ch, 1, 0) == HAL_OK) {
                    /* Echo carattere */
                    HAL_UART_Transmit(debug_uart.huart, (uint8_t*)&ch, 1, 10);

                    if (ch == '\n' || ch == '\r') {
                        menu_ctx.input_buffer[menu_ctx.input_index] = '\0';
                        MENU_ProcessInput(menu_ctx.input_buffer);
                        clear_input_buffer();
                    } else if (ch == '\b' || ch == 0x7F) {  /* Backspace */
                        if (menu_ctx.input_index > 0) {
                            menu_ctx.input_index--;
                            MENU_Printf("\b \b");
                        }
                    } else if (menu_ctx.input_index < MENU_INPUT_BUFFER_SIZE - 1) {
                        menu_ctx.input_buffer[menu_ctx.input_index++] = ch;
                    }
                }
            }
            break;

        case MENU_STATE_SETUP_MODEM:
            /* Gestito dalle funzioni handler */
            break;

        case MENU_STATE_TESTING:
            /* Test in corso, attendi completamento */
            break;

        case MENU_STATE_RUNNING:
            /* Modalità operativa attiva */
            break;
    }
}

/**
 * @brief Mostra il menu principale
 */
void MENU_ShowMain(void)
{
    print_header();
    MENU_Printf("\r\nMENU PRINCIPALE:\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("1. Setup Modem\r\n");
    MENU_Printf("2. Test Lettura sensori\r\n");
    MENU_Printf("3. Test invio lettura sensori\r\n");
    MENU_Printf("4. Test Invio immagine\r\n");
    MENU_Printf("5. Installazione dispositivo\r\n");
    MENU_Printf("6. Modalita' AUTO (avvio)\r\n");
    MENU_Printf("7. Aggiornamento Firmware OTA\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("Seleziona opzione (1-7): ");

    menu_ctx.state = MENU_STATE_WAITING_INPUT;
}

/**
 * @brief Processa input utente
 */
menu_result_t MENU_ProcessInput(const char *input)
{
    if (!input || strlen(input) == 0) {
        return MENU_RESULT_INVALID_INPUT;
    }

    /* Rimuovi spazi */
    while (*input == ' ') input++;

    /* Controlla comando QUIT */
    if (strcasecmp(input, "QUIT") == 0) {
        return MENU_HandleQuit();
    }

    /* Se in attesa di selezione menu */
    if (menu_ctx.state == MENU_STATE_WAITING_INPUT) {
        if (strlen(input) == 1 && input[0] >= '1' && input[0] <= '7') {
            uint8_t selection = input[0] - '0';
            process_menu_selection(selection);
            return MENU_RESULT_OK;
        } else {
            MENU_Printf("\r\nSelezione non valida. Riprova.\r\n");
            MENU_Printf("Seleziona opzione (1-7): ");
            return MENU_RESULT_INVALID_INPUT;
        }
    }

    return MENU_RESULT_OK;
}

/**
 * @brief Gestisce comando QUIT
 */
app_status_t MENU_HandleQuit(void)
{
    MENU_Printf("\r\n\r\n*** COMANDO QUIT RICEVUTO ***\r\n");

    /* Reset modalità a IDLE */
    MODES_Reset();

    /* Torna al menu principale */
    menu_ctx.state = MENU_STATE_IDLE;
    menu_ctx.setup_state = SETUP_IDLE;
    clear_input_buffer();

    MENU_Printf("Sistema in modalita' IDLE\r\n");
    Orion_Delay_ms(1000);

    return APP_OK;
}

/**
 * @brief Ottiene stato corrente del menu
 */
menu_state_t MENU_GetState(void)
{
    return menu_ctx.state;
}

/**
 * @brief Controlla se menu è attivo
 */
bool MENU_IsActive(void)
{
    return (menu_ctx.state != MENU_STATE_IDLE &&
            menu_ctx.state != MENU_STATE_RUNNING);
}

/* -------------------------------------------------------------------------- */
/* Menu Item Handlers                                                         */
/* -------------------------------------------------------------------------- */

/**
 * @brief Handler per Setup Modem (voce 1)
 */
menu_result_t MENU_SetupModem(void)
{
    menu_ctx.state = MENU_STATE_SETUP_MODEM;
    menu_ctx.setup_state = SETUP_PIN;

    MENU_Printf("\r\n\r\n=== SETUP MODEM ===\r\n");

    /* Step 1: PIN */
    menu_result_t result = setup_modem_pin();
    if (result != MENU_RESULT_OK) {
        goto exit_setup;
    }

    /* Step 2: APN */
    menu_ctx.setup_state = SETUP_APN;
    result = setup_modem_apn();
    if (result != MENU_RESULT_OK) {
        goto exit_setup;
    }

    /* Step 3: Orario invio */
    menu_ctx.setup_state = SETUP_SCHEDULE;
    result = setup_schedule_time();
    if (result != MENU_RESULT_OK) {
        goto exit_setup;
    }

    /* Applica configurazioni */
    MENU_Printf("\r\nApplico configurazioni...\r\n");

    /* Salva PIN in configurazione */
    strncpy(g_system_config.modem.sim_pin, menu_ctx.temp_pin, 7);

    /* Configura APN nel modem */
    if (Modem_SetAPN(&g_modem_handle, menu_ctx.temp_apn, "", "") != MODEM_OK) {
        MENU_Printf("Errore configurazione APN!\r\n");
        result = MENU_RESULT_ERROR;
        goto exit_setup;
    }

    /* Configura orario */
    if (MODES_SetSchedule(menu_ctx.temp_hour, menu_ctx.temp_minute) != APP_OK) {
        MENU_Printf("Errore configurazione orario!\r\n");
        result = MENU_RESULT_ERROR;
        goto exit_setup;
    }

    MENU_Printf("Configurazione completata con successo!\r\n");
    g_system_config.modem.apn[0] = '\0';
    strncpy(g_system_config.modem.apn, menu_ctx.temp_apn, 63);
    g_system_config.schedule.send_hour = menu_ctx.temp_hour;
    g_system_config.schedule.send_minute = menu_ctx.temp_minute;
    g_system_config.schedule.enabled = true;

    result = MENU_RESULT_OK;

exit_setup:
    MENU_WaitKey("\r\nPremi un tasto per continuare...");
    menu_ctx.state = MENU_STATE_IDLE;
    menu_ctx.setup_state = SETUP_IDLE;
    return result;
}

/**
 * @brief Handler per Test Lettura Sensori (voce 2)
 */
menu_result_t MENU_TestReadSensors(void)
{
    MENU_Printf("\r\n\r\n=== TEST LETTURA SENSORI ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    menu_ctx.state = MENU_STATE_TESTING;

    /* Lettura accelerometro/inclinazione */
    MENU_Printf("\nLETTURA INCLINAZIONE:\r\n");
    sensors_tilt_data_t tilt_data;
    if (Sensors_ReadTilt(&g_sensors_handle, &tilt_data) == SENSORS_OK) {
        MENU_Printf("  Inclinazione X: %.1f gradi\r\n", tilt_data.tilt_x_deg);
        MENU_Printf("  Inclinazione Y: %.1f gradi\r\n", tilt_data.tilt_y_deg);
        MENU_Printf("  Raw X/Y/Z: %d / %d / %d\r\n",
                   tilt_data.raw_x, tilt_data.raw_y, tilt_data.raw_z);
    } else {
        MENU_Printf("  ERRORE lettura inclinazione!\r\n");
    }

    /* Lettura temperatura */
    MENU_Printf("\nLETTURA TEMPERATURA:\r\n");
    sensors_temp_data_t temp_data;
    if (Sensors_ReadTemperature(&g_sensors_handle, &temp_data) == SENSORS_OK) {
        MENU_Printf("  Temperatura: %.1f C\r\n", temp_data.temperature_c);
        if (temp_data.over_threshold) {
            MENU_Printf("  ALLARME: Sopra soglia!\r\n");
        }
        if (temp_data.under_threshold) {
            MENU_Printf("  ALLARME: Sotto soglia!\r\n");
        }
    } else {
        MENU_Printf("  ERRORE lettura temperatura!\r\n");
    }

    /* ID dispositivo (IMEI modem) */
    MENU_Printf("\nID DISPOSITIVO:\r\n");
    char imei[32];
    if (Modem_GetIMEI(&g_modem_handle, imei) == MODEM_OK) {
        MENU_Printf("  IMEI: %s\r\n", imei);
    } else {
        MENU_Printf("  IMEI: Non disponibile\r\n");
    }

    /* Posizione GPS */
    MENU_Printf("\nPOSIZIONE GPS:\r\n");
    gnss_position_t gps_data;
    if (GNSS_GetPosition(&g_gnss_handle, &gps_data) == GNSS_OK && gps_data.valid) {
        MENU_Printf("  Fix: %s\r\n", gps_data.valid ? "SI" : "NO");
        MENU_Printf("  Latitudine: %.6f\r\n", gps_data.latitude);
        MENU_Printf("  Longitudine: %.6f\r\n", gps_data.longitude);
        MENU_Printf("  Satelliti: %d\r\n", gps_data.satellites);
    } else {
        MENU_Printf("  Fix: NO\r\n");
        MENU_Printf("  Posizione non disponibile\r\n");
    }

    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_WaitKey("\r\nPremi un tasto per continuare...");

    menu_ctx.state = MENU_STATE_IDLE;
    return MENU_RESULT_OK;
}

/**
 * @brief Handler per Test Invio Sensori (voce 3)
 */
menu_result_t MENU_TestSendSensors(void)
{
    MENU_Printf("\r\n\r\n=== TEST INVIO LETTURA SENSORI ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    menu_ctx.state = MENU_STATE_TESTING;

    /* Leggi sensori */
    MENU_Printf("Lettura sensori in corso...\r\n");

    sensor_data_t sensor_data = {0};

    /* Leggi inclinazione */
    sensors_tilt_data_t tilt;
    if (Sensors_ReadTilt(&g_sensors_handle, &tilt) == SENSORS_OK) {
        sensor_data.accel.tilt_x_deg = tilt.tilt_x_deg;
        sensor_data.accel.tilt_y_deg = tilt.tilt_y_deg;
        sensor_data.valid = true;
    }

    /* Leggi temperatura */
    sensors_temp_data_t temp;
    if (Sensors_ReadTemperature(&g_sensors_handle, &temp) == SENSORS_OK) {
        sensor_data.temp.temperature_c = temp.temperature_c;
        sensor_data.temp.alarm_active = temp.over_threshold;
    }

    /* Leggi batteria */
	sensors_battery_data_t battery;
	if (Sensors_ReadBattery(&g_sensors_handle, &battery) == SENSORS_OK) {
		sensor_data.battery_v = battery.voltage_v;
	}

    /* Leggi GPS */
    gps_position_t gps_pos = {0};
    gnss_position_t gnss;
    if (GNSS_GetPosition(&g_gnss_handle, &gnss) == GNSS_OK && gnss.valid) {
        gps_pos.latitude = gnss.latitude;
        gps_pos.longitude = gnss.longitude;
        gps_pos.fix_quality = gnss.satellites > 0 ? 1 : 0;
        gps_pos.valid = true;
    }

    /* Prepara invio */
    MENU_Printf("\nInvio dati al server...\r\n");
    MENU_Printf("Endpoint: %s%s\r\n", SERVER_URL, ENDPOINT_DATA);

    /* Mostra JSON che verrà inviato */
    MENU_Printf("\nJSON:\r\n{\r\n");
    char imei[32];
    Modem_GetIMEI(&g_modem_handle, imei);
    MENU_Printf("  \"id\": \"%s\",\r\n", imei);
    MENU_Printf("  \"tiltx\": %.1f,\r\n", sensor_data.accel.tilt_x_deg);
    MENU_Printf("  \"tilty\": %.1f,\r\n", sensor_data.accel.tilt_y_deg);
    MENU_Printf("  \"temperatura\": %.1f,\r\n", sensor_data.temp.temperature_c);
    MENU_Printf("  \"batteria\": %.2f,\r\n", sensor_data.battery_v);
    MENU_Printf("  \"lat\": %.6f,\r\n", gps_pos.latitude);
    MENU_Printf("  \"lng\": %.6f,\r\n", gps_pos.longitude);
    MENU_Printf("  \"gps_fix\": %d,\r\n", gps_pos.valid ? 1 : 0);
    MENU_Printf("  \"flag\": \"NONE\"\r\n");
    MENU_Printf("}\r\n");

    /* Invia dati */
    app_status_t result = COMM_SendData(&g_modem_handle, &sensor_data,
                                        gps_pos.valid ? &gps_pos : NULL,
                                        ALARM_NONE);

    if (result == APP_OK) {
        MENU_Printf("\nINVIO COMPLETATO CON SUCCESSO!\r\n");
    } else {
        MENU_Printf("\nERRORE INVIO DATI! (Codice: %d)\r\n", result);
    }

    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_WaitKey("\r\nPremi un tasto per continuare...");

    menu_ctx.state = MENU_STATE_IDLE;
    return result == APP_OK ? MENU_RESULT_OK : MENU_RESULT_ERROR;
}

/**
 * @brief Handler per Test Invio Immagine (voce 4)
 */
menu_result_t MENU_TestSendImage(void)
{
    MENU_Printf("\r\n\r\n=== TEST INVIO IMMAGINE ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    menu_ctx.state = MENU_STATE_TESTING;

    /* Acquisizione immagine */
    MENU_Printf("Acquisizione immagine dalla camera...\r\n");

    camera_error_t cam_err = camera_capture(&g_camera_handle);
    if (cam_err != CAMERA_OK) {
        MENU_Printf("ERRORE acquisizione immagine! (Codice: %d)\r\n", cam_err);
        MENU_WaitKey("\r\nPremi un tasto per continuare...");
        menu_ctx.state = MENU_STATE_IDLE;
        return MENU_RESULT_ERROR;
    }

    /* Ottieni info immagine */
    uint8_t *image_data;
    uint32_t image_size;
    camera_get_last_image(&g_camera_handle, &image_data, &image_size);

    MENU_Printf("Immagine acquisita: %lu bytes\r\n", image_size);

    /* Verifica JPEG */
    if (camera_verify_jpeg(image_data, image_size)) {
        MENU_Printf("Validazione JPEG: OK\r\n");
    } else {
        MENU_Printf("ATTENZIONE: Formato JPEG non valido!\r\n");
    }

    /* Prepara URL */
    char imei[32];
    Modem_GetIMEI(&g_modem_handle, imei);

    MENU_Printf("\nInvio immagine al server...\r\n");
    MENU_Printf("URL: %s%s?id=%s\r\n", SERVER_URL, ENDPOINT_IMAGE, imei);

    /* Invia immagine */
    app_status_t result = COMM_SendImage(&g_modem_handle, image_data, image_size);

    if (result == APP_OK) {
        MENU_Printf("\nINVIO IMMAGINE COMPLETATO!\r\n");
    } else {
        MENU_Printf("\nERRORE INVIO IMMAGINE! (Codice: %d)\r\n", result);
        MENU_Printf("Nota: Funzione camera non ancora implementata completamente.\r\n");
    }

    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_WaitKey("\r\nPremi un tasto per continuare...");

    menu_ctx.state = MENU_STATE_IDLE;
    return result == APP_OK ? MENU_RESULT_OK : MENU_RESULT_ERROR;
}

/**
 * @brief Handler per Installazione Dispositivo (voce 5)
 */
menu_result_t MENU_InstallDevice(void)
{
    MENU_Printf("\r\n\r\n=== INSTALLAZIONE DISPOSITIVO ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    menu_ctx.state = MENU_STATE_TESTING;

    MENU_Printf("Eseguo procedura di installazione completa...\r\n\n");

    /* Step 1: Invio dati sensori */
    MENU_Printf("[1/2] Invio lettura sensori...\r\n");

    sensor_data_t sensor_data = {0};
    sensors_tilt_data_t tilt;
    sensors_temp_data_t temp;

    if (Sensors_ReadTilt(&g_sensors_handle, &tilt) == SENSORS_OK) {
        sensor_data.accel.tilt_x_deg = tilt.tilt_x_deg;
        sensor_data.accel.tilt_y_deg = tilt.tilt_y_deg;
        sensor_data.valid = true;
    }

    if (Sensors_ReadTemperature(&g_sensors_handle, &temp) == SENSORS_OK) {
        sensor_data.temp.temperature_c = temp.temperature_c;
    }

    gps_position_t gps_pos = {0};
    gnss_position_t gnss;
    if (GNSS_GetPosition(&g_gnss_handle, &gnss) == GNSS_OK) {
        gps_pos.latitude = gnss.latitude;
        gps_pos.longitude = gnss.longitude;
        gps_pos.valid = gnss.valid;
    }

    app_status_t result1 = COMM_SendData(&g_modem_handle, &sensor_data,
                                         gps_pos.valid ? &gps_pos : NULL,
                                         ALARM_NONE);

    if (result1 == APP_OK) {
        MENU_Printf("      -> Invio sensori: OK\r\n");
    } else {
        MENU_Printf("      -> Invio sensori: ERRORE!\r\n");
    }

    /* Step 2: Invio immagine */
    MENU_Printf("\n[2/2] Invio immagine camera...\r\n");

    camera_error_t cam_err = camera_capture(&g_camera_handle);
    if (cam_err == CAMERA_OK) {
        uint8_t *image_data;
        uint32_t image_size;
        camera_get_last_image(&g_camera_handle, &image_data, &image_size);

        app_status_t result2 = COMM_SendImage(&g_modem_handle, image_data, image_size);

        if (result2 == APP_OK) {
            MENU_Printf("      -> Invio immagine: OK\r\n");
        } else {
            MENU_Printf("      -> Invio immagine: ERRORE!\r\n");
        }
    } else {
        MENU_Printf("      -> Acquisizione immagine: ERRORE!\r\n");
    }

    /* Risultato finale */
    MENU_Printf("\n%s\r\n", MENU_LINE_SEPARATOR);
    if (result1 == APP_OK) {
        MENU_Printf("INSTALLAZIONE COMPLETATA CON SUCCESSO!\r\n");
        MENU_Printf("Il dispositivo e' pronto per l'uso.\r\n");
    } else {
        MENU_Printf("INSTALLAZIONE COMPLETATA CON ERRORI\r\n");
        MENU_Printf("Verificare connessione e riprovare.\r\n");
    }

    MENU_WaitKey("\r\nPremi un tasto per continuare...");

    menu_ctx.state = MENU_STATE_IDLE;
    return result1 == APP_OK ? MENU_RESULT_OK : MENU_RESULT_ERROR;
}

/**
 * @brief Handler per Avvio Modalità AUTO (voce 6)
 */
menu_result_t MENU_StartAuto(void)
{
    MENU_Printf("\r\n\r\n=== AVVIO MODALITA' AUTO ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    MENU_Printf("Configurazione modalita' AUTO...\r\n");

    /* Imposta modalità AUTO */
    app_status_t result = MODES_SetMode(MODE_AUTO);

    if (result == APP_OK) {
        MENU_Printf("\nModalita' AUTO attivata con successo!\r\n");
        MENU_Printf("\nIl sistema ora:\r\n");
        MENU_Printf("- Monitora vibrazioni con accelerometro\r\n");
        MENU_Printf("- Gestisce timer 90 minuti e 48 ore\r\n");
        MENU_Printf("- Invia dati secondo la business logic\r\n");
        MENU_Printf("- Passa in low power quando possibile\r\n");
        MENU_Printf("\nPer tornare al menu, inviare comando QUIT\r\n");

        menu_ctx.state = MENU_STATE_RUNNING;

        Orion_Delay_ms(3000);

        /* Il sistema ora è in modalità AUTO */
        MENU_Printf("\n>>> Sistema in modalita' AUTO <<<\r\n");

    } else {
        MENU_Printf("\nERRORE attivazione modalita' AUTO!\r\n");
        MENU_Printf("Verificare configurazione sistema.\r\n");
        MENU_WaitKey("\r\nPremi un tasto per continuare...");
        menu_ctx.state = MENU_STATE_IDLE;
    }

    return result == APP_OK ? MENU_RESULT_OK : MENU_RESULT_ERROR;
}

/**
 * @brief Handler per Aggiornamento OTA Firmware (voce 7)
 */
menu_result_t MENU_OTAUpdate(void)
{
    char firmware_url[256];
    static ota_handle_t ota_handle = {0};

    MENU_Printf("\r\n\r\n=== AGGIORNAMENTO FIRMWARE OTA ===\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("\nQuesta funzione scarichera' un nuovo firmware via HTTPS\r\n");
    MENU_Printf("e aggiornerà il dispositivo.\r\n\r\n");
    MENU_Printf("ATTENZIONE: Il dispositivo si riavviera' al termine!\r\n\r\n");

    /* Richiedi URL firmware */
    MENU_Printf("Inserisci URL firmware (HTTPS):\r\n");
    MENU_Printf("  Esempio: https://server.com/firmware/orione_v2.0.bin\r\n");
    MENU_Printf("  URL: ");

    if (MENU_ReadLine(firmware_url, sizeof(firmware_url), 60000) != APP_OK) {
        MENU_Printf("\r\nTimeout inserimento URL!\r\n");
        MENU_WaitKey("\r\nPremi un tasto per continuare...");
        menu_ctx.state = MENU_STATE_IDLE;
        return MENU_RESULT_TIMEOUT;
    }

    /* Verifica URL non vuoto */
    if (strlen(firmware_url) == 0) {
        MENU_Printf("\r\nURL non valido!\r\n");
        MENU_WaitKey("\r\nPremi un tasto per continuare...");
        menu_ctx.state = MENU_STATE_IDLE;
        return MENU_RESULT_INVALID_INPUT;
    }

    MENU_Printf("\r\n\r\n%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("INIZIO DOWNLOAD FIRMWARE OTA\r\n");
    MENU_Printf("%s\r\n\r\n", MENU_LINE_SEPARATOR);

    /* 1. Inizializza OTA */
    MENU_Printf("[1/5] Inizializzazione modulo OTA...\r\n");
    ota_error_t ota_err = OTA_Init(&ota_handle, &g_modem_handle);
    if (ota_err != OTA_OK) {
        MENU_Printf("      [ERRORE] Inizializzazione OTA fallita: %s\r\n",
                    OTA_GetErrorString(ota_err));
        goto ota_error;
    }
    MENU_Printf("      [OK] Modulo OTA pronto\r\n\r\n");

    /* 2. Verifica modem connesso */
    MENU_Printf("[2/5] Verifica connessione modem...\r\n");
    if (Modem_GetState(&g_modem_handle) != MODEM_STATE_CONNECTED) {
        MENU_Printf("      [AVVISO] Modem non connesso, connessione in corso...\r\n");

        if (Modem_PowerOn(&g_modem_handle) != MODEM_OK) {
            MENU_Printf("      [ERRORE] Power On modem fallito!\r\n");
            goto ota_error;
        }

        if (Modem_ConnectNetwork(&g_modem_handle) != MODEM_OK) {
            MENU_Printf("      [ERRORE] Connessione rete fallita!\r\n");
            MENU_Printf("      Verificare SIM, APN e copertura rete.\r\n");
            goto ota_error;
        }
    }
    MENU_Printf("      [OK] Modem connesso alla rete\r\n\r\n");

    /* 3. Download firmware */
    MENU_Printf("[3/5] Download firmware da: %s\r\n", firmware_url);
    MENU_Printf("      Attendere, questa operazione puo' richiedere diversi minuti...\r\n\r\n");

    ota_err = OTA_DownloadWithRetry(&ota_handle, firmware_url, 3);
    if (ota_err != OTA_OK) {
        MENU_Printf("\r\n      [ERRORE] Download fallito: %s\r\n",
                    OTA_GetErrorString(ota_err));
        goto ota_error;
    }
    MENU_Printf("\r\n      [OK] Download completato con successo!\r\n\r\n");

    /* 4. Verifica firmware */
    MENU_Printf("[4/5] Verifica integrita' firmware...\r\n");
    /* Verifica già eseguita in OTA_Download */
    if (OTA_GetState(&ota_handle) != OTA_STATE_READY) {
        MENU_Printf("      [ERRORE] Stato OTA non valido!\r\n");
        goto ota_error;
    }
    MENU_Printf("      [OK] Firmware verificato e pronto\r\n\r\n");

    /* 5. Attivazione e reboot */
    MENU_Printf("[5/5] Attivazione aggiornamento...\r\n");
    MENU_Printf("      Il dispositivo si riavviera' tra 5 secondi...\r\n\r\n");

    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("AGGIORNAMENTO IN CORSO - NON SPEGNERE!\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    /* Countdown */
    for (int i = 5; i > 0; i--) {
        MENU_Printf("  %d...\r\n", i);
        Orion_Delay_ms(1000);
    }

    /* Attiva update e riavvia */
    ota_err = OTA_ActivateUpdate(&ota_handle);

    /* Se arriviamo qui, c'è stato un errore (normalmente non torna mai) */
    MENU_Printf("\r\n[ERRORE] Attivazione fallita: %s\r\n",
                OTA_GetErrorString(ota_err));

ota_error:
    MENU_Printf("\r\n%s\r\n", MENU_LINE_SEPARATOR);
    MENU_Printf("AGGIORNAMENTO OTA FALLITO\r\n");
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);

    /* Cleanup */
    MENU_Printf("\nPulizia risorse...\r\n");
    OTA_Cleanup(&ota_handle);

    MENU_WaitKey("\r\nPremi un tasto per continuare...");
    menu_ctx.state = MENU_STATE_IDLE;
    return MENU_RESULT_ERROR;
}

/* -------------------------------------------------------------------------- */
/* Utility Functions                                                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief Legge una linea di input dalla console
 */
app_status_t MENU_ReadLine(char *buffer, uint16_t max_len, uint32_t timeout_ms)
{
    if (!buffer || max_len == 0) {
        return APP_INVALID_PARAM;
    }

    uint32_t start_time = Orion_GetTick();
    uint16_t index = 0;

    while (index < max_len - 1) {
        /* Controlla timeout */
        if (timeout_ms > 0 && (Orion_GetTick() - start_time) > timeout_ms) {
            return APP_TIMEOUT;
        }

        if (Orion_UART_DataAvailable(&debug_uart)) {
            char ch;
            if (HAL_UART_Receive(debug_uart.huart, (uint8_t*)&ch, 1, 10) == HAL_OK) {
                /* Echo */
                HAL_UART_Transmit(debug_uart.huart, (uint8_t*)&ch, 1, 10);

                if (ch == '\n' || ch == '\r') {
                    buffer[index] = '\0';
                    MENU_Printf("\r\n");
                    return APP_OK;
                } else if (ch == '\b' || ch == 0x7F) {  /* Backspace */
                    if (index > 0) {
                        index--;
                        MENU_Printf("\b \b");
                    }
                } else if (ch >= 32 && ch < 127) {  /* Carattere stampabile */
                    buffer[index++] = ch;
                }
            }
        }

        Orion_Delay_ms(10);
    }

    buffer[index] = '\0';
    return APP_OK;
}

/**
 * @brief Stampa messaggio formattato sulla console
 */
void MENU_Printf(const char *format, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    HAL_UART_Transmit(debug_uart.huart, (uint8_t*)buffer, strlen(buffer), HAL_MAX_DELAY);
}

/**
 * @brief Stampa linea separatrice
 */
void MENU_PrintSeparator(void)
{
    MENU_Printf("%s\r\n", MENU_LINE_SEPARATOR);
}

/**
 * @brief Attende pressione tasto per continuare
 */
void MENU_WaitKey(const char *message)
{
    if (message) {
        MENU_Printf("%s", message);
    } else {
        MENU_Printf("Premi un tasto per continuare...");
    }

    /* Attendi carattere */
    while (!Orion_UART_DataAvailable(&debug_uart)) {
        Orion_Delay_ms(50);
    }

    /* Consuma carattere */
    uint8_t dummy;
    HAL_UART_Receive(debug_uart.huart, &dummy, 1, 100);

    MENU_Printf("\r\n");
}

/* -------------------------------------------------------------------------- */
/* Private functions                                                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief Stampa header menu
 */
static void print_header(void)
{
    MENU_Printf(MENU_CLEAR_SCREEN);
    MENU_Printf("================================================\r\n");
    MENU_Printf("     ORIONE GPS TRACKER - FIRMWARE v%s\r\n", FIRMWARE_VERSION);
    MENU_Printf("================================================\r\n");
}

/**
 * @brief Pulisce buffer input
 */
static void clear_input_buffer(void)
{
    memset(menu_ctx.input_buffer, 0, MENU_INPUT_BUFFER_SIZE);
    menu_ctx.input_index = 0;
}

/**
 * @brief Valida PIN SIM
 */
static bool is_valid_pin(const char *pin)
{
    if (!pin || strlen(pin) < 4 || strlen(pin) > 8) {
        return false;
    }

    for (int i = 0; pin[i]; i++) {
        if (!isdigit(pin[i])) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Valida APN
 */
static bool is_valid_apn(const char *apn)
{
    if (!apn || strlen(apn) == 0 || strlen(apn) > 63) {
        return false;
    }

    /* APN può contenere lettere, numeri, punti e trattini */
    for (int i = 0; apn[i]; i++) {
        char c = apn[i];
        if (!isalnum(c) && c != '.' && c != '-') {
            return false;
        }
    }

    return true;
}

/**
 * @brief Valida orario
 */
static bool is_valid_time(uint8_t hour, uint8_t minute)
{
    return (hour < 24 && minute < 60);
}

/**
 * @brief Processa selezione menu
 */
static void process_menu_selection(uint8_t selection)
{
    switch (selection) {
        case MENU_SETUP_MODEM:
            MENU_SetupModem();
            break;

        case MENU_TEST_READ_SENSORS:
            MENU_TestReadSensors();
            break;

        case MENU_TEST_SEND_SENSORS:
            MENU_TestSendSensors();
            break;

        case MENU_TEST_SEND_IMAGE:
            MENU_TestSendImage();
            break;

        case MENU_INSTALL_DEVICE:
            MENU_InstallDevice();
            break;

        case MENU_START_AUTO:
            MENU_StartAuto();
            break;

        case MENU_OTA_UPDATE:
            MENU_OTAUpdate();
            break;

        default:
            MENU_Printf("\r\nOpzione non valida!\r\n");
            break;
    }
}

/**
 * @brief Setup modem - inserimento PIN
 */
static menu_result_t setup_modem_pin(void)
{
    char input[32];

    MENU_Printf("\n1. INSERIMENTO PIN SIM\r\n");
    MENU_Printf("   PIN attuale: %s\r\n",
               strlen(g_system_config.modem.sim_pin) > 0 ? "****" : "[non configurato]");
    MENU_Printf("   Inserisci nuovo PIN (4-8 cifre, ENTER per mantenere): ");

    if (MENU_ReadLine(input, sizeof(input), 30000) != APP_OK) {
        MENU_Printf("\r\nTimeout inserimento!\r\n");
        return MENU_RESULT_TIMEOUT;
    }

    if (strlen(input) > 0) {
        if (!is_valid_pin(input)) {
            MENU_Printf("   PIN non valido! Deve essere 4-8 cifre.\r\n");
            return MENU_RESULT_INVALID_INPUT;
        }
        strncpy(menu_ctx.temp_pin, input, 7);
        MENU_Printf("   PIN aggiornato.\r\n");
    } else {
        strncpy(menu_ctx.temp_pin, g_system_config.modem.sim_pin, 7);
        MENU_Printf("   PIN mantenuto.\r\n");
    }

    return MENU_RESULT_OK;
}

/**
 * @brief Setup modem - inserimento APN
 */
static menu_result_t setup_modem_apn(void)
{
    char input[128];

    MENU_Printf("\n2. INSERIMENTO APN\r\n");
    MENU_Printf("   APN attuale: %s\r\n",
               strlen(g_system_config.modem.apn) > 0 ?
               g_system_config.modem.apn : APN_DEFAULT);
    MENU_Printf("   Inserisci nuovo APN (ENTER per default '%s'): ", APN_DEFAULT);

    if (MENU_ReadLine(input, sizeof(input), 30000) != APP_OK) {
        MENU_Printf("\r\nTimeout inserimento!\r\n");
        return MENU_RESULT_TIMEOUT;
    }

    if (strlen(input) > 0) {
        if (!is_valid_apn(input)) {
            MENU_Printf("   APN non valido!\r\n");
            return MENU_RESULT_INVALID_INPUT;
        }
        strncpy(menu_ctx.temp_apn, input, 63);
    } else {
        strncpy(menu_ctx.temp_apn, APN_DEFAULT, 63);
    }

    MENU_Printf("   APN configurato: %s\r\n", menu_ctx.temp_apn);

    return MENU_RESULT_OK;
}

/**
 * @brief Setup orario invio schedulato
 */
static menu_result_t setup_schedule_time(void)
{
    char input[32];

    MENU_Printf("\n3. ORARIO INVIO DATI\r\n");
    MENU_Printf("   Orario attuale: %02d:%02d\r\n",
               g_system_config.schedule.send_hour,
               g_system_config.schedule.send_minute);
    MENU_Printf("   Inserisci nuovo orario (HH:MM, ENTER per 12:00): ");

    if (MENU_ReadLine(input, sizeof(input), 30000) != APP_OK) {
        MENU_Printf("\r\nTimeout inserimento!\r\n");
        return MENU_RESULT_TIMEOUT;
    }

    if (strlen(input) > 0) {
        int hour, minute;
        if (sscanf(input, "%d:%d", &hour, &minute) != 2) {
            MENU_Printf("   Formato non valido! Usa HH:MM\r\n");
            return MENU_RESULT_INVALID_INPUT;
        }

        if (!is_valid_time(hour, minute)) {
            MENU_Printf("   Orario non valido!\r\n");
            return MENU_RESULT_INVALID_INPUT;
        }

        menu_ctx.temp_hour = hour;
        menu_ctx.temp_minute = minute;
    } else {
        menu_ctx.temp_hour = DEFAULT_SEND_HOUR;
        menu_ctx.temp_minute = DEFAULT_SEND_MINUTE;
    }

    MENU_Printf("   Orario configurato: %02d:%02d\r\n",
               menu_ctx.temp_hour, menu_ctx.temp_minute);

    return MENU_RESULT_OK;
}

/**
 * @brief Converte tipo allarme in stringa
 */
/*
static const char* get_alarm_string(alarm_type_t alarm)
{
    switch (alarm) {
        case ALARM_NONE:               return "NONE";
        case ALARM_INCLINAZIONE_ON:    return "ALLARME_INCLINAZIONE_ON";
        case ALARM_INCLINAZIONE_OFF:   return "ALLARME_INCLINAZIONE_OFF";
        case ALARM_TEMPERATURA_ON:     return "ALLARME_TEMPERATURA_ON";
        case ALARM_TEMPERATURA_OFF:    return "ALLARME_TEMPERATURA_OFF";
        default:                       return "UNKNOWN";
    }
}
*/

/* End of file ---------------------------------------------------------------*/
