/*
 * app_cli.c
 *
 * Implementazione del task CLI per la console seriale. Questo
 * scheletro mostra un menu via printf e attende i comandi
 * dell'utente. In un progetto reale si userebbe la periferica
 * UART configurata in interrupt e la funzione HAL_UART_Receive_IT
 * per leggere i caratteri. Qui ci limitiamo a stampare il menu e
 * a inviare una richiesta di setup o messa in opera.
 */

#include "app_cli.h"
#include "app_setup.h"
#include "app_mode.h"
#include "app_packets.h"

/* Include la HAL per usare HAL_UART_Transmit e HAL_UART_Receive. */
#include "stm32l4xx_hal.h"

/* Gli handle delle UART sono definiti in main.c. Qui dichiariamo
 * l'handle della USART1 come esterno per poterlo utilizzare nella
 * funzione di stampa e nella lettura dei caratteri. */
extern UART_HandleTypeDef huart1;
#include <stdio.h>
#include <stdarg.h>

/* In futuro potremmo usare code per comunicare con gli altri task.
 * Per ora non sono necessarie risorse speciali. */
void app_cli_init(void)
{
    /* Nessuna inizializzazione speciale. */
}

/* Includiamo l'API di debug per stampare sulla porta seriale. */
#include "app_debug.h"
/* Task CLI: presenta il menu principale all'utente e legge la sua
 * scelta. Poiché non abbiamo accesso a una vera console in questo
 * ambiente, la funzione simula l'attesa stampando periodicamente
 * il menu. */
void app_cli_task(void *argument)
{
    (void)argument;
    /* Messaggio di benvenuto. */
    PrintDebugPort("\nOrione Firmware CLI\r\n");
    for (;;) {
        /* Stampa il menu principale e avvia un conto alla rovescia. */
        PrintDebugPort("\nMenu principale:\r\n");
        PrintDebugPort("  1. Setup Dispositivo\r\n");
        PrintDebugPort("  2. Messa in opera\r\n");
        PrintDebugPort("Digitare l'opzione desiderata (1/2).\r\n");
        PrintDebugPort("Il sistema si avvierà tra 10 secondi...\r\n");

        /* Attende input dalla porta seriale con timeout di 100 ms
         * ripetuto per 10 secondi. Se durante il conto alla
         * rovescia arriva un carattere, lo interpreta; altrimenti
         * avvia la modalità AUTO. */
        uint8_t ch = 0;
        int received = 0;
        for (int i = 0; i < 100; i++) {
            if (HAL_UART_Receive(&huart1, &ch, 1, 100) == HAL_OK) {
                received = 1;
                break;
            }
        }

        if (received) {
            /* Echo del carattere su debug. */
            PrintDebugPort("\r\nSelezionato: %c\r\n", ch);
            if (ch == '1') {
                /* Avvia la procedura di setup. */
                PrintDebugPort("Avvio setup dispositivo...\r\n");
                app_setup_start();
            } else if (ch == '2') {
                /* Messa in opera: richiede selezione della modalità operativa. */
                PrintDebugPort("Selezionare modalità operativa:\r\n");
                PrintDebugPort("  1. ORARIO\r\n");
                PrintDebugPort("  2. VIBRAZIONI\r\n");
                PrintDebugPort("  3. AUTO (predefinita)\r\n");
                uint8_t mode_ch = 0;
                /* Attende un carattere entro 10 secondi */
                int mode_rcv = 0;
                for (int i = 0; i < 100; i++) {
                    if (HAL_UART_Receive(&huart1, &mode_ch, 1, 100) == HAL_OK) {
                        mode_rcv = 1;
                        break;
                    }
                }
                if (!mode_rcv) {
                    mode_ch = '3';
                }
                PrintDebugPort("Modalità selezionata: %c\r\n", mode_ch);
                if (mode_ch == '1') {
                    app_mode_set(APP_MODE_ORARIO);
                } else if (mode_ch == '2') {
                    app_mode_set(APP_MODE_VIBRATION);
                } else {
                    app_mode_set(APP_MODE_AUTO);
                }
            } else {
                PrintDebugPort("Opzione non valida. Riprovare.\r\n");
            }
        } else {
            /* Nessun input: avvio automatico della modalità AUTO. */
            PrintDebugPort("\r\nNessuna selezione: avvio modalità AUTO\r\n");
            app_mode_set(APP_MODE_AUTO);
        }
        /* Piccola attesa prima di riproporre il menu. */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}