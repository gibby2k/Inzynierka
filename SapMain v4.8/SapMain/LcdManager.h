#ifndef LCD_MANAGER_H
#define LCD_MANAGER_H

#include <LiquidCrystal_I2C.h>
#include "Config.h"
#include "SystemState.h"
#include "EventLogger.h"

// =====================================================================
//  LCD 20x4 (09.12, wczesniej 16x2 + wyswietlacz 7-seg TM1637)
//   wiersz 0 : pasek zegara   "16:46:53  09.12.2026"  (rysuje tickZegar())
//   wiersze 1-3: tresc ekranu (dawne 2 wiersze 16x2 + trzeci wiersz)
//  Kazdy ekran nadpisuje cale wiersze 1-3 (dopelnione spacjami) - bez
//  lcd.clear(), wiec nic nie miga, a pasek zegara zostaje na miejscu.
// =====================================================================
#define LCD_TRESC 3          // liczba wierszy tresci (menu i listy pokazuja 3 pozycje)

class LcdManager {
  private:
    LiquidCrystal_I2C lcd;
    int ostSekunda = -1;     // pamiec paska zegara (rysowany tylko przy zmianie)
    bool podswietlone = true;
    unsigned long ostAktywnosc = 0;
    void wiersz(int r, const String& s);                 // wiersz dopelniony do 20 znakow
    void tresc(const String& a, const String& b, const String& c);  // wiersze 1-3

  public:
    LcdManager();
    void begin();
    void showStartup();
    void tickZegar();        // pasek zegara (wiersz 0) - wolac czesto z petli glownej
    // v4.0: wygaszanie podswietlenia (LCD_WYGASZANIE_MS bez klawisza; alarm/usterka = zawsze swieci)
    void aktywnosc();                         // klawisz / nowe zdarzenie -> podswietlenie wlaczone, odliczanie od nowa
    bool uspiony();                           // podswietlenie zgaszone (pierwszy klawisz tylko budzi)
    void tickPodswietlenie(bool wymuszone);   // z petli glownej

    void updateStatus(SystemState state, int level);
    // Ekran stanu (alarm) rysowany bez czyszczenia LCD - mozna odswiezac co 0,5 s
    void renderStatus(SystemState state, int level, int remainingSec, String miejsce, bool lineBlocked);

    void showLoginScreen(String maskedPass);
    void showInfo(String line1, String line2);
    void showRows(String line1, String line2, String line3 = "");   // BEZ czyszczenia (bez migania)

    void showMenu(int cursorIndex, int scrollOffset);
    void showBlokowanieMenu(int cursor, bool isBlocked);
    void showTestowanieMenu(int cursor);
    void showTestOnOffMenu(String title, int cursor);
    void showInfoNetwork(int page, String ip, long rssi, bool wifiOk, bool mqttOk);

    void showResetConfirm(int cursor);

    void showZegarMenu(int cursor, bool ntpOk, int h, int m);
    void showClockEdit(int cursor, int h, int m);

    void showEventLog(LogEvent event, int currentIndex, int totalCount);

    void showConfigMenu(int cursor, uint16_t t1, uint16_t t2);
    void showConfigEdit(int cursor, uint16_t value);
};

// Rozwiniecie skrotow tylko na LCD (panel WWW dostaje teksty jak dotad).
// Zwraca rozwiniety tekst, jesli miesci sie w maxLen znakach, inaczej oryginal.
String lcdRozwin(const String& s, int maxLen = LCD_COLS);

#endif
