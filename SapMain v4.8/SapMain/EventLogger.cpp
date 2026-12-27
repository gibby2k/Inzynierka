#include <nvs.h>
#include "EventLogger.h"
#include "Czas.h"
#include <time.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "SapNetwork.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SapNetworkManager netMgr;

// =====================================================================
//  KOLEJKA ZADAN CHMUROWYCH (D1) - wszystko poza glowna petla
//  POST /log   -> nowy wpis
//  DELETE /clear -> czyszczenie bazy (wczesniej blokowalo loop())
// =====================================================================
enum CloudJobType : uint8_t { JOB_POST_LOG = 0, JOB_CLEAR = 1 };

struct CloudJob {
    CloudJobType type;
    char payload[200];
};

QueueHandle_t cloudQueue = NULL;

static int cloudRequest(const char* method, const char* path, const char* body) {
    WiFiClientSecure secureClient;
    secureClient.setInsecure();          // brak weryfikacji CA (prototyp) - szyfrowanie dziala
    HTTPClient http;
    http.setTimeout(5000);

    String url = String(CLOUD_API_BASE) + path;
    if (!http.begin(secureClient, url)) return -1;

    http.addHeader("X-API-Key", CLOUD_API_KEY);
    int code;
    if (body != nullptr) {
        http.addHeader("Content-Type", "application/json");
        code = http.sendRequest(method, (uint8_t*)body, strlen(body));
    } else {
        code = http.sendRequest(method);
    }
    http.end();
    return code;
}

void cloudWorkerTask(void *pvParameters) {
    CloudJob job;
    for (;;) {
        if (xQueueReceive(cloudQueue, &job, portMAX_DELAY) == pdTRUE) {
            // Bez sieci NIE wyrzucamy wpisu - czekamy, az Wi-Fi wroci (kolejka miesci 20 wpisow)
            while (WiFi.status() != WL_CONNECTED) vTaskDelay(pdMS_TO_TICKS(2000));

            int code;
            if (job.type == JOB_CLEAR) {
                code = cloudRequest("DELETE", "/clear", nullptr);
                Serial.printf("Cloud D1: DELETE /clear -> %d\n", code);
            } else {
                code = cloudRequest("POST", "/log", job.payload);
                Serial.printf("Cloud D1: POST /log -> %d\n", code);
            }
        }
    }
}

void initCloudWorker() {
    if (cloudQueue == NULL) {
        cloudQueue = xQueueCreate(20, sizeof(CloudJob));
        // TLS potrzebuje wiekszego stosu niz zwykly HTTP (3072 -> 8192)
        xTaskCreatePinnedToCore(cloudWorkerTask, "CloudTask", 8192, NULL, tskIDLE_PRIORITY + 1, NULL, 0);
    }
}

EventLogger::EventLogger() {
    totalEvents = 0;
    headIndex = 0;
    eventCount = 0;
}

