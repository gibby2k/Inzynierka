#include "LedManager.h"
#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include "Config.h"
#include "SystemState.h"
#include "LiniaConfig.h"
#include "SensorManager.h"
#include "VentManager.h"
#include "Testy.h"
#include "EkranGlowny.h"
#include "DsoManager.h"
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
static const uint32_t FIOLET    = Adafruit_NeoPixel::Color(170, 0, 255);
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

// v4.8: stany logiczne diod: '0' zgaszona, '1' swieci, '2' miga (1 Hz). Te same stany trafiaja
// do telemetrii (pole "led"), dzieki czemu panel WWW pokazuje listwe zgodnie z centrala.
static const uint32_t KOLOR[LED_LICZBA] = { CZERWONY, NIEBIESKI, ZOLTY, ZOLTY, ZOLTY, FIOLET, ZIELONY, ZIELONY };
static char stanyTxt[LED_LICZBA + 1] = "00000000";
static bool stanyZmiana = false;

static void obliczStany(char* s) {
  if (testSygnAktywny()) { for (int i = 0; i < LED_LICZBA; i++) s[i] = '1'; s[LED_LICZBA] = 0; return; }
  bool alarm1 = currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION;
  bool alarm2 = currentState == STATE_FIRE_ALARM;
  bool przedPotw = currentState == STATE_PRE_ALARM;
  bool ust = liczbaUsterekLed() > 0, ustMiga = ust && usterkaNiepotwierdzona();
  bool siecOk = WiFi.status() == WL_CONNECTED && netMgr.isMqttConnected();
  s[0] = przedPotw ? '2' : ((alarm1 || alarm2) ? '1' : '0');
  s[1] = personelObecny() ? '1' : '0';
  s[2] = ust ? (ustMiga ? '2' : '1') : '0';
  s[3] = liczbaBlokad() > 0 ? '1' : '0';
  s[4] = liczbaTestowAktywnych() > 0 ? '1' : '0';
  s[5] = dsoGra() ? '1' : '0';
  s[6] = siecOk ? '1' : '0';
  s[7] = zasilanieUsterka() ? '2' : '1';
  s[LED_LICZBA] = 0;
}

const char* ledStany() { return stanyTxt; }
bool ledStanyZmienione() { bool z = stanyZmiana; stanyZmiana = false; return z; }

void ledTick() {
  unsigned long now = millis();
  static unsigned long ost = 0;
  if (now - ost < 50) return;
  ost = now;

  char s[LED_LICZBA + 1];
  obliczStany(s);
  if (strcmp(s, stanyTxt) != 0) { strcpy(stanyTxt, s); stanyZmiana = true; }

  uint32_t o[LED_LICZBA];
  if (startTestu) {
    if (obrazTestu(now - startTestu, o)) goto wyslij;
    startTestu = 0;
    Serial.println("LedManager: test listwy zakonczony - praca normalna");
  }
  {
    bool miga = (now / 500) % 2 == 0;                      // 1 Hz
    for (int i = 0; i < LED_LICZBA; i++)
      o[i] = s[i] == '0' ? ZGASZONA : (s[i] == '1' ? KOLOR[i] : (miga ? KOLOR[i] : ZGASZONA));
  }
wyslij:
  bool zmiana = pierwszyObraz;
  for (int i = 0; i < LED_LICZBA; i++) if (o[i] != bufor[i]) { bufor[i] = o[i]; listwa.setPixelColor(LED_ODWROCONA ? LED_LICZBA - 1 - i : i, o[i]); zmiana = true; }
  if (zmiana) { listwa.show(); pierwszyObraz = false; }
}
