#include "LedManager.h"
#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include "Config.h"
#include "SystemState.h"
#include "LiniaConfig.h"
#include "SensorManager.h"
#include "VentManager.h"
#include "Testy.h"
#include "SapNetwork.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemState currentState;
extern SapNetworkManager netMgr;

static Adafruit_NeoPixel listwa(LED_LICZBA, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
static uint32_t bufor[LED_LICZBA];      // to, co jest teraz na listwie
static unsigned long startTestu = 0;    // test po starcie (0 = zakonczony)
static bool pierwszyObraz = true;

static const uint32_t CZERWONY  = Adafruit_NeoPixel::Color(255, 0, 0);
static const uint32_t ZIELONY   = Adafruit_NeoPixel::Color(0, 255, 0);
static const uint32_t ZOLTY     = Adafruit_NeoPixel::Color(255, 140, 0);
static const uint32_t NIEBIESKI = Adafruit_NeoPixel::Color(0, 60, 255);
static const uint32_t BIALY     = Adafruit_NeoPixel::Color(255, 255, 255);
static const uint32_t ZGASZONA  = 0;

void ledInit() {
  listwa.begin();
  listwa.setBrightness(LED_JASNOSC);
  listwa.clear(); listwa.show();
  for (int i = 0; i < LED_LICZBA; i++) bufor[i] = 0xFFFFFFFF;   // wymusza pierwszy zapis
  startTestu = millis(); if (!startTestu) startTestu = 1;
  Serial.printf("LedManager: listwa WS2812B %d diod na GPIO %d - test po starcie (1..8 bialy, potem R, G, B)\n", LED_LICZBA, PIN_LED_DATA);
}

// Obraz testu po starcie; false = test zakonczony
static bool obrazTestu(unsigned long t, uint32_t* o) {
  const unsigned long KROK = 250;                         // 8 x 0,25 s narastajaco na bialo
  for (int i = 0; i < LED_LICZBA; i++) o[i] = ZGASZONA;
  if (t < KROK * LED_LICZBA) { for (int i = 0; i <= (int)(t / KROK) && i < LED_LICZBA; i++) o[i] = BIALY; return true; }
  t -= KROK * LED_LICZBA;
  const uint32_t kol[3] = { CZERWONY, ZIELONY, NIEBIESKI };
  if (t < 3 * 500) { for (int i = 0; i < LED_LICZBA; i++) o[i] = kol[t / 500]; return true; }
  return false;
}

static bool usterkaLinii() {
  for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && (liniaZwarta(i) || liniaPrzerwana(i))) return true;
  return false;
}

void ledTick() {
  unsigned long now = millis();
  static unsigned long ost = 0;
  if (now - ost < 50) return;
  ost = now;

  bool alarm1 = currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION;
  bool alarm2 = currentState == STATE_FIRE_ALARM;
  bool testSyg = testSygnAktywny();

  // WZ: alarm I i II stopnia oraz test sygnalizacji
  setWZ(alarm1 || alarm2 || testSyg);

  uint32_t o[LED_LICZBA];
  if (startTestu) {
    if (obrazTestu(now - startTestu, o)) goto wyslij;
    startTestu = 0;
    Serial.println("LedManager: test listwy zakonczony - praca normalna");
  }
  {
    bool miga = (now / 500) % 2 == 0;                      // 1 Hz
    bool siecOk = WiFi.status() == WL_CONNECTED && netMgr.isMqttConnected();
    if (testSyg) {                                         // wszystkie diody w swoich kolorach
      const uint32_t t[LED_LICZBA] = { ZIELONY, CZERWONY, CZERWONY, ZOLTY, ZOLTY, ZOLTY, NIEBIESKI, ZIELONY };
      for (int i = 0; i < LED_LICZBA; i++) o[i] = t[i];
    } else {
      o[0] = ZIELONY;
      o[1] = alarm1 && miga ? CZERWONY : ZGASZONA;
      o[2] = alarm2 ? CZERWONY : ZGASZONA;
      o[3] = usterkaLinii() ? ZOLTY : ZGASZONA;
      o[4] = liczbaBlokad() > 0 ? ZOLTY : ZGASZONA;
      o[5] = liczbaTestowAktywnych() > 0 ? ZOLTY : ZGASZONA;
      o[6] = ventAktywny() ? NIEBIESKI : ZGASZONA;
      o[7] = siecOk ? ZIELONY : (miga ? CZERWONY : ZGASZONA);
    }
  }
wyslij:
  bool zmiana = pierwszyObraz;
  for (int i = 0; i < LED_LICZBA; i++) if (o[i] != bufor[i]) { bufor[i] = o[i]; listwa.setPixelColor(i, o[i]); zmiana = true; }
  if (zmiana) { listwa.show(); pierwszyObraz = false; }
}
