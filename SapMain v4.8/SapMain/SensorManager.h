#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <Arduino.h>
#include "LiniaConfig.h"   // miejsceLinii(), strefaNazwa(), liniaNr(), ...

void initSensors();          // ustawia piny aktywnych wejsc (wywolywane tez po zmianie konfiguracji)
void checkSensors();
void resetSensorLatches();
bool isLineBlocked();        // czy jakakolwiek linia jest zablokowana

// v2.9: linie analogowe DOR-40 (GPIO 35, od 10.12 tez GPIO 39) i kasowanie czujek odcieciem zasilania linii (GPIO 18, przekaznik)
void  kasujZasilanieLinii();      // wywolywane przy kasowaniu alarmu (resetSensorLatches) i na starcie
bool  kasowanieLiniiTrwa();       // odciecie zasilania + rozruch czujek (linie nie sa wtedy sprawdzane)
float pradLiniiKanalu(int k);     // v4.1: [mA] prad linii analogowej (0 = GPIO 35, 1 = GPIO 39) - diagnostyka
bool  szynaMierzona();            // v4.1: pomiar szyny 12 V jest wiarygodny
bool  liniaWAlarmie(int idx);     // v4.0: pamiec alarmu linii (do skasowania) - wizualizacja
bool  liniaZwarta(int idx);       // usterka ZWARCIE na wejsciu analogowym
float napiecieSzyny();           // [V] szyna 12 V (PIN_ZASILANIE) albo nominalne 12,7 V
bool  liniaPrzerwana(int idx);    // usterka PRZERWA / BRAK CZUJKI (EOL odciety)
bool  wejscieWUsterce(int idx);   // v4.1.4: wejscie typu SYGNAL USTERKI aktywne
bool  wejscieAktywneTeraz(int idx); // v4.1.4: biezacy stan wejscia nie-alarmowego (wizualizacja)

void  sensoryWatchdog();          // v4.1.8: dopisanie zadania pomiarowego do watchdoga (z setupWatchdog)
uint32_t odciecieLiniiMs();       // v4.1.9: czas odciecia zasilania linii przy kasowaniu [ms] (stala 0,5 s)
uint32_t rozruchLiniiMs();        // v4.1.9: czas rozruchu czujek po kasowaniu [ms] (stala 1 s)
// v4.2: rejestrator pomiarow linii (menu TESTOWANIE) - dane do wykresow
int   rejestratorTryb();            // 0 = wyl, 1 = alarm, 2 = zwarcie, 3 = kasowanie
bool  rejestratorZajety();          // zapis po zdarzeniu albo wysylanie danych
const char* rejestratorNazwa();
void  rejestratorUstaw(int tryb);
int   diagSensorsJson(char* b, int size, int czesc);   // 0 = szyna i linie, 1 = wejscia WE   // v4.1.4: strona diagnostyczna

#endif
