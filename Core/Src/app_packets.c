/*
 * app_packets.c
 *
 * Implementazione delle funzioni per costruire e serializzare
 * pacchetti dati. Per ora il pacchetto contiene l'ID del dispositivo,
 * l'inclinazione su due assi, la temperatura e un timestamp. In
 * futuro potrà essere esteso per includere coordinate GPS o
 * immagini. La serializzazione avviene in formato CSV semplice.
 */

#include "app_packets.h"
#include <string.h>
#include <stdio.h>

/* In questo modulo non sono necessarie strutture complesse, ma
 * definiamo comunque una funzione di inizializzazione per coerenza. */
void app_packets_init(void)
{
    /* Al momento non c'è nulla da inizializzare. */
}

/* Riempie un pacchetto con i valori specificati. La funzione copia
 * l'ID del dispositivo assicurandosi di non superare la dimensione
 * del campo e assegna le altre variabili. */
void app_packet_build(app_packet_t *pkt,
                       const char *device_id,
                       float tilt_x,
                       float tilt_y,
                       float temp_c,
                       uint32_t timestamp)
{
    if (!pkt) {
        return;
    }
    /* Copia sicura dell'ID del dispositivo */
    if (device_id) {
        strncpy(pkt->device_id, device_id, sizeof(pkt->device_id) - 1);
        pkt->device_id[sizeof(pkt->device_id) - 1] = '\0';
    } else {
        pkt->device_id[0] = '\0';
    }
    pkt->tilt_x_deg      = tilt_x;
    pkt->tilt_y_deg      = tilt_y;
    pkt->temperature_degC = temp_c;
    pkt->timestamp        = timestamp;
}

/* Serializza il pacchetto in un buffer di caratteri. Qui utilizziamo
 * un formato semplice separato da virgole: id,tilt_x,tilt_y,temp,timestamp
 * La funzione restituisce la lunghezza della stringa risultante. */
size_t app_packet_serialize(const app_packet_t *pkt, char *buf, size_t buf_len)
{
    if (!pkt || !buf || buf_len == 0) {
        return 0;
    }
    /* Componiamo la stringa con snprintf. */
    int written = snprintf(buf, buf_len, "%s,%.2f,%.2f,%.2f,%lu",
                           pkt->device_id,
                           (double)pkt->tilt_x_deg,
                           (double)pkt->tilt_y_deg,
                           (double)pkt->temperature_degC,
                           (unsigned long)pkt->timestamp);
    if (written < 0) {
        /* Errore durante la formattazione */
        return 0;
    }
    /* Se la stringa è stata troncata, limitare la lunghezza. */
    if ((size_t)written >= buf_len) {
        return buf_len - 1;
    }
    return (size_t)written;
}