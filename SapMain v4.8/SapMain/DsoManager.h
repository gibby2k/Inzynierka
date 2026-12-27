#ifndef DSO_MANAGER_H
#define DSO_MANAGER_H

#include <Arduino.h>

// =====================================================================
//  DSO - dzwiekowy system ostrzegawczy (DFPlayer Mini)
//
//  KATALOG KOMUNIKATOW na karcie SD (/MP3/00NN.mp3) - 5 komunikatow
//  w 4 wersjach (jezyk x glos):
//                         PL/M  PL/K  EN/M  EN/K
//    1 Alarm (ewakuacja)   0001  0006  0011  0016
//    2 Odwolanie alarmu    0002  0007  0012  0017
//    3 Rozpoczecie testow  0003  0008  0013  0018
//    4 Zakonczenie testow  0004  0009  0014  0019
//    5 Prace serwisowe     0005  0010  0015  0020
//  Numer pliku = (jezyk*2 + glos)*5 + komunikat.
//
//  STAN CENTRALI wywoluje:
//    - ALARM w petli (do skasowania) przy alarmie II stopnia,
//    - ODWOLANIE x3 po skasowaniu alarmu II stopnia (byla ewakuacja).
//  MENU CENTRALI (TESTOWANIE -> TEST DSO): ON = TESTY START x2, OFF = TESTY KONIEC x2.
//  PANEL DSO (WWW, v2.1): dowolny plik z katalogu (priorytet RECZNY), STOP tylko recznych.
//
//  PRIORYTETY: komunikat o nizszym priorytecie nie przerywa wyzszego.
//  Alarm (ewakuacja) ma najwyzszy priorytet.
// =====================================================================

enum DsoKomunikat { DSO_KOM_ALARM = 1, DSO_KOM_ODWOLANIE = 2, DSO_KOM_TESTY_START = 3,
                    DSO_KOM_TESTY_KONIEC = 4, DSO_KOM_SERWIS = 5 };
enum DsoJezyk { DSO_PL = 0, DSO_EN = 1, DSO_PL_EN = 2 };   // PL+EN: nagranie PL, po nim EN = jedno powtorzenie
enum DsoGlos  { DSO_GLOS_M = 0, DSO_GLOS_K = 1 };
// Priorytety. MUZYKA, RECZNY i EWAK_RECZNA pochodza z panelu DSO; pozostale wywoluje centrala.
enum DsoPriorytet { DSO_PRIO_MUZYKA = 0,       // tlo (muzyka, playlisty) - przerywa je kazdy komunikat
                    DSO_PRIO_RECZNY = 1,       // komunikat z panelu (dzwonek, katering, prace serwisowe...)
                    DSO_PRIO_TEST = 2,         // TEST DSO z menu centrali
                    DSO_PRIO_EWAK_RECZNA = 3,  // ewakuacja uruchomiona z panelu DSO
                    DSO_PRIO_ODWOLANIE = 4,    // odwolanie alarmu (centrala)
                    DSO_PRIO_ALARM = 5 };      // alarm II stopnia (centrala)
inline bool dsoPrioZPanelu(int p) { return p == DSO_PRIO_MUZYKA || p == DSO_PRIO_RECZNY || p == DSO_PRIO_EWAK_RECZNA; }
#define DSO_LISTA_MAX 16                      // utworow w playliscie
// Tryb playlisty = flagi (jak przyciski w odtwarzaczach): bez flag = po kolei w petli
enum DsoTrybListy { DSO_LISTA_PETLA = 0, DSO_LISTA_RAZ = 1, DSO_LISTA_LOSOWO = 2 };   // 3 = losowo, raz

#define DSO_W_PETLI 0          // liczba powtorzen 0 = gra w kolko do stopDso()
#define DSO_GLOSNOSC_DOMYSLNA 5   // 0-30; zmiana z panelu DSO (serwis/admin), zapis w pamieci