void EventLogger::begin() {
    // Otwieramy przestrzeń w pamięci Flash
    preferences.begin("sap_logs", false);
    
    totalEvents = preferences.getUInt("total", 0);
    headIndex = preferences.getUChar("head", 0);
    eventCount = preferences.getUChar("count", 0);

    // Wersje formatu wpisu: 1 = krotkie pola (do 19.11), 2 = opisy 13 zn. (20.11 rano), 3 = miejsce 16 zn.
    const uint8_t LOG_FORMAT = 3;
    uint8_t fmt = preferences.getUChar("fmt", 1);
    if (fmt == 1) {
        // Format 1 nie do odczytania - czyscimy wpisy lokalne (kopia zostaje w chmurze D1)
        headIndex = 0; eventCount = 0;
        preferences.putUChar("head", 0); preferences.putUChar("count", 0);
        Serial.println("EventLogger: Nowy format pamieci zdarzen - wpisy lokalne wyczyszczone.");
    }

    // ODCZYT: Ładujemy każde zdarzenie z osobnej "szufladki"
    uint8_t cap = preferences.getUChar("cap", 20);
    bool zmianaPoj = (cap != MAX_EVENTS && eventCount > 0);
    for (int i = 0; i < eventCount && i < MAX_EVENTS && !zmianaPoj; i++) {
        String key = "ev" + String(i);
        if (fmt == 2) {
            // Migracja 2 -> 3 bez utraty wpisow: przepisanie pol i nowy zapis miejsca "S:X | L:n"
            struct { uint32_t id; char state[16]; char zone[16]; char timestamp[18]; } stary;
            memset(&stary, 0, sizeof(stary));
            preferences.getBytes(key.c_str(), &stary, sizeof(stary));
            memset(&events[i], 0, sizeof(LogEvent));
            events[i].id = stary.id;
            String st = String(stary.state), zo = String(stary.zone);
            if (st == "LOGOWAN.") st = "LOGOWANIE";
            if (st == "START WERYF.") zo = "";
            int p = zo.lastIndexOf(" L");
            if (zo.startsWith("S:") && p > 2) zo = zo.substring(0, p) + " | L:" + zo.substring(p + 2);
            strncpy(events[i].state, st.c_str(), sizeof(events[i].state) - 1);
            strncpy(events[i].zone, zo.substring(0, ZONE_MAX).c_str(), sizeof(events[i].zone) - 1);
            strncpy(events[i].timestamp, stary.timestamp, sizeof(events[i].timestamp) - 1);
            preferences.putBytes(key.c_str(), &events[i], sizeof(LogEvent));
        } else {
            preferences.getBytes(key.c_str(), &events[i], sizeof(LogEvent));
        }
    }
    if (fmt != LOG_FORMAT) preferences.putUChar("fmt", LOG_FORMAT);

    // v4.5/4.6: zmiana pojemnosci bufora (np. 20 -> 99 -> 50). Wpisy czytane wprost z NVS w kolejnosci
    // od najnowszego (ev[head], ev[head-1], ...), zostaje najnowszych min(count, MAX_EVENTS), zapisanych
    // liniowo: najstarszy ev0, najnowszy ev[n-1]. Klucze powyzej nowej pojemnosci sa usuwane (zwalnia NVS).
    if (zmianaPoj) {
        int n = eventCount < MAX_EVENTS ? eventCount : MAX_EVENTS;
        for (int r = 0; r < n; r++) {
            String key = "ev" + String((headIndex - r + cap) % cap);
            memset(&events[n - 1 - r], 0, sizeof(LogEvent));
            preferences.getBytes(key.c_str(), &events[n - 1 - r], sizeof(LogEvent));
        }
        for (int i = 0; i < n; i++) {
            String key = "ev" + String(i);
            preferences.putBytes(key.c_str(), &events[i], sizeof(LogEvent));
        }
        for (int i = n; i < cap; i++) {
            String key = "ev" + String(i);
            if (preferences.isKey(key.c_str())) preferences.remove(key.c_str());
        }
        headIndex = n - 1; eventCount = n;
        preferences.putUChar("head", headIndex); preferences.putUChar("count", eventCount);
        Serial.printf("EventLogger: bufor %u -> %u wpisow, zachowano %d najnowszych.\n", cap, MAX_EVENTS, n);
    }
    if (cap != MAX_EVENTS) preferences.putUChar("cap", MAX_EVENTS);

    Serial.printf("EventLogger: Zaladowano pamiec zdarzen (%u/%u).\n", eventCount, MAX_EVENTS);
    nvs_stats_t st;
    if (nvs_get_stats(NULL, &st) == ESP_OK)
        Serial.printf("NVS: zajete %u z %u pozycji, wolne %u (wpis zdarzenia = 3 pozycje).\n",
                      (unsigned)st.used_entries, (unsigned)st.total_entries, (unsigned)st.free_entries);
}

String EventLogger::getCurrentDateTime() {
    struct tm timeinfo;
    char timeString[18]; // <--- Powiększony bufor
    
    // Pobieramy czas (z NTP lub fallbacku - max 10ms czekania)
    if (czasLokalny(&timeinfo)) {
        // ZEGAR NTP: format %d (dzień), %m (miesiąc), %y (rok 2-cyfrowy), %H (godz), %M (min)
        strftime(timeString, sizeof(timeString), "%d-%m-%y | %H:%M", &timeinfo);
    } else {
        // Brak ustawionego czasu (bez NTP i bez recznego ustawienia) - 10.12: zegar 7-seg usuniety
        snprintf(timeString, sizeof(timeString), "??-??-?? | --:--");
    }
    return String(timeString);
}

