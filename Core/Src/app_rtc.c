/*
 * app_rtc.c
 *
 * Implementazione del modulo di gestione RTC e timer a lunga durata.
 * In questo scheletro si utilizzano timer software di FreeRTOS per
 * simulare i timer a 24 ore, 8 ore e 90 minuti. In un progetto
 * reale si consiglierebbe di usare il RTC hardware per ottenere
 * consumi più bassi e una maggiore precisione quando la MCU è in
 * STOP. Le funzioni fornite permettono di pianificare i timer e
 * notificare gli eventi ai task interessati.
 */

#include "app_rtc.h"
#include "timers.h"
#include "queue.h"

/* Coda per notificare gli eventi ai task. I task interessati
 * dovrebbero ricevere un app_rtc_event_t tramite questa coda. */
static QueueHandle_t rtcEventQueue = NULL;

/* Timer software per gli eventi. */
static TimerHandle_t periodicTimer  = NULL;
static TimerHandle_t vibrationTimer = NULL;
static TimerHandle_t windowTimer    = NULL;

/* Callback generico che invia un evento alla coda quando un timer
 * scade. Il parametro pvTimerID viene usato per distinguere quale
 * evento è scattato. */
static void rtc_timer_callback(TimerHandle_t xTimer)
{
    if (xTimer == NULL) {
        return;
    }
    app_rtc_event_t event = (app_rtc_event_t)pvTimerGetTimerID(xTimer);
    if (rtcEventQueue) {
        /* Invia l'evento senza attendere. */
        (void)xQueueSend(rtcEventQueue, &event, 0);
    }
}

void app_rtc_init(void)
{
    /* Crea la coda per un singolo evento. */
    rtcEventQueue = xQueueCreate(4, sizeof(app_rtc_event_t));

    /* Crea i timer software ma non li avvia ancora. */
    periodicTimer = xTimerCreate("RTC_Periodic",
                                 pdMS_TO_TICKS(1000), /* placeholder */
                                 pdTRUE,
                                 (void *)APP_RTC_EVENT_PERIODIC,
                                 rtc_timer_callback);
    vibrationTimer = xTimerCreate("RTC_Vibration",
                                  pdMS_TO_TICKS(1000), /* placeholder */
                                  pdFALSE,
                                  (void *)APP_RTC_EVENT_VIBRATION,
                                  rtc_timer_callback);
    windowTimer = xTimerCreate("RTC_Window",
                               pdMS_TO_TICKS(1000), /* placeholder */
                               pdFALSE,
                               (void *)APP_RTC_EVENT_WINDOW,
                               rtc_timer_callback);
}

void app_rtc_schedule_periodic(uint32_t seconds)
{
    if (!periodicTimer) {
        return;
    }
    if (seconds == 0) {
        /* Disattiva il timer se seconds è 0. */
        xTimerStop(periodicTimer, 0);
    } else {
        /* Cambia il periodo del timer e riavvialo. */
        TickType_t ticks = pdMS_TO_TICKS(seconds * 1000UL);
        xTimerChangePeriod(periodicTimer, ticks, 0);
        xTimerStart(periodicTimer, 0);
    }
}

void app_rtc_schedule_vibration(uint32_t seconds)
{
    if (!vibrationTimer) {
        return;
    }
    if (seconds == 0) {
        xTimerStop(vibrationTimer, 0);
    } else {
        TickType_t ticks = pdMS_TO_TICKS(seconds * 1000UL);
        xTimerChangePeriod(vibrationTimer, ticks, 0);
        xTimerStart(vibrationTimer, 0);
    }
}

void app_rtc_start_window(uint32_t seconds)
{
    if (!windowTimer) {
        return;
    }
    /* Riavvia il timer di finestra con la durata specificata. */
    TickType_t ticks = pdMS_TO_TICKS(seconds * 1000UL);
    xTimerChangePeriod(windowTimer, ticks, 0);
    xTimerStart(windowTimer, 0);
}

/* Funzione che un task può usare per attendere un evento RTC. Questa
 * funzione blocca fino a quando un evento non è disponibile oppure
 * scade il timeout. */
BaseType_t app_rtc_wait_event(app_rtc_event_t *event, TickType_t timeout)
{
    if (!rtcEventQueue || !event) {
        return pdFALSE;
    }
    return xQueueReceive(rtcEventQueue, event, timeout);
}

/* Questa funzione viene chiamata dal callback del timer. Nel nostro
 * scheletro è sufficiente inviare l'evento in coda, per cui questa
 * funzione non fa nulla. Tuttavia, la teniamo per compatibilità con
 * la descrizione iniziale che prevedeva un handler chiamato dal
 * driver HAL RTC. */
void app_rtc_wakeup_handler(app_rtc_event_t event)
{
    (void)event;
    /* Nulla da fare: l'invio in coda avviene direttamente nel
     * callback del timer software. Se si utilizzasse il RTC hardware
     * bisognerebbe chiamare xQueueSendFromISR qui. */
}