#include "EkranGlowny.h"
#include "Config.h"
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
#define MAX_USTEREK 32
static bool zasilUst = false;            // v4.1.7: szyna 12 V poza norma (z opoznieniem 5 s)
bool zasilanieUsterka() { return zasilUst; }

static int listaUsterek(String* out, int max = MAX_USTEREK) {
  int n = 0;
  #define DODAJ(x) do { if (n < max) out[n++] = (x); } while (0)
  if (WiFi.status() != WL_CONNECTED)  DODAJ("BRAK SIECI WIFI");
  else if (!netMgr.isMqttConnected()) DODAJ("BRAK POL.BROKERA");
  if (zasilUst)                       DODAJ("ZASILANIE 12V");
  if (!szynaMierzona())               DODAJ("USZK. POM. SZYNY"); // v4.4: nazwa (dawniej POMIAR SZYNY), przyjete 12,7 V
  if (dsoAwaria())                    DODAJ("AWARIA DSO");
  for (int i = 0; i < MAX_WEJSC; i++) {                                                   // v2.9: linia DOR-40
    if (liniaZwarta(i))    DODAJ("ZWARCIE " + oznWejscia(i));
    if (liniaPrzerwana(i)) DODAJ("PRZERWA " + oznWejscia(i));
    if (wejscieWUsterce(i)) DODAJ("USTERKA " + oznWejscia(i));
  }
  #undef DODAJ
  return n;
}

// ---- v4.1.7: potwierdzanie usterek ----
static String potw[MAX_USTEREK];
static int potwN = 0;
static bool naLiscie(const String& x, const String* t, int n) { for (int i = 0; i < n; i++) if (t[i] == x) return true; return false; }

static bool niepotwStan = false;           // liczone co 0,5 s w usterkiTick (dioda czyta co 50 ms)
static int  ileUstStan = 0;
bool usterkaNiepotwierdzona() { return niepotwStan; }
int  liczbaUsterekLed() { return ileUstStan; }
bool usterkiPotwierdz() {
  String t[MAX_USTEREK]; int n = listaUsterek(t);
  bool nowe = false;
  for (int i = 0; i < n; i++) if (!naLiscie(t[i], potw, potwN)) nowe = true;
  if (!nowe) return false;
  for (int i = 0; i < n; i++) potw[i] = t[i];
  potwN = n; niepotwStan = false;
  logger.addEvent("USTERKI POTW.", String(n));
  Serial.printf("Usterki: potwierdzono %d\n", n);
  return true;
}
void usterkiTick() {
  static unsigned long ost = 0, odKiedy = 0;
  unsigned long now = millis();
  if (now - ost < 500) return;
  ost = now;
  // Zasilanie: napiecie szyny poza norma dluzej niz 5 s (bez pomiaru szyny - zawsze w normie)
  bool poza = false;
  if (szynaMierzona()) { float u = napiecieSzyny(); poza = (u > ZASIL_ZANIK_V && u < ZASIL_MIN_V) || u > ZASIL_MAX_V; }
  if (poza != zasilUst) {
    if (!odKiedy) odKiedy = now;
    if (now - odKiedy >= 5000) {
      zasilUst = poza; odKiedy = 0;
      logger.addEvent(poza ? "USTERKA ZASIL." : "ZASIL. W NORMIE", String(napiecieSzyny(), 2) + "V");
    }
  } else odKiedy = 0;
  // Usterka, ktora ustapila, traci potwierdzenie - gdy wroci, dioda znow miga
  String t[MAX_USTEREK]; int n = listaUsterek(t);
  int k = 0;
  for (int i = 0; i < potwN; i++) if (naLiscie(potw[i], t, n)) potw[k++] = potw[i];
  potwN = k;
  ileUstStan = n;
  niepotwStan = false;
  for (int i = 0; i < n; i++) if (!naLiscie(t[i], potw, potwN)) { niepotwStan = true; break; }
}
static int listaBlokad(String* out) {
  int n = 0;
  for (int i = 0; i < MAX_WEJSC; i++) if (liniaZablokowana(i)) out[n++] = oznWejscia(i) + " " + strefaNazwa(i);
  return n;
}
static int listaTestowEG(String* out) { return listaTestow(out, 10); }   // DSO, VENT, strefy w tescie

int liczbaUsterek() { String t[MAX_USTEREK]; return listaUsterek(t); }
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
    e.stopka = "";
    rysujEkranListy();
    return;
  }
  e.przewijana = -1;
  if (widok == WIDOK_PERSONEL) {                     // wybor: >OBECNY / NIEOBECNY
    e.naglowek = false; e.tytul = "PERSONEL"; e.n = 2; e.kursor = kursorListy;
    e.w[0] = "OBECNY"; e.w[1] = "NIEOBECNY"; e.stopka = "";
    rysujEkranListy();
    return;
  }
  String w[10]; int n = 0; String nazwa, pusto1, pusto2;
  if (widok == WIDOK_USTERKI) { n = listaUsterek(w, 10); nazwa = "USTERKI"; pusto1 = "BRAK USTEREK"; }
  if (widok == WIDOK_BLOKADY) { n = listaBlokad(w);  nazwa = "BLOKOWANIA"; pusto1 = "BRAK BLOKOWAN"; }
  if (widok == WIDOK_TESTY)   { n = listaTestowEG(w); nazwa = "TESTY"; pusto1 = "BRAK TESTOW"; }
  if (kursorListy >= n) kursorListy = n > 0 ? n - 1 : 0;
  e.n = n; e.kursor = kursorListy;
  for (int i = 0; i < n; i++) e.w[i] = w[i];
  if (n == 0) { e.naglowek = false; e.tytul = pusto1; e.stopka = "W SYSTEMIE!"; }   // "BRAK USTEREK" / "W SYSTEMIE!"
  else        { e.naglowek = true;  e.tytul = nazwa + " (" + String(n) + "):"; e.stopka = ""; }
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
