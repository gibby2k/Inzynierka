#include "LiniaConfig.h"
#include <Preferences.h>
#include "LcdManager.h"
#include "EventLogger.h"
#include "SystemController.h"
#include "SensorManager.h"
#include <Preferences.h>
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern LcdManager lcdMgr;
extern EventLogger logger;
extern SystemController sysCtrl;

// v4.0: piny stale - WE1 = L1 = GPIO 35 (DOR-40), WE2 = L2 = GPIO 39 (DOR-40), WE3..8 = wejscia cyfrowe (transoptor)
const uint8_t PINY_STALE[MAX_WEJSC] = {35, 39, 4, 25, 26, 27, 32, 33};
static const uint8_t PINY_DOMYSLNE[MAX_WEJSC] = {35, 39, 4, 25, 26, 27, 32, 33};
bool wejscieAnalogowe(int idx) { return idx == 0 || idx == 1; }

// Starsze formaty zapisu - do migracji zapisanej konfiguracji
struct WejscieV1 { uint8_t aktywne, linia, strefaNr, nazwaIdx, czujki, blokada; char nazwa[STREFA_NAZWA_MAX + 1]; };        // 25.11 rano
struct WejscieV2 { uint8_t aktywne, pin, linia, strefaNr, nazwaIdx, czujki, blokada; char nazwa[STREFA_NAZWA_MAX + 1]; };   // 25.11 (pin)

static const char* NAZWY_STREF[] = {"BIURO", "PIWNICA", "PARTER", "I PIETRO", "II PIETRO"};
static const int   LICZBA_NAZW   = 5;
static const int   NAZWA_AUTO    = 5;   // "STREFA nn"
static const int   NAZWA_WLASNA  = 6;   // z panelu WWW

static Wejscie   we[MAX_WEJSC];
static uint16_t  wersja = 0;
static uint8_t   personel = 1;      // 1 = obecny
static Preferences pref;

// ---------------------------------------------------------------------
//  MODEL
// ---------------------------------------------------------------------
static void zapiszNvs() {
  pref.begin("sap_linie", false);
  pref.putBytes("we", we, sizeof(we));
  pref.putUShort("ver", wersja);
  pref.end();
}

