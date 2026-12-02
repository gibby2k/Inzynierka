#include "SensorManager.h"
#include <algorithm>
#include <string.h>
#include "Config.h"
#include "SystemController.h"
#include "LiniaConfig.h"
#include "Testy.h"
#include "EventLogger.h"
#include "LcdManager.h"
#include "DsoManager.h"

extern SystemController sysCtrl;
extern EventLogger logger;
extern LcdManager lcdMgr;

// Stan wejsc: pamiec alarmu (zatrzask do skasowania) i filtr zaklocen
static bool zatrzask[MAX_WEJSC] = {false};
static unsigned long niskiOd[MAX_WEJSC] = {0};
static const unsigned long FILTR_MS = 100;     // sygnal musi trwac >= 100 ms (odpornosc na zaklocenia)
static const unsigned long FILTR_ANALOG_MS = 1000;  // linia DOR-40: alarm musi byc stabilny 1 s (czujka i tak trzyma alarm
                                                    // do odciecia zasilania; drgajacy styk przy zwieraniu - nie)

// --- v2.9: linia analogowa (DOR-40) i kasowanie czujek przez odciecie zasilania linii ---
static float napiecieLinii = 0;                 // [V] wolny pomiar: MEDIANA z ostatniej 1 s (decyzje i diagnostyka)
static float napiecieSzybkie = 0;               // [V] szybki pomiar (stala czasu ok. 50 ms) - zwarcie i blokada alarmu
static float napiecieRzecz = 0;                 // [V] rzeczywiste napiecie linii (ostatni pomiar, diagnostyka)
static float napiecieZasil = ZASIL_NOMINALNE_V; // [V] szyna 12 V (gdy PIN_ZASILANIE >= 0)
static uint32_t ostMvZas = 0;
static const int OKNO = 100;                    // 100 pomiarow co 10 ms = 1 s
static float okno[OKNO]; static int oknoIdx = 0;
static int   wPasmieAlarmu = 0;                 // ile pomiarow z okna lezy w pasmie alarmu (stabilnosc)
enum { UST_BRAK = 0, UST_ZWARCIE, UST_PRZERWA };
static int   usterka = UST_BRAK;                 // usterka linii analogowej (zgloszona)
static int   usterkaKand = UST_BRAK;             // kandydat (musi trwac USTERKA_LINII_MS)
static unsigned long usterkaOd = 0;
static unsigned long resetOd = 0;               // poczatek odciecia zasilania (0 = brak)
static unsigned long stabilnaOd = 0;            // koniec odciecia -> linie ignorowane do STABILIZACJA_MS
static unsigned long ostDiag = 0;
static unsigned liczbaPomiarow = 0;
// Chwilowy zanik szyny 12 V (np. przelaczenie zasilacz -> akumulator przekaznikiem): linia DOR-40 jest zasilana
// z tej samej szyny, wiec jej pomiar spada na chwile do zera. Wyswietlacz LCD i DFPlayer (zasilane z 5 V) resetuja sie
// wtedy same -> trzeba je zainicjowac ponownie. Zanik dluzszy niz 3 s to raczej zwarcie linii, nie zasilanie.
static unsigned long zanikOd = 0;               // pierwszy pomiar ponizej progu zwarcia (0 = brak)
static unsigned long odswiezLcdO = 0;           // kiedy ponownie zainicjowac LCD (0 = nie)            // diagnostyka: ile pomiarow od ostatniego wpisu (oczekiwane ok. 200 / 2 s)
static bool pierwszyStart = true;

static bool linieWyciszone(unsigned long now) {   // trwa kasowanie lub rozruch czujek po kasowaniu
  if (resetOd) return true;
  if (stabilnaOd && now - stabilnaOd < STABILIZACJA_MS) return true;
  stabilnaOd = 0;
  return false;
}

static bool analogowe(int i) { return pinWejscia(i) == PIN_LINIA_ANALOG; }

static uint32_t ostMvPin = 0;                   // ostatnia srednia napiecia na pinie [mV] (diagnostyka)
static float zmierzLinie() {                    // srednia z PROBKI_ADC odczytow (szum ADC ESP32)
  uint32_t suma = 0;
  for (int k = 0; k < PROBKI_ADC; k++) suma += analogReadMilliVolts(PIN_LINIA_ANALOG);
  ostMvPin = suma / PROBKI_ADC;
  return ostMvPin / 1000.0f * DZIELNIK_LINII * KALIBRACJA_LINII;
}
static float zmierzZasilanie() {                // szyna 12 V na VP (GPIO 36)
#if PIN_ZASILANIE >= 0
  uint32_t suma = 0;
  for (int k = 0; k < PROBKI_ADC; k++) suma += analogReadMilliVolts(PIN_ZASILANIE);
  ostMvZas = suma / PROBKI_ADC;
  return ostMvZas / 1000.0f * DZIELNIK_ZASIL * KALIBRACJA_ZASIL;
#else
  return ZASIL_NOMINALNE_V;
#endif
}
float napiecieSzyny() { return napiecieZasil; }

