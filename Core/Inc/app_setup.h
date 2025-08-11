/*
 * app_setup.h
 *
 * Gestione della fase di setup dispositivo. In questa fase il
 * firmware accende i sensori e il modem, legge valori di prova,
 * verifica la presenza della SIM e chiede all'utente la stringa
 * APN da memorizzare persistentemente nel modem.
 */

#ifndef APP_SETUP_H
#define APP_SETUP_H

#include "FreeRTOS.h"
#include "task.h"

/* Inizializza il modulo di setup (code, semafori, ecc.). */
void app_setup_init(void);

/* Richiede l'avvio della procedura di setup del dispositivo. Questa
 * funzione rilascia un semaforo che fa partire il task di setup. */
void app_setup_start(void);

/* Task che esegue il setup del dispositivo quando richiesto dall'utente.
 * Dovrebbe essere sospeso finché non riceve un comando di avvio dal
 * task CLI. */
void app_setup_task(void *argument);

#endif /* APP_SETUP_H */