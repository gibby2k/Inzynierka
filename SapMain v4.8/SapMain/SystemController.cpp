#include "SystemController.h"
#include "Czas.h"
#include "BuzzerManager.h"
#include "Config.h"
#include "SystemState.h"
#include "DsoManager.h"
#include "VentManager.h"
#include "LcdManager.h"
#include "SensorManager.h"
#include "AccessManager.h" 
#include <WiFi.h>
#include "SapNetwork.h"
#include "EventLogger.h"

extern void changeState(SystemState newState, String name, String zone, String source, String user);
#include "LiniaConfig.h"
#include "EkranGlowny.h"
#include "Testy.h"
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

extern LcdManager lcdMgr;     
extern AccessManager accessMgr;
extern String currentZone, currentSource, currentUser, currentName;
extern SapNetworkManager netMgr;
extern EventLogger logger;
extern String actionSource;
extern bool ntpEnabled;
extern void zegarNtpStart(); extern void zegarNtpStop(); extern void zegarUstawRecznie(int h, int m);
extern void serviceDelay(unsigned long ms);

SystemController::SystemController() {
    timerStart = 0;
    lastBlink = 0;
    ledState = false;
    detectedLineId = -1;
    
    menuCursorIndex = 0;
    menuScrollOffset = 0;
    inSubMenu = false;
    inSubSubMenu = false; 
    subMenuCursor = 0;
    subSubMenuCursor = 0;
}

void SystemController::begin() {
    pinMode(PIN_BUILTIN_LED, OUTPUT);
    digitalWrite(PIN_BUILTIN_LED, LOW);
    Serial.println("SystemController: Start logiki PPOZ.");
}

// NOWA FUNKCJA - Wirtualny POPUP sprzężony z WWW
void SystemController::showPopup(String line1, String line2, unsigned long ms) {
    popupActive = true;
    popupL1 = line1;
    popupL2 = line2;
    
    extern SystemState currentState;
    netMgr.publishTelemetry();
    
    lcdMgr.showInfo(line1, line2);
    serviceDelay(ms);
    
    popupActive = false;
    netMgr.publishTelemetry();
}

void SystemController::loop() {
    extern SystemState currentState;
    unsigned long now = millis();

    if (currentState == STATE_PRE_ALARM) {
        if (now - lastBlink > 500) {
            lastBlink = now;
            ledState = !ledState;
            digitalWrite(PIN_BUILTIN_LED, ledState ? HIGH : LOW);
        }
        if (now - timerStart > (timeT1 * 1000)) {
            activateFireAlarm();
        }
    }
    else if (currentState == STATE_VERIFICATION) {
        digitalWrite(PIN_BUILTIN_LED, HIGH);
        if (now - timerStart > (timeT2 * 1000)) {
            activateFireAlarm();
        }
    }
    else if (currentState == STATE_IDLE) {
        digitalWrite(PIN_BUILTIN_LED, LOW);
    }

    // Ekran stanu na LCD co 0,5 s, bez migania: czuwanie = ekran glowny z kursorem, alarm = stan i miejsce
    if ((currentState == STATE_IDLE || currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION
         || currentState == STATE_FIRE_ALARM) && !popupActive && !accessMgr.isLoginInProgress() && !alarmBlokMenu) {
        static unsigned long lastStatusDraw = 0;
        if (now - lastStatusDraw > 500) {
            lastStatusDraw = now;
            if (currentState == STATE_IDLE) { egPetla(); egRysuj(); }
            else lcdMgr.renderStatus(currentState, (int)accessMgr.getLevel(), getRemainingTime(),
                                     miejsceLinii(detectedLineId), isLineBlocked());
        }
    }

    // Pamiec zdarzen: odswiezenie co 2 s (na 20x4 opis, miejsce i czas sa naraz)
    if (currentState == STATE_MENU && inSubMenu && menuCursorIndex == 3 && !popupActive && logger.getCount() > 0) {
        static unsigned long lastLogFlip = 0;
        if (now - lastLogFlip > 2000) {
            lastLogFlip = now;
            LogEvent ev; logger.getEvent(subMenuCursor, ev);
            lcdMgr.showEventLog(ev, subMenuCursor, logger.getCount());
        }
    }

    // --- NOWY KOD: AUTOMATYCZNE ODŚWIEŻANIE ZEGARA W MENU ---
    extern bool ntpEnabled;
    if (currentState == STATE_MENU && inSubMenu && menuCursorIndex == 5 && !isEditingConfig && !popupActive) {
        static unsigned long lastMenuClockUpdate = 0;
        if (now - lastMenuClockUpdate > 1000) { // Skanowanie czasu co 1 sekundę
            lastMenuClockUpdate = now;
            struct tm timeinfo;
            // Pobieramy aktualny wewnętrzny czas ESP32 (bez blokowania pętli)
            if(czasLokalny(&timeinfo)) {
                // Jeśli zmieniła się godzina lub minuta, aktualizujemy ekran i zmienne
                if (editHour != timeinfo.tm_hour || editMinute != timeinfo.tm_min) {
                    editHour = timeinfo.tm_hour;
                    editMinute = timeinfo.tm_min;
                    
                    // Odświeżenie fizycznego LCD
                    lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute);
                    
                    // (Zmiana zmiennych editHour i editMinute sprawi, że najbliższy
                    //  pakiet MQTT do panelu WWW automatycznie prześle nową godzinę)
                }
            }
        }
    }
}