void linieBegin() {
  memset(we, 0, sizeof(we));
  pref.begin("sap_linie", true);
  size_t n = pref.getBytesLength("we");
  bool migracja = false;
  if (n == sizeof(we)) pref.getBytes("we", we, sizeof(we));
  else if (n == sizeof(WejscieV1) * MAX_WEJSC) {
    // Migracja: konfiguracja bez pola "pin" -> piny domyslne, reszta bez zmian
    WejscieV1 stare[MAX_WEJSC];
    pref.getBytes("we", stare, sizeof(stare));
    for (int i = 0; i < MAX_WEJSC; i++) {
      we[i].aktywne = stare[i].aktywne; we[i].pin = PINY_DOMYSLNE[i]; we[i].linia = stare[i].linia;
      we[i].strefaNr = stare[i].strefaNr; we[i].nazwaIdx = stare[i].nazwaIdx; we[i].czujki = stare[i].czujki;
      we[i].blokada = stare[i].blokada; memcpy(we[i].nazwa, stare[i].nazwa, sizeof(we[i].nazwa));
    }
    migracja = true;
  }
  else if (n == sizeof(WejscieV2) * MAX_WEJSC) {
    // Migracja: konfiguracja bez trybu alarmu -> wszystkie linie dwustopniowe (jak dotad)
    WejscieV2 stare[MAX_WEJSC];
    pref.getBytes("we", stare, sizeof(stare));
    for (int i = 0; i < MAX_WEJSC; i++) {
      memset(&we[i], 0, sizeof(Wejscie));
      we[i].aktywne = stare[i].aktywne; we[i].pin = stare[i].pin; we[i].linia = stare[i].linia;
      we[i].strefaNr = stare[i].strefaNr; we[i].nazwaIdx = stare[i].nazwaIdx; we[i].czujki = stare[i].czujki;
      we[i].blokada = stare[i].blokada; memcpy(we[i].nazwa, stare[i].nazwa, sizeof(we[i].nazwa));
    }
    migracja = true;
  }
  personel = pref.getUChar("pers", 1);
  wersja = pref.getUShort("ver", 0);
  pref.end();
  // v4.0: piny i numery linii stale. Jednorazowa migracja starej konfiguracji (wybierane piny):
  //   wejscie, ktore mialo P35 -> WE1 (L1), wejscie z P39 -> WE2 (L2), pozostale wejscia wylaczone.
  bool wczytano = (n == sizeof(we)) || migracja;
  pref.begin("sap_linie", true); bool m4 = pref.getUChar("m4", 0); pref.end();
  if (wczytano && !m4) {
    Wejscie stare[MAX_WEJSC]; memcpy(stare, we, sizeof(we));
    memset(we, 0, sizeof(we));
    for (int i = 0; i < MAX_WEJSC; i++) { we[i].strefaNr = i + 1; we[i].nazwaIdx = NAZWA_AUTO; we[i].czujki = 1; }
    for (int i = 0; i < MAX_WEJSC; i++) {
      int cel = stare[i].pin == 35 ? 0 : stare[i].pin == 39 ? 1 : -1;
      if (cel >= 0) { we[cel] = stare[i]; Serial.printf("Linie v4.0: WE%d (P%d, L%d) -> WE%d = L%d\n", i + 1, stare[i].pin, stare[i].linia, cel + 1, cel + 1); }
      else if (stare[i].aktywne) Serial.printf("Linie v4.0: WE%d (P%d) wylaczone - wejscia cyfrowe sa teraz WE3..WE8\n", i + 1, stare[i].pin);
    }
    migracja = true;
  }
  for (int i = 0; i < MAX_WEJSC; i++) {                     // zawsze: pin i numer linii wynikaja z numeru wejscia
    if (we[i].pin != PINY_STALE[i] || we[i].linia != i + 1) { we[i].pin = PINY_STALE[i]; we[i].linia = i + 1; if (wczytano) migracja = true; }
  }
  if (migracja) { zapiszNvs(); pref.begin("sap_linie", false); pref.putUChar("m4", 1); pref.end(); Serial.println("Linie: konfiguracja przepisana do formatu v4.0 (stale piny: L1 = P35, L2 = P39)."); }

  if (n != sizeof(we) && !migracja) {
    // Pierwsze uruchomienie: L1 (DOR-40 na GPIO 35) aktywna, STREFA 1
    for (int i = 0; i < MAX_WEJSC; i++) { we[i].pin = PINY_STALE[i]; we[i].linia = i + 1; we[i].strefaNr = i + 1; we[i].nazwaIdx = NAZWA_AUTO; we[i].czujki = 1; }
    we[0].aktywne = 1;
    wersja = 1;
    zapiszNvs();
    pref.begin("sap_linie", false); pref.putUChar("m4", 1); pref.end();
    Serial.println("Linie: utworzono konfiguracje domyslna (L1 = DOR-40 na GPIO 35, STREFA 1).");
  }
  Serial.printf("Linie: KONF v%u, aktywnych linii: %d\n", wersja, liczbaAktywnych());
}

const Wejscie& wejscie(int idx) { static Wejscie pusty = {}; return (idx >= 0 && idx < MAX_WEJSC) ? we[idx] : pusty; }
int  pinWejscia(int idx)        { return (idx >= 0 && idx < MAX_WEJSC) ? we[idx].pin : -1; }
bool wejscieAktywne(int idx)    { return idx >= 0 && idx < MAX_WEJSC && we[idx].aktywne; }
int  liniaNr(int idx)           { return wejscieAktywne(idx) ? we[idx].linia : 0; }
int  strefaNr(int idx)          { return wejscieAktywne(idx) ? we[idx].strefaNr : 0; }

static String nazwaDla(const Wejscie& w) {
  if (w.nazwaIdx < LICZBA_NAZW) return NAZWY_STREF[w.nazwaIdx];
  if (w.nazwaIdx == NAZWA_WLASNA && w.nazwa[0]) return String(w.nazwa);
  return "STREFA " + String(w.strefaNr);
}
String strefaNazwa(int idx) { return (idx >= 0 && idx < MAX_WEJSC) ? nazwaDla(we[idx]) : String(""); }