void EventLogger::addEvent(String state, String zone) {
    totalEvents++; 
    
    if (eventCount > 0) {
        headIndex = (headIndex + 1) % MAX_EVENTS;
    }
    
    if (eventCount < MAX_EVENTS) {
        eventCount++;
    }

    String shortState = state.substring(0, STATE_MAX);
    String shortZone = zone.substring(0, ZONE_MAX);
    String timeStr = getCurrentDateTime();

    events[headIndex].id = totalEvents;
    strncpy(events[headIndex].state, shortState.c_str(), sizeof(events[headIndex].state) - 1);
    events[headIndex].state[sizeof(events[headIndex].state) - 1] = '\0'; // Zabezpieczenie końca stringa
    
    strncpy(events[headIndex].zone, shortZone.c_str(), sizeof(events[headIndex].zone) - 1);
    events[headIndex].zone[sizeof(events[headIndex].zone) - 1] = '\0';
    
    strncpy(events[headIndex].timestamp, timeStr.c_str(), sizeof(events[headIndex].timestamp) - 1);
    events[headIndex].timestamp[sizeof(events[headIndex].timestamp) - 1] = '\0';

    saveToMemory();
    
    netMgr.publishLog(totalEvents, shortState, shortZone, timeStr);
    // --- ZLECENIE WYSYŁKI DO CHMURY D1 W TLE ---
    initCloudWorker();
    CloudJob job;
    job.type = JOB_POST_LOG;
    LogEvent newest;
    getEvent(0, newest); // Pobieramy najnowsze zdarzenie z bufora wraz z jego ID
    
    snprintf(job.payload, sizeof(job.payload), "{\"id\":%u,\"st\":\"%s\",\"zo\":\"%s\",\"ts\":\"%s\"}", 
             (unsigned int)newest.id, newest.state, newest.zone, newest.timestamp);
    xQueueSend(cloudQueue, &job, 0);
}

void EventLogger::saveToMemory() {
    // Zapisujemy tylko nagłówki
    preferences.putUInt("total", totalEvents);
    preferences.putUChar("head", headIndex);
    preferences.putUChar("count", eventCount);
    
    // ZAPIS: Zapisujemy TYLKO to jedno najnowsze zdarzenie pod jego własnym kluczem
    String key = "ev" + String(headIndex);
    if (preferences.putBytes(key.c_str(), &events[headIndex], sizeof(LogEvent)) == 0)
        Serial.println("EventLogger: BLAD zapisu " + key + " (brak miejsca w NVS?)");
    else
        Serial.println("EventLogger: Zapisano do NVM -> " + key);
}

bool EventLogger::getEvent(uint8_t relativeIndex, LogEvent &outEvent) {
    if (relativeIndex >= eventCount) return false;
    
    // Obliczamy rzeczywisty indeks w tablicy (cofamy się od najnowszego)
    // Magia bufora kołowego
    int actualIndex = (headIndex - relativeIndex + MAX_EVENTS) % MAX_EVENTS;
    outEvent = events[actualIndex];
    return true;
}

uint8_t EventLogger::getCount() {
    return eventCount;
}

void EventLogger::clearLogs() {
    preferences.clear(); // Formatowanie partycji sap_logs
    preferences.putUChar("fmt", 3);
    totalEvents = 0;
    headIndex = 0;
    eventCount = 0;
    saveToMemory(); // Zapisanie "czystych" (wyzerowanych) liczników
    Serial.println("EventLogger: Pamiec zostala trwale wykasowana.");
    // --- CZYSZCZENIE BAZY D1 + SLAD AUDYTOWY (w tle, nie blokuje loop) ---
    initCloudWorker();

    CloudJob clearJob;
    clearJob.type = JOB_CLEAR;
    clearJob.payload[0] = '\0';
    xQueueSend(cloudQueue, &clearJob, 0);

    struct tm timeinfo;
    char resetTimeStr[25];
    if (czasLokalny(&timeinfo)) {
        strftime(resetTimeStr, sizeof(resetTimeStr), "%d-%m-%y | %H:%M", &timeinfo);
    } else {
        strcpy(resetTimeStr, "BRAK CZASU");
    }

    // Kolejka FIFO: ten wpis trafi do D1 dopiero PO wykonaniu DELETE
    CloudJob auditJob;
    auditJob.type = JOB_POST_LOG;
    snprintf(auditJob.payload, sizeof(auditJob.payload),
             "{\"id\":0,\"st\":\"PAMIEC\",\"zo\":\"RESET LOKAL.\",\"ts\":\"%s\"}", resetTimeStr);
    xQueueSend(cloudQueue, &auditJob, 0);
}