void SystemController::handleInput(char key) {
    extern SystemState currentState;
    accessMgr.resetTimer();

    if (accessMgr.isLoginInProgress()) {
        if (key >= '0' && key <= '9') {
            accessMgr.addDigit(key);
            lcdMgr.showLoginScreen(accessMgr.getBufferMasked());
        } 
        else if (key == 'C') { 
            if (accessMgr.getBufferMasked().length() > 0) {
                accessMgr.removeLastDigit(); 
                lcdMgr.showLoginScreen(accessMgr.getBufferMasked());
            } else {
                accessMgr.stopLoginSequence();
                egAnuluj();
                if (currentState == STATE_MENU) lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
                else changeState(currentState, currentName, currentZone, actionSource, "P" + String((int)accessMgr.getLevel()));
            }
        }
        else if (key == '#') { 
            bool ok = accessMgr.tryLogin();
            if (ok) {
                logger.addEvent("LOGOWANIE", "P" + String((int)accessMgr.getLevel()));
                showPopup("ZALOGOWANO", "POZIOM P" + String((int)accessMgr.getLevel()));
                
                if (currentState == STATE_MENU) lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
                else changeState(currentState, currentName, currentZone, actionSource, "P" + String((int)accessMgr.getLevel()));
                if (currentState == STATE_IDLE) egPoLogowaniu((int)accessMgr.getLevel());   // np. od razu PERSONEL
            } else {
                // Informacja o bledzie i od razu ponowne podanie hasla (C = rezygnacja)
                showPopup("BLEDNE HASLO", "PODAJ PONOWNIE");
                accessMgr.startLoginSequence();
                lcdMgr.showLoginScreen("");
            }
        }
        return; 
    }

    if (alarmBlokMenu) {                                  // blokowanie linii w trakcie alarmu
        if (!blokowanieMenuKlawisz(key)) {
            alarmBlokMenu = false;
            changeState(currentState, currentName, currentZone, actionSource, "P" + String((int)accessMgr.getLevel()));
        }
        return;
    }

    if (currentState == STATE_MENU) {
        if (inSubMenu && menuCursorIndex == 2) {          // TESTOWANIE (DSO, VENT, strefy)
            if (!testyMenuKlawisz(key)) { inSubMenu = false; lcdMgr.showMenu(menuCursorIndex, menuScrollOffset); }
        }
        else if (inSubMenu && menuCursorIndex == 0) {     // KONFIGURACJA (wejscia/linie, T1, T2)
            if (!konfigMenuKlawisz(key)) { inSubMenu = false; lcdMgr.showMenu(menuCursorIndex, menuScrollOffset); }
        }
        else if (inSubMenu) {
            if (key == 'C') {                                   // wyjscie z podmenu NIE przerywa testow
                inSubMenu = false;
                lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
            }
            else if (menuCursorIndex == 1) {                    // BLOKOWANIE: lista linii
                if (!blokowanieMenuKlawisz(key)) { inSubMenu = false; lcdMgr.showMenu(menuCursorIndex, menuScrollOffset); }
            }
            else if (menuCursorIndex == 3) { 
                if (key == '2') { 
                    if (subMenuCursor > 0) {
                        subMenuCursor--;
                        LogEvent ev; logger.getEvent(subMenuCursor, ev);
                        lcdMgr.showEventLog(ev, subMenuCursor, logger.getCount());
                    }
                }
                else if (key == '8') { 
                    if (subMenuCursor < logger.getCount() - 1) {
                        subMenuCursor++;
                        LogEvent ev; logger.getEvent(subMenuCursor, ev);
                        lcdMgr.showEventLog(ev, subMenuCursor, logger.getCount());
                    }
                }
            }
            else if (menuCursorIndex == 4) { 
                if (key == '2' || key == '4' || key == '6' || key == '8') { 
                    subMenuCursor = (subMenuCursor == 0) ? 1 : 0;
                    lcdMgr.showResetConfirm(subMenuCursor);
                }
                else if (key == '#') { 
                    if (subMenuCursor == 1) { 
                        showPopup("FORMATOWANIE...", "PROSZE CZEKAC");
                        logger.clearLogs();
                        logger.addEvent("FORMAT", "SERWIS"); 
                        showPopup("PAMIEC ZDARZEN", "WYCZYSZCZONA");
                    }
                    inSubMenu = false;
                    lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
                }
            }
            else if (menuCursorIndex == 5) { 
                if (!isEditingConfig) {
                    if (key == '2') { subMenuCursor = 0; lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute); }
                    else if (key == '8') { subMenuCursor = 1; lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute); }
                    else if (key == '#') { 
                        if (subMenuCursor == 0) { // Przełączanie TAK/NIE dla NTP
                            ntpEnabled = !ntpEnabled;
                            extern Preferences configPrefs;
                            configPrefs.putBool("ntp", ntpEnabled);
                            
                            if (ntpEnabled) {
                                showPopup("SYNC NTP...", "PROSZE CZEKAC");
                                zegarNtpStart();
                                serviceDelay(2000);
                                showPopup("CZAS SYNCH.", "OK!");
                                logger.addEvent("ZEGAR", "NTP ON");
                                
                                struct tm timeinfo;
                                if(czasLokalny(&timeinfo)) { editHour = timeinfo.tm_hour; editMinute = timeinfo.tm_min; }
                            } else {
                                zegarNtpStop();
                                showPopup("SYNC NTP", "WYLACZONA");
                                logger.addEvent("ZEGAR", "NTP OFF");
                            }
                            lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute);
                        } 
                        else if (subMenuCursor == 1) { // Wejście w ręczną edycję
                            if (ntpEnabled) {
                                showPopup("ZABLOKOWANE", "WYLACZ SYNC NTP");
                                lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute);
                            } else {
                                isEditingConfig = true; clockPartIndex = 0; 
                                lcdMgr.showClockEdit(clockPartIndex, editHour, editMinute); // <-- POPRAWIONE (3 arg)
                            }
                        }
                    }
                    else if (key == 'A' && !ntpEnabled) { // sync na zadanie tylko gdy NTP wlaczone
                        showPopup("NTP WYLACZONE", "WLACZ SYNC NTP");
                        lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute);
                    }
                    else if (key == 'A') { // --- PRZYCISK: WYMUSZENIE SYNC NTP ---
                        showPopup("SYNC NTP...", "PROSZE CZEKAC");
                        zegarNtpStart();
                        serviceDelay(2000);
                        showPopup("SYNC NTP", "ZAKONCZONA!");
                        logger.addEvent("ZEGAR", "SYNC NTP");
                        
                        struct tm timeinfo;
                        if(czasLokalny(&timeinfo)) { editHour = timeinfo.tm_hour; editMinute = timeinfo.tm_min; }
                        lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute); // <-- POPRAWIONE (wraca do menu Zegara)
                    }
                } else { // TRYB EDYCJI RECZNEJ
                    if (key == '2') { 
                        if (clockPartIndex == 0) editHour = (editHour + 1) % 24; else editMinute = (editMinute + 1) % 60;
                        lcdMgr.showClockEdit(clockPartIndex, editHour, editMinute); // <-- POPRAWIONE (3 arg)
                    }
                    else if (key == '8') { 
                        if (clockPartIndex == 0) editHour = (editHour == 0) ? 23 : editHour - 1; else editMinute = (editMinute == 0) ? 59 : editMinute - 1;
                        lcdMgr.showClockEdit(clockPartIndex, editHour, editMinute); // <-- POPRAWIONE (3 arg)
                    }
                    else if (key == '4' || key == '6') { 
                        clockPartIndex = (clockPartIndex == 0) ? 1 : 0;
                        lcdMgr.showClockEdit(clockPartIndex, editHour, editMinute); // <-- POPRAWIONE (3 arg)
                    }
                    if (key == '#') { 
                        zegarUstawRecznie(editHour, editMinute);   // data zostaje dzisiejsza (nie 23.02)
                        
                        logger.addEvent("ZEGAR", "USTAW.");
                        isEditingConfig = false;
                        showPopup("ZAPISANO CZAS", "W PAMIECI NVS");
                        lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute); // <-- POPRAWIONE
                    }
                }
            }
            else if (menuCursorIndex == 6) { 
                extern int lcdSystemWierszy();
                int maxP = lcdSystemWierszy() - LCD_TRESC;                 // v4.1.5: przewijanie zakladki SYSTEM
                if (key == '2' && subMenuCursor > 0) subMenuCursor--;
                else if (key == '8' && subMenuCursor < maxP) subMenuCursor++;
                lcdMgr.showInfoNetwork(subMenuCursor, WiFi.localIP().toString(), WiFi.RSSI(), WiFi.status() == WL_CONNECTED, netMgr.isMqttConnected());
            }
        } 
        else {
            if (key == '2') { 
                if (menuCursorIndex > 0) {
                    menuCursorIndex--;
                    if (menuCursorIndex < menuScrollOffset) menuScrollOffset = menuCursorIndex;
                    lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
                }
            } 
            else if (key == '8') { 
                if (menuCursorIndex < MENU_MAX_ITEMS - 1) {
                    menuCursorIndex++;
                    if (menuCursorIndex >= menuScrollOffset + LCD_TRESC) menuScrollOffset = menuCursorIndex - (LCD_TRESC - 1);   // 20x4: 3 pozycje
                    lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
                }
            }
            else if (key == 'C') { exitMenu(); }
            else if (key == '#') { 
                inSubMenu = true;
                executeMenuAction(); 
            }
        }
        return; 
    }

    // CZUWANIE: ekran glowny przewijany kursorem (2/8/#/C)
    if (currentState == STATE_IDLE && (key == '2' || key == '8' || key == '#' || key == 'C')) {
        if (egKlawisz(key, (int)accessMgr.getLevel())) {
            accessMgr.startLoginSequence();
            lcdMgr.showLoginScreen("");
        }
        return;
    }

    if (key == 'A') {  
        if (accessMgr.canAck()) onAckPressed();
    }
    else if (key == 'B') {  
        if (accessMgr.canReset()) {
            onResetPressed();
        } else {
            accessMgr.startLoginSequence();
            lcdMgr.showLoginScreen(""); 
        }
    }
    else if (key == 'D') {  
        bool alarm = (currentState == STATE_PRE_ALARM || currentState == STATE_VERIFICATION || currentState == STATE_FIRE_ALARM);
        if (alarm && accessMgr.getLevel() >= LEVEL_USER) {
            // W alarmie menu jest niedostepne - tylko blokowanie linii (np. falszywie alarmujacej)
            alarmBlokMenu = true; blokowanieMenuStart();
        }
        else if (accessMgr.getLevel() >= LEVEL_USER) { 
            enterMenu();
        } else {
            accessMgr.startLoginSequence();
            lcdMgr.showLoginScreen(""); 
        }
    }
    else if (key == '*') {  
        if (accessMgr.getLevel() > LEVEL_GUEST) {
            accessMgr.logout();
            logger.addEvent("WYLOG.", "P1"); 
            showPopup("WYLOGOWANO", "POZIOM P1");
            changeState(currentState, currentName, currentZone, actionSource, "P1");
        }
    }
}

