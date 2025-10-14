/**
 * @file    app_config.h
 * @brief   Configurazioni globali per sistema ORIONE GPS Tracker
 * @version 1.0
 * @date    2024
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ==================================================================== */
/*                         INFORMAZIONI SISTEMA                        */
/* ==================================================================== */

#define FIRMWARE_VERSION        "1.3.0"
#define DEVICE_MODEL           "ORIONEGP-V02"

/* ==================================================================== */
/*                        CONFIGURAZIONI SERVER                        */
/* ==================================================================== */

#define SERVER_URL             "www.beesmart.cloud"
#define SERVER_PORT            443
#define ENDPOINT_DATA          "/oe/orione/write.php"
#define ENDPOINT_IMAGE         "/oe/orione/image.php"

/* ==================================================================== */
/*                      CONFIGURAZIONI MODEM/SIM                       */
/* ==================================================================== */

#define SIM_PIN                "1881"
#define APN_DEFAULT            "iot.windtre"
#define APN_USER               ""
#define APN_PASS               ""

/* ==================================================================== */
/*                    CONFIGURAZIONI PERIFERICHE                       */
/* ==================================================================== */

/* UART Assignments */
#define DEBUG_UART             huart1      // USART1 per debug/CLI
#define GNSS_UART             huart2      // USART2 per GNSS (se separato)
#define MODEM_UART            huart5      // UART5 per modem A7663E
#define CAMERA_UART           hlpuart1    // LPUART1 per ESP32 camera

/* I2C Bus */
#define SENSORS_I2C           hi2c1       // I2C1 per sensori

/* ==================================================================== */
/*                      CONFIGURAZIONI SENSORI                         */
/* ==================================================================== */

/* Accelerometro IIS2DH */
#define IIS2DH_I2C_ADDR       (0x18 << 1)  // SA0 = GND
#define ACCEL_ODR_HZ          100           // Output data rate
#define ACCEL_FULL_SCALE_G    2             // ±2g range

/* Sensore Temperatura STTS22H */
#define STTS22H_I2C_ADDR      (0x3F << 1)  // Default address
#define TEMP_ODR_HZ           1             // 1 Hz

/* Soglie Allarmi */
#define TILT_THRESHOLD_HIGH   20.0f         // Gradi per allarme ON
#define TILT_THRESHOLD_LOW    5.0f          // Gradi per allarme OFF (isteresi)
#define TEMP_THRESHOLD_HIGH   50.0f         // °C per allarme ON
#define TEMP_THRESHOLD_LOW    45.0f         // °C per allarme OFF (isteresi)
#define VIBRATION_THRESHOLD   0.05f         // g per rilevamento vibrazioni

/* ==================================================================== */
/*                          CONFIGURAZIONI GPS                         */
/* ==================================================================== */

#define GPS_UPDATE_RATE_MIN   5             // Minuti tra letture in VIAGGIO
#define GPS_BUFFER_SIZE       12            // Posizioni buffer modalità VIAGGIO
#define GPS_NO_MOVE_TIME_MIN  20            // Minuti senza movimento
#define GPS_MIN_SATELLITES    4             // Satelliti minimi per fix valido
#define GPS_MIN_HDOP         5.0f           // HDOP massimo accettabile
#define GPS_MAX_HDOP         5.0f           // HDOP massimo accettabile

/* ==================================================================== */
/*                     CONFIGURAZIONI MODALITA'                        */
/* ==================================================================== */

/* Timer Modalità (in minuti) */
#define MODE_ORARIO_HOURS     24            // Ore per invio ORARIO
#define MODE_VIBR_TIMEOUT_MIN 90            // Minuti timeout VIBRAZIONI
#define MODE_VIBR_TIMEOUT_H   48            // Ore timeout VIBRAZIONI
#define MODE_AUTO_WINDOW_H    8             // Ore finestra per 3 invii
#define MODE_AUTO_MAX_SENDS   3             // Max invii in 8 ore

/* Orario di default per modalità ORARIO */
#define DEFAULT_SEND_HOUR     13            // Ora invio (0-23)
#define DEFAULT_SEND_MINUTE   0             // Minuto invio (0-59)

/* ==================================================================== */
/*                      CONFIGURAZIONI FREERTOS                        */
/* ==================================================================== */

/* Task Stack Sizes (words, not bytes) */
#define TASK_MAIN_STACK       512
#define TASK_MENU_STACK       384
#define TASK_MODES_STACK      384
#define TASK_SENSORS_STACK    256
#define TASK_COMM_STACK       512

