/*
 * app_power.c
 *
 * Implementazione delle funzioni per il risparmio energetico.
 * Integra la modalità tickless di FreeRTOS per mettere la CPU
 * in STOP o STANDBY durante i periodi di inattività. In questo
 * scheletro il comportamento viene solo illustrato con commenti.
 */

#include "app_power.h"
#include "stm32l4xx_hal.h"

/* Inizializza le componenti per il risparmio energetico. Qui si
 * potrebbe configurare l'oscillatore LSE/LSI per l'RTC o altri
 * parametri relativi all'alimentazione. Per ora la funzione è
 * vuota. */
void app_power_init(void)
{
    /* Potrebbe essere necessario abilitare il clock dell'RTC o
     * configurare la tensione di alimentazione. Dipende dalla
     * configurazione hardware. */
}

/* Funzione di sleep personalizzata per FreeRTOS. Quando la CPU va
 * in idle per un periodo lungo, FreeRTOS chiama questa funzione
 * con xExpectedIdleTime pari al numero di tick di inattività
 * pianificati. Qui dovremmo programmare un timer (ad es. RTC
 * wake-up) per svegliare la MCU dopo il tempo desiderato, poi
 * mettere la CPU in modalità STOP e, al risveglio, aggiornare il
 * contatore dei tick trascorsi. Questa implementazione è solo un
 * esempio e non esegue effettivamente l'entrata in STOP. */
void vApplicationSleep(TickType_t xExpectedIdleTime)
{
    /* Disabilita l'interrupt del tick di SysTick per evitare che
     * svegli la CPU prematuramente. */
    /* portDISABLE_INTERRUPTS(); */

    /* Calcola il tempo di sleep in millisecondi o secondi. */
    /* uint32_t sleep_ms = xExpectedIdleTime * (1000 / configTICK_RATE_HZ); */

    /* Programma il wake-up via RTC: HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, ...);
     * In un progetto reale si userebbe hrtc definito in main.c. */

    /* Entra in STOP mode. Per esempio:
     * HAL_SuspendTick();
     * HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
     * HAL_ResumeTick();
     */

    /* Al risveglio, reattiva l'interrupt del tick e informa FreeRTOS
     * del tempo trascorso. Questo può essere fatto con
     * vTaskStepTick() se necessario. */
    /* portENABLE_INTERRUPTS(); */
}