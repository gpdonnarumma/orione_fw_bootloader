/**
 * @file orione_camera.c
 * @brief Implementazione driver semplificato camera ESP32
 * @author IoT Solutions
 * @date 2024
 * @version 2.0
 */

#include "orione_camera.h"
#include <string.h>
#include <stdio.h>

/*******************************************************************************
 * DEFINIZIONI PRIVATE
 ******************************************************************************/

/* Risposte attese */
#define RESP_OK                 "OK"
#define RESP_ERROR              "ERROR"

/* Buffer size per trasferimento immagine */
#define IMAGE_CHUNK_SIZE        1024

/*******************************************************************************
 * FUNZIONI PRIVATE - Comunicazione UART
 ******************************************************************************/

/**
 * @brief Pulisce buffer di ricezione UART
 */
static void flush_uart_buffer(camera_handle_t *handle) {
    if (!handle) return;

    Orion_UART_Clear(&handle->uart);
    memset(handle->resp_buffer, 0, CAMERA_RESP_BUFFER_SIZE);
}

/**
 * @brief Invia comando e attende risposta
 */
static camera_error_t send_command_wait_response(camera_handle_t *handle,
                                                 const char *command,
                                                 uint32_t timeout_ms) {
    if (!handle || !command) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    /* Pulisce buffer */
    flush_uart_buffer(handle);

    /* Prepara comando con terminatore */
    snprintf(handle->cmd_buffer, CAMERA_CMD_BUFFER_SIZE,
             "%s%s", command, CAMERA_CMD_TERMINATOR);

    /* Invia comando usando Orion HAL */
    HAL_StatusTypeDef status = Orion_UART_SendString(&handle->uart, handle->cmd_buffer);
    if (status != HAL_OK) {
        return CAMERA_ERR_COMM;
    }

    /* Attende risposta */
    status = Orion_UART_ReceiveLine(&handle->uart, handle->resp_buffer,
                                    CAMERA_RESP_BUFFER_SIZE, timeout_ms);

    if (status != HAL_OK) {
        return CAMERA_ERR_TIMEOUT;
    }

    /* Verifica risposta per errori */
    if (strstr(handle->resp_buffer, RESP_ERROR) != NULL) {
        return CAMERA_ERR_COMM;
    }

    return CAMERA_OK;
}

/*******************************************************************************
 * FUNZIONI PRIVATE - Gestione Immagini
 ******************************************************************************/

/**
 * @brief Riceve immagine JPEG dalla camera dopo comando snap
 */
static camera_error_t receive_jpeg_image(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    uint32_t expected_size = 0;
    uint32_t total_received = 0;

    /* Prima riceve la dimensione del file (4 bytes, little-endian) */
    uint8_t size_bytes[4];
    HAL_StatusTypeDef status = Orion_UART_Receive(&handle->uart, size_bytes, 4, 5000);

    if (status != HAL_OK) {
        return CAMERA_ERR_TIMEOUT;
    }

    /* Decodifica dimensione (little-endian) */
    expected_size = size_bytes[0] |
                   (size_bytes[1] << 8) |
                   (size_bytes[2] << 16) |
                   (size_bytes[3] << 24);

    if (expected_size == 0 || expected_size > CAMERA_MAX_IMAGE_SIZE) {
        return CAMERA_ERR_MEMORY;
    }

    /* Riceve dati immagine a blocchi */
    uint32_t start_time = Orion_GetTick();

    while (total_received < expected_size &&
           (Orion_GetElapsedTime(start_time) < CAMERA_SNAP_TIMEOUT_MS)) {

        uint32_t chunk_size = IMAGE_CHUNK_SIZE;
        if (chunk_size > (expected_size - total_received)) {
            chunk_size = expected_size - total_received;
        }

        status = Orion_UART_Receive(&handle->uart,
                                    &handle->image_buffer[total_received],
                                    chunk_size, 1000);

        if (status == HAL_OK) {
            total_received += chunk_size;
        }
    }

    if (total_received != expected_size) {
        return CAMERA_ERR_TIMEOUT;
    }

    /* Verifica validità JPEG */
    if (!camera_verify_jpeg(handle->image_buffer, total_received)) {
        return CAMERA_ERR_JPEG;
    }

    handle->image_size = total_received;
    return CAMERA_OK;
}

/**
 * @brief Parse della risposta del comando "show" per estrarre configurazione
 */
static void parse_show_response(camera_handle_t *handle) {
    if (!handle || !handle->resp_buffer[0]) return;

    /* Cerca stato strobe nella risposta */
    char *ptr = strstr(handle->resp_buffer, "strobe:");
    if (ptr) {
        handle->strobe_enabled = (strstr(ptr, "enabled") != NULL);
    }
}

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Inizializzazione e Controllo
 ******************************************************************************/

camera_error_t camera_init(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    /* Reset struttura */
    memset(handle, 0, sizeof(camera_handle_t));
    handle->state = CAMERA_STATE_OFF;
    handle->strobe_enabled = false;

    /* Inizializza wrapper UART */
    HAL_StatusTypeDef status = Orion_UART_Init(&handle->uart, &hlpuart1);
    if (status != HAL_OK) {
        return CAMERA_ERR_COMM;
    }

    /* Reset hardware camera */
    CAM_RESET_LOW();
    Orion_Delay_ms(100);
    CAM_RESET_HIGH();

    handle->initialized = true;
    return CAMERA_OK;
}

