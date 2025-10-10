/**
 * @file    app_menu.c
 * @brief   Implementazione sistema menu interattivo CLI per ORIONE GPS Tracker
 * @version 1.0
 * @date    2025
 *
 * Menu principale con 6 opzioni come da business logic.
 * Supporta comando QUIT globale per tornare al menu da qualsiasi modalità.
 */

/* ==================================================================== */
/*                              INCLUDES                               */
/* ==================================================================== */

#include "app_menu.h"
#include "app_config.h"
#include "app_types.h"
#include "app_main.h"
#include "app_modes.h"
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

// Standard C
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>

/* ==================================================================== */
/*                         VARIABILI PRIVATE                           */
/* ==================================================================== */

static menu_context_t menu_ctx = {
    .state = MENU_STATE_INIT,
    .active = false,
    .last_activity_time = 0,
    .rx_index = 0,
    .echo_enabled = true
};

// Buffer per printf formattato
static char print_buffer[MENU_TX_BUFFER_SIZE];

// Configurazione temporanea per setup modem
static struct {
    char pin[8];
    char apn[64];
    uint8_t send_hour;
    uint8_t send_minute;
} temp_setup;

/* ==================================================================== */
/*                         PROTOTIPI PRIVATI                           */
/* ==================================================================== */

static void Menu_ProcessChar(char ch);
static menu_command_t Menu_ParseCommand(const char* input);
static void Menu_ExecuteCommand(menu_command_t cmd);
static void Menu_ReadSensors(void);
static void Menu_SendDataJSON(void);
static void Menu_SendImage(void);
static void Menu_PrintLine(void);
static bool Menu_ReadLine(char* buffer, uint16_t max_len, uint32_t timeout_ms);

/* ==================================================================== */
/*                     IMPLEMENTAZIONE PUBBLICA                        */
/* ==================================================================== */

/**
 * @brief Inizializza il sistema menu
 */
app_status_t Menu_Init(void)
{
    menu_ctx.state = MENU_STATE_INIT;
    menu_ctx.active = true;
    menu_ctx.last_activity_time = HAL_GetTick();
    menu_ctx.rx_index = 0;
    menu_ctx.echo_enabled = true;

    memset(menu_ctx.rx_buffer, 0, sizeof(menu_ctx.rx_buffer));
    memset(&temp_setup, 0, sizeof(temp_setup));

    // Configura UART debug
    orione_hal_uart_config(HAL_UART_DEBUG, DEBUG_UART_BAUDRATE);

    DEBUG_PRINT("[MENU] Sistema menu inizializzato\r\n");

    return APP_OK;
}

/**
 * @brief Processo principale del menu
 */
void Menu_Process(void)
{
    // Se menu non attivo, controlla solo QUIT
    if (!menu_ctx.active) {
        if (Menu_CheckQuit()) {
            menu_ctx.active = true;
            menu_ctx.state = MENU_STATE_SHOW_MAIN;
            DEBUG_PRINT("[MENU] Riattivato da comando QUIT\r\n");
        }
        return;
    }

    // Gestione stati menu
    switch (menu_ctx.state) {
        case MENU_STATE_INIT:
            menu_ctx.state = MENU_STATE_SHOW_MAIN;
            break;

        case MENU_STATE_SHOW_MAIN:
            Menu_ShowMain();
            menu_ctx.state = MENU_STATE_WAIT_INPUT;
            menu_ctx.rx_index = 0;
            memset(menu_ctx.rx_buffer, 0, sizeof(menu_ctx.rx_buffer));
            break;

        case MENU_STATE_WAIT_INPUT:
            {
                char ch;
                if (hal_uart_receive(HAL_UART_DEBUG, (uint8_t*)&ch, 1, 10) == HAL_OK) {
                    Menu_ProcessChar(ch);
                    menu_ctx.last_activity = HAL_GetTick();
                }

                // Check timeout inattività
                if (HAL_GetTick() - menu_ctx.last_activity > MENU_TIMEOUT_MS) {
                    Menu_Print("\r\n[TIMEOUT] Menu disattivato per inattivita'\r\n");
                    menu_ctx.active = false;
                    menu_ctx.state = MENU_STATE_INACTIVE;
                }
            }
            break;

        case MENU_STATE_PROCESS_CMD:
            // Comando in esecuzione
            break;

        case MENU_STATE_INACTIVE:
            // Menu inattivo, controlla QUIT
            if (Menu_CheckQuit()) {
                menu_ctx.active = true;
                menu_ctx.state = MENU_STATE_SHOW_MAIN;
            }
            break;
    }
}