void SystemController::onSensorSignal(int lineId) {
    extern SystemState currentState;
    // Strefa w tescie: tylko potwierdzenie czujki, bez procedury alarmowej
    if (strefaWTescie(strefaNr(lineId))) {
        bool pokaz = (currentState == STATE_IDLE || currentState == STATE_MENU) && !popupActive;
        testStrefyZadzialanie(lineId, pokaz);
        if (pokaz && currentState == STATE_MENU) lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
        return;
    }
    if (currentState == STATE_IDLE || currentState == STATE_MENU) {
        testyPrzerwijAlarm();       // alarm konczy test DSO i wentylacji (bez komunikatu na ekranie)
        detectedLineId = lineId; timerStart = millis();
        // Alarm przerywa kazda czynnosc w menu (edycje, testy, logowanie) - centrala pokazuje alarm
        inSubMenu = false; inSubSubMenu = false; isEditingConfig = false;
        konfigMenuAnuluj();         // niezapisane zmiany konfiguracji porzucone
        if (accessMgr.isLoginInProgress()) accessMgr.stopLoginSequence();
        egAnuluj();
        // Alarm jednostopniowy: linia tak skonfigurowana LUB personel nieobecny -> od razu II stopien
        if (liniaJednostopniowa(lineId) || !personelObecny()) {
            Serial.printf("SystemController: alarm jednostopniowy (%s, personel %s)\n", oznWejscia(lineId).c_str(), personelObecny() ? "obecny" : "NIEOBECNY");
            activateFireAlarm();
            return;
        }
        changeState(STATE_PRE_ALARM, "ALARM WSTEPNY", strefaNazwa(lineId), "FIZYCZNIE", "SYSTEM");
    }
}

