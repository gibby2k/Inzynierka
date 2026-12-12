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
float napiecieLiniiAnalog();      // [V] pierwsza uzywana linia analogowa (diagnostyka)
float napiecieLiniiWejscia(int idx);
bool  liniaWAlarmie(int idx);         // v4.0: pamiec alarmu linii (do skasowania) - wizualizacja // 10.12: [V] linia analogowa danego wejscia (0 = cyfrowe)
bool  liniaZwarta(int idx);       // usterka ZWARCIE na wejsciu analogowym
float napiecieSzyny();           // [V] szyna 12 V (PIN_ZASILANIE) albo nominalne 12,7 V
bool  liniaPrzerwana(int idx);    // usterka PRZERWA / BRAK CZUJKI (EOL odciety)

#endif
