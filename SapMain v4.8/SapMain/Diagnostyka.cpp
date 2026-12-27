#include "Diagnostyka.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_freertos_hooks.h>
#include "Config.h"
#include "SystemState.h"
#include "LiniaConfig.h"
#include "SensorManager.h"
#include "EventLogger.h"
#include "DsoManager.h"
#include "SapNetwork.h"
#include "AccessManager.h"
#include "SapLog.h"          // Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemState currentState;
extern EventLogger logger;
extern SapNetworkManager netMgr;
extern AccessManager accessMgr;
extern uint16_t timeT1, timeT2;

static volatile unsigned long diagDo = 0;      // koniec okresu wysylania (0 = wylaczone)
static unsigned long ostDiag = 0;
static uint32_t obiegi = 0, ostObiegi = 0;
static unsigned long ostObiegiT = 0;

// Obciazenie rdzenia 0 (siec, DSO, chmura): zaczep bezczynnosci wywolywany raz na takt systemu (1 ms),
// gdy rdzen nie ma nic do roboty. 1000 wywolan/s = rdzen wolny, 0 = zajety w 100 %.
static volatile uint32_t bezczynne0 = 0;
static bool zaczepBezczynnosci0() { bezczynne0++; return true; }
static bool zaczepDodany = false;
// Czas obiegu petli glownej (rdzen 1): srednia i najdluzszy obieg w oknie 2 s
static uint32_t ostObiegUs = 0, sumaUs = 0, maxUs = 0, liczUs = 0;

void diagnostykaWlacz() {
  diagDo = millis() + 60000UL; if (!diagDo) diagDo = 1;
  if (!zaczepDodany) zaczepDodany = esp_register_freertos_idle_hook_for_cpu(zaczepBezczynnosci0, 0) == ESP_OK;
}
void diagnostykaPetla() {
  obiegi++;
  uint32_t t = micros();
  if (ostObiegUs) { uint32_t d = t - ostObiegUs; sumaUs += d; liczUs++; if (d > maxUs) maxUs = d; }
  ostObiegUs = t;
}
static unsigned stosZadania(const char* nazwa) {
  TaskHandle_t h = xTaskGetHandle(nazwa);
  return h ? (unsigned)uxTaskGetStackHighWaterMark(h) : 0;
}

static const char* powodResetu() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "WLACZENIE ZASILANIA";
    case ESP_RST_SW: return "PROGRAMOWY";
    case ESP_RST_PANIC: return "BLAD PROGRAMU";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_BROWNOUT: return "SPADEK NAPIECIA";
    default: return "INNY";
  }
}

void diagnostykaTick() {
  unsigned long now = millis();
  if (!diagDo || (long)(now - diagDo) > 0) { diagDo = 0; return; }
  if (now - ostDiag < 2000) return;
  unsigned long dt = now - (ostObiegiT ? ostObiegiT : now - 1);
  uint32_t petlaHz = ostObiegiT ? (uint32_t)((obiegi - ostObiegi) * 1000UL / (dt ? dt : 1)) : 0;
  ostObiegi = obiegi; ostObiegiT = now; ostDiag = now;
  static unsigned long ostB = 0; static uint32_t ostBez = 0;
  int cpu0 = -1;
  if (zaczepDodany && ostB) { uint32_t b = bezczynne0 - ostBez; unsigned long dtb = now - ostB; if (dtb) { long bezProc = (long)(b * 100UL / dtb); if (bezProc > 100) bezProc = 100; cpu0 = 100 - bezProc; } }
  ostB = now; ostBez = bezczynne0;
  uint32_t srUs = liczUs ? sumaUs / liczUs : 0, mxUs = maxUs; sumaUs = maxUs = liczUs = 0;

  static char czujniki[520];
  diagSensorsJson(czujniki, sizeof(czujniki), 0);
  int dsoA = dsoAwaria();
  Serial.printf("DIAG {\"fw\":\"%s\",\"up\":%lu,\"rst\":\"%s\",\"cpu\":%u,\"heap\":%u,\"heapMin\":%u,\"heapBlok\":%u,"
                "\"stos\":%u,\"petla\":%lu,\"cpu0\":%d,\"obSr\":%lu,\"obMax\":%lu,\"stNet\":%u,\"stDso\":%u,\"stCloud\":%u,\"rssi\":%d,\"ip\":\"%s\",\"kanal\":%d,\"mqtt\":%d,\"st\":%d,\"poz\":%d,"
                "\"konf\":%u,\"t1\":%u,\"t2\":%u,\"pers\":%d,\"zd\":%u,\"zdRazem\":%lu,"
                "\"dso\":{\"aw\":%d,\"awOp\":\"%s\",\"gra\":%d,\"prio\":%d}}\n",
                SAP_WERSJA, now / 1000UL, powodResetu(), (unsigned)getCpuFrequencyMhz(),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                (unsigned)uxTaskGetStackHighWaterMark(NULL), (unsigned long)petlaHz, cpu0, (unsigned long)srUs, (unsigned long)mxUs,
                stosZadania("NetTask"), stosZadania("DsoTask"), stosZadania("CloudTask"),
                WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0, WiFi.localIP().toString().c_str(), (int)WiFi.channel(),
                netMgr.isMqttConnected() ? 1 : 0, (int)currentState, (int)accessMgr.getLevel(),
                (unsigned)konfigWersja(), (unsigned)timeT1, (unsigned)timeT2, personelObecny() ? 1 : 0,
                (unsigned)logger.getCount(), (unsigned long)logger.getTotal(),
                dsoA, dsoA ? dsoAwariaOpis(dsoA) : "", dsoGra() ? 1 : 0, dsoPriorytet());
  // Kazda czesc w osobnym wierszu - wiersz konsoli musi zmiescic sie w jednym pakiecie MQTT (ok. 900 B)
  Serial.printf("DIAG {%s}\n", czujniki);
  static char wejscia[800];
  diagSensorsJson(wejscia, sizeof(wejscia), 1);
  Serial.printf("DIAG {%s}\n", wejscia);
}
