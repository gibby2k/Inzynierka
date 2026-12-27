#include "LiniaConfig.h"
#include "VentManager.h"
#include "SystemState.h"
extern SystemState currentState;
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

// v4.1.5: L1 = GPIO 35, L2 = GPIO 39 (linie dozorowe); WE2..WE8 = IN2..IN8 modulu transoptorow
const uint8_t PINY_STALE[MAX_WEJSC] = {35, 39, 25, 26, 27, 32, 33, 14, 4};   // L1 L2 WE2..WE8
bool wejscieAnalogowe(int idx) { return jestLinia(idx); }

// Starszy format zapisu (v4.0-4.1.3: 8 wejsc, WE1/WE2 = linie, WE3..WE8 = GPIO 4, 25, 26, 27, 32, 33)
struct WejscieV3 { uint8_t aktywne, pin, linia, strefaNr, nazwaIdx, czujki, blokada; char nazwa[STREFA_NAZWA_MAX + 1]; uint8_t jednostopniowy; };
static const int V3_WEJSC = 8;

static const char* NAZWY_STREF[] = {"BIURO", "PIWNICA", "PARTER", "I PIETRO", "II PIETRO"};
static const int   LICZBA_NAZW   = 5;
static const int   NAZWA_AUTO    = 5;   // "STREFA nn"
static const int   NAZWA_WLASNA  = 6;   // wpisana z klawiatury
static const int   NAZWA_WPISZ   = 7;   // pozycja listy "WPISZ NAZWE..." (nie jest zapisywana)

// Typy wejsc: krotka nazwa (lista, LCD) i pelna (pamiec zdarzen, panel WWW)
static const char* const TYP_KROTKO[TW_LICZBA] = {"CZUJKA POZ.", "PRZYCISK ROP", "CZUJKA AUTON.", "LINIA ZEWN.", "SYGN.USTERKI", "SYGN.TECHN.", "INNE"};
static const char* const TYP_PELNY[TW_LICZBA]  = {"CZUJKA POZAROWA", "PRZYCISK ROP", "CZUJKA AUTONOM.", "LINIA DOZOROWA ZEWN.", "SYGNAL USTERKI", "SYGNAL TECHNICZNY", "INNE"};
static bool typAlarmowy(uint8_t t) { return t == TW_CZUJKA || t == TW_ROP || t == TW_AUTONOM || t == TW_LINIA; }

static Wejscie   we[MAX_WEJSC];
static uint16_t  wersja = 0;
static uint8_t   personel = 1;      // 1 = obecny
static Preferences pref;

// ---------------------------------------------------------------------
//  MODEL
// ---------------------------------------------------------------------
static void zapiszNvs() {
  pref.begin("sap_linie", false);
  pref.putBytes("we6", we, sizeof(we));
  pref.putUShort("ver", wersja);
  pref.end();
}

// Numer porzadkowy do JSON wizualizacji: L1 = 1, L2 = 2, WEn = n + 2 (jak w 4.1.4 - rzut budynku bez zmian)
static uint8_t numerPorz(int i) { return jestLinia(i) ? i + 1 : weNr(i) + 2; }

static void domyslne() {
  memset(we, 0, sizeof(we));
  for (int i = 0; i < MAX_WEJSC; i++) {
    we[i].pin = PINY_STALE[i]; we[i].linia = numerPorz(i); we[i].strefaNr = i + 1;
    we[i].nazwaIdx = NAZWA_AUTO; we[i].czujki = 1; we[i].typ = TW_CZUJKA;
  }
}

static void kopiujStare(Wejscie& w, const WejscieV3& st) {
  w.aktywne = st.aktywne; w.strefaNr = st.strefaNr ? st.strefaNr : w.strefaNr;
  w.nazwaIdx = st.nazwaIdx; w.czujki = st.czujki ? st.czujki : 1; w.blokada = st.blokada;
  memcpy(w.nazwa, st.nazwa, sizeof(w.nazwa)); w.jednostopniowy = st.jednostopniowy;
}

