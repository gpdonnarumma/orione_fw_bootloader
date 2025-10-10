/**
 * @file orione_camera.h
 * @brief Driver semplificato per modulo camera ESP32 con interfaccia UART
 * @author IoT Solutions
 * @date 2024
 * @version 2.0
 *
 * Driver ottimizzato per gestione modulo ESP32-CAM via LPUART.
 * Supporta solo le funzionalità essenziali per l'acquisizione immagini.
 * Comunicazione su PC0 (RX) e PC1 (TX) configurati come LPUART1.
 */

#ifndef ORIONE_CAMERA_H
#define ORIONE_CAMERA_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "orione_hal.h"

/*******************************************************************************
 * DEFINIZIONI E COSTANTI
 ******************************************************************************/

/* Configurazione UART camera */
#define CAMERA_UART_BAUDRATE        115200
#define CAMERA_UART_TIMEOUT_MS      10000
#define CAMERA_CMD_BUFFER_SIZE      128
#define CAMERA_RESP_BUFFER_SIZE     512
#define CAMERA_MAX_IMAGE_SIZE       (200 * 1024)  /* Max 200KB per immagine */

/* Pin di controllo - Usa CAM_RST_PIN da orione_hal.h */
/* Il pin PON del modulo camera è gestito esternamente se necessario */

/* Tempi di attesa */
#define CAMERA_POWER_ON_DELAY_MS    3000   /* Tempo avvio ESP32 */
#define CAMERA_CMD_DELAY_MS         100
#define CAMERA_SNAP_TIMEOUT_MS      15000  /* Timeout acquisizione foto */

/* Comandi CLI ESP32 */
#define CAMERA_CMD_SNAP             "snap"
#define CAMERA_CMD_SHOW             "show"
#define CAMERA_CMD_STROBE_ENABLE    "strobe enable"
#define CAMERA_CMD_STROBE_DISABLE   "strobe disable"
#define CAMERA_CMD_SET              "set"
#define CAMERA_CMD_HELP             "help"
#define CAMERA_CMD_EXIT             "exit"

/* Terminatore comandi */
#define CAMERA_CMD_TERMINATOR       "\r\n"

/* Marcatori JPEG */
#define JPEG_MARKER_SOI             0xFFD8  /* Start of Image */
#define JPEG_MARKER_EOI             0xFFD9  /* End of Image */

/*******************************************************************************
 * ENUMERAZIONI
 ******************************************************************************/

/**
 * @brief Stati della camera
 */
typedef enum {
    CAMERA_STATE_OFF = 0,           /**< Camera spenta */
    CAMERA_STATE_INITIALIZING,      /**< Inizializzazione */
    CAMERA_STATE_READY,             /**< Pronta per acquisizione */
    CAMERA_STATE_CAPTURING,         /**< Acquisizione in corso */
    CAMERA_STATE_ERROR              /**< Errore */
} camera_state_t;

/**
 * @brief Codici errore camera
 */
typedef enum {
    CAMERA_OK = 0,                 /**< Nessun errore */
    CAMERA_ERR_TIMEOUT,            /**< Timeout operazione */
    CAMERA_ERR_INVALID_PARAM,      /**< Parametro non valido */
    CAMERA_ERR_NOT_INITIALIZED,    /**< Camera non inizializzata */
    CAMERA_ERR_COMM,               /**< Errore comunicazione UART */
    CAMERA_ERR_CAPTURE,            /**< Errore acquisizione */
    CAMERA_ERR_MEMORY,             /**< Memoria insufficiente */
    CAMERA_ERR_JPEG,               /**< Errore formato JPEG */
    CAMERA_ERR_BUSY                /**< Camera occupata */
} camera_error_t;

/*******************************************************************************
 * STRUTTURE DATI
 ******************************************************************************/

/**
 * @brief Informazioni immagine acquisita
 */
typedef struct {
    uint32_t size;                  /**< Dimensione in bytes */
    uint32_t capture_time_ms;       /**< Tempo acquisizione */
    uint32_t timestamp;             /**< Timestamp acquisizione */
    bool valid;                     /**< Immagine valida */
} camera_image_info_t;

