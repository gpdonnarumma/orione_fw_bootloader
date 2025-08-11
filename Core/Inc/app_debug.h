/*
 * app_debug.h
 *
 * Funzioni di debug e stampa su porta seriale. Fornisce una
 * funzione PrintDebugPort analoga a printf che invia i messaggi
 * attraverso la USART1 configurata come porta di debug. Tutti i
 * messaggi a console dovrebbero passare tramite questa API per
 * garantire che vengano inviati alla porta corretta.
 */

#ifndef APP_DEBUG_H
#define APP_DEBUG_H

#include <stdarg.h>

/* Stampa formattata sulla porta di debug (USART1). Accetta un
 * formato printf-style e un numero variabile di argomenti.
 */
void PrintDebugPort(const char *fmt, ...);

#endif /* APP_DEBUG_H */