/**
 * @brief Mostra il menu principale
 */
void Menu_ShowMain(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("        ORIONE GPS TRACKER V02\r\n");
    Menu_Print("          MENU PRINCIPALE\r\n");
    Menu_PrintLine();
    Menu_Print("\r\n");
    Menu_Print("1. Setup Modem\r\n");
    Menu_Print("2. Test Lettura sensori\r\n");
    Menu_Print("3. Test invio lettura sensori\r\n");
    Menu_Print("4. Test Invio immagine\r\n");
    Menu_Print("5. Installazione dispositivo\r\n");
    Menu_Print("6. Modalita' AUTO (avvio)\r\n");
    Menu_Print("\r\n");
    Menu_PrintLine();
    Menu_Print("Scelta: ");
}

/**
 * @brief Controlla se ricevuto comando QUIT
 */
bool Menu_CheckQuit(void)
{
    static char quit_buffer[5] = {0};
    static uint8_t quit_index = 0;
    char ch;

    // Leggi carattere disponibile
    if (orione_hal_uart_receive(HAL_UART_DEBUG, (uint8_t*)&ch, 1, 1) == ORIONE_OK) {
        // Converti in maiuscolo
        ch = toupper(ch);

        // Aggiungi al buffer QUIT
        quit_buffer[quit_index++] = ch;

        // Controlla se abbiamo "QUIT"
        if (quit_index >= 4) {
            if (strncmp(quit_buffer, "QUIT", 4) == 0) {
                quit_index = 0;
                memset(quit_buffer, 0, sizeof(quit_buffer));

                // Notifica cambio modalità
                DEBUG_PRINT("[MENU] Comando QUIT ricevuto - Ritorno a modalita' IDLE\r\n");

                // Imposta modalità IDLE
                app_state_t* app_state = App_GetState();
                app_state->mode = MODE_IDLE;

                return true;
            }

            // Shift buffer
            memmove(quit_buffer, quit_buffer + 1, 4);
            quit_index = 4;
        }
    }

    return false;
}

/* ==================================================================== */
/*                      HANDLER MENU PRINCIPALI                        */
/* ==================================================================== */

/**
 * @brief Setup Modem (Menu 1)
 */
