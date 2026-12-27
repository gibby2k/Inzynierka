#ifndef VENT_MANAGER_H
#define VENT_MANAGER_H

#include <Arduino.h>

// =====================================================================
//  v4.1.6: WYJSCIA STERUJACE PK2..PK4 (konfigurowalne w menu KONFIGURACJA)
//  PK1 kasuje czujki (zasilanie linii) - nie jest konfigurowany.
//  Kazde wyjscie: aktywne, funkcja (opis), kryterium wysterowania.
//  Domyslnie: PK2 i PK3 = wentylacja (oddymianie) od alarmu II stopnia, PK4 nieaktywne.
// =====================================================================
#define LICZBA_WY 3                       // PK2, PK3, PK4
#define WY_NAZWA_MAX 11                   // wlasna nazwa wyjscia ("FUNKCJA:" + 11 znakow = 19 = szerokosc wiersza LCD)

enum FunkcjaWy  : uint8_t { FW_WENTYLACJA = 0, FW_SYGNALIZATOR, FW_TRANSMISJA, FW_DRZWI, FW_INNE, FW_WLASNA, FW_LICZBA };
enum KryteriumWy : uint8_t { KW_ALARM2 = 0, KW_ALARM1, KW_USTERKA, KW_ALARM_USTERKA, KW_TEST, KW_LICZBA };

struct Wyjscie {
  uint8_t aktywne;
  uint8_t funkcja;     // FunkcjaWy
  uint8_t kryterium;   // KryteriumWy
  char    nazwa[WY_NAZWA_MAX + 1];   // wlasna nazwa (funkcja == FW_WLASNA)
};

void initVent();                          // piny, konfiguracja z NVS
void wyjsciaTick();                       // petla glowna: stan wyjsc wg kryteriow i stanu centrali
void wyjsciaPozar();                      // natychmiast przy alarmie II stopnia (przed zapisem zdarzen)
const Wyjscie& wyjscieKonf(int k);        // k = 0..2 (PK2..PK4)
void wyjscieUstawKonf(int k, const Wyjscie& w);   // zapis w NVS
bool wyjscieStan(int k);                  // biezacy stan przekaznika
void wyjscieTest(int k, bool on);         // wymuszenie testem (menu TESTOWANIE)
bool wyjscieWTescie(int k);
void wyjsciaTestKoniec();                 // alarm konczy testy wyjsc
const char* funkcjaNazwa(uint8_t f);      // np. "WENTYLACJA"
const char* kryteriumNazwa(uint8_t k);    // np. "AL. II ST."
String wyjscieOpis(const Wyjscie& w);     // nazwa funkcji albo wlasna nazwa (panel, log)
String wyjscieOpisLcd(const Wyjscie& w);  // to samo, skrot mieszczacy sie w wierszu LCD (max 11 znakow)
const char* kryteriumLcd(uint8_t k);      // skrot kryterium na LCD (max 9 znakow)

// zgodnosc z wczesniejszym kodem
bool ventAktywny();                       // czy zalaczone jest ktores wyjscie WENTYLACJA (listwa LED)
bool vent1Aktywny();                      // PK2
bool vent2Aktywny();                      // PK3

#endif
