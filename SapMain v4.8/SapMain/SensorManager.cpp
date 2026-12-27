#include "SensorManager.h"
#include <algorithm>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_task_wdt.h>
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
// v4.1.4: wejscia cyfrowe NIEalarmowe (usterka / techniczne / inne) - stan biezacy, bez pamieci (zatrzasku)
static bool weStan[MAX_WEJSC] = {false};
static unsigned long weZmianaOd[MAX_WEJSC] = {0};
static const unsigned long FILTR_MS = 100;     // sygnal musi trwac >= 100 ms (odpornosc na zaklocenia)
static const unsigned long FILTR_ANALOG_MS = 1000;  // linia DOR-40: alarm musi byc stabilny 1 s (czujka i tak trzyma alarm
                                                    // do odciecia zasilania; drgajacy styk przy zwieraniu - nie)

// --- v2.9: linie analogowe (DOR-40) i kasowanie czujek przez odciecie zasilania linii ---
// 10.12: DWIE linie analogowe - GPIO 35 (dzielnik 18,2) i GPIO 39 (dzielnik 17,4). Kazda ma wlasny filtr i stan.
#if PIN_ZASILANIE < 0
#error "v4.1.8: centrala wymaga pomiaru szyny 12 V (PIN_ZASILANIE)"
#endif
// v4.1.8: pomiar w OSOBNYM ZADANIU FreeRTOS (rdzen 1, priorytet wyzszy niz petla glowna), rowno co 10 ms
// (vTaskDelayUntil) = 100 pomiarow/s niezaleznie od obciazenia petli glownej (LCD, siec, DSO).
static const int OKRES_POMIARU_MS = 10;
static const int OKNO = 100;                    // 100 pomiarow co 10 ms = mediana z 1 s
enum { UST_BRAK = 0, UST_ZWARCIE, UST_PRZERWA };
struct KanalAnalog {
  uint8_t pin; float dzielnik; float kalibracja; float rSzer; float rDziel;   // rezystory w kOhm
  bool  uzywany = false;                        // jakies AKTYWNE wejscie ma ten pin
  float pradLinii = 0;                          // [mA] wolny pomiar: MEDIANA z ostatnich OKNO pomiarow
  float pradSzybki = 0;                         // [mA] szybki pomiar (wygladzanie wykladnicze) - zwarcie
  float napiecieRzecz = 0;                      // [V] ostatni pomiar (diagnostyka)
  uint32_t ostMvPin = 0;                        // [mV] srednia na pinie (diagnostyka)
  float okno[OKNO]; int oknoIdx = 0;
  float ostSurowy = 0;                          // v4.2: ostatni pomiar przed filtrami (rejestrator)
  int   wejscie = -1;                           // v4.2: indeks wejscia (linii) na tym kanale
  int   wPasmieAlarmu = 0;                      // ile pomiarow z okna w pasmie alarmu
  int   usterka = UST_BRAK, usterkaKand = UST_BRAK; unsigned long usterkaOd = 0;
  const char* ostStan = ""; const char* kand = ""; unsigned long kandOd = 0;   // wpisy na konsoli
};
static KanalAnalog kanaly[2] = {
  { PIN_LINIA_ANALOG,  DZIELNIK_LINII,  KALIBRACJA_LINII,  R_SZER_L1, R_GORA_L1 + R_DOL_L1 },
  { PIN_LINIA_ANALOG2, DZIELNIK_LINII2, KALIBRACJA_LINII2, R_SZER_L2, R_GORA_L2 + R_DOL_L2 },
};
static const int LICZBA_KANALOW = 2;

static float napiecieZasil = ZASIL_NOMINALNE_V; // [V] szyna 12 V (gdy PIN_ZASILANIE >= 0)
static bool szynaOk = false;                    // pomiar szyny wiarygodny; inaczej przyjete 12,7 V i usterka POMIAR SZYNY
// v4.1.8: jedne progi (bez progow zastepczych)
static inline float progPrzerwa() { return PROG_PRZERWA_MA; }
static inline float progAlarm()   { return PROG_ALARM_MA; }
static inline float progZwarcie() { return PROG_ZWARCIE_MA; }

