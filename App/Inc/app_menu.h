/**
  ******************************************************************************
  * @file           app_menu.h
  * @brief          Menu interattivo CLI per sistema ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        1.0
  * @date           2024
  *
  * @details        Gestisce il menu principale con le seguenti funzioni:
  *                 1. Setup Modem (PIN, APN, orario)
  *                 2. Test Lettura sensori
  *                 3. Test invio lettura sensori
  *                 4. Test invio immagine
  *                 5. Installazione dispositivo
  *                 6. Modalità AUTO (avvio)
  *
  *                 Supporta comando QUIT per ritorno al menu da qualsiasi modalità
  ******************************************************************************
  */

#ifndef APP_MENU_H
#define APP_MENU_H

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

/* Dimensioni buffer input */
#define MENU_INPUT_BUFFER_SIZE      128
#define MENU_COMMAND_MAX_LENGTH     32

/* Timeout input in millisecondi */
#define MENU_INPUT_TIMEOUT_MS       30000

/* Codici voci menu principale */
#define MENU_SETUP_MODEM            1
#define MENU_TEST_READ_SENSORS      2
#define MENU_TEST_SEND_SENSORS      3
#define MENU_TEST_SEND_IMAGE        4
#define MENU_INSTALL_DEVICE         5
#define MENU_START_AUTO             6
#define MENU_OTA_UPDATE             7

/* -------------------------------------------------------------------------- */
/* Public Types                                                               */
/* -------------------------------------------------------------------------- */

/**
 * @brief Stati del menu
 */
typedef enum {
    MENU_STATE_IDLE = 0,        /**< Menu non attivo */
    MENU_STATE_MAIN,            /**< Menu principale visualizzato */
    MENU_STATE_WAITING_INPUT,   /**< In attesa input utente */
    MENU_STATE_SETUP_MODEM,     /**< Setup modem in corso */
    MENU_STATE_TESTING,         /**< Test in esecuzione */
    MENU_STATE_RUNNING          /**< Modalità operativa attiva */
} menu_state_t;

/**
 * @brief Sottostati per Setup Modem
 */
typedef enum {
    SETUP_IDLE = 0,
    SETUP_PIN,                  /**< Inserimento PIN */
    SETUP_APN,                  /**< Inserimento APN */
    SETUP_SCHEDULE              /**< Inserimento orario invio */
} setup_state_t;

/**
 * @brief Risultato operazione menu
 */
typedef enum {
    MENU_RESULT_OK = 0,
    MENU_RESULT_BACK,           /**< Torna al menu precedente */
    MENU_RESULT_ERROR,          /**< Errore generico */
    MENU_RESULT_TIMEOUT,        /**< Timeout input */
    MENU_RESULT_INVALID_INPUT,  /**< Input non valido */
    MENU_RESULT_EXIT            /**< Esci dal menu */
} menu_result_t;

/* -------------------------------------------------------------------------- */
/* Public Functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza il modulo menu
 * @return APP_OK se successo
 * @note Deve essere chiamata prima di qualsiasi altra funzione menu
 */
app_status_t MENU_Init(void);

/**
 * @brief Task principale del menu
 * @note Da chiamare periodicamente per gestire menu e input utente
 *       Gestisce automaticamente la visualizzazione e navigazione
 */
void MENU_Task(void);

/**
 * @brief Mostra il menu principale
 * @note Visualizza le 6 opzioni disponibili sulla console debug
 */
void MENU_ShowMain(void);

/**
 * @brief Processa input utente
 * @param input Stringa input ricevuta dall'utente
 * @return Risultato elaborazione input
 * @note Gestisce selezione menu e comando QUIT
 */
menu_result_t MENU_ProcessInput(const char *input);

/**
 * @brief Gestisce comando QUIT
 * @return APP_OK se comando eseguito
 * @note Riporta il sistema in modalità IDLE e mostra il menu
 */
app_status_t MENU_HandleQuit(void);

/**
 * @brief Ottiene stato corrente del menu
 * @return Stato corrente del menu
 */
menu_state_t MENU_GetState(void);

/**
 * @brief Controlla se menu è attivo
 * @return true se menu è visualizzato o in attesa input
 */
bool MENU_IsActive(void);

/* -------------------------------------------------------------------------- */
/* Menu Item Handlers - Funzioni interne richiamate dal menu                 */
/* -------------------------------------------------------------------------- */

/**
 * @brief Handler per Setup Modem (voce 1)
 * @return Risultato operazione
 * @note Gestisce inserimento PIN, APN e orario invio
 */
menu_result_t MENU_SetupModem(void);

/**
 * @brief Handler per Test Lettura Sensori (voce 2)
 * @return Risultato operazione
 * @note Mostra inclinazione, temperatura, ID device e GPS
 */
menu_result_t MENU_TestReadSensors(void);

/**
 * @brief Handler per Test Invio Sensori (voce 3)
 * @return Risultato operazione
 * @note Invia JSON con dati sensori al server
 */
menu_result_t MENU_TestSendSensors(void);

/**
 * @brief Handler per Test Invio Immagine (voce 4)
 * @return Risultato operazione
 * @note Invia immagine JPEG dalla camera al server
 */
menu_result_t MENU_TestSendImage(void);

/**
 * @brief Handler per Installazione Dispositivo (voce 5)
 * @return Risultato operazione
 * @note Invia sia sensori che immagine al server
 */
menu_result_t MENU_InstallDevice(void);

/**
 * @brief Handler per Avvio Modalità AUTO (voce 6)
 * @return Risultato operazione
 * @note Avvia il sistema in modalità operativa AUTO
 */
menu_result_t MENU_StartAuto(void);

/**
 * @brief Handler per Aggiornamento OTA Firmware (voce 7)
 * @return Risultato operazione
 * @note Scarica e installa nuovo firmware via HTTPS OTA
 */
menu_result_t MENU_OTAUpdate(void);

/* -------------------------------------------------------------------------- */
/* Utility Functions                                                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief Legge una linea di input dalla console
 * @param buffer Buffer destinazione
 * @param max_len Lunghezza massima buffer
 * @param timeout_ms Timeout in millisecondi (0 = no timeout)
 * @return APP_OK se linea letta con successo
 */
app_status_t MENU_ReadLine(char *buffer, uint16_t max_len, uint32_t timeout_ms);

/**
 * @brief Stampa messaggio formattato sulla console
 * @param format Stringa formato printf
 * @param ... Argomenti variabili
 */
void MENU_Printf(const char *format, ...);

/**
 * @brief Stampa linea separatrice
 */
void MENU_PrintSeparator(void);

/**
 * @brief Attende pressione tasto per continuare
 * @param message Messaggio da visualizzare (NULL per default)
 */
void MENU_WaitKey(const char *message);

#ifdef __cplusplus
}
#endif

#endif /* APP_MENU_H */
