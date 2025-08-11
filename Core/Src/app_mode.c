/*
 * app_mode.c
 *
 * Implementazione del mode manager. Mantiene la modalità
 * operativa corrente (AUTO, VIBRAZIONI, ORARIO), gestisce i timer
 * associati e coordina le transizioni. In questo scheletro la
 * logica reale è semplificata a pochi messaggi.
 */

#include "app_mode.h"
#include "app_rtc.h"
#include "app_packets.h"
#include "app_transmission.h"
#include "app_sensor.h"

#include <stdio.h>
#include "app_debug.h"

/* Modalità corrente. */
static app_mode_t currentMode = APP_MODE_AUTO;
/* Contatore delle trasmissioni nella finestra di 8 ore. */
static uint32_t transmissionsInWindow = 0;

void app_mode_init(void)
{
    currentMode = APP_MODE_AUTO;
    transmissionsInWindow = 0;
    /* Pianifica l'evento periodico di default (24h = 86400 s). In un
     * progetto reale si leggerà questo valore da una configurazione. */
    app_rtc_schedule_periodic(86400);
    /* Avvia la finestra di 8 ore (28800 s) per il contatore. */
    app_rtc_start_window(28800);
    /* Avvia il timer di vibrazione a 90 minuti per le modalità AUTO/VIBRAZIONI
     * fin dall'inizio: in modalità AUTO la vibrazione è la modalità
     * iniziale. */
    app_rtc_schedule_vibration(5400);
}

void app_mode_set(app_mode_t mode)
{
    currentMode = mode;
    PrintDebugPort("[Mode] Cambio modalità: %d\r\n", (int)mode);
    /* Resetta il contatore di invii quando si cambia modalità. */
    transmissionsInWindow = 0;
    /* Aggiorna i timer in base alla nuova modalità. */
    if (mode == APP_MODE_ORARIO) {
        /* In ORARIO invio ogni 24h e non uso il timer vibrazione. */
        app_rtc_schedule_vibration(0);
        app_rtc_schedule_periodic(86400);
    } else if (mode == APP_MODE_VIBRATION) {
        /* In VIBRAZIONI avvio il timer vibrazione e disattivo il periodic. */
        app_rtc_schedule_vibration(5400);
        app_rtc_schedule_periodic(0);
    } else if (mode == APP_MODE_AUTO) {
        /* In AUTO inizio in modalità vibrazioni e avvio la finestra da 8h. */
        app_rtc_schedule_vibration(5400);
        app_rtc_schedule_periodic(0);
        app_rtc_start_window(28800);
    }
}

app_mode_t app_mode_get(void)
{
    return currentMode;
}

void app_mode_task(void *argument)
{
    (void)argument;
    app_rtc_event_t event;
    for (;;) {
        /* Attende un evento RTC. */
        if (app_rtc_wait_event(&event, portMAX_DELAY) == pdTRUE) {
            switch (event) {
                case APP_RTC_EVENT_PERIODIC:
                    /* Evento periodico (24h): invia i dati una volta al giorno. */
                    {
                        float tx = 0.0f, ty = 0.0f, temp = 0.0f;
                        /* Recupera gli ultimi valori dai sensori. */
                        app_sensor_get_last(&tx, &ty, &temp);
                        app_packet_t pkt;
                        app_packet_build(&pkt, "DEVICEID", tx, ty, temp, 0);
                        PrintDebugPort("[Mode] Evento periodico: invio programmato.\r\n");
                        app_transmission_send(&pkt);
                        transmissionsInWindow++;
                    }
                    break;
                case APP_RTC_EVENT_WINDOW:
                    PrintDebugPort("[Mode] Fine finestra 8h, reset contatore.\r\n");
                    transmissionsInWindow = 0;
                    /* Se siamo in modalità AUTO, ritorniamo alle vibrazioni. */
                    if (currentMode == APP_MODE_AUTO) {
                        app_mode_set(APP_MODE_VIBRATION);
                    }
                    /* Riavvia la finestra per la prossima finestra da 8h. */
                    app_rtc_start_window(28800);
                    break;
                case APP_RTC_EVENT_VIBRATION:
                    /* Timer vibrazione scaduto dopo un evento di vibrazione: invia dati. */
                    {
                        float tx = 0.0f, ty = 0.0f, temp = 0.0f;
                        app_sensor_get_last(&tx, &ty, &temp);
                        app_packet_t pkt;
                        app_packet_build(&pkt, "DEVICEID", tx, ty, temp, 0);
                        PrintDebugPort("[Mode] Timer vibrazione scaduto, invio dati.\r\n");
                        app_transmission_send(&pkt);
                        transmissionsInWindow++;
                        /* In modalità AUTO passa a ORARIO se più di 3 invii in 8h. */
                        if (currentMode == APP_MODE_AUTO && transmissionsInWindow > 3) {
                            app_mode_set(APP_MODE_ORARIO);
                        }
                    }
                    break;
                default:
                    break;
            }
        }
    }
}