// --- v4.1.8: zadanie pomiarowe i wspolne dane ---
// Zadanie pomiarowe zapisuje: kanaly[].pradLinii/pradSzybki/okno/wPasmieAlarmu/napiecieRzecz/ostMvPin,
// napiecieZasil, szynaOk, liczniki. Petla glowna czyta je tylko pod mutexem (kopia "migawka").
static SemaphoreHandle_t mtx = nullptr;
static TaskHandle_t zadaniePomiaru = nullptr;
static volatile bool wdtPomiaru = false;        // zadanie dopisane do watchdoga (po setupWatchdog)
static volatile uint32_t pomiarMaxUs = 0;       // najdluzszy pojedynczy pomiar (diagnostyka)
static volatile unsigned long zdarzZanikMs = 0; // zadanie -> petla: koniec zaniku szyny (czas trwania, 0 = brak)
static volatile int zdarzSzyna = -1;            // zadanie -> petla: zmiana wiarygodnosci pomiaru szyny (0/1, -1 = brak)
static const uint32_t rozruchMs = STABILIZACJA_MS;      // v4.1.9: czas rozruchu czujek po kasowaniu (1 s)
static const uint32_t odciecieMs = RESET_LINII_MS;     // v4.1.9: czas odciecia zasilania linii (0,5 s)
struct Migawka { float pradLinii, pradSzybki, napiecieRzecz; uint32_t ostMvPin; int wPasmieAlarmu; };
static Migawka mig[2];                          // kopia dla petli glownej (ocena stanow, konsola, diagnostyka)
static float migSzyna = ZASIL_NOMINALNE_V; static bool migSzynaOk = false;
static uint32_t ostMvZas = 0;
static volatile unsigned long resetOd = 0;      // poczatek odciecia zasilania (0 = brak); czytane tez przez zadanie pomiarowe
static volatile unsigned long stabilnaOd = 0;   // koniec odciecia -> linie ignorowane do STABILIZACJA_MS
static unsigned long ostDiag = 0;
static volatile uint32_t pomiaryRazem = 0;      // licznik pomiarow (konsola i strona diagnostyczna: pomiary/s)
static uint32_t pomiaryDiag = 0;                // stan licznika przy ostatnim wpisie kontrolnym
// Chwilowy zanik szyny 12 V (np. przelaczenie zasilacz -> akumulator przekaznikiem): linie DOR-40 sa zasilane
// z tej samej szyny, wiec ich pomiar spada na chwile do zera. Wyswietlacz LCD i DFPlayer (zasilane z 5 V) resetuja sie
// wtedy same -> trzeba je zainicjowac ponownie. Zanik dluzszy niz 3 s to raczej zwarcie linii, nie zasilanie.
static unsigned long zanikOd = 0;               // pierwszy pomiar ponizej progu zwarcia (0 = brak)
static unsigned long odswiezLcdO = 0;           // kiedy ponownie zainicjowac LCD (0 = nie)
static bool pierwszyStart = true;

static bool linieWyciszone(unsigned long now) {   // trwa kasowanie lub rozruch czujek po kasowaniu
  if (resetOd) return true;
  if (stabilnaOd && now - stabilnaOd < rozruchMs) return true;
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
// v4.1: prad linii [mA] z napiecia szyny i wezla C (rezystory w kOhm); odjety prad dzielnika pomiarowego
static float pradZNapiec(const KanalAnalog& c, float uSzyny, float uC) {
  return (uSzyny - uC) / c.rSzer - uC / c.rDziel;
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
float napiecieSzyny() { return migSzyna; }
uint32_t rozruchLiniiMs() { return rozruchMs; }
uint32_t odciecieLiniiMs() { return odciecieMs; }

// Odciecie zasilania linii (przekaznik kanal 2): czujki DOR-40 / ADR-20N gubia pamiec alarmu.
// Obie linie DOR sa zasilane z NC1 - kasowanie dziala na obie naraz.
void kasujZasilanieLinii() {
  digitalWrite(PIN_RESET_LINII, HIGH);
  resetOd = millis(); if (!resetOd) resetOd = 1;
  stabilnaOd = 0;
  Serial.printf("SensorManager: kasowanie czujek - linia bez zasilania przez %lu ms\n", (unsigned long)odciecieMs);
}

bool kasowanieLiniiTrwa() { return linieWyciszone(millis()); }
bool  szynaMierzona() { return migSzynaOk; }
float pradLiniiKanalu(int k) { return k >= 0 && k < LICZBA_KANALOW && kanaly[k].uzywany ? mig[k].pradLinii : 0; }
bool liniaWAlarmie(int idx) { return idx >= 0 && idx < MAX_WEJSC && zatrzask[idx]; }
bool wejscieWUsterce(int idx) { return wejscieUsterkowe(idx) && !liniaZablokowana(idx) && weStan[idx]; }
bool wejscieAktywneTeraz(int idx) { return idx >= 0 && idx < MAX_WEJSC && weStan[idx]; }
static bool liniaSprawdzana(int idx) { return analogowe(idx) && wejscieAktywne(idx) && !liniaZablokowana(idx); }
bool liniaZwarta(int idx)    { return liniaSprawdzana(idx) && kanaly[kanalWejscia(idx)].usterka == UST_ZWARCIE; }
bool liniaPrzerwana(int idx) { return liniaSprawdzana(idx) && kanaly[kanalWejscia(idx)].usterka == UST_PRZERWA; }

static void zrobMigawke() {                     // wolane pod mutexem
  for (int k = 0; k < LICZBA_KANALOW; k++) {
    const KanalAnalog& c = kanaly[k];
    mig[k] = { c.pradLinii, c.pradSzybki, c.napiecieRzecz, c.ostMvPin, c.wPasmieAlarmu };
  }
  migSzyna = napiecieZasil; migSzynaOk = szynaOk;
}

static void jedenPomiar();
static void zadaniePomiaroweFn(void*) {
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&t, pdMS_TO_TICKS(OKRES_POMIARU_MS));   // rowno co 10 ms (liczone od poprzedniego budzenia)
    if (wdtPomiaru) esp_task_wdt_reset();
    uint32_t t0 = micros();
    xSemaphoreTake(mtx, portMAX_DELAY);
    jedenPomiar();
    xSemaphoreGive(mtx);
    uint32_t d = micros() - t0; if (d > pomiarMaxUs) pomiarMaxUs = d;
  }
}
// Wywolywane z setupWatchdog() (watchdog jest juz skonfigurowany): zadanie pomiarowe tez nadzorowane
void sensoryWatchdog() {
  if (zadaniePomiaru && esp_task_wdt_add(zadaniePomiaru) == ESP_OK) {
    wdtPomiaru = true;
    Serial.println("WATCHDOG: nadzor zadania pomiarowego linii.");
  }
}