// --- katalog ---
int         dsoNumerPliku(int komunikat, int jezyk, int glos);
const char* dsoNazwa(int komunikat);              // "ALARM", "ODWOLANIE", ...
int         dsoDomyslnePowtorzenia(int komunikat); // alarm: w petli, odwolanie: 3, pozostale: 2
void        dsoUstawWersje(int jezyk, int glos);  // jezyk: PL / EN / PL+EN; zapis w pamieci (panel DSO)
int         dsoJezyk();
int         dsoGlos();

// --- odtwarzanie (nie blokuje; polecenia ida do zadania DSO) ---
// Komunikat w wybranej wersji (jezyk/glos). Zwraca false, gdy odrzucony (gra komunikat o wyzszym priorytecie).
bool dsoKomunikat(int komunikat, int powtorzenia, int priorytet);
// Konkretny plik; plik2 > 0 = para (np. PL, potem EN) - jedno powtorzenie to oba nagrania po kolei.
bool playDsoMessage(int plik, int powtorzenia = DSO_W_PETLI, int priorytet = DSO_PRIO_RECZNY, int plik2 = 0);
void stopDso();                                   // zatrzymanie (konczy tez petle i powtorzenia)
// Playlista (muzyka): po kolei / losowo, w petli / raz. Priorytet MUZYKA.
bool dsoGrajListe(const uint16_t* pliki, int n, int tryb);
void dsoNastepny();                               // nastepny utwor playlisty
void dsoPoprzedni();                              // <3 s utworu: poprzedni, pozniej: od poczatku
void dsoPauza();                                  // pauza muzyki (dalej od tego miejsca)
void dsoWznow();
void dsoUstawTrybListy(int tryb);                 // zmiana losowo/powtarzanie w trakcie
void dsoPoZanikuZasilania();                      // v2.9: modul zresetowany chwilowym zanikiem 5 V - glosnosc + biezacy plik od nowa
bool dsoWPauzie();
int  dsoTrybListy();
int  dsoListaPozycja();                           // 1..n gdy gra playlista (0 = nie)
int  dsoListaDlugosc();
bool dsoGra();                                    // trwa komunikat (wymaga BUSY do wykrycia konca)
int  dsoAktualnyPlik();                           // 0 = cisza
int  dsoDrugiPlik();                              // drugi plik pary (0 = brak)
int  dsoMuzykaWstrzymana();                       // muzyka przerwana komunikatem recznym, wroci po nim (0 = brak)
int  dsoPriorytet();                              // priorytet granego komunikatu (-1 = cisza)
int  dsoPozostalePowtorzenia();                   // po biezacym odtworzeniu (-1 = w petli)
// Glosnosc 0-30 osobno: muzyka (operator), komunikaty z panelu (serwis), alarmy/odwolanie/TEST DSO/ewakuacja (admin).
// Centrala sama przelacza poziom przy kazdym programie; po komunikacie muzyka wraca do swojego poziomu.
enum DsoRodzajGlosnosci { DSO_VOL_MUZYKA = 0, DSO_VOL_KOMUNIKATY = 1, DSO_VOL_ALARM = 2 };
int  dsoGlosnosc(int rodzaj);
void dsoUstawGlosnosc(int rodzaj, int glosnosc);  // zapis w pamieci + natychmiast do modulu (jesli dotyczy)

void initDso();

// --- Diagnostyka (dla petli glownej / przyszlego stanu AWARIA) ---
bool isDsoOnline();            // modul odpowiada na zapytania (tylko diagnostyka)
bool isDsoInitDone();          // inicjalizacja zakonczona
bool isDsoStuck();             // polecenie do modulu trwa > 3 s (zawieszenie)
// v4.1: usterka DSO (0 = sprawne). Centrala sprawdza modul i karte SD, NIE nadzoruje glosnika ani przewodu do niego.
enum DsoUsterka { DSO_UST_BRAK = 0, DSO_UST_ODPOWIEDZ = 1, DSO_UST_KARTA = 2, DSO_UST_START = 3, DSO_UST_ZAWIESZENIE = 4 };
int         dsoAwaria();
const char* dsoAwariaOpis(int ktora);   // max 16 znakow (pamiec zdarzen)

#endif
