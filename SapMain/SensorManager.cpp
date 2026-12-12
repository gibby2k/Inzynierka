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
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern SystemController sysCtrl;
extern EventLogger logger;
extern LcdManager lcdMgr;

// Stan wejsc: pamiec alarmu (zatrzask do skasowania) i filtr zaklocen
static bool zatrzask[MAX_WEJSC] = {false};
static unsigned long niskiOd[MAX_WEJSC] = {0};
static const unsigned long FILTR_MS = 100;     // sygnal musi trwac >= 100 ms (odpornosc na zaklocenia)
static const unsigned long FILTR_ANALOG_MS = 1000;  // linia DOR-40: alarm musi byc stabilny 1 s (czujka i tak trzyma alarm
                                                    // do odciecia zasilania; drgajacy styk przy zwieraniu - nie)

// --- v2.9: linie analogowe (DOR-40) i kasowanie czujek przez odciecie zasilania linii ---
// 10.12: DWIE linie analogowe - GPIO 35 (dzielnik 18,2) i GPIO 39 (dzielnik 17,4). Kazda ma wlasny filtr i stan.
static const int OKNO = 100;                    // 100 pomiarow co 10 ms = 1 s
enum { UST_BRAK = 0, UST_ZWARCIE, UST_PRZERWA };
struct KanalAnalog {
  uint8_t pin; float dzielnik; float kalibracja;
  bool  uzywany = false;                        // jakies AKTYWNE wejscie ma ten pin
  float napiecieLinii = 0;                      // [V] wolny pomiar: MEDIANA z ostatniej 1 s
  float napiecieSzybkie = 0;                    // [V] szybki pomiar (stala czasu ok. 50 ms) - zwarcie
  float napiecieRzecz = 0;                      // [V] ostatni pomiar (diagnostyka)
  uint32_t ostMvPin = 0;                        // [mV] srednia na pinie (diagnostyka)
  float okno[OKNO]; int oknoIdx = 0;
  int   wPasmieAlarmu = 0;                      // ile pomiarow z okna w pasmie alarmu
  int   usterka = UST_BRAK, usterkaKand = UST_BRAK; unsigned long usterkaOd = 0;
  const char* ostStan = ""; const char* kand = ""; unsigned long kandOd = 0;   // wpisy na konsoli
};
static KanalAnalog kanaly[2] = {
  { PIN_LINIA_ANALOG,  DZIELNIK_LINII,  KALIBRACJA_LINII  },
  { PIN_LINIA_ANALOG2, DZIELNIK_LINII2, KALIBRACJA_LINII2 },
};
static const int LICZBA_KANALOW = 2;

static float napiecieZasil = ZASIL_NOMINALNE_V; // [V] szyna 12 V (gdy PIN_ZASILANIE >= 0)
static uint32_t ostMvZas = 0;
static unsigned long resetOd = 0;               // poczatek odciecia zasilania (0 = brak)
static unsigned long stabilnaOd = 0;            // koniec odciecia -> linie ignorowane do STABILIZACJA_MS
static unsigned long ostDiag = 0;
static unsigned liczbaPomiarow = 0;             // diagnostyka: pomiary od ostatniego wpisu (ok. 100 / s)
// Chwilowy zanik szyny 12 V (np. przelaczenie zasilacz -> akumulator przekaznikiem): linie DOR-40 sa zasilane
// z tej samej szyny, wiec ich pomiar spada na chwile do zera. Wyswietlacz LCD i DFPlayer (zasilane z 5 V) resetuja sie
// wtedy same -> trzeba je zainicjowac ponownie. Zanik dluzszy niz 3 s to raczej zwarcie linii, nie zasilanie.
static unsigned long zanikOd = 0;               // pierwszy pomiar ponizej progu zwarcia (0 = brak)
static unsigned long odswiezLcdO = 0;           // kiedy ponownie zainicjowac LCD (0 = nie)
static bool pierwszyStart = true;

static bool linieWyciszone(unsigned long now) {   // trwa kasowanie lub rozruch czujek po kasowaniu
  if (resetOd) return true;
  if (stabilnaOd && now - stabilnaOd < STABILIZACJA_MS) return true;
  stabilnaOd = 0;
  return false;
}

// Kanal analogowy wejscia (0 = GPIO 35, 1 = GPIO 39) albo -1 = wejscie cyfrowe (transoptor)
static int kanalWejscia(int i) {
  for (int k = 0; k < LICZBA_KANALOW; k++) if (pinWejscia(i) == kanaly[k].pin) return k;
  return -1;
}
static bool analogowe(int i) { return kanalWejscia(i) >= 0; }

