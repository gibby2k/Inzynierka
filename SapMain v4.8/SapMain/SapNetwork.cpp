#include "SapNetwork.h"
#include "LedManager.h"
#include "Diagnostyka.h"
#include "Testy.h"
#include "Czas.h"
#include "Config.h"
#include "LiniaConfig.h"
#include "MqttRootCA.h"
#include <time.h>
#include "SystemController.h"
#include "AccessManager.h"
#include "EventLogger.h"
#include "SensorManager.h"
#include "VentManager.h"
#include <ArduinoOTA.h>      // 10.12: aktualizacja przez Wi-Fi (Arduino IDE -> port sieciowy)
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern EventLogger logger;
extern SystemController sysCtrl;
extern AccessManager accessMgr;
extern SystemState currentState;
extern bool ntpEnabled;

// --- GLOBALNY HACK DLA CALLBACKU ---
SapNetworkManager* globalNetMgrPtr = nullptr;
void globalCallback(char* topic, byte* payload, unsigned int length) {
  if (globalNetMgrPtr != nullptr) {
    globalNetMgrPtr->handleMessage(topic, payload, length);
  }
}
// -----------------------------------

// =====================================================================
//  NADZOR WI-FI
//  Centrala dziala lokalnie takze bez sieci (detekcja, alarm, DSO).
//  Siec jest odzyskiwana w tle; restart tylko w ostatecznosci i tylko
//  w CZUWANIU - nigdy w trakcie alarmu, menu czy testu.
// =====================================================================
static const unsigned long WIFI_RETRY_MS         = 15000;   // ponowna proba co 15 s
static const unsigned long WIFI_LOG_AFTER_MS     = 60000;   // wpis "BRAK SIECI" po 1 min
static const unsigned long WIFI_RESTART_AFTER_MS = 600000;  // restart po 10 min bez sieci...
static const uint32_t      MAX_AUTO_RESTARTS     = 3;       // ...najwyzej 3 razy z rzedu
static const unsigned long NET_TASK_STUCK_MS     = 120000;  // zadanie sieciowe bez oznak zycia 2 min

// Licznik restartow przezywa programowy restart (pamiec RTC), zeruje sie po wylaczeniu zasilania
RTC_NOINIT_ATTR static uint32_t wifiRestartMagic;
RTC_NOINIT_ATTR static uint32_t wifiRestartCount;
static const uint32_t RESTART_MAGIC = 0x5A9F1C2B;

static uint32_t getRestartCount() {
  if (wifiRestartMagic != RESTART_MAGIC) { wifiRestartMagic = RESTART_MAGIC; wifiRestartCount = 0; }
  return wifiRestartCount;
}

SapNetworkManager::SapNetworkManager() : client(espClient) {
  telemetryBuf[0] = '\0';
  lastAlarmBuf[0] = '\0';
  lastDsoBuf[0] = '\0';
  globalNetMgrPtr = this;
}

void SapNetworkManager::ensureQueues() {
  if (!keyQueue) keyQueue = xQueueCreate(16, sizeof(char));
  if (!outQueue) outQueue = xQueueCreate(16, sizeof(OutMsg));
  if (!dsoQueue) dsoQueue = xQueueCreate(4, sizeof(DsoZlecenie));
  if (!lock) lock = xSemaphoreCreateMutex();
}

void SapNetworkManager::begin() {
  ensureQueues();

  Serial.print("Laczenie z WiFi: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);         // nie zapisuj ustawien Wi-Fi w pamieci flash przy kazdej probie
  WiFi.setAutoReconnect(true);    // sterownik sam wraca po krotkich zanikach
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi OK!");
    Serial.print("IP: "); Serial.println(WiFi.localIP());
    // NTP po polaczeniu Wi-Fi uruchamia setup() / wifiWatchdog, tylko gdy wlaczone w menu ZEGAR
    wifiWasConnected = true;
  } else {
    Serial.println("\nWiFi ERROR (Offline Mode) - kolejne proby w tle co 15 s");
    wifiOfflineSince = millis();
    wifiLastRetry = millis();
  }

  // --- TLS: weryfikacja certyfikatu brokera (MqttRootCA.h) ---
  espClient.setCACert(MQTT_ROOT_CA);
  espClient.setHandshakeTimeout(5);   // [s]

  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(globalCallback);
  client.setBufferSize(2304);   // v4.1.4: wizualizacja (do ok. 2 KB: L1-L2 + WE1-WE8)
  client.setSocketTimeout(5);         // [s]

  netHeartbeat = millis();
  // Zadanie sieciowe na rdzeniu 0 (tam dziala tez stos Wi-Fi); petla glowna zostaje na rdzeniu 1
  xTaskCreatePinnedToCore(taskEntry, "NetTask", 10240, this, 2, NULL, 0);
}

