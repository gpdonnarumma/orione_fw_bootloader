/*
 * app_mode.h
 *
 * Gestione della modalità operativa del dispositivo (ORARIO,
 * VIBRAZIONI o AUTO). Questo modulo mantiene lo stato corrente
 * e coordina l'avvio dei timer e la logica di transizione tra
 * modalità. Fornisce API per impostare e leggere la modalità.
 */

#ifndef APP_MODE_H
#define APP_MODE_H

#include "FreeRTOS.h"
#include "task.h"

/* Enumerazione delle modalità operative. */
typedef enum {
    APP_MODE_AUTO = 0,      /* modalità di default: auto (vibrazioni con passaggio a orario) */
    APP_MODE_VIBRATION,     /* modalità incentrata sulle vibrazioni */
    APP_MODE_ORARIO         /* modalità oraria: invio ogni 24h */
} app_mode_t;

/* Inizializza il modulo mode manager (queue, variabili di stato). */
void app_mode_init(void);

/* Imposta la modalità operativa corrente. Dovrebbe essere sicuro
 * in contesto multitasking. */
void app_mode_set(app_mode_t mode);

/* Ritorna la modalità operativa corrente. */
app_mode_t app_mode_get(void);

/* Task principale del mode manager. Gestisce le transizioni e
 * coordina i timer legati alla modalità corrente. */
void app_mode_task(void *argument);

#endif /* APP_MODE_H */