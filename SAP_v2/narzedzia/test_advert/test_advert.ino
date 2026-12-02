// =====================================================================
//  TEST MODULU DSO (DFPlayer): czy komunikat moze PRZERWAC piosenke
//  i czy po nim piosenka gra DALEJ od miejsca przerwania ("advertisement").
//
//  To osobny, jednorazowy szkic testowy - NIE wgrywaj go zamiast centrali.
//  Po tescie wgraj z powrotem oprogramowanie centrali (SapMain.ino).
//
//  Przygotowanie karty SD:
//    /MP3/0801.mp3      - dowolna piosenka (min. 1 minuta)   -> PIOSENKA nizej
//    /ADVERT/0001.mp3   - kopia krotkiego komunikatu, np. /MP3/0005.mp3
//                         (folder musi sie nazywac dokladnie ADVERT, plik 4 cyfry)
//
//  Podlaczenie jak w centrali: DFPlayer RX/TX -> GPIO 16/17, BUSY -> GPIO 34.
//  Monitor portu szeregowego: 115200.
//
//  Co obserwowac (sluchem + monitor):
//   1. 10 s piosenki,
//   2. komunikat z /ADVERT/0001 - piosenka powinna ucichnac,
//   3. PO komunikacie piosenka powinna grac DALEJ od miejsca przerwania (nie od poczatku),
//   4. monitor wypisuje kazda zmiane BUSY i komunikaty modulu - wazne jest, czy
//      koniec komunikatu da sie rozpoznac (zmiana BUSY albo "KONIEC REKLAMY/UTWORU").
//   5. Na koniec test drugiego komunikatu i pauzy.
//  Wynik (skopiuj caly monitor) przeslij - na tej podstawie wlaczymy wznawianie w centrali.
// =====================================================================
#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

#define PIN_RX   16
#define PIN_TX   17
#define PIN_BUSY 34
#define PIOSENKA 801         // /MP3/0801.mp3
#define KOMUNIKAT 1          // /ADVERT/0001.mp3
#define GLOSNOSC 15

HardwareSerial dso(2);
DFRobotDFPlayerMini gracz;
unsigned long t0;
int busyPoprz = -1;

void loguj(const char* co) { Serial.printf("[%6.1f s] %s\n", (millis() - t0) / 1000.0, co); }

// Przez 'ms' obserwuj BUSY i komunikaty z modulu
void obserwuj(unsigned long ms) {
  unsigned long koniec = millis() + ms;
  while ((long)(koniec - millis()) > 0) {
    int b = digitalRead(PIN_BUSY);
    if (b != busyPoprz) { busyPoprz = b; loguj(b == LOW ? "BUSY = LOW  (modul gra)" : "BUSY = HIGH (cisza)"); }
    if (gracz.available()) {
      char t[64];
      uint8_t typ = gracz.readType(); int val = gracz.read();
      switch (typ) {
        case DFPlayerPlayFinished: snprintf(t, sizeof(t), "MODUL: koniec odtwarzania pliku %d", val); break;
        case DFPlayerCardInserted: snprintf(t, sizeof(t), "MODUL: karta SD wlozona"); break;
        case DFPlayerError:        snprintf(t, sizeof(t), "MODUL: blad %d", val); break;
        default:                   snprintf(t, sizeof(t), "MODUL: wiadomosc typ %d, wartosc %d", typ, val); break;
      }
      loguj(t);
    }
    delay(20);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_BUSY, INPUT_PULLUP);
  dso.begin(9600, SERIAL_8N1, PIN_RX, PIN_TX);
  Serial.println("\n=== TEST DFPLAYER: KOMUNIKAT W TRAKCIE PIOSENKI (ADVERT) ===");
  delay(2000);                                   // rozruch modulu i karty
  gracz.begin(dso, /*isACK=*/false, /*doReset=*/false);
  gracz.setTimeOut(300);
  gracz.volume(GLOSNOSC);
  delay(200);
  t0 = millis();

  loguj("1) START piosenki /MP3/0801");
  gracz.playMp3Folder(PIOSENKA);
  obserwuj(10000);

  loguj("2) KOMUNIKAT /ADVERT/0001 (piosenka powinna ucichnac)");
  gracz.advertise(KOMUNIKAT);
  obserwuj(25000);
  loguj("   -> czy piosenka gra DALEJ od miejsca przerwania? (zanotuj)");

  loguj("3) DRUGI KOMUNIKAT /ADVERT/0001 po 25 s");
  gracz.advertise(KOMUNIKAT);
  obserwuj(25000);

  loguj("4) PAUZA na 5 s, potem wznowienie");
  gracz.pause();
  obserwuj(5000);
  gracz.start();
  obserwuj(8000);

  loguj("5) KOMUNIKAT w trakcie PAUZY (czesto nie dziala - to tez jest wynik)");
  gracz.pause();
  delay(300);
  gracz.advertise(KOMUNIKAT);
  obserwuj(15000);
  gracz.start();
  obserwuj(5000);

  gracz.stop();
  loguj("KONIEC TESTU - skopiuj caly monitor portu i przeslij wynik");
}

void loop() {}
