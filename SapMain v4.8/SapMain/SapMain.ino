#include <esp_task_wdt.h>
#include "Czas.h"
#include <esp_arduino_version.h>
#include "Config.h"
#include "SystemState.h"
#include "LcdManager.h"
#include "KeypadManager.h"
#include "SapNetwork.h"
#include "DsoManager.h"
#include "DsoPanel.h"
#include "SensorManager.h"
#include "EkranGlowny.h"
#include "LiniaConfig.h"
#include "Diagnostyka.h"
#include "VentManager.h"
#include "LedManager.h"      // 10.12: listwa LED WS2812B-8
#include "BuzzerManager.h"   // v4.0: brzeczyk centrali
// 09.12: wyswietlacz 7-seg (DisplayManager/TM1637) usuniety - zegar i odliczanie T1/T2 sa na LCD 20x4
#include "SystemController.h"
#include "AccessManager.h"
#include "EventLogger.h"
#include <esp_system.h>
#include <Preferences.h>

// --- OBIEKTY GLOBALNE ---
LcdManager lcdMgr;
SapNetworkManager netMgr;
SystemController sysCtrl;
AccessManager accessMgr;
EventLogger logger;

SystemState currentState = STATE_IDLE;
String currentName = "CZUWANIE";
String currentZone = "CALY_OBIEKT";
String currentSource = "SYSTEM";
String currentUser = "SYSTEM";
String actionSource = "FIZYCZNIE"; 

Preferences configPrefs; // Zostawiamy tylko jedną deklarację
uint16_t timeT1 = 30; // Domyślnie 30 sekund
uint16_t timeT2 = 60; // Domyślnie 60 sekund

bool ntpEnabled = true; // Globalna flaga NTP

// --- Funkcja Zmiany Stanu (Globalna) ---
// ---------------------------------------------------------------------
//  ZEGAR: NTP wlaczane/wylaczane naprawde (wylaczenie zatrzymuje synchronizacje)
// ---------------------------------------------------------------------
#include <esp_sntp.h>
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include
void zegarStrefa() { setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset(); }
void zegarNtpStart() {
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
  Serial.println("NTP: Uruchomiono synchronizacje czasu.");
}
void zegarNtpStop() {
  if (esp_sntp_enabled()) esp_sntp_stop();     // bez tego NTP po chwili nadpisywal reczny czas
  zegarStrefa();
  Serial.println("NTP: Synchronizacja zatrzymana.");
}
// Reczne ustawienie godziny: data zostaje bez zmian (dzisiejsza), czas zapisany w pamieci
void zegarUstawRecznie(int h, int m) {
  extern Preferences configPrefs;
  struct tm tm;
  if (!czasLokalny(&tm)) {                  // brak jakiegokolwiek czasu - data z ostatniego zapisu
    time_t z = (time_t)configPrefs.getULong64("epoch", 0);
    if (z > 1700000000) localtime_r(&z, &tm);
    else { memset(&tm, 0, sizeof(tm)); tm.tm_year = 2026 - 1900; tm.tm_mon = 0; tm.tm_mday = 1; }
  }
  tm.tm_hour = h; tm.tm_min = m; tm.tm_sec = 0; tm.tm_isdst = -1;
  time_t t = mktime(&tm);
  struct timeval tv = { .tv_sec = t, .tv_usec = 0 };
  settimeofday(&tv, NULL);
  configPrefs.putULong64("epoch", (uint64_t)t);
}
// Zapis biezacego czasu co 10 min, zeby po restarcie bez NTP data i godzina byly blisko prawdy
void zegarZapisOkresowy() {
  extern Preferences configPrefs;
  static unsigned long last = 0;
  if (millis() - last < 600000UL) return;
  last = millis();
  time_t t = time(nullptr);
  if (t > 1700000000) configPrefs.putULong64("epoch", (uint64_t)t);
}

