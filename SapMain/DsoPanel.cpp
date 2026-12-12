#include "DsoPanel.h"
#include "DsoManager.h"
#include "SystemState.h"
#include "EventLogger.h"
#include "SapNetwork.h"
#include "Config.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemState currentState;
extern EventLogger logger;
extern SapNetworkManager netMgr;

// ---------------------------------------------------------------------
//  Rozbior polecenia "TYP;id;...;login"
// ---------------------------------------------------------------------
// Liczba dziesietna 0..999 999 999 (max 9 cyfr). Liczone na int32_t, bo na ESP32 "long" ma 32 bity
// (w v2.1 stala 4000000000L nie miescila sie w long i ESP32 odrzucal KAZDE polecenie).
static bool liczba(const char* s, int32_t min, int32_t max, int32_t& out) {
  if (!s || !*s || strlen(s) > 9) return false;
  int32_t v = 0;
  for (const char* p = s; *p; p++) {
    if (*p < '0' || *p > '9') return false;
    v = v * 10 + (*p - '0');
  }
  if (v < min || v > max) return false;
  out = v;
  return true;
}

static bool loginOk(const char* s) {
  size_t n = strlen(s);
  if (n < 1 || n > 64) return false;
  for (const char* p = s; *p; p++) {
    char c = *p;
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return false;
  }
  return true;
}

bool dsoParsuj(const char* tresc, unsigned dlugosc, DsoZlecenie& z) {
  memset(&z, 0, sizeof(z));
  z.typ = 'X';
  if (!tresc || dlugosc == 0 || dlugosc > 150) return false;
  char buf[152];
  memcpy(buf, tresc, dlugosc);
  buf[dlugosc] = '\0';

  const char* pola[8]; int n = 0;
  char* p = buf;
  pola[n++] = p;
  while (*p) {
    if (*p == ';') { *p = '\0'; if (n >= 8) return false; pola[n++] = p + 1; }
    p++;
  }

  int32_t id, a = 0, b = 0, c = 0, k = 1;
  // Gdy tresc jest bledna, ale numer polecenia da sie odczytac - zwracamy go (typ 'X'), zeby panel
  // dostal odpowiedz FORMAT zamiast czekac na prozno
  if (n >= 2 && liczba(pola[1], 1, 999999999, id)) z.id = (uint32_t)id;
  int wymagane;
  if      (!strcmp(pola[0], "PLAY")) { z.typ = 'P'; wymagane = (n == 5) ? 5 : 7; }
  else if (!strcmp(pola[0], "LISTA")) { z.typ = 'L'; wymagane = 5; }
  else if (!strcmp(pola[0], "NEXT")) { z.typ = 'N'; wymagane = 3; }
  else if (!strcmp(pola[0], "PREV")) { z.typ = 'R'; wymagane = 3; }
  else if (!strcmp(pola[0], "PAUSE")) { z.typ = 'Z'; wymagane = 3; }
  else if (!strcmp(pola[0], "RESUME")) { z.typ = 'U'; wymagane = 3; }
  else if (!strcmp(pola[0], "MODE")) { z.typ = 'M'; wymagane = 4; }
  else if (!strcmp(pola[0], "STOP")) { z.typ = 'S'; wymagane = (n == 4) ? 4 : 3; }   // 4 pola: STOP;id;1;login = wszystko (admin)
  else if (!strcmp(pola[0], "VOL"))  { z.typ = 'V'; wymagane = (n == 5) ? 5 : 4; }   // 5 pol: VOL;id;rodzaj;v;login
  else if (!strcmp(pola[0], "WER"))  { z.typ = 'W'; wymagane = 5; }
  else if (!strcmp(pola[0], "STAT")) { z.typ = 'T'; wymagane = 3; }
  else return false;
  if (n != wymagane) { z.typ = 'X'; return false; }
  if (!liczba(pola[1], 0, 999999999, id)) { z.typ = 'X'; return false; }
  char typ = z.typ;
  z.typ = 'X';                                  // do czasu pelnej walidacji

  switch (typ) {
    case 'P':
      if (!liczba(pola[2], 1, 999, a) || !liczba(pola[3], 0, 9, b)) return false;
      if (n == 7 && (!liczba(pola[4], 0, 999, c) || !liczba(pola[5], 0, 3, k) || k == 2 || c == a)) return false;   // klasa 2 nieuzywana od v2.6
      break;
    case 'L': {
      if (!liczba(pola[2], 0, 3, a)) return false;
      // pliki "31,32,33" - kopia, bo pola[] wskazuja na buf
      char lst[80]; if (strlen(pola[3]) >= sizeof(lst)) return false;
      strcpy(lst, pola[3]);
      uint8_t ile = 0; char* q = lst;
      while (*q) {
        char* przecinek = strchr(q, ',');
        if (przecinek) *przecinek = '\0';
        int32_t plik;
        if (ile >= DSO_LISTA_MAX || !liczba(q, 1, 999, plik)) return false;
        z.lista[ile++] = (uint16_t)plik;
        if (!przecinek) break;
        q = przecinek + 1;
        if (!*q) return false;                          // przecinek na koncu
      }
      if (ile == 0) return false;
      z.n = ile;
      break;
    }
    case 'V':
      if (n == 5) { if (!liczba(pola[2], 0, 2, b) || !liczba(pola[3], 0, 30, a)) return false; }
      else { b = DSO_VOL_KOMUNIKATY; if (!liczba(pola[2], 0, 30, a)) return false; }      // forma z v2.1-2.7
      break;
    case 'S': if (n == 4 && !liczba(pola[2], 0, 1, a)) return false; break;
    case 'M': if (!liczba(pola[2], 0, 3, a)) return false; break;
    case 'W': if (!liczba(pola[2], 0, 2, a) || !liczba(pola[3], 0, 1, b)) return false; break;
  }
  const char* login = pola[n - 1];
  if (!loginOk(login)) return false;

  z.typ = typ; z.id = (uint32_t)id; z.a = (int)a; z.b = (int)b; z.c = (int)c; z.k = (int)k;
  strncpy(z.login, login, sizeof(z.login) - 1);     // do pamieci zdarzen: max 16 znakow
  return true;
}