void Menu_HandleSetupModem(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("         1. SETUP MODEM\r\n");
    Menu_PrintLine();

    system_config_t* config = App_GetConfig();
    char input[64];

    // 1.1 Inserire PIN
    Menu_Print("\r\n1.1 Inserire PIN SIM\r\n");
    Menu_Printf("PIN attuale: %s\r\n", config->modem.sim_pin);

    if (Menu_GetInput("Nuovo PIN (invio per mantenere): ", input, sizeof(input))) {
        if (strlen(input) > 0) {
            strcpy(config->modem.sim_pin, input);
            Menu_Printf("PIN aggiornato: %s\r\n", config->modem.sim_pin);
        }
    }

    // 1.2 Inserire APN
    Menu_Print("\r\n1.2 Inserire APN\r\n");
    Menu_Printf("APN attuale: %s\r\n", config->modem.apn);

    if (Menu_GetInput("Nuovo APN (invio per mantenere): ", input, sizeof(input))) {
        if (strlen(input) > 0) {
            strcpy(config->modem.apn, input);
            Menu_Printf("APN aggiornato: %s\r\n", config->modem.apn);
        }
    }

    // 1.3 Inserimento orario invio dati
    Menu_Print("\r\n1.3 Orario invio dati (Modalita' ORARIO)\r\n");
    Menu_Printf("Orario attuale: %02d:%02d\r\n",
               config->schedule.send_hour, config->schedule.send_minute);

    if (Menu_GetInput("Nuova ora (0-23): ", input, sizeof(input))) {
        int hour = atoi(input);
        if (hour >= 0 && hour <= 23) {
            config->schedule.send_hour = hour;
        }
    }

    if (Menu_GetInput("Nuovi minuti (0-59): ", input, sizeof(input))) {
        int min = atoi(input);
        if (min >= 0 && min <= 59) {
            config->schedule.send_minute = min;
        }
    }

    Menu_Printf("\r\nNuovo orario: %02d:%02d\r\n",
               config->schedule.send_hour, config->schedule.send_minute);

    // Invia comandi AT al modem
    app_state_t* app_state = App_GetState();
    if (app_state->modem_ready) {
        Menu_Print("\r\nConfigurazione modem in corso...\r\n");

        orione_modem_config_t modem_cfg = {
            .pin = config->modem.sim_pin,
            .apn = config->modem.apn,
            .username = config->modem.apn_user,
            .password = config->modem.apn_pass
        };

        if (orione_modem_configure(&modem_cfg) == ORIONE_OK) {
            Menu_Print("[OK] Configurazione modem completata\r\n");
        } else {
            Menu_Print("[ERRORE] Configurazione modem fallita\r\n");
        }
    } else {
        Menu_Print("\r\n[INFO] Modem non disponibile, configurazione salvata\r\n");
    }

    Menu_Print("\r\n[Torna al menu principale]\r\n");
    vTaskDelay(pdMS_TO_TICKS(2000));
}

/**
 * @brief Test Lettura Sensori (Menu 2)
 */
void Menu_HandleTestSensors(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("     2. TEST LETTURA SENSORI\r\n");
    Menu_PrintLine();

    Menu_ReadSensors();

    Menu_Print("\r\n[Torna al menu principale]\r\n");
    Menu_WaitKey();
}

/**
 * @brief Test Invio Lettura Sensori (Menu 3)
 */
void Menu_HandleTestSendData(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("   3. TEST INVIO LETTURA SENSORI\r\n");
    Menu_PrintLine();

    Menu_Print("\r\nLettura sensori...\r\n");
    Menu_ReadSensors();

    Menu_Print("\r\nInvio dati al server...\r\n");
    Menu_SendDataJSON();

    Menu_Print("\r\n[Torna al menu principale]\r\n");
    Menu_WaitKey();
}

/**
 * @brief Test Invio Immagine (Menu 4)
 */
void Menu_HandleTestSendImage(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("      4. TEST INVIO IMMAGINE\r\n");
    Menu_PrintLine();

    Menu_SendImage();

    Menu_Print("\r\n[Torna al menu principale]\r\n");
    Menu_WaitKey();
}

/**
 * @brief Installazione Dispositivo (Menu 5)
 */
void Menu_HandleInstallation(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("    5. INSTALLAZIONE DISPOSITIVO\r\n");
    Menu_PrintLine();

    Menu_Print("\r\nProcedura di installazione:\r\n");
    Menu_Print("- Invio lettura sensori\r\n");
    Menu_Print("- Invio immagine camera\r\n\r\n");

    if (!Menu_Confirm("Procedere con l'installazione?")) {
        Menu_Print("Installazione annullata\r\n");
        vTaskDelay(pdMS_TO_TICKS(1000));
        return;
    }

    // Step 1: Invio dati sensori
    Menu_Print("\r\n[1/2] Invio dati sensori...\r\n");
    Menu_SendDataJSON();

    vTaskDelay(pdMS_TO_TICKS(1000));

    // Step 2: Invio immagine
    Menu_Print("\r\n[2/2] Invio immagine...\r\n");
    Menu_SendImage();

    Menu_Print("\r\n[INSTALLAZIONE COMPLETATA]\r\n");
    Menu_Print("\r\n[Torna al menu principale]\r\n");
    Menu_WaitKey();
}

/**
 * @brief Avvio Modalità AUTO (Menu 6)
 */
