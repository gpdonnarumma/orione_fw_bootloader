#ifndef APP_PACKETS_H
#define APP_PACKETS_H

/*
 * Modulo per la costruzione e gestione dei pacchetti dati da inviare
 * tramite il modem. Ogni pacchetto contiene l’identificativo del
 * dispositivo, l’inclinazione misurata e la temperatura rilevata.
 */

#include <stdint.h>
#include <stddef.h>

/* Struttura di pacchetto con campi minimi. In futuro potranno
 * essere aggiunti dati come coordinate GPS o immagini. */
typedef struct {
    char     device_id[32];     /* stringa con l’IMEI o altro ID */
    float    tilt_x_deg;        /* angolo di inclinazione sull’asse X */
    float    tilt_y_deg;        /* angolo di inclinazione sull’asse Y */
    float    temperature_degC;  /* temperatura in gradi Celsius */
    uint32_t timestamp;         /* UNIX epoch o RTC timestamp */
} app_packet_t;

/*
 * Inizializza le strutture interne del modulo (se necessario).
 */
void app_packets_init(void);

/*
 * Riempie una struttura app_packet_t con i dati forniti.
 *\param pkt        puntatore al pacchetto da riempire
 *\param device_id  puntatore all’ID del dispositivo (stringa null‑terminated)
 *\param tilt_x     angolo sull’asse X in gradi
 *\param tilt_y     angolo sull’asse Y in gradi
 *\param temp_c     temperatura in gradi Celsius
 *\param timestamp  timestamp corrente (secondi)
 */
void app_packet_build(app_packet_t *pkt,
                       const char *device_id,
                       float tilt_x,
                       float tilt_y,
                       float temp_c,
                       uint32_t timestamp);

/*
 * Serializza il pacchetto in un buffer di caratteri pronto per l’invio.
 * Restituisce la lunghezza dei dati scritti nel buffer.
 *\param pkt      pacchetto da serializzare
 *\param buf      buffer di destinazione
 *\param buf_len  dimensione del buffer
 */
size_t app_packet_serialize(const app_packet_t *pkt, char *buf, size_t buf_len);

#endif /* APP_PACKETS_H */