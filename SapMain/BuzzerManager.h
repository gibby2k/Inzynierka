#ifndef BUZZER_MANAGER_H
#define BUZZER_MANAGER_H

#include <Arduino.h>

// =====================================================================
//  v4.0: Brzeczyk centrali (GPIO 13, sygnal PWM - brzeczyk bez generatora)
//   - klik przy kazdym klawiszu FIZYCZNEJ klawiatury (z panelu WWW cisza)
//   - ALARM I STOPNIA: przerywany sygnal do potwierdzenia (A)
//   - WERYFIKACJA (T2): cisza
//   - ALARM II STOPNIA: szybki sygnal; klawisz A na klawiaturze centrali wycisza (do kasowania)
//   - nowa usterka linii: jeden dluzszy sygnal
//   - kasowanie (B): cisza
//   - TEST SYGNALIZ. (menu TESTOWANIE): krotki sygnal co sekunde, tez gdy brzeczyk wylaczony w menu
//  Tryb (menu 8.BRZECZYK, pamietany w NVS): WSZYSTKO / TYLKO ZDARZENIA / WYLACZONY
// =====================================================================

enum BuzzerTryb { BUZ_WSZYSTKO = 0, BUZ_ZDARZENIA = 1, BUZ_WYLACZONY = 2 };

void buzzerInit();
void buzzerTick();                 // z petli glownej
void buzzerKlik();                 // klawisz fizycznej klawiatury
void buzzerWycisz();               // klawisz A na klawiaturze centrali w ALARMIE II st. - cisza do kasowania
int  buzzerTryb();
void buzzerNastepnyTryb();         // menu: WSZYSTKO -> TYLKO ZDARZENIA -> WYLACZONY -> ...
const char* buzzerTrybNazwa();     // "WSZYSTKO" / "ZDARZENIA" / "WYLACZONY"

#endif
