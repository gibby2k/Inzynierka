#include "LcdManager.h"
#include "Config.h"
#include "Czas.h"
#include <time.h>
#include "SystemState.h"
#include <Arduino.h>
#include "LiniaConfig.h"
#include "BuzzerManager.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern String currentZone;
int lcdLinia();              // SystemController.cpp: indeks wejscia, ktore wywolalo alarm (-1 = brak)

LcdManager::LcdManager() : lcd(LCD_ADDR, LCD_COLS, LCD_ROWS) {}

// ---------------------------------------------------------------------
//  Pomocnicze
// ---------------------------------------------------------------------
static String padN(String s, int n = LCD_COLS) {
  if ((int)s.length() > n) s = s.substring(0, n);
  while ((int)s.length() < n) s += " ";
  return s;
}

void LcdManager::wiersz(int r, const String& s) {
  lcd.setCursor(0, r);
  lcd.print(padN(s));
}

void LcdManager::tresc(const String& a, const String& b, const String& c) {
  wiersz(1, a); wiersz(2, b); wiersz(3, c);
}

// Skroty z 16x2 -> pelne slowa na 20x4 (tylko gdy sie mieszcza)
String lcdRozwin(const String& s, int maxLen) {
  static const char* const DOKLADNE[][2] = {
    {"AL.I STOPNIA",    "ALARM I STOPNIA"},
    {"AL.II STOPNIA",   "ALARM II STOPNIA"},
    {"POTW.AL.I ST.",   "POTW. ALARMU I ST."},
    {"START WERYF.",    "START WERYFIKACJI"},
    {"WYLOG.",          "WYLOGOWANIE"},
    {"ZANIK ZASIL.",    "ZANIK ZASILANIA"},
    {"ZASILAN.",        "ZASILANIE"},
    {"PRZYWROC.",       "PRZYWROCONA"},
    {"USTAW.",          "USTAWIONO RECZNIE"},
    {"PRZERW.ALARM",    "PRZERWANY - ALARM"},
    {"CZAS SYNCH.",     "CZAS ZSYNCHRONIZOW."},
    {"SYNC NTP...",     "SYNCHRONIZACJA NTP"},
    {"SYNC NTP",        "SYNCHRONIZACJA NTP"},
    {"WLACZ SYNC NTP",  "WLACZ SYNCHR. NTP"},
    {"WYLACZ SYNC NTP", "WYLACZ SYNCHR. NTP"},
    {"PAMIEC ZDARZEN",  "PAMIEC ZDARZEN"},
    {"BRAK WPISOW...",  "BRAK WPISOW"},
    {"DSO STOP SYS",    "DSO STOP SYSTEMOWY"},
    {"BLEDNY",          "BLEDNY KOD"},
    {"FORMAT",          "FORMATOWANIE"},
    {"BRAK AKT. LINII", "BRAK AKTYWNYCH LINII"},
  };
  for (auto& p : DOKLADNE) {
    if (s == p[0]) return (int)strlen(p[1]) <= maxLen ? String(p[1]) : s;
  }
  String r = s;
  r.replace("WYMAGANY POZ. P", "WYMAGANY POZIOM P");
  r.replace("KONF v", "KONFIGURACJA v");
  r.replace("PERS. NIEOBECNY", "PERSONEL NIEOBECNY");
  return (int)r.length() <= maxLen ? r : s;
}

// ---------------------------------------------------------------------
//  Start i pasek zegara (wiersz 0)
// ---------------------------------------------------------------------
void LcdManager::begin() {
  lcd.init();
  lcd.backlight();
  podswietlone = true; ostAktywnosc = millis();
  ostSekunda = -1;           // po (ponownej) inicjalizacji pasek zegara rysuje sie od nowa
}

