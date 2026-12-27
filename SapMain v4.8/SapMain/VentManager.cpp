#include "VentManager.h"
#include <Preferences.h>
#include "Config.h"
#include "SystemState.h"
#include "SapLog.h"          // Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemState currentState;
extern int liczbaUsterekWy();               // SapMain.ino: liczba usterek (linie, wejscia, DSO, zasilanie)

static const uint8_t PINY_WY[LICZBA_WY] = { PIN_RELAY_FAN, PIN_RELAY_FAN2, PIN_PK4 };   // PK2, PK3, PK4
static const char* const FUNKCJE[FW_LICZBA]  = { "WENTYLACJA", "SYGNALIZATOR", "TRANSMISJA AL.", "DRZWI POZAROWE", "INNE", "WLASNA" };
static const char* const KRYTERIA[KW_LICZBA] = { "AL. II ST.", "AL. I ST.", "USTERKA", "AL. LUB USTERKA", "TEST" };

// Skroty na LCD: "FUNKCJA:" + 11 znakow i "KRYTERIUM:" + 9 znakow mieszcza sie w 19 znakach (bez przewijania)
static const char* const FUNKCJE_LCD[FW_LICZBA]  = { "WENTYLACJA", "SYGNALIZAT.", "TRANSM. AL.", "DRZWI POZ.", "INNE", "WLASNA" };
static const char* const KRYTERIA_LCD[KW_LICZBA] = { "AL.II ST.", "AL.I ST.", "USTERKA", "AL./UST.", "TEST" };

static Wyjscie wy[LICZBA_WY];
static bool stan[LICZBA_WY] = {false}, test[LICZBA_WY] = {false};
static bool pozarTeraz = false;
static Preferences pref;

const char* funkcjaNazwa(uint8_t f)   { return FUNKCJE[f % FW_LICZBA]; }
const char* kryteriumNazwa(uint8_t k) { return KRYTERIA[k % KW_LICZBA]; }
const char* kryteriumLcd(uint8_t k) { return KRYTERIA_LCD[k % KW_LICZBA]; }
String wyjscieOpisLcd(const Wyjscie& w) {
  if (w.funkcja == FW_WLASNA && w.nazwa[0]) return String(w.nazwa);
  return String(FUNKCJE_LCD[w.funkcja % FW_LICZBA]);
}
String wyjscieOpis(const Wyjscie& w) {
  if (w.funkcja == FW_WLASNA && w.nazwa[0]) return String(w.nazwa);
  return String(funkcjaNazwa(w.funkcja));
}

static void zapisz() { pref.begin("sap_wy", false); pref.putBytes("wy2", wy, sizeof(wy)); pref.end(); }

void initVent() {
  // Moduly przekaznikow ze zworka na HIGH (H): stan LOW = przekaznik wylaczony
  for (int k = 0; k < LICZBA_WY; k++) { pinMode(PINY_WY[k], OUTPUT); digitalWrite(PINY_WY[k], LOW); stan[k] = test[k] = false; }
  pref.begin("sap_wy", true);
  memset(wy, 0, sizeof(wy));
  bool jest = pref.getBytesLength("wy2") == sizeof(wy);
  if (jest) pref.getBytes("wy2", wy, sizeof(wy));
  bool stary = false;
  if (!jest && pref.getBytesLength("wy") == 3 * LICZBA_WY) {     // migracja z 4.1.6-pre (3 bajty na wyjscie)
    uint8_t b[3 * LICZBA_WY]; pref.getBytes("wy", b, sizeof(b));
    for (int k = 0; k < LICZBA_WY; k++) { wy[k].aktywne = b[3 * k]; wy[k].funkcja = b[3 * k + 1] % FW_LICZBA; wy[k].kryterium = b[3 * k + 2] % KW_LICZBA; }
    jest = stary = true;
  }
  pref.end();
  for (int k = 0; k < LICZBA_WY; k++) wy[k].nazwa[WY_NAZWA_MAX] = 0;
  if (stary) zapisz();
  if (!jest) {                                   // domyslnie jak dotad: PK2, PK3 = wentylacja od alarmu II st., PK4 wolny
    wy[0] = { 1, FW_WENTYLACJA, KW_ALARM2, "" };
    wy[1] = { 1, FW_WENTYLACJA, KW_ALARM2, "" };
    wy[2] = { 0, FW_INNE, KW_TEST, "" };
    zapisz();
  }
  for (int k = 0; k < LICZBA_WY; k++)
    Serial.printf("Wyjscia: PK%d (GPIO %d) %s, %s, kryterium: %s\n", k + 2, PINY_WY[k], wy[k].aktywne ? "AKTYWNE" : "WYL.",
                  wyjscieOpis(wy[k]).c_str(), kryteriumNazwa(wy[k].kryterium));
}

static bool kryteriumSpelnione(const Wyjscie& w) {
  bool al2 = pozarTeraz || currentState == STATE_FIRE_ALARM;
  bool al1 = al2 || currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION;
  switch (w.kryterium) {
    case KW_ALARM2: return al2;
    case KW_ALARM1: return al1;
    case KW_USTERKA: return liczbaUsterekWy() > 0;
    case KW_ALARM_USTERKA: return al1 || liczbaUsterekWy() > 0;
    default: return false;                       // TYLKO TEST
  }
}

static void ustaw(int k, bool on) {
  if (on == stan[k]) return;
  stan[k] = on;
  digitalWrite(PINY_WY[k], on ? HIGH : LOW);
  Serial.printf("Wyjscia: PK%d (%s) %s%s\n", k + 2, wyjscieOpis(wy[k]).c_str(), on ? "ON" : "OFF", test[k] ? " (TEST)" : "");
}

void wyjsciaTick() {
  if (currentState != STATE_FIRE_ALARM) pozarTeraz = false;   // po zmianie stanu decyduje juz stan centrali
  for (int k = 0; k < LICZBA_WY; k++) ustaw(k, test[k] || (wy[k].aktywne && kryteriumSpelnione(wy[k])));
}

void wyjsciaPozar() {                            // alarm II st.: sterowania od razu, zanim zmieni sie stan centrali
  pozarTeraz = true;
  for (int k = 0; k < LICZBA_WY; k++) ustaw(k, test[k] || (wy[k].aktywne && kryteriumSpelnione(wy[k])));
}

const Wyjscie& wyjscieKonf(int k) { return wy[(k >= 0 && k < LICZBA_WY) ? k : 0]; }
void wyjscieUstawKonf(int k, const Wyjscie& w) { if (k < 0 || k >= LICZBA_WY) return; wy[k] = w; zapisz(); }
bool wyjscieStan(int k) { return k >= 0 && k < LICZBA_WY && stan[k]; }
void wyjscieTest(int k, bool on) { if (k < 0 || k >= LICZBA_WY) return; test[k] = on; wyjsciaTick(); }
bool wyjscieWTescie(int k) { return k >= 0 && k < LICZBA_WY && test[k]; }
void wyjsciaTestKoniec() { for (int k = 0; k < LICZBA_WY; k++) test[k] = false; wyjsciaTick(); }

bool ventAktywny() { for (int k = 0; k < LICZBA_WY; k++) if (stan[k] && wy[k].funkcja == FW_WENTYLACJA) return true; return false; }
bool vent1Aktywny() { return stan[0]; }
bool vent2Aktywny() { return stan[1]; }
