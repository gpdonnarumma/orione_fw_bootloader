/**
 * @file    orione_gnss.h
 * @brief   Driver GNSS integrato nel modem A7663E per progetto ORIONE GPS Tracker
 * @author  ORIONE Team
 * @version 1.0
 * @date    2024
 *
 * @details Driver per gestione modulo GNSS integrato nel modem SimCom A7663E.
 *          Fornisce funzionalità essenziali per tracking GPS:
 *          - Acquisizione posizione
 *          - Buffer circolare per modalità VIAGGIO
 *          - Rilevamento movimento
 */

#ifndef ORIONE_GNSS_H
#define ORIONE_GNSS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include "orione_hal.h"
#include "orione_modem.h"

/* Exported constants --------------------------------------------------------*/

/* Configurazione GNSS */
#define GNSS_POSITION_BUFFER_SIZE   20     /* Buffer per modalità VIAGGIO */
#define GNSS_MIN_SATELLITES         4      /* Minimo satelliti per fix valido */
#define GNSS_STARTUP_TIMEOUT_MS     60000  /* Timeout acquisizione primo fix */
#define GNSS_UPDATE_TIMEOUT_MS      5000   /* Timeout aggiornamento posizione */

/* Soglie movimento */
#define GNSS_MOVEMENT_THRESHOLD_M   10.0f  /* Soglia movimento in metri */
#define GNSS_EARTH_RADIUS_M         6371000.0f /* Raggio terrestre per calcoli */

#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif

#define DEG_TO_RAD2             (M_PI / 180.0)
#define RAD_TO_DEG              (180.0 / M_PI)


/* Exported types ------------------------------------------------------------*/

/**
 * @brief Codici di errore GNSS
 */
typedef enum {
    GNSS_OK = 0,                   /**< Operazione completata */
    GNSS_ERROR = -1,               /**< Errore generico */
    GNSS_ERROR_TIMEOUT = -2,       /**< Timeout operazione */
    GNSS_ERROR_NO_FIX = -3,        /**< Nessun fix GPS */
    GNSS_ERROR_MODEM = -4,         /**< Errore comunicazione modem */
    GNSS_ERROR_NOT_READY = -5      /**< GNSS non pronto */
} gnss_error_t;

/**
 * @brief Stato del fix GPS
 */
typedef enum {
    GNSS_FIX_NONE = 0,             /**< Nessun fix */
    GNSS_FIX_2D = 2,               /**< Fix 2D */
    GNSS_FIX_3D = 3                /**< Fix 3D */
} gnss_fix_type_t;

/**
 * @brief Dati posizione GPS
 */
typedef struct {
    double latitude;                /**< Latitudine in gradi decimali */
    double longitude;               /**< Longitudine in gradi decimali */
    float altitude;                 /**< Altitudine in metri */
    float speed_kmh;                /**< Velocità in km/h */
    float course;                   /**< Direzione in gradi */
    uint8_t satellites;             /**< Numero satelliti utilizzati */
    float hdop;
	float pdop;
    gnss_fix_type_t fix_type;       /**< Tipo di fix */
    uint32_t timestamp;             /**< Timestamp acquisizione */
    bool valid;                     /**< Dati validi */
} gnss_position_t;

/**
 * @brief Buffer circolare per modalità VIAGGIO
 */
typedef struct {
    gnss_position_t positions[GNSS_POSITION_BUFFER_SIZE];
    uint8_t head;                   /**< Indice testa (scrittura) */
    uint8_t tail;                   /**< Indice coda (lettura) */
    uint8_t count;                  /**< Numero elementi nel buffer */
    bool full;                      /**< Buffer pieno */
} gnss_buffer_t;

/**
 * @brief Informazioni stato GNSS
 */
typedef struct {
    bool powered;                   /**< GNSS acceso */
    bool fix_valid;                 /**< Fix valido disponibile */
    uint32_t time_to_first_fix;     /**< Tempo per primo fix (ms) */
    uint32_t last_fix_time;         /**< Timestamp ultimo fix */
    uint32_t total_fixes;           /**< Numero totale di fix */
} gnss_status_t;

/**
 * @brief Handle principale GNSS
 */
typedef struct {
    /* Riferimento al modem */
    modem_handle_t *modem;          /**< Handle del modem */

    /* Stato */
    bool initialized;               /**< Driver inizializzato */
    gnss_status_t status;           /**< Stato GNSS */

    /* Dati correnti */
    gnss_position_t current_position;  /**< Posizione corrente */
    gnss_position_t last_position;     /**< Ultima posizione valida */

    /* Buffer modalità VIAGGIO */
    gnss_buffer_t travel_buffer;       /**< Buffer posizioni */

    /* Configurazione */
    bool auto_update;                   /**< Aggiornamento automatico */
    uint32_t update_interval_ms;        /**< Intervallo aggiornamento */

    /* Rilevamento movimento */
    float total_distance_m;             /**< Distanza totale percorsa */
    bool movement_detected;             /**< Flag movimento rilevato */

} gnss_handle_t;