// v4.0: wygaszanie podswietlenia
void LcdManager::aktywnosc() {
  ostAktywnosc = millis();
  if (!podswietlone) { lcd.backlight(); podswietlone = true; }
}
bool LcdManager::uspiony() { return !podswietlone; }
void LcdManager::tickPodswietlenie(bool wymuszone) {
  if (wymuszone) { aktywnosc(); return; }
  if (podswietlone && millis() - ostAktywnosc >= LCD_WYGASZANIE_MS) { lcd.noBacklight(); podswietlone = false; }
}

void LcdManager::showStartup() {
  lcd.clear();
  wiersz(0, "   CENTRALA  SAP");
  wiersz(1, "");
  wiersz(2, "   INICJALIZACJA...");
  wiersz(3, "");
  delay(1500);
  lcd.clear();
  ostSekunda = -1;
}

void LcdManager::tickZegar() {
  struct tm t;
  bool ok = czasLokalny(&t) && t.tm_year >= (2024 - 1900);
  int sek = ok ? t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec : -2;
  if (sek == ostSekunda) return;
  ostSekunda = sek;
  char buf[LCD_COLS + 1];
  if (ok) snprintf(buf, sizeof(buf), "%02d:%02d:%02d  %02d.%02d.%04d",
                   t.tm_hour, t.tm_min, t.tm_sec, t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
  else    snprintf(buf, sizeof(buf), "--:--:--  --.--.----");
  wiersz(0, buf);
}

// ---------------------------------------------------------------------
//  Ekran stanu w alarmie (czuwanie rysuje EkranGlowny)
//   ALARM I STOPNIA          WERYFIKACJA (T2)        ALARM II STOPNIA
//   STREFA 1 | LINIA 1       STREFA 1 | LINIA 1      STREFA 1 | LINIA 1
//   DO II STOPNIA: 00:25     DO II STOPNIA: 02:00    ALARM POZAROWY
//  (odliczanie T1/T2 przeniesione z wyswietlacza 7-seg)
// ---------------------------------------------------------------------
static String miejsceLcd(const String& miejsceZapas) {
  int idx = lcdLinia();
  if (idx < 0 || liniaNr(idx) == 0) return miejsceZapas;
  String nr = jestLinia(idx) ? "LINIA " + String(idx + 1) : "WEJSCIE " + String(weNr(idx));
  String s = strefaNazwa(idx) + " | " + nr;
  if (s.length() <= LCD_COLS) return s;
  return strefaNazwa(idx).substring(0, LCD_COLS - 7) + " | " + oznWejscia(idx);
}

static String odliczanie(int sek) {
  if (sek < 0) sek = 0;
  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "DO II STOPNIA: %02d:%02d", sek / 60, sek % 60);
  return String(buf);
}

void LcdManager::renderStatus(SystemState state, int level, int remainingSec, String miejsce, bool lineBlocked) {
  (void)lineBlocked;
  bool faza = (millis() / 1000) % 2 == 0;
  switch (state) {
    case STATE_PRE_ALARM:
      tresc(faza ? "* ALARM I STOPNIA *" : "  ALARM I STOPNIA", miejsceLcd(miejsce), odliczanie(remainingSec));
      break;
    case STATE_VERIFICATION:
      tresc("WERYFIKACJA (T2)", miejsceLcd(miejsce), odliczanie(remainingSec));
      break;
    case STATE_FIRE_ALARM:
      tresc(faza ? "* ALARM II STOPNIA *" : "  ALARM II STOPNIA", miejsceLcd(miejsce), "ALARM POZAROWY");
      break;
    case STATE_FAULT:
      tresc("P" + String(level) + " | AWARIA", "SPRAWDZ PANEL", "");
      break;
    default:
      tresc("P" + String(level) + " | SYSTEM", "", "");
      break;
  }
}

