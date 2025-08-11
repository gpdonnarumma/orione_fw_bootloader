/*
 * app_rtc.h
 *
 * Modulo per la gestione dell'RTC e dei timer a lunga durata.
 * Fornisce funzioni per inizializzare il RTC, programmare
 * eventi periodici (ad esempio l'invio ogni 24 ore) e gestire
 * timer di vibrazione (90 min) o finestre temporali (8 ore).
 */

#ifndef APP_RTC_H
#define APP_RTC_H

#include <stdint.h>
#include "FreeRTOS.h"
#include "semphr.h"

/* Enumerazione dei possibili eventi generati dal modulo RTC. */
typedef enum {
    APP_RTC_EVENT_PERIODIC = 0,  /* Evento periodico principale (es. 24h) */
    APP_RTC_EVENT_WINDOW,        /* Evento che termina la finestra di 8h */
    APP_RTC_EVENT_VIBRATION      /* Evento da 90 min dopo una vibrazione */
} app_rtc_event_t;

/* Inizializza il modulo RTC e le strutture dati interne. */
void app_rtc_init(void);

/* Pianifica un evento periodico dopo un numero di secondi. Ad esempio
 * per inviare un pacchetto ogni 24 ore. L'eventuale evento esistente
 * viene sostituito. */
void app_rtc_schedule_periodic(uint32_t seconds);

/* Pianifica un timer di vibrazione; tipicamente 90 minuti (5400 s).
 * Se seconds è 0, il timer viene disattivato. */
void app_rtc_schedule_vibration(uint32_t seconds);

/* Avvia una finestra temporale di durata "seconds" (ad esempio 8 ore).
 * Durante questa finestra viene conteggiato il numero di trasmissioni
 * inviate; al termine, l'evento APP_RTC_EVENT_WINDOW viene generato. */
void app_rtc_start_window(uint32_t seconds);

/* Callback invocata quando scatta un evento RTC. Deve essere richiamata
 * dal contesto dell'handler HAL_RTCEx_WakeUpTimerEventCallback o da
 * funzioni analoghe. Inoltra l'evento ai task interessati tramite
 * code o notifiche. */
void app_rtc_wakeup_handler(app_rtc_event_t event);

/* Attende che un evento RTC sia disponibile. Restituisce pdTRUE se
 * un evento è stato ricevuto entro il timeout; in tal caso l'evento
 * viene copiato nel parametro "event". */
BaseType_t app_rtc_wait_event(app_rtc_event_t *event, TickType_t timeout);

#endif /* APP_RTC_H */