String czujkaOpis(int idx) {
  if (!wejscieAktywne(idx)) return "";
  String typ = wejscieAnalogowe(idx) ? "DOR-40" : "ADR-20N";
  return we[idx].czujki > 1 ? typ + " x" + String(we[idx].czujki) : typ;
}

String miejsceLinii(int idx) {
  if (!wejscieAktywne(idx)) return "";
  String pelny = "S:" + strefaNazwa(idx) + " | L:" + String(we[idx].linia);
  if (pelny.length() <= 16) return pelny;                                  // "S:STREFA 1 | L:1"
  return "S:" + strefaNazwa(idx) + "|L:" + String(we[idx].linia);          // "S:II PIETRO|L:2"
}

int liczbaAktywnych() { int n = 0; for (int i = 0; i < MAX_WEJSC; i++) if (we[i].aktywne) n++; return n; }
int liczbaBlokad()    { int n = 0; for (int i = 0; i < MAX_WEJSC; i++) if (we[i].aktywne && we[i].blokada) n++; return n; }
bool liniaZablokowana(int idx) { return wejscieAktywne(idx) && we[idx].blokada; }
void ustawBlokade(int idx, bool b) { if (idx < 0 || idx >= MAX_WEJSC) return; we[idx].blokada = b; zapiszNvs(); }
uint16_t konfigWersja() { return wersja; }
bool liniaJednostopniowa(int idx) { return wejscieAktywne(idx) && we[idx].jednostopniowy; }
bool personelObecny() { return personel != 0; }
void ustawPersonel(bool obecny) {
  personel = obecny ? 1 : 0;
  pref.begin("sap_linie", false); pref.putUChar("pers", personel); pref.end();
}

// ---------------------------------------------------------------------
//  EKRAN LISTY (LCD 20x4 + panel WWW)
//  LCD: wiersz 0 = zegar, wiersze 1-3 = ekran listy. Panel WWW dostaje
//  te same pozycje (e.w) co dotad - teksty pod 16 znakow sie nie zmieniaja.
// ---------------------------------------------------------------------
EkranListy ekranListy;

// Pozycja listy na LCD (19 znakow po znaku kursora); tekst dluzszy niz miejsce plynie
static String pozycjaLcd(const EkranListy& e, int k, int szer) {
  String t = e.w[k];
  if (k == e.przewijana && e.pelny.length() > 0) {
    if ((int)e.pelny.length() <= szer) t = e.pelny;            // na 20x4 zwykle miesci sie w calosci
    else {                                                       // tekst plynie: "... --- "
      String petla = e.pelny + " --- ";
      int p = (millis() / 400) % petla.length();
      t = (petla + petla).substring(p, p + szer);
    }
  }
  return String(k == e.kursor ? (e.edycja ? "*" : ">") : " ") + lcdRozwin(t, szer);
}

void rysujEkranListy() {
  EkranListy& e = ekranListy;
  const int SZER = LCD_COLS - 1;
  if (e.n == 0) { lcdMgr.showRows(e.tytul, e.stopka); return; }
  if (e.pytanie) {                                     // "ZAPISAC KONF.?" / ">TAK      NIE"
    lcdMgr.showRows(lcdRozwin(e.tytul), String(e.kursor == 0 ? ">TAK" : " TAK") + "         " + (e.kursor == 1 ? ">NIE" : " NIE"), e.stopka);
    return;
  }
  // Naglowek ("BLOKADA LINII:") w 1. wierszu tresci, pod nim 2 pozycje z kursorem;
  // zwykla lista - 3 pozycje. Kursor w dolnym wierszu okna (jak w menu).
  int okno = e.naglowek ? LCD_TRESC - 1 : LCD_TRESC;
  int gora = e.kursor - (okno - 1);
  if (gora > e.n - okno) gora = e.n - okno;
  if (gora < 0) gora = 0;
  String r[LCD_TRESC];
  int start = 0;
  if (e.naglowek) { r[0] = lcdRozwin(e.tytul); start = 1; }
  for (int i = 0; i < okno; i++) {
    int k = gora + i;
    r[start + i] = (k < e.n) ? pozycjaLcd(e, k, SZER) : String("");
  }
  lcdMgr.showRows(r[0], r[1], r[2]);
}

