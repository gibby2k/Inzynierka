#ifndef SECRETS_H
#define SECRETS_H

// =====================================================================
//  PLIK LOKALNY - NIE COMMITOWAC DO GITA (jest w .gitignore)
//  Wzor dla innych: Secrets.example.h
// =====================================================================

// --- Wi-Fi ---
#define WIFI_SSID     "WPISZ_SSID"
#define WIFI_PASSWORD "WPISZ_HASLO_WIFI"

// --- Prywatny broker MQTT (EMQX Serverless, TLS) ---
#define MQTT_SERVER   "WPISZ_ADRES.ala.eu-central-1.emqxsl.com" // "Address" z Overview w EMQX
#define MQTT_PORT     8883                                // MQTT po TLS
#define MQTT_USER     "sap-esp32"                         // poswiadczenie centrali
#define MQTT_PASSWORD "WPISZ_HASLO_SAP_ESP32"

// Tematy: sap/out/... = centrala -> swiat, sap/in/... = swiat -> centrala
#define MQTT_TOPIC_TELEMETRY "sap/out/telemetry"
#define MQTT_TOPIC_ALARMS    "sap/out/alarms"
#define MQTT_TOPIC_LOGS      "sap/out/logs"
#define MQTT_TOPIC_STATUS    "sap/out/status"     // ONLINE/OFFLINE (LWT)
#define MQTT_TOPIC_CONTROL   "sap/in/control"     // komendy KEY:x (tylko z przekaznika WWW)

// --- API Cloudflare Worker (D1) ---
#define CLOUD_API_BASE "https://sap-api.lamot40.workers.dev"
#define CLOUD_API_KEY  "WPISZ_KLUCZ_API_KEY"

// --- Kody dostepu do centrali (same cyfry, 1-4 znaki, rozne od siebie) ---
#define PIN_P1 "WPISZ_PIN_P1"
#define PIN_P2 "WPISZ_PIN_P2"
#define PIN_P3 "WPISZ_PIN_P3"

// --- 10.12: haslo do wgrywania programu przez Wi-Fi (OTA, Arduino IDE -> port sieciowy) ---
#define OTA_HASLO "WPISZ_HASLO_OTA"

#endif
