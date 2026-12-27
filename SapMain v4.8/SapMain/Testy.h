#ifndef TESTY_H
#define TESTY_H

#include <Arduino.h>

// =====================================================================
//  TESTOWANIE: alarmy testowe, test STREF, test DSO, test wentylacji (oddymiania), test sygnalizacji (LED).
//  TEST DSO: ON = komunikat "rozpoczecie testow" x2, OFF = "zakonczenie testow" x2.
//  Komunikat "prace serwisowe" - tylko z panelu operatora DSO.
//  - Test trwa do recznego wylaczenia (OFF) - wyjscie z ekranu klawiszem C
//    go NIE przerywa.
//  - Alarm przerywa test DSO i wentylacji (bez komunikatu na ekranie,
//    tylko wpis w pamieci zdarzen).
//  - Strefa w tescie: zadzialanie czujki na KAZDEJ linii tej strefy nie
//    uruchamia procedury alarmowej - centrala pokazuje "ALARM TESTOWY / L:4 | S:01",
//    zapisuje wpis i dopisuje go do listy ALARMY TESTOWE. Alarm z innych stref dziala normalnie.
//    Test strefy nie jest pamietany po restarcie (bezpieczny kierunek).
// =====================================================================

void testyMenuStart();
bool testyMenuKlawisz(char key);       // false = wyjscie z TESTOWANIA

bool testDsoAktywny();
bool testWentAktywny();
bool testSygnAktywny();
bool testPk4Aktywny();                // v4.1.4: test przekaznika 4               // 10.12: test listwy LED (wszystkie kolory)
bool strefaWTescie(int strefaNr);
int  liczbaTestowAktywnych();
int  listaTestow(String* out, int max); // np. "TEST DSO", "S01 BIURO"

void testyPrzerwijAlarm();               // alarm: koniec testu DSO i wentylacji (bez komunikatu)
void testStrefyZadzialanie(int idxWejscia, bool pokazKomunikat);   // czujka w strefie w tescie

#endif
