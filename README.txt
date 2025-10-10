Funzionalità principali
Acquisizione sensori: temperatura (STTS22HTR) e inclinazione (IIS2DH) via I2C1 con soglie, timestamp e validazione dati.
Comunicazione cellulare: gestione modem (A76xx) su UART5; apertura PDP/SSL e invio dati verso cloud (costruzione richiesta HTTP/HTTPS).
GNSS: controllo A7663E tramite AT (power-on, NMEA, porte, baud) e parsing NMEA su USART2; log periodico e trigger trasmissione su movimento.
Camera (ESP32-CAM su LPUART1): comandi snap/show, gestione strobe IR via GPIO, buffer immagine e richiesta invio foto.
CLI/Debug: menù iniziale e console su USART1 (VCP).
Power management: wrapper per ingresso in STOP (scelta modalità), RTC wakeup, contatori, policy per stato operativo.

Task FreeRTOS
CLI_Task (prio High): menù di setup/installation/operational con timeout; setta lo stato di sistema.
Sensor_Task (prio Normal): attende eventi (EXTI/RTC 5 min), legge STTS22HTR+IIS2DH, salva dati con mutex, verifica soglie e rilascia semafori modem e camera su allarme.
Modem_Task (prio AboveNormal): attende modem_request_sem, accende modem, invia payload (e foto se presente), aggiorna contatori e spegne modem.
GNSS_Task (prio Normal): avvia posizionamento in modalità operativa, aggiorna posizione, log ogni 5 min, richiede trasmissione se speed_kmh > 5.
Camera_Task (prio Normal): attende camera_request_sem o timeout orario, scatta foto (gestendo strobe), salva buffer immagine e richiede invio via modem; autoripristino su errori.
PowerMgr_Task (prio Low): in modalità operativa valuta e richiama ingresso in STOP; altrimenti mantiene il sistema attivo.
StartDefaultTask (prio Normal): idle/minimo servizio.

Driver / Librerie implementate
Modem (orion_modem.c/.h): AT sequencer, setup PDP, (opzioni SSL), apertura socket/HTTP(S), gestione RSSI, sleep del modem.
GNSS (orion_gnss.c/.h, gnss_nmea.c/.h): sequenza A76xx (CGNSSPWR/READY, NMEA set, port switch, baud), parser NMEA e struttura posizione.
Camera (orion_camera.c/.h): protocollo testuale (snap/show, strobe on/off), RX immagine con size prefix, buffer e stato modulo.
Sensori (orion_sensors.c/.h, STTS22HTR.c/.h, iis2dh.c/.h): init/config, letture, soglie e clear alert.
Power (orion_power.c/.h): scelta modalità (Sleep/Stop/Standby), gestione wakeup/telemetria low-power.