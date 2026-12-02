#include "EkranGlowny.h"
#include "SensorManager.h"
#include "LiniaConfig.h"
#include "SystemController.h"
#include "EventLogger.h"
#include "SapNetwork.h"
#include "DsoManager.h"
#include <WiFi.h>
#include "Testy.h"

extern SystemController sysCtrl;
extern EventLogger logger;
extern SapNetworkManager netMgr;

enum { EG_STAN = 0, EG_PERSONEL, EG_USTERKI, EG_BLOKADY, EG_TESTY, EG_POZYCJI };
enum { WIDOK_GLOWNY = 0, WIDOK_USTERKI, WIDOK_BLOKADY, WIDOK_TESTY, WIDOK_PERSONEL };

static int  kursor = EG_STAN;            // widok startowy: ">P1 | CZUWANIE" / " PERSONEL OBECNY"
static int  widok = WIDOK_GLOWNY;
static int  kursorListy = 0;
static int  cel = -1;                    // pozycja do wykonania po zalogowaniu
static unsigned long ostatniKlawisz = 0;

// ---------------------------------------------------------------------
//  Zrodla list
// ---------------------------------------------------------------------
static int listaUsterek(String* out) {   // usterki wykrywane dzis; nadzor linii i zasilania - etap 4
  int n = 0;
  if (WiFi.status() != WL_CONNECTED)  out[n++] = "BRAK SIECI WIFI";
  else if (!netMgr.isMqttConnected()) out[n++] = "BRAK POL.BROKERA";
  if (isDsoStuck())                   out[n++] = "AWARIA DSO";
  for (int i = 0; i < MAX_WEJSC; i++) {                                                   // v2.9: linia DOR-40
    if (liniaZwarta(i))    out[n++] = "ZWARCIE L" + String(liniaNr(i));
    if (liniaPrzerwana(i)) out[n++] = "PRZERWA L" + String(liniaNr(i));
  }
  return n;
}
static int listaBlokad(String* out) {
  int n = 0;
  for (int i = 0; i < MAX_WEJSC; i++) if (liniaZablokowana(i)) out[n++] = "L" + String(liniaNr(i)) + " " + strefaNazwa(i);
  return n;
}
static int listaTestowEG(String* out) { return listaTestow(out, 10); }   // DSO, VENT, strefy w tescie

int liczbaUsterek() { String t[8]; return listaUsterek(t); }
int liczbaTestow()  { return liczbaTestowAktywnych(); }

// ---------------------------------------------------------------------
//  Rysowanie
// ---------------------------------------------------------------------
// "USTERKI:" + liczba wyrownana do prawej (15 znakow + kursor = 16)
static String wPrawo(const char* et, int v) {
  String s = et, n = String(v);
  while (s.length() + n.length() < 15) s += " ";
  return s + n;
}

void egRysuj() {
  extern AccessManager accessMgr;
  EkranListy& e = ekranListy;
  e.edycja = false; e.pytanie = false;
  if (widok == WIDOK_GLOWNY) {
    e.naglowek = false;
    e.tytul = "STAN SYSTEMU";
    e.n = EG_POZYCJI; e.kursor = kursor;
    e.w[EG_STAN]     = "P" + String((int)accessMgr.getLevel()) + " | CZUWANIE";
    e.w[EG_PERSONEL] = personelObecny() ? "PERSONEL OBECNY" : "PERS. NIEOBECNY";   // panel WWW (16 znakow)
    e.przewijana = EG_PERSONEL;                                                   // LCD: pelny tekst plynie
    e.pelny = personelObecny() ? "PERSONEL OBECNY" : "PERSONEL NIEOBECNY";
    e.w[EG_USTERKI]  = wPrawo("USTERKI:", liczbaUsterek());       // liczba przy prawej krawedzi
    e.w[EG_BLOKADY]  = wPrawo("BLOKOWANIA:", liczbaBlokad());
    e.w[EG_TESTY]    = wPrawo("TESTY:", liczbaTestow());
    e.stopka = "2/8 #=WYBIERZ";
    rysujEkranListy();
    return;
  }
  e.przewijana = -1;
  if (widok == WIDOK_PERSONEL) {                     // wybor: >OBECNY / NIEOBECNY
    e.naglowek = false; e.tytul = "PERSONEL"; e.n = 2; e.kursor = kursorListy;
    e.w[0] = "OBECNY"; e.w[1] = "NIEOBECNY"; e.stopka = "#=WYBIERZ C=WROC";
    rysujEkranListy();
    return;
  }
  String w[10]; int n = 0; String nazwa, pusto1, pusto2;
  if (widok == WIDOK_USTERKI) { n = listaUsterek(w); nazwa = "USTERKI"; pusto1 = "BRAK USTEREK"; }
  if (widok == WIDOK_BLOKADY) { n = listaBlokad(w);  nazwa = "BLOKOWANIA"; pusto1 = "BRAK BLOKOWAN"; }
  if (widok == WIDOK_TESTY)   { n = listaTestowEG(w); nazwa = "TESTY"; pusto1 = "BRAK TESTOW"; }
  if (kursorListy >= n) kursorListy = n > 0 ? n - 1 : 0;
  e.n = n; e.kursor = kursorListy;
  for (int i = 0; i < n; i++) e.w[i] = w[i];
  if (n == 0) { e.naglowek = false; e.tytul = pusto1; e.stopka = "W SYSTEMIE!"; }   // "BRAK USTEREK" / "W SYSTEMIE!"
  else        { e.naglowek = true;  e.tytul = nazwa + " (" + String(n) + "):"; e.stopka = "2/8 C=WROC"; }
  rysujEkranListy();
}

