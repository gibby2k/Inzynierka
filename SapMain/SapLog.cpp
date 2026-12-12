// Konsola zdalna (08.12) - patrz SapLog.h
#define SAPLOG_IMPL
#include "SapLog.h"

SapLogClass SapLog;

static const size_t KBUF = 3072;            // ok. 40-60 ostatnich linii; najstarsze sa nadpisywane
static char   kbuf[KBUF];
static size_t kStart = 0, kIle = 0;         // kStart = najstarszy znak
static portMUX_TYPE kMux = portMUX_INITIALIZER_UNLOCKED;

size_t SapLogClass::write(const uint8_t* buf, size_t n) {
  size_t w = Serial.write(buf, n);          // port USB jak dotad
  portENTER_CRITICAL(&kMux);
  for (size_t i = 0; i < n; i++) {
    char c = (char)buf[i];
    if (c == '\r') continue;
    if (kIle == KBUF) { kStart = (kStart + 1) % KBUF; kIle--; }   // pelny bufor: wypada najstarszy znak
    kbuf[(kStart + kIle) % KBUF] = c; kIle++;
  }
  portEXIT_CRITICAL(&kMux);
  return w;
}

size_t SapLogClass::pobierz(char* out, size_t max) {
  size_t n = 0;
  portENTER_CRITICAL(&kMux);
  size_t ile = kIle < max ? kIle : max;
  size_t koniec = 0;                        // dlugosc do ostatniego '\n' wlacznie
  for (size_t i = 0; i < ile; i++) if (kbuf[(kStart + i) % KBUF] == '\n') koniec = i + 1;
  if (koniec == 0 && kIle >= max) koniec = ile;   // bardzo dluga linia bez konca - wysylamy kawalek
  for (size_t i = 0; i < koniec; i++) out[i] = kbuf[(kStart + i) % KBUF];
  kStart = (kStart + koniec) % KBUF; kIle -= koniec; n = koniec;
  portEXIT_CRITICAL(&kMux);
  return n;
}
