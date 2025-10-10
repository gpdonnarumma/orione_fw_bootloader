/**
 * @file    orione_gnss.c
 * @brief   Implementazione driver GNSS integrato nel modem A7663E
 * @author  ORIONE Team
 * @version 1.0
 * @date    2024
 */

/* Includes ------------------------------------------------------------------*/
#include "orione_gnss.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* Private defines -----------------------------------------------------------*/

/* Comandi AT per GNSS */
#define AT_CMD_GPS_POWER_ON     "AT+CGPS=1"        /* Accende GPS */
#define AT_CMD_GPS_POWER_OFF    "AT+CGPS=0"        /* Spegne GPS */
#define AT_CMD_GPS_STATUS       "AT+CGPS?"         /* Stato GPS */
#define AT_CMD_GPS_INFO         "AT+CGPSINFO"      /* Info posizione */
#define AT_CMD_GPS_RESET        "AT+CGPSRST=0"     /* Cold reset */
#define AT_CMD_GPS_NMEA_ON      "AT+CGPSOUT=1"     /* Abilita output NMEA */
#define AT_CMD_GPS_NMEA_OFF     "AT+CGPSOUT=0"     /* Disabilita output NMEA */

/* Costanti per calcoli */
#define DEG_TO_RAD              (M_PI / 180.0)
#define RAD_TO_DEG              (180.0 / M_PI)

/* Private function prototypes -----------------------------------------------*/
static gnss_error_t parse_gps_info(const char *response, gnss_position_t *position);
static gnss_error_t send_gps_command(gnss_handle_t *handle, const char *cmd,
                                     char *response, size_t response_size,
                                     uint32_t timeout_ms);
static void buffer_add_position(gnss_buffer_t *buffer, const gnss_position_t *position);
static double string_to_coordinate(const char *str, char hemisphere);

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Invia comando AT per GNSS tramite modem
 */
static gnss_error_t send_gps_command(gnss_handle_t *handle, const char *cmd,
                                     char *response, size_t response_size,
                                     uint32_t timeout_ms)
{
    if (!handle || !handle->modem) {
        return GNSS_ERROR;
    }

    modem_error_t err = Modem_SendATCommand(handle->modem, cmd,
                                            response, response_size, timeout_ms);

    switch (err) {
        case MODEM_OK:
            return GNSS_OK;
        case MODEM_ERROR_TIMEOUT:
            return GNSS_ERROR_TIMEOUT;
        default:
            return GNSS_ERROR_MODEM;
    }
}

/**
 * @brief Parse risposta AT+CGPSINFO
 * Formato: +CGPSINFO: [lat],[N/S],[lon],[E/W],[date],[UTC time],[alt],[speed],[course]
 * Esempio: +CGPSINFO: 4145.8912,N,01229.1234,E,231124,101530.0,545.4,0.0,180.0
 */
static gnss_error_t parse_gps_info(const char *response, gnss_position_t *position)
{
    if (!response || !position) {
        return GNSS_ERROR;
    }

    /* Reset struttura */
    memset(position, 0, sizeof(gnss_position_t));
    position->valid = false;

    /* Cerca inizio dati GPS */
    const char *start = strstr(response, "+CGPSINFO:");
    if (!start) {
        return GNSS_ERROR_NO_FIX;
    }

    start += strlen("+CGPSINFO:");
    while (*start == ' ') start++;

    /* Se la risposta è vuota o contiene solo virgole, non c'è fix */
    if (*start == '\r' || *start == '\n' || strncmp(start, ",,,", 3) == 0) {
        return GNSS_ERROR_NO_FIX;
    }

    /* Parse dei campi */
    char lat_str[16], lat_dir;
    char lon_str[16], lon_dir;
    char date_str[8], time_str[12];
    float alt, speed, course;

    int parsed = sscanf(start, "%15[^,],%c,%15[^,],%c,%6[^,],%11[^,],%f,%f,%f",
                        lat_str, &lat_dir,
                        lon_str, &lon_dir,
                        date_str, time_str,
                        &alt, &speed, &course);

    if (parsed < 9) {
        return GNSS_ERROR_NO_FIX;
    }

    /* Converti coordinate in gradi decimali */
    position->latitude = string_to_coordinate(lat_str, lat_dir);
    position->longitude = string_to_coordinate(lon_str, lon_dir);
    position->altitude = alt;
    position->speed_kmh = speed;
    position->course = course;

    /* Assumi fix 3D se abbiamo tutti i dati */
    position->fix_type = GNSS_FIX_3D;
    position->satellites = 6;  /* Valore di default, il modem non lo fornisce direttamente */
    position->timestamp = Orion_GetTick();
    position->valid = true;

    return GNSS_OK;
}