static float zmierzLinie(KanalAnalog& c) {      // srednia z PROBKI_ADC odczytow (szum ADC ESP32)
  uint32_t suma = 0;
  for (int k = 0; k < PROBKI_ADC; k++) suma += analogReadMilliVolts(c.pin);
  c.ostMvPin = suma / PROBKI_ADC;
  return c.ostMvPin / 1000.0f * c.dzielnik * c.kalibracja;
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

// Odciecie zasilania linii (przekaznik kanal 2): czujki DOR-40 / ADR-20N gubia pamiec alarmu.
// Obie linie DOR sa zasilane z NC2 - kasowanie dziala na obie naraz.
void kasujZasilanieLinii() {
  digitalWrite(PIN_RESET_LINII, HIGH);
  resetOd = millis(); if (!resetOd) resetOd = 1;
  stabilnaOd = 0;
  Serial.printf("SensorManager: kasowanie czujek - linia bez zasilania przez %d ms\n", RESET_LINII_MS);
}

bool kasowanieLiniiTrwa() { return linieWyciszone(millis()); }
float napiecieLiniiAnalog() {                   // pierwsza uzywana linia analogowa (zgodnosc)
  for (int k = 0; k < LICZBA_KANALOW; k++) if (kanaly[k].uzywany) return kanaly[k].napiecieLinii;
  return 0;
}
float napiecieLiniiWejscia(int idx) { int k = kanalWejscia(idx); return k >= 0 ? kanaly[k].napiecieLinii : 0; }
bool liniaWAlarmie(int idx) { return idx >= 0 && idx < MAX_WEJSC && zatrzask[idx]; }
static bool liniaSprawdzana(int idx) { return analogowe(idx) && wejscieAktywne(idx) && !liniaZablokowana(idx); }
bool liniaZwarta(int idx)    { return liniaSprawdzana(idx) && kanaly[kanalWejscia(idx)].usterka == UST_ZWARCIE; }
bool liniaPrzerwana(int idx) { return liniaSprawdzana(idx) && kanaly[kanalWejscia(idx)].usterka == UST_PRZERWA; }

void initSensors() {
  pinMode(PIN_RESET_LINII, OUTPUT);
  if (pierwszyStart) digitalWrite(PIN_RESET_LINII, LOW);
  for (int k = 0; k < LICZBA_KANALOW; k++) kanaly[k].uzywany = false;
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (wejscieAktywne(i)) {
      int k = kanalWejscia(i);
      if (k >= 0) {
        kanaly[k].uzywany = true;
        pinMode(kanaly[k].pin, INPUT);
        analogSetPinAttenuation(kanaly[k].pin, TLUMIENIE_ADC);   // 0 dB: zakres ok. 0-0,95 V, najdokladniejszy
        Serial.printf("SensorManager: WE%d (GPIO %d, ANALOG DOR-40) = linia L%d, %s\n", i + 1, kanaly[k].pin, liniaNr(i), strefaNazwa(i).c_str());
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
  for (int k = 0; k < LICZBA_KANALOW; k++) {
    KanalAnalog& c = kanaly[k];
    if (!c.uzywany) continue;
    c.napiecieLinii = c.napiecieSzybkie = zmierzLinie(c);
    for (int j = 0; j < OKNO; j++) c.okno[j] = c.napiecieLinii;
    c.oknoIdx = 0; c.wPasmieAlarmu = 0;
  }
  // Po restarcie centrali czujki moga pamietac stary alarm (zasilanie linii nie znika) -> kasowanie na starcie
  if (pierwszyStart) { pierwszyStart = false; kasujZasilanieLinii(); }
}

// Zgodnosc wsteczna: "czy jakakolwiek linia zablokowana" (ekran czuwania)
bool isLineBlocked() { return liczbaBlokad() > 0; }

// Czy wejscie sygnalizuje alarm: cyfrowe = LOW (transoptor), analogowe = napiecie miedzy progami
static bool sygnal(int i) {
  int k = kanalWejscia(i);
  if (k < 0) return digitalRead(pinWejscia(i)) == LOW;
  const KanalAnalog& c = kanaly[k];
  // alarm: mediana w pasmie alarmu, a szybki pomiar nie pokazuje zwarcia (mediana przeskakuje miedzy stanami
  // bez zatrzymywania sie w pasmie alarmu; wyskoki w gore nie blokuja wykrycia alarmu)
  // + co najmniej 60% pomiarow z ostatniej sekundy w pasmie alarmu: prawdziwy alarm jest staly (wyskoki ADC to ok. 25%),
  //   a drgajacy styk zworki daje mieszanke zwarcie / czuwanie z nielicznymi wartosciami posrednimi.
  return c.napiecieLinii  >= PROG_ZWARCIE_V && c.napiecieLinii < PROG_ALARM_V
      && c.napiecieSzybkie >= PROG_ZWARCIE_V && c.wPasmieAlarmu >= OKNO * 6 / 10;
}

// Jeden pomiar kanalu (co 10 ms): mediana z 1 s + szybki filtr
static void przetworzPomiar(KanalAnalog& c, float u) {
  c.napiecieSzybkie = c.napiecieSzybkie * 0.8f + u * 0.2f;
  c.okno[c.oknoIdx] = u; c.oknoIdx = (c.oknoIdx + 1) % OKNO;
  // Mediana zamiast sredniej: pojedyncze wyskoki (zaklocenia od Wi-Fi / zasilania, na sprzecie do +200 mV na pinie)
  // nie przesuwaja wyniku. Kopia okna + nth_element: ok. kilkadziesiat us co 10 ms.
  static float kopia[OKNO];
  memcpy(kopia, c.okno, sizeof(c.okno));
  std::nth_element(kopia, kopia + OKNO / 2, kopia + OKNO);
  c.napiecieLinii = kopia[OKNO / 2];
  c.wPasmieAlarmu = 0;
  for (int j = 0; j < OKNO; j++) if (c.okno[j] >= PROG_ZWARCIE_V && c.okno[j] < PROG_ALARM_V) c.wPasmieAlarmu++;
}

void checkSensors() {
  unsigned long now = millis();

  // Koniec odciecia zasilania -> zasilanie wraca, czujki startuja (linie dalej ignorowane STABILIZACJA_MS)
  if (resetOd && now - resetOd >= RESET_LINII_MS) {
    digitalWrite(PIN_RESET_LINII, LOW);
    resetOd = 0; stabilnaOd = now ? now : 1;
    Serial.println("SensorManager: zasilanie linii przywrocone - rozruch czujek");
  }

  // Pomiar linii analogowych co 10 ms (kazdy = srednia z PROBKI_ADC odczytow):
  //  - wolny: mediana z ostatniej 1 s -> stany czuwanie / alarm / przerwa (szum i wyskoki ADC ESP32),
  //  - szybki: stala czasu ok. 50 ms -> zwarcie i blokada alarmu przy szybkich przejsciach (zwarcie, jego usuniecie),
  //    zeby przejscie przez pasmo alarmu nie wywolalo alarmu.
  static unsigned long ostPomiar = 0;
  if (now - ostPomiar >= 10) {
    ostPomiar = now;
    liczbaPomiarow++;
    float u[LICZBA_KANALOW] = {0};
    bool jestAnalog = false, wszystkieNisko = true;
    for (int k = 0; k < LICZBA_KANALOW; k++) {
      if (!kanaly[k].uzywany) continue;
      u[k] = zmierzLinie(kanaly[k]);
      kanaly[k].napiecieRzecz = u[k];
      jestAnalog = true;
      if (u[k] >= PROG_ZWARCIE_V) wszystkieNisko = false;
    }
#if PIN_ZASILANIE >= 0
    // Zanik zasilania widziany wprost na szynie (niezalezny od linii i od kasowania przekaznikiem)
    napiecieZasil = zmierzZasilanie();
    bool zanikTeraz = napiecieZasil < ZASIL_ZANIK_V;
    bool oceniajZanik = true;
#else
    // Bez pomiaru szyny: WSZYSTKIE linie DOR-40 spadaja do zera tylko na chwile = zanik zasilania
    // (jedna linia nisko = jej zwarcie; dluzej niz 3 s = zwarcie)
    bool zanikTeraz = jestAnalog && wszystkieNisko;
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
#endif
    if (!pominPomiar) {
      for (int k = 0; k < LICZBA_KANALOW; k++) {
        if (!kanaly[k].uzywany) continue;
        float uk = u[k];
#if PIN_ZASILANIE >= 0
        uk = uk * ZASIL_NOMINALNE_V / napiecieZasil;  // kompensacja: linia przeliczona do 12,7 V
#endif
        przetworzPomiar(kanaly[k], uk);
      }
    }
  }
  // Konsola: wpis przy ZMIANIE stanu linii (czuwanie / alarm / przerwa / zwarcie / kasowanie)
  // + wpis kontrolny co LINIA_DIAG_MS (domyslnie 60 s), zeby nie zasmiecac konsoli.
  bool diagTeraz = LINIA_DIAG_MS && now - ostDiag >= LINIA_DIAG_MS;
  for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && analogowe(i)) {
    KanalAnalog& c = kanaly[kanalWejscia(i)];
    const char* stan = linieWyciszone(now) ? "KASOWANIE" : c.napiecieLinii < PROG_ZWARCIE_V ? "ZWARCIE" : c.napiecieLinii < PROG_ALARM_V ? "ALARM"
                     : c.napiecieLinii > PROG_PRZERWA_V ? "PRZERWA / BRAK CZUJKI" : "CZUWANIE";
    if (strcmp(stan, c.kand) != 0) { c.kand = stan; c.kandOd = now; }    // stan musi trwac 0,5 s (bez migania na granicach)
    bool zmiana = strcmp(stan, c.ostStan) != 0 && now - c.kandOd >= 500;
    if (zmiana || diagTeraz) {
      unsigned long dt = now - ostDiag; if (dt == 0) dt = 1;
      if (PIN_ZASILANIE >= 0)
        Serial.printf("LINIA L%d (DOR, GPIO %d): %s%s, U = %.2f V (przy 12,7 V; teraz %.2f V przy szynie %.2f V)\n", liniaNr(i), c.pin,
                      zmiana ? "-> " : "", stan, c.napiecieLinii, c.napiecieRzecz, napiecieZasil);
      else
        Serial.printf("LINIA L%d (DOR, GPIO %d): %s%s, U = %.2f V (pin %u mV, %lu pom./s)\n", liniaNr(i), c.pin, zmiana ? "-> " : "", stan,
                      c.napiecieLinii, (unsigned)c.ostMvPin, (unsigned long)(liczbaPomiarow * 1000UL / dt));
      c.ostStan = stan;
    }
  }
  if (diagTeraz) { ostDiag = now; liczbaPomiarow = 0; }

  if (odswiezLcdO && (long)(now - odswiezLcdO) >= 0) { odswiezLcdO = 0; lcdMgr.begin(); }   // ekran odrysuje sie w 0,5 s

  if (linieWyciszone(now)) return;                                          // kasowanie / rozruch czujek

  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!wejscieAktywne(i) || liniaZablokowana(i)) continue;                // zablokowana = nie sprawdzamy

    int ka = kanalWejscia(i);
    if (ka >= 0) {                                                          // usterki ZWARCIE / PRZERWA (nie alarm)
      KanalAnalog& c = kanaly[ka];
      int k = c.napiecieSzybkie < PROG_ZWARCIE_V ? UST_ZWARCIE : c.napiecieLinii > PROG_PRZERWA_V ? UST_PRZERWA : UST_BRAK;
      if (k != c.usterkaKand) { c.usterkaKand = k; c.usterkaOd = now ? now : 1; }
      if (k != c.usterka && now - c.usterkaOd >= USTERKA_LINII_MS) {
        c.usterka = k;
        const char* co = k == UST_ZWARCIE ? "ZWARCIE LINII" : k == UST_PRZERWA ? "PRZERWA LINII" : "LINIA SPRAWNA";
        logger.addEvent(co, "L" + String(liniaNr(i)));
        Serial.printf("SensorManager: L%d %s (U = %.2f V)\n", liniaNr(i), co, c.napiecieLinii);
      }
    }

    if (zatrzask[i]) {
      // Strefa w tescie: po ustaniu sygnalu czujka od razu gotowa do kolejnej proby.
      // DOR-40 sam trzyma alarm -> kasujemy go odcieciem zasilania (po 3 s gotowy do kolejnej proby).
      if (strefaWTescie(strefaNr(i))) {
        if (!sygnal(i)) { zatrzask[i] = false; niskiOd[i] = 0; }
        else if (ka >= 0) { zatrzask[i] = false; niskiOd[i] = 0; kasujZasilanieLinii(); return; }
      }
      continue;
    }
    if (sygnal(i)) {
      if (niskiOd[i] == 0) niskiOd[i] = now ? now : 1;
      else if (now - niskiOd[i] >= (ka >= 0 ? FILTR_ANALOG_MS : FILTR_MS)) {
        zatrzask[i] = true;
        if (ka >= 0) Serial.printf("SensorManager: ALARM z linii L%d (WE%d, DOR-40 GPIO %d, U = %.2f V)\n", liniaNr(i), i + 1, kanaly[ka].pin, kanaly[ka].napiecieLinii);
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
