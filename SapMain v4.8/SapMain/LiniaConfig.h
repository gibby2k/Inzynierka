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

#define LICZBA_LINII     2      // v4.1.4: linie dozorowe (pomiar analogowy) - L1, L2
#define LICZBA_WE        7      // v4.1.5: wejscia cyfrowe modulu transoptorow IN2..IN8 - WE2..WE8 (IN1 nieuzywane)
#define MAX_WEJSC        (LICZBA_LINII + LICZBA_WE)   // indeks 0..1 = L1..L2, 2..8 = WE2..WE8 (numer WE = indeks)
#define STREFA_NAZWA_MAX 9      // "S:II PIETRO|L:2" miesci sie na LCD 16 znakow
#define CZUJEK_MAX       32
#define PIN_BRAK         255    // wejscie modulu bez przewodu do ESP32

// v4.1.5: piny STALE (bez wyboru w menu):
//   L1 = GPIO 35, L2 = GPIO 39 (linie dozorowe, kryterium pradowe),
//   WE2..WE8 = kanaly IN2..IN8 modulu transoptorow PC817: GPIO 25, 26, 27, 32, 33, 14, 4.
//   WE8 (IN8, najblizej srodka obudowy) = GPIO 4 - czujka ADR-20N. Kanal IN1 (przy sciance) nie jest uzywany:
//   pozostale wolne piny (0, 2, 12) to piny konfiguracyjne ESP32 - stan z transoptora przy starcie moglby
//   zablokowac uruchomienie.
extern const uint8_t PINY_STALE[MAX_WEJSC];
bool     wejscieAnalogowe(int idx);          // L1/L2 = linie dozorowe (pomiar pradu)
inline bool jestLinia(int idx) { return idx >= 0 && idx < LICZBA_LINII; }
inline int  weNr(int idx) { return idx; }        // v4.1.5: indeks 2..8 = WE2..WE8

// Typ wejscia cyfrowego (co oznacza sygnal z transoptora)
enum TypWejscia : uint8_t { TW_CZUJKA = 0, TW_ROP, TW_AUTONOM, TW_LINIA, TW_USTERKA, TW_TECHN, TW_INNE, TW_LICZBA };

struct Wejscie {
  uint8_t aktywne;     // 0/1
  uint8_t pin;         // GPIO (staly, z PINY_STALE - pole zostaje dla zgodnosci zapisu NVS)
  uint8_t linia;       // numer porzadkowy (= indeks + 1); na ekranach: L1, L2, WE1..WE8
  uint8_t strefaNr;    // 1..99
  uint8_t nazwaIdx;    // 0..4 nazwa z listy, 5 = "STREFA nn", 6 = wlasna (wpisana z klawiatury)
  uint8_t czujki;      // 1..32 (opisowo, tylko linie)
  uint8_t blokada;     // 0/1
  char    nazwa[STREFA_NAZWA_MAX + 1];   // wlasna nazwa (nazwaIdx == 6)
  uint8_t jednostopniowy; // 0 = alarm dwustopniowy (T1/T2), 1 = od razu II stopien
  uint8_t typ;         // v4.1.4: TypWejscia (tylko WE1..WE8)
};

// --- model ---
void     linieBegin();                       // odczyt z NVS (lub domyslne: L1 aktywna, STREFA 1)
const Wejscie& wejscie(int idx);
int      pinWejscia(int idx);
bool     wejscieAktywne(int idx);
int      liniaNr(int idx);                   // numer porzadkowy (1..10) lub 0 - do JSON wizualizacji
String   oznWejscia(int idx);                // "L1", "L2", "WE1".."WE8"
String   strefaNazwa(int idx);               // "BIURO", "STREFA 22", ...
int      strefaNr(int idx);
String   czujkaOpis(int idx);                // linia: "CZUJKI x3"; wejscie: typ, np. "CZUJKA AUTON."
String   typNazwa(int idx);                  // typ wejscia (pelna nazwa) / "LINIA DOZOROWA"
String   miejsceLinii(int idx);              // "S:STREFA 1 | L:1" / "S:BIURO | WE:8"
bool     wejscieAlarmowe(int idx);           // sygnal = alarm pozarowy (linie i wejscia typu czujka/ROP/linia)
bool     wejscieUsterkowe(int idx);          // sygnal = usterka (typ SYGN. USTERKI)
int      liczbaAktywnych();
int      liczbaBlokad();
bool     liniaZablokowana(int idx);
void     ustawBlokade(int idx, bool b);      // zapis w NVS
uint16_t konfigWersja();                     // rosnie przy kazdym zapisie konfiguracji
bool     liniaJednostopniowa(int idx);       // tryb alarmu (ROP zawsze 1-stopniowy)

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
void     konfigMenuTick();                   // v4.1.4: zatwierdzanie znaku przy wpisywaniu nazwy (multi-tap)
bool     konfigMenuKlawisz(char key);        // false = wyjscie z KONFIGURACJI
void     konfigMenuAnuluj();                 // alarm przerywa konfiguracje (zmiany porzucone)

// --- menu BLOKOWANIE (lista linii) ---
void     blokowanieMenuStart();             // takze w alarmie (P2): blokada falszywie alarmujacej linii
bool     blokowanieMenuKlawisz(char key);    // false = wyjscie

#endif