void changeState(SystemState newState, String name, String zone, String source, String user) {

  bool nowyStan = (newState != currentState);   // false = tylko odswiezenie ekranu (np. po zalogowaniu)
  if (nowyStan) sysCtrl.zamknijNakladke();       // np. T1 -> pozar w trakcie przegladania blokad
  currentState = newState;
  currentName = name;
  currentZone = zone;
  currentSource = source;
  currentUser = user;

  // --- LOGI (Serial) --- ODCHUDZONA RAMKA
  Serial.println("\n========================================");
  Serial.print("[SYSTEM] ZMIANA STANU -> "); Serial.println(name);
  Serial.print("[INFO]   Kod Stanu:   "); Serial.println((int)newState);
  Serial.print("[INFO]   Zrodlo:      "); Serial.println(source);
  Serial.print("[INFO]   Uzytkownik:  "); Serial.println(user);
  Serial.println("========================================\n");

  // ... (reszta funkcji pozostaje bez zmian - zapisy logger.addEvent itd.)

  // --- ZAPIS DO PAMIĘCI ZDARZEŃ (Selektywny) ---
  if (nowyStan) {
    // Pamiec zdarzen (LCD: "NN.<opis>" w 1. linii, miejsce i czas w 2. linii na zmiane)
    String miejsce = miejsceLinii(sysCtrl.getDetectedLine());
    if (newState == STATE_PRE_ALARM)  logger.addEvent("AL.I STOPNIA", miejsce);   // alarm I stopnia
    if (newState == STATE_VERIFICATION) {
      logger.addEvent("POTW.AL.I ST.", miejsce);                                 // potwierdzenie alarmu I st.
      logger.addEvent("START WERYF.", "");                                       // rozpoczecie weryfikacji
    }
    if (newState == STATE_FIRE_ALARM) logger.addEvent("AL.II STOPNIA", miejsce);  // alarm II stopnia
    if (newState == STATE_FAULT)      logger.addEvent("AWARIA", zone);
  }
  // (Celowo pomijamy STATE_IDLE oraz STATE_MENU)
  
  // --- ZMIANA NA LCD ---
  lcdMgr.updateStatus(currentState, (int)accessMgr.getLevel());

  netMgr.publishAlarm(currentState, currentName, currentZone, currentSource);
}

// =====================================================================
//  serviceDelay() - zamiennik delay() dla popupow i synchronizacji NTP.
//  W trakcie oczekiwania utrzymuje polaczenie MQTT (keep-alive, odbior
//  komend do bufora) i odswieza pasek zegara LCD.
//  Logika alarmowa (czujka, timery T1/T2) dziala na millis(), wiec
//  zostaje obsluzona zaraz po powrocie - bez ryzyka reentrancji.
// =====================================================================
void serviceDelay(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    esp_task_wdt_reset();
    netMgr.loop();
    lcdMgr.tickZegar();        // pasek zegara LCD (wiersz 0) tez w trakcie popupu
    ledTick();                 // 10.12: listwa LED tez w trakcie popupu
    buzzerTick();              // v4.0: brzeczyk (np. alarm w trakcie komunikatu)
    delay(10);
  }
}

// =====================================================================
//  WATCHDOG PETLI GLOWNEJ - jesli logika centrali zawiesi sie na dluzej
//  niz 20 s, procesor zostanie zrestartowany (powod trafi do pamieci zdarzen).
// =====================================================================
void setupWatchdog() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t cfg = { .timeout_ms = 20000, .idle_core_mask = 0, .trigger_panic = true };
  esp_task_wdt_reconfigure(&cfg);
#else
  esp_task_wdt_init(20, true);     // w starszych wersjach moze zostac domyslne 5 s - tez bezpieczne
#endif
  esp_task_wdt_add(NULL);          // nadzorowane zadanie: petla glowna
  Serial.println("WATCHDOG: aktywny (petla glowna).");
  sensoryWatchdog();               // v4.1.8: zadanie pomiarowe linii
}

// v4.1.4: odlozony wpis START / RESTART (czeka na ustawiony zegar, max 60 s)
static void startWpisTick();
static String startSt, startZo;
static bool startCzeka = false;
static void startWpis(const char* st, const char* zo) { startSt = st; startZo = zo; startCzeka = true; startWpisTick(); }
static void startWpisTick() {
  if (!startCzeka) return;
  struct tm t;
  if (czasLokalny(&t) || millis() > 60000UL) { startCzeka = false; logger.addEvent(startSt, startZo); }
}

