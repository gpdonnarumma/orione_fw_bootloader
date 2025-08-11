/*
 * app_transmission.h
 *
 * Gestione dell'invio dei pacchetti dati tramite il modem. Questo
 * modulo centralizza l'accensione e lo spegnimento del modem,
 * l'apertura della connessione e l'invio dei dati. Inoltre
 * gestisce ritrasmissioni in caso di errore e aggiorna i
 * contatori di trasmissioni per la logica del mode manager.
 */

#ifndef APP_TRANSMISSION_H
#define APP_TRANSMISSION_H

#include "FreeRTOS.h"
#include "task.h"
#include "app_packets.h"

/* Inizializza le risorse per il modulo di trasmissione (mutex,
 * code, ecc.). */
void app_transmission_init(void);

/* Richiede l'invio di un pacchetto. Questa funzione può essere
 * chiamata da qualsiasi task; il pacchetto verrà messo in una
 * coda e trasmesso in ordine. */
void app_transmission_send(const app_packet_t *pkt);

/* Task che gestisce la sequenza di trasmissione. Legge i pacchetti
 * dalla coda, accende il modem, apre la connessione, invia i dati
 * e poi spegne il modem. Aggiorna i contatori per la logica auto. */
void app_transmission_task(void *argument);

#endif /* APP_TRANSMISSION_H */