void Menu_HandleAutoMode(void)
{
    Menu_ClearScreen();
    Menu_PrintLine();
    Menu_Print("      6. MODALITA' AUTO (AVVIO)\r\n");
    Menu_PrintLine();

    app_state_t* app_state = App_GetState();

    Menu_Print("\r\nIl sistema passera' in modalita' AUTO:\r\n");
    Menu_Print("- Low power quando inattivo\r\n");
    Menu_Print("- Modem spento per risparmio energia\r\n");
    Menu_Print("- Risveglio su interrupt sensori\r\n");
    Menu_Print("- Inclinazione >20 gradi -> Modalita' VIAGGIO\r\n");
    Menu_Print("- Vibrazioni rilevate -> Modalita' VIBRAZIONI\r\n");
    Menu_Print("- Temperatura >50 C -> Allarme temperatura\r\n");
    Menu_Print("\r\nInviare 'QUIT' per tornare al menu\r\n\r\n");

    if (!Menu_Confirm("Avviare modalita' AUTO?")) {
        Menu_Print("Avvio annullato\r\n");
        vTaskDelay(pdMS_TO_TICKS(1000));
        return;
    }

    // Verifica componenti
    Menu_Print("\r\nVerifica componenti...\r\n");
    Menu_Printf("- Sensori: %s\r\n", app_state->sensors_ready ? "OK" : "NON DISPONIBILI");
    Menu_Printf("- Modem:   %s\r\n", app_state->modem_ready ? "OK" : "NON DISPONIBILE");
    Menu_Printf("- GPS:     %s\r\n", app_state->gps_ready ? "OK" : "NON DISPONIBILE");
    Menu_Printf("- Camera:  %s\r\n", app_state->camera_ready ? "OK" : "NON DISPONIBILE");

    if (!app_state->sensors_ready) {
        Menu_Print("\r\n[ERRORE] Sensori non disponibili!\r\n");
        Menu_WaitKey();
        return;
    }

    Menu_Print("\r\n[Avvio modalita' AUTO]\r\n");

    // Notifica cambio modalità
    DEBUG_PRINT("[MENU] Passaggio a modalita' AUTO\r\n");

    // Imposta modalità AUTO
    app_state->mode = MODE_AUTO;
    app_state->state = SYS_STATE_OPERATIONAL;

    // Disattiva menu
    menu_ctx.active = false;
    menu_ctx.state = MENU_STATE_INACTIVE;

    Menu_Print("Sistema in modalita' AUTO\r\n");
    Menu_Print("Menu disattivato. Usare 'QUIT' per tornare al menu.\r\n");

    vTaskDelay(pdMS_TO_TICKS(2000));
}

/* ==================================================================== */
/*                      FUNZIONI PRIVATE                               */
/* ==================================================================== */

/**
 * @brief Processa carattere ricevuto
 */
static void Menu_ProcessChar(char ch)
{
    // Echo se abilitato
    if (menu_ctx.echo_enabled) {
        if (ch >= 32 && ch < 127) {
            Menu_Printf("%c", ch);
        }
    }

    // Gestione caratteri speciali
    if (ch == '\r' || ch == '\n') {
        Menu_Print("\r\n");

        if (menu_ctx.rx_index > 0) {
            menu_ctx.rx_buffer[menu_ctx.rx_index] = '\0';

            // Parse comando
            menu_command_t cmd = Menu_ParseCommand(menu_ctx.rx_buffer);

            if (cmd != MENU_CMD_INVALID) {
                menu_ctx.state = MENU_STATE_PROCESS_CMD;
                Menu_ExecuteCommand(cmd);
                menu_ctx.state = MENU_STATE_SHOW_MAIN;
            } else {
                Menu_Print("Comando non valido!\r\n");
                vTaskDelay(pdMS_TO_TICKS(1000));
                menu_ctx.state = MENU_STATE_SHOW_MAIN;
            }

            menu_ctx.rx_index = 0;
        }
    }
    else if (ch == 127 || ch == 8) {  // Backspace
        if (menu_ctx.rx_index > 0) {
            menu_ctx.rx_index--;
            Menu_Print("\b \b");
        }
    }
    else if (ch >= 32 && ch < 127 && menu_ctx.rx_index < MENU_RX_BUFFER_SIZE - 1) {
        menu_ctx.rx_buffer[menu_ctx.rx_index++] = ch;
    }
}

