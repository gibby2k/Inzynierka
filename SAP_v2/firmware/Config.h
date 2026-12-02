#ifndef CONFIG_H
#define CONFIG_H

// Wersja oprogramowania centrali (od 2.0 kolejne zmiany: 2.1, 2.2, ...)
#define SAP_WERSJA "2.9"

// --- Panel operatora DSO (v2.1) - tematy MQTT (poza Secrets.h, zeby nie trzeba go bylo zmieniac) ---
#define MQTT_TOPIC_DSO_IN   "sap/in/dso"     // polecenia z panelu /dso (tylko przekaznik WWW)
#define MQTT_TOPIC_DSO_OUT  "sap/out/dso"    // stan odtwarzacza + wynik polecenia (retained)

// --- Linia konwencjonalna z czujka Polon DOR-40 (v2.9) ---
// Linia: +12 V -> 1 kOhm -> "+" wej. gniazda G-40 (wezel C); EOL 5,1 kOhm na zaciskach wyjsciowych gniazda.
// G-40 prowadzi "+" przez czujke: wyjeta czujka odcina EOL -> PRZERWA.
// Pomiar: wezel C -> dzielnik 105k/6,1k -> GPIO 35 (ADC1, tylko wejscie). Max na pinie ok. 0,7 V (Zener zbedny).
// Zalecany kondensator 100 nF miedzy GPIO 35 a GND (mniej szumu, dokladniejszy odczyt).
// Wejscie, ktoremu w KONFIGURACJI nadano pin P35, jest czytane analogowo.
#define PIN_LINIA_ANALOG     35
#define DZIELNIK_LINII       18.2f   // (105k + 6,1k) / 6,1k  (zmierzone rezystory)
#define TLUMIENIE_ADC        ADC_0db // pin max ok. 0,7 V -> zakres 0 dB (do ok. 0,95 V) jest najdokladniejszy
#define PROBKI_ADC           16      // odczytow ADC na jeden pomiar (co 10 ms)
#define KALIBRACJA_LINII     1.00f   // 02.12: po przeniesieniu masy pomiarowej na GND ESP32 (rzad 30) ADC nie zanizal - dawne 1,075
                                     // korygowalo przesuniecie masy (72 mV), nie blad ADC. Dokladnie: U_multimetr(C wzgl. GND ESP32) / U_monitor
// Pomiary na stole 01.12 (zasilacz 12,7 V, 1 kOhm, EOL 5,1 kOhm):
//   przerwa/brak czujki 12,71 V | czuwanie 10,61 V | alarm 7,72 V (z ESP32: 7,66) | zwarcie 0,5 V
// Progi = polowa odleglosci miedzy sasiednimi stanami [V na wezle C]:
#define PROG_PRZERWA_V       11.7f   // powyzej = PRZERWA / BRAK CZUJKI (usterka)
#define PROG_ALARM_V          9.2f   // od PROG_ZWARCIE_V do tego progu = ALARM
#define PROG_ZWARCIE_V        5.0f   // ponizej = ZWARCIE (usterka). ESP32 przy zwarciu pokazuje ok. 2,8 V, nie 0,5 V:
                                     // ADC ma "martwa strefe" ok. 140 mV na pinie -> prog w polowie miedzy 2,8 a 7,6 V
// --- Pomiar napiecia szyny 12 V (v2.9) - kompensacja spadkow zasilania przy obciazeniu (DSO, wentylator) ---
// Szyna +12 V (przed przekaznikiem kasowania) -> 5,0 kOhm -> VP (GPIO 36) -> 330 Ohm -> GND. 12,7 V -> ok. 0,79 V na pinie.
// Linia DOR-40 jest przeliczana do nominalnego zasilania: U_linii * ZASIL_NOMINALNE_V / U_szyny, wiec progi z pomiarow
// na stole (przy 12,7 V) dzialaja takze, gdy szyna siada pod obciazeniem albo przy pracy z akumulatora.
#ifndef PIN_ZASILANIE
#define PIN_ZASILANIE        -1      // -1 = brak pomiaru szyny (jak dotad); 36 = VP po podlaczeniu dzielnika
#endif
#define DZIELNIK_ZASIL       16.15f  // (5,0k + 0,33k) / 0,33k  - wpisz wg zmierzonych rezystorow
#define KALIBRACJA_ZASIL     1.075f  // poprawka po porownaniu z multimetrem (U_multimetr / U_centrala)
#define ZASIL_NOMINALNE_V    12.7f   // napiecie szyny, przy ktorym mierzono progi linii (01.12)
#define ZASIL_ZANIK_V        8.0f    // ponizej = zanik zasilania (linia nie jest wtedy oceniana)
#define ZANIK_ZASILANIA_MAX_MS 3000  // spadek linii do zera krotszy niz 3 s = chwilowy zanik szyny 12 V (re-init LCD i DSO)
#define USTERKA_LINII_MS     1000    // usterka musi trwac >= 1 s (bez migania przy wkladaniu czujki)
#define LINIA_DIAG_MS        60000   // monitor portu: wpis przy zmianie stanu linii + kontrolny co 60 s (0 = tylko zmiany)

// --- Kasowanie czujek: chwilowe odciecie zasilania linii (kanal 2 przekaznika) ---
// COM2 -> NC2 w torze +12 V linii; IN2 -> GPIO 18; zworka S2 na High (HIGH = przekaznik zalaczony = linia bez zasilania).
#define PIN_RESET_LINII      18
#define RESET_LINII_MS       3000    // czas bez zasilania (czujka gubi pamiec alarmu)
#define STABILIZACJA_MS      5000    // po przywroceniu zasilania linie nie sa sprawdzane (rozruch czujek)

// --- Piny I2C (LCD) ---
#define LCD_ADDR 0x27  // Jeśli nie działa, sprawdź 0x3F
#define LCD_COLS 16
#define LCD_ROWS 2
#define PIN_LCD_SDA 21
#define PIN_LCD_SCL 22

// --- Piny Klawiatury (Keypad 4x4) ---
// Wiersze (R1-R4)
#define PIN_ROW_1 13
#define PIN_ROW_2 12
#define PIN_ROW_3 14
#define PIN_ROW_4 27

// Kolumny (C1-C4)
#define PIN_COL_1 26
#define PIN_COL_2 25
#define PIN_COL_3 33
#define PIN_COL_4 32

// Piny wyświetlacza TM1637
#define PIN_DISP_CLK 19
#define PIN_DISP_DIO 23

#endif