/**
 * @brief Handle camera
 */
typedef struct {
    /* Stato */
    camera_state_t state;
    bool initialized;
    bool powered;

    /* UART wrapper */
    OrionUART_t uart;

    /* Buffer comunicazione */
    char cmd_buffer[CAMERA_CMD_BUFFER_SIZE];
    char resp_buffer[CAMERA_RESP_BUFFER_SIZE];

    /* Buffer immagine statico */
    uint8_t image_buffer[CAMERA_MAX_IMAGE_SIZE];
    uint32_t image_size;

    /* Info ultima immagine */
    camera_image_info_t last_image_info;

    /* Configurazione corrente (dal comando show) */
    bool strobe_enabled;

} camera_handle_t;

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Inizializzazione e Controllo
 ******************************************************************************/

/**
 * @brief Inizializza il driver camera
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_init(camera_handle_t *handle);

/**
 * @brief Deinizializza il driver camera
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_deinit(camera_handle_t *handle);

/**
 * @brief Accende la camera (se gestione alimentazione implementata)
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_power_on(camera_handle_t *handle);

/**
 * @brief Spegne la camera
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_power_off(camera_handle_t *handle);

/**
 * @brief Reset hardware della camera
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_reset(camera_handle_t *handle);

/**
 * @brief Ottiene lo stato della camera
 * @param handle Handle camera
 * @return Stato corrente
 */
camera_state_t camera_get_state(camera_handle_t *handle);

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Acquisizione Immagini
 ******************************************************************************/

/**
 * @brief Cattura un'immagine (comando snap)
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_capture(camera_handle_t *handle);

/**
 * @brief Ottiene l'ultima immagine catturata
 * @param handle Handle camera
 * @param data Puntatore ai dati immagine (output)
 * @param size Dimensione immagine (output)
 * @return CAMERA_OK se successo
 */
camera_error_t camera_get_last_image(camera_handle_t *handle, uint8_t **data, uint32_t *size);

/**
 * @brief Ottiene informazioni sull'ultima immagine
 * @param handle Handle camera
 * @param info Buffer per informazioni (output)
 * @return CAMERA_OK se successo
 */
camera_error_t camera_get_image_info(camera_handle_t *handle, camera_image_info_t *info);

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Strobe
 ******************************************************************************/

/**
 * @brief Abilita/disabilita modalità strobe
 * @param handle Handle camera
 * @param enable true per abilitare, false per disabilitare
 * @return CAMERA_OK se successo
 */
camera_error_t camera_set_strobe(camera_handle_t *handle, bool enable);

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Configurazione
 ******************************************************************************/

/**
 * @brief Mostra configurazione corrente (comando show)
 * @param handle Handle camera
 * @param config_str Buffer per stringa configurazione (può essere NULL)
 * @param max_len Lunghezza massima buffer
 * @return CAMERA_OK se successo
 */
camera_error_t camera_show_config(camera_handle_t *handle, char *config_str, uint32_t max_len);

/**
 * @brief Ripristina configurazione default
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_set_default_config(camera_handle_t *handle);

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Utility
 ******************************************************************************/

/**
 * @brief Invia comando generico alla camera
 * @param handle Handle camera
 * @param command Comando da inviare (senza terminatore)
 * @param response Buffer risposta (può essere NULL)
 * @param max_resp_len Lunghezza massima risposta
 * @param timeout_ms Timeout in millisecondi
 * @return CAMERA_OK se successo
 */
camera_error_t camera_send_command(camera_handle_t *handle,
                                   const char *command,
                                   char *response,
                                   uint32_t max_resp_len,
                                   uint32_t timeout_ms);

/**
 * @brief Verifica se immagine è JPEG valida
 * @param data Dati immagine
 * @param size Dimensione dati
 * @return true se JPEG valido
 */
bool camera_verify_jpeg(const uint8_t *data, uint32_t size);

/**
 * @brief Pulisce buffer immagine interno
 * @param handle Handle camera
 * @return CAMERA_OK se successo
 */
camera_error_t camera_clear_buffer(camera_handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif /* ORIONE_CAMERA_H */