camera_error_t camera_deinit(camera_handle_t *handle) {
    if (!handle || !handle->initialized) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    /* Spegne camera se accesa */
    if (handle->state != CAMERA_STATE_OFF) {
        camera_power_off(handle);
    }

    /* Reset pin */
    CAM_RESET_LOW();

    handle->initialized = false;
    return CAMERA_OK;
}

camera_error_t camera_power_on(camera_handle_t *handle) {
    if (!handle || !handle->initialized) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    if (handle->powered) {
        return CAMERA_OK;  /* Già accesa */
    }

    handle->state = CAMERA_STATE_INITIALIZING;

    /* Reset camera */
    CAM_RESET_LOW();
    Orion_Delay_ms(100);
    CAM_RESET_HIGH();

    /* Attende avvio ESP32 */
    Orion_Delay_ms(CAMERA_POWER_ON_DELAY_MS);

    /* Verifica comunicazione con comando help */
    camera_error_t err = send_command_wait_response(handle, CAMERA_CMD_HELP, 5000);
    if (err != CAMERA_OK) {
        handle->state = CAMERA_STATE_ERROR;
        return err;
    }

    /* Ottiene configurazione attuale */
    camera_show_config(handle, NULL, 0);

    handle->state = CAMERA_STATE_READY;
    handle->powered = true;

    return CAMERA_OK;
}

camera_error_t camera_power_off(camera_handle_t *handle) {
    if (!handle || !handle->initialized) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    if (!handle->powered) {
        return CAMERA_OK;  /* Già spenta */
    }

    /* Invia comando exit per chiudere CLI */
    send_command_wait_response(handle, CAMERA_CMD_EXIT, 1000);

    /* Reset hardware */
    CAM_RESET_LOW();

    handle->state = CAMERA_STATE_OFF;
    handle->powered = false;

    return CAMERA_OK;
}

camera_error_t camera_reset(camera_handle_t *handle) {
    if (!handle || !handle->initialized) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    /* Reset hardware */
    CAM_RESET_LOW();
    Orion_Delay_ms(500);
    CAM_RESET_HIGH();

    /* Se era accesa, reinizializza */
    if (handle->powered) {
        handle->powered = false;
        return camera_power_on(handle);
    }

    return CAMERA_OK;
}

camera_state_t camera_get_state(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_STATE_ERROR;
    }
    return handle->state;
}

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Acquisizione Immagini
 ******************************************************************************/

camera_error_t camera_capture(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->powered || handle->state != CAMERA_STATE_READY) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    if (handle->state == CAMERA_STATE_CAPTURING) {
        return CAMERA_ERR_BUSY;
    }

    handle->state = CAMERA_STATE_CAPTURING;
    uint32_t capture_start = Orion_GetTick();

    /* Invia comando snap */
    camera_error_t err = send_command_wait_response(handle, CAMERA_CMD_SNAP, 2000);
    if (err != CAMERA_OK) {
        handle->state = CAMERA_STATE_ERROR;
        return err;
    }

    /* Riceve immagine JPEG */
    err = receive_jpeg_image(handle);
    if (err != CAMERA_OK) {
        handle->state = CAMERA_STATE_ERROR;
        return err;
    }

    /* Aggiorna info immagine */
    handle->last_image_info.size = handle->image_size;
    handle->last_image_info.capture_time_ms = Orion_GetElapsedTime(capture_start);
    handle->last_image_info.timestamp = Orion_GetTick();
    handle->last_image_info.valid = true;

    handle->state = CAMERA_STATE_READY;
    return CAMERA_OK;
}

camera_error_t camera_get_last_image(camera_handle_t *handle,
                                     uint8_t **data,
                                     uint32_t *size) {
    if (!handle || !data || !size) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->last_image_info.valid) {
        return CAMERA_ERR_CAPTURE;
    }

    *data = handle->image_buffer;
    *size = handle->image_size;

    return CAMERA_OK;
}

camera_error_t camera_get_image_info(camera_handle_t *handle,
                                     camera_image_info_t *info) {
    if (!handle || !info) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->last_image_info.valid) {
        return CAMERA_ERR_CAPTURE;
    }

    memcpy(info, &handle->last_image_info, sizeof(camera_image_info_t));
    return CAMERA_OK;
}

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Strobe
 ******************************************************************************/

camera_error_t camera_set_strobe(camera_handle_t *handle, bool enable) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->powered) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    /* Invia comando strobe */
    const char *cmd = enable ? CAMERA_CMD_STROBE_ENABLE : CAMERA_CMD_STROBE_DISABLE;
    camera_error_t err = send_command_wait_response(handle, cmd, 2000);

    if (err == CAMERA_OK) {
        handle->strobe_enabled = enable;
    }

    return err;
}

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Configurazione
 ******************************************************************************/

