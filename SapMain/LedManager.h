#ifndef LED_MANAGER_H
#define LED_MANAGER_H

#include <Arduino.h>

// =====================================================================
//  10.12: Listwa LED WS2812B-8 (panel sygnalizacyjny centrali) + WZ
//   nr  kolor       znaczenie
//   1   zielony     ZASILANIE / praca centrali
//   2   czerwony    ALARM I STOPNIA (miga) - T1 i weryfikacja T2
//   3   czerwony    ALARM II STOPNIA (swieci)
//   4   zolty       USTERKA (zwarcie / przerwa linii DOR)
//   5   zolty       BLOKADA (co najmniej jedna linia zablokowana)
//   6   zolty       TEST (aktywny dowolny test)
//   7   niebieski   WENTYLACJA (wentylatory pracuja)
//   8   zielony     SIEC: WiFi + MQTT OK | czerwony miga: brak polaczenia
//  Dioda nr 1 = pierwsza od strony wejscia IN listwy.
//  Po starcie: test listwy (diody 1..8 po kolei na bialo, potem cala listwa R, G, B) - ok. 3,5 s.
//  Menu TESTOWANIE -> TEST SYGNALIZ.: wszystkie diody swieca w swoich kolorach + WZ wlaczony.
//  WZ (przekaznik 4) swieci przy alarmie I i II stopnia oraz w tescie sygnalizacji.
// =====================================================================

void ledInit();     // po initVent()
void ledTick();     // z petli glownej (odswieza listwe tylko przy zmianie, ok. co 50 ms)

#endif