void SystemController::onAckPressed() {
    extern SystemState currentState;
    if (currentState == STATE_PRE_ALARM) {
        timerStart = millis();
        changeState(STATE_VERIFICATION, "WERYFIKACJA", strefaNazwa(detectedLineId), actionSource, "P" + String((int)accessMgr.getLevel()));
        return;
    }
    usterkiPotwierdz();   // v4.1.7: poza alarmem wstepnym klawisz A potwierdza usterki (dioda USTERKA przestaje migac)
}

void SystemController::onResetPressed() {
    extern SystemState currentState;
    if (currentState == STATE_VERIFICATION || currentState == STATE_FIRE_ALARM) { resetSystem(); }
}

void SystemController::activateFireAlarm() {
    // NAJPIERW urzadzenia wykonawcze (DSO, oddymianie) - dopiero potem zapis i powiadomienia.
    // Ewakuacja nie moze czekac na pamiec zdarzen ani na siec.
    wyjsciaPozar();             // v4.1.6: wyjscia PK2..PK4 z kryterium alarmu
    dsoKomunikat(DSO_KOM_ALARM, DSO_W_PETLI, DSO_PRIO_ALARM);     // ewakuacja w petli do skasowania
    digitalWrite(PIN_BUILTIN_LED, LOW);
    changeState(STATE_FIRE_ALARM, "POZAR !!!", strefaNazwa(detectedLineId), "SYSTEM", "SYSTEM");
}