void initSensors() {
  if (!mtx) mtx = xSemaphoreCreateMutex();
  xSemaphoreTake(mtx, portMAX_DELAY);            // zadanie pomiarowe czeka na koniec konfiguracji
  pinMode(PIN_RESET_LINII, OUTPUT);
  if (pierwszyStart) digitalWrite(PIN_RESET_LINII, LOW);
  for (int k = 0; k < LICZBA_KANALOW; k++) { kanaly[k].uzywany = false; kanaly[k].wejscie = -1; }
  for (int i = 0; i < MAX_WEJSC; i++) {
    if (wejscieAktywne(i)) {
      int k = kanalWejscia(i);
      if (k >= 0) {
        kanaly[k].uzywany = true; if (kanaly[k].wejscie < 0) kanaly[k].wejscie = i;
        pinMode(kanaly[k].pin, INPUT);
        analogSetPinAttenuation(kanaly[k].pin, TLUMIENIE_ADC);   // 0 dB: zakres ok. 0-0,95 V, najdokladniejszy
        Serial.printf("SensorManager: %s (GPIO %d, linia dozorowa) = strefa %s\n", oznWejscia(i).c_str(), kanaly[k].pin, strefaNazwa(i).c_str());
      } else {
        pinMode(pinWejscia(i), INPUT_PULLUP);
        Serial.printf("SensorManager: %s (GPIO %d, transoptor) = %s, strefa %s\n", oznWejscia(i).c_str(), pinWejscia(i), typNazwa(i).c_str(), strefaNazwa(i).c_str());
      }
    }
    niskiOd[i] = 0; weStan[i] = false; weZmianaOd[i] = 0;
  }
  pinMode(PIN_ZASILANIE, INPUT);
  analogSetPinAttenuation(PIN_ZASILANIE, TLUMIENIE_ADC);
  napiecieZasil = zmierzZasilanie();
  szynaOk = napiecieZasil >= ZASIL_ZANIK_V;
  Serial.printf("SensorManager: pomiar szyny 12 V na GPIO %d: %.2f V%s\n", PIN_ZASILANIE, napiecieZasil, szynaOk ? "" : " - ZA MALO, przyjeto 12,7 V");
  for (int k = 0; k < LICZBA_KANALOW; k++) {
    KanalAnalog& c = kanaly[k];
    if (!c.uzywany) continue;
    c.napiecieRzecz = zmierzLinie(c);
    c.pradLinii = c.pradSzybki = pradZNapiec(c, szynaOk ? napiecieZasil : ZASIL_NOMINALNE_V, c.napiecieRzecz);
    for (int j = 0; j < OKNO; j++) c.okno[j] = c.pradLinii;
    c.oknoIdx = 0; c.wPasmieAlarmu = 0;
  }
  zrobMigawke();
  xSemaphoreGive(mtx);
  if (!zadaniePomiaru) {
    // Rdzen 1 (jak petla glowna), priorytet 3 > 1 (petla): co 10 ms zadanie przerywa petle na ok. 1-2 ms.
    xTaskCreatePinnedToCore(zadaniePomiaroweFn, "PomiarTask", 4096, NULL, 3, &zadaniePomiaru, 1);
    Serial.printf("SensorManager: zadanie pomiarowe co %d ms (rdzen 1, priorytet 3)\n", OKRES_POMIARU_MS);
  }
  // Po restarcie centrali czujki moga pamietac stary alarm (zasilanie linii nie znika) -> kasowanie na starcie
  if (pierwszyStart) { pierwszyStart = false; kasujZasilanieLinii(); }
}

