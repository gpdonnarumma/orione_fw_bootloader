/**
 * @file    orione_gnss.c
 * @brief   Implementazione driver GNSS integrato nel modem A7663E
 * @author  ORIONE Team
 * @version 1.0
 * @date    2024
 */

/* Includes ------------------------------------------------------------------*/
#include "orione_gnss.h"
#include "main.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* Private defines -----------------------------------------------------------*/

/* Comandi AT per GNSS */
#define AT_CMD_GPS_POWER_ON     "AT+CGNSSPWR=1"        /* Accende GPS */
#define AT_CMD_GPS_POWER_OFF    "AT+CGNSSPWR=0"        /* Spegne GPS */
#define AT_CMD_GPS_STATUS       "AT+CGNSS?"         /* Stato GPS */
#define AT_CMD_GPS_INFO         "AT+CGNSSINFO"      /* Info posizione */
#define AT_CMD_GPS_RESET        "AT+CGPSRST=0"     /* Cold reset */
#define AT_CMD_GPS_NMEA_ON      "AT+CGPSOUT=1"     /* Abilita output NMEA */
#define AT_CMD_GPS_NMEA_OFF     "AT+CGPSOUT=0"     /* Disabilita output NMEA */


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
 * @brief Converte coordinate da formato NMEA (ddmm.mmmmmm) a gradi decimali
 *
 * @param nmea_coord Coordinata in formato ddmm.mmmmmm (es: 4036.9689994)
 * @param direction Direzione: 'N', 'S', 'E', 'W'
 * @return double Coordinata in gradi decimali
 *
 * Esempio:
 *   Input:  4036.9689994, 'N'
 *   Output: 40.616149990 (gradi decimali)
 */
static double nmea_to_decimal(double nmea_coord, char direction)
{
    /* Separa gradi e minuti
     * Per latitudine: ddmm.mmmmmm -> dd + mm.mmmmmm/60
     * Per longitudine: dddmm.mmmmmm -> ddd + mm.mmmmmm/60
     */
    int degrees = (int)(nmea_coord / 100);  // Parte intera divisa per 100
    double minutes = nmea_coord - (degrees * 100);  // Parte decimale

    double decimal = degrees + (minutes / 60.0);

    /* Applica segno in base alla direzione */
    if (direction == 'S' || direction == 'W') {
        decimal = -decimal;
    }

    return decimal;
}

/**
 * @brief Parse risposta AT+CGNSSINFO
 *
 * Formato REALE (A7663E):
 * +CGNSSINFO: <mode>,<GPS-SVs>,<GLONASS-SVs>,<lat>,<N/S>,<log>,<E/W>,<date>,<UTC-time>,...
 *
 * Esempio reale:
 * 3,09,07,40.6161575,N,14.9688263,E,131125,174027.000,117.80,0.073,0.00,1.17,0.75,0.89,15
 *
 * NOTA: Le coordinate arrivano GIÀ in gradi decimali (40.6161575° N, 14.9688263° E)
 *       NON serve conversione da formato NMEA!
 */