/**
 * @brief Parse comando da input
 */
static menu_command_t Menu_ParseCommand(const char* input)
{
    if (strlen(input) != 1) {
        return MENU_CMD_INVALID;
    }

    switch (input[0]) {
        case '1': return MENU_CMD_SETUP_MODEM;
        case '2': return MENU_CMD_TEST_SENSORS;
        case '3': return MENU_CMD_TEST_SEND_DATA;
        case '4': return MENU_CMD_TEST_SEND_IMAGE;
        case '5': return MENU_CMD_INSTALLATION;
        case '6': return MENU_CMD_AUTO_MODE;
        default: return MENU_CMD_INVALID;
    }
}

/**
 * @brief Esegue comando menu
 */
static void Menu_ExecuteCommand(menu_command_t cmd)
{
    switch (cmd) {
        case MENU_CMD_SETUP_MODEM:
            Menu_HandleSetupModem();
            break;

        case MENU_CMD_TEST_SENSORS:
            Menu_HandleTestSensors();
            break;

        case MENU_CMD_TEST_SEND_DATA:
            Menu_HandleTestSendData();
            break;

        case MENU_CMD_TEST_SEND_IMAGE:
            Menu_HandleTestSendImage();
            break;

        case MENU_CMD_INSTALLATION:
            Menu_HandleInstallation();
            break;

        case MENU_CMD_AUTO_MODE:
            Menu_HandleAutoMode();
            break;

        default:
            break;
    }
}

/**
 * @brief Legge e visualizza tutti i sensori
 */
static void Menu_ReadSensors(void)
{
    app_state_t* app_state = App_GetState();
    system_config_t* config = App_GetConfig();

    // Lettura inclinazione
    Menu_Print("\r\nINCLINAZIONE:\r\n");
    if (app_state->sensors_ready) {
        orione_accel_data_t accel;
        if (orione_sensors_read_accel(&accel) == ORIONE_OK) {
            Menu_Printf("- Tilt X: %.1f gradi", accel.tilt_x_deg);
            if (ABS(accel.tilt_x_deg) > TILT_THRESHOLD_HIGH) {
                Menu_Print(" [ALLARME]");
            }
            Menu_Print("\r\n");

            Menu_Printf("- Tilt Y: %.1f gradi", accel.tilt_y_deg);
            if (ABS(accel.tilt_y_deg) > TILT_THRESHOLD_HIGH) {
                Menu_Print(" [ALLARME]");
            }
            Menu_Print("\r\n");
        } else {
            Menu_Print("- Errore lettura\r\n");
        }
    } else {
        Menu_Print("- Non disponibile\r\n");
    }

    // Lettura temperatura
    Menu_Print("\r\nTEMPERATURA:\r\n");
    if (app_state->sensors_ready) {
        float temp;
        if (orione_sensors_read_temp(&temp) == ORIONE_OK) {
            Menu_Printf("- Valore: %.1f C", temp);
            if (temp > TEMP_THRESHOLD_HIGH) {
                Menu_Print(" [ALLARME]");
            }
            Menu_Print("\r\n");
        } else {
            Menu_Print("- Errore lettura\r\n");
        }
    } else {
        Menu_Print("- Non disponibile\r\n");
    }

    // ID dispositivo (IMEI)
    Menu_Print("\r\nID DISPOSITIVO:\r\n");
    if (strlen(config->modem.device_id) > 0) {
        Menu_Printf("- IMEI: %s\r\n", config->modem.device_id);
    } else {
        Menu_Print("- IMEI: Non disponibile\r\n");
    }

    // Posizione GPS
    Menu_Print("\r\nPOSIZIONE GPS:\r\n");
    if (app_state->gps_ready) {
        gnss_data_t gps;
        if (orione_gnss_get_position(&gps) == ORIONE_OK) {
            Menu_Printf("- Fix: %s\r\n", gps.fix_valid ? "VALIDO" : "Non valido");
            Menu_Printf("- Lat: %.6f\r\n", gps.lat);
            Menu_Printf("- Lng: %.6f\r\n", gps.lng);
            Menu_Printf("- Satelliti: %d\r\n", gps.satellites);
        } else {
            Menu_Print("- Acquisizione in corso...\r\n");
        }
    } else {
        Menu_Print("- Non disponibile\r\n");
    }
}

