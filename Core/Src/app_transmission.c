/*
 * app_transmission.c
 *
 * Gestione della trasmissione dei pacchetti dati tramite il modem.
 * Riceve i pacchetti da inviare tramite una coda, accende il modem,
 * effettua la connessione e invia i dati. In questa versione
 * semplificata si limita a serializzare il pacchetto e a stamparlo.
 */

#include "app_transmission.h"

#include "queue.h"
#include "mdm.h"
#include "stm32l4xx_hal.h"
#include <stdio.h>
#include "app_debug.h"
#include <string.h>

/* Coda dei pacchetti da inviare. */
static QueueHandle_t txQueue = NULL;

/* Handle del modem e buffer di risposta. */
static MDM_HandleTypeDef hmodem;
static char mdm_resp[512];

/* UART handle del modem, definito in main.c */
extern UART_HandleTypeDef huart5;

void app_transmission_init(void)
{
    /* Crea la coda con capacità 8 pacchetti. */
    txQueue = xQueueCreate(8, sizeof(app_packet_t));
    /* Inizializza l'handle del modem con i pin corretti. */
    MDM_Init(&hmodem,
             &huart5,
             GPIOC, GPIO_PIN_10, /* PWRKEY */
             GPIOB, GPIO_PIN_6,  /* STATUS */
             GPIOB, GPIO_PIN_2,  /* PWRMON */
             mdm_resp,
             sizeof(mdm_resp));
}

void app_transmission_send(const app_packet_t *pkt)
{
    if (!txQueue || !pkt) {
        return;
    }
    /* Copia il pacchetto nella coda (by value). */
    xQueueSend(txQueue, pkt, portMAX_DELAY);
}

void app_transmission_task(void *argument)
{
    (void)argument;
    app_packet_t pkt;
    for (;;) {
        /* Attende un pacchetto da inviare. */
        if (txQueue) {
            xQueueReceive(txQueue, &pkt, portMAX_DELAY);
            /* Costruisce la URL per il servizio web. */
            char url[256];
            snprintf(url, sizeof(url),
                     "https://www.beesmart.cloud/oe/orione/write.php?tiltx=%.2f&tilty=%.2f&temp=%.2f",
                     (double)pkt.tilt_x_deg,
                     (double)pkt.tilt_y_deg,
                     (double)pkt.temperature_degC);
            PrintDebugPort("[Tx] URL richiesta: %s\r\n", url);

            /* Sequenza di accensione e invio tramite modem con retry. */
            int success = 0;
            for (int attempt = 0; attempt < 2 && !success; attempt++) {
                if (MDM_PowerOn(&hmodem) != MDM_OK) {
                    PrintDebugPort("[Tx] Errore accensione modem\r\n");
                    continue;
                }
                /* Configura modem di base: disabilita echo e inserisce PIN SIM. Non
                 * viene effettuato il parsing del risultato: si assume successo. */
                MDM_SendCommand(&hmodem, "AT\r\n", 2000);
                MDM_SendCommand(&hmodem, "ATE0\r\n", 2000);
                MDM_SendCommand(&hmodem, "AT+CPIN=\"1881\"\r\n", 5000);
                /* Apre la connessione dati e invia la richiesta HTTP. */
                if (MDM_SimComHttpGet(&hmodem, url, mdm_resp, sizeof(mdm_resp)) == MDM_OK) {
                    PrintDebugPort("[Tx] Risposta HTTP: %s\r\n", mdm_resp);
                    success = 1;
                } else {
                    PrintDebugPort("[Tx] Errore HTTP GET (tentativo %d)\r\n", attempt + 1);
                }
                /* Chiude sempre il bearer se aperto (potrebbe essere stato aperto
                 * dalla funzione HTTP) e spegne il modem. */
                MDM_PowerOff(&hmodem);
            }
            if (!success) {
                PrintDebugPort("[Tx] Trasmissione fallita dopo i tentativi\r\n");
            }
        }
    }
}
