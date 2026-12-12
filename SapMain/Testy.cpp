#include "Testy.h"
#include "LiniaConfig.h"
#include "SystemController.h"
#include "EventLogger.h"
#include "DsoManager.h"
#include "VentManager.h"
#include <time.h>
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemController sysCtrl;
extern EventLogger logger;

static bool dso = false, went = false, sygn = false;   // 10.12: sygn = test listwy LED + WZ
static int  wentTryb = 0;                             // v4.0: 0 = OFF, 1 = wentylator 1, 2 = wentylator 2, 3 = oba
static bool strefyTest[100] = {false};

// Alarmy testowe: zadzialania czujek w strefach w tescie (od uruchomienia centrali, najnowsze pierwsze)
#define MAX_AL_TEST 10
static String alTest[MAX_AL_TEST];
static int    alTestIle = 0;

bool testDsoAktywny()  { return dso; }
bool testWentAktywny() { return went; }
bool testSygnAktywny() { return sygn; }
bool strefaWTescie(int nr) { return nr >= 1 && nr <= 99 && strefyTest[nr]; }

static String dwie(int v) { return v < 10 ? "0" + String(v) : String(v); }

// Strefy, ktore istnieja w konfiguracji (aktywne wejscia), bez powtorzen
static int strefySystemu(int* nr, String* nazwa) {
  int n = 0;
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!wejscieAktywne(i)) continue;
    int s = strefaNr(i); bool jest = false;
    for (int k = 0; k < n; k++) if (nr[k] == s) jest = true;
    if (!jest) { nr[n] = s; nazwa[n] = strefaNazwa(i); n++; }
  }
  return n;
}

int listaTestow(String* out, int max) {
  int n = 0;
  if (dso && n < max)  out[n++] = "TEST DSO";
  if (went && n < max) out[n++] = wentTryb == 1 ? "TEST VENT 1" : wentTryb == 2 ? "TEST VENT 2" : "TEST VENT 1+2";
  if (sygn && n < max) out[n++] = "TEST SYGNALIZ.";
  int nr[MAX_WEJSC]; String nz[MAX_WEJSC];
  int ns = strefySystemu(nr, nz);
  for (int k = 0; k < ns && n < max; k++) if (strefyTest[nr[k]]) out[n++] = "S" + dwie(nr[k]) + " " + nz[k];
  return n;
}
int liczbaTestowAktywnych() { String t[12]; return listaTestow(t, 12); }

void testyPrzerwijAlarm() {
  // Alarm: koniec testow bez komunikatu na ekranie i BEZ komunikatu "zakonczenie testow" (gra ewakuacja)
  if (dso)  { stopDso(); dso = false; logger.addEvent("TEST DSO", "PRZERW.ALARM"); }   // "nie reagowac" nie moze grac w alarmie
  if (went) { setVent(false);  went = false; wentTryb = 0; logger.addEvent("TEST VENT", "PRZERW.ALARM"); }
  if (sygn) { sygn = false; logger.addEvent("TEST SYGN.", "PRZERW.ALARM"); }
}

void testStrefyZadzialanie(int idx, bool pokaz) {
  // Pamiec zdarzen: "ALARM TESTOWY" + miejsce (na LCD na zmiane z czasem)
  logger.addEvent("ALARM TESTOWY", miejsceLinii(idx));
  // Lista ALARMY TESTOWE w menu: "L:4 S:01 14:32"
  String godz = "--:--";
  struct tm t; if (getLocalTime(&t, 0)) { char b[6]; strftime(b, sizeof(b), "%H:%M", &t); godz = b; }
  for (int k = MAX_AL_TEST - 1; k > 0; k--) alTest[k] = alTest[k - 1];
  alTest[0] = "L:" + String(liniaNr(idx)) + " S:" + dwie(strefaNr(idx)) + " " + godz;
  if (alTestIle < MAX_AL_TEST) alTestIle++;
  Serial.printf("Testy: ALARM TESTOWY L%d, strefa %d\n", liniaNr(idx), strefaNr(idx));
  if (pokaz) sysCtrl.showPopup("ALARM TESTOWY", "L:" + String(liniaNr(idx)) + " | S:" + dwie(strefaNr(idx)), 3000);
}

