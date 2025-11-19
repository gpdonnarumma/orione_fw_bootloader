/**
 ******************************************************************************
 * @file           : app_ota.h
 * @brief          : Header pubblico modulo OTA firmware update
 * @author         : ORIONE Team - OTA Implementation
 * @version        : 1.0
 * @date           : 2025
 ******************************************************************************
 * @attention
 *
 * API pubblica per download e installazione aggiornamenti firmware OTA.
 *
 * Utilizzo tipico:
 * 1. OTA_Init() - Inizializza modulo
 * 2. OTA_SetProgressCallback() - Registra callback progresso (opzionale)
 * 3. OTA_Download() - Scarica firmware da URL
 * 4. OTA_ActivateUpdate() - Attiva update e resetta MCU
 *
 ******************************************************************************
 */

#ifndef APP_OTA_H
#define APP_OTA_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "app_ota_types.h"

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Inizializza modulo OTA
 * @param handle: Puntatore handle OTA
 * @param modem: Puntatore handle modem (già inizializzato)
 * @retval ota_error_t: OTA_OK se successo
 */
ota_error_t OTA_Init(ota_handle_t *handle, modem_handle_t *modem);

/**
 * @brief Scarica firmware da URL via HTTPS
 * @param handle: Puntatore handle OTA
 * @param firmware_url: URL completo firmware (es: "https://api.example.com/fw.bin")
 * @retval ota_error_t: OTA_OK se successo
 *
 * @note Operazione bloccante, può richiedere diversi minuti
 * @note Richiede modem connesso alla rete dati
 * @note Cancella automaticamente Bank B prima del download
 */
ota_error_t OTA_Download(ota_handle_t *handle, const char *firmware_url);

/**
 * @brief Scarica firmware con retry automatico
 * @param handle: Puntatore handle OTA
 * @param firmware_url: URL completo firmware
 * @param max_retries: Numero massimo tentativi (consigliato: 3)
 * @retval ota_error_t: OTA_OK se successo
 *
 * @note In caso di errore rete, riprova automaticamente dopo delay
 */
ota_error_t OTA_DownloadWithRetry(ota_handle_t *handle, const char *firmware_url, uint8_t max_retries);

/**
 * @brief Attiva aggiornamento firmware e resetta MCU
 * @param handle: Puntatore handle OTA
 * @retval ota_error_t: OTA_OK se successo (non ritorna mai se OK)
 *
 * @note Imposta update_pending in boot_config
 * @note Esegue reset MCU → bootloader applica update
 * @note Chiamare solo dopo OTA_Download() completato con successo
 * @note Se questa funzione ha successo, NON ritorna mai (reset MCU)
 */
ota_error_t OTA_ActivateUpdate(ota_handle_t *handle);

/**
 * @brief Registra callback notifica progresso
 * @param handle: Puntatore handle OTA
 * @param callback: Funzione callback (NULL per disabilitare)
 *
 * @note Callback chiamato ogni ~4 KB scaricati
 */
void OTA_SetProgressCallback(ota_handle_t *handle, ota_progress_callback_t callback);

/**
 * @brief Ottiene stato corrente OTA
 * @param handle: Puntatore handle OTA
 * @retval ota_state_t: Stato corrente
 */
ota_state_t OTA_GetState(const ota_handle_t *handle);

/**
 * @brief Ottiene ultimo errore verificato
 * @param handle: Puntatore handle OTA
 * @retval ota_error_t: Ultimo errore
 */
ota_error_t OTA_GetLastError(const ota_handle_t *handle);

/**
 * @brief Ottiene informazioni progresso download
 * @param handle: Puntatore handle OTA
 * @param progress: Puntatore struttura progresso (output)
 * @retval ota_error_t: OTA_OK se successo
 */
ota_error_t OTA_GetProgress(const ota_handle_t *handle, ota_progress_t *progress);

/**
 * @brief Cancella Bank B e resetta stato OTA
 * @param handle: Puntatore handle OTA
 * @retval ota_error_t: OTA_OK se successo
 *
 * @note Utile per cleanup manuale dopo errori
 */
ota_error_t OTA_Cleanup(ota_handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif /* APP_OTA_H */