// ---------------------------------------------------------------------
//  Wykonanie (petla glowna)
// ---------------------------------------------------------------------
static bool stanAlarmowy() {
  return currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION || currentState == STATE_FIRE_ALARM;
}
// Konfiguracja (glosnosc, wersja) tylko w czuwaniu - takze gdy ktos jest w menu centrali
static bool stanKonfiguracji() {
  return currentState == STATE_IDLE || currentState == STATE_MENU;
}

static uint32_t ostId = 0;
static const char* ostWynik = "";
static bool wymusPublikacje = true;

static int prioKlasy(int k) {
  return k == 0 ? DSO_PRIO_MUZYKA : k == 3 ? DSO_PRIO_EWAK_RECZNA : DSO_PRIO_RECZNY;
}

void dsoPanelObsluz(const DsoZlecenie& z) {
  char st[20], kto[32];
  const char* wyn = "OK";

  switch (z.typ) {
    case 'P':
      if (stanAlarmowy()) {
        wyn = "ALARM";
        logger.addEvent("DSO ODRZUCONY", z.login);
      } else if (dsoGra() && dsoPriorytet() > prioKlasy(z.k)) {
        wyn = "PRIORYTET";                         // gra cos waznejszego - nie przerywamy
        logger.addEvent("DSO ODRZUCONY", z.login);
      } else if (!playDsoMessage(z.a, z.b, prioKlasy(z.k), z.c)) {
        wyn = "BLAD";
      } else {
        if (z.b == DSO_W_PETLI) snprintf(st, sizeof(st), "DSO %04d PETL", z.a);
        else                    snprintf(st, sizeof(st), "DSO %04d x%d", z.a, z.b);
        // miejsce (max 16): [EWAK |MUZ ][+NNNN ]login
        char para[8] = "";
        if (z.c) snprintf(para, sizeof(para), "+%04d ", z.c);
        snprintf(kto, sizeof(kto), "%s%s%s", z.k == 3 ? "EWAK " : z.k == 0 ? "MUZ " : "", para, z.login);
        kto[16] = '\0';
        logger.addEvent(st, kto);
      }
      break;

    case 'L':
      if (stanAlarmowy()) { wyn = "ALARM"; logger.addEvent("DSO ODRZUCONY", z.login); }
      else if (dsoGra() && dsoPriorytet() > DSO_PRIO_MUZYKA) { wyn = "PRIORYTET"; logger.addEvent("DSO ODRZUCONY", z.login); }
      else if (!dsoGrajListe(z.lista, z.n, z.a)) wyn = "BLAD";
      else {
        snprintf(kto, sizeof(kto), "MUZ %d %s", z.n, z.login); kto[16] = '\0';
        logger.addEvent("DSO PLAYLISTA", kto);
      }
      break;

    case 'N':
      if (!dsoListaDlugosc() || dsoPriorytet() != DSO_PRIO_MUZYKA) wyn = "NIE_LISTA";
      else dsoNastepny();
      break;

    // Sterowanie muzyka (bez wpisow w pamieci zdarzen - sa w audycie WWW)
    case 'R': case 'Z': case 'U':
      if (!dsoGra() || dsoPriorytet() != DSO_PRIO_MUZYKA) wyn = "NIE_MUZYKA";
      else if (z.typ == 'R') dsoPoprzedni();
      else if (z.typ == 'Z') dsoPauza();
      else dsoWznow();
      break;

    case 'M':                                      // losowo / powtarzanie - takze gdy playlista czeka po komunikacie
      if (!dsoListaDlugosc() && !dsoMuzykaWstrzymana()) wyn = "NIE_LISTA";
      else dsoUstawTrybListy(z.a);
      break;

    case 'S':
      if (!dsoGra()) wyn = "CISZA";
      else if (dsoPrioZPanelu(dsoPriorytet())) { stopDso(); logger.addEvent("DSO STOP", z.login); }
      else if (z.a == 1) { stopDso(); logger.addEvent("DSO STOP SYS", z.login); }   // admin: takze alarm, odwolanie, TEST DSO
      else wyn = "NIE_RECZNY";                                // operator/serwis: systemowych nie zatrzymujemy z WWW
      break;

    case 'V':
      // glosnosc muzyki (operator) - zawsze poza alarmem; komunikaty i alarm - tylko w czuwaniu
      if (z.b == DSO_VOL_MUZYKA ? stanAlarmowy() : !stanKonfiguracji()) wyn = "STAN";
      else {
        dsoUstawGlosnosc(z.b, z.a);
        if (z.b != DSO_VOL_MUZYKA) {                          // muzyka - tylko audyt WWW (suwak operatora)
          snprintf(st, sizeof(st), "DSO GL.%s %d", z.b == DSO_VOL_ALARM ? "AL" : "KOM", z.a);
          logger.addEvent(st, z.login);
        }
      }
      break;

    case 'W':
      if (!stanKonfiguracji()) wyn = "STAN";
      else {
        dsoUstawWersje(z.a, z.b);
        snprintf(st, sizeof(st), "DSO %s/%s", z.a == 2 ? "PL+EN" : (z.a ? "EN" : "PL"), z.b ? "K" : "M");
        logger.addEvent(st, z.login);
      }
      break;

    case 'T':
      break;

    case 'X':                                      // niepoprawna tresc (numer polecenia odczytany)
      wyn = "FORMAT";
      break;
  }

  Serial.printf("DSO PANEL: %c id=%u (%s) -> %s\n", z.typ, (unsigned)z.id, z.login, wyn);
  ostId = z.id;
  ostWynik = wyn;
  wymusPublikacje = true;
}