void SystemController::resetSystem() {
    extern SystemState currentState;
    // Pamiec zdarzen: ktory alarm skasowano (weryfikacja = alarm I stopnia, pozar = alarm II stopnia)
    bool bylaEwakuacja = (currentState == STATE_FIRE_ALARM);
    const char* coSkasowano = bylaEwakuacja ? "KAS.AL.II ST." : "KAS.AL.I ST.";
    stopDso(); digitalWrite(PIN_BUILTIN_LED, LOW); resetSensorLatches();
    // Po skasowaniu alarmu II stopnia (byla ewakuacja): komunikat ODWOLANIE x3
    if (bylaEwakuacja) dsoKomunikat(DSO_KOM_ODWOLANIE, dsoDomyslnePowtorzenia(DSO_KOM_ODWOLANIE), DSO_PRIO_ODWOLANIE);
    logger.addEvent(coSkasowano, miejsceLinii(detectedLineId)); 
    changeState(STATE_IDLE, "CZUWANIE", "CALY_OBIEKT", actionSource, "P" + String((int)accessMgr.getLevel()));
}

int SystemController::getRemainingTime() {
    extern SystemState currentState; unsigned long duration = 0;
    if (currentState == STATE_PRE_ALARM) duration = (timeT1 * 1000);
    else if (currentState == STATE_VERIFICATION) duration = (timeT2 * 1000);
    else return 0;
    
    unsigned long passed = millis() - timerStart;
    if (passed >= duration) return 0;
    return (duration - passed) / 1000;
}

