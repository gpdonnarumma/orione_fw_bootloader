/*
 * app_setup.c
 *
 * Implementazione del modulo di setup del dispositivo. Il task
 * associato esegue la sequenza di accensione dei sensori,
 * verifica della SIM e programmazione dell'APN. In questo
 * scheletro la logica è illustrata con commenti e ritardi
 * simulati.
 */

#include "app_setup.h"
#include "app_cli.h"
#include "app_packets.h"
#include "app_transmission.h"

#include <stdio.h>
#include "app_debug.h"
#include <string.h>
#include "semphr.h"

/* In un'implementazione reale potremmo usare una coda o un semaforo
 * per avviare il task di setup su richiesta. Per semplicità, in
 * questo scheletro il task rimane in attesa passiva. */
static SemaphoreHandle_t setupSemaphore = NULL;

void app_setup_init(void)
{
    /* Crea un semaforo binario per avviare il setup. */
    setupSemaphore = xSemaphoreCreateBinary();
}

/* Funzione da chiamare per avviare la procedura di setup. Nel
 * progetto reale sarebbe invocata dal task CLI quando l'utente
 * seleziona l'opzione 1. Qui si può simulare con un rilascio del
 * semaforo da parte di un'altra funzione. */
void app_setup_start(void)
{
    if (setupSemaphore) {
        xSemaphoreGive(setupSemaphore);
    }
}

void app_setup_task(void *argument)
{
    (void)argument;
    for (;;) {
        /* Attende la richiesta di avvio del setup. */
        if (setupSemaphore) {
            xSemaphoreTake(setupSemaphore, portMAX_DELAY);

            /* Fase 1: accensione sensori. */
            PrintDebugPort("[Setup] Accensione accelerometro e termometro...\r\n");
            /* Qui si chiamerebbero le funzioni IIS2DH_Init() e
             * STTS22HTR_Init(), e si leggerebbero inclinazione e
             * temperatura per verificare il funzionamento. */
            vTaskDelay(pdMS_TO_TICKS(1000));

            /* Fase 2: accensione modem e verifica SIM. */
            PrintDebugPort("[Setup] Accensione modem e verifica SIM...\r\n");
            /* Si chiamerebbe MDM_PowerOn() e si invierebbero i
             * comandi AT+CPIN? e AT+CSQ per verificare SIM e segnale. */
            vTaskDelay(pdMS_TO_TICKS(1000));

            /* Fase 3: richiesta APN. */
            PrintDebugPort("[Setup] Inserire APN: (simulazione)\r\n");
            /* In un ambiente interattivo si leggerebbe una stringa
             * via UART; qui usiamo una stringa fittizia. */
            const char *apn = "internet";
            PrintDebugPort("[Setup] APN ricevuto: %s\r\n", apn);
            /* Si invierebbe AT+CGDCONT e AT&W per memorizzare l'APN. */

            /* Spegnimento modem e sensori. */
            PrintDebugPort("[Setup] Spegnimento modem e sensori. Setup completato.\r\n");
        }
    }
}