/**
 * @brief Invia dati sensori in formato JSON
 */
static void Menu_SendDataJSON(void)
{
    app_state_t* app_state = App_GetState();
    system_config_t* config = App_GetConfig();

    // Prepara payload JSON
    json_payload_t payload;
    memset(&payload, 0, sizeof(payload));

    // ID dispositivo
    strcpy(payload.device_id, config->modem.device_id);

    // Lettura sensori
    if (app_state->sensors_ready) {
        orione_accel_data_t accel;
        if (Orion_Accel_Read(&accel) == ORIONE_OK) {
            payload.tiltx = accel.tilt_x_deg;
            payload.tilty = accel.tilt_y_deg;
        }

        float temp;
        if (orione_sensors_read_temp(&temp) == ORIONE_OK) {
            payload.temperatura = temp;
        }
    }

    // Posizione GPS
    if (app_state->gps_ready) {
        gnss_data_t gps;
        if (orione_gnss_get_position(&gps) == ORIONE_OK) {
            payload.lat = gps.position.latitude;
            payload.lng = gps.position.longitude;
            payload.gps_fix = 1;
        }
    }

    // Flag allarmi
    if (ABS(payload.tiltx) > TILT_THRESHOLD_HIGH ||
        ABS(payload.tilty) > TILT_THRESHOLD_HIGH) {
        strcpy(payload.flag, "ALLARME_INCLINAZIONE");
    } else if (payload.temperatura > TEMP_THRESHOLD_HIGH) {
        strcpy(payload.flag, "ALLARME_TEMPERATURA");
    } else {
        strcpy(payload.flag, "OK");
    }

    // Mostra JSON
    Menu_Print("\r\nJSON:\r\n");
    Menu_Print("{\r\n");
    Menu_Printf("  \"id\": \"%s\",\r\n", payload.device_id);
    Menu_Printf("  \"tiltx\": %.2f,\r\n", payload.tiltx);
    Menu_Printf("  \"tilty\": %.2f,\r\n", payload.tilty);
    Menu_Printf("  \"temperatura\": %.1f,\r\n", payload.temperatura);
    Menu_Printf("  \"lat\": %.6f,\r\n", payload.lat);
    Menu_Printf("  \"lng\": %.6f,\r\n", payload.lng);
    Menu_Printf("  \"gps_fix\": %d,\r\n", payload.gps_fix);
    Menu_Printf("  \"flag\": \"%s\"\r\n", payload.flag);
    Menu_Print("}\r\n\r\n");

    // Invio al server
    Menu_Printf("Endpoint: %s%s\r\n", SERVER_URL, ENDPOINT_DATA);

    if (Comm_SendTelemetry(app_state) == APP_OK) {
        Menu_Print("[OK] Dati inviati con successo\r\n");
    } else {
        Menu_Print("[ERRORE] Invio dati fallito\r\n");
    }
}

/**
 * @brief Invia immagine dalla camera
 */