void SystemController::enterMenu() {
    menuCursorIndex = 0; menuScrollOffset = 0; inSubMenu = false; inSubSubMenu = false;
    changeState(STATE_MENU, "MENU_SYSTEMOWE", "MENU", actionSource, "P" + String((int)accessMgr.getLevel()));
    lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
}

void SystemController::exitMenu() {
    changeState(STATE_IDLE, "CZUWANIE", "CALY_OBIEKT", actionSource, "P" + String((int)accessMgr.getLevel()));
}

void SystemController::executeMenuAction() {
    subMenuCursor = 0; 
    
    switch (menuCursorIndex) {
        case 0: 
            if ((int)accessMgr.getLevel() < 3) {
                showPopup("BRAK UPRAWNIEN", "WYMAGANY POZ. P3");
                inSubMenu = false; accessMgr.startLoginSequence(); lcdMgr.showLoginScreen("");
            } else {
                isEditingConfig = false;
                konfigMenuStart();          // zawsze od aktualnej (zapisanej) konfiguracji
            }
            break;
        case 1: blokowanieMenuStart(); break;
        case 2: testyMenuStart(); break;
        case 3: 
            if (logger.getCount() == 0) {
                showPopup("PAMIEC ZDARZEN", "BRAK WPISOW...");
                inSubMenu = false; lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
            } else {
                LogEvent ev; logger.getEvent(subMenuCursor, ev); lcdMgr.showEventLog(ev, subMenuCursor, logger.getCount());
            }
            break;
        case 4: 
            if ((int)accessMgr.getLevel() < 3) {
                showPopup("BRAK UPRAWNIEN", "WYMAGANY POZ. P3");
                inSubMenu = false; accessMgr.startLoginSequence(); lcdMgr.showLoginScreen("");
            } else {
                inSubMenu = true; subMenuCursor = 0; lcdMgr.showResetConfirm(subMenuCursor);
            }
            break;
        case 5: // ZEGAR (DOSTĘPNY OD P2)
            if ((int)accessMgr.getLevel() < 2) { // Zmiana z 3 na 2
                showPopup("BRAK UPRAWNIEN", "WYMAGANY POZ. P2");
                inSubMenu = false; accessMgr.startLoginSequence(); lcdMgr.showLoginScreen("");
            } else {
                struct tm timeinfo;
                if(!czasLokalny(&timeinfo)) { editHour = 12; editMinute = 0; } 
                else { editHour = timeinfo.tm_hour; editMinute = timeinfo.tm_min; }
                clockPartIndex = 0; isEditingConfig = false; subMenuCursor = 0;
                lcdMgr.showZegarMenu(subMenuCursor, ntpEnabled, editHour, editMinute);
            }
            break;
        case 7:                     // v4.0: BRZECZYK - kazde # zmienia tryb (WSZYSTKO / ZDARZENIA / WYLACZONY)
            buzzerNastepnyTryb();
            logger.addEvent("BRZECZYK", buzzerTrybNazwa());
            showPopup("BRZECZYK", buzzerTrybNazwa());
            inSubMenu = false; lcdMgr.showMenu(menuCursorIndex, menuScrollOffset);
            break;
        case 6: lcdMgr.showInfoNetwork(subMenuCursor, WiFi.localIP().toString(), WiFi.RSSI(), WiFi.status() == WL_CONNECTED, netMgr.isMqttConnected()); break;
    }
}

// Pomocnicze dla LcdManager::updateStatus
extern SystemController sysCtrl;
String lcdMiejsce() { return miejsceLinii(sysCtrl.getDetectedLine()); }
int lcdRemaining() { return sysCtrl.getRemainingTime(); }
int lcdLinia() { return sysCtrl.getDetectedLine(); }