uint32_t ekranListySkrot() {
  EkranListy& e = ekranListy;
  uint32_t h = 2166136261u;                                   // FNV-1a z tytulu, pozycji i stanu
  auto dodaj = [&](const String& s) { const char* c = s.c_str(); while (*c) { h ^= (uint8_t)*c++; h *= 16777619u; } h ^= 0xFF; h *= 16777619u; };
  dodaj(e.tytul); dodaj(e.stopka);
  for (int i = 0; i < e.n; i++) dodaj(e.w[i]);
  h ^= (uint32_t)(e.kursor * 7 + e.n * 131 + (e.edycja ? 1000 : 0) + (e.pytanie ? 3000 : 0) + (e.naglowek ? 7000 : 0));
  return h;
}

static void jsonTekst(String& out, const String& s) {
  for (unsigned i = 0; i < s.length(); i++) { char c = s.c_str()[i]; if (c == '"' || c == '\\') out += '\\'; out += c; }
}
int ekranListyJson(char* buf, int size) {
  EkranListy& e = ekranListy;
  String j = "\"t\":\""; jsonTekst(j, e.tytul); j += "\",\"c\":" + String(e.kursor) + ",\"ed\":" + String(e.edycja ? 1 : 0) + ",\"f\":\"";
  jsonTekst(j, e.stopka); j += "\",\"w\":[";
  for (int i = 0; i < e.n; i++) { if (i) j += ","; j += "\""; jsonTekst(j, e.w[i]); j += "\""; }
  j += "]";
  return snprintf(buf, size, "%s", j.c_str());
}

static String dwieCyfry(int v) { return v < 10 ? "0" + String(v) : String(v); }

// ---------------------------------------------------------------------
//  MENU KONFIGURACJA (P3): wejscia/linie + czasy T1/T2
//  Wszystkie zmiany trafiaja do KOPII ROBOCZEJ. Zapis do pamieci (nowa wersja
//  KONF vN) dopiero przy wyjsciu z KONFIGURACJI po odpowiedzi "ZAPISAC KONF.? TAK".
//  Strzalki: 2 = w gore / poprzednia wartosc, 8 = w dol / nastepna wartosc.
// ---------------------------------------------------------------------
extern uint16_t timeT1, timeT2;

enum KmPoziom { KM_LISTA = 0, KM_WEJSCIA, KM_WEJSCIE, KM_PYT_KONF, KM_PYT_WE };
static KmPoziom kmPoziom = KM_LISTA;
static Wejscie  rob[MAX_WEJSC];        // kopia robocza wejsc
static uint16_t robT1, robT2;          // kopia robocza czasow
static bool     kmZmiany = false;      // cokolwiek zmienione w kopii roboczej
static int      kmKursorListy = 0, kmKursorWejsc = 0;
static int      wmWejscie = 0;         // edytowane wejscie
static Wejscie  wmKopia;               // edytowane wejscie (przed zatwierdzeniem)
static Wejscie  wmPrzedEdycja;         // wartosc pola przed zmiana (C = anuluj zmiane pola)
static uint16_t kmPrzedEdycjaT = 0;

static void ustawPytanie(const String& pytanie, int kursor) {
  EkranListy& e = ekranListy;
  e.tytul = pytanie; e.n = 2; e.w[0] = "TAK"; e.w[1] = "NIE"; e.kursor = kursor; e.edycja = false;
  e.pytanie = true; e.przewijana = -1; e.naglowek = false; e.stopka = "2/8=WYBOR #=OK";
  rysujEkranListy();
}

static void kmLista(int kursor, bool edycja) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = "KONFIGURACJA" + String(kmZmiany ? " *" : "") + " v" + String(wersja);
  e.n = 3; e.kursor = kursor; e.edycja = edycja;
  e.w[0] = "1.WEJSCIA/LINIE";
  e.w[1] = "2.CZAS T1: " + String(robT1) + "s";
  e.w[2] = "3.CZAS T2: " + String(robT2) + "s";
  e.stopka = edycja ? "#=OK C=ANULUJ" : "#=WYBIERZ C=WYJDZ";
  kmKursorListy = kursor;
  rysujEkranListy();
}

