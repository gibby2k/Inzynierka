#include "BuzzerManager.h"
#include "EkranGlowny.h"
#include <Preferences.h>
#include "Config.h"
#include "SystemState.h"
#include "LiniaConfig.h"
#include "SensorManager.h"
#include "Testy.h"
#include "DsoManager.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemState currentState;

static int tryb = BUZ_WSZYSTKO;
static bool gra = false;                   // czy teraz wysylany jest ton
static unsigned long klikDo = 0;           // koniec kliku klawisza
static unsigned long usterkaDo = 0;        // koniec sygnalu nowej usterki
static bool wyciszonyPozar = false;        // A w ALARMIE II st. (do kasowania)
static SystemState ostStan = STATE_IDLE;
static int ostUsterki = 0;

static void ton(bool wl) {
  if (wl == gra) return;
  gra = wl;
  ledcWriteTone(PIN_BUZZER, wl ? BUZZER_HZ : 0);
}

void buzzerInit() {
  Preferences p; p.begin("sap_buz", true); tryb = p.getUChar("tryb", BUZ_WSZYSTKO); p.end();
  if (tryb > BUZ_WYLACZONY) tryb = BUZ_WSZYSTKO;
  ledcAttach(PIN_BUZZER, BUZZER_HZ, 8);
  ledcWriteTone(PIN_BUZZER, 0);
  gra = false;
  Serial.printf("BuzzerManager: brzeczyk na GPIO %d (%d Hz), tryb: %s\n", PIN_BUZZER, BUZZER_HZ, buzzerTrybNazwa());
  // krotki sygnal startu (tez test, czy brzeczyk dziala)
  if (tryb != BUZ_WYLACZONY) { ton(true); delay(80); ton(false); }
}

const char* buzzerTrybNazwa() {
  return tryb == BUZ_WSZYSTKO ? "WSZYSTKO" : tryb == BUZ_ZDARZENIA ? "ZDARZENIA" : "WYLACZONY";
}
int buzzerTryb() { return tryb; }

void buzzerNastepnyTryb() {
  tryb = (tryb + 1) % 3;
  Preferences p; p.begin("sap_buz", false); p.putUChar("tryb", tryb); p.end();
  Serial.printf("BuzzerManager: tryb brzeczyka -> %s\n", buzzerTrybNazwa());
  if (tryb != BUZ_WYLACZONY) { klikDo = millis() + 80; ton(true); }   // potwierdzenie dzwiekiem
}

void buzzerKlik() {
  // v4.0.2: ton wlaczany OD RAZU - obsluga klawisza (rysowanie LCD po I2C) trwa dluzej niz sam klik,
  // wiec czekanie na buzzerTick() w petli glownej konczylo klik, zanim zdazyl zagrac
  if (tryb == BUZ_WSZYSTKO) { klikDo = millis() + 40; ton(true); }
}

void buzzerWycisz() {
  if (currentState == STATE_FIRE_ALARM && !wyciszonyPozar) {
    wyciszonyPozar = true;
    Serial.println("BuzzerManager: brzeczyk wyciszony (A) - do kasowania");
  }
}

// v4.1.10: ta sama lista usterek co dioda USZKODZENIE i ekran (linie, wejscia, DSO, zasilanie, pomiar szyny, siec)
static int ileUsterekBuz() { return liczbaUsterekLed(); }

void buzzerTick() {
  unsigned long now = millis();

  // zmiany stanu: nowy alarm II st. -> wyciszenie traci waznosc; koniec alarmu -> cisza
  if (currentState != ostStan) {
    if (currentState == STATE_FIRE_ALARM || currentState == STATE_IDLE) wyciszonyPozar = false;
    ostStan = currentState;
  }
  // nowa usterka (kazda z listy usterek): jeden sygnal 0,6 s
  int u = ileUsterekBuz();
  if (u > ostUsterki) usterkaDo = now + 600;
  ostUsterki = u;

  // TEST SYGNALIZACJI (menu TESTOWANIE): krotki sygnal co sekunde - test brzeczyka niezaleznie od trybu
  if (testSygnAktywny()) { ton((now % 1000) < 150); return; }
  if (tryb == BUZ_WYLACZONY) { ton(false); return; }

  bool wl = false;
  if (currentState == STATE_PRE_ALARM)                         wl = (now % 1000) < 250;            // 1x na sekunde
  else if (currentState == STATE_FIRE_ALARM && !wyciszonyPozar) wl = (now % 400) < 200;             // szybko
  if ((long)(usterkaDo - now) > 0) wl = true;
  if ((long)(klikDo - now) > 0) wl = true;
  ton(wl);
}