// ---------------------------------------------------------------------
//  MENU
// ---------------------------------------------------------------------
enum { TM_LISTA = 0, TM_ONOFF, TM_STREFY, TM_ALARMY, TM_VENT };
// Kolejnosc pozycji menu TESTOWANIE
enum { TP_ALARMY = 0, TP_STREFY, TP_DSO, TP_VENT, TP_SYGN, TP_ILE };
static int tmPoziom = TM_LISTA, tmKursorListy = 0, tmCo = 0;   // tmCo: 0 = DSO, 1 = VENT, 2 = SYGNALIZACJA
static int tmStrefy[MAX_WEJSC]; static String tmNazwy[MAX_WEJSC]; static int tmIle = 0;

static void tmLista(int k) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = false; e.edycja = false;
  e.tytul = "TESTOWANIE"; e.n = TP_ILE; e.kursor = k; tmKursorListy = k;
  e.w[TP_ALARMY] = alTestIle ? "1.ALARMY TEST:" + String(alTestIle) : String("1.ALARMY TEST.");
  int ileStref = 0; for (int i = 1; i < 100; i++) if (strefyTest[i]) ileStref++;
  e.w[TP_STREFY] = String("2.TEST STREF") + (ileStref ? " ON" : "");
  e.w[TP_DSO]    = String("3.TEST DSO") + (dso ? "   ON" : "");
  e.w[TP_VENT]   = String("4.TEST VENT") + (wentTryb == 1 ? " W1" : wentTryb == 2 ? " W2" : wentTryb == 3 ? " 1+2" : "");
  e.w[TP_SYGN]   = String("5.TEST SYGN.") + (sygn ? "  ON" : "");
  e.stopka = "#=WYBIERZ C=WROC";
  rysujEkranListy();
}

static void tmAlarmy(int k) {                  // "ALARMY TESTOWE:" / ">L:4 S:01 14:32"
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.edycja = false;
  e.n = alTestIle; e.kursor = (k < alTestIle) ? k : 0;
  for (int i = 0; i < alTestIle; i++) e.w[i] = alTest[i];
  if (alTestIle == 0) { e.naglowek = false; e.tytul = "BRAK ALARMOW"; e.stopka = "TESTOWYCH"; }
  else                { e.naglowek = true;  e.tytul = "ALARMY TESTOWE:"; e.stopka = "2/8 C=WROC"; }
  rysujEkranListy();
}

// v4.0: TEST VENT - wybor: OFF / WENTYLATOR 1 / WENTYLATOR 2 / OBA
static const char* const VENT_OPCJE[4] = { "OFF", "WENTYLATOR 1", "WENTYLATOR 2", "OBA (1+2)" };
static void tmVent(int k) {
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = true; e.edycja = false;
  e.tytul = "TEST VENT:";
  e.n = 4; for (int i = 0; i < 4; i++) e.w[i] = String(VENT_OPCJE[i]) + (i == wentTryb ? " *" : "");
  e.kursor = k;
  e.stopka = "#=WLACZ C=WROC";
  rysujEkranListy();
}

static void tmOnOff(int k) {                    // "TEST DSO:" / ">ON"
  EkranListy& e = ekranListy;
  e.pytanie = false; e.przewijana = -1; e.naglowek = true; e.edycja = false;
  e.tytul = tmCo == 0 ? "TEST DSO:" : tmCo == 1 ? "TEST VENT:" : "TEST SYGNALIZ.:";
  e.n = 2; e.w[0] = "ON"; e.w[1] = "OFF"; e.kursor = k;
  e.stopka = "#=PRZELACZ C=WROC";
  rysujEkranListy();
}

static void tmListaStref(int k) {
  EkranListy& e = ekranListy;
  tmIle = strefySystemu(tmStrefy, tmNazwy);
  e.pytanie = false; e.przewijana = -1; e.edycja = false;
  e.tytul = "TEST STREFY:"; e.n = tmIle; e.kursor = (k < tmIle) ? k : 0;
  for (int i = 0; i < tmIle; i++) {
    String nz = tmNazwy[i].startsWith("STREFA ") ? String("STREFA") : tmNazwy[i].substring(0, 7);   // numer jest w "S01"
    String s = "S" + dwie(tmStrefy[i]) + " " + nz;
    while (s.length() < 12) s += " ";
    e.w[i] = s + (strefyTest[tmStrefy[i]] ? "TAK" : "NIE");
  }
  if (tmIle == 0) { e.naglowek = false; e.stopka = "BRAK STREF"; }
  else            { e.naglowek = true;  e.stopka = "#=ZMIEN C=WROC"; }
  rysujEkranListy();
}

void testyMenuStart() { tmPoziom = TM_LISTA; tmLista(0); }

