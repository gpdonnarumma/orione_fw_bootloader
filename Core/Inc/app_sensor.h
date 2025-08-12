/*
 * app_sensor.h
 *
 * Lettura dei sensori (accelerometro e termometro) e gestione
 * dell’allarme software n. 1 (variazione di inclinazione >5°).
 * Fornisce funzioni di inizializzazione e un task periodico che
 * legge i sensori ogni N minuti e confronta con il valore precedente.
 */

#ifndef APP_SENSOR_H
#define APP_SENSOR_H

#include "FreeRTOS.h"
#include "task.h"
#include "stm32l4xx_hal.h"
#include "main.h"

/* Inizializza i driver dei sensori e le risorse del modulo. */
void app_sensor_init(void);

/* Avvia il timer periodico (default: 5 minuti). Può essere richiamato
 * dal mode manager quando entra in modalità di produzione. */
void app_sensor_start(void);

/*
 * Restituisce gli ultimi valori letti dai sensori. I valori di
 * inclinazione e temperatura vengono copiati nei parametri
 * passati. Questa funzione può essere invocata dai moduli che
 * necessitano di conoscere l'ultima misura senza accedere
 * direttamente ai driver. Se un parametro è NULL, il valore
 * corrispondente non viene scritto.
 */
void app_sensor_get_last(float *tilt_x, float *tilt_y, float *temp_c);

/* Task periodico per la lettura di inclinazione e temperatura. Confronta
 * i valori attuali con quelli precedenti e, se la differenza di
 * inclinazione attraversa la soglia di 5°, genera un evento di
 * trasmissione. */
void app_sensor_task(void *argument);

#endif /* APP_SENSOR_H */