void linieBegin() {
  domyslne();
  pref.begin("sap_linie", true);
  size_t n6 = pref.getBytesLength("we6");
  size_t n5 = pref.getBytesLength("we5");
  size_t n3 = pref.getBytesLength("we");
  bool wczytano = false, migracja = false;
  if (n6 == sizeof(we)) { pref.getBytes("we6", we, sizeof(we)); wczytano = true; }
  else if (n5 == sizeof(Wejscie) * 10) {
    // Migracja z 4.1.4 (L1, L2, WE1..WE8 na GPIO 25, 26, 27, 32, 33, 14, -, 4):
    // te same piny dostaja numery WE2..WE7, WE8 zostaje WE8 (GPIO 4); WE7 z 4.1.4 nie mial pinu - pomijany
    Wejscie st[10];
    pref.getBytes("we5", st, sizeof(st));
    const int cel[10] = {0, 1, 2, 3, 4, 5, 6, 7, -1, 8};
    for (int i = 0; i < 10; i++) if (cel[i] >= 0) we[cel[i]] = st[i];
    wczytano = migracja = true;
  }
  else if (n3 == sizeof(WejscieV3) * V3_WEJSC) {
    // Migracja z 4.1.3: linie bez zmian; stare WE3 (GPIO 4, ADR-20N) -> WE8 (GPIO 4);
    // stare WE4..WE8 (GPIO 25, 26, 27, 32, 33) -> WE2..WE6 (te same piny)
    WejscieV3 st[V3_WEJSC];
    pref.getBytes("we", st, sizeof(st));
    const int cel[V3_WEJSC] = {0, 1, 8, 2, 3, 4, 5, 6};
    for (int i = 0; i < V3_WEJSC; i++) {
      kopiujStare(we[cel[i]], st[i]);
      we[cel[i]].typ = (cel[i] == 8) ? TW_AUTONOM : TW_CZUJKA;
    }
    wczytano = migracja = true;
  }
  personel = pref.getUChar("pers", 1);
  wersja = pref.getUShort("ver", 0);
  pref.end();
  for (int i = 0; i < MAX_WEJSC; i++) {                     // pin i numer zawsze wynikaja z indeksu
    we[i].pin = PINY_STALE[i]; we[i].linia = numerPorz(i);
    if (we[i].typ >= TW_LICZBA) we[i].typ = TW_CZUJKA;
    if (we[i].nazwaIdx > NAZWA_WLASNA || (we[i].nazwaIdx == NAZWA_WLASNA && !we[i].nazwa[0])) we[i].nazwaIdx = NAZWA_AUTO;
  }
  if (migracja) { zapiszNvs(); Serial.println("Linie: konfiguracja przepisana do formatu 4.1.5 (L1-L2 + WE2-WE8, ADR-20N = WE8 na GPIO 4)."); }
  if (!wczytano) {
    we[0].aktywne = 1;                                      // pierwsze uruchomienie: L1 aktywna, STREFA 1
    wersja = 1;
    zapiszNvs();
    Serial.println("Linie: utworzono konfiguracje domyslna (L1 na GPIO 35, STREFA 1).");
  }
  Serial.printf("Linie: KONF v%u, aktywnych linii i wejsc: %d\n", wersja, liczbaAktywnych());
}

const Wejscie& wejscie(int idx) { static Wejscie pusty = {}; return (idx >= 0 && idx < MAX_WEJSC) ? we[idx] : pusty; }
int  pinWejscia(int idx)        { return (idx >= 0 && idx < MAX_WEJSC && we[idx].pin != PIN_BRAK) ? we[idx].pin : -1; }
bool wejscieAktywne(int idx)    { return idx >= 0 && idx < MAX_WEJSC && we[idx].aktywne && we[idx].pin != PIN_BRAK; }
int  liniaNr(int idx)           { return wejscieAktywne(idx) ? we[idx].linia : 0; }
int  strefaNr(int idx)          { return wejscieAktywne(idx) ? we[idx].strefaNr : 0; }
String oznWejscia(int idx) {
  if (idx < 0 || idx >= MAX_WEJSC) return "";
  return jestLinia(idx) ? "L" + String(idx + 1) : "WE" + String(weNr(idx));
}
bool wejscieAlarmowe(int idx)   { return wejscieAktywne(idx) && (jestLinia(idx) || typAlarmowy(we[idx].typ)); }
bool wejscieUsterkowe(int idx)  { return wejscieAktywne(idx) && !jestLinia(idx) && we[idx].typ == TW_USTERKA; }

static String nazwaDla(const Wejscie& w) {
  if (w.nazwaIdx < LICZBA_NAZW) return NAZWY_STREF[w.nazwaIdx];
  if (w.nazwaIdx == NAZWA_WLASNA && w.nazwa[0]) return String(w.nazwa);
  if (w.nazwaIdx == NAZWA_WPISZ) return "WPISZ NAZWE...";
  return "STREFA " + String(w.strefaNr);
}
String strefaNazwa(int idx) { return (idx >= 0 && idx < MAX_WEJSC) ? nazwaDla(we[idx]) : String(""); }

String typNazwa(int idx) {
  if (idx < 0 || idx >= MAX_WEJSC) return "";
  return jestLinia(idx) ? String("LINIA DOZOROWA") : String(TYP_PELNY[we[idx].typ % TW_LICZBA]);
}

String czujkaOpis(int idx) {
  if (!wejscieAktywne(idx)) return "";
  if (jestLinia(idx)) return "CZUJKI x" + String(we[idx].czujki);   // bez typu czujki - linia przyjmie kazda zgodna
  return TYP_KROTKO[we[idx].typ % TW_LICZBA];
}

