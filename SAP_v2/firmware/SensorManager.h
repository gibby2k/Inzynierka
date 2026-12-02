#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <Arduino.h>
#include "LiniaConfig.h"   // miejsceLinii(), strefaNazwa(), liniaNr(), ...

void initSensors();          // ustawia piny aktywnych wejsc (wywolywane tez po zmianie konfiguracji)
void checkSensors();
void resetSensorLatches();
bool isLineBlocked();        // czy jakakolwiek linia jest zablokowana

// v2.9: linia analogowa DOR-40 (GPIO 35) i kasowanie czujek odcieciem zasilania linii (GPIO 18, przekaznik)
void  kasujZasilanieLinii();      // wywolywane przy kasowaniu alarmu (resetSensorLatches) i na starcie
bool  kasowanieLiniiTrwa();       // odciecie zasilania + rozruch czujek (linie nie sa wtedy sprawdzane)
float napiecieLiniiAnalog();      // [V] na czujce (diagnostyka)
bool  liniaZwarta(int idx);       // usterka ZWARCIE na wejsciu analogowym
float napiecieSzyny();           // [V] szyna 12 V (PIN_ZASILANIE) albo nominalne 12,7 V
bool  liniaPrzerwana(int idx);    // usterka PRZERWA / BRAK CZUJKI (EOL odciety)

#endif
