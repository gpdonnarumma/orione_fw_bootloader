/*
 * app_alarm.c
 *
 * Gestione degli allarmi hardware generati dal sensore di
 * accelerazione o di temperatura. L'ISR rilascia un semaforo e il
 * task legge i valori correnti per verificare se la soglia di
 * inclinazione (>20°, <5°) o di temperatura (>50 °C) è stata superata.
 * In tal caso invia un pacchetto dati immediato.
 */

#include "app_alarm.h"
#include "app_packets.h"
#include "app_transmission.h"

#include "iis2dh.h"
#include "STTS22HTR.h"

#include "semphr.h"
#include <stdio.h>
#include <math.h>
#include "app_debug.h"

/* Semaforo binario per notificare il task. */
static SemaphoreHandle_t alarmSemaphore = NULL;

/* Gestione locale dei sensori per gli allarmi. */
static I2C_HandleTypeDef hi2c1_alarm;
static STTS22HTR_HandleTypeDef htemp_alarm;
/* Stato precedente per soglia inclinazione. */
static int alarmLastAboveThreshold = 0;

void app_alarm_init(void)
{
    /* Crea il semaforo che l'ISR rilascerà per segnalare un evento. */
    alarmSemaphore = xSemaphoreCreateBinary();
    /* In un progetto reale qui si configurerebbero le linee GPIO
     * collegate a INT_1_XL e si abiliterebbero gli interrupt. */

    /* Inizializza accelerometro e termometro per gli allarmi. */
    IIS2DH_Init(&hi2c1_alarm);
    STTS22HTR_Init(&htemp_alarm, &hi2c1_alarm, STTS22HTR_I2C_ADDR_GND);
    STTS22HTR_SetHighThreshold(&htemp_alarm, 50.0f);
}

void app_alarm_irq_handler(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (alarmSemaphore) {
        xSemaphoreGiveFromISR(alarmSemaphore, &xHigherPriorityTaskWoken);
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void app_alarm_task(void *argument)
{
    (void)argument;
    for (;;) {
        /* Attende una notifica dall'ISR. */
        if (alarmSemaphore) {
            xSemaphoreTake(alarmSemaphore, portMAX_DELAY);
            /* Legge inclinazione e temperatura usando i driver. */
            float tiltX = 0.0f;
            float tiltY = 0.0f;
            float tempC = 0.0f;
            if (IIS2DH_ReadTilt(&hi2c1_alarm, &tiltX, &tiltY) != HAL_OK) {
                PrintDebugPort("[Alarm] Errore lettura accelerometro\r\n");
            }
            if (STTS22HTR_ReadTemperature(&htemp_alarm, &tempC) != HAL_OK) {
                PrintDebugPort("[Alarm] Errore lettura termometro\r\n");
            }
            /* Valuta le soglie: >20° oppure rientro sotto 5°. */
            float maxAbs = (fabsf(tiltX) > fabsf(tiltY)) ? fabsf(tiltX) : fabsf(tiltY);
            int aboveThreshold = (maxAbs > 20.0f) ? 1 : 0;
            int send = 0;
            if (aboveThreshold) {
                send = 1;
            } else if (alarmLastAboveThreshold && maxAbs < 5.0f) {
                send = 1;
            }
            alarmLastAboveThreshold = aboveThreshold;
            /* Controlla la soglia di temperatura. */
            if (tempC > 50.0f) {
                send = 1;
            }
            if (send) {
                app_packet_t pkt;
                app_packet_build(&pkt, "DEVICEID", tiltX, tiltY, tempC, 0);
                PrintDebugPort("[Alarm] Allarme: invio pacchetto immediato.\r\n");
                app_transmission_send(&pkt);
            }
        }
    }
}