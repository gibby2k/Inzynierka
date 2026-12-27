#ifndef SAP_DIAGNOSTYKA_H
#define SAP_DIAGNOSTYKA_H
// v4.1.4: dane diagnostyczne na zadanie (strona /diagnostyka panelu WWW, serwis i administrator).
// Panel wysyla przez Worker polecenie "DIAG" (temat sterowania); przez 60 s centrala co 2 s wypisuje
// na konsoli wiersz "DIAG {json}" - trafia on do panelu tym samym kanalem co konsola zdalna.
void diagnostykaWlacz();       // wywolywane z zadania sieciowego (odbior "DIAG")
void diagnostykaTick();        // petla glowna
void diagnostykaPetla();       // licznik obiegow petli glownej
#endif