/**
 * @brief Converte stringa coordinate NMEA in gradi decimali
 * @param str Stringa formato DDMM.MMMM
 * @param hemisphere N/S per latitudine, E/W per longitudine
 */
static double string_to_coordinate(const char *str, char hemisphere)
{
    if (!str || strlen(str) < 4) {
        return 0.0;
    }

    double value = atof(str);

    /* Estrai gradi e minuti */
    int degrees = (int)(value / 100.0);
    double minutes = value - (degrees * 100.0);

    /* Converti in gradi decimali */
    double decimal = degrees + (minutes / 60.0);

    /* Applica segno per emisfero */
    if (hemisphere == 'S' || hemisphere == 'W') {
        decimal = -decimal;
    }

    return decimal;
}

/**
 * @brief Aggiunge posizione al buffer circolare
 */
static void buffer_add_position(gnss_buffer_t *buffer, const gnss_position_t *position)
{
    if (!buffer || !position) {
        return;
    }

    /* Aggiungi alla posizione head */
    memcpy(&buffer->positions[buffer->head], position, sizeof(gnss_position_t));

    /* Avanza head */
    buffer->head = (buffer->head + 1) % GNSS_POSITION_BUFFER_SIZE;

    /* Aggiorna count e full flag */
    if (buffer->full) {
        /* Se pieno, avanza anche tail */
        buffer->tail = (buffer->tail + 1) % GNSS_POSITION_BUFFER_SIZE;
    } else {
        buffer->count++;
        if (buffer->count >= GNSS_POSITION_BUFFER_SIZE) {
            buffer->full = true;
            buffer->count = GNSS_POSITION_BUFFER_SIZE;
        }
    }
}

/* Exported functions --------------------------------------------------------*/

/**
 * @brief Inizializza driver GNSS
 */
gnss_error_t GNSS_Init(gnss_handle_t *handle, modem_handle_t *modem)
{
    if (!handle || !modem) {
        return GNSS_ERROR;
    }

    /* Verifica che il modem sia almeno nello stato READY */
    if (Modem_GetState(modem) < MODEM_STATE_READY) {
        return GNSS_ERROR_NOT_READY;
    }

    /* Reset struttura */
    memset(handle, 0, sizeof(gnss_handle_t));

    /* Salva riferimento al modem */
    handle->modem = modem;

    /* Configurazione di default */
    handle->update_interval_ms = 1000;  /* Update ogni secondo */
    handle->auto_update = false;

    /* Reset buffer */
    handle->travel_buffer.head = 0;
    handle->travel_buffer.tail = 0;
    handle->travel_buffer.count = 0;
    handle->travel_buffer.full = false;

    handle->initialized = true;

    return GNSS_OK;
}

/**
 * @brief Deinizializza driver GNSS
 */
gnss_error_t GNSS_DeInit(gnss_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return GNSS_ERROR;
    }

    /* Spegni se acceso */
    if (handle->status.powered) {
        GNSS_PowerOff(handle);
    }

    /* Reset struttura */
    handle->initialized = false;
    handle->modem = NULL;

    return GNSS_OK;
}

/**
 * @brief Accende modulo GNSS
 */
gnss_error_t GNSS_PowerOn(gnss_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return GNSS_ERROR;
    }

    if (handle->status.powered) {
        return GNSS_OK;  /* Già acceso */
    }

    char response[256];
    gnss_error_t err;

    /* Accendi GPS */
    err = send_gps_command(handle, AT_CMD_GPS_POWER_ON,
                          response, sizeof(response), 5000);
    if (err != GNSS_OK) {
        return err;
    }

    /* Disabilita output NMEA automatico (usiamo polling) */
    send_gps_command(handle, AT_CMD_GPS_NMEA_OFF,
                    response, sizeof(response), 1000);

    handle->status.powered = true;
    handle->status.fix_valid = false;
    handle->status.time_to_first_fix = 0;

    return GNSS_OK;
}

/**
 * @brief Spegne modulo GNSS
 */
gnss_error_t GNSS_PowerOff(gnss_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return GNSS_ERROR;
    }

    if (!handle->status.powered) {
        return GNSS_OK;  /* Già spento */
    }

    char response[256];
    gnss_error_t err;

    /* Spegni GPS */
    err = send_gps_command(handle, AT_CMD_GPS_POWER_OFF,
                          response, sizeof(response), 5000);
    if (err != GNSS_OK) {
        return err;
    }

    handle->status.powered = false;
    handle->status.fix_valid = false;

    return GNSS_OK;
}

