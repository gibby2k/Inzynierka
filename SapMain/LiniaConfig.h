#ifndef LINIA_CONFIG_H
#define LINIA_CONFIG_H

#include <Arduino.h>

// =====================================================================
//  MODEL WEJSC I LINII DOZOROWYCH (etap 2)
//  Wejscie = fizyczny kanal transoptora podlaczony do pinu ESP32.
//  Wejscie trzeba AKTYWOWAC, dopiero wtedy jest linia dozorowa:
//  numer linii (unikalny), strefa (nr + nazwa), liczba czujek, blokada.
//  Konfiguracja w pamieci NVS (przestrzen "sap_linie"), wersja "KONF vN".
// =====================================================================

#define MAX_WEJSC        8
#define STREFA_NAZWA_MAX 9      // "S:II PIETRO|L:2" miesci sie na LCD 16 znakow
#define CZUJEK_MAX       32

// v4.0: piny wejsc sa STALE (bez wyboru w menu):
//   WE1 = L1 = GPIO 35 (linia analogowa DOR-40), WE2 = L2 = GPIO 39 (linia analogowa DOR-40),
//   WE3..WE8 = L3..L8 = GPIO 4, 25, 26, 27, 32, 33 (wejscia cyfrowe przez transoptor, np. ADR-20N - na przyszlosc)
// Numer linii = numer wejscia. W konfiguracji zostaje: aktywne, strefa, nazwa, liczba czujek, tryb alarmu.
extern const uint8_t PINY_STALE[MAX_WEJSC];
bool     wejscieAnalogowe(int idx);          // WE1/WE2 = linie DOR-40

struct Wejscie {
  uint8_t aktywne;     // 0/1
  uint8_t pin;         // GPIO (v4.0: staly, z PINY_STALE - pole zostaje dla zgodnosci zapisu NVS)
  uint8_t linia;       // numer linii dozorowej (v4.0: = numer wejscia)
  uint8_t strefaNr;    // 1..99
  uint8_t nazwaIdx;    // 0..4 nazwa z listy, 5 = "STREFA nn", 6 = wlasna (z panelu WWW, etap 5)
  uint8_t czujki;      // 1..32 (opisowo)
  uint8_t blokada;     // 0/1
  char    nazwa[STREFA_NAZWA_MAX + 1];   // wlasna nazwa (nazwaIdx == 6)
  uint8_t jednostopniowy; // 0 = alarm dwustopniowy (T1/T2), 1 = od razu II stopien
};

// --- model ---
void     linieBegin();                       // odczyt z NVS (lub domyslne: WE1 = L1, STREFA 1)
const Wejscie& wejscie(int idx);
int      pinWejscia(int idx);
bool     wejscieAktywne(int idx);
int      liniaNr(int idx);                   // numer linii lub 0
String   strefaNazwa(int idx);               // "BIURO", "STREFA 22", ...
int      strefaNr(int idx);
String   czujkaOpis(int idx);                // np. "ADR-20N" / "ADR-20N x3"
String   miejsceLinii(int idx);              // "S:STREFA 1 | L:1"
int      liczbaAktywnych();
int      liczbaBlokad();
bool     liniaZablokowana(int idx);
void     ustawBlokade(int idx, bool b);      // zapis w NVS
uint16_t konfigWersja();                     // rosnie przy kazdym zapisie konfiguracji
bool     liniaJednostopniowa(int idx);       // tryb alarmu linii (z konfiguracji)

// --- personel obecny / nieobecny (stan eksploatacyjny, pamietany po restarcie) ---
// Nieobecny personel = KAZDY alarm od razu II stopien (nie ma kto potwierdzic i sprawdzic).
bool     personelObecny();
void     ustawPersonel(bool obecny);

// --- ekran listy (wspolny dla LCD 16x2 i panelu WWW) ---
struct EkranListy {
  String  tytul;            // tylko panel WWW
  String  w[10];            // pozycje (bez znaku kursora)
  int     n = 0;
  int     kursor = 0;
  bool    edycja = false;   // kursor '*' = zmiana wartosci
  bool    pytanie = false;  // pytanie TAK/NIE (LCD: pytanie w 1. wierszu, TAK/NIE w 2.)
  bool    naglowek = false; // LCD: tytul w 1. wierszu, wskazana pozycja w 2. (np. "BLOKADA LINII:")
  int     przewijana = -1;  // pozycja, ktorej pelny tekst plynie na LCD (gdy dluzszy niz 15 znakow)
  String  pelny;            // pelny tekst tej pozycji
  String  stopka;           // podpowiedz klawiszy (tylko panel WWW)
};
extern EkranListy ekranListy;
void     rysujEkranListy();                  // LCD 16x2: 2 wiersze wokol kursora
int      ekranListyJson(char* buf, int size);// fragment JSON do telemetrii
uint32_t ekranListySkrot();                  // zmienia sie przy kazdej zmianie ekranu listy (wysylka do WWW)

// --- menu KONFIGURACJA (P3): wejscia/linie + T1/T2, zapis calosci jako nowa wersja KONF ---
void     konfigMenuStart();
bool     konfigMenuKlawisz(char key);        // false = wyjscie z KONFIGURACJI
void     konfigMenuAnuluj();                 // alarm przerywa konfiguracje (zmiany porzucone)

// --- menu BLOKOWANIE (lista linii) ---
void     blokowanieMenuStart();             // takze w alarmie (P2): blokada falszywie alarmujacej linii
bool     blokowanieMenuKlawisz(char key);    // false = wyjscie

#endif
