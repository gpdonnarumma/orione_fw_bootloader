#ifndef APP_POWER_H
#define APP_POWER_H

/*
 * Gestione delle funzioni di risparmio energetico e integrazione con
 * FreeRTOS per la modalità tickless. Questo modulo fornisce
 * l’implementazione del macro portSUPPRESS_TICKS_AND_SLEEP e altre
 * utility per entrare/uscire dalle modalità STOP o STANDBY.
 */

#include "FreeRTOS.h"
#include "task.h"

/* Inizializza le componenti necessarie per il risparmio energetico. */
void app_power_init(void);

/*
 * Funzione chiamata da FreeRTOS per sopprimere il tick e andare in sleep.
 * Il parametro xExpectedIdleTime indica il numero di tick di inattività
 * previsto. La funzione dovrà configurare l’RTC o altri timer per
 * svegliare la MCU, entrare in STOP e poi aggiornare il tick di FreeRTOS.
 */
void vApplicationSleep(TickType_t xExpectedIdleTime);

#endif /* APP_POWER_H */