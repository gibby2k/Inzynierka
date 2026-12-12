#include "VentManager.h"
#include "Config.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

#ifndef PIN_RELAY_FAN
  #define PIN_RELAY_FAN 15
#endif

static bool w1 = false, w2 = false, wz = false;

void initVent() {
    // Moduly przekaznikow ze zworka na HIGH (H): stan LOW = przekaznik wylaczony
    pinMode(PIN_RELAY_FAN, OUTPUT);  digitalWrite(PIN_RELAY_FAN, LOW);
    pinMode(PIN_RELAY_FAN2, OUTPUT); digitalWrite(PIN_RELAY_FAN2, LOW);
    pinMode(PIN_WZ, OUTPUT);         digitalWrite(PIN_WZ, LOW);
    w1 = w2 = wz = false;
    Serial.printf("VentManager: wentylator 1 na GPIO %d, wentylator 2 na GPIO %d, WZ na GPIO %d\n", PIN_RELAY_FAN, PIN_RELAY_FAN2, PIN_WZ);
}

void setVentOsobno(bool a, bool b) {
    w1 = a; w2 = b;
    digitalWrite(PIN_RELAY_FAN,  a ? HIGH : LOW);
    digitalWrite(PIN_RELAY_FAN2, b ? HIGH : LOW);
    Serial.printf("VentManager: WENTYLATOR 1 %s, WENTYLATOR 2 %s\n", a ? "ON" : "OFF", b ? "ON" : "OFF");
}

void setVent(bool active) { setVentOsobno(active, active); }

bool ventAktywny()  { return w1 || w2; }
bool vent1Aktywny() { return w1; }
bool vent2Aktywny() { return w2; }

void setWZ(bool wl) {
    if (wl == wz) return;
    wz = wl;
    digitalWrite(PIN_WZ, wl ? HIGH : LOW);
    Serial.println(wl ? "VentManager: WZ ON (wskaznik zadzialania)" : "VentManager: WZ OFF");
}

bool wzAktywny() { return wz; }