static void kmListaWejsc(int kursor) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = "WEJSCIA/LINIE"; e.n = MAX_WEJSC; e.kursor = kursor; e.edycja = false;
  e.stopka = "#=WYBIERZ C=WROC";
  for (int i = 0; i < MAX_WEJSC; i++) {
    String s = "L" + String(i + 1) + (wejscieAnalogowe(i) ? " DOR " : " WE  ");   // v4.0: L1/L2 = DOR-40, L3..8 = wejscia cyfrowe
    if (rob[i].aktywne) s += "S" + dwieCyfry(rob[i].strefaNr) + " x" + String(rob[i].czujki);
    else s += "WYL.";
    e.w[i] = s;
  }
  kmKursorWejsc = kursor;
  rysujEkranListy();
}

enum { POLE_AKTYWNE = 0, POLE_STREFA, POLE_NAZWA, POLE_CZUJKI, POLE_TRYB, POLA };   // v4.0: bez PIN i LINIA (stale)

static bool wmZmienione() { return memcmp(&wmKopia, &rob[wmWejscie], sizeof(Wejscie)) != 0; }

static void kmEdycjaWejscia(int kursor, bool edycja) {
  EkranListy& e = ekranListy;
  const Wejscie& w = wmKopia;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = "LINIA L" + String(wmWejscie + 1) + (wejscieAnalogowe(wmWejscie) ? " DOR" : "") + (wmZmienione() ? " *" : "");
  e.n = POLA; e.kursor = kursor; e.edycja = edycja;
  e.w[POLE_AKTYWNE] = String("AKTYWNE: ") + (w.aktywne ? "TAK" : "NIE");
  e.w[POLE_STREFA]  = "STREFA NR: " + dwieCyfry(w.strefaNr);
  e.w[POLE_NAZWA]   = "NAZWA:" + nazwaDla(w);
  e.w[POLE_CZUJKI]  = "CZUJEK: " + dwieCyfry(w.czujki);
  e.w[POLE_TRYB]    = w.jednostopniowy ? "ALARM: 1-STOPN." : "ALARM: 2-STOPN.";
  e.stopka = edycja ? "#=OK C=ANULUJ" : "#=EDYTUJ C=WROC";
  rysujEkranListy();
}

// krok: +1 = nastepna wartosc (klawisz 8, w dol), -1 = poprzednia (klawisz 2, w gore)
static void wmZmienPole(int pole, int krok) {
  Wejscie& w = wmKopia;
  switch (pole) {
    case POLE_AKTYWNE: w.aktywne = !w.aktywne; break;
    case POLE_STREFA:  w.strefaNr = (w.strefaNr + krok + 99         - 1) % 99         + 1; break;   // 1..99
    case POLE_NAZWA: { int ile = (w.nazwa[0] ? 7 : 6); w.nazwaIdx = (w.nazwaIdx + krok + ile) % ile; break; }
    case POLE_TRYB:    w.jednostopniowy = !w.jednostopniowy; break;
    case POLE_CZUJKI:  w.czujki   = (w.czujki   + krok + CZUJEK_MAX - 1) % CZUJEK_MAX + 1; break;   // 1..32
  }
}

// Zatwierdzenie wejscia do kopii roboczej (v4.0: pin i linia stale - nie ma czego sprawdzac)
static bool wmZatwierdz() {
  rob[wmWejscie] = wmKopia;
  kmZmiany = true;
  return true;
}

