/*
 * app_debug.c
 *
 * Implementazione della funzione di stampa su porta di debug.
 * Utilizza HAL_UART_Transmit per inviare i dati via USART1.
 */

#include "app_debug.h"
#include "stm32l4xx_hal.h"

#include <stdio.h>
#include <stdarg.h>

/* Handle della USART1 definito in main.c */
extern UART_HandleTypeDef huart1;

void PrintDebugPort(const char *fmt, ...)
{
    char buf[128];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (len > 0) {
        if (len > (int)sizeof(buf)) {
            len = sizeof(buf);
        }
        HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, HAL_MAX_DELAY);
    }
}