void LcdManager::updateStatus(SystemState state, int level) {
  extern String lcdMiejsce(); extern bool isLineBlocked(); extern int lcdRemaining(); extern void egRysuj();
  if (state == STATE_IDLE) { egRysuj(); return; }   // ekran glowny czuwania (EkranGlowny)
  if (state == STATE_PRE_ALARM || state == STATE_VERIFICATION || state == STATE_FIRE_ALARM || state == STATE_FAULT) {
    renderStatus(state, level, lcdRemaining(), lcdMiejsce(), isLineBlocked());
    return;
  }
  tresc("P" + String(level) + " | SYSTEM", currentZone, "");
}

// ---------------------------------------------------------------------
//  Logowanie, komunikaty
// ---------------------------------------------------------------------
void LcdManager::showLoginScreen(String maskedPass) {
  tresc("PODAJ KOD DOSTEPU:", maskedPass, "#=ZATWIERDZ C=ANULUJ");
}

void LcdManager::showRows(String line1, String line2, String line3) {
  tresc(line1, line2, line3);
}

// Komunikat (popup): 2 wiersze jak na 16x2, skroty rozwiniete
void LcdManager::showInfo(String line1, String line2) {
  tresc(lcdRozwin(line1), lcdRozwin(line2), "");
}

// ---------------------------------------------------------------------
//  Menu glowne: 3 pozycje naraz
// ---------------------------------------------------------------------
const int MENU_SIZE = 8;
static const char* const menuItems[MENU_SIZE] = {
  "1.KONFIGURACJA",
  "2.BLOKOWANIE LINII",
  "3.TESTOWANIE",
  "4.PAMIEC ZDARZEN",
  "5.KASUJ PAMIEC ZD.",
  "6.ZEGAR",
  "7.SYSTEM",
  "8.BRZECZYK"            // v4.0: tryb dopisywany dynamicznie
};

void LcdManager::showMenu(int cursorIndex, int scrollOffset) {
  for (int i = 0; i < LCD_TRESC; i++) {
    int k = scrollOffset + i;
    if (k == 7)        wiersz(1 + i, String(k == cursorIndex ? ">" : " ") + "8.BRZECZYK: " + buzzerTrybNazwa());
    else if (k < MENU_SIZE) wiersz(1 + i, String(k == cursorIndex ? ">" : " ") + menuItems[k]);
    else wiersz(1 + i, "");
  }
}

// v4.1.5: zakladka SYSTEM - kazda dana w osobnym wierszu, 2/8 przewija (page = pierwszy widoczny wiersz)
int lcdSystemWierszy() { return 8; }
void LcdManager::showInfoNetwork(int page, String ip, long rssi, bool wifiOk, bool mqttOk) {
  unsigned long s = millis() / 1000UL;
  char czas[21]; snprintf(czas, sizeof(czas), "CZAS PRACY: %luh%02lum", s / 3600UL, (s / 60UL) % 60UL);
  char rdzen[21]; snprintf(rdzen, sizeof(rdzen), "RDZEN ESP32: %d.%d.%d", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
  String w[8] = {
    "PROGRAM: v" SAP_WERSJA,
    rdzen,
    "KONFIGURACJA: v" + String(konfigWersja()),
    czas,
    String("WIFI: ") + (wifiOk ? "POLACZONO" : "BRAK"),
    "IP: " + (wifiOk ? ip : String("---")),
    "RSSI: " + (wifiOk ? String(rssi) + " dBm" : String("---")),
    String("MQTT: ") + (mqttOk ? "POLACZONO" : "BRAK"),
  };
  int n = lcdSystemWierszy();
  if (page > n - LCD_TRESC) page = n - LCD_TRESC;
  if (page < 0) page = 0;
  // strzalka w ostatniej kolumnie: sa wiersze powyzej / ponizej
  String r[LCD_TRESC];
  for (int i = 0; i < LCD_TRESC; i++) {
    r[i] = padN(w[page + i], LCD_COLS - 1);
    r[i] += (i == 0 && page > 0) ? "^" : (i == LCD_TRESC - 1 && page + LCD_TRESC < n) ? "v" : " ";
  }
  tresc(r[0], r[1], r[2]);
}

void LcdManager::showZegarMenu(int cursor, bool ntpOk, int h, int m) {
  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "%c2.CZAS: %02d:%02d", cursor == 1 ? '>' : ' ', h, m);
  tresc(String(cursor == 0 ? ">" : " ") + "1.SYNCHR. NTP: " + (ntpOk ? "TAK" : "NIE"),
        buf,
        ntpOk ? "A=SYNCHRONIZUJ TERAZ" : "");
}

