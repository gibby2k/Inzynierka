#include "DsoManager.h"
#include <DFRobotDFPlayerMini.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <Preferences.h>
#include <string.h>
#include "SapLog.h"          // 08.12: Serial -> takze konsola WWW (MQTT) - zawsze ostatni #include

// =====================================================================
//  DSO (DFPlayer Mini) W OSOBNYM ZADANIU FreeRTOS
//
//  Logika pozarowa NIGDY nie rozmawia z odtwarzaczem bezposrednio - tylko
//  wklada polecenie do kolejki. Jesli modul DSO sie zawiesi (zasilanie,
//  zaklocenia na UART), zawiesi sie najwyzej zadanie DSO, a centrala dalej
//  wykrywa, alarmuje i steruje oddymianiem. Zawieszenie DSO jest wykrywane
//  i zglaszane jako AWARIA DSO w pamieci zdarzen.
//
//  v2.8: trzy poziomy glosnosci (muzyka / komunikaty / alarm) przelaczane automatycznie.
//  v2.6: PLAYLISTY muzyki - losowo / powtarzanie (jak w odtwarzaczach), pauza, poprzedni, nastepny;
//        playlista przerwana komunikatem wraca od biezacego utworu (od jego poczatku).
//  v2.3:
//   - PARA nagran (PL+EN): po nagraniu 1 gra nagranie 2; para = jedno powtorzenie,
//     np. odwolanie x3 = (PL>EN)>(PL>EN)>(PL>EN),
//   - MUZYKA: najnizszy priorytet; przerywa ja kazdy komunikat. Po komunikacie
//     RECZNYM muzyka wraca (od poczatku utworu); po alarmie, tescie, ewakuacji
//     i STOP - nie wraca.
//  Przerwanie dzwieku jest natychmiastowe: polecenie PLAY w DFPlayerze od razu
//  zamienia odtwarzany plik.
// =====================================================================

HardwareSerial dsoSerial(2);
static DFRobotDFPlayerMini myDFPlayer;

enum DsoCmdType : uint8_t { DSO_CMD_PLAY = 0, DSO_CMD_STOP = 1, DSO_CMD_VOL = 2, DSO_CMD_LISTA = 3, DSO_CMD_NEXT = 4,
                            DSO_CMD_PREV = 5, DSO_CMD_PAUSE = 6, DSO_CMD_RESUME = 7, DSO_CMD_MODE = 8,
                            DSO_CMD_ZASILANIE = 9 };   // v2.9: modul zresetowal sie po chwilowym zaniku 5 V
struct DsoCmd { DsoCmdType type; int track; int track2; int powtorzenia; int prio;
                uint16_t lista[DSO_LISTA_MAX]; uint8_t n; uint8_t tryb; };

// Petla i powtorzenia: pin BUSY DFPlayera (nozka 16, LOW = gra) -> wejscie ESP32. Po koncu nagrania
// (BUSY = HIGH przez 1 s) centrala sama wysyla PLAY nastepnego nagrania (para, powtorzenie, petla, playlista).
// Bez BUSY: petla tylko przez polecenie modulu "powtarzaj" (klony czesto je ignoruja), powtorzenia x1.
#define DSO_PIN_BUSY  34          // przewod BUSY podlaczony do GPIO 34 (26.11); -1 = brak przewodu

// Stan widoczny z petli glownej (status, priorytety). Pisza: playDsoMessage/stopDso (od razu) i zadanie DSO.
static volatile int  dsoUtwor = 0;        // aktualnie grany plik (0 = cisza)
static volatile int  dsoUtwor2 = 0;       // drugi plik pary (0 = brak)
static volatile int  dsoPozostalo = 0;    // ile powtorzen jeszcze po biezacym (-1 = w kolko)
static volatile int  dsoPrio = -1;        // priorytet biezacego komunikatu (-1 = cisza)
static volatile int  dsoMuzyka = 0;       // muzyka wstrzymana przez komunikat (0 = brak)
static volatile int  dsoLPoz = 0, dsoLDl = 0;   // playlista: pozycja 1..n i dlugosc (0 = nie gra playlista)
static volatile bool dsoPauzaStan = false;      // muzyka w pauzie
static volatile int  dsoTrybStan = 0;          // tryb playlisty (DsoTrybListy)