/**
 * @brief Verifica se GNSS è acceso
 */
bool GNSS_IsPowered(const gnss_handle_t *handle)
{
    if (!handle) {
        return false;
    }
    return handle->status.powered;
}

/**
 * @brief Legge posizione corrente
 */
gnss_error_t GNSS_GetPosition(gnss_handle_t *handle, gnss_position_t *position)
{
    if (!handle || !handle->initialized || !position) {
        return GNSS_ERROR;
    }

    if (!handle->status.powered) {
        return GNSS_ERROR_NOT_READY;
    }

    char response[512];
    gnss_error_t err;

    /* Richiedi informazioni GPS */
    err = send_gps_command(handle, AT_CMD_GPS_INFO,
                          response, sizeof(response), 3000);
    if (err != GNSS_OK) {
        return err;
    }

    /* Parse risposta */
    err = parse_gps_info(response, &handle->current_position);
    if (err != GNSS_OK) {
        return err;
    }

    /* Aggiorna stato */
    if (handle->current_position.valid) {
        handle->status.fix_valid = true;
        handle->status.last_fix_time = Orion_GetTick();
        handle->status.total_fixes++;

        /* Salva come ultima posizione valida */
        memcpy(&handle->last_position, &handle->current_position,
               sizeof(gnss_position_t));
    }

    /* Copia risultato */
    memcpy(position, &handle->current_position, sizeof(gnss_position_t));

    return GNSS_OK;
}

/**
 * @brief Attende acquisizione fix
 */
gnss_error_t GNSS_WaitForFix(gnss_handle_t *handle, uint32_t timeout_ms)
{
    if (!handle || !handle->initialized) {
        return GNSS_ERROR;
    }

    if (!handle->status.powered) {
        return GNSS_ERROR_NOT_READY;
    }

    uint32_t start_time = Orion_GetTick();
    gnss_position_t pos;

    while ((Orion_GetTick() - start_time) < timeout_ms) {
        if (GNSS_GetPosition(handle, &pos) == GNSS_OK && pos.valid) {
            /* Primo fix acquisito */
            if (handle->status.time_to_first_fix == 0) {
                handle->status.time_to_first_fix = Orion_GetTick() - start_time;
            }
            return GNSS_OK;
        }

        Orion_Delay_ms(1000);  /* Riprova ogni secondo */
    }

    return GNSS_ERROR_TIMEOUT;
}

/**
 * @brief Verifica se fix disponibile
 */
bool GNSS_HasValidFix(const gnss_handle_t *handle)
{
    if (!handle) {
        return false;
    }
    return handle->status.fix_valid && handle->current_position.valid;
}

/**
 * @brief Ottiene tipo di fix
 */
gnss_fix_type_t GNSS_GetFixType(const gnss_handle_t *handle)
{
    if (!handle || !handle->status.fix_valid) {
        return GNSS_FIX_NONE;
    }
    return handle->current_position.fix_type;
}

/**
 * @brief Aggiunge posizione al buffer
 */
gnss_error_t GNSS_AddPositionToBuffer(gnss_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return GNSS_ERROR;
    }

    /* Aggiorna posizione corrente */
    gnss_position_t pos;
    gnss_error_t err = GNSS_GetPosition(handle, &pos);
    if (err != GNSS_OK) {
        return err;
    }

    if (!pos.valid) {
        return GNSS_ERROR_NO_FIX;
    }

    /* Aggiungi al buffer */
    buffer_add_position(&handle->travel_buffer, &pos);

    return GNSS_OK;
}

/**
 * @brief Ottiene posizioni dal buffer
 */
gnss_error_t GNSS_GetBufferedPositions(gnss_handle_t *handle,
                                       gnss_position_t *positions,
                                       uint8_t *count)
{
    if (!handle || !positions || !count) {
        return GNSS_ERROR;
    }

    *count = 0;
    gnss_buffer_t *buffer = &handle->travel_buffer;

    if (buffer->count == 0) {
        return GNSS_OK;  /* Buffer vuoto */
    }

    /* Copia tutte le posizioni */
    uint8_t idx = buffer->tail;
    for (uint8_t i = 0; i < buffer->count; i++) {
        memcpy(&positions[i], &buffer->positions[idx], sizeof(gnss_position_t));
        idx = (idx + 1) % GNSS_POSITION_BUFFER_SIZE;
        (*count)++;
    }

    return GNSS_OK;
}

