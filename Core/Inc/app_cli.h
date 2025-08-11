/*
 * app_cli.h
 *
 * Interfaccia del task Command Line Interface (CLI). Questo modulo
 * gestisce la comunicazione via UART con l'utente, presenta il
 * menù principale e riceve i comandi per eseguire le fasi di setup
 * e selezionare la modalità di funzionamento.
 */

#ifndef APP_CLI_H
#define APP_CLI_H

#include "FreeRTOS.h"
#include "task.h"

/* Inizializza le risorse del modulo CLI (UART, queue, ecc.). */
void app_cli_init(void);

/* Funzione di task da passare a FreeRTOS. Implementa il loop della
 * console seriale, mostra il menù e interpreta i comandi.
 */
void app_cli_task(void *argument);

#endif /* APP_CLI_H */