// --- katalog i wersja komunikatow (jezyk/glos) ---
static int dsoJez = DSO_PL, dsoGl = DSO_GLOS_M;
int dsoNumerPliku(int kom, int jez, int glos) { return (jez * 2 + glos) * 5 + kom; }
const char* dsoNazwa(int kom) {
  switch (kom) { case DSO_KOM_ALARM: return "ALARM"; case DSO_KOM_ODWOLANIE: return "ODWOLANIE";
                 case DSO_KOM_TESTY_START: return "TESTY START"; case DSO_KOM_TESTY_KONIEC: return "TESTY KONIEC";
                 case DSO_KOM_SERWIS: return "PRACE SERWIS."; }
  return "?";
}
int dsoDomyslnePowtorzenia(int kom) { return kom == DSO_KOM_ALARM ? DSO_W_PETLI : (kom == DSO_KOM_ODWOLANIE ? 3 : 2); }
int dsoJezyk() { return dsoJez; }
int dsoGlos()  { return dsoGl; }
void dsoUstawWersje(int jez, int glos) {
  dsoJez = (jez == DSO_EN || jez == DSO_PL_EN) ? jez : DSO_PL;
  dsoGl = (glos == DSO_GLOS_K) ? DSO_GLOS_K : DSO_GLOS_M;
  Preferences p; p.begin("sap_dso", false); p.putUChar("jez", dsoJez); p.putUChar("glos", dsoGl); p.end();
}

static QueueHandle_t dsoQueue = nullptr;
static volatile bool dsoOnline = false;            // modul odpowiada na zapytania (diagnostyka)
static volatile bool dsoInitDone = false;          // inicjalizacja zakonczona
static volatile unsigned long dsoBusySince = 0;    // >0 = trwa wykonywanie polecenia
// Glosnosc 0-30 osobno dla: muzyki (operator), komunikatow (serwis) i alarmow (admin) - v2.8
static volatile uint8_t dsoVolR[3] = { DSO_GLOSNOSC_DOMYSLNA, DSO_GLOSNOSC_DOMYSLNA, DSO_GLOSNOSC_DOMYSLNA };
static int rodzajGlosnosci(int prio) {
    return prio == DSO_PRIO_MUZYKA ? DSO_VOL_MUZYKA : prio == DSO_PRIO_RECZNY ? DSO_VOL_KOMUNIKATY : DSO_VOL_ALARM;
}
static const unsigned long DSO_STUCK_MS = 3000;    // polecenie dluzej niz 3 s = zawieszenie
// --- v4.1: kontrola modulu ---
static const unsigned long DSO_KONTROLA_MS = 3000;      // cisza: zapytanie do modulu co 3 s
static const unsigned long DSO_KONTROLA_GRA_MS = 5000;  // w trakcie odtwarzania co 5 s (0 = nie pytaj; gdyby bylo slychac trzaski)
static const unsigned long DSO_START_MS = 2500;         // tyle czasu modul ma na rozpoczecie odtwarzania (BUSY = LOW)
static const unsigned long DSO_PONOW_MS = 10000;        // komunikat w petli (alarm): kolejna proba po nieudanym starcie
static volatile uint8_t dsoUst = DSO_UST_BRAK;
static const unsigned long DSO_BOOT_MS = 2000;     // czas na wlaczenie sie modulu i odczyt karty SD