// Odciecie zasilania linii (przekaznik kanal 2): czujki DOR-40 / ADR-20N gubia pamiec alarmu
void kasujZasilanieLinii() {
  digitalWrite(PIN_RESET_LINII, HIGH);
  resetOd = millis(); if (!resetOd) resetOd = 1;
  stabilnaOd = 0;
  Serial.printf("SensorManager: kasowanie czujek - linia bez zasilania przez %d ms\n", RESET_LINII_MS);
}

bool kasowanieLiniiTrwa() { return linieWyciszone(millis()); }
float napiecieLiniiAnalog() { return napiecieLinii; }
static bool liniaSprawdzana(int idx) { return analogowe(idx) && wejscieAktywne(idx) && !liniaZablokowana(idx); }
bool liniaZwarta(int idx)    { return liniaSprawdzana(idx) && usterka == UST_ZWARCIE; }
bool liniaPrzerwana(int idx) { return liniaSprawdzana(idx) && usterka == UST_PRZERWA; }

void initSensors() {
  pinMode(PIN_RESET_LINII, OUTPUT);
  if (pierwszyStart) digitalWrite(PIN_RESET_LINII, LOW);
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (wejscieAktywne(i)) {
      if (analogowe(i)) {
        pinMode(PIN_LINIA_ANALOG, INPUT);
        analogSetPinAttenuation(PIN_LINIA_ANALOG, TLUMIENIE_ADC);   // 0 dB: zakres ok. 0-0,95 V, najdokladniejszy
        Serial.printf("SensorManager: WE%d (GPIO %d, ANALOG DOR-40) = linia L%d, %s\n", i + 1, PIN_LINIA_ANALOG, liniaNr(i), strefaNazwa(i).c_str());
      } else {
        pinMode(pinWejscia(i), INPUT_PULLUP);
        Serial.printf("SensorManager: WE%d (GPIO %d) = linia L%d, %s\n", i + 1, pinWejscia(i), liniaNr(i), strefaNazwa(i).c_str());
      }
    }
    niskiOd[i] = 0;
  }
#if PIN_ZASILANIE >= 0
  pinMode(PIN_ZASILANIE, INPUT);
  analogSetPinAttenuation(PIN_ZASILANIE, TLUMIENIE_ADC);
  napiecieZasil = zmierzZasilanie();
  Serial.printf("SensorManager: pomiar szyny 12 V na GPIO %d: %.2f V (kompensacja linii DOR-40)\n", PIN_ZASILANIE, napiecieZasil);
#endif
  napiecieLinii = napiecieSzybkie = zmierzLinie();
  for (int k = 0; k < OKNO; k++) okno[k] = napiecieLinii;
  // Po restarcie centrali czujki moga pamietac stary alarm (zasilanie linii nie znika) -> kasowanie na starcie
  if (pierwszyStart) { pierwszyStart = false; kasujZasilanieLinii(); }
}

// Zgodnosc wsteczna: "czy jakakolwiek linia zablokowana" (ekran czuwania)
bool isLineBlocked() { return liczbaBlokad() > 0; }

// Czy wejscie sygnalizuje alarm: cyfrowe = LOW (transoptor), analogowe = napiecie miedzy progami
static bool sygnal(int i) {
  if (!analogowe(i)) return digitalRead(pinWejscia(i)) == LOW;
  // alarm: mediana w pasmie alarmu, a szybki pomiar nie pokazuje zwarcia (mediana przeskakuje miedzy stanami
  // bez zatrzymywania sie w pasmie alarmu; wyskoki w gore nie blokuja wykrycia alarmu)
  // + co najmniej 60% pomiarow z ostatniej sekundy w pasmie alarmu: prawdziwy alarm jest staly (wyskoki ADC to ok. 25%),
  //   a drgajacy styk zworki daje mieszanke zwarcie / czuwanie z nielicznymi wartosciami posrednimi.
  return napiecieLinii  >= PROG_ZWARCIE_V && napiecieLinii < PROG_ALARM_V
      && napiecieSzybkie >= PROG_ZWARCIE_V && wPasmieAlarmu >= OKNO * 6 / 10;
}

