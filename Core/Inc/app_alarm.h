/*
 * app_alarm.h
 *
 * Gestione degli allarmi hardware generati da accelerometro e
 * termometro. Contiene l'handler chiamato dalle ISR (EXTI) e
 * un task dedicato che valuta i valori di inclinazione e
 * temperatura rispetto alle soglie di allarme (20°, 5°, 50 °C).
 */

#ifndef APP_ALARM_H
#define APP_ALARM_H

#include "FreeRTOS.h"
#include "task.h"

/* Inizializza il modulo degli allarmi, configurando gli interrupt
 * hardware e le risorse FreeRTOS necessarie. */
void app_alarm_init(void);

/* Handler da richiamare nel contesto dell'ISR di EXTI per i pin
 * collegati all'accelerometro o al termometro. Questa funzione
 * non esegue operazioni lunghe ma notifica il task di allarme. */
void app_alarm_irq_handler(void);

/* Task eseguito quando viene segnalato un allarme hardware. Legge
 * inclinazione e temperatura, valuta se superano le soglie (20°, 5°, 50 °C)
 * e, se necessario, genera un evento di trasmissione immediata. */
void app_alarm_task(void *argument);

#endif /* APP_ALARM_H */