// ---------------------------------------------------------------------
// WAZNE: wiele modulow DFPlayer (klony z ukladem MH2024K / GD3200B) NIE
// odsyla poprawnych odpowiedzi na UART, a mimo to wykonuje polecenia.
// Dlatego polecenia wysylamy ZAWSZE ("wyslij i zapomnij"), bez czekania
// na potwierdzenia. Reset modulu: na starcie i gdy nagranie nie ruszy.
// ---------------------------------------------------------------------
static void dsoTask(void* arg) {
    vTaskDelay(pdMS_TO_TICKS(DSO_BOOT_MS));

    dsoBusySince = millis();
    myDFPlayer.begin(dsoSerial, /*isACK=*/false, /*doReset=*/false); // bez resetu, bez ACK
    myDFPlayer.setTimeOut(300);
    // v4.1.1: reset modulu na starcie centrali. Przy restarcie ESP32 linia TX sypie zakloceniami, a modul
    // (gdy nie stracil zasilania) moglby grac dalej stary komunikat.
    myDFPlayer.reset();
    vTaskDelay(pdMS_TO_TICKS(1500));
    myDFPlayer.volume(dsoVolR[DSO_VOL_ALARM]);
    vTaskDelay(pdMS_TO_TICKS(100));

    // --- v4.1: rozmowa z modulem. Modul sam zglasza wyjecie / wlozenie karty, swoj rozruch i bledy plikow. ---
    bool ustOdp = false, ustKarta = false, ustStart = false;      // trzy niezalezne usterki
    bool zRestartu = false, brakPliku = false;
    unsigned long ostRestart = millis();
    auto zglosUsterke = [&]() {
        uint8_t n = ustOdp ? DSO_UST_ODPOWIEDZ : ustKarta ? DSO_UST_KARTA : ustStart ? DSO_UST_START : DSO_UST_BRAK;
        if (n != dsoUst) { dsoUst = n; Serial.printf("DSO: %s\n", n ? dsoAwariaOpis(n) : "usterka ustapila"); }
    };
    auto zdarzenie = [&](uint8_t typ, int par) {
        if (typ == DFPlayerCardRemoved) ustKarta = true;
        else if (typ == DFPlayerCardInserted) ustKarta = false;
        else if (typ == DFPlayerCardOnline) { ustKarta = false; if (millis() - ostRestart > 5000) zRestartu = true; }
        else if (typ == DFPlayerError && (par == FileIndexOut || par == FileMismatch)) brakPliku = true;
    };
    auto odbierz = [&]() {                                        // wiadomosci samoczynne modulu
        for (int i = 0; i < 8 && myDFPlayer.available(); i++) { uint8_t typ = myDFPlayer.readType(); zdarzenie(typ, myDFPlayer.read()); }
    };
    // Wynik: >= 0 wartosc, -1 = brak odpowiedzi, -2 = modul odpowiedzial bledem
    auto zapytaj = [&](bool oKarte) -> int {
        odbierz();
        for (int i = 0; i < 3; i++) {
            int v = oKarte ? myDFPlayer.readFileCounts(DFPLAYER_DEVICE_SD) : myDFPlayer.readVolume();
            uint8_t typ = myDFPlayer.readType();                  // readType() zeruje tez znacznik odbioru
            if (typ == DFPlayerFeedBack) return v < 0 ? 0 : v;
            if (typ == TimeOut) return -1;
            if (typ == DFPlayerError) return -2;
            zdarzenie(typ, myDFPlayer.read());                    // w odpowiedz wcielo sie zdarzenie - pytamy jeszcze raz
        }
        return -2;
    };
    int vol = zapytaj(false);                     // max ~0,3 s
    if (vol == -2) vol = 0;
    dsoBusySince = 0;
    // Klony DFPlayera bywaja nieme. Kontrola odpowiedzi dziala tylko dla modulu, ktory kiedykolwiek odpowiadal (pamiec NVS).
    bool znaOdp, znaKarte;
    { Preferences p; p.begin("sap_dso", false);
      znaOdp = p.getBool("odp", false); znaKarte = p.getBool("karta", false);
      if (vol >= 0 && !znaOdp) { znaOdp = true; p.putBool("odp", true); }
      p.end(); }

    dsoOnline = (vol >= 0);
    if (dsoOnline) Serial.printf("DSO: Modul odpowiada (glosnosc %d). Gotowy.\n", vol);
    else Serial.println(F("DSO: Modul nie odsyla odpowiedzi (czesto u klonow) - polecenia i tak beda wysylane."));
    dsoInitDone = true;

#if DSO_PIN_BUSY >= 0
    pinMode(DSO_PIN_BUSY, INPUT);   // GPIO 34: tylko wejscie, bez podciagania (BUSY steruje DFPlayer)
#endif
    // Program = to, co NAPRAWDE gra (pojedynczy plik, para PL+EN, powtorzenia albo playlista).
    struct Program { int plik, plik2, prio, poz, czesc;
                     uint16_t lista[DSO_LISTA_MAX], orig[DSO_LISTA_MAX]; uint8_t ln, lpos, tryb;
                     bool pauza, utracony; };   // utracony = modul gral cos innego, wznowienie od poczatku utworu
    Program cur = {}, muz = {};                 // muz = muzyka/playlista wstrzymana przez komunikat
    cur.prio = -1;
    unsigned long cichoOd = 0, ostatniPlay = 0;
    bool ruszyl = false;                        // v4.1: BUSY potwierdzil, ze nagranie naprawde gra
    int  probyStartu = 0;
    unsigned long ostKontrola = millis(); int brakOdp = 0, brakKarty = 0, licznikKontroli = 0;

    int glosnoscTeraz = -1;
    auto glosnosc = [&](int prio, bool zawsze) {                 // poziom wg rodzaju programu (muzyka / komunikat / alarm)
        int v = dsoVolR[rodzajGlosnosci(prio)];
        if (zawsze || v != glosnoscTeraz) { myDFPlayer.volume(v); glosnoscTeraz = v; vTaskDelay(pdMS_TO_TICKS(30)); }
    };
    auto graj = [&](int plik) {
        myDFPlayer.playMp3Folder(plik);                         // /MP3/00NN.mp3
        ostatniPlay = millis(); cichoOd = 0; ruszyl = false; brakPliku = false;
    };
    auto publikuj = [&]() {                                     // stan dla petli glownej
        dsoUtwor = cur.plik; dsoUtwor2 = cur.plik2; dsoPrio = cur.plik ? cur.prio : -1;
        dsoPozostalo = cur.poz; dsoMuzyka = muz.plik;
        dsoLPoz = cur.ln ? cur.lpos + 1 : 0; dsoLDl = cur.ln;
        dsoPauzaStan = cur.plik && cur.pauza; dsoTrybStan = cur.tryb;
    };
    auto cisza = [&]() { cur = {}; cur.prio = -1; publikuj(); };
    // Losowa kolejnosc (Fisher-Yates); pierwszy = 'pierwszy' (np. aktualny utwor), jesli podany
    auto tasuj = [&](Program& p, int pierwszy) {
        memcpy(p.lista, p.orig, sizeof(p.lista));
        for (int i = p.ln - 1; i > 0; i--) { int j = (int)random(i + 1); uint16_t t = p.lista[i]; p.lista[i] = p.lista[j]; p.lista[j] = t; }
        if (pierwszy) for (int i = 0; i < p.ln; i++) if (p.lista[i] == pierwszy) { p.lista[i] = p.lista[0]; p.lista[0] = (uint16_t)pierwszy; break; }
        p.lpos = 0;
    };
    auto grajPozycje = [&]() {
        cur.plik = cur.lista[cur.lpos]; cur.czesc = 0; cur.pauza = false; cur.utracony = false;
        graj(cur.plik); publikuj();
        Serial.printf("DSO: playlista %d/%d - /MP3/%04d.mp3\n", cur.lpos + 1, cur.ln, cur.plik);
    };
    // Nastepny utwor playlisty; false = koniec (bez powtarzania)
    auto nastepnyZListy = [&]() -> bool {
        if (cur.lpos + 1 < cur.ln) cur.lpos++;
        else if (cur.tryb & DSO_LISTA_RAZ) return false;
        else if (cur.tryb & DSO_LISTA_LOSOWO) {                 // nowa runda losowa, bez tego samego utworu pod rzad
            int ostatni = cur.plik; tasuj(cur, 0);
            if (cur.ln > 1 && cur.lista[0] == ostatni) { cur.lista[0] = cur.lista[1]; cur.lista[1] = (uint16_t)ostatni; }
        } else cur.lpos = 0;
        grajPozycje();
        return true;
    };
    // Nowy program: muzyka przerwana KOMUNIKATEM czeka; kazdy inny program ja kasuje
    auto start = [&](const Program& p) {
        if (cur.plik && cur.prio == DSO_PRIO_MUZYKA && p.prio == DSO_PRIO_RECZNY) { muz = cur; muz.utracony = true; }
        else if (p.prio != DSO_PRIO_RECZNY) muz = {};
        cur = p; probyStartu = 0;
        myDFPlayer.disableLoop();
        glosnosc(cur.prio, true);                 // zawsze - takze na wypadek samoczynnego restartu modulu
        vTaskDelay(pdMS_TO_TICKS(20));
        graj(cur.plik);
        publikuj();
    };
    // Modul po resecie / powrocie zasilania: glosnosc od nowa i biezacy program od poczatku pliku (alarm nie moze ucichnac)
    auto poRestarcie = [&](const char* powod) {
        ostRestart = millis(); zRestartu = false; glosnoscTeraz = -1;
        if (cur.plik && !cur.pauza) {
            myDFPlayer.disableLoop();
            glosnosc(cur.prio, true);
            cur.czesc = 0;
            graj(cur.plik);
            Serial.printf("DSO: %s - ponownie /MP3/%04d.mp3 (prio %d)\n", powod, cur.plik, cur.prio);
        } else {
            if (cur.plik) cur.utracony = true;                  // muzyka w pauzie: wznowienie od poczatku utworu
            myDFPlayer.volume(dsoVolR[DSO_VOL_ALARM]);
            Serial.printf("DSO: %s - modul gotowy (cisza)\n", powod);
        }
    };
    auto muzykaGra = [&]() { return cur.plik && cur.prio == DSO_PRIO_MUZYKA; };

    DsoCmd cmd;
    for (;;) {
        if (xQueueReceive(dsoQueue, &cmd, pdMS_TO_TICKS(200)) == pdTRUE) {
            dsoBusySince = millis();
            if (cmd.type == DSO_CMD_PLAY) {
                bool wPetli = (cmd.powtorzenia == DSO_W_PETLI);
                Program p = {}; p.plik = cmd.track; p.plik2 = cmd.track2; p.prio = cmd.prio;
                p.poz = wPetli ? -1 : cmd.powtorzenia - 1;
                start(p);
#if DSO_PIN_BUSY < 0
                if (wPetli) { vTaskDelay(pdMS_TO_TICKS(150)); myDFPlayer.enableLoop(); }   // bez BUSY: polecenie modulu
#endif
                Serial.printf("DSO: PLAY /MP3/%04d.mp3%s (%s, prio %d)\n", cmd.track,
                              cmd.track2 ? " + para" : "", wPetli ? "w petli" : "powtorzenia", cmd.prio);
#if DSO_PIN_BUSY < 0
                if (!wPetli) cisza();                     // bez BUSY nie wiemy, kiedy sie skonczy
#endif
            } else if (cmd.type == DSO_CMD_LISTA) {
                Program p = {}; p.prio = DSO_PRIO_MUZYKA; p.ln = cmd.n; p.tryb = cmd.tryb;
                memcpy(p.orig, cmd.lista, sizeof(p.orig)); memcpy(p.lista, cmd.lista, sizeof(p.lista));
                if (p.tryb & DSO_LISTA_LOSOWO) tasuj(p, 0);
                p.plik = p.lista[p.lpos];
                start(p);
                Serial.printf("DSO: playlista (%d utworow, tryb %d) - /MP3/%04d.mp3\n", cmd.n, cmd.tryb, p.plik);
            } else if (cmd.type == DSO_CMD_NEXT) {
                if (muzykaGra() && cur.ln && !nastepnyZListy()) cisza();
            } else if (cmd.type == DSO_CMD_PREV) {
                if (muzykaGra()) {
                    // jak w odtwarzaczach: po 3 s utworu - od poczatku, wczesniej - poprzedni utwor
                    if (cur.ln && !cur.pauza && millis() - ostatniPlay < 3000) {
                        if (cur.lpos > 0) cur.lpos--;
                        else if (!(cur.tryb & DSO_LISTA_RAZ)) cur.lpos = cur.ln - 1;
                        grajPozycje();
                    } else { cur.pauza = false; cur.utracony = false; graj(cur.plik); publikuj(); }
                }
            } else if (cmd.type == DSO_CMD_PAUSE) {
                if (muzykaGra() && !cur.pauza) { myDFPlayer.pause(); cur.pauza = true; publikuj(); Serial.println("DSO: muzyka - pauza"); }
            } else if (cmd.type == DSO_CMD_RESUME) {
                if (muzykaGra() && cur.pauza) {
                    cur.pauza = false;
                    if (cur.utracony) { cur.utracony = false; glosnosc(cur.prio, false); graj(cur.plik); }   // po komunikacie - od poczatku utworu
                    else { myDFPlayer.start(); ostatniPlay = millis(); cichoOd = 0; }   // dalej od miejsca pauzy
                    publikuj(); Serial.println("DSO: muzyka - wznowienie");
                }
            } else if (cmd.type == DSO_CMD_MODE) {
                Program* p = (cur.plik && cur.ln) ? &cur : (muz.plik && muz.ln ? &muz : nullptr);
                if (p) {
                    bool losByl = p->tryb & DSO_LISTA_LOSOWO, losJest = cmd.tryb & DSO_LISTA_LOSOWO;
                    p->tryb = cmd.tryb;
                    if (losJest && !losByl) tasuj(*p, p->plik);                    // aktualny zostaje, reszta losowo
                    if (!losJest && losByl) for (int i = 0; i < p->ln; i++) {        // powrot do kolejnosci playlisty
                        p->lista[i] = p->orig[i]; if (p->orig[i] == p->plik) p->lpos = (uint8_t)i; }
                    publikuj();
                }
            } else if (cmd.type == DSO_CMD_ZASILANIE) {
                // Modul DFPlayer zgubil glosnosc i przestal grac (reset po zaniku zasilania): rozruch modulu,
                // potem glosnosc od nowa i biezacy program od poczatku pliku (alarm/komunikat nie moze ucichnac).
                vTaskDelay(pdMS_TO_TICKS(1500));
                poRestarcie("po zaniku zasilania");
            } else if (cmd.type == DSO_CMD_VOL) {
                if (cur.plik) glosnosc(cur.prio, false);  // nowa glosnosc dziala od razu, jesli dotyczy tego, co gra
                Serial.printf("DSO: glosnosc muzyka %d, komunikaty %d, alarm %d\n", dsoVolR[0], dsoVolR[1], dsoVolR[2]);
            } else {
                cur = {}; cur.prio = -1; muz = {}; publikuj();
                myDFPlayer.disableLoop();
                vTaskDelay(pdMS_TO_TICKS(50));
                myDFPlayer.stop();
            }
            dsoBusySince = 0;
        }
        // --- v4.1: KONTROLA MODULU (odpowiedz na UART + karta SD) ---
        odbierz();
        if (zRestartu) { vTaskDelay(pdMS_TO_TICKS(500)); poRestarcie("modul uruchomil sie ponownie"); }
        bool graTeraz = cur.plik && !cur.pauza;
        unsigned long coIle = graTeraz ? DSO_KONTROLA_GRA_MS : DSO_KONTROLA_MS;
        if (znaOdp && coIle && millis() - ostKontrola >= coIle && (!graTeraz || millis() - ostatniPlay > DSO_START_MS)) {
            int v = zapytaj(false);
            if (v == -1) { if (++brakOdp >= 2) { brakOdp = 2; ustOdp = true; } }
            else {
                dsoOnline = true; brakOdp = 0;
                if (ustOdp) { ustOdp = false; vTaskDelay(pdMS_TO_TICKS(1000)); poRestarcie("modul znow odpowiada"); }
                if (!graTeraz && ++licznikKontroli % 2 == 0) {    // karta: tylko w ciszy, co 6 s
                    int n = zapytaj(true);
                    if (n > 0) {
                        brakKarty = 0; ustKarta = false;
                        if (!znaKarte) { znaKarte = true; Preferences p; p.begin("sap_dso", false); p.putBool("karta", true); p.end(); }
                    } else if (n != -1 && znaKarte && ++brakKarty >= 2) { brakKarty = 2; ustKarta = true; }
                }
            }
            ostKontrola = millis();
        }
#if DSO_PIN_BUSY >= 0
        // --- v4.1: czy nagranie naprawde ruszylo? Brak BUSY -> reset modulu i druga proba -> usterka ---
        if (cur.plik && !cur.pauza) {
            unsigned long od = millis() - ostatniPlay;
            if (!ruszyl && od > 300 && digitalRead(DSO_PIN_BUSY) == LOW) { ruszyl = true; probyStartu = 0; ustStart = false; }
            bool zPanelu = cur.prio == DSO_PRIO_RECZNY || cur.prio == DSO_PRIO_MUZYKA;
            if (!ruszyl && od > DSO_START_MS && !(brakPliku && zPanelu)) {
                if (probyStartu > 0) ustStart = true;
                if (probyStartu == 0 || (cur.poz < 0 && od > DSO_PONOW_MS)) {
                    probyStartu = 1;
                    int plikTeraz = cur.czesc ? cur.plik2 : cur.plik;
                    Serial.printf("DSO: /MP3/%04d.mp3 nie ruszyl - reset modulu i ponowna proba\n", plikTeraz);
                    ostRestart = millis(); myDFPlayer.reset(); vTaskDelay(pdMS_TO_TICKS(1500)); odbierz();
                    myDFPlayer.disableLoop(); glosnosc(cur.prio, true); graj(plikTeraz);
                } else if (cur.poz >= 0) {
                    Serial.printf("DSO: /MP3/%04d.mp3 - odtwarzanie nieudane\n", cur.plik);
                    cisza();
                }
            }
        }
        zglosUsterke();
        // Koniec nagrania (BUSY = HIGH przez 1 s): para / playlista / powtorzenie / wznowienie muzyki / koniec
        if (cur.plik && !cur.pauza && (ruszyl || brakPliku) && millis() - ostatniPlay > 2000) {
            if (digitalRead(DSO_PIN_BUSY) == HIGH) {                 // HIGH = nie gra
                if (cichoOd == 0) cichoOd = millis();
                else if (millis() - cichoOd > 1000) {
                    if (cur.czesc == 0 && cur.plik2) {
                        cur.czesc = 1; graj(cur.plik2);
                        Serial.printf("DSO: para - /MP3/%04d.mp3\n", cur.plik2);
                    } else if (cur.ln) {
                        if (!nastepnyZListy()) { Serial.println("DSO: playlista zakonczona"); cisza(); }
                    } else if (cur.poz != 0) {
                        if (cur.poz > 0) cur.poz--;
                        cur.czesc = 0; graj(cur.plik); publikuj();
                        Serial.printf("DSO: ponownie /MP3/%04d.mp3 (BUSY)\n", cur.plik);
                    } else if (muz.plik && cur.prio == DSO_PRIO_RECZNY) {
                        cur = muz; muz = {}; cur.czesc = 0;
                        if (cur.pauza) { publikuj(); Serial.println("DSO: komunikat zakonczony - muzyka zostaje w pauzie"); }
                        else {
                            Serial.printf("DSO: komunikat zakonczony - wraca muzyka /MP3/%04d.mp3\n", cur.plik);
                            cur.utracony = false; glosnosc(cur.prio, false); graj(cur.plik); publikuj();
                        }
                    } else {
                        Serial.printf("DSO: komunikat /MP3/%04d.mp3 zakonczony\n", cur.plik);
                        cisza(); cichoOd = 0;
                    }
                }
            } else cichoOd = 0;
        }
#else
        zglosUsterke();
#endif
    }
}

void initDso() {
    Serial.println(F("DSO: Start inicjalizacji (w tle)..."));
    { Preferences p; p.begin("sap_dso", true);
      dsoJez = p.getUChar("jez", DSO_PL); if (dsoJez > DSO_PL_EN) dsoJez = DSO_PL;
      dsoGl = p.getUChar("glos", DSO_GLOS_M);
      uint8_t stara = p.getUChar("vol", DSO_GLOSNOSC_DOMYSLNA);         // v2.1-2.7: jedna glosnosc dla wszystkiego
      if (stara > 30) stara = DSO_GLOSNOSC_DOMYSLNA;
      const char* klucze[3] = { "volM", "volK", "volA" };
      for (int r = 0; r < 3; r++) { uint8_t v = p.getUChar(klucze[r], stara); dsoVolR[r] = v > 30 ? stara : v; }
      p.end(); }
    dsoSerial.begin(9600, SERIAL_8N1, 16, 17); // RX=16, TX=17
    if (!dsoQueue) dsoQueue = xQueueCreate(8, sizeof(DsoCmd));
    // Rdzen 0 (rdzen 1 = logika centrali), niski priorytet
    xTaskCreatePinnedToCore(dsoTask, "DsoTask", 4096, NULL, 1, NULL, 0);
}

