#ifndef EKRAN_GLOWNY_H
#define EKRAN_GLOWNY_H

#include <Arduino.h>

// =====================================================================
//  EKRAN GLOWNY (CZUWANIE) - lista przewijana kursorem jak menu
//   >P1 | CZUWANIE        # -> logowanie (podniesienie poziomu)
//    PERSONEL OBECNY      # -> wybor OBECNY / NIEOBECNY (P2); na LCD tekst plynie
//    USTERKI:       0     # -> lista usterek (podglad, P2)
//    BLOKOWANIA:    1     # -> lista blokad (podglad, P2)
//    TESTY:         0     # -> lista testow (podglad, P2)
//  Bez wymaganego poziomu centrala prosi o kod, a po zalogowaniu
//  od razu wykonuje wybrana pozycje.
// =====================================================================

void egRysuj();                    // LCD (bez migania) + dane dla panelu WWW
// Klawisze 2/8/#/C w CZUWANIU. Zwraca true, gdy potrzebne jest logowanie (cel zapamietany).
bool egKlawisz(char key, int poziom);
void egPoLogowaniu(int poziom);    // wykonanie zapamietanej pozycji po udanym logowaniu
void egAnuluj();                   // alarm / rezygnacja z logowania: powrot do widoku startowego
void egPetla();                    // powrot do widoku startowego po 30 s bez klawisza
int  egSkrot();                    // zmienia sie, gdy zmienia sie ekran (do wysylki telemetrii)

int  liczbaUsterek();
// v4.1.7: potwierdzanie usterek (klawisz A, takze z klawiatury WWW). Nowa usterka = znow niepotwierdzona.
void usterkiTick();                // z petli glownej: zasilanie poza norma, zdejmowanie potwierdzen ustapionych usterek
bool usterkaNiepotwierdzona();     // dioda USTERKA miga (stan z usterkiTick)
int  liczbaUsterekLed();           // liczba usterek z usterkiTick (bez budowania listy co 50 ms)
bool usterkiPotwierdz();           // true = bylo co potwierdzic (wpis w pamieci zdarzen)
bool zasilanieUsterka();           // szyna 12 V poza norma (dioda ZASILANIE miga)
int  liczbaTestow();

#endif