String miejsceLinii(int idx) {
  if (!wejscieAktywne(idx)) return "";
  String nr = jestLinia(idx) ? "L:" + String(idx + 1) : "WE:" + String(weNr(idx));
  String pelny = "S:" + strefaNazwa(idx) + " | " + nr;
  if (pelny.length() <= 16) return pelny;                                  // "S:STREFA 1 | L:1"
  return "S:" + strefaNazwa(idx) + "|" + nr;                               // "S:II PIETRO|WE:8"
}

int liczbaAktywnych() { int n = 0; for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i)) n++; return n; }
int liczbaBlokad()    { int n = 0; for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && we[i].blokada) n++; return n; }
bool liniaZablokowana(int idx) { return wejscieAktywne(idx) && we[idx].blokada; }
void ustawBlokade(int idx, bool b) { if (idx < 0 || idx >= MAX_WEJSC) return; we[idx].blokada = b; zapiszNvs(); }
uint16_t konfigWersja() { return wersja; }
bool liniaJednostopniowa(int idx) {
  if (!wejscieAktywne(idx)) return false;
  return we[idx].jednostopniowy;
}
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
//  MENU KONFIGURACJA (P3): linie dozorowe, wejscia, czasy T1/T2
//  Wszystkie zmiany trafiaja do KOPII ROBOCZEJ. Zapis do pamieci (nowa wersja
//  KONF vN) dopiero przy wyjsciu z KONFIGURACJI po odpowiedzi "ZAPISAC KONF.? TAK".
//  Strzalki: 2 = w gore / poprzednia wartosc, 8 = w dol / nastepna wartosc.
//  v4.1.4: linie i wejscia osobno, typ wejscia, T1/T2 w jednym oknie (krok 1 s,
//  4/6 = 10 s), nazwa strefy wpisywana z klawiatury (multi-tap jak w telefonie).
// ---------------------------------------------------------------------
extern uint16_t timeT1, timeT2;

// Zakres czasow wg PKN-CEN/TS 54-14, B.8: potwierdzenie (T1) do 2 min, calosc rozpoznania do 10 min
static const uint16_t T1_MAX = 120;
static const uint16_t T12_MAX = 600;

enum KmPoziom { KM_LISTA = 0, KM_LINIE, KM_WEJSCIA, KM_EDYCJA, KM_CZASY, KM_TEKST, KM_PYT_KONF, KM_PYT_WE, KM_WYJSCIA, KM_WY_EDYCJA, KM_PYT_WY };
static Wyjscie robWy[LICZBA_WY];     // v4.1.6: kopia robocza wyjsc PK2..PK4
static int wyKursor = 0, wyEdytowane = 0;
static Wyjscie wyKopia, wyPrzed;
static KmPoziom kmPoziom = KM_LISTA;
static Wejscie  rob[MAX_WEJSC];        // kopia robocza wejsc
static uint16_t robT1, robT2;          // kopia robocza czasow
static bool     kmZmiany = false;      // cokolwiek zmienione w kopii roboczej
static int      kmKursorListy = 0, kmKursorLinii = 0, kmKursorWe = 0;
static int      wmWejscie = 0;         // edytowane wejscie (indeks 0..9)
static Wejscie  wmKopia;               // edytowane wejscie (przed zatwierdzeniem)
static Wejscie  wmPrzedEdycja;         // wartosc pola przed zmiana (C = anuluj zmiane pola)
static uint16_t czPrzedT1 = 0, czPrzedT2 = 0;

static void ustawPytanie(const String& pytanie, int kursor) {
  EkranListy& e = ekranListy;
  e.tytul = pytanie; e.n = 2; e.w[0] = "TAK"; e.w[1] = "NIE"; e.kursor = kursor; e.edycja = false;
  e.pytanie = true; e.przewijana = -1; e.naglowek = false; e.stopka = "";
  rysujEkranListy();
}

static void kmLista(int kursor) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = "KONFIGURACJA" + String(kmZmiany ? " *" : "") + " v" + String(wersja);
  e.n = 4; e.kursor = kursor; e.edycja = false;
  e.w[0] = "1.LINIE DOZOROWE";
  e.w[1] = "2.WEJSCIA WE2-WE8";
  e.w[2] = "3.WYJSCIA PK2-PK4";
  e.w[3] = "4.T1/T2: " + String(robT1) + "/" + String(robT2) + " s";
  e.stopka = "";
  kmKursorListy = kursor;
  rysujEkranListy();
}

