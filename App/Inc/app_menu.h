/**
 * @file    app_menu.h
 * @brief   Header del sistema menu interattivo CLI per ORIONE GPS Tracker
 * @version 1.0
 * @date    2024
 */

#ifndef APP_MENU_H
#define APP_MENU_H

/* ==================================================================== */
/*                              INCLUDES                               */
/* ==================================================================== */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "app_types.h"  // Include principale per tutti i tipi condivisi

/* ==================================================================== */
/*                              DEFINES                                */
/* ==================================================================== */

#define MENU_RX_BUFFER_SIZE     128
#define MENU_TX_BUFFER_SIZE     512

// Timeout menu - usa valore da app_config.h se definito, altrimenti default
#ifndef MENU_TIMEOUT_MS
#define MENU_TIMEOUT_MS         300000  // 5 minuti timeout inattività
#endif

#define MENU_PROMPT             "\r\nORIONE> "
#define MENU_WELCOME_MSG        "\r\n=== ORIONE GPS TRACKER V2.0 ===\r\n"
#define MENU_CMD_MAX_LEN        32
#define MENU_ARG_MAX_LEN        128

/* ==================================================================== */
/*                         TIPI E STRUTTURE                            */
/* ==================================================================== */

/**
 * @brief Stati del sistema menu
 */
typedef enum {
    MENU_STATE_INIT,
    MENU_STATE_SHOW_MAIN,
    MENU_STATE_WAIT_INPUT,
    MENU_STATE_PROCESS_CMD,
    MENU_STATE_INACTIVE,
    MENU_STATE_ERROR
} menu_state_t;

/**
 * @brief Comandi menu principale
 * Nota: Usa una nuova enumerazione per evitare conflitti con menu_command_t in app_types.h
 */
typedef enum {
    MENU_OPT_SETUP_MODEM = 1,
    MENU_OPT_TEST_SENSORS,
    MENU_OPT_TEST_SEND_DATA,
    MENU_OPT_TEST_SEND_IMAGE,
    MENU_OPT_INSTALLATION,
    MENU_OPT_DIAGNOSTICS,
    MENU_OPT_CONFIG_SYSTEM,
    MENU_OPT_INFO_SYSTEM,
    MENU_OPT_REBOOT,
    MENU_OPT_EXIT,
    MENU_OPT_MAX
} menu_option_t;


typedef enum {
    MENU_CMD_SETUP_MODEM = 0,     /*!< Comando 1 - Setup modem */
    MENU_CMD_TEST_SENSORS,        /*!< Comando 2 - Test lettura sensori */
    MENU_CMD_TEST_SEND_DATA,      /*!< Comando 3 - Test invio dati sensori */
    MENU_CMD_TEST_SEND_IMAGE,     /*!< Comando 4 - Test invio immagine */
    MENU_CMD_INSTALLATION,        /*!< Comando 5 - Installazione dispositivo */
    MENU_CMD_AUTO_MODE,           /*!< Comando 6 - Modalità automatica */
    MENU_CMD_INVALID              /*!< Comando non valido / input errato */
} menu_command_t;

/**
 * @brief Struttura comando parsato
 * Estende menu_command_t da app_types.h se necessario
 */
typedef struct {
    char cmd[MENU_CMD_MAX_LEN];
    char args[MENU_ARG_MAX_LEN];
    uint8_t argc;
    char *argv[10];  // Max 10 argomenti
} menu_parsed_cmd_t;

/**
 * @brief Struttura per voce di menu
 */
typedef struct {
    menu_option_t id;
    const char *code;           // Codice comando (es. "SM", "TS")
    const char *description;    // Descrizione per menu
    void (*handler)(const menu_parsed_cmd_t *cmd);  // Handler comando
    bool requires_confirmation; // Richiede conferma
} menu_entry_t;

/**
 * @brief Contesto menu
 */
typedef struct {
    menu_state_t state;
    menu_option_t selected_option;
    bool active;
    char rx_buffer[MENU_RX_BUFFER_SIZE];
    char tx_buffer[MENU_TX_BUFFER_SIZE];
    uint16_t rx_index;
    uint32_t last_activity_time;
    bool echo_enabled;
    bool color_enabled;
    uint8_t access_level;  // 0=user, 1=tech, 2=admin
} menu_context_t;

/* ==================================================================== */
/*                          PROTOTIPI FUNZIONI                         */
/* ==================================================================== */

/**
 * @brief Inizializza sistema menu
 * @return APP_OK se successo
 */
app_status_t MENU_Init(void);

