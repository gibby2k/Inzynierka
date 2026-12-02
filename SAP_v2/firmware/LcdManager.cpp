#include "LcdManager.h"
#include <time.h>
#include "SystemState.h"
#include <Arduino.h>

extern String currentZone;

LcdManager::LcdManager() : lcd(LCD_ADDR, LCD_COLS, LCD_ROWS) {}

void LcdManager::begin() {
  lcd.init();
  lcd.backlight();
}

void LcdManager::showStartup() {
  lcd.setCursor(0, 0);
  lcd.print(" CENTRALU SAP ");
  lcd.setCursor(0, 1);
  lcd.print(" INICJALIZACJA ");
  delay(1500);
  lcd.clear();
}

// ZMIENIONA FUNKCJA
static String pad16(String s) { if (s.length() > 16) s = s.substring(0, 16); while (s.length() < 16) s += " "; return s; }

// Ekran glowny 16x2. Druga linia w alarmie co 2 s na zmiane: miejsce alarmu / co zrobic.
void LcdManager::renderStatus(SystemState state, int level, int remainingSec, String miejsce, bool lineBlocked) {
  char l1[17], l2[17];
  bool faza = (millis() / 2000) % 2 == 0;
  (void)remainingSec;   // odliczanie T1/T2 jest na wyswietlaczu TM1637
  switch (state) {
    // Alarm: stan + miejsce, bez podpowiedzi. Odliczanie T1/T2 pokazuje wyswietlacz TM1637.
    case STATE_PRE_ALARM:
      snprintf(l1, sizeof(l1), "ALARM I STOPNIA");
      snprintf(l2, sizeof(l2), "%s", miejsce.c_str());            // "S:STREFA 1 | L:1"
      break;
    case STATE_VERIFICATION:
      snprintf(l1, sizeof(l1), "WERYFIKACJA");
      snprintf(l2, sizeof(l2), "%s", miejsce.c_str());
      break;
    case STATE_FIRE_ALARM:
      snprintf(l1, sizeof(l1), "ALARM II STOPNIA");
      snprintf(l2, sizeof(l2), "%s", miejsce.c_str());
      break;
    case STATE_IDLE: {                                            // "P1 | CZUWANIE" / "PERSONEL OBECNY"
      // Tryb personelu wejdzie w etapie 3; do tego czasu centrala zawsze dziala jak przy
      // obecnym personelu (alarm dwustopniowy T1/T2), wiec ten napis odpowiada rzeczywistosci.
      // Do czasu listy blokad (etap 2) aktywna blokada linii pokazywana jest na zmiane.
      snprintf(l1, sizeof(l1), "P%d | CZUWANIE", level);
      if (lineBlocked && !faza) snprintf(l2, sizeof(l2), "BLOKADA LINII");
      else                      snprintf(l2, sizeof(l2), "PERSONEL OBECNY");
      break;
    }
    case STATE_FAULT: snprintf(l1, sizeof(l1), "P%d | AWARIA", level); snprintf(l2, sizeof(l2), "SPRAWDZ PANEL"); break;
    default:          snprintf(l1, sizeof(l1), "P%d | SYSTEM", level); l2[0] = 0; break;
  }
  lcd.setCursor(0, 0); lcd.print(pad16(l1));
  lcd.setCursor(0, 1); lcd.print(pad16(l2));
}

void LcdManager::updateStatus(SystemState state, int level) {
  if (state == STATE_IDLE || state == STATE_PRE_ALARM || state == STATE_VERIFICATION || state == STATE_FIRE_ALARM) {
    extern String lcdMiejsce(); extern bool isLineBlocked(); extern int lcdRemaining(); extern void egRysuj();
    if (state == STATE_IDLE) { egRysuj(); return; }   // ekran glowny czuwania (EkranGlowny)
    lcd.clear();
    renderStatus(state, level, lcdRemaining(), lcdMiejsce(), isLineBlocked());
    return;
  }
  lcd.clear();
  
  // 1. Wyświetl Prefix "PX | " (5 znaków)
  lcd.setCursor(0, 0);
  lcd.print("P");
  lcd.print(level);
  lcd.print(" | ");
  
  // 2. Wyświetl Stan (Max 11 znaków!)
  switch (state) {
    case STATE_IDLE:       lcd.print("CZUWANIE   "); break;
    case STATE_FIRE_ALARM: lcd.print("POZAR !!!  "); break; // Skrócone z "! ALARM POZAR !"
    case STATE_PRE_ALARM:  lcd.print("PRE-ALARM (T1) "); break; // Skrócone z " ALARM WSTEPNY "
    case STATE_VERIFICATION: lcd.print("WERYFIKACJA (T2)"); break; // Idealnie 11 znaków
    case STATE_FAULT:      lcd.print("AWARIA     "); break;
    default:               lcd.print("SYSTEM     "); break;
  }

  // Linia 2: Szczegóły (Bez zmian)
  lcd.setCursor(0, 1);
  if (state == STATE_FIRE_ALARM || state == STATE_PRE_ALARM || state == STATE_VERIFICATION) {
    lcd.print(currentZone);
  } else if (state == STATE_IDLE) {
    lcd.print("OBIEKT BEZPIECZNY");
  } else {
    lcd.print("SPRAWDZ PANEL");
  }
}

void LcdManager::showLoginScreen(String maskedPass) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("PODAJ HASLO:");
    lcd.setCursor(0, 1);
    lcd.print(maskedPass);
}

void LcdManager::showRows(String line1, String line2) {
    lcd.setCursor(0, 0); lcd.print(pad16(line1));
    lcd.setCursor(0, 1); lcd.print(pad16(line2));
}

void LcdManager::showInfo(String line1, String line2) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(line1);
    lcd.setCursor(0, 1);
    lcd.print(line2);
}

// Definicja opcji w Menu (Zaktualizowana do 7 elementów)
const int MENU_SIZE = 7;
String menuItems[MENU_SIZE] = {
    "1.KONFIGURACJA",
    "2.BLOKOWANIE",
    "3.TESTOWANIE",
    "4.PAMIETNIK",
    "5.RESET PAM.ZD.",
    "6.ZEGAR",
    "7.INFO (Siec)"
};

void LcdManager::showMenu(int cursorIndex, int scrollOffset) {
    // Rysujemy tylko 2 wiersze wyświetlacza (i = 0 oraz i = 1)
    for (int i = 0; i < 2; i++) {
        int itemIndex = scrollOffset + i;
        lcd.setCursor(0, i);
        
        if (itemIndex < MENU_SIZE) {
            // Rysowanie kursora
            if (itemIndex == cursorIndex) {
                lcd.print(">");
            } else {
                lcd.print(" ");
            }
            
            // Wypisanie tekstu i dopełnienie spacjami do 15 znaków (żeby uniknąć lcd.clear())
            String line = menuItems[itemIndex];
            while (line.length() < 15) {
                line += " "; 
            }
            lcd.print(line);
        } else {
            // Pusta linia, jeśli zjedziemy na sam dół, a opcji jest nieparzysta liczba
            lcd.print("                "); 
        }
    }
}


void LcdManager::showInfoNetwork(int page, String ip, long rssi, bool wifiOk, bool mqttOk) {
    lcd.setCursor(0, 0);
    
    if (page == 0) {
        // STRONA 1: IP i RSSI
        String line1 = "IP:" + (wifiOk ? ip : "---.---.---.---");
        while(line1.length() < 16) line1 += " ";
        lcd.print(line1);

        lcd.setCursor(0, 1);
        String line2 = "RSSI: " + (wifiOk ? String(rssi) + " dBm" : "---");
        while(line2.length() < 16) line2 += " ";
        lcd.print(line2);
        
    } else {
        // STRONA 2: Status WiFi i MQTT
        String line1 = "WiFi: ";
        line1 += (wifiOk ? "OK" : "BRAK");
        while(line1.length() < 16) line1 += " ";
        lcd.print(line1);

        lcd.setCursor(0, 1);
        String line2 = "MQTT: ";
        line2 += (mqttOk ? "OK" : "BRAK");
        while(line2.length() < 16) line2 += " ";
        lcd.print(line2);
    }
}

void LcdManager::showZegarMenu(int cursor, bool ntpOk, int h, int m) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(cursor == 0 ? ">1.NTP: " : " 1.NTP: ");
    lcd.print(ntpOk ? "TAK" : "NIE");
    
    lcd.setCursor(0, 1);
    char buf[17];
    snprintf(buf, sizeof(buf), "%c2.CZAS: %02d:%02d", cursor == 1 ? '>' : ' ', h, m);
    lcd.print(buf);
}