// Lista linii (L1, L2) albo wejsc (WE1..WE8)
static void kmListaWe(bool linie, int kursor) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false; e.edycja = false; e.stopka = "";
  int od = linie ? 0 : LICZBA_LINII, ile = linie ? LICZBA_LINII : LICZBA_WE;
  e.tytul = linie ? "LINIE DOZOROWE" : "WEJSCIA (TRANSOPTOR)";
  e.n = ile; e.kursor = kursor;
  for (int k = 0; k < ile; k++) {
    int i = od + k; const Wejscie& w = rob[i];
    String s = oznWejscia(i) + " ";
    if (w.pin == PIN_BRAK) s += "NIEPODLACZONE";
    else if (!w.aktywne) s += "WYL.";
    else if (linie) s += "S" + dwieCyfry(w.strefaNr) + " " + nazwaDla(w).substring(0, 8) + " x" + String(w.czujki);
    else s += String(TYP_KROTKO[w.typ % TW_LICZBA]);
    e.w[k] = s;
  }
  if (linie) kmKursorLinii = kursor; else kmKursorWe = kursor;
  rysujEkranListy();
}

// Pola edycji zalezne od rodzaju: linia - wszystkie; wejscie alarmowe - bez liczby czujek;
// wejscie usterki / techniczne / inne - tylko aktywne, typ, strefa i nazwa (do opisu w pamieci zdarzen)
enum Pole { P_AKTYWNE = 0, P_TYP, P_STREFA, P_NAZWA, P_CZUJKI, P_TRYB };
static int polaIle = 0;
static Pole pola[6];
static void ustalPola() {
  polaIle = 0;
  pola[polaIle++] = P_AKTYWNE;
  if (!jestLinia(wmWejscie)) pola[polaIle++] = P_TYP;
  pola[polaIle++] = P_STREFA;
  pola[polaIle++] = P_NAZWA;
  if (jestLinia(wmWejscie)) pola[polaIle++] = P_CZUJKI;
  if (jestLinia(wmWejscie) || typAlarmowy(wmKopia.typ)) pola[polaIle++] = P_TRYB;
}

static bool wmZmienione() { return memcmp(&wmKopia, &rob[wmWejscie], sizeof(Wejscie)) != 0; }

static void kmEdycja(int kursor, bool edycja) {
  EkranListy& e = ekranListy;
  const Wejscie& w = wmKopia;
  ustalPola();
  if (kursor >= polaIle) kursor = polaIle - 1;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = (jestLinia(wmWejscie) ? "LINIA " : "WEJSCIE ") + oznWejscia(wmWejscie) + (wmZmienione() ? " *" : "");
  e.n = polaIle; e.kursor = kursor; e.edycja = edycja;
  for (int k = 0; k < polaIle; k++) {
    switch (pola[k]) {
      case P_AKTYWNE: e.w[k] = String(jestLinia(wmWejscie) ? "AKTYWNA: " : "AKTYWNE: ") + (w.aktywne ? "TAK" : "NIE"); break;
      case P_TYP:     e.w[k] = "TYP:" + String(TYP_KROTKO[w.typ % TW_LICZBA]); break;
      case P_STREFA:  e.w[k] = "STREFA NR: " + dwieCyfry(w.strefaNr); break;
      case P_NAZWA:   e.w[k] = "NAZWA:" + nazwaDla(w); break;
      case P_CZUJKI:  e.w[k] = "CZUJEK: " + dwieCyfry(w.czujki); break;
      case P_TRYB:
        e.w[k] = w.jednostopniowy ? "ALARM: 1-STOPNIOWY" : "ALARM: 2-STOPNIOWY";   // v4.1.8: takze ROP
        break;
    }
  }
  e.stopka = edycja ? "#=OK C=ANULUJ" : "";
  rysujEkranListy();
}

// krok: +1 = nastepna wartosc (klawisz 8), -1 = poprzednia (klawisz 2)
static void wmZmienPole(Pole pole, int krok) {
  Wejscie& w = wmKopia;
  switch (pole) {
    case P_AKTYWNE: w.aktywne = !w.aktywne; break;
    case P_TYP:     w.typ = (w.typ + krok + TW_LICZBA) % TW_LICZBA; break;
    case P_STREFA:  w.strefaNr = (w.strefaNr + krok + 99 - 1) % 99 + 1; break;              // 1..99
    case P_NAZWA: {                                                                          // lista + wlasna + WPISZ
      int ile = w.nazwa[0] ? 8 : 7;
      int pos = w.nazwaIdx;
      if (!w.nazwa[0] && pos == NAZWA_WPISZ) pos = 6;                                       // bez wlasnej: 0..5, 6 = WPISZ
      pos = (pos + krok + ile) % ile;
      w.nazwaIdx = (!w.nazwa[0] && pos == 6) ? NAZWA_WPISZ : pos;
      break;
    }
    case P_TRYB:    w.jednostopniowy = !w.jednostopniowy; break;
    case P_CZUJKI:  w.czujki = (w.czujki + krok + CZUJEK_MAX - 1) % CZUJEK_MAX + 1; break;  // 1..32
  }
}