// Zapis calej konfiguracji: wejscia + T1/T2 -> NVS, nowa wersja KONF
static void kmZapiszWszystko() {
  extern Preferences configPrefs;
  String co = "";
  for (int i = 0; i < MAX_WEJSC; i++) {
    Wejscie n = rob[i];
    n.blokada = (we[i].blokada && n.aktywne) ? 1 : 0;      // blokada to stan eksploatacyjny, nie konfiguracja;
    if (memcmp(&n, &we[i], sizeof(Wejscie)) != 0) co += "W" + String(i + 1);   // wylaczone wejscie traci blokade
    we[i] = n;
  }
  if (robT1 != timeT1) co += String(co.length() ? " " : "") + "T1";
  if (robT2 != timeT2) co += String(co.length() ? " " : "") + "T2";
  timeT1 = robT1; timeT2 = robT2;
  configPrefs.putUShort("t1", timeT1); configPrefs.putUShort("t2", timeT2);
  wersja++;
  zapiszNvs();
  initSensors();
  logger.addEvent("KONFIG. v" + String(wersja), co.length() ? co : String("ZAPIS"));   // np. "KONFIG. v5 | W1W2 T1"
  kmZmiany = false;
  sysCtrl.showPopup("ZAPISANO", "KONF v" + String(wersja));
}

static void kmOdrzucWszystko() {
  memcpy(rob, we, sizeof(we)); robT1 = timeT1; robT2 = timeT2; kmZmiany = false;
}

void konfigMenuStart() {
  kmOdrzucWszystko();                 // zawsze od aktualnej konfiguracji
  kmPoziom = KM_LISTA;
  kmLista(0, false);
}

void konfigMenuAnuluj() {             // alarm / wyjscie awaryjne: niezapisane zmiany porzucone
  kmOdrzucWszystko(); kmPoziom = KM_LISTA; ekranListy.edycja = false; ekranListy.pytanie = false;
}

bool konfigMenuKlawisz(char key) {
  EkranListy& e = ekranListy;
  bool gora = (key == '2'), dol = (key == '8');

  switch (kmPoziom) {
    // --- lista KONFIGURACJI ---
    case KM_LISTA:
      if (e.edycja) {                                   // edycja T1 / T2 (krok 5 s, 10..300 s)
        uint16_t& t = (e.kursor == 1) ? robT1 : robT2;
        if (dol && t < 300) t += 5;
        else if (gora && t > 10) t -= 5;
        else if (key == '#') { if (t != (e.kursor == 1 ? timeT1 : timeT2)) kmZmiany = true; kmLista(e.kursor, false); return true; }
        else if (key == 'C') { t = kmPrzedEdycjaT; kmLista(e.kursor, false); return true; }
        kmLista(e.kursor, true);
        return true;
      }
      if (gora && e.kursor > 0) kmLista(e.kursor - 1, false);
      else if (dol && e.kursor < 2) kmLista(e.kursor + 1, false);
      else if (key == '#' && e.kursor == 0) { kmPoziom = KM_WEJSCIA; kmListaWejsc(kmKursorWejsc); }
      else if (key == '#') { kmPrzedEdycjaT = (e.kursor == 1) ? robT1 : robT2; kmLista(e.kursor, true); }
      else if (key == 'C') {
        if (!kmZmiany) return false;                    // nic nie zmieniono - zwykle wyjscie
        kmPoziom = KM_PYT_KONF; ustawPytanie("ZAPISAC KONF.?", 0);
      }
      return true;

    // --- lista wejsc ---
    case KM_WEJSCIA:
      if (gora && e.kursor > 0) kmListaWejsc(e.kursor - 1);
      else if (dol && e.kursor < MAX_WEJSC - 1) kmListaWejsc(e.kursor + 1);
      else if (key == '#') {
        wmWejscie = e.kursor; wmKopia = rob[wmWejscie];
        if (wmKopia.strefaNr < 1) wmKopia.strefaNr = 1;
        if (wmKopia.czujki < 1) wmKopia.czujki = 1;
        kmPoziom = KM_WEJSCIE; kmEdycjaWejscia(0, false);
      }
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(0, false); }
      return true;

    // --- edycja wejscia ---
    case KM_WEJSCIE:
      if (e.edycja) {
        if (dol)  { wmZmienPole(e.kursor, +1); kmEdycjaWejscia(e.kursor, true); }
        else if (gora) { wmZmienPole(e.kursor, -1); kmEdycjaWejscia(e.kursor, true); }
        else if (key == '#') kmEdycjaWejscia(e.kursor, false);
        else if (key == 'C') { wmKopia = wmPrzedEdycja; kmEdycjaWejscia(e.kursor, false); }
        return true;
      }
      if (gora && e.kursor > 0) kmEdycjaWejscia(e.kursor - 1, false);
      else if (dol && e.kursor < POLA - 1) kmEdycjaWejscia(e.kursor + 1, false);
      else if (key == '#') { wmPrzedEdycja = wmKopia; kmEdycjaWejscia(e.kursor, true); }
      else if (key == 'C') {
        if (!wmZmienione()) { kmPoziom = KM_WEJSCIA; kmListaWejsc(wmWejscie); }
        else { kmPoziom = KM_PYT_WE; ustawPytanie("ZATWIERDZIC L" + String(wmWejscie + 1) + "?", 0); }
      }
      return true;

    // --- pytanie: zatwierdzic zmiany wejscia (w kopii roboczej)? ---
    case KM_PYT_WE:
      if (gora || dol || key == '4' || key == '6') ustawPytanie(e.tytul, e.kursor ? 0 : 1);
      else if (key == 'C') { kmPoziom = KM_WEJSCIE; kmEdycjaWejscia(0, false); }
      else if (key == '#') {
        if (e.kursor == 0) { if (!wmZatwierdz()) return true; }        // blad -> zostajemy w edycji
        kmPoziom = KM_WEJSCIA; kmListaWejsc(wmWejscie);
      }
      return true;

    // --- pytanie: zapisac cala konfiguracje? ---
    case KM_PYT_KONF:
      if (gora || dol || key == '4' || key == '6') ustawPytanie(e.tytul, e.kursor ? 0 : 1);
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(kmKursorListy, false); }
      else if (key == '#') {
        if (e.kursor == 0) kmZapiszWszystko();
        else { kmOdrzucWszystko(); sysCtrl.showPopup("ZMIANY", "ODRZUCONE"); }
        kmPoziom = KM_LISTA; e.pytanie = false; e.przewijana = -1;
        return false;                                                   // wyjscie z KONFIGURACJI
      }
      return true;
  }
  return true;
}