bool playDsoMessage(int plik, int powtorzenia, int priorytet, int plik2) {
    if (plik < 1 || plik > 999 || plik2 < 0 || plik2 > 999) { Serial.println("DSO: Nieobslugiwany numer pliku."); return false; }
    if (dsoUtwor && priorytet < dsoPrio) {
        Serial.printf("DSO: /MP3/%04d.mp3 odrzucony - gra komunikat o wyzszym priorytecie\n", plik);
        return false;
    }
    DsoCmd cmd = {}; cmd.type = DSO_CMD_PLAY; cmd.track = plik; cmd.track2 = plik2;
    cmd.powtorzenia = powtorzenia < 0 ? 1 : powtorzenia; cmd.prio = priorytet;
    dsoUtwor = plik; dsoUtwor2 = plik2; dsoPrio = priorytet;   // od razu (kolejne zlecenie widzi priorytet przed wykonaniem)
    if (!dsoQueue || xQueueSend(dsoQueue, &cmd, 0) != pdTRUE) {
        Serial.println("DSO: Kolejka polecen pelna - polecenie pominiete!");
        return false;
    }
    return true;
}

bool dsoKomunikat(int kom, int powtorzenia, int priorytet) {
    int glos = dsoGl;
    int plik  = dsoNumerPliku(kom, dsoJez == DSO_EN ? DSO_EN : DSO_PL, glos);
    int plik2 = dsoJez == DSO_PL_EN ? dsoNumerPliku(kom, DSO_EN, glos) : 0;   // PL+EN: po polskim angielski
    Serial.printf("DSO: komunikat %s (%s/%s) -> plik %d%s\n", dsoNazwa(kom),
                  dsoJez == DSO_EN ? "EN" : (dsoJez == DSO_PL_EN ? "PL+EN" : "PL"), glos == DSO_GLOS_K ? "K" : "M",
                  plik, plik2 ? " + para" : "");
    return playDsoMessage(plik, powtorzenia, priorytet, plik2);
}