// Zgodnosc wsteczna: "czy jakakolwiek linia zablokowana" (ekran czuwania)
bool isLineBlocked() { return liczbaBlokad() > 0; }

// Czy wejscie sygnalizuje alarm: cyfrowe = LOW (transoptor), analogowe = prad miedzy progami
static bool sygnal(int i) {
  int k = kanalWejscia(i);
  if (k < 0) return digitalRead(pinWejscia(i)) == LOW;
  const Migawka& c = mig[k];
  // alarm: mediana w pasmie alarmu, a szybki pomiar nie pokazuje zwarcia (mediana przeskakuje miedzy stanami
  // bez zatrzymywania sie w pasmie alarmu; wyskoki w gore nie blokuja wykrycia alarmu)
  // + co najmniej 60% pomiarow z ostatniej sekundy w pasmie alarmu: prawdziwy alarm jest staly (wyskoki ADC to ok. 25%),
  //   a drgajacy styk zworki daje mieszanke zwarcie / czuwanie z nielicznymi wartosciami posrednimi.
  return c.pradLinii >= progAlarm() && c.pradLinii < progZwarcie()
      && c.pradSzybki < progZwarcie() && c.wPasmieAlarmu >= OKNO * 6 / 10;
}

// Jeden pomiar kanalu (co 10 ms, zadanie pomiarowe): mediana z 1 s + szybki filtr
static void przetworzPomiar(KanalAnalog& c, float i) {   // i = prad linii [mA]
  c.pradSzybki = c.pradSzybki * 0.8f + i * 0.2f;
  c.okno[c.oknoIdx] = i; c.oknoIdx = (c.oknoIdx + 1) % OKNO;
  // Mediana zamiast sredniej: pojedyncze wyskoki (zaklocenia od Wi-Fi / zasilania, na sprzecie do +200 mV na pinie)
  // nie przesuwaja wyniku. Kopia okna + nth_element: ok. kilkadziesiat us co 10 ms.
  static float kopia[OKNO];
  memcpy(kopia, c.okno, sizeof(c.okno));
  std::nth_element(kopia, kopia + OKNO / 2, kopia + OKNO);
  c.pradLinii = kopia[OKNO / 2];
  c.wPasmieAlarmu = 0;
  for (int j = 0; j < OKNO; j++) if (c.okno[j] >= progAlarm() && c.okno[j] < progZwarcie()) c.wPasmieAlarmu++;
}

// ---------------------------------------------------------------------
//  v4.2: REJESTRATOR POMIAROW (do wykresow w pracy)
//  Uzbrajany z menu TESTOWANIE (ALARM / ZWARCIE / KASOWANIE). Zadanie pomiarowe zapisuje kazdy pomiar
//  obu linii do bufora kolowego; po zdarzeniu zapisuje jeszcze 15 s, razem 20 s (5 s przed zdarzeniem).
//  Petla glowna wysyla potem dane na konsole (linie "REJ ..."), po 8 pomiarow w linii, co 100 ms.
//  Jednostka: 0,01 mA. Flagi: 1 = kasowanie/rozruch (linie nieoceniane), 2 = alarm linii zgloszony,
//  4 = usterka ZWARCIE, 8 = usterka PRZERWA.
// ---------------------------------------------------------------------
static const int REJ_PRZED = 500, REJ_PO = 1500, REJ_N = REJ_PRZED + REJ_PO;
struct RejProbka { int16_t r[2], m[2], f[2]; uint8_t fl[2]; };
static RejProbka rej[REJ_N];                    // ok. 28 KB
static volatile int rejTryb = 0;                // 0 = wyl, 1 = alarm, 2 = zwarcie, 3 = kasowanie
static volatile int rejStan = 0;                // 0 = nic, 1 = uzbrojony, 2 = po zdarzeniu, 3 = gotowy, 4 = wysylanie
static int rejIdx = 0, rejZapisane = 0, rejPozostalo = 0, rejTrig = 0, rejStart = 0, rejIle = 0, rejWyslane = 0;
static const char* const REJ_NAZWA[4] = {"WYL", "ALARM", "ZWARCIE", "KASOW."};
static int16_t doSetnych(float mA) { float v = mA * 100.0f; if (v > 32000) v = 32000; if (v < -32000) v = -32000; return (int16_t)lroundf(v); }