/* Exported functions --------------------------------------------------------*/

/* === Inizializzazione e controllo === */

/**
 * @brief Inizializza il driver GNSS
 * @param handle Handle GNSS
 * @param modem Handle del modem (deve essere già inizializzato)
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_Init(gnss_handle_t *handle, modem_handle_t *modem);

/**
 * @brief Deinizializza il driver GNSS
 * @param handle Handle GNSS
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_DeInit(gnss_handle_t *handle);

/**
 * @brief Accende il modulo GNSS
 * @param handle Handle GNSS
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_PowerOn(gnss_handle_t *handle);

/**
 * @brief Spegne il modulo GNSS
 * @param handle Handle GNSS
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_PowerOff(gnss_handle_t *handle);

/**
 * @brief Verifica se GNSS è acceso
 * @param handle Handle GNSS
 * @return true se acceso
 */
bool GNSS_IsPowered(const gnss_handle_t *handle);

/* === Acquisizione posizione === */

/**
 * @brief Legge la posizione corrente
 * @param handle Handle GNSS
 * @param position Puntatore struttura posizione (output)
 * @return GNSS_OK se posizione valida
 */
gnss_error_t GNSS_GetPosition(gnss_handle_t *handle, gnss_position_t *position);

/**
 * @brief Attende acquisizione fix GPS
 * @param handle Handle GNSS
 * @param timeout_ms Timeout in millisecondi
 * @return GNSS_OK se fix acquisito
 */
gnss_error_t GNSS_WaitForFix(gnss_handle_t *handle, uint32_t timeout_ms);

/**
 * @brief Verifica se è disponibile un fix valido
 * @param handle Handle GNSS
 * @return true se fix disponibile
 */
bool GNSS_HasValidFix(const gnss_handle_t *handle);

/**
 * @brief Ottiene il tipo di fix corrente
 * @param handle Handle GNSS
 * @return Tipo di fix
 */
gnss_fix_type_t GNSS_GetFixType(const gnss_handle_t *handle);

/* === Buffer modalità VIAGGIO === */

/**
 * @brief Aggiunge posizione corrente al buffer
 * @param handle Handle GNSS
 * @return GNSS_OK se aggiunta con successo
 */
gnss_error_t GNSS_AddPositionToBuffer(gnss_handle_t *handle);

/**
 * @brief Ottiene tutte le posizioni dal buffer
 * @param handle Handle GNSS
 * @param positions Array di output (min GNSS_POSITION_BUFFER_SIZE elementi)
 * @param count Numero di posizioni copiate (output)
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_GetBufferedPositions(gnss_handle_t *handle,
                                       gnss_position_t *positions,
                                       uint8_t *count);

/**
 * @brief Svuota il buffer posizioni
 * @param handle Handle GNSS
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_ClearBuffer(gnss_handle_t *handle);

/**
 * @brief Ottiene numero posizioni nel buffer
 * @param handle Handle GNSS
 * @return Numero posizioni
 */
uint8_t GNSS_GetBufferCount(const gnss_handle_t *handle);

/* === Rilevamento movimento === */

/**
 * @brief Calcola distanza tra due posizioni
 * @param pos1 Prima posizione
 * @param pos2 Seconda posizione
 * @return Distanza in metri
 */
float GNSS_CalculateDistance(const gnss_position_t *pos1,
                             const gnss_position_t *pos2);

/**
 * @brief Verifica se c'è stato movimento significativo
 * @param handle Handle GNSS
 * @param threshold_m Soglia movimento in metri
 * @return true se movimento rilevato
 */
bool GNSS_IsMovementDetected(gnss_handle_t *handle, float threshold_m);

/**
 * @brief Resetta il rilevamento movimento
 * @param handle Handle GNSS
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_ResetMovementDetection(gnss_handle_t *handle);

/* === Utility === */

/**
 * @brief Ottiene informazioni stato GNSS
 * @param handle Handle GNSS
 * @param status Puntatore struttura stato (output)
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_GetStatus(const gnss_handle_t *handle, gnss_status_t *status);

/**
 * @brief Ottiene numero satelliti visibili
 * @param handle Handle GNSS
 * @return Numero satelliti
 */
uint8_t GNSS_GetSatelliteCount(const gnss_handle_t *handle);

/**
 * @brief Converte posizione in stringa formattata
 * @param position Posizione da convertire
 * @param buffer Buffer di output
 * @param buffer_size Dimensione buffer
 * @return GNSS_OK se successo
 */
gnss_error_t GNSS_FormatPosition(const gnss_position_t *position,
                                 char *buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* ORIONE_GNSS_H */