/* Task Priorities (0=lowest, configMAX_PRIORITIES-1=highest) */
#define TASK_PRIO_MAIN        tskIDLE_PRIORITY + 2
#define TASK_PRIO_MENU        tskIDLE_PRIORITY + 1
#define TASK_PRIO_MODES       tskIDLE_PRIORITY + 3
#define TASK_PRIO_SENSORS     tskIDLE_PRIORITY + 4
#define TASK_PRIO_COMM        tskIDLE_PRIORITY + 2

/* Queue Sizes */
#define EVENT_QUEUE_SIZE      10
#define DATA_QUEUE_SIZE       5

/* ==================================================================== */
/*                        CONFIGURAZIONI BUFFER                        */
/* ==================================================================== */

#define CLI_BUFFER_SIZE       256
#define MODEM_BUFFER_SIZE     1028
#define GNSS_BUFFER_SIZE      512
#define JPEG_BUFFER_SIZE      12535        // 32KB per immagini
/* Dimensioni buffer */
#define JSON_BUFFER_SIZE        512
#define GPS_JSON_BUFFER_SIZE    1024
#define URL_BUFFER_SIZE         256

#define COMM_HTTP_RESPONSE_SIZE 256
#define COMM_HOST_MAX_LEN 256
#define COMM_URL_MAX_LEN 256

/* ==================================================================== */
/*                          CONFIGURAZIONI GPIO                        */
/* ==================================================================== */

/* LED Debug */
#define LED_RED_PORT          GPIOH
#define LED_RED_PIN           GPIO_PIN_0

/* Power Control */
#define VMEMS_EN_PORT         GPIOA        // Alimentazione sensori MEMS
#define VMEMS_EN_PIN          GPIO_PIN_4

/* Camera Control */
#define CAM_PON_PORT          GPIOB        // Power On camera
#define CAM_PON_PIN           GPIO_PIN_13
#define IR_STROBE_PORT        GPIOB        // Strobe IR
#define IR_STROBE_PIN         GPIO_PIN_12

/* Accelerometer Interrupts */
#define INT_1_XL_PORT         GPIOA
#define INT_1_XL_PIN          GPIO_PIN_0
#define INT_2_XL_PORT         GPIOB
#define INT_2_XL_PIN          GPIO_PIN_14

/* ==================================================================== */
/*                            TIMING (ms)                              */
/* ==================================================================== */

#define POWER_ON_DELAY_MS     100
#define MODEM_BOOT_TIME_MS    3000
#define CAMERA_BOOT_TIME_MS   2000
#define GPS_FIX_TIMEOUT_MS    30000
#define MENU_TIMEOUT_MS       10000
#define CMD_TIMEOUT_MS        5000

/* ==================================================================== */
/*                         DEBUG E DIAGNOSTICA                         */
/* ==================================================================== */

#define DEBUG_ENABLED         1
#define VERBOSE_MODE          0
#define LOG_TO_FLASH          0

/* ==================================================================== */
/*                            MACRO UTILITY                            */
/* ==================================================================== */

#define MIN(a,b)              ((a) < (b) ? (a) : (b))
#define MAX(a,b)              ((a) > (b) ? (a) : (b))
#define ABS(x)                ((x) < 0 ? -(x) : (x))
#define ARRAY_SIZE(x)         (sizeof(x) / sizeof((x)[0]))

/* Conversioni tempo */
#define MINUTES_TO_MS(m)      ((m) * 60UL * 1000UL)
#define HOURS_TO_MS(h)        ((h) * 60UL * 60UL * 1000UL)
#define SECONDS_TO_MS(s)      ((s) * 1000UL)



/* ==================================================================== */

/*                        MACRO DEBUG LOGGING                          */

/* ==================================================================== */



/* Prototipo funzione di debug (definita in main.c) */

void Debug_Printf(const char *format, ...);



/* Macro DEBUG generiche */
#if DEBUG_ENABLED

    #define DEBUG_PRINT(...)  Debug_Printf(__VA_ARGS__)
    #define DEBUG_Error(...)  do { Debug_Printf("[ERROR] "); Debug_Printf(__VA_ARGS__); Debug_Printf("\r\n"); } while(0)
    #define DEBUG_Warning(...) do { Debug_Printf("[WARN] "); Debug_Printf(__VA_ARGS__); Debug_Printf("\r\n"); } while(0)
    #define DEBUG_Info(...)   do { Debug_Printf("[INFO] "); Debug_Printf(__VA_ARGS__); Debug_Printf("\r\n"); } while(0)
    #define DEBUG_Debug(...)  do { Debug_Printf("[DEBUG] "); Debug_Printf(__VA_ARGS__); Debug_Printf("\r\n"); } while(0)

#else

    #define DEBUG_PRINT(...)

    #define DEBUG_Error(...)

    #define DEBUG_Warning(...)

    #define DEBUG_Info(...)

    #define DEBUG_Debug(...)

#endif

#endif /* APP_CONFIG_H */