static void Menu_SendImage(void)
{
    app_state_t* app_state = App_GetState();
    system_config_t* config = App_GetConfig();

    if (!app_state->camera_ready) {
        Menu_Print("Camera non disponibile\r\n");
        return;
    }

    Menu_Print("\r\nAcquisizione immagine...\r\n");

    // Buffer per JPEG
    uint8_t* jpeg_buffer = (uint8_t*)pvPortMalloc(JPEG_BUFFER_SIZE);
    if (jpeg_buffer == NULL) {
        Menu_Print("[ERRORE] Memoria insufficiente\r\n");
        return;
    }

    uint32_t jpeg_size = 0;
    if (orione_camera_capture(jpeg_buffer, JPEG_BUFFER_SIZE, &jpeg_size) == ORIONE_OK) {
        Menu_Printf("- Dimensione: %lu bytes\r\n", jpeg_size);

        // URL con ID dispositivo
        Menu_Printf("- Endpoint: %s%s?id=%s\r\n",
                   SERVER_URL, ENDPOINT_IMAGE, config->modem.device_id);

        // Invio immagine
        if (Comm_SendImage(jpeg_buffer, jpeg_size, config->modem.device_id) == APP_OK) {
            Menu_Print("[OK] Immagine inviata con successo\r\n");
        } else {
            Menu_Print("[ERRORE] Invio immagine fallito\r\n");
        }
    } else {
        Menu_Print("[ERRORE] Acquisizione fallita\r\n");
    }

    vPortFree(jpeg_buffer);
}

/* ==================================================================== */
/*                      FUNZIONI UTILITY PUBBLICHE                     */
/* ==================================================================== */

/**
 * @brief Attiva/disattiva menu
 */
void Menu_SetActive(bool active)
{
    menu_ctx.active = active;
    if (active) {
        menu_ctx.state = MENU_STATE_SHOW_MAIN;
    } else {
        menu_ctx.state = MENU_STATE_INACTIVE;
    }
}

/**
 * @brief Verifica se menu attivo
 */
bool Menu_IsActive(void)
{
    return menu_ctx.active;
}

/**
 * @brief Stampa stringa
 */
void Menu_Print(const char* str)
{
    orione_hal_uart_transmit(HAL_UART_DEBUG, (uint8_t*)str, strlen(str));
}

/**
 * @brief Stampa con formato
 */
void Menu_Printf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(print_buffer, sizeof(print_buffer), format, args);
    va_end(args);

    Menu_Print(print_buffer);
}

/**
 * @brief Ottieni input con prompt
 */
bool Menu_GetInput(const char* prompt, char* buffer, uint16_t max_len)
{
    Menu_Print(prompt);

    if (Menu_ReadLine(buffer, max_len, 30000)) {  // 30 secondi timeout
        return true;
    }

    Menu_Print("\r\n[Timeout]\r\n");
    return false;
}

/**
 * @brief Richiedi conferma
 */
bool Menu_Confirm(const char* message)
{
    char response[8];

    Menu_Printf("%s (S/N): ", message);

    if (Menu_ReadLine(response, sizeof(response), 10000)) {
        char ch = toupper(response[0]);
        return (ch == 'S' || ch == 'Y');
    }

    return false;
}

/**
 * @brief Attendi pressione tasto
 */
void Menu_WaitKey(void)
{
    Menu_Print("\r\nPremere un tasto per continuare...");

    char ch;
    orione_hal_uart_receive(HAL_UART_DEBUG, (uint8_t*)&ch, 1, HAL_MAX_DELAY);
}

/**
 * @brief Pulisci schermo
 */
void Menu_ClearScreen(void)
{
    Menu_Print("\033[2J\033[H");  // ANSI escape sequence
}

/* ==================================================================== */
/*                      FUNZIONI UTILITY PRIVATE                       */
/* ==================================================================== */

/**
 * @brief Stampa linea separatrice
 */
static void Menu_PrintLine(void)
{
    Menu_Print("========================================\r\n");
}

/**
 * @brief Leggi linea da UART
 */
static bool Menu_ReadLine(char* buffer, uint16_t max_len, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint16_t index = 0;
    char ch;

    memset(buffer, 0, max_len);

    while ((HAL_GetTick() - start) < timeout_ms) {
        if (hal_uart_receive(HAL_UART_DEBUG, (uint8_t*)&ch, 1, 10) == HAL_OK) {
            if (ch == '\r' || ch == '\n') {
                Menu_Print("\r\n");
                return (index > 0);
            }
            else if (ch == 127 || ch == 8) {  // Backspace
                if (index > 0) {
                    index--;
                    Menu_Print("\b \b");
                }
            }
            else if (ch >= 32 && ch < 127 && index < max_len - 1) {
                buffer[index++] = ch;
                Menu_Printf("%c", ch);
            }
        }
    }

    return false;
}