static void rejestratorPomiar(unsigned long now) {   // zadanie pomiarowe, pod mutexem
  if (rejStan != 1 && rejStan != 2) return;
  RejProbka& p = rej[rejIdx];
  bool wycisz = resetOd || (stabilnaOd && now - stabilnaOd < rozruchMs);
  static float ostMed[2] = {0, 0}, ostSzyb[2] = {0, 0}; static bool ostOdc = false;
  bool wyzwol = false;
  for (int k = 0; k < LICZBA_KANALOW; k++) {
    const KanalAnalog& c = kanaly[k];
    p.r[k] = doSetnych(c.ostSurowy); p.m[k] = doSetnych(c.pradLinii); p.f[k] = doSetnych(c.pradSzybki);
    uint8_t fl = wycisz ? 1 : 0;
    if (c.wejscie >= 0 && zatrzask[c.wejscie]) fl |= 2;
    if (c.usterka == UST_ZWARCIE) fl |= 4;
    if (c.usterka == UST_PRZERWA) fl |= 8;
    p.fl[k] = fl;
    if (c.uzywany && rejStan == 1 && rejZapisane >= REJ_PRZED) {
      if (rejTryb == 1 && ostMed[k] < progAlarm() && c.pradLinii >= progAlarm() && c.pradLinii < progZwarcie()) wyzwol = true;
      if (rejTryb == 2 && ostSzyb[k] < progZwarcie() && c.pradSzybki >= progZwarcie()) wyzwol = true;
    }
    ostMed[k] = c.pradLinii; ostSzyb[k] = c.pradSzybki;
  }
  bool odc = resetOd != 0;
  if (rejTryb == 3 && rejStan == 1 && rejZapisane >= REJ_PRZED && odc && !ostOdc) wyzwol = true;
  ostOdc = odc;
  rejIdx = (rejIdx + 1) % REJ_N; rejZapisane++;
  if (rejStan == 1 && wyzwol) { rejStan = 2; rejPozostalo = REJ_PO - 1; rejTrig = rejZapisane - 1; return; }
  if (rejStan == 2 && --rejPozostalo <= 0) {
    rejIle = rejZapisane < REJ_N ? rejZapisane : REJ_N;
    rejStart = rejZapisane < REJ_N ? 0 : rejIdx;                 // najstarsza probka
    rejTrig = rejTrig - (rejZapisane - rejIle);                  // indeks zdarzenia w wysylanych danych
    rejStan = 3;
  }
}
int  rejestratorTryb() { return rejTryb; }
bool rejestratorZajety() { return rejStan >= 2; }
const char* rejestratorNazwa() { return REJ_NAZWA[rejTryb & 3]; }
void rejestratorUstaw(int tryb) {                    // z menu: 0 = wyl, 1..3 = uzbrojenie na zdarzenie
  xSemaphoreTake(mtx, portMAX_DELAY);
  rejTryb = tryb & 3; rejIdx = 0; rejZapisane = 0; rejWyslane = 0;
  rejStan = rejTryb ? 1 : 0;
  xSemaphoreGive(mtx);
  Serial.printf("REJESTRATOR: %s\n", rejTryb ? (String("uzbrojony, zdarzenie: ") + REJ_NAZWA[rejTryb]).c_str() : "wylaczony");
}
static void rejestratorTick(unsigned long now) {     // petla glowna: komunikaty i wysylanie danych
  static int ostStan = 0; static unsigned long ostWys = 0;
  int st = rejStan;
  if (st == 2 && ostStan == 1) Serial.printf("REJESTRATOR: zdarzenie %s - zapis jeszcze 15 s\n", REJ_NAZWA[rejTryb & 3]);
  ostStan = st;
  if (st == 3) {
    rejStan = 4; rejWyslane = 0; ostWys = now;
    Serial.printf("REJ START zdarzenie=%s n=%d zdarzenie_idx=%d okres=10ms jedn=0.01mA "
                  "kolumny: L1 surowy,mediana,szybki,flagi | L2 surowy,mediana,szybki,flagi\n",
                  REJ_NAZWA[rejTryb & 3], rejIle, rejTrig);
    return;
  }
  if (st != 4 || now - ostWys < 100) return;
  ostWys = now;
  char linia[400]; int n = snprintf(linia, sizeof(linia), "REJ %04d:", rejWyslane);
  for (int j = 0; j < 8 && rejWyslane < rejIle; j++, rejWyslane++) {
    const RejProbka& p = rej[(rejStart + rejWyslane) % REJ_N];
    n += snprintf(linia + n, sizeof(linia) - n, " %d,%d,%d,%d,%d,%d,%d,%d;",
                  p.r[0], p.m[0], p.f[0], p.fl[0], p.r[1], p.m[1], p.f[1], p.fl[1]);
  }
  Serial.println(linia);
  if (rejWyslane >= rejIle) {
    Serial.println("REJ KONIEC");
    rejStan = 0; rejTryb = 0;
  }
}

