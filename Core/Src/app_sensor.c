/*
 * app_sensor.c
 *
 * Lettura periodica dei sensori e generazione dell'allarme
 * software n. 1. Utilizza un timer software di FreeRTOS per
 * eseguire la lettura ogni 5 minuti (parametrizzabile). Confronta
 * l'inclinazione attuale con quella precedente e, se la variazione
 * attraversa la soglia di 5°, invia un pacchetto dati.
 */

#include "app_sensor.h"
#include "app_packets.h"
#include "app_transmission.h"
#include "i2c.h"
#include "iis2dh.h"
#include "STTS22HTR.h"

#include "timers.h"
#include <stdio.h>
#include <math.h>
#include "app_debug.h"

/* Timer software per il polling dei sensori. */
static TimerHandle_t sensorTimer = NULL;

/* Gestione I2C e dispositivi. Qui definiamo un handle I2C locale e
 * la struttura del termometro. In un progetto reale questi handle
 * sarebbero creati e inizializzati in main.c e passati ai moduli.
 */
static STTS22HTR_HandleTypeDef htemp;
extern I2C_HandleTypeDef hi2c1;
/* Ultimi valori di inclinazione per il confronto. */
static float lastTiltX = 0.0f;
static float lastTiltY = 0.0f;
static int   lastAboveThreshold = 0;
/* Ultimo valore di temperatura letto. */
static float lastTempC = 25.0f;

/* Parametro: periodo in secondi per il polling (default 5 min). */
static uint32_t pollingPeriodSeconds = 300;

/* Forward declaration del callback. */
static void sensor_timer_callback(TimerHandle_t xTimer);

void app_sensor_init(void)
{
    /* Inizializzazione del timer periodico. */
    sensorTimer = xTimerCreate("SensorTimer",
                               pdMS_TO_TICKS(pollingPeriodSeconds * 1000UL),
                               pdTRUE,
                               NULL,
                               sensor_timer_callback);

    //ACCENDE I SENSORI
    //HAL_GPIO_WritePin(GPIOA, VMEMS_EN_Pin, GPIO_PIN_SET);

    /* Inizializzazione sensori: accelerometro e termometro. Poiché
     * questo è un esempio di scheletro, non è presente una vera
     * configurazione dell'I2C; hi2c1 rimane zeroed. Le funzioni
     * di inizializzazione vengono comunque chiamate per mostrare
     * l'ordine corretto. */
    IIS2DH_Init(&hi2c1);
    STTS22HTR_Init(&htemp, &hi2c1, STTS22HTR_I2C_ADDR_GND);
    /* Opzionalmente si può impostare la soglia alta per il
     * termometro (ad es. 50 °C) con STTS22HTR_SetHighThreshold(). */
    STTS22HTR_SetHighThreshold(&htemp, 50.0f);
}

void app_sensor_start(void)
{
    if (sensorTimer) {
        xTimerStart(sensorTimer, 0);
    }
}

static void sensor_timer_callback(TimerHandle_t xTimer)
{
    (void)xTimer;
    float tiltX = 0.0f;
    float tiltY = 0.0f;
    float tempC = 0.0f;
    /* Legge inclinazione e temperatura dai sensori. Se la lettura
     * fallisce, stampa un messaggio ma mantiene i valori precedenti. */
    if (IIS2DH_ReadTilt(&hi2c1, &tiltX, &tiltY) != HAL_OK) {
        PrintDebugPort("[Sensor] Errore lettura accelerometro\r\n");
        tiltX = lastTiltX;
        tiltY = lastTiltY;
    }
    if (STTS22HTR_ReadTemperature(&htemp, &tempC) != HAL_OK) {
        PrintDebugPort("[Sensor] Errore lettura termometro\r\n");
        tempC = lastTempC;
    }

    /* Determina se l'inclinazione supera la soglia di 5°. In questo
     * esempio consideriamo il valore assoluto dei due assi. */
    float maxAbs = (fabsf(tiltX) > fabsf(tiltY)) ? fabsf(tiltX) : fabsf(tiltY);
    int aboveThreshold = (maxAbs > 5.0f) ? 1 : 0;
    int send = 0;
    if (lastAboveThreshold != aboveThreshold) {
        send = 1;
    }
    lastAboveThreshold = aboveThreshold;
    lastTiltX = tiltX;
    lastTiltY = tiltY;
    lastTempC = tempC;

    if (send) {
        app_packet_t pkt;
        /* In un progetto reale il device ID sarebbe letto dal modem. */
        app_packet_build(&pkt, "DEVICEID", tiltX, tiltY, tempC, 0);
        PrintDebugPort("[Sensor] Soglia inclinazione superata/rientrata, invio pacchetto.\r\n");
        app_transmission_send(&pkt);
    }
}

void app_sensor_task(void *argument)
{
    (void)argument;
    for (;;) {
        /* La lettura avviene nel callback del timer; questo task rimane in attesa. */
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}

/*
 * Ritorna gli ultimi valori di inclinazione e temperatura registrati dal
 * timer dei sensori. È possibile passare NULL per i parametri che non
 * interessano. I valori sono aggiornati nel callback del timer.
 */
void app_sensor_get_last(float *tilt_x, float *tilt_y, float *temp_c)
{
    if (tilt_x) {
        *tilt_x = lastTiltX;
    }
    if (tilt_y) {
        *tilt_y = lastTiltY;
    }
    if (temp_c) {
        *temp_c = lastTempC;
    }
}