void SapNetworkManager::taskEntry(void* arg) {
  static_cast<SapNetworkManager*>(arg)->netTaskLoop();
}

// ---------------------------------------------------------------------
//  ZADANIE SIECIOWE - jedyne miejsce, ktore dotyka polaczenia MQTT
// ---------------------------------------------------------------------
// ---------------------------------------------------------------------
//  10.12: OTA - wgrywanie programu przez Wi-Fi (bez wyjmowania ESP32 z shieldu)
//  Arduino IDE: Narzedzia -> Port -> "sap-centrala at 192.168.x.x" -> Wgraj (pyta o haslo OTA_HASLO).
//  Haslo w Secrets.h:  #define OTA_HASLO "..."   Bez tej linii OTA jest wylaczone.
// ---------------------------------------------------------------------
static void obslugaOta() {
#ifdef OTA_HASLO
  static bool uruchomione = false;
  if (!uruchomione) {
    ArduinoOTA.setHostname(OTA_NAZWA);
    ArduinoOTA.setPassword(OTA_HASLO);
    ArduinoOTA.onStart([]() { Serial.println("OTA: START aktualizacji - nie wylaczaj zasilania!"); });
    ArduinoOTA.onEnd([]()   { Serial.println("OTA: aktualizacja zakonczona - restart"); });
    ArduinoOTA.onProgress([](unsigned int z, unsigned int c) {
      static int ost = -1; int p = c ? (int)(z * 100ULL / c) : 0;
      if (p / 10 != ost) { ost = p / 10; Serial.printf("OTA: %d%%\n", p); }
    });
    ArduinoOTA.onError([](ota_error_t e) { Serial.printf("OTA: BLAD %u (np. zle haslo albo przerwane polaczenie)\n", (unsigned)e); });
    ArduinoOTA.begin();
    uruchomione = true;
    Serial.printf("OTA: gotowe - w Arduino IDE port sieciowy \"%s\" (%s)\n", OTA_NAZWA, WiFi.localIP().toString().c_str());
  }
  ArduinoOTA.handle();
#else
  static bool zgloszone = false;
  if (!zgloszone) { zgloszone = true; Serial.println("OTA: wylaczone - dopisz w Secrets.h: #define OTA_HASLO \"...\""); }
#endif
}