// v4.1.6: liczba usterek (DSO, linie, wejscia typu SYGNAL USTERKI) - kryterium wyjsc PK2..PK4
int liczbaUsterekWy() {
  int ust = dsoAwaria() ? 1 : 0;
  for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && (liniaZwarta(i) || liniaPrzerwana(i) || wejscieWUsterce(i))) ust++;
  return ust;
}

void setup() {
  Serial.begin(115200);
  Serial.printf("\n=== CENTRALA SAP v%s ===\n", SAP_WERSJA);
  Serial.printf("\nRdzen ESP32 Arduino: %d.%d.%d\n", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
  
  // sieć
  { Preferences p; p.begin("sap_cfg", true); ntpEnabled = p.getBool("ntp", true); p.end(); } // przed siecia
  netMgr.begin(); 
  
  initDso();
  lcdMgr.begin();
  lcdMgr.showStartup();
  linieBegin();      // konfiguracja wejsc/linii z NVS (etap 2)
  initSensors();
  initVent();
  ledInit();          // 10.12: test listwy LED po starcie (ok. 3,5 s, w tle)
  buzzerInit();       // v4.0: brzeczyk (krotki sygnal startu)
  initKeypad();
  
  sysCtrl.begin(); 
  accessMgr.begin(); // <-- Start Managera Dostępu

  changeState(STATE_IDLE, "CZUWANIE", "CALY_OBIEKT", "SYSTEM", "SYSTEM");

  logger.begin(); // To już masz

  // Wczytywanie konfiguracji
  configPrefs.begin("sap_cfg", false);
  timeT1 = configPrefs.getUShort("t1", 30);
  timeT2 = configPrefs.getUShort("t2", 60);
  ntpEnabled = configPrefs.getBool("ntp", true); // (wczytane juz przed startem sieci)
  
  // --- Inicjalizacja czasu ---
  zegarStrefa();   // strefa czasowa PL zawsze, takze bez NTP
  if (ntpEnabled) {
      zegarNtpStart();
  } else {
      // Bez NTP: ostatni czas zapisany w pamieci (data i godzina), a nie stala data
      time_t zapisany = (time_t)configPrefs.getULong64("epoch", 0);
      if (zapisany > 1700000000) {
          struct timeval tv = { .tv_sec = zapisany, .tv_usec = 0 };
          settimeofday(&tv, NULL);
          Serial.println(F("Zegar: NTP wylaczony - przywrocono ostatni zapisany czas (ustaw go w menu ZEGAR)."));
      } else {
          Serial.println(F("Zegar: NTP wylaczony i brak zapisanego czasu - ustaw czas w menu ZEGAR."));
      }
  }

  // --- ROZPOZNAWANIE POWODU STARTU SYSTEMU ---
  // v4.1.4: wpis do pamieci zdarzen czeka na zegar (NTP lub zapisany czas), najdluzej 60 s,
  // zeby START / RESTART mial godzine zamiast "??-??-?? | --:--".
  esp_reset_reason_t reason = esp_reset_reason();
  
  if (reason == ESP_RST_POWERON) {
      // Zimny start - po całkowitym odcięciu prądu
      startWpis("START", "SYSTEMU");
  } 
  else if (reason == ESP_RST_SW) {
      // Ciepły start - zresetowano przyciskiem (EN) lub wgrano nowy kod
      startWpis("RESTART", "SYSTEMU");
  } 
  else if (reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT || reason == ESP_RST_INT_WDT) {
      // Watchdog: petla glowna zawiesila sie i zostala zrestartowana
      Serial.println("UWAGA: poprzedni restart wywolal WATCHDOG (zawieszenie programu)");
      startWpis("RESTART", "WATCHDOG");
  }
  else if (reason == ESP_RST_BROWNOUT) {
      // Spadek napiecia zasilania (np. skok poboru pradu przez wzmacniacz DSO lub przekaznik)
      Serial.println("UWAGA: poprzedni restart wywolal BROWNOUT (spadek napiecia zasilania)!");
      startWpis("RESTART", "ZASILAN.");
  }
  else if (reason == ESP_RST_PANIC) {
      // Restart po bledzie programu
      startWpis("RESTART", "CRASH!");
  } 
  else {
      // Inny powód startu
      startWpis("START", "INNY");
  }

  setupWatchdog();
}

void loop() {
  zegarZapisOkresowy();
  startWpisTick();
  konfigMenuTick();          // v4.1.4: wpisywanie nazwy strefy (zatwierdzenie znaku po 1,2 s)
  diagnostykaPetla();
  wyjsciaTick();             // v4.1.6: wyjscia PK2..PK4 wg kryteriow
  diagnostykaTick();          // v4.1.4: dane dla strony diagnostycznej (tylko na zadanie)
  esp_task_wdt_reset();            // "jestem zywa" dla watchdoga
  checkSensors();
  checkKeypad();
  
  sysCtrl.loop(); 
  
if (accessMgr.loop()) {
      sysCtrl.showPopup("CZAS MINAL", "WYLOGOWANO (P1)"); // <-- Zmiana tutaj
      actionSource = "SYSTEM"; 
      if (currentState == STATE_MENU) sysCtrl.exitMenu();
      else changeState(currentState, currentName, currentZone, actionSource, "SYSTEM");
      actionSource = "FIZYCZNIE";
  }

  netMgr.loop();

  // --- INTELIGENTNE ZARZĄDZANIE RUCHEM MQTT (Event-Driven + Heartbeat) ---
  static unsigned long lastMqttPublish = 0;
  static SystemState lastState = STATE_IDLE;
  static int lastMenuCursor = -1;
  static int lastMenuPage = -1;
  static String lastLoginBuf = "";
  static bool lastLoginState = false; // <-- DODANA ZMIENNA
  static int lastEditHour = -1;     
  static int lastEditMinute = -1;   
  static uint16_t lastT1 = 0;       
  static uint16_t lastT2 = 0; 
  static int lastClockPartIndex = -1;      
  
  bool needsUpdate = false;

  // Ekrany list (KONFIGURACJA, BLOKOWANIE, TESTOWANIE, ekran glowny): kazda zmiana -> panel WWW od razu
  static uint32_t lastListaSkrot = 0;
  {
      extern uint32_t ekranListySkrot();
      uint32_t sk = ekranListySkrot();
      if (sk != lastListaSkrot) { lastListaSkrot = sk; needsUpdate = true; }
  }

  // Ekran glowny czuwania: zmiana kursora, licznikow lub personelu
  static int lastEgSkrot = -1;
  if (currentState == STATE_IDLE) {
      extern int egSkrot();
      int sk = egSkrot();
      if (sk != lastEgSkrot) { lastEgSkrot = sk; needsUpdate = true; }
  }

  // 1. Wykrycie zmiany głównego stanu systemu
  if (currentState != lastState) {
      needsUpdate = true;
      lastState = currentState;
  }
  
  // 2. Odliczanie czasów T1/T2 (wymusza odświeżanie co 1 sekundę, aby web-timer działał)
  if (currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION || currentState == STATE_FIRE_ALARM) {
      if (millis() - lastMqttPublish >= 1000) {
          needsUpdate = true;
      }
  }
  
  // 3. Wykrycie interakcji z UI (klawiatura, menu, wpisywanie hasła, edycja wartości)
  int currentMenuCursor = sysCtrl.getMenuCursor();
  int currentMenuPage = sysCtrl.getMenuPage();
  String currentLoginBuf = accessMgr.getBufferMasked();
  bool currentLoginState = accessMgr.isLoginInProgress();
  
  int currentEditHour = sysCtrl.getEditHour();     
  int currentEditMinute = sysCtrl.getEditMinute(); 
  int currentClockPartIndex = sysCtrl.getClockPartIndex(); // <-- POBRANIE INDEKSU KURSDORA
  extern uint16_t timeT1, timeT2;                  

  if (currentMenuCursor != lastMenuCursor || currentMenuPage != lastMenuPage || 
      currentLoginBuf != lastLoginBuf || currentLoginState != lastLoginState ||
      currentEditHour != lastEditHour || currentEditMinute != lastEditMinute ||
      timeT1 != lastT1 || timeT2 != lastT2 ||
      currentClockPartIndex != lastClockPartIndex) { // <-- DODANY WARUNEK
      
      needsUpdate = true;
      lastMenuCursor = currentMenuCursor;
      lastMenuPage = currentMenuPage;
      lastLoginBuf = currentLoginBuf;
      lastLoginState = currentLoginState;
      lastEditHour = currentEditHour;       
      lastEditMinute = currentEditMinute;   
      lastT1 = timeT1;                      
      lastT2 = timeT2;  
      lastClockPartIndex = currentClockPartIndex; // <-- AKTUALIZACJA ZMIENNEJ
  }

  // 4. Heartbeat - Sygnał życia w stanach stabilnych wysyłany co 60 sekund
  if (millis() - lastMqttPublish >= 60000) {
      needsUpdate = true;
  }

  // Wykonanie publikacji (z dodatkowym zabezpieczeniem przed drganiem styków klawiatury - max 1 paczka na 200ms)
  // Zmiana wykryta w ciagu 200 ms od poprzedniej wysylki nie moze przepasc - czeka na nastepna okazje
  static bool zaleglaWysylka = false;
  if (ledStanyZmienione()) needsUpdate = true;   // v4.8: listwa diod w panelu WWW
  if (needsUpdate) zaleglaWysylka = true;
  if (zaleglaWysylka && (millis() - lastMqttPublish >= 200)) {
      zaleglaWysylka = false;
      lastMqttPublish = millis();
      netMgr.publishTelemetry();
  }
  
  // Pasek zegara na LCD (wiersz 0). Odliczanie T1/T2 rysuje ekran alarmu (LcdManager::renderStatus).
  lcdMgr.tickZegar();
  usterkiTick();              // v4.1.7: zasilanie poza norma, potwierdzenia usterek
  ledTick();                  // 10.12: listwa LED
  buzzerTick();               // v4.0: brzeczyk
  { static unsigned long ostWiz = 0;   // v4.0: wizualizacja - sprawdzenie zmian co 0,5 s
    if (millis() - ostWiz >= 500) { ostWiz = millis(); netMgr.publishWiz(); } }
  {                           // v4.0: podswietlenie LCD - alarm/awaria zawsze, nowa usterka budzi na 2 min
    static int ostUst = 0; int ust = dsoAwaria() ? 1 : 0;
    for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && (liniaZwarta(i) || liniaPrzerwana(i) || wejscieWUsterce(i))) ust++;
    if (ust > ostUst) lcdMgr.aktywnosc();
    ostUst = ust;
    lcdMgr.tickPodswietlenie(currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION ||
                             currentState == STATE_FIRE_ALARM || currentState == STATE_FAULT);
  }

  // --- NADZOR DSO: awaria modulu nie blokuje centrali, ale musi zostac odnotowana ---
  // v4.1: brak odpowiedzi modulu, brak karty SD, komunikat nie rusza albo zawieszenie zadania DSO.
  // Wpis do pamieci zdarzen przy poczatku i koncu usterki.
  static int dsoAwOst = 0;
  int dsoAw = dsoAwaria();
  if (dsoAw != dsoAwOst) {
      if (dsoAw) logger.addEvent("AWARIA DSO", dsoAwariaOpis(dsoAw));
      else       logger.addEvent("DSO SPRAWNE", "");
      dsoAwOst = dsoAw;
  }

  // --- ODBIÓR Z WIRTUALNEJ KLAWIATURY (jeden klawisz na obieg pętli) ---
  // Klawisz z WWW przechodzi przez TĘ SAMĄ logikę co fizyczna klawiatura,
  // więc obowiązują te same poziomy dostępu (np. RESET tylko od P2).
  // --- PANEL OPERATORA DSO (WWW /dso): jedno polecenie na obieg + stan odtwarzacza ---
  DsoZlecenie dsoZ;
  if (netMgr.popDso(dsoZ)) dsoPanelObsluz(dsoZ);
  dsoPanelPetla();

  char wirtualnyKlawisz;
  if (netMgr.popKey(wirtualnyKlawisz)) {
    actionSource = "WEB";
    lcdMgr.aktywnosc();         // v4.0: klawisz z panelu WWW tez budzi LCD (bez kliku brzeczyka)
    sysCtrl.handleInput(wirtualnyKlawisz);
    netMgr.publishTelemetry();
    actionSource = "FIZYCZNIE";
  }
}