// ---- wpisywanie nazwy strefy z klawiatury (v4.1.5: kolowrotek znakow) ----
// 2/8 = poprzedni / nastepny znak na pozycji kursora (A..Z, 0..9, spacja, znowu A),
// 4/6 = kursor w lewo / w prawo (w prawo za ostatnim znakiem dopisuje nowa litere),
// C = usun znak pod kursorem (na pustym polu - rezygnacja), # = zapisz, D = anuluj.
static const char ZNAKI[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
static const int  ZNAKI_ILE = sizeof(ZNAKI) - 1;
static String txBufor;
static int    txPoz = 0;
static bool   txWyjscie = false;     // v4.1.6: true = nazwa wyjscia PKn, false = nazwa strefy
static int    txMax() { return txWyjscie ? WY_NAZWA_MAX : STREFA_NAZWA_MAX; }

static int znakIdx(char c) { const char* p = strchr(ZNAKI, c); return p ? (int)(p - ZNAKI) : 0; }

static void txRysuj() {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false; e.edycja = true;
  e.tytul = txWyjscie ? "NAZWA WYJSCIA PK" + String(wyEdytowane + 2) + ":" : String("NAZWA STREFY:");
  String kursor = ""; for (int i = 0; i < txPoz + 1; i++) kursor += " ";
  kursor += "^";
  lcdMgr.showRows(e.tytul, ">" + txBufor, kursor);
  e.w[0] = txBufor.substring(0, txPoz) + "[" + String(txBufor.charAt(txPoz)) + "]" + txBufor.substring(txPoz + 1);   // panel WWW
  e.n = 1; e.kursor = 0;
  e.stopka = "2/8=ZNAK 4/6=POZ. #=OK";
}

static void txStart() {
  txWyjscie = false;
  txBufor = (wmKopia.nazwaIdx == NAZWA_WLASNA && wmKopia.nazwa[0]) ? String(wmKopia.nazwa) : String("A");   // edycja wlasnej nazwy
  txPoz = txBufor.length() - 1;
  kmPoziom = KM_TEKST; txRysuj();
}

void konfigMenuTick() {}

static bool txKlawiszWcisniety(char key) {     // false = koniec wpisywania (powrot do edycji)
  if (key == '2' || key == '8') {
    int k = (znakIdx(txBufor.charAt(txPoz)) + (key == '8' ? 1 : ZNAKI_ILE - 1)) % ZNAKI_ILE;
    txBufor.setCharAt(txPoz, ZNAKI[k]);
  }
  else if (key == '6') {
    if (txPoz < (int)txBufor.length() - 1) txPoz++;
    else if ((int)txBufor.length() < txMax()) { txBufor += 'A'; txPoz++; }
  }
  else if (key == '4') { if (txPoz > 0) txPoz--; }
  else if (key == 'C') {
    if (txBufor.length() <= 1) return false;                   // ostatni znak: C = rezygnacja
    txBufor.remove(txPoz, 1);
    if (txPoz >= (int)txBufor.length()) txPoz = txBufor.length() - 1;
  }
  else if (key == '#') {
    txBufor.trim();
    if (txWyjscie) {
      if (txBufor.length()) { memset(wyKopia.nazwa, 0, sizeof(wyKopia.nazwa)); strncpy(wyKopia.nazwa, txBufor.c_str(), WY_NAZWA_MAX); }
      return false;
    }
    if (txBufor.length()) {
      memset(wmKopia.nazwa, 0, sizeof(wmKopia.nazwa));
      strncpy(wmKopia.nazwa, txBufor.c_str(), STREFA_NAZWA_MAX);
      wmKopia.nazwaIdx = NAZWA_WLASNA;
    }
    return false;
  }
  else if (key == 'D') return false;
  txRysuj();
  return true;
}

// ---- czasy T1/T2 w jednym oknie ----
static void kmCzasy(int kursor, bool edycja) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  e.tytul = "CZASY ALARMOWANIA"; e.n = 3; e.kursor = kursor; e.edycja = edycja;
  e.w[0] = "T1 POTWIERDZ.: " + String(robT1) + "s";
  e.w[1] = "T2 ROZPOZNAN.: " + String(robT2) + "s";
  e.w[2] = "T1+T2 MAX " + String(T12_MAX) + " s";
  e.stopka = edycja ? "2/8=1s 4/6=10s #=OK" : "";
  rysujEkranListy();
}

static void czasZmien(int kursor, int krok) {
  if (kursor == 0) {
    int t = (int)robT1 + krok; if (t < 0) t = 0; if (t > T1_MAX) t = T1_MAX; robT1 = t;
    if (robT1 + robT2 > T12_MAX) robT2 = T12_MAX - robT1;
  } else {
    int t = (int)robT2 + krok; if (t < 0) t = 0; if (t > T12_MAX - robT1) t = T12_MAX - robT1; robT2 = t;
  }
}