void checkSensors() {
  unsigned long now = millis();

  // Koniec odciecia zasilania -> zasilanie wraca, czujki startuja (linie dalej ignorowane STABILIZACJA_MS)
  if (resetOd && now - resetOd >= RESET_LINII_MS) {
    digitalWrite(PIN_RESET_LINII, LOW);
    resetOd = 0; stabilnaOd = now ? now : 1;
    Serial.println("SensorManager: zasilanie linii przywrocone - rozruch czujek");
  }

  // Pomiar linii analogowej co 10 ms (kazdy = srednia z PROBKI_ADC odczytow):
  //  - wolny: mediana z ostatniej 1 s -> stany czuwanie / alarm / przerwa (szum i wyskoki ADC ESP32),
  //  - szybki: stala czasu ok. 50 ms -> zwarcie i blokada alarmu przy szybkich przejsciach (zwarcie, jego usuniecie),
  //    zeby przejscie przez pasmo alarmu nie wywolalo alarmu.
  static unsigned long ostPomiar = 0;
  if (now - ostPomiar >= 10) {
    ostPomiar = now;
    liczbaPomiarow++;
    float u = zmierzLinie();
    napiecieRzecz = u;
    bool jestAnalog = false; for (int k = 0; k < MAX_WEJSC; k++) if (wejscieAktywne(k) && analogowe(k)) jestAnalog = true;
#if PIN_ZASILANIE >= 0
    // Zanik zasilania widziany wprost na szynie (niezalezny od linii i od kasowania przekaznikiem)
    napiecieZasil = zmierzZasilanie();
    bool zanikTeraz = napiecieZasil < ZASIL_ZANIK_V;
    bool oceniajZanik = true;
#else
    // Bez pomiaru szyny: linia DOR-40 spada do zera tylko na chwile = zanik zasilania (dluzej = zwarcie)
    bool zanikTeraz = u < PROG_ZWARCIE_V;
    bool oceniajZanik = jestAnalog && !linieWyciszone(now);
#endif
    if (oceniajZanik) {
      if (zanikTeraz) { if (!zanikOd) zanikOd = now ? now : 1; }
      else if (zanikOd) {
        unsigned long trwal = now - zanikOd; zanikOd = 0;
        if (PIN_ZASILANIE >= 0 || trwal < ZANIK_ZASILANIA_MAX_MS) {
          Serial.printf("SensorManager: zanik zasilania 12 V (ok. %lu ms) - ponowna inicjalizacja LCD i DSO\n", trwal);
          logger.addEvent("ZANIK ZASIL.", trwal < ZANIK_ZASILANIA_MAX_MS ? "CHWILOWY" : "DLUGI");
          odswiezLcdO = now + 300;               // LCD potrzebuje chwili na rozruch po powrocie zasilania
          dsoPoZanikuZasilania();
        }
      }
    } else zanikOd = 0;
    bool pominPomiar = false;
#if PIN_ZASILANIE >= 0
    if (zanikTeraz) pominPomiar = true;             // bez zasilania linia nic nie mowi - ostatnie pomiary zostaja
    else u = u * ZASIL_NOMINALNE_V / napiecieZasil; // kompensacja: linia przeliczona do 12,7 V
#endif
    if (!pominPomiar) {
    napiecieSzybkie = napiecieSzybkie * 0.8f + u * 0.2f;
    okno[oknoIdx] = u; oknoIdx = (oknoIdx + 1) % OKNO;
    // Mediana zamiast sredniej: pojedyncze wyskoki (zaklocenia od Wi-Fi / zasilania, na sprzecie do +200 mV na pinie)
    // nie przesuwaja wyniku. Kopia okna + nth_element: ok. kilkadziesiat us co 10 ms.
    static float kopia[OKNO];
    memcpy(kopia, okno, sizeof(okno));
    std::nth_element(kopia, kopia + OKNO / 2, kopia + OKNO);
    napiecieLinii = kopia[OKNO / 2];
    wPasmieAlarmu = 0;
    for (int k = 0; k < OKNO; k++) if (okno[k] >= PROG_ZWARCIE_V && okno[k] < PROG_ALARM_V) wPasmieAlarmu++;
    }
  }
  // Monitor portu: wpis przy ZMIANIE stanu linii (czuwanie / alarm / przerwa / zwarcie / kasowanie)
  // + wpis kontrolny co LINIA_DIAG_MS (domyslnie 60 s), zeby nie zasmiecac monitora.
  for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && analogowe(i)) {
    static const char* ostStan = "";
    const char* stan = linieWyciszone(now) ? "KASOWANIE" : napiecieLinii < PROG_ZWARCIE_V ? "ZWARCIE" : napiecieLinii < PROG_ALARM_V ? "ALARM"
                     : napiecieLinii > PROG_PRZERWA_V ? "PRZERWA / BRAK CZUJKI" : "CZUWANIE";
    static const char* kand = ""; static unsigned long kandOd = 0;          // stan musi trwac 0,5 s (bez migania na granicach)
    if (strcmp(stan, kand) != 0) { kand = stan; kandOd = now; }
    bool zmiana = strcmp(stan, ostStan) != 0 && now - kandOd >= 500;
    if (zmiana || (LINIA_DIAG_MS && now - ostDiag >= LINIA_DIAG_MS)) {
      unsigned long dt = now - ostDiag; if (dt == 0) dt = 1;
      if (PIN_ZASILANIE >= 0)
        Serial.printf("LINIA L%d (DOR): %s%s, U = %.2f V (przy 12,7 V; teraz %.2f V przy szynie %.2f V, %lu pom./s)\n", liniaNr(i),
                      zmiana ? "-> " : "", stan, napiecieLinii, napiecieRzecz, napiecieZasil, (unsigned long)(liczbaPomiarow * 1000UL / dt));
      else
        Serial.printf("LINIA L%d (DOR): %s%s, U = %.2f V (pin %u mV, %lu pom./s)\n", liniaNr(i), zmiana ? "-> " : "", stan,
                      napiecieLinii, (unsigned)ostMvPin, (unsigned long)(liczbaPomiarow * 1000UL / dt));
      ostStan = stan; ostDiag = now; liczbaPomiarow = 0;
    }
    break;   // jedna linia analogowa (GPIO 35)
  }


  if (odswiezLcdO && (long)(now - odswiezLcdO) >= 0) { odswiezLcdO = 0; lcdMgr.begin(); }   // ekran odrysuje sie w 0,5 s

  if (linieWyciszone(now)) return;                                          // kasowanie / rozruch czujek

  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!wejscieAktywne(i) || liniaZablokowana(i)) continue;                // zablokowana = nie sprawdzamy

    if (analogowe(i)) {                                                     // usterki ZWARCIE / PRZERWA (nie alarm)
      int k = napiecieSzybkie < PROG_ZWARCIE_V ? UST_ZWARCIE : napiecieLinii > PROG_PRZERWA_V ? UST_PRZERWA : UST_BRAK;
      if (k != usterkaKand) { usterkaKand = k; usterkaOd = now ? now : 1; }
      if (k != usterka && now - usterkaOd >= USTERKA_LINII_MS) {
        usterka = k;
        const char* co = k == UST_ZWARCIE ? "ZWARCIE LINII" : k == UST_PRZERWA ? "PRZERWA LINII" : "LINIA SPRAWNA";
        logger.addEvent(co, "L" + String(liniaNr(i)));
        Serial.printf("SensorManager: L%d %s (U = %.2f V)\n", liniaNr(i), co, napiecieLinii);
      }
    }

    if (zatrzask[i]) {
      // Strefa w tescie: po ustaniu sygnalu czujka od razu gotowa do kolejnej proby.
      // DOR-40 sam trzyma alarm -> kasujemy go odcieciem zasilania (po 3 s gotowy do kolejnej proby).
      if (strefaWTescie(strefaNr(i))) {
        if (!sygnal(i)) { zatrzask[i] = false; niskiOd[i] = 0; }
        else if (analogowe(i)) { zatrzask[i] = false; niskiOd[i] = 0; kasujZasilanieLinii(); return; }
      }
      continue;
    }
    if (sygnal(i)) {
      if (niskiOd[i] == 0) niskiOd[i] = now ? now : 1;
      else if (now - niskiOd[i] >= (analogowe(i) ? FILTR_ANALOG_MS : FILTR_MS)) {
        zatrzask[i] = true;
        if (analogowe(i)) Serial.printf("SensorManager: ALARM z linii L%d (WE%d, DOR-40, U = %.2f V)\n", liniaNr(i), i + 1, napiecieLinii);
        else Serial.printf("SensorManager: ALARM z linii L%d (WE%d, GPIO %d)\n", liniaNr(i), i + 1, pinWejscia(i));
        sysCtrl.onSensorSignal(i);
      }
    } else {
      niskiOd[i] = 0;
    }
  }
}

void resetSensorLatches() {
  for (int i = 0; i < MAX_WEJSC; i++) { zatrzask[i] = false; niskiOd[i] = 0; }
  Serial.println("SensorManager: Pamiec alarmow linii wyczyszczona (RESET).");
  kasujZasilanieLinii();   // v2.9: czujki pamietajace alarm (DOR-40, ADR-20N na wspolnej linii) - odciecie zasilania
}