int egSkrot() {
  return widok * 10000 + kursor * 1000 + kursorListy * 100 + liczbaUsterek() + liczbaBlokad() * 3 + liczbaTestow() * 11 + (personelObecny() ? 0 : 7);
}

// ---------------------------------------------------------------------
//  Akcje
// ---------------------------------------------------------------------
static void wykonaj(int poz) {
  if (poz == EG_PERSONEL) { widok = WIDOK_PERSONEL; kursorListy = personelObecny() ? 0 : 1; }   // kursor na aktualnym
  else if (poz == EG_USTERKI) { widok = WIDOK_USTERKI; kursorListy = 0; }
  else if (poz == EG_BLOKADY) { widok = WIDOK_BLOKADY; kursorListy = 0; }
  else if (poz == EG_TESTY)   { widok = WIDOK_TESTY;   kursorListy = 0; }
  egRysuj();
}

bool egKlawisz(char key, int poziom) {
  ostatniKlawisz = millis();
  if (widok == WIDOK_PERSONEL) {                     // wybor personelu
    if (key == '2' || key == '8') kursorListy = kursorListy ? 0 : 1;
    else if (key == 'C') widok = WIDOK_GLOWNY;
    else if (key == '#') {
      bool nowy = (kursorListy == 0);
      widok = WIDOK_GLOWNY;
      if (nowy != personelObecny()) {
        ustawPersonel(nowy);
        logger.addEvent("PERSONEL", nowy ? "OBECNY" : "NIEOBECNY");
        sysCtrl.showPopup("PERSONEL", nowy ? "OBECNY" : "NIEOBECNY", 2000);
      }
    }
    egRysuj();
    return false;
  }
  if (widok != WIDOK_GLOWNY) {                       // podglad listy
    if (key == '2' && kursorListy > 0) kursorListy--;
    else if (key == '8' && kursorListy < ekranListy.n - 1) kursorListy++;
    else if (key == 'C' || key == '#') widok = WIDOK_GLOWNY;
    egRysuj();
    return false;
  }
  if (key == '2' && kursor > 0) kursor--;
  else if (key == '8' && kursor < EG_POZYCJI - 1) kursor++;
  else if (key == 'C') kursor = EG_STAN;
  else if (key == '#') {
    if (kursor == EG_STAN) {
      if (poziom >= 3) return false;                 // P3 = najwyzszy poziom, nic do zrobienia
      cel = -1; return true;                         // logowanie (podniesienie poziomu)
    }
    if (poziom < 2) { cel = kursor; return true; }   // wymagany P2 -> logowanie, potem akcja
    wykonaj(kursor);
    return false;
  }
  egRysuj();
  return false;
}

void egPoLogowaniu(int poziom) {
  int c = cel; cel = -1;
  if (c > 0 && poziom >= 2) wykonaj(c);
}

void egAnuluj() { widok = WIDOK_GLOWNY; kursor = EG_STAN; kursorListy = 0; cel = -1; }

void egPetla() {
  if (millis() - ostatniKlawisz > 30000UL && (widok != WIDOK_GLOWNY || kursor != EG_STAN)) {
    widok = WIDOK_GLOWNY; kursor = EG_STAN; kursorListy = 0;
  }
}