camera_error_t camera_show_config(camera_handle_t *handle,
                                  char *config_str,
                                  uint32_t max_len) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->powered) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    camera_error_t err = send_command_wait_response(handle, CAMERA_CMD_SHOW, 5000);
    if (err != CAMERA_OK) {
        return err;
    }

    /* Parse configurazione */
    parse_show_response(handle);

    /* Copia stringa se richiesto */
    if (config_str && max_len > 0) {
        strncpy(config_str, handle->resp_buffer, max_len - 1);
        config_str[max_len - 1] = '\0';
    }

    return CAMERA_OK;
}

camera_error_t camera_set_default_config(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->powered) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    /* Invia comando set default */
    char cmd[CAMERA_CMD_BUFFER_SIZE];
    snprintf(cmd, sizeof(cmd), "%s default", CAMERA_CMD_SET);

    return send_command_wait_response(handle, cmd, 2000);
}

/*******************************************************************************
 * FUNZIONI PUBBLICHE - Utility
 ******************************************************************************/

camera_error_t camera_send_command(camera_handle_t *handle,
                                   const char *command,
                                   char *response,
                                   uint32_t max_resp_len,
                                   uint32_t timeout_ms) {
    if (!handle || !command) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    if (!handle->powered) {
        return CAMERA_ERR_NOT_INITIALIZED;
    }

    camera_error_t err = send_command_wait_response(handle, command, timeout_ms);

    if (err == CAMERA_OK && response && max_resp_len > 0) {
        strncpy(response, handle->resp_buffer, max_resp_len - 1);
        response[max_resp_len - 1] = '\0';
    }

    return err;
}

bool camera_verify_jpeg(const uint8_t *data, uint32_t size) {
    if (!data || size < 4) {
        return false;
    }

    /* Verifica marcatori JPEG */
    uint16_t soi = (data[0] << 8) | data[1];
    uint16_t eoi = (data[size-2] << 8) | data[size-1];

    return (soi == JPEG_MARKER_SOI && eoi == JPEG_MARKER_EOI);
}

camera_error_t camera_clear_buffer(camera_handle_t *handle) {
    if (!handle) {
        return CAMERA_ERR_INVALID_PARAM;
    }

    memset(handle->image_buffer, 0, CAMERA_MAX_IMAGE_SIZE);
    handle->image_size = 0;
    handle->last_image_info.valid = false;

    return CAMERA_OK;
}

/*******************************************************************************
 * ESEMPIO D'USO
 ******************************************************************************/

#ifdef CAMERA_EXAMPLE

#include <stdio.h>

void camera_example_usage(void) {
    camera_handle_t camera;
    camera_error_t err;

    printf("=== Orione Camera ESP32 Example ===\n");

    /* Inizializza camera */
    printf("Inizializzazione camera...\n");
    err = camera_init(&camera);
    if (err != CAMERA_OK) {
        printf("Errore inizializzazione: %d\n", err);
        return;
    }

    /* Accende camera */
    printf("Accensione camera...\n");
    err = camera_power_on(&camera);
    if (err != CAMERA_OK) {
        printf("Errore accensione: %d\n", err);
        return;
    }

    /* Mostra configurazione */
    char config[512];
    camera_show_config(&camera, config, sizeof(config));
    printf("Configurazione:\n%s\n", config);

    /* Test acquisizione semplice */
    printf("\n--- Test Acquisizione ---\n");

    /* Abilita strobe per condizioni di scarsa luminosità */
    printf("Abilitazione strobe IR...\n");
    camera_set_strobe(&camera, true);

    /* Cattura immagine */
    printf("Acquisizione immagine...\n");
    err = camera_capture(&camera);

    if (err == CAMERA_OK) {
        camera_image_info_t info;
        camera_get_image_info(&camera, &info);

        printf("Acquisizione completata!\n");
        printf("  Dimensione: %lu bytes\n", info.size);
        printf("  Tempo acquisizione: %lu ms\n", info.capture_time_ms);

        /* Verifica validità JPEG */
        uint8_t *image_data;
        uint32_t image_size;
        camera_get_last_image(&camera, &image_data, &image_size);

        if (camera_verify_jpeg(image_data, image_size)) {
            printf("  Validazione JPEG: OK\n");
        } else {
            printf("  Validazione JPEG: FALLITA\n");
        }
    } else {
        printf("Errore acquisizione: %d\n", err);
    }

    /* Test comando personalizzato */
    printf("\n--- Test Comando Personalizzato ---\n");
    char response[256];
    err = camera_send_command(&camera, "help", response, sizeof(response), 5000);
    if (err == CAMERA_OK) {
        printf("Risposta help:\n%s\n", response);
    }

    /* Ripristina default */
    printf("\nRipristino configurazione default...\n");
    camera_set_default_config(&camera);

    /* Disabilita strobe */
    camera_set_strobe(&camera, false);

    /* Spegne camera */
    printf("Spegnimento camera...\n");
    camera_power_off(&camera);

    /* Cleanup */
    camera_deinit(&camera);

    printf("\nEsempio completato!\n");
}

#endif /* CAMERA_EXAMPLE */