// ---------------------------------------------------------------------
//  MENU BLOKOWANIE: lista aktywnych linii, # przelacza blokade
// ---------------------------------------------------------------------
static int bmIdx[MAX_WEJSC];   // pozycja listy -> numer wejscia

static void bmLista(int kursor) {
  EkranListy& e = ekranListy;
  e.tytul = "BLOKADA LINII:"; e.n = 0; e.edycja = false; e.pytanie = false; e.przewijana = -1; e.naglowek = true; e.stopka = "#=ZMIEN C=WROC";
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!we[i].aktywne) continue;
    String s = "L" + String(we[i].linia) + " " + nazwaDla(we[i]).substring(0, 8);
    while (s.length() < 12) s += " ";
    s += we[i].blokada ? "TAK" : "NIE";
    bmIdx[e.n] = i; e.w[e.n++] = s;
  }
  e.kursor = (kursor < e.n) ? kursor : 0;
  if (e.n == 0) { e.tytul = "BLOKADA LINII:"; e.stopka = "BRAK AKT. LINII"; e.naglowek = false; }
  rysujEkranListy();
}

void blokowanieMenuStart() { bmLista(0); }

bool blokowanieMenuKlawisz(char key) {
  EkranListy& e = ekranListy;
  if (key == 'C') return false;
  if (e.n == 0) return true;
  if (key == '2' && e.kursor > 0) bmLista(e.kursor - 1);
  else if (key == '8' && e.kursor < e.n - 1) bmLista(e.kursor + 1);
  else if (key == '#') {
    int i = bmIdx[e.kursor];
    bool nowa = !we[i].blokada;
    ustawBlokade(i, nowa);
    if (!nowa) resetSensorLatches();               // po odblokowaniu linia od nowa w dozorze
    logger.addEvent("BLOKADA L" + String(we[i].linia), nowa ? "ON" : "OFF");
    sysCtrl.showPopup("BLOKADA L" + String(we[i].linia), nowa ? "AKTYWNA" : "NIEAKTYWNA");
    bmLista(e.kursor);
  }
  return true;
}