// ---- v4.1.6: wyjscia PK2..PK4 (PK1 kasuje czujki - bez konfiguracji) ----
static void kmListaWy(int kursor) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false; e.edycja = false; e.stopka = "";
  e.tytul = "WYJSCIA PK2-PK4"; e.n = LICZBA_WY; e.kursor = kursor;
  for (int k = 0; k < LICZBA_WY; k++)
    e.w[k] = "PK" + String(k + 2) + " " + (robWy[k].aktywne ? wyjscieOpisLcd(robWy[k]) : String("WYL."));
  wyKursor = kursor;
  rysujEkranListy();
}
static void kmEdycjaWy(int kursor, bool edycja) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false;
  bool zm = memcmp(&wyKopia, &robWy[wyEdytowane], sizeof(Wyjscie)) != 0;
  e.tytul = "WYJSCIE PK" + String(wyEdytowane + 2) + (zm ? " *" : "");
  e.n = 3; e.kursor = kursor; e.edycja = edycja;
  e.w[0] = String("AKTYWNE: ") + (wyKopia.aktywne ? "TAK" : "NIE");
  e.w[1] = "FUNKCJA:" + wyjscieOpisLcd(wyKopia);
  e.w[2] = "KRYTERIUM:" + String(kryteriumLcd(wyKopia.kryterium));   // skroty - wiersze nie przewijaja sie
  e.stopka = edycja ? (kursor == 1 && wyKopia.funkcja == FW_WLASNA ? "#=WPISZ NAZWE" : "#=OK C=ANULUJ") : "";
  rysujEkranListy();
}
static void wyZmien(int pole, int krok) {
  if (pole == 0) wyKopia.aktywne = !wyKopia.aktywne;
  else if (pole == 1) wyKopia.funkcja = (wyKopia.funkcja + krok + FW_LICZBA) % FW_LICZBA;
  else wyKopia.kryterium = (wyKopia.kryterium + krok + KW_LICZBA) % KW_LICZBA;
}

// Zatwierdzenie wejscia do kopii roboczej
static bool wmZatwierdz() {
  if (wmKopia.nazwaIdx == NAZWA_WPISZ) wmKopia.nazwaIdx = NAZWA_AUTO;   // "WPISZ" bez wpisu = nazwa automatyczna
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
    if (memcmp(&n, &we[i], sizeof(Wejscie)) != 0) co += oznWejscia(i).substring(0, 1) + String(jestLinia(i) ? i + 1 : weNr(i));
    we[i] = n;
  }
  for (int k = 0; k < LICZBA_WY; k++)
    if (memcmp(&robWy[k], &wyjscieKonf(k), sizeof(Wyjscie)) != 0) { co += "P" + String(k + 2); wyjscieUstawKonf(k, robWy[k]); }
  if (robT1 != timeT1 || robT2 != timeT2) co += String(co.length() ? " " : "") + "T1T2";
  timeT1 = robT1; timeT2 = robT2;
  configPrefs.putUShort("t1", timeT1); configPrefs.putUShort("t2", timeT2);
  wersja++;
  zapiszNvs();
  initSensors();
  logger.addEvent("KONFIG. v" + String(wersja), co.length() ? co.substring(0, 16) : String("ZAPIS"));   // np. "L1W8 T1T2"
  kmZmiany = false;
  sysCtrl.showPopup("ZAPISANO", "KONF v" + String(wersja));
}

static void kmOdrzucWszystko() {
  memcpy(rob, we, sizeof(we)); robT1 = timeT1; robT2 = timeT2; kmZmiany = false;
  for (int k = 0; k < LICZBA_WY; k++) robWy[k] = wyjscieKonf(k);
  if (robT1 > T1_MAX) robT1 = T1_MAX;
  if (robT1 + robT2 > T12_MAX) robT2 = T12_MAX - robT1;
}

void konfigMenuStart() {
  kmOdrzucWszystko();                 // zawsze od aktualnej konfiguracji
  kmPoziom = KM_LISTA;
  kmLista(0);
}

void konfigMenuAnuluj() {             // alarm / wyjscie awaryjne: niezapisane zmiany porzucone
  kmOdrzucWszystko(); kmPoziom = KM_LISTA; ekranListy.edycja = false; ekranListy.pytanie = false;
}

static bool kmNaLiscieLinii() { return jestLinia(wmWejscie); }
static void kmWrocDoListy() {
  kmPoziom = kmNaLiscieLinii() ? KM_LINIE : KM_WEJSCIA;
  kmListaWe(kmNaLiscieLinii(), kmNaLiscieLinii() ? wmWejscie : wmWejscie - LICZBA_LINII);
}

