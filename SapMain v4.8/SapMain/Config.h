#ifndef CONFIG_H
#define CONFIG_H

// Wersja oprogramowania centrali (od 2.0 kolejne zmiany: 2.1, 2.2, ...)
#define SAP_WERSJA "4.8"

// --- Panel operatora DSO (v2.1) - tematy MQTT (poza Secrets.h, zeby nie trzeba go bylo zmieniac) ---
#define MQTT_TOPIC_DSO_IN   "sap/in/dso"     // polecenia z panelu /dso (tylko przekaznik WWW)
#define MQTT_TOPIC_DSO_OUT  "sap/out/dso"    // stan odtwarzacza + wynik polecenia (retained)
#define MQTT_TOPIC_KONSOLA  "sap/out/konsola" // 08.12: kopia komunikatow Serial (strona /konsola, serwis i admin)
#define MQTT_TOPIC_WIZ      "sap/out/wiz"    // v4.0: konfiguracja linii/wyjsc + stany na zywo dla wizualizacji (retained)

// --- Linia konwencjonalna z czujka Polon DOR-40 (v2.9) ---
// Linia: +12 V -> 1 kOhm -> "+" wej. gniazda G-40 (wezel C); EOL 5,1 kOhm na zaciskach wyjsciowych gniazda.
// G-40 prowadzi "+" przez czujke: wyjeta czujka odcina EOL -> PRZERWA.
// Pomiar: wezel C -> dzielnik R_GORA/R_DOL -> GPIO (ADC1, tylko wejscie). Max na pinie ok. 0,75 V (Zener zbedny).
// Zalecany kondensator 100 nF miedzy GPIO a GND (mniej szumu, dokladniejszy odczyt).
// Linia 1 = GPIO 35, linia 2 = GPIO 39 (VN).
#define PIN_LINIA_ANALOG     35
#define PIN_LINIA_ANALOG2    39
// v4.1: REZYSTORY LINII [kOhm] - wpisz wartosci zmierzone omomierzem
#define R_SZER_L1            0.982f  // R1: szeregowy linii 1 (NC1 -> wezel C), zmierzony 17.12
#define R_SZER_L2            0.998f  // R4: szeregowy linii 2, zmierzony 17.12
#define R_GORA_L1            100.0f  // R2: gorny rezystor dzielnika linii 1 - 20.12 wymieniony na 100 kOhm (wpisz wartosc z omomierza)
#define R_GORA_L2            100.0f  // R5: gorny rezystor dzielnika linii 2, zmierzony 17.12
#define R_DOL_L1             6.1f
#define R_DOL_L2             6.1f
#define DZIELNIK_LINII       ((R_GORA_L1 + R_DOL_L1) / R_DOL_L1)
#define DZIELNIK_LINII2      ((R_GORA_L2 + R_DOL_L2) / R_DOL_L2)
#define KALIBRACJA_LINII2    1.02f   // 17.12: jak nizej
#define TLUMIENIE_ADC        ADC_0db // pin max ok. 0,7 V -> zakres 0 dB (do ok. 0,95 V) jest najdokladniejszy
#define PROBKI_ADC           16      // odczytow ADC na jeden pomiar (zadanie pomiarowe co 10 ms)
#define KALIBRACJA_LINII     1.02f   // 17.12: multimetr 12,71 V, centrala 12,44 V (ADC zaniza ok. 2%). Wszystkie trzy KALIBRACJA_... zmieniac razem
// --- v4.1: KRYTERIUM PRADOWE linii DOR-40 ---
// Prad linii za wezlem C: I = (U_szyny - U_C) / R_szeregowy - U_C / (R_gora + R_dol)   [V / kOhm = mA]
// Pomiary na stole 01.12 (szyna 12,7 V): przerwa ok. 0 | dozor ok. 2,0 mA | alarm ok. 4,9 mA | zwarcie ok. 12 mA
// (ESP32 przy zwarciu pokazuje 2,8 V zamiast 0,5 V - "martwa strefa" ADC - czyli ok. 9,9 mA).
// Progi Z POMIAREM SZYNY (GPIO 36) dobrane dla szyny ok. 10,5-14,4 V. Sprawdz tez na akumulatorze!
#define PROG_PRZERWA_MA      1.0f    // ponizej = PRZERWA / BRAK CZUJKI (usterka)
#define PROG_ALARM_MA        2.8f    // od tego progu do PROG_ZWARCIE_MA = ALARM
#define PROG_ZWARCIE_MA      7.5f    // od tego progu = ZWARCIE (usterka); v4.3: bylo 6,8 - test 26.12: 2 czujki w alarmie = 6,2 mA
                                     // (zapas 0,6 mA za maly), zwarcie przy szynie 11 V ok. 8,5 mA
// v4.1.8: progi zastepcze usuniete - przy niesprawnym pomiarze szyny przyjmowane 12,7 V i usterka POMIAR SZYNY

// --- v4.1: POMIAR SZYNY 12 V ---
// Szyna +12 V (przed przekaznikiem kasowania PK1) -> 100 kOhm -> VP (GPIO 36) -> 6,1 kOhm -> GND pomiarowa, 100 nF rownolegle do 6,1 kOhm.
// NAJPIERW podlacz dzielnik, potem wgraj program. Bez dzielnika wpisz PIN_ZASILANIE -1 (wolny pin 36 daje przypadkowe odczyty).
#ifndef PIN_ZASILANIE
#define PIN_ZASILANIE        36      // v4.1.8: pomiar szyny wymagany
#endif
#define R_GORA_ZASIL         100.1f  // R9 [kOhm], zmierzony 17.12
#define R_DOL_ZASIL          6.16f   // R10 [kOhm], zmierzony 17.12
#define DZIELNIK_ZASIL       ((R_GORA_ZASIL + R_DOL_ZASIL) / R_DOL_ZASIL)
#define KALIBRACJA_ZASIL     1.02f   // U_multimetr / U_centrala: 12,71 V / 12,44 V (17.12)
#define ZASIL_NOMINALNE_V    12.7f   // przyjmowane, gdy szyna nie jest mierzona
#define ZASIL_MIN_V          11.0f   // v4.1.7: ponizej (przez 5 s) = usterka zasilania (np. rozladowany akumulator) - do sprawdzenia z DTR akumulatora
#define ZASIL_MAX_V          14.6f   // v4.1.7: powyzej (przez 5 s) = usterka zasilania
#define ZASIL_ZANIK_V        8.0f    // ponizej (szyna i linie) = zanik zasilania, linie nie sa wtedy oceniane
#define LINIA_ZANIK_V        5.0f    // linia powyzej tego napiecia = szyna na pewno ma zasilanie
#define ZANIK_ZASILANIA_MAX_MS 3000  // spadek linii do zera krotszy niz 3 s = chwilowy zanik szyny 12 V (re-init LCD i DSO)
#define USTERKA_LINII_MS     1000    // usterka musi trwac >= 1 s (bez migania przy wkladaniu czujki)
#define LINIA_DIAG_MS        60000   // monitor portu: wpis przy zmianie stanu linii + kontrolny co 60 s (0 = tylko zmiany)

// --- Kasowanie czujek: chwilowe odciecie zasilania linii (kanal 1 przekaznika, od 20.12) ---
// COM1 -> NC1 w torze +12 V linii; IN1 -> GPIO 15; zworka S1 na High (HIGH = przekaznik zalaczony = linia bez zasilania).
// 20.12: zamiana PK1 <-> PK2 na zaciskach (COM/NC/NO), przewody IN bez zmian - zamiana pinow tutaj.
#define PIN_RESET_LINII      15
#define PIN_RELAY_FAN        18      // przekaznik 2 (IN2): wentylator 1 (do 19.12 byl na PK1 / GPIO 15)
#define RESET_LINII_MS       500     // v4.1.9: czas bez zasilania (czujka gubi pamiec alarmu); testy 26.12: DOR-40 kasuje sie
                                     // pewnie juz od 0,2 s (1 czujka na linii), 0,5 s z zapasem na linie z wieksza liczba czujek
#define STABILIZACJA_MS      1000    // v4.1.9: po przywroceniu zasilania linie nie sa sprawdzane przez 1 s (= okno mediany);
                                     // testy 26.12 (0-5 s): czujki DOR-40 w dozorze od razu, przy 0 s okno mediany pamieta jeszcze czas odciecia

// --- 10.12: wyjscia po usunieciu wyswietlacza 7-seg (GPIO 19 i 23 wolne) ---
#define PIN_RELAY_FAN2       19      // przekaznik 3 (IN3): wentylator 2 - pracuje razem z wentylatorem 1 (GPIO 18)
#define PIN_PK4              23      // przekaznik 4 (IN4): WOLNY (v4.1) - program trzyma go wylaczonego

// --- v4.0: brzeczyk (glosnik bez generatora 5 V, 12065G) ---
// GPIO 13 -> 1 kOhm -> baza NPN (BC547 / 2N2222), emiter -> GND, kolektor -> "-" brzeczyka, "+" brzeczyka -> 5 V,
// dioda 1N4148/1N4007 rownolegle do brzeczyka (katoda do +5 V). Awaryjnie bez tranzystora: GPIO 13 -> 150 Ohm -> brzeczyk -> GND (ciszej).
#define PIN_BUZZER           13
#define BUZZER_HZ            2300    // czestotliwosc rezonansowa typowego brzeczyka 12 mm (2,3-2,7 kHz)

// --- v4.0: wygaszanie podswietlenia LCD ---
#define LCD_WYGASZANIE_MS    120000UL   // 2 min bez klawisza -> podswietlenie gasnie (w alarmie i usterce zawsze swieci)

// --- 10.12: listwa LED WS2812B-8 (panel sygnalizacyjny) ---
// VCC -> WAGO +5V, GND -> WAGO minus, IN <- 330 Ohm <- GPIO 5. Dioda nr 1 = pierwsza od strony IN.
#define PIN_LED_DATA         5
#define LED_LICZBA           8
#define LED_ODWROCONA        1       // v4.1.7: dioda nr 0 listwy jest na dole - nr 1 (POZAR) ma byc na gorze
#define LED_JASNOSC          40      // 0-255 (40 = ok. 15%, kilkadziesiat mA dla calej listwy)

// --- 10.12: aktualizacja przez Wi-Fi (OTA, Arduino IDE -> port sieciowy) ---
// Haslo: dopisz w Secrets.h linie   #define OTA_HASLO "twoje_haslo"   (bez niej OTA jest wylaczone)
#define OTA_NAZWA            "sap-centrala"

// --- Piny I2C (LCD) ---
#define LCD_ADDR 0x27  // Jeśli nie działa, sprawdź 0x3F
#define LCD_COLS 20    // 09.12: LCD 20x4 (wczesniej 16x2)
#define LCD_ROWS 4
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

#endif