void LcdManager::showClockEdit(int cursor, int h, int m) {
  char buf[LCD_COLS + 1];
  if (cursor == 0) snprintf(buf, sizeof(buf), " CZAS: >%02d:%02d", h, m);
  else             snprintf(buf, sizeof(buf), " CZAS: %02d:>%02d", h, m);
  tresc("EDYCJA RECZNA CZASU", buf, "2/8=+/- 4/6 #=ZAPIS");
}

// Pamietnik: opis / miejsce / czas zdarzenia - na 20x4 bez przelaczania co 2 s
void LcdManager::showEventLog(LogEvent event, int currentIndex, int totalCount) {
  int displayId = event.id % 100;
  char l1[LCD_COLS + 1];
  snprintf(l1, sizeof(l1), "%02d.%s", displayId, lcdRozwin(String(event.state), LCD_COLS - 3).c_str());
  String l2 = String(event.zone);
  if (l2.startsWith("S:")) {                         // "S:STREFA 1 | L:1" -> "STREFA 1 | LINIA 1"
    String d = l2.substring(2); d.replace("|L:", " | LINIA "); d.replace(" | L:", " | LINIA ");
    d.replace("|WE:", " | WEJSCIE "); d.replace(" | WE:", " | WEJSCIE ");
    if (d.length() <= LCD_COLS) l2 = d;
  } else l2 = lcdRozwin(l2);
  char l3[LCD_COLS + 1];
  snprintf(l3, sizeof(l3), "%-14s%2d/%-2d", event.timestamp, currentIndex + 1, totalCount);
  tresc(l1, l2, l3);
}

void LcdManager::showConfigMenu(int cursor, uint16_t t1, uint16_t t2) {
  String p[3] = { "1.WEJSCIA/LINIE", "2.CZAS T1: " + String(t1) + " s", "3.CZAS T2: " + String(t2) + " s" };
  for (int i = 0; i < 3; i++) wiersz(1 + i, String(i == cursor ? ">" : " ") + p[i]);
}

void LcdManager::showConfigEdit(int cursor, uint16_t value) {
  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "WARTOSC: %3d SEK", value);
  tresc(cursor == 0 ? "EDYCJA CZASU T1:" : "EDYCJA CZASU T2:", buf, "#=OK C=ANULUJ");
}

void LcdManager::showBlokowanieMenu(int cursor, bool isBlocked) {
  tresc(String("BLOKADA: ") + (isBlocked ? "TAK" : "NIE"),
        cursor == 0 ? ">WYLACZ" : " WYLACZ",
        cursor == 1 ? ">WLACZ" : " WLACZ");
}

void LcdManager::showTestowanieMenu(int cursor) {
  tresc(cursor == 0 ? ">1.TEST DSO" : " 1.TEST DSO",
        cursor == 1 ? ">2.TEST WENTYLACJI" : " 2.TEST WENTYLACJI", "");
}

void LcdManager::showTestOnOffMenu(String title, int cursor) {
  tresc(title, cursor == 0 ? ">WYLACZ" : " WYLACZ", cursor == 1 ? ">WLACZ" : " WLACZ");
}

void LcdManager::showResetConfirm(int cursor) {
  tresc("KASOWANIE PAMIECI ZD.",
        "CZY NA PEWNO?",
        cursor == 0 ? ">NIE           TAK" : " NIE          >TAK");
}
