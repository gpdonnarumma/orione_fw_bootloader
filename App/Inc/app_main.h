/**
  ******************************************************************************
  * @file           app_main.h
  * @brief          Header applicazione principale ORIONE GPS Tracker
  * @author         ORIONE Team
  * @version        1.0
  * @date           2024
  *
  * @details        Modulo di coordinamento centrale che:
  *                 - Inizializza tutti i driver e moduli applicativi
  *                 - Coordina menu, modalità operative e comunicazioni
  *                 - Gestisce gli interrupt dai sensori
  *                 - Gestisce il comando QUIT da debug UART
  ******************************************************************************
  */

#ifndef APP_MAIN_H
#define APP_MAIN_H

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
/* Public Functions                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief Inizializza l'applicazione completa
 * @return APP_OK se successo, altrimenti codice errore
 * @note Deve essere chiamata una sola volta all'avvio dal main()
 *       Inizializza in ordine: HAL, sensori, modem, GNSS, camera, menu, modes
 */
app_status_t APP_Init(void);

/**
 * @brief Task principale dell'applicazione
 * @note Funzione ciclica da chiamare continuamente nel loop principale
 *       Coordina:
 *       - Controllo comando QUIT da debug UART
 *       - Task menu (se attivo)
 *       - Processo modalità operative
 *       - Gestione azioni richieste dalle modalità
 */
void APP_Task(void);

/**
 * @brief Ottiene lo stato globale dell'applicazione
 * @param state Puntatore a struttura stato (output)
 * @return APP_OK se successo
 */
app_status_t APP_GetState(app_state_t *state);

/**
 * @brief Handler interrupt accelerometro
 * @note Chiamata dall'ISR quando rileva inclinazione >20° o vibrazioni
 *       Segnala evento al sistema modalità
 */
void APP_AccelInterruptHandler(void);

/**
 * @brief Handler interrupt temperatura
 * @note Chiamata dall'ISR quando temperatura >50°C
 *       Segnala evento al sistema modalità
 */
void APP_TempInterruptHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_MAIN_H */
