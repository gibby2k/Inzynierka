#ifndef DSO_PANEL_H
#define DSO_PANEL_H

#include <stdint.h>
#include "DsoManager.h"

// =====================================================================
//  PANEL OPERATORA DSO (WWW /dso) - obsluga po stronie centrali (v2.1)
//
//  Polecenia przychodza tematem MQTT  sap/in/dso  (tylko od przekaznika WWW,
//  ktory wczesniej sprawdzil role uzytkownika i zapisal audyt):
//    PLAY;<id>;<plik 1-999>;<powtorzenia 0-9, 0 = w petli>;<plik2 0-999>;<klasa>;<login>
//         plik2 > 0 = para (np. PL+EN: jedno powtorzenie = oba nagrania po kolei)
//         klasa: 0 = tlo/muzyka, 1 = komunikat, 3 = ewakuacja (priorytety w DsoManager.h)
//    LISTA;<id>;<tryb 0-3: +1 raz, +2 losowo>;<pliki np. 31,32,33 (max 16)>;<login>  - playlista muzyki
//    NEXT / PREV / PAUSE / RESUME;<id>;<login>  - sterowanie muzyka
//    MODE;<id>;<tryb 0-3>;<login>      - losowo / powtarzanie w trakcie odtwarzania
//    PLAY;<id>;<plik>;<powtorzenia>;<login>   - forma skrocona z v2.1/2.2 (komunikat, bez pary)
//    STOP;<id>;[1;]<login>             - zatrzymuje komunikat z panelu; z '1' (admin) takze systemowy
//    VOL;<id>;<rodzaj 0 muzyka/1 komunikaty/2 alarm>;<0-30>;<login>  - glosnosc
//    WER;<id>;<jezyk 0-2>;<glos 0/1>;<login> - PL / EN / PL+EN, M/K (tylko w czuwaniu)
//    STAT;<id>;<login>                 - prosba o aktualny stan
//
//  Stan odtwarzacza + wynik ostatniego polecenia: temat  sap/out/dso
//  (RETAINED - nowo otwarty panel od razu wie, co gra).
//
//  Zasady:
//   - w stanach alarmowych (T1, T2, POZAR) komunikaty reczne sa ODRZUCANE,
//   - alarm PRZERYWA trwajacy komunikat reczny i muzyke (ewakuacja ma pierwszenstwo);
//     ewakuacja uruchomiona z panelu gra dalej (w POZARZE zastepuje ja alarm centrali),
//   - komunikat reczny nie przerywa komunikatow systemowych (alarm,
//     odwolanie, TEST DSO) - wynik PRIORYTET,
//   - kazde polecenie trafia do pamieci zdarzen: kto, ktory plik, ile razy.
// =====================================================================

struct DsoZlecenie {
  char     typ;          // 'P' PLAY, 'L' LISTA, 'N' NEXT, 'R' PREV, 'Z' PAUSE, 'U' RESUME, 'M' MODE, 'S' STOP, 'V' VOL, 'W' WER, 'T' STAT, 'X' bledna tresc (tylko id)
  uint32_t id;           // numer polecenia (z audytu WWW) - wraca w wyniku
  int      a, b;         // PLAY: plik, powtorzenia | VOL: glosnosc | WER: jezyk, glos
  int      c, k;         // PLAY: plik2 (0 = brak), klasa (0 tlo, 1 komunikat, 3 ewakuacja)
  uint16_t lista[DSO_LISTA_MAX]; uint8_t n;   // LISTA: utwory (a = tryb)
  char     login[17];    // kto (do pamieci zdarzen)
};

// Rozbior tresci wiadomosci (bez efektow ubocznych - testowalny). false = odrzucone;
// wtedy z.typ = 'X', a z.id > 0, jesli numer polecenia dal sie odczytac (odpowiedz FORMAT).
bool dsoParsuj(const char* tresc, unsigned dlugosc, DsoZlecenie& z);

// Z petli glownej (pamiec zdarzen i stan centrali nie sa wielowatkowe)
void dsoPanelObsluz(const DsoZlecenie& z);
void dsoPanelPetla();    // przerwanie recznego przy alarmie + publikacja stanu po zmianie

#endif