/**
 * @brief Deinizializza sistema menu
 */
void MENU_Deinit(void);

/**
 * @brief Avvia sessione menu
 * @return APP_OK se successo
 */
app_status_t MENU_Start(void);

/**
 * @brief Ferma sessione menu
 */
void MENU_Stop(void);

/**
 * @brief Processa input menu
 * @note Da chiamare periodicamente o su ricezione carattere
 */
void MENU_Process(void);

/**
 * @brief Mostra menu principale
 */
void MENU_ShowMain(void);

/**
 * @brief Mostra menu configurazione
 */
void MENU_ShowConfig(void);

/**
 * @brief Mostra informazioni sistema
 */
void MENU_ShowSystemInfo(void);

/**
 * @brief Mostra diagnostica
 */
void MENU_ShowDiagnostics(void);

/**
 * @brief Parsa comando ricevuto
 * @param input Stringa input
 * @param cmd Struttura comando output
 * @return true se parsing OK
 */
bool MENU_ParseCommand(const char *input, menu_parsed_cmd_t *cmd);

/**
 * @brief Esegue comando
 * @param cmd Comando parsato
 * @return APP_OK se successo
 */
app_status_t MENU_ExecuteCommand(const menu_parsed_cmd_t *cmd);

/**
 * @brief Invia stringa al terminale
 * @param str Stringa da inviare
 */
void MENU_Print(const char *str);

/**
 * @brief Invia stringa formattata al terminale
 * @param format Formato printf
 * @param ... Argomenti
 */
void MENU_Printf(const char *format, ...);

/**
 * @brief Invia nuova linea
 */
void MENU_PrintNewLine(void);

/**
 * @brief Richiede conferma utente
 * @param prompt Messaggio prompt
 * @return true se confermato
 */
bool MENU_GetConfirmation(const char *prompt);

/**
 * @brief Ottiene input utente
 * @param buffer Buffer output
 * @param max_len Lunghezza massima
 * @param prompt Messaggio prompt
 * @return Lunghezza stringa ricevuta
 */
int MENU_GetInput(char *buffer, size_t max_len, const char *prompt);

/**
 * @brief Handler comandi menu - Setup Modem
 */
void MENU_HandleSetupModem(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Test Sensori
 */
void MENU_HandleTestSensors(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Test Invio Dati
 */
void MENU_HandleTestSendData(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Test Invio Immagine
 */
void MENU_HandleTestSendImage(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Installazione
 */
void MENU_HandleInstallation(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Diagnostica
 */
void MENU_HandleDiagnostics(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Configurazione Sistema
 */
void MENU_HandleConfigSystem(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Info Sistema
 */
void MENU_HandleInfoSystem(const menu_parsed_cmd_t *cmd);

/**
 * @brief Handler comandi menu - Reboot
 */
void MENU_HandleReboot(const menu_parsed_cmd_t *cmd);

/**
 * @brief Callback ricezione carattere UART
 * @note Da chiamare da ISR UART
 */
void MENU_UartRxCallback(void);

/**
 * @brief Imposta livello di accesso
 * @param level Livello (0=user, 1=tech, 2=admin)
 */
void MENU_SetAccessLevel(uint8_t level);

/**
 * @brief Ottiene contesto menu
 * @return Puntatore al contesto
 */
menu_context_t* MENU_GetContext(void);

/**
 * @brief Task gestione menu
 * @param argument Parametro task (non usato)
 */
void MENU_Task(void *argument);

/* ==================================================================== */
/*                        MACRO PER COLORI ANSI                        */
/* ==================================================================== */

#ifdef MENU_ENABLE_COLORS
#define MENU_COLOR_RESET    "\033[0m"
#define MENU_COLOR_RED      "\033[31m"
#define MENU_COLOR_GREEN    "\033[32m"
#define MENU_COLOR_YELLOW   "\033[33m"
#define MENU_COLOR_BLUE     "\033[34m"
#define MENU_COLOR_MAGENTA  "\033[35m"
#define MENU_COLOR_CYAN     "\033[36m"
#define MENU_COLOR_WHITE    "\033[37m"
#else
#define MENU_COLOR_RESET    ""
#define MENU_COLOR_RED      ""
#define MENU_COLOR_GREEN    ""
#define MENU_COLOR_YELLOW   ""
#define MENU_COLOR_BLUE     ""
#define MENU_COLOR_MAGENTA  ""
#define MENU_COLOR_CYAN     ""
#define MENU_COLOR_WHITE    ""
#endif

#endif /* APP_MENU_H */