bool konfigMenuKlawisz(char key) {
  EkranListy& e = ekranListy;
  bool gora = (key == '2'), dol = (key == '8');

  switch (kmPoziom) {
    // --- lista KONFIGURACJI ---
    case KM_LISTA:
      if (gora && e.kursor > 0) kmLista(e.kursor - 1);
      else if (dol && e.kursor < 3) kmLista(e.kursor + 1);
      else if (key == '#' && e.kursor == 0) { kmPoziom = KM_LINIE; kmListaWe(true, kmKursorLinii); }
      else if (key == '#' && e.kursor == 1) { kmPoziom = KM_WEJSCIA; kmListaWe(false, kmKursorWe); }
      else if (key == '#' && e.kursor == 2) { kmPoziom = KM_WYJSCIA; kmListaWy(wyKursor); }
      else if (key == '#') { kmPoziom = KM_CZASY; kmCzasy(0, false); }
      else if (key == 'C') {
        if (!kmZmiany) return false;                    // nic nie zmieniono - zwykle wyjscie
        kmPoziom = KM_PYT_KONF; ustawPytanie("ZAPISAC KONF.?", 0);
      }
      return true;

    // --- lista linii / wejsc ---
    case KM_LINIE:
    case KM_WEJSCIA: {
      bool linie = (kmPoziom == KM_LINIE);
      if (gora && e.kursor > 0) kmListaWe(linie, e.kursor - 1);
      else if (dol && e.kursor < e.n - 1) kmListaWe(linie, e.kursor + 1);
      else if (key == '#') {
        int idx = (linie ? 0 : LICZBA_LINII) + e.kursor;
        if (rob[idx].pin == PIN_BRAK) { sysCtrl.showPopup(oznWejscia(idx), "BRAK PINU ESP32"); kmListaWe(linie, e.kursor); return true; }
        wmWejscie = idx; wmKopia = rob[wmWejscie];
        if (wmKopia.strefaNr < 1) wmKopia.strefaNr = 1;
        if (wmKopia.czujki < 1) wmKopia.czujki = 1;
        kmPoziom = KM_EDYCJA; kmEdycja(0, false);
      }
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(linie ? 0 : 1); }
      return true;
    }

    // --- edycja linii / wejscia ---
    case KM_EDYCJA:
      if (e.edycja) {
        Pole p = pola[e.kursor];
        if (dol)  { wmZmienPole(p, +1); kmEdycja(e.kursor, true); }
        else if (gora) { wmZmienPole(p, -1); kmEdycja(e.kursor, true); }
        else if (key == '#') {
          if (p == P_NAZWA && wmKopia.nazwaIdx == NAZWA_WPISZ) { txStart(); return true; }
          kmEdycja(e.kursor, false);
        }
        else if (key == 'C') { wmKopia = wmPrzedEdycja; kmEdycja(e.kursor, false); }
        return true;
      }
      if (gora && e.kursor > 0) kmEdycja(e.kursor - 1, false);
      else if (dol && e.kursor < polaIle - 1) kmEdycja(e.kursor + 1, false);
      else if (key == '#') { wmPrzedEdycja = wmKopia; kmEdycja(e.kursor, true); }
      else if (key == 'C') {
        if (!wmZmienione()) kmWrocDoListy();
        else { kmPoziom = KM_PYT_WE; ustawPytanie("ZATWIERDZIC " + oznWejscia(wmWejscie) + "?", 0); }
      }
      return true;

    // --- wpisywanie nazwy ---
    case KM_TEKST:
      if (!txKlawiszWcisniety(key)) {
        if (txWyjscie) {                                     // powrot do edycji wyjscia
          if (wyKopia.funkcja == FW_WLASNA && !wyKopia.nazwa[0]) wyKopia = wyPrzed;   // bez nazwy - poprzednia funkcja
          txWyjscie = false; kmPoziom = KM_WY_EDYCJA; kmEdycjaWy(1, false); return true;
        }
        if (wmKopia.nazwaIdx == NAZWA_WPISZ) wmKopia.nazwaIdx = wmPrzedEdycja.nazwaIdx;   // bez wpisu - poprzednia nazwa
        kmPoziom = KM_EDYCJA;
        int k = 0; for (int i = 0; i < polaIle; i++) if (pola[i] == P_NAZWA) k = i;
        kmEdycja(k, false);
      }
      return true;

    // --- czasy T1/T2 ---
    case KM_CZASY:
      if (e.edycja) {
        if (dol) czasZmien(e.kursor, +1);
        else if (gora) czasZmien(e.kursor, -1);
        else if (key == '6') czasZmien(e.kursor, +10);
        else if (key == '4') czasZmien(e.kursor, -10);
        else if (key == '#') { if (robT1 != timeT1 || robT2 != timeT2) kmZmiany = true; kmCzasy(e.kursor, false); return true; }
        else if (key == 'C') { robT1 = czPrzedT1; robT2 = czPrzedT2; kmCzasy(e.kursor, false); return true; }
        kmCzasy(e.kursor, true);
        return true;
      }
      if (gora && e.kursor > 0) kmCzasy(0, false);
      else if (dol && e.kursor < 1) kmCzasy(1, false);
      else if (key == '#') { czPrzedT1 = robT1; czPrzedT2 = robT2; kmCzasy(e.kursor, true); }
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(3); }
      return true;

    // --- v4.1.6: lista wyjsc ---
    case KM_WYJSCIA:
      if (gora && e.kursor > 0) kmListaWy(e.kursor - 1);
      else if (dol && e.kursor < LICZBA_WY - 1) kmListaWy(e.kursor + 1);
      else if (key == '#') { wyEdytowane = e.kursor; wyKopia = robWy[wyEdytowane]; kmPoziom = KM_WY_EDYCJA; kmEdycjaWy(0, false); }
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(2); }
      return true;

    // --- v4.1.6: edycja wyjscia ---
    case KM_WY_EDYCJA:
      if (e.edycja) {
        if (dol) { wyZmien(e.kursor, +1); kmEdycjaWy(e.kursor, true); }
        else if (gora) { wyZmien(e.kursor, -1); kmEdycjaWy(e.kursor, true); }
        else if (key == '#') {
          if (e.kursor == 1 && wyKopia.funkcja == FW_WLASNA) {       // WLASNA -> wpisanie nazwy kolowrotkiem
            txWyjscie = true; txBufor = wyKopia.nazwa[0] ? String(wyKopia.nazwa) : String("A");
            txPoz = txBufor.length() - 1; kmPoziom = KM_TEKST; txRysuj();
          } else kmEdycjaWy(e.kursor, false);
        }
        else if (key == 'C') { wyKopia = wyPrzed; kmEdycjaWy(e.kursor, false); }
        return true;
      }
      if (gora && e.kursor > 0) kmEdycjaWy(e.kursor - 1, false);
      else if (dol && e.kursor < 2) kmEdycjaWy(e.kursor + 1, false);
      else if (key == '#') { wyPrzed = wyKopia; kmEdycjaWy(e.kursor, true); }
      else if (key == 'C') {
        if (memcmp(&wyKopia, &robWy[wyEdytowane], sizeof(Wyjscie)) == 0) { kmPoziom = KM_WYJSCIA; kmListaWy(wyEdytowane); }
        else { kmPoziom = KM_PYT_WY; ustawPytanie("ZATWIERDZIC PK" + String(wyEdytowane + 2) + "?", 0); }
      }
      return true;

    case KM_PYT_WY:
      if (gora || dol || key == '4' || key == '6') ustawPytanie(e.tytul, e.kursor ? 0 : 1);
      else if (key == 'C') { kmPoziom = KM_WY_EDYCJA; kmEdycjaWy(0, false); }
      else if (key == '#') {
        if (e.kursor == 0) { robWy[wyEdytowane] = wyKopia; kmZmiany = true; }
        kmPoziom = KM_WYJSCIA; kmListaWy(wyEdytowane);
      }
      return true;

    // --- pytanie: zatwierdzic zmiany wejscia (w kopii roboczej)? ---
    case KM_PYT_WE:
      if (gora || dol || key == '4' || key == '6') ustawPytanie(e.tytul, e.kursor ? 0 : 1);
      else if (key == 'C') { kmPoziom = KM_EDYCJA; kmEdycja(0, false); }
      else if (key == '#') {
        if (e.kursor == 0) { if (!wmZatwierdz()) return true; }
        kmWrocDoListy();
      }
      return true;

    // --- pytanie: zapisac cala konfiguracje? ---
    case KM_PYT_KONF:
      if (gora || dol || key == '4' || key == '6') ustawPytanie(e.tytul, e.kursor ? 0 : 1);
      else if (key == 'C') { kmPoziom = KM_LISTA; kmLista(kmKursorListy); }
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
  e.tytul = "BLOKADA LINII:"; e.n = 0; e.edycja = false; e.pytanie = false; e.przewijana = -1; e.naglowek = true; e.stopka = "";
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!wejscieAktywne(i)) continue;
    String s = oznWejscia(i) + " " + nazwaDla(we[i]).substring(0, 8);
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
    logger.addEvent("BLOKADA " + oznWejscia(i), nowa ? "ON" : "OFF");
    sysCtrl.showPopup("BLOKADA " + oznWejscia(i), nowa ? "AKTYWNA" : "NIEAKTYWNA");
    bmLista(e.kursor);
  }
  return true;
}
