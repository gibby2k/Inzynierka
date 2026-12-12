#ifndef VENT_MANAGER_H
#define VENT_MANAGER_H

#include <Arduino.h>

// Wentylacja (oddymianie): przekaznik 1 (GPIO 15) i od 10.12 przekaznik 3 (GPIO 19) - oba wentylatory razem.
void initVent();            // inicjalizacja pinow przekaznikow (wentylatory + WZ)
void setVent(bool active);  // wlaczenie/wylaczenie OBU wentylatorow (pozar, reset)
void setVentOsobno(bool w1, bool w2);   // v4.0: test VENT - kazdy wentylator osobno
bool ventAktywny();         // czy pracuje ktorykolwiek wentylator (listwa LED)
bool vent1Aktywny();
bool vent2Aktywny();

// 10.12: wskaznik zadzialania WZ-31 (przekaznik 4, GPIO 23). Steruje nim sygnalizacja (LedManager).
void setWZ(bool wl);
bool wzAktywny();

#endif
