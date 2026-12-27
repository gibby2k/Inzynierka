#ifndef SAP_CZAS_H
#define SAP_CZAS_H
#include <time.h>

// v4.1.4: odczyt zegara bez czekania.
// getLocalTime(&t, 0) z rdzenia Arduino potrafi zwrocic "brak czasu", gdy miedzy jej poczatkiem
// a sprawdzeniem petli minie 1 ms - stad krotkie migniecie "--:--:--" na LCD.
// Tu czas jest czytany wprost z zegara systemowego: ustawiony (rok >= 2024) albo nie.
inline bool czasLokalny(struct tm* t) {
  time_t teraz = time(nullptr);
  localtime_r(&teraz, t);
  return t->tm_year >= (2024 - 1900);
}
#endif