void LcdManager::showEventLog(LogEvent event, int currentIndex, int totalCount) {
    lcd.setCursor(0, 0);
    
    // Wyciągamy resztę z dzielenia przez 100 (np. 123 % 100 = 23)
    int displayId = event.id % 100; 
    
    // Wpis miesci sie w 1 linii (np. "23.LOGOWANIE P2") -> 2. linia to stale czas.
    // Wpis alarmowy ("S:...") lub dluzszy -> 1. linia opis, 2. linia na zmiane miejsce i czas.
    String razem = String(event.state) + (strlen(event.zone) ? " " + String(event.zone) : "");
    bool jednaLinia = !String(event.zone).startsWith("S:") && (3 + razem.length() <= 16);
    char line1[17];
    snprintf(line1, sizeof(line1), "%02d.%s", displayId, jednaLinia ? razem.c_str() : event.state);
    
    // Dopełniamy spacjami, by usunąć "śmieci" z ekranu
    String l1 = String(line1);
    while (l1.length() < 16) l1 += " ";
    lcd.print(l1);

    // Wiersz 2: co 2 s na zmiane miejsce ("S:STREFA 1 L1") i czas zdarzenia
    lcd.setCursor(0, 1);
    bool pokazMiejsce = !jednaLinia && (strlen(event.zone) > 0) && ((millis() / 2000) % 2 == 0);
    String l2 = pokazMiejsce ? String(event.zone) : String(event.timestamp);
    while (l2.length() < 16) l2 += " ";
    lcd.print(l2);
}

void LcdManager::showConfigMenu(int cursor, uint16_t t1, uint16_t t2) {
    lcd.clear();
    char pozycje[3][17];
    snprintf(pozycje[0], 17, "1.WEJSCIA/LINIE");
    snprintf(pozycje[1], 17, "2.CZAS T1(%ds)", t1);
    snprintf(pozycje[2], 17, "3.CZAS T2(%ds)", t2);
    int gora = cursor > 0 ? cursor - 1 : 0;           // 2 wiersze, kursor w dolnym (jak w menu)
    if (gora > 1) gora = 1;
    for (int i = 0; i < 2; i++) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%c%s", (gora + i) == cursor ? '>' : ' ', pozycje[gora + i]);
        lcd.setCursor(0, i); lcd.print(buf);
    }
}

void LcdManager::showConfigEdit(int cursor, uint16_t value) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(cursor == 0 ? "EDYCJA CZASU T1:" : "EDYCJA CZASU T2:");
    lcd.setCursor(0, 1);
    char buf[17];
    snprintf(buf, sizeof(buf), "Wartosc: %3d sek", value);
    lcd.print(buf);
}

void LcdManager::showClockEdit(int cursor, int h, int m) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(" EDYCJA RECZNA  ");
    
    lcd.setCursor(0, 1);
    char buf[17];
    if (cursor == 0) snprintf(buf, sizeof(buf), " CZAS: >%02d:%02d", h, m);
    else if (cursor == 1) snprintf(buf, sizeof(buf), " CZAS: %02d:>%02d", h, m);
    lcd.print(buf);
}

void LcdManager::showBlokowanieMenu(int cursor, bool isBlocked) {
    lcd.setCursor(0, 0);
    lcd.print(cursor == 0 ? ">OFF            " : " OFF            ");
    lcd.setCursor(0, 1);
    lcd.print(cursor == 1 ? ">ON             " : " ON             ");

    // Dodatkowa informacja o obecnym stanie nałożona z prawej strony
    lcd.setCursor(5, 0);
    lcd.print(isBlocked ? "[BLOK: TAK]" : "[BLOK: NIE]");
}

void LcdManager::showTestowanieMenu(int cursor) {
    lcd.setCursor(0, 0);
    lcd.print(cursor == 0 ? ">1.TEST DSO     " : " 1.TEST DSO     ");
    lcd.setCursor(0, 1);
    lcd.print(cursor == 1 ? ">2.TEST VENT    " : " 2.TEST VENT    ");
}

void LcdManager::showTestOnOffMenu(String title, int cursor) {
    lcd.setCursor(0, 0);
    String line1 = title + (cursor == 0 ? " >OFF" : "  OFF");
    while(line1.length() < 16) line1 += " ";
    lcd.print(line1);

    lcd.setCursor(0, 1);
    String line2 = cursor == 1 ? "          >ON   " : "           ON   ";
    lcd.print(line2);
}

void LcdManager::showResetConfirm(int cursor) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("CZY NA PEWNO?   ");
    lcd.setCursor(0, 1);
    if (cursor == 0) lcd.print(">NIE        TAK ");
    else             lcd.print(" NIE       >TAK ");
}