bool testyMenuKlawisz(char key) {
  EkranListy& e = ekranListy;
  bool gora = key == '2', dol = key == '8';
  switch (tmPoziom) {
    case TM_LISTA:
      if (gora && e.kursor > 0) tmLista(e.kursor - 1);
      else if (dol && e.kursor < TP_ILE - 1) tmLista(e.kursor + 1);
      else if (key == '#' && e.kursor == TP_ALARMY) { tmPoziom = TM_ALARMY; tmAlarmy(0); }
      else if (key == '#' && e.kursor == TP_STREFY) { tmPoziom = TM_STREFY; tmListaStref(0); }
      else if (key == '#' && e.kursor == TP_VENT) { tmPoziom = TM_VENT; tmVent(wentTryb); }
      else if (key == '#') { tmCo = (e.kursor == TP_DSO) ? 0 : (e.kursor == TP_VENT) ? 1 : 2; tmPoziom = TM_ONOFF;
        tmOnOff((tmCo == 0 ? dso : tmCo == 1 ? went : sygn) ? 0 : 1); }   // kursor na aktualnym stanie
      else if (key == 'C') return false;                            // testy trwaja dalej
      return true;

    case TM_ONOFF:
      if (gora || dol) tmOnOff(e.kursor ? 0 : 1);
      else if (key == 'C') { tmPoziom = TM_LISTA; tmLista(tmKursorListy); }
      else if (key == '#') {
        bool wl = (e.kursor == 0);
        String nazwa = tmCo == 0 ? "TEST DSO" : tmCo == 1 ? "TEST VENT" : "TEST SYGN.";
        if (tmCo == 0) {
          // TEST DSO: ON -> komunikat "rozpoczecie testow" x2, OFF -> "zakonczenie testow" x2
          if (wl != dso) dsoKomunikat(wl ? DSO_KOM_TESTY_START : DSO_KOM_TESTY_KONIEC,
                                      dsoDomyslnePowtorzenia(DSO_KOM_TESTY_START), DSO_PRIO_TEST);
          dso = wl;
        }
        else if (tmCo == 1) { setVent(wl); went = wl; }
        else sygn = wl;                                // listwa LED + WZ (LedManager)
        logger.addEvent(nazwa, wl ? "ON" : "OFF");
        sysCtrl.showPopup(nazwa, wl ? "AKTYWNY" : "NIEAKTYWNY");
        tmOnOff(e.kursor);
      }
      return true;

    case TM_VENT:
      if (gora && e.kursor > 0) tmVent(e.kursor - 1);
      else if (dol && e.kursor < 3) tmVent(e.kursor + 1);
      else if (key == 'C') { tmPoziom = TM_LISTA; tmLista(tmKursorListy); }
      else if (key == '#') {
        wentTryb = e.kursor; went = wentTryb != 0;
        setVentOsobno(wentTryb == 1 || wentTryb == 3, wentTryb == 2 || wentTryb == 3);
        const char* opis[4] = { "OFF", "W1 ON", "W2 ON", "W1+W2 ON" };
        logger.addEvent("TEST VENT", opis[wentTryb]);
        sysCtrl.showPopup("TEST VENT", wentTryb == 0 ? "NIEAKTYWNY" : VENT_OPCJE[wentTryb]);
        tmVent(e.kursor);
      }
      return true;

    case TM_ALARMY:
      if (key == 'C' || key == '#') { tmPoziom = TM_LISTA; tmLista(tmKursorListy); }
      else if (gora && e.kursor > 0) tmAlarmy(e.kursor - 1);
      else if (dol && e.kursor < alTestIle - 1) tmAlarmy(e.kursor + 1);
      return true;

    case TM_STREFY:
      if (key == 'C') { tmPoziom = TM_LISTA; tmLista(tmKursorListy); return true; }
      if (tmIle == 0) return true;
      if (gora && e.kursor > 0) tmListaStref(e.kursor - 1);
      else if (dol && e.kursor < tmIle - 1) tmListaStref(e.kursor + 1);
      else if (key == '#') {
        int nr = tmStrefy[e.kursor];
        strefyTest[nr] = !strefyTest[nr];
        String s = "S" + dwie(nr);
        logger.addEvent("TEST " + s, strefyTest[nr] ? "ON" : "OFF");
        sysCtrl.showPopup("TEST STREFY " + s, strefyTest[nr] ? "AKTYWNY" : "NIEAKTYWNY");
        tmListaStref(e.kursor);
      }
      return true;
  }
  return true;
}