/**
 * @brief Svuota buffer posizioni
 */
gnss_error_t GNSS_ClearBuffer(gnss_handle_t *handle)
{
    if (!handle) {
        return GNSS_ERROR;
    }

    handle->travel_buffer.head = 0;
    handle->travel_buffer.tail = 0;
    handle->travel_buffer.count = 0;
    handle->travel_buffer.full = false;

    return GNSS_OK;
}

/**
 * @brief Ottiene numero posizioni nel buffer
 */
uint8_t GNSS_GetBufferCount(const gnss_handle_t *handle)
{
    if (!handle) {
        return 0;
    }
    return handle->travel_buffer.count;
}

/**
 * @brief Calcola distanza tra due posizioni (formula Haversine)
 */
float GNSS_CalculateDistance(const gnss_position_t *pos1,
                             const gnss_position_t *pos2)
{
    if (!pos1 || !pos2 || !pos1->valid || !pos2->valid) {
        return 0.0f;
    }

    /* Converti in radianti */
    double lat1_rad = pos1->latitude * DEG_TO_RAD;
    double lat2_rad = pos2->latitude * DEG_TO_RAD;
    double lon1_rad = pos1->longitude * DEG_TO_RAD;
    double lon2_rad = pos2->longitude * DEG_TO_RAD;

    /* Differenze */
    double dlat = lat2_rad - lat1_rad;
    double dlon = lon2_rad - lon1_rad;

    /* Formula Haversine */
    double a = sin(dlat/2.0) * sin(dlat/2.0) +
               cos(lat1_rad) * cos(lat2_rad) *
               sin(dlon/2.0) * sin(dlon/2.0);

    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));

    /* Distanza in metri */
    float distance = (float)(GNSS_EARTH_RADIUS_M * c);

    return distance;
}

/**
 * @brief Verifica movimento
 */
bool GNSS_IsMovementDetected(gnss_handle_t *handle, float threshold_m)
{
    if (!handle || !handle->initialized) {
        return false;
    }

    /* Aggiorna posizione */
    gnss_position_t current;
    if (GNSS_GetPosition(handle, &current) != GNSS_OK || !current.valid) {
        return false;
    }

    /* Se non c'è posizione precedente, salva questa */
    if (!handle->last_position.valid) {
        memcpy(&handle->last_position, &current, sizeof(gnss_position_t));
        return false;
    }

    /* Calcola distanza dall'ultima posizione */
    float distance = GNSS_CalculateDistance(&handle->last_position, &current);

    /* Aggiorna distanza totale */
    if (distance > threshold_m) {
        handle->total_distance_m += distance;
        handle->movement_detected = true;
        return true;
    }

    handle->movement_detected = false;
    return false;
}

/**
 * @brief Reset rilevamento movimento
 */
gnss_error_t GNSS_ResetMovementDetection(gnss_handle_t *handle)
{
    if (!handle) {
        return GNSS_ERROR;
    }

    handle->total_distance_m = 0.0f;
    handle->movement_detected = false;

    /* Aggiorna posizione di riferimento */
    GNSS_GetPosition(handle, &handle->last_position);

    return GNSS_OK;
}

/**
 * @brief Ottiene stato GNSS
 */
gnss_error_t GNSS_GetStatus(const gnss_handle_t *handle, gnss_status_t *status)
{
    if (!handle || !status) {
        return GNSS_ERROR;
    }

    memcpy(status, &handle->status, sizeof(gnss_status_t));
    return GNSS_OK;
}

/**
 * @brief Ottiene numero satelliti
 */
uint8_t GNSS_GetSatelliteCount(const gnss_handle_t *handle)
{
    if (!handle || !handle->status.fix_valid) {
        return 0;
    }
    return handle->current_position.satellites;
}

/**
 * @brief Formatta posizione in stringa
 */
gnss_error_t GNSS_FormatPosition(const gnss_position_t *position,
                                 char *buffer, size_t buffer_size)
{
    if (!position || !buffer || buffer_size < 64) {
        return GNSS_ERROR;
    }

    if (!position->valid) {
        snprintf(buffer, buffer_size, "No Fix");
        return GNSS_OK;
    }

    /* Formato: LAT,LON,ALT,SPD */
    snprintf(buffer, buffer_size,
             "%.6f,%.6f,%.1f,%.1f",
             position->latitude,
             position->longitude,
             position->altitude,
             position->speed_kmh);

    return GNSS_OK;
}

/* End of file ---------------------------------------------------------------*/