void dsoPanelPetla() {
  // Ewakuacja ma pierwszenstwo: alarm (takze I stopnia i weryfikacja) przerywa komunikat reczny
  if (stanAlarmowy() && dsoGra() && (dsoPriorytet() == DSO_PRIO_RECZNY || dsoPriorytet() == DSO_PRIO_MUZYKA)) {
    stopDso();
    logger.addEvent("DSO PRZERWANY", "ALARM");
    wymusPublikacje = true;
  }

  // Stan odtwarzacza -> sap/out/dso (retained), tylko po zmianie
  static char ostatni[256] = "";
  char json[256];
  snprintf(json, sizeof(json),
           "{\"gra\":%d,\"plik\":%d,\"plik2\":%d,\"prio\":%d,\"poz\":%d,\"muz\":%d,\"lp\":%d,\"ln\":%d,\"lt\":%d,\"pz\":%d,\"vm\":%d,\"vk\":%d,\"va\":%d,\"jez\":%d,\"glos\":%d,"
           "\"st\":%d,\"awaria\":%d,\"id\":%u,\"wyn\":\"%s\",\"fw\":\"%s\"}",
           dsoGra() ? 1 : 0, dsoAktualnyPlik(), dsoDrugiPlik(), dsoPriorytet(), dsoPozostalePowtorzenia(), dsoMuzykaWstrzymana(),
           dsoListaPozycja(), dsoListaDlugosc(), dsoTrybListy(), dsoWPauzie() ? 1 : 0,
           dsoGlosnosc(DSO_VOL_MUZYKA), dsoGlosnosc(DSO_VOL_KOMUNIKATY), dsoGlosnosc(DSO_VOL_ALARM), dsoJezyk(), dsoGlos(), (int)currentState, isDsoStuck() ? 1 : 0,
           (unsigned)ostId, ostWynik, SAP_WERSJA);
  if (wymusPublikacje || strcmp(json, ostatni) != 0) {
    wymusPublikacje = false;
    strcpy(ostatni, json);
    netMgr.publishDso(json);
  }
}