bool dsoGrajListe(const uint16_t* pliki, int n, int tryb) {
    if (n < 1 || n > DSO_LISTA_MAX) return false;
    for (int i = 0; i < n; i++) if (pliki[i] < 1 || pliki[i] > 999) return false;
    if (dsoUtwor && DSO_PRIO_MUZYKA < dsoPrio) return false;          // gra cos waznejszego niz muzyka
    DsoCmd cmd = {}; cmd.type = DSO_CMD_LISTA; cmd.prio = DSO_PRIO_MUZYKA;
    cmd.n = (uint8_t)n; cmd.tryb = (uint8_t)(tryb & 3);
    memcpy(cmd.lista, pliki, n * sizeof(uint16_t));
    dsoUtwor = pliki[0]; dsoUtwor2 = 0; dsoPrio = DSO_PRIO_MUZYKA; dsoLPoz = 1; dsoLDl = n;
    if (!dsoQueue || xQueueSend(dsoQueue, &cmd, 0) != pdTRUE) { Serial.println("DSO: Kolejka polecen pelna!"); return false; }
    return true;
}
static void dsoProste(DsoCmdType t, int tryb = 0) {
    DsoCmd cmd = {}; cmd.type = t; cmd.tryb = (uint8_t)tryb;
    if (dsoQueue) xQueueSend(dsoQueue, &cmd, 0);
}
void dsoNastepny()  { dsoProste(DSO_CMD_NEXT); }
void dsoPoprzedni() { dsoProste(DSO_CMD_PREV); }
void dsoPauza()     { dsoProste(DSO_CMD_PAUSE); }
void dsoWznow()     { dsoProste(DSO_CMD_RESUME); }
void dsoUstawTrybListy(int tryb) { dsoProste(DSO_CMD_MODE, tryb & 3); }
void dsoPoZanikuZasilania() { dsoProste(DSO_CMD_ZASILANIE); }
bool dsoWPauzie()   { return dsoUtwor && dsoPauzaStan; }
int  dsoTrybListy() { return dsoTrybStan; }
int dsoListaPozycja() { return dsoUtwor ? (int)dsoLPoz : 0; }
int dsoListaDlugosc() { return dsoUtwor ? (int)dsoLDl : 0; }