// Jeden pomiar (zadanie pomiarowe, pod mutexem): linie + szyna, filtry, wykrycie zaniku szyny.
// Bez logowania i bez Serial - zdarzenia przekazywane do petli glownej (zdarzZanikMs, zdarzSzyna).
static void jedenPomiar() {
  unsigned long now = millis();
  pomiaryRazem++;
  float u[LICZBA_KANALOW] = {0};
  bool jestAnalog = false, wszystkieNisko = true;
  for (int k = 0; k < LICZBA_KANALOW; k++) {
    if (!kanaly[k].uzywany) continue;
    u[k] = zmierzLinie(kanaly[k]);
    kanaly[k].napiecieRzecz = u[k];
    jestAnalog = true;
    if (u[k] >= LINIA_ZANIK_V) wszystkieNisko = false;
  }
  // Zanik zasilania widziany wprost na szynie (niezalezny od linii i od kasowania przekaznikiem)
  float uz = zmierzZasilanie();
  napiecieZasil = napiecieZasil * 0.7f + uz * 0.3f;       // lekkie wygladzenie szumu ADC
  if (uz < ZASIL_ZANIK_V) napiecieZasil = uz;             // zanik widziany od razu
  // Szyna "nisko", a linia ma napiecie = niesprawny pomiar szyny (np. odlaczony dzielnik), nie zanik zasilania
  bool pomiarZly = napiecieZasil < ZASIL_ZANIK_V && jestAnalog && !wszystkieNisko;
  // v4.1.10: przy niesprawnym pomiarze szyny i odcietych liniach (kasowanie PK1) nic nie wiadomo o zasilaniu:
  // linie sa nisko z powodu PK1, a szyna "nisko" z powodu usterki pomiaru -> to NIE jest zanik zasilania
  if (resetOd && !szynaOk) pomiarZly = true;
  bool zanikTeraz = napiecieZasil < ZASIL_ZANIK_V && !pomiarZly;
  static unsigned long zmianaOd = 0;
  bool noweOk = !pomiarZly && !zanikTeraz;
  if (zanikTeraz || noweOk == szynaOk) zmianaOd = 0;
  else if (!zmianaOd) zmianaOd = now ? now : 1;
  else if (now - zmianaOd >= 1000) {                      // zmiana dopiero po 1 s
    zmianaOd = 0; szynaOk = noweOk; zdarzSzyna = szynaOk ? 1 : 0;
    for (int k = 0; k < LICZBA_KANALOW; k++) if (kanaly[k].uzywany) {   // okno od nowa w nowej skali
      kanaly[k].pradLinii = kanaly[k].pradSzybki = pradZNapiec(kanaly[k], szynaOk ? napiecieZasil : ZASIL_NOMINALNE_V, u[k]);
      for (int j = 0; j < OKNO; j++) kanaly[k].okno[j] = kanaly[k].pradLinii;
    }
  }
  if (zanikTeraz) { if (!zanikOd) zanikOd = now ? now : 1; }
  else if (zanikOd) { unsigned long trwal = now - zanikOd; zanikOd = 0; zdarzZanikMs = trwal ? trwal : 1; }
  if (!zanikTeraz && !zmianaOd) {                         // bez pewnej szyny nie liczymy pradu - ostatnie pomiary zostaja
    for (int k = 0; k < LICZBA_KANALOW; k++) {
      if (!kanaly[k].uzywany) continue;
      kanaly[k].ostSurowy = pradZNapiec(kanaly[k], szynaOk ? napiecieZasil : ZASIL_NOMINALNE_V, u[k]);
      przetworzPomiar(kanaly[k], kanaly[k].ostSurowy);
    }
  }
  rejestratorPomiar(now);
}