void SapNetworkManager::netTaskLoop() {
  for (;;) {
    netHeartbeat = millis();
    wifiWatchdog();

    if (WiFi.status() == WL_CONNECTED) {
      obslugaOta();                      // 10.12: OTA dziala tez, gdy MQTT nie ma polaczenia
      if (!client.connected()) {
        mqttUp = false;
        reconnect();
      }
      if (client.connected()) {
        client.loop();

        // 08.12: "ONLINE" ponawiane co 60 s - naprawia ewentualny zalegly "OFFLINE" (retained)
        static unsigned long ostOnline = 0;
        if (millis() - ostOnline >= 60000) { ostOnline = millis(); client.publish(MQTT_TOPIC_STATUS, "ONLINE", true); }

        // Alarmy i logi - w kolejnosci, maks. 5 na obieg
        OutMsg m;
        for (int i = 0; i < 5 && xQueueReceive(outQueue, &m, 0) == pdTRUE; i++) {
          client.publish(m.topic, m.payload, m.retained);
        }
        // 08.12: konsola zdalna - pelne linie z bufora SapLog co 0,3 s (do ok. 3 KB/s)
        static unsigned long ostKonsola = 0;
        if (millis() - ostKonsola >= 300) {
          ostKonsola = millis();
          char kb[900];
          for (int i = 0; i < 3; i++) {
            size_t n = SapLog.pobierz(kb, sizeof(kb));
            if (!n) break;
            client.publish(MQTT_TOPIC_KONSOLA, (const uint8_t*)kb, (unsigned int)n, false);
          }
        }
        // v4.0: wizualizacja (retained) - tylko przy zmianie
        if (wizDirty) {
          char wb[sizeof(wizBuf)];
          xSemaphoreTake(lock, portMAX_DELAY);
          strcpy(wb, wizBuf); wizDirty = false;
          xSemaphoreGive(lock);
          client.publish(MQTT_TOPIC_WIZ, wb, true);
        }
        // Telemetria - tylko najnowsza (starsze sa nieaktualne)
        if (telemetryDirty) {
          char buf[sizeof(telemetryBuf)];
          xSemaphoreTake(lock, portMAX_DELAY);
          strcpy(buf, telemetryBuf);
          telemetryDirty = false;
          xSemaphoreGive(lock);
          client.publish(MQTT_TOPIC_TELEMETRY, buf, true);   // v4.1: RETAINED - nowo otwarty panel od razu ma ekran
        }
      }
      mqttUp = client.connected();
    } else {
      mqttUp = false;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void SapNetworkManager::reconnect() {
  static unsigned long lastAttempt = 0;
  if (lastAttempt != 0 && millis() - lastAttempt < 5000) return;
  lastAttempt = millis();
  Serial.print("Laczenie z MQTT...");

  // 08.12: STALY identyfikator (z adresu MAC). Przy losowym po szybkim ponownym polaczeniu broker
  // jeszcze trzymal stara sesje i po jej wygasnieciu publikowal jej LWT "OFFLINE" (retained) -
  // panel DSO widzial centrale jako OFFLINE, choc dzialala. Ten sam identyfikator = broker od razu
  // zamyka stara sesje PRZED nowym "ONLINE".
  uint64_t mac = ESP.getEfuseMac();
  char clientId[32];
  snprintf(clientId, sizeof(clientId), "ESP32-SAP-%04X%08X", (uint16_t)(mac >> 32), (uint32_t)mac);

  // LWT: jesli centrala zniknie bez pozegnania, broker sam opublikuje "OFFLINE" (retained)
  if (client.connect(clientId, MQTT_USER, MQTT_PASSWORD,
                     MQTT_TOPIC_STATUS, 1, true, "OFFLINE")) {
    Serial.println("Polaczono!");
    client.subscribe(MQTT_TOPIC_CONTROL, 1);
    client.subscribe(MQTT_TOPIC_DSO_IN, 1);
    client.publish(MQTT_TOPIC_STATUS, "ONLINE", true);

    // Po (ponownym) polaczeniu nadpisujemy retained stan alarmu AKTUALNYM stanem
    char buf[sizeof(lastAlarmBuf)];
    xSemaphoreTake(lock, portMAX_DELAY);
    strcpy(buf, lastAlarmBuf);
    char dsoBuf[sizeof(lastDsoBuf)];
    strcpy(dsoBuf, lastDsoBuf);
    if (telemetryBuf[0]) telemetryDirty = true;
    if (wizBuf[0]) wizDirty = true;       // v4.0: wizualizacja ponownie po polaczeniu
    xSemaphoreGive(lock);
    if (buf[0]) client.publish(MQTT_TOPIC_ALARMS, buf, true);
    if (dsoBuf[0]) client.publish(MQTT_TOPIC_DSO_OUT, dsoBuf, true);
  } else {
    // rc=-2: brak polaczenia TCP/TLS (adres, port, certyfikat), rc=4/5: zly login/haslo
    Serial.print("Blad rc="); Serial.print(client.state());
    char tlsErr[100];
    int tlsCode = espClient.lastError(tlsErr, sizeof(tlsErr));
    if (tlsCode != 0) { Serial.print(" | TLS: "); Serial.print(tlsCode); Serial.print(" "); Serial.print(tlsErr); }
    Serial.println();
  }
}

void SapNetworkManager::wifiWatchdog() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.print("WiFi: Przywrocono polaczenie, IP: "); Serial.println(WiFi.localIP());
      if (ntpEnabled) configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
      if (wifiLossLogged) reqLogRestore = true;
      wifiLossLogged = false;
    }
    getRestartCount();
    wifiRestartCount = 0;          // udane polaczenie zeruje licznik restartow
    reqRestartWifi = false;
    return;
  }

  // --- Brak sieci ---
  if (wifiWasConnected) {
    wifiWasConnected = false;
    wifiOfflineSince = millis();
    wifiLastRetry = millis();
    Serial.println("WiFi: Utracono polaczenie - proby w tle co 15 s");
  }
  unsigned long offline = millis() - wifiOfflineSince;

  if (!wifiLossLogged && offline > WIFI_LOG_AFTER_MS) {
    wifiLossLogged = true;
    reqLogLoss = true;
  }

  if (millis() - wifiLastRetry > WIFI_RETRY_MS) {
    wifiLastRetry = millis();
    Serial.printf("WiFi: Ponowna proba polaczenia (offline %lu s)\n", offline / 1000);
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  if (offline > WIFI_RESTART_AFTER_MS && getRestartCount() < MAX_AUTO_RESTARTS) {
    reqRestartWifi = true;         // decyzje podejmuje petla glowna (zna stan alarmu)
  }
}

// ---------------------------------------------------------------------
//  PETLA GLOWNA - obsluga prosb zadania sieciowego (zawsze szybka)
// ---------------------------------------------------------------------
void SapNetworkManager::loop() {
  if (reqLogLoss)    { reqLogLoss = false;    logger.addEvent("BRAK", "SIECI"); }
  if (reqLogRestore) { reqLogRestore = false; logger.addEvent("SIEC", "PRZYWROC."); }

  if (currentState != STATE_IDLE || getRestartCount() >= MAX_AUTO_RESTARTS) return;

  const char* reason = nullptr;
  if (reqRestartWifi) reason = "BRAK WIFI";
  else if (millis() - netHeartbeat > NET_TASK_STUCK_MS) reason = "SIEC ZAWIS";

  if (reason) {
    wifiRestartCount++;
    Serial.printf("SIEC: %s - restart centrali (%u/%u)\n", reason,
                  (unsigned)wifiRestartCount, (unsigned)MAX_AUTO_RESTARTS);
    logger.addEvent("RESTART", reason);
    delay(200);                    // czas na zapis do pamieci NVS
    ESP.restart();
  }
}

// ---------------------------------------------------------------------
//  PUBLIKACJA - wolane z petli glownej, tylko wkladaja dane do kolejek
// ---------------------------------------------------------------------
void SapNetworkManager::enqueue(const char* topic, const char* payload, bool retained) {
  ensureQueues();
  OutMsg m;
  strncpy(m.topic, topic, sizeof(m.topic) - 1); m.topic[sizeof(m.topic) - 1] = '\0';
  strncpy(m.payload, payload, sizeof(m.payload) - 1); m.payload[sizeof(m.payload) - 1] = '\0';
  m.retained = retained;
  if (xQueueSend(outQueue, &m, 0) != pdTRUE) {
    Serial.println("SIEC: kolejka wysylki pelna - pominieto wiadomosc");
  }
}

void SapNetworkManager::publishTelemetry() {
  ensureQueues();
  struct tm timeinfo;
  char timeString[25] = "NO_TIME";
  if (czasLokalny(&timeinfo)) strftime(timeString, 25, "%H:%M:%S", &timeinfo);   // max 10 ms

  // --- ZBIERANIE DANYCH DLA MENU WWW (w tym pop-upy i podstrony) ---
  int menuCursor = sysCtrl.getMenuCursor();
  int menuPage = sysCtrl.getPopupActive() ? 99 : sysCtrl.getMenuPage();
  int subCursor = sysCtrl.getMenuSubCursor(); 
  char menuObj[360]; 
  
  if (sysCtrl.getPopupActive()) {
      snprintf(menuObj, sizeof(menuObj), "\"cursor\":0,\"page\":99,\"p1\":\"%s\",\"p2\":\"%s\"", sysCtrl.getPopupL1().c_str(), sysCtrl.getPopupL2().c_str());
  } else if (menuPage == 11) {
      extern uint16_t timeT1, timeT2;
      int editVal = (subCursor == 1) ? timeT1 : timeT2;    // 0 = WEJSCIA, 1 = T1, 2 = T2
      snprintf(menuObj, sizeof(menuObj), "\"cursor\":%d,\"page\":11,\"val\":%d", menuCursor, editVal);
  } else if (menuPage == 12 || menuPage == 2 || menuPage == 20) {
      // Ekran listy (KONFIGURACJA -> WEJSCIA, BLOKOWANIE): tytul, kursor, pozycje
      int n = snprintf(menuObj, sizeof(menuObj), "\"cursor\":%d,\"page\":%d,", menuCursor, menuPage);
      ekranListyJson(menuObj + n, sizeof(menuObj) - n);
  } else if (menuPage == 4) {
      extern EventLogger logger;
      LogEvent ev; String logSt = ""; String logZo = ""; String logTs = ""; int logId = 0;
      int logTotal = logger.getCount();
      if (logTotal > 0) { logger.getEvent(subCursor, ev); logId = ev.id % 100; logSt = String(ev.state); logZo = String(ev.zone); logTs = String(ev.timestamp); }
      snprintf(menuObj, sizeof(menuObj), "\"cursor\":%d,\"page\":4,\"id\":%d,\"st\":\"%s\",\"zo\":\"%s\",\"ts\":\"%s\",\"tot\":%d", subCursor, logId, logSt.c_str(), logZo.c_str(), logTs.c_str(), logTotal);
  } else if (menuPage == 5 || menuPage == 51) {
      extern bool ntpEnabled;
      snprintf(menuObj, sizeof(menuObj), "\"cursor\":%d,\"page\":%d,\"h\":%d,\"m\":%d,\"p\":%d,\"ntp\":%s", menuCursor, menuPage, sysCtrl.getEditHour(), sysCtrl.getEditMinute(), sysCtrl.getClockPartIndex(), ntpEnabled ? "true" : "false");
  } else {
      snprintf(menuObj, sizeof(menuObj), "\"cursor\":%d,\"page\":%d,\"sub\":%d", menuCursor, menuPage, subCursor);
  }

  // --- BUDOWANIE I PRZEKAZANIE DO ZADANIA SIECIOWEGO ---
  char json[sizeof(telemetryBuf)];
  snprintf(json, sizeof(json),
    "{\"ts\":\"%s\",\"timer\":%d,\"lvl\":%d,\"login\":%s,\"buf\":\"%s\",\"led\":\"%s\",\"menu\":{%s},\"diag\":{\"wifi\":%ld,\"ip\":\"%s\",\"fw\":\"%s\",\"uz\":%.1f,\"i1\":%.1f,\"i2\":%.1f}}",
    timeString, sysCtrl.getRemainingTime(), (int)accessMgr.getLevel(),
    accessMgr.isLoginInProgress() ? "true" : "false", accessMgr.getBufferMasked().c_str(),
    ledStany(), menuObj, WiFi.RSSI(), WiFi.localIP().toString().c_str(), SAP_WERSJA,
    szynaMierzona() ? napiecieSzyny() : 0.0f, pradLiniiKanalu(0), pradLiniiKanalu(1));   // v4.1: uz = 0 -> szyna niemierzona

  xSemaphoreTake(lock, portMAX_DELAY);
  strcpy(telemetryBuf, json);
  telemetryDirty = true;
  xSemaphoreGive(lock);
}

void SapNetworkManager::publishAlarm(SystemState state, String stateName, String zone, String source) {
  ensureQueues();
  char json[sizeof(lastAlarmBuf)];
  // Opis linii dozorowej (tylko w stanach alarmowych): strefa, numer i oznaczenie linii
  bool alarmowy = (state == STATE_PRE_ALARM || state == STATE_VERIFICATION || state == STATE_FIRE_ALARM);
  int li = sysCtrl.getDetectedLine();
  snprintf(json, sizeof(json),
           "{\"code\":%d,\"name\":\"%s\",\"zone\":\"%s\",\"src\":\"%s\",\"strefa\":\"%s\",\"line\":%d,\"lo\":\"%s\"}",
           (int)state, stateName.c_str(), zone.c_str(), source.c_str(),
           alarmowy ? strefaNazwa(li).c_str() : "", alarmowy ? liniaNr(li) : 0,
           alarmowy ? oznWejscia(li).c_str() : "");   // v4.7: bez pola det (typ elementu jest w temacie wiz)
  xSemaphoreTake(lock, portMAX_DELAY);
  strcpy(lastAlarmBuf, json);      // zapamietany do ponownej publikacji po polaczeniu
  xSemaphoreGive(lock);
  enqueue(MQTT_TOPIC_ALARMS, json, true);   // RETAINED: nowy klient WWW od razu zna stan
}

// ---------------------------------------------------------------------
//  v4.0: WIZUALIZACJA - konfiguracja linii (z menu KONFIGURACJA) i wyjsc + stany na zywo.
//  {"v":5,"st":0,"li":[{"l":1,"a":1,"t":"DOR-40","s":1,"nz":"BIURO","n":3,"al":0,"u":0,"b":0},...],
//   "wy":[{"id":"W1","nz":"WENTYLATOR 1","on":0},{"id":"W2",...},{"id":"PK4","nz":"PRZEKAZNIK 4","on":0}]}
//  u: 0 = sprawna, 1 = zwarcie, 2 = przerwa. Wysylane (retained) tylko przy zmianie.
// ---------------------------------------------------------------------
void SapNetworkManager::publishWiz() {
  ensureQueues();
  char j[sizeof(wizBuf)];
  int n = snprintf(j, sizeof(j), "{\"v\":%u,\"st\":%d,\"li\":[", (unsigned)konfigWersja(), (int)currentState);
  bool pierwsza = true;
  for (int i = 0; i < MAX_WEJSC && n < (int)sizeof(j) - 450; i++) {
    if (!wejscieAktywne(i)) continue;
    int u = liniaZwarta(i) ? 1 : liniaPrzerwana(i) ? 2 : 0;
    // v4.1.4: "we" = numer wejscia WE1..WE8 (0 = linia dozorowa L1/L2), "ozn" = L1 / WE8, "on" = stan wejscia nie-alarmowego
    if (wejscieWUsterce(i)) u = 3;
    n += snprintf(j + n, sizeof(j) - n, "%s{\"l\":%d,\"we\":%d,\"ozn\":\"%s\",\"a\":1,\"t\":\"%s\",\"s\":%d,\"nz\":\"%s\",\"n\":%d,\"al\":%d,\"u\":%d,\"b\":%d,\"on\":%d}",
                  pierwsza ? "" : ",", liniaNr(i), jestLinia(i) ? 0 : weNr(i), oznWejscia(i).c_str(), typNazwa(i).c_str(),
                  strefaNr(i), strefaNazwa(i).c_str(), jestLinia(i) ? wejscie(i).czujki : 1, liniaWAlarmie(i) ? 1 : 0, u,
                  liniaZablokowana(i) ? 1 : 0, wejscieAktywneTeraz(i) ? 1 : 0);
    pierwsza = false;
  }
  // v4.1.6: wyjscia PK2..PK4 z konfiguracji (id W1/W2/PK4 jak dotad - rzut budynku bez zmian)
  static const char* const ID_WY[LICZBA_WY] = {"W1", "W2", "PK4"};
  n += snprintf(j + n, sizeof(j) - n, "],\"wy\":[");
  for (int k = 0; k < LICZBA_WY; k++) {
    const Wyjscie& w = wyjscieKonf(k);
    n += snprintf(j + n, sizeof(j) - n, "%s{\"id\":\"%s\",\"pk\":%d,\"nz\":\"PK%d %s\",\"kr\":\"%s\",\"a\":%d,\"on\":%d}",
                  k ? "," : "", ID_WY[k], k + 2, k + 2, wyjscieOpis(w).c_str(), kryteriumNazwa(w.kryterium), w.aktywne ? 1 : 0, wyjscieStan(k) ? 1 : 0);
  }
  snprintf(j + n, sizeof(j) - n, "]}");
  xSemaphoreTake(lock, portMAX_DELAY);
  bool zmiana = strcmp(j, wizBuf) != 0;
  if (zmiana) { strcpy(wizBuf, j); wizDirty = true; }
  xSemaphoreGive(lock);
}

void SapNetworkManager::publishLog(uint32_t id, String st, String zo, String ts) {
  char json[150];
  snprintf(json, sizeof(json), "{\"id\":%u,\"st\":\"%s\",\"zo\":\"%s\",\"ts\":\"%s\"}",
           id, st.c_str(), zo.c_str(), ts.c_str());
  enqueue(MQTT_TOPIC_LOGS, json, false);
}

void SapNetworkManager::publishDso(const char* json) {
  ensureQueues();
  xSemaphoreTake(lock, portMAX_DELAY);
  strncpy(lastDsoBuf, json, sizeof(lastDsoBuf) - 1);
  lastDsoBuf[sizeof(lastDsoBuf) - 1] = '\0';
  xSemaphoreGive(lock);
  enqueue(MQTT_TOPIC_DSO_OUT, json, true);  // RETAINED: panel /dso od razu zna stan
}

// ---------------------------------------------------------------------
//  ODBIOR KOMEND (wywolywane w zadaniu sieciowym przez client.loop)
// ---------------------------------------------------------------------
void SapNetworkManager::handleMessage(char* topic, byte* payload, unsigned int length) {
    // Przyjmujemy WYLACZNIE komendy z tematu sterowania, w formacie "KEY:x".
    // Kazdy klawisz przechodzi potem przez normalna logike centrali (z kontrola
    // poziomu dostepu), tak jak z fizycznej klawiatury.
    if (strcmp(topic, MQTT_TOPIC_DSO_IN) == 0) {
        // Panel DSO: polecenie sprawdzone tutaj, WYKONANE w petli glownej
        DsoZlecenie z;
        if (!dsoParsuj((const char*)payload, length, z)) {
            char podglad[48]; unsigned n = length < sizeof(podglad) - 1 ? length : sizeof(podglad) - 1;
            for (unsigned i = 0; i < n; i++) podglad[i] = (payload[i] >= 32 && payload[i] < 127) ? (char)payload[i] : '?';
            podglad[n] = '\0';
            Serial.printf("RX [MQTT]: odrzucono niepoprawne polecenie DSO: %s\n", podglad);
            if (z.typ != 'X' || z.id == 0) return;          // bez numeru polecenia nie ma komu odpowiedziec
        }
        if (!dsoQueue || xQueueSend(dsoQueue, &z, 0) != pdTRUE) Serial.println("RX [MQTT]: kolejka DSO pelna - odrzucono");
        return;
    }
    if (strcmp(topic, MQTT_TOPIC_CONTROL) != 0) return;
    if (length == 4 && memcmp(payload, "DIAG", 4) == 0) { diagnostykaWlacz(); return; }   // v4.1.4: strona diagnostyczna
    if (length != 5 || memcmp(payload, "KEY:", 4) != 0) {
        Serial.println("RX [MQTT]: odrzucono nieznana komende");
        return;
    }
    char key = (char)payload[4];
    const char* allowed = "0123456789ABCD*#";
    if (key == '\0' || strchr(allowed, key) == nullptr) {
        Serial.println("RX [MQTT]: odrzucono niedozwolony klawisz");
        return;
    }
    if (xQueueSend(keyQueue, &key, 0) != pdTRUE) {
        Serial.println("RX [MQTT]: kolejka klawiszy pelna - odrzucono");
        return;
    }
    Serial.print("RX [MQTT]: KEY "); Serial.println(key >= '0' && key <= '9' ? '*' : key);   // v4.1.2: cyfry ukryte (kody dostepu)
}

bool SapNetworkManager::popKey(char &key) {
    if (!keyQueue) return false;
    return xQueueReceive(keyQueue, &key, 0) == pdTRUE;
}

bool SapNetworkManager::popDso(DsoZlecenie &z) {
    if (!dsoQueue) return false;
    return xQueueReceive(dsoQueue, &z, 0) == pdTRUE;
}

bool SapNetworkManager::isMqttConnected() {
    return mqttUp;
}

bool SapNetworkManager::isTimeSynced() {
    struct tm timeinfo;
    if (!czasLokalny(&timeinfo)) return false;
    return timeinfo.tm_year >= (2020 - 1900);
}