bool dsoGra() { return dsoUtwor != 0; }
int  dsoAktualnyPlik() { return dsoUtwor; }
int  dsoDrugiPlik() { return dsoUtwor ? (int)dsoUtwor2 : 0; }
int  dsoMuzykaWstrzymana() { return dsoMuzyka; }
int  dsoPriorytet() { return dsoUtwor ? (int)dsoPrio : -1; }
int  dsoPozostalePowtorzenia() { return dsoPozostalo; }
int  dsoGlosnosc(int rodzaj) { return (rodzaj >= 0 && rodzaj < 3) ? dsoVolR[rodzaj] : 0; }
void dsoUstawGlosnosc(int rodzaj, int v) {
    if (rodzaj < 0 || rodzaj > 2) return;
    v = v < 0 ? 0 : (v > 30 ? 30 : v);
    dsoVolR[rodzaj] = (uint8_t)v;
    const char* klucze[3] = { "volM", "volK", "volA" };
    Preferences p; p.begin("sap_dso", false); p.putUChar(klucze[rodzaj], (uint8_t)v); p.end();
    DsoCmd cmd = {}; cmd.type = DSO_CMD_VOL;
    if (dsoQueue) xQueueSend(dsoQueue, &cmd, 0);
}

void stopDso() {
    Serial.println("DSO: Wyciszenie komunikatu.");
    dsoUtwor = 0; dsoUtwor2 = 0; dsoPrio = -1; dsoMuzyka = 0; dsoLPoz = 0; dsoLDl = 0; dsoPauzaStan = false;
    DsoCmd cmd = {}; cmd.type = DSO_CMD_STOP;
    if (!dsoQueue || xQueueSend(dsoQueue, &cmd, 0) != pdTRUE) {
        Serial.println("DSO: Kolejka polecen pelna - polecenie pominiete!");
    }
}

bool isDsoOnline() { return dsoOnline; }

bool isDsoInitDone() { return dsoInitDone; }

int dsoAwaria() { return isDsoStuck() ? DSO_UST_ZAWIESZENIE : (int)dsoUst; }
const char* dsoAwariaOpis(int ktora) {
    switch (ktora) { case DSO_UST_ODPOWIEDZ: return "BRAK ODPOWIEDZI"; case DSO_UST_KARTA: return "BRAK KARTY SD";
                     case DSO_UST_START: return "NIE ODTWARZA"; case DSO_UST_ZAWIESZENIE: return "ZAWIESZENIE"; }
    return "";
}

bool isDsoStuck() {
    unsigned long since = dsoBusySince;
    return since != 0 && (millis() - since) > DSO_STUCK_MS;
}