void checkSensors() {
  unsigned long now = millis();

  // Koniec odciecia zasilania -> zasilanie wraca, czujki startuja (linie dalej ignorowane przez czas rozruchu)
  if (resetOd && now - resetOd >= odciecieMs) {
    digitalWrite(PIN_RESET_LINII, LOW);
    resetOd = 0; stabilnaOd = now ? now : 1;
    Serial.printf("SensorManager: zasilanie linii przywrocone - rozruch czujek (%lu ms)\n", (unsigned long)rozruchMs);
  }

  // v4.1.8: kopia wynikow zadania pomiarowego (krotko pod mutexem) + odbior zdarzen
  xSemaphoreTake(mtx, portMAX_DELAY);
  zrobMigawke();
  unsigned long zanikMs = zdarzZanikMs; zdarzZanikMs = 0;
  int szynaZm = zdarzSzyna; zdarzSzyna = -1;
  xSemaphoreGive(mtx);

  if (szynaZm >= 0) {
    Serial.printf("SensorManager: pomiar szyny 12 V %s\n", szynaZm ? "sprawny" : "NIESPRAWNY - przyjeto 12,7 V (usterka USZK. POM. SZYNY)");
    logger.addEvent(szynaZm ? "POMIAR SZYNY OK" : "USTERKA POM.SZYNY", String(migSzyna, 2) + "V");
  }
  if (zanikMs) {
    Serial.printf("SensorManager: zanik zasilania 12 V (ok. %lu ms) - ponowna inicjalizacja LCD i DSO\n", zanikMs);
    logger.addEvent("ZANIK ZASIL.", zanikMs < ZANIK_ZASILANIA_MAX_MS ? "CHWILOWY" : "DLUGI");
    odswiezLcdO = now + 300;               // LCD potrzebuje chwili na rozruch po powrocie zasilania
    dsoPoZanikuZasilania();
  }

  // Konsola: wpis przy ZMIANIE stanu linii (czuwanie / alarm / przerwa / zwarcie / kasowanie)
  // + wpis kontrolny co LINIA_DIAG_MS (domyslnie 60 s), zeby nie zasmiecac konsoli.
  bool diagTeraz = LINIA_DIAG_MS && now - ostDiag >= LINIA_DIAG_MS;
  for (int i = 0; i < MAX_WEJSC; i++) if (wejscieAktywne(i) && analogowe(i)) {
    KanalAnalog& c = kanaly[kanalWejscia(i)];         // c: stan konsoli (petla), m: wyniki pomiaru
    const Migawka& m = mig[kanalWejscia(i)];
    const char* stan = linieWyciszone(now) ? "KASOWANIE" : m.pradLinii >= progZwarcie() ? "ZWARCIE" : m.pradLinii >= progAlarm() ? "ALARM"
                     : m.pradLinii < progPrzerwa() ? "PRZERWA / BRAK CZUJKI" : "CZUWANIE";
    if (strcmp(stan, c.kand) != 0) { c.kand = stan; c.kandOd = now; }    // stan musi trwac 0,5 s (bez migania na granicach)
    bool zmiana = strcmp(stan, c.ostStan) != 0 && now - c.kandOd >= 500;
    if (zmiana || diagTeraz) {
      unsigned long dt = now - ostDiag; if (dt == 0) dt = 1;
      Serial.printf("LINIA L%d (DOR, GPIO %d): %s%s, I = %.2f mA, U = %.2f V, szyna %.2f V%s (pin %u mV, %lu pom./s)\n",
                    liniaNr(i), c.pin, zmiana ? "-> " : "", stan, m.pradLinii, m.napiecieRzecz,
                    migSzynaOk ? migSzyna : ZASIL_NOMINALNE_V, migSzynaOk ? "" : " (przyjeta)",
                    (unsigned)m.ostMvPin, (unsigned long)((pomiaryRazem - pomiaryDiag) * 1000UL / dt));
      c.ostStan = stan;
    }
  }
  if (diagTeraz) { ostDiag = now; pomiaryDiag = pomiaryRazem; }

  rejestratorTick(now);                                                       // v4.2
  if (odswiezLcdO && (long)(now - odswiezLcdO) >= 0) { odswiezLcdO = 0; lcdMgr.begin(); }   // ekran odrysuje sie w 0,5 s

  if (linieWyciszone(now)) return;                                          // kasowanie / rozruch czujek

  for (int i = 0; i < MAX_WEJSC; i++) {
    if (!wejscieAktywne(i) || liniaZablokowana(i)) continue;                // zablokowana = nie sprawdzamy

    int ka = kanalWejscia(i);
    if (ka >= 0) {                                                          // usterki ZWARCIE / PRZERWA (nie alarm)
      KanalAnalog& c = kanaly[ka];
      const Migawka& m = mig[ka];
      int k = m.pradSzybki >= progZwarcie() ? UST_ZWARCIE : m.pradLinii < progPrzerwa() ? UST_PRZERWA : UST_BRAK;
      if (k != c.usterkaKand) { c.usterkaKand = k; c.usterkaOd = now ? now : 1; }
      if (k != c.usterka && now - c.usterkaOd >= USTERKA_LINII_MS) {
        c.usterka = k;
        const char* co = k == UST_ZWARCIE ? "ZWARCIE LINII" : k == UST_PRZERWA ? "PRZERWA LINII" : "LINIA SPRAWNA";
        logger.addEvent(co, oznWejscia(i));
        Serial.printf("SensorManager: %s %s (I = %.2f mA)\n", oznWejscia(i).c_str(), co, m.pradLinii);
      }
    }

    // v4.1.4: wejscie cyfrowe nie-alarmowe: zmiana stanu -> wpis w pamieci zdarzen (bez alarmu i bez zatrzasku)
    if (ka < 0 && !wejscieAlarmowe(i)) {
      bool teraz = sygnal(i);
      if (teraz == weStan[i]) { weZmianaOd[i] = 0; continue; }
      if (!weZmianaOd[i]) { weZmianaOd[i] = now ? now : 1; continue; }
      if (now - weZmianaOd[i] < FILTR_MS) continue;
      weStan[i] = teraz; weZmianaOd[i] = 0;
      if (wejscieUsterkowe(i)) logger.addEvent(teraz ? "USTERKA WEJSCIA" : "WEJSCIE SPRAWNE", oznWejscia(i));
      else logger.addEvent(oznWejscia(i) + (teraz ? " AKTYWNE" : " SPOKOJNE"), strefaNazwa(i));
      Serial.printf("SensorManager: %s (%s) -> %s\n", oznWejscia(i).c_str(), typNazwa(i).c_str(), teraz ? "AKTYWNE" : "SPOKOJNE");
      continue;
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
        if (ka >= 0) Serial.printf("SensorManager: ALARM z linii %s (GPIO %d, I = %.2f mA)\n", oznWejscia(i).c_str(), kanaly[ka].pin, mig[ka].pradLinii);
        else Serial.printf("SensorManager: ALARM z wejscia %s (%s, GPIO %d)\n", oznWejscia(i).c_str(), typNazwa(i).c_str(), pinWejscia(i));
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

// ---------------------------------------------------------------------
//  v4.1.4: dane dla strony diagnostycznej (fragment JSON)
//  "sz":szyna V,"szOk":0/1,"pps":pomiary/s,"li":[{"o":"L1","I":mA,"If":mA,"U":V,"mv":mV,"st":"CZUWANIE","al":0}],
//  "we":[{"o":"WE8","t":"CZUJKA AUTONOM.","pin":4,"lvl":1,"on":0,"al":0}]
// ---------------------------------------------------------------------
int diagSensorsJson(char* b, int size, int czesc) {
  static unsigned long ostT = 0; static uint32_t ostN = 0;
  unsigned long now = millis();
  unsigned long dt = now - ostT; if (dt == 0) dt = 1;
  unsigned long pps = ostT ? (unsigned long)((pomiaryRazem - ostN) * 1000UL / dt) : 0;
  if (czesc == 0) { ostT = now; ostN = pomiaryRazem; }
  int n = snprintf(b, size, "\"sz\":%.2f,\"szOk\":%d,\"pps\":%lu,\"kas\":%d,\"rozr\":%lu,\"pomMaxUs\":%lu,\"stPom\":%u,\"li\":[",
                   migSzyna, migSzynaOk ? 1 : 0, pps, linieWyciszone(now) ? 1 : 0, (unsigned long)rozruchMs, (unsigned long)pomiarMaxUs,
                   zadaniePomiaru ? (unsigned)uxTaskGetStackHighWaterMark(zadaniePomiaru) : 0);
  if (czesc == 0) pomiarMaxUs = 0;
  bool pierwsza = true;
  for (int i = 0; i < MAX_WEJSC && n < size - 200; i++) {
    if (!wejscieAktywne(i) || !analogowe(i)) continue;
    KanalAnalog& c = kanaly[kanalWejscia(i)];
    const Migawka& m = mig[kanalWejscia(i)];
    const char* st = c.usterka == UST_ZWARCIE ? "ZWARCIE" : c.usterka == UST_PRZERWA ? "PRZERWA" : zatrzask[i] ? "ALARM" : "CZUWANIE";
    n += snprintf(b + n, size - n, "%s{\"o\":\"%s\",\"I\":%.2f,\"If\":%.2f,\"U\":%.2f,\"mv\":%u,\"st\":\"%s\",\"bl\":%d}",
                  pierwsza ? "" : ",", oznWejscia(i).c_str(), m.pradLinii, m.pradSzybki, m.napiecieRzecz, (unsigned)m.ostMvPin, st,
                  liniaZablokowana(i) ? 1 : 0);
    pierwsza = false;
  }
  n += snprintf(b + n, size - n, "]");
  if (czesc == 0) return n;
  n = snprintf(b, size, "\"we\":[");                    // czesc 1: wejscia WE (osobny wiersz konsoli)
  pierwsza = true;
  for (int i = 0; i < MAX_WEJSC && n < size - 160; i++) {
    if (!wejscieAktywne(i) || analogowe(i)) continue;
    n += snprintf(b + n, size - n, "%s{\"o\":\"%s\",\"t\":\"%s\",\"pin\":%d,\"lvl\":%d,\"al\":%d,\"bl\":%d}",
                  pierwsza ? "" : ",", oznWejscia(i).c_str(), typNazwa(i).c_str(), pinWejscia(i), digitalRead(pinWejscia(i)),
                  zatrzask[i] || weStan[i] ? 1 : 0, liniaZablokowana(i) ? 1 : 0);
    pierwsza = false;
  }
  n += snprintf(b + n, size - n, "]");
  return n;
}
