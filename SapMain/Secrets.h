#ifndef SECRETS_H
// =====================================================================
//  PLIK LOKALNY - NIE COMMITOWAC DO GITA (jest w .gitignore)
//  Wzor dla innych: Secrets.example.h
// =====================================================================

// --- Wi-Fi ---
//#define WIFI_SSID "Orange_IoT_2710"
//#define WIFI_PASSWORD "pWFd3M39LGqKKaeTh4"
#define OTA_HASLO "pajonk"

#define WIFI_SSID "Orange_Swiatlowod_2710"
#define WIFI_PASSWORD "yUTFjgs4PqpHxx5KhG"

// --- Hot_Spot ---
//#define WIFI_SSID "iPhone (Igor)"
//#define WIFI_PASSWORD "dzepsiu123"

// --- Prywatny broker MQTT (EMQX Serverless, TLS) ---
#define MQTT_SERVER   "u0a009b2.ala.eu-central-1.emqxsl.com" // "Address" z Overview w EMQX
#define MQTT_PORT     8883                                // MQTT po TLS
#define MQTT_USER     "sap-esp32"                         // poswiadczenie centrali
#define MQTT_PASSWORD "e197c11c-2873-45c0-a942-ca60d0b0b1f8"

// Tematy: sap/out/... = centrala -> swiat, sap/in/... = swiat -> centrala
#define MQTT_TOPIC_TELEMETRY "sap/out/telemetry"
#define MQTT_TOPIC_ALARMS    "sap/out/alarms"
#define MQTT_TOPIC_LOGS      "sap/out/logs"
#define MQTT_TOPIC_STATUS    "sap/out/status"     // ONLINE/OFFLINE (LWT)
#define MQTT_TOPIC_CONTROL   "sap/in/control"     // komendy KEY:x (tylko z przekaznika WWW)

// --- API Cloudflare Worker (D1) ---
#define CLOUD_API_BASE "https://sap-api.lamot40.workers.dev"
#define CLOUD_API_KEY  "75fc36b1b5e241dbb4dace1ebd75c003"

// --- Kody dostepu do centrali (same cyfry, 1-4 znaki, rozne od siebie) ---
#define PIN_P1 "111"
#define PIN_P2 "222"
#define PIN_P3 "333"

#endif