static gnss_error_t parse_gps_info(const char *response, gnss_position_t *position)
{
    if (!response || !position) {
        return GNSS_ERROR;
    }

    /* Reset struttura */
    memset(position, 0, sizeof(gnss_position_t));
    position->valid = false;

    /* Cerca inizio dati GNSS */
    const char *start = strstr(response, "+CGNSSINFO:");
    if (!start) {
        return GNSS_ERROR_NO_FIX;
    }

    start += strlen("+CGNSSINFO:");
    while (*start == ' ') start++;

    /* Se la risposta è vuota o contiene solo virgole, non c'è fix */
    if (*start == '\r' || *start == '\n' || strncmp(start, ",,,", 3) == 0) {
        return GNSS_ERROR_NO_FIX;
    }

    /* Parse tutti i campi come stringhe (15 campi) */
    char mode_str[8] = {0};
    char gps_svs_str[8] = {0};
    char glonass_svs_str[8] = {0};
    char lat_str[16] = {0};
    char lat_dir_str[4] = {0};
    char lon_str[16] = {0};
    char lon_dir_str[4] = {0};
    char date_str[16] = {0};
    char time_str[16] = {0};
    char alt_str[16] = {0};
    char speed_str[16] = {0};
    char course_str[16] = {0};
    char pdop_str[16] = {0};
    char hdop_str[16] = {0};
    char vdop_str[16] = {0};

    /* Parsing completo SENZA campo BEIDOU (15 campi) */
    int parsed = sscanf(start,
        "%7[^,],%7[^,],%7[^,],"          // mode, GPS-SVs, GLONASS-SVs
        "%15[^,],%3[^,],"                // lat, N/S
        "%15[^,],%3[^,],"                // lon, E/W
        "%15[^,],%15[^,],"               // date, UTC-time
        "%15[^,],%15[^,],%15[^,],"       // alt, speed, course
        "%15[^,],%15[^,],%15[^,\r\n]",   // PDOP, HDOP, VDOP
        mode_str,
        gps_svs_str, glonass_svs_str,
        lat_str, lat_dir_str,
        lon_str, lon_dir_str,
        date_str, time_str,
        alt_str, speed_str, course_str,
        pdop_str, hdop_str, vdop_str);

    /* Verifica che abbiamo almeno i campi essenziali */
    if (parsed < 7) {  // mode, GPS-SVs, GLONASS-SVs, lat, N/S, lon, E/W
        return GNSS_ERROR_NO_FIX;
    }

    /* ========== VALORIZZAZIONE CAMPI ESSENZIALI ========== */

    /* 1. FIX TYPE */
    int mode = atoi(mode_str);
    if (mode < 2 || mode > 3) {
        return GNSS_ERROR_NO_FIX;
    }
    position->fix_type = (mode == 2) ? GNSS_FIX_2D : GNSS_FIX_3D;

    /* 2. NUMERO SATELLITI */
    int gps_svs = atoi(gps_svs_str);
    int glonass_svs = atoi(glonass_svs_str);
    position->satellites = gps_svs + glonass_svs;

    /* 3. LATITUDINE (usa valore diretto, applica solo il segno) */
    if (strlen(lat_str) > 0 && strlen(lat_dir_str) > 0) {
        position->latitude = atof(lat_str);

        // Applica segno negativo per emisfero Sud
        //if (lat_dir_str[0] == 'S') {
        //    position->latitude = -position->latitude;
        //}
    } else {
        return GNSS_ERROR_NO_FIX;
    }

    /* 4. LONGITUDINE (usa valore diretto, applica solo il segno) */
    if (strlen(lon_str) > 0 && strlen(lon_dir_str) > 0) {
        position->longitude = atof(lon_str);

        // Applica segno negativo per emisfero Ovest
        //if (lon_dir_str[0] == 'W') {
        //    position->longitude = -position->longitude;
        //}
    } else {
        return GNSS_ERROR_NO_FIX;
    }

    /* ========== CAMPI OPZIONALI ========== */

    /* ALTITUDINE */
    if (strlen(alt_str) > 0) {
        position->altitude = atof(alt_str);
    }

    /* VELOCITÀ (converti da knots a km/h) */
    if (strlen(speed_str) > 0) {
        float speed_knots = atof(speed_str);
        position->speed_kmh = speed_knots * 1.852f;
    }

    /* DIREZIONE */
    if (strlen(course_str) > 0) {
        position->course = atof(course_str);
    }

    /* HDOP */
    if (strlen(hdop_str) > 0) {
        position->hdop = atof(hdop_str);
    }

    /* PDOP */
    if (strlen(pdop_str) > 0) {
        position->pdop = atof(pdop_str);
    }

    /* ========== FINALIZZAZIONE ========== */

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
    //if (Modem_GetState(modem) < MODEM_STATE_READY) {
    //    return GNSS_ERROR_NOT_READY;
    //}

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

    /* Accendi alimentazione antenna GPS (LNA) */
    GPS_LNA_POWER_ON();
    Orion_Delay_ms(10);  /* Breve delay per stabilizzazione alimentazione */


    char response[256];
    gnss_error_t err;


    /* Accendi GPS */
    err = send_gps_command(handle, AT_CMD_GPS_POWER_ON,
                          response, sizeof(response), 5000);
    if (err != GNSS_OK) {
        return err;
    }

    handle->status.powered = 1;


    send_gps_command(handle, "AT+CGNSSMODE=3", response, sizeof(response), 1000);

    send_gps_command(handle, "AT+CGNSSPORTSWITCH=0,1", response, sizeof(response), 1000);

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

    /* Spegni alimentazione antenna GPS (LNA) */
    GPS_LNA_POWER_OFF();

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
    double lat1_rad = pos1->latitude * DEG_TO_RAD2;
    double lat2_rad = pos2->latitude * DEG_TO_RAD2;
    double lon1_rad = pos1->longitude * DEG_TO_RAD2;
    double lon2_rad = pos2->longitude * DEG_TO_RAD2;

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
