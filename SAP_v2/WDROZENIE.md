# Wdrożenie SAP: centrala v2.8 + panel WWW v2.8 → etap 3.0

Wszystko w darmowych planach, bez podawania karty.
Stan na: **01.12.2026 22:54 — centrala 2.9 (DOR-40 + przekaźnik kasowania) działa; PILNE: fałszywe alarmy przy spadkach szyny 12 V — sekcja „▶ Wznowienie pracy”; spotkanie 03.12; etap 2.x zaliczony; potem 3.0 — konfigurator (wprowadzenie niżej).**

## Postęp

| Etap | Co | Status |
|------|----|--------|
| A | Broker EMQX Serverless: konta i uprawnienia | ✅ zrobione i przetestowane |
| B | Projekt Pages `sap-wizualizacja`: baza D1 i zmienne | ✅ zrobione |
| C | Panel wdrożony, pierwsze konto (`igor`), logowanie | ✅ działa |
| D | Firmware ESP32: nowy broker, PIN-y, odzyskiwanie Wi-Fi | ✅ działa |
| E | Worker `sap-api`: wyłączenie publicznego odczytu logów | ✅ wdrożone |
| F | Testy końcowe i sprzątanie | ✅ zrobione 19.11 |
| G | Alarmowanie na stanowisku operatora (okno tylko w T1, ramki, dźwięk) | ✅ wgrane i przetestowane 19.11 |
| H | Sieć i DSO w osobnych wątkach + watchdog | ✅ wgrane 19.11; zawieszanie zniknęło, DSO gra |
| I | Wyświetlacz z instrukcjami w alarmie, opis linii | ✅ wgrane 19.11 |
| Bezp. | Nowe hasło Wi-Fi, nowy `API_KEY`, `Secrets.h` usunięty z GitHuba | ✅ zrobione |
| J | Pamięć zdarzeń: pełne nazwy alarmów + miejsce; ponowne hasło po błędzie | ✅ wgrane i przetestowane 20.11 (kosmetyka → L) |
| K | Etap 1: zegar (NTP), ekran LCD w czuwaniu, czyszczenie menu przy alarmie | ✅ wgrane i przetestowane 20.11 (ekran alarmu → L) |
| L | Kosmetyka LCD: ekran alarmu bez podpowiedzi, format miejsca `S:… \| L:n`, wpisy jednoliniowe | ✅ wgrane 20.11 |
| M | Etap 2a: wejścia i linie dozorowe (8 wejść), konfiguracja w centrali, blokada każdej linii osobno | ✅ wykonane 25.11 |
| M2 | Poprawki konfiguracji: pin wejścia edytowalny, kolejność menu, wyjście klawiszem C, blokowanie linii w alarmie | ✅ wgrane 25.11 (blokowanie w alarmie przetestowane) |
| M3 | KONFIGURACJA jako całość: kopia robocza, pytania o zatwierdzenie i zapis, KONF vN obejmuje T1/T2 | ✅ wgrane 25.11 |
| N | Ekran główny z kursorem, personel obecny/nieobecny, tryb alarmu 1/2-stopniowy dla linii | ✅ wgrane 25.11 (alarm 1/2-stopniowy i personel przetestowane) |
| O | Testowanie (DSO, VENT, STREFY), testy trwają do OFF, wybór personelu, płynący napis, liczby do prawej | ✅ wgrane 25.11 (testy przetestowane) |
| P | ALARMY TESTOWE, nowa kolejność menu testów, komunikaty DSO w pętli | ✅ wykonane (pętla działa po podłączeniu BUSY → GPIO 34, 26.11) |
| Q | Panel WWW nadąża za fizyczną klawiaturą w nowych ekranach list | ✅ wgrane 26.11 (razem z R) |
| R | Katalog komunikatów DSO (20 plików), alarm w pętli, odwołanie ×3, TEST DSO ON/OFF, priorytety | ✅ zaliczone 26.11 („na szóstkę z plusem”) |
| 2.0 | Wersja 2.0: numer wersji w centrali i panelu, kosmetyka panelu WWW (v małe, wyjaśnienie przy zapisie) | ✅ zawarta w 2.1 |
| 2.1 | Panel operatora DSO `/dso`, role admin/serwis/operator, strona kont `/konta`, katalog nagrań w D1 | ✅ wgrane 27.11 — panel działa, centrala odrzucała polecenia → 2.2 |
| 2.2 | Poprawka: centrala odrzucała każde polecenie z panelu DSO (32-bitowy `long` w ESP32); odpowiedź FORMAT | ✅ wgrane 27.11 — komunikaty z panelu działają |
| 2.3 | Panel DSO: PL / EN / PL+EN (para = jedno powtórzenie), muzyka z wznawianiem, ewakuacja z panelu, ×1–×5, duży przycisk potwierdzenia, „Ostatnie polecenie” | ✅ zaliczone 27.11 (etap 2.x) |
| 2.4 | Tylko panel: katalog jako jedna lista sortowana kliknięciem w nagłówek, kolory kategorii, „Codzienne” → „Własne”, poprawki tekstów | ✅ zaliczone 27.11 (etap 2.x) |
| 2.5 | Pasma priorytetów (komunikat ważny), podział ról w panelu DSO, playlisty muzyki | ↩ pasma wycofane w 2.6 (zbędne); role i playlisty zostają |
| 2.6 | Odtwarzacz muzyki (▶/⏸, ⏮, ⏭, losowo, powtarzanie), kreator playlist w 3 kolumnach z przeciąganiem, sortowanie, playlisty dla operatora | ✅ wgrane 27.11 — działa |
| 2.7 | Tylko panel: autor utworu, import katalogu z pliku CSV (szablon), muzyka z kafelka od razu ×1, pauza w górnym odtwarzaczu, baner alarmu → panel centrali | ✅ zaliczone 27.11 (etap 2.x) |
| 2.8 | Trzy głośności (muzyka / komunikaty / alarm), suwak muzyki na górnym pasku, edycja nagrania w oknie ✎, eksport katalogu, import: kategoria „Inne”, dowolne języki, „Alarm ewakuacja”; admin zatrzymuje każdy komunikat | ✅ zaliczone 27.11 — zamyka etap 2.x |
| **2.9** | **Linia konwencjonalna z DOR-40 (pomiar napięcia na GPIO 35), kasowanie czujek odcięciem zasilania (przekaźnik, GPIO 18), usterka ZWARCIE** | ⏳ **do wgrania (01.12) — przed spotkaniem 03.12** |
| **3.0** | **Konfigurator konfiguracji centrali w panelu WWW + wgrywanie: plik/USB-C i zdalnie z kodem autoryzacji** | 📝 **wprowadzenie gotowe — start w następnej sesji** |

**Adresy (nie są tajne):**
- Panel: https://sap-wizualizacja.pages.dev
- Broker: `u0a009b2.ala.eu-central-1.emqxsl.com` (8883 = ESP32, 8084 = przeglądarka)
- API dla centrali: `https://sap-api.lamot40.workers.dev`

---

## ▶ Wznowienie pracy (stan 01.12, 22:54)

**Stan na centrali:** wgrana 2.9 z przekaźnikiem kasowania (kanał 2, GPIO 18) — DOR-40 działa: alarm, kasowanie
przekaźnikiem, przerwa, zwarcie. **Niewgrane** (zapisane u Igora): ostatnie `Config.h`, `SensorManager.h/.cpp`,
`DsoManager.h/.cpp` (monitor tylko przy zmianie stanu, re-init LCD/DSO po zaniku zasilania, kompensacja szyny).
**Znany problem:** fałszywe alarmy z L2 przy dużym obciążeniu (DSO głośność 30, test VENT) — szyna 12 V siada
z ok. 12,7 do ok. 10,8 V, czuwanie linii spada poniżej progu 9,2 V.

**Od czego zacząć (PILNE — fałszywe alarmy i spadki napięcia):**
1. **Diagnoza spadku:** przy DSO na głośności 30 (i osobno przy teście VENT) zmierzyć napięcie na **zaciskach zasilacza**
   i na **szynie 12 V płytki**. Siada tylko na płytce → przewody/ścieżki płytki: wzmacniacz i wentylator osobnymi,
   grubszymi przewodami prosto z zasilacza. Siada na zasilaczu → zasilacz za słaby (mocniejszy / buforowy 13,8 V).
2. **Dzielnik szyny 12 V → VP (GPIO 36):** szyna +12 V (przed przekaźnikiem, punkt COM2) → 5,0 kΩ → VP → 330 Ω → GND.
   Przed wpięciem: w punkcie między rezystorami ok. 0,79 V.
3. **Wgrać** `Config.h` (z `#define PIN_ZASILANIE 36`; `DZIELNIK_ZASIL` = (górny + dolny) / dolny z pomiaru),
   `SensorManager.h/.cpp`, `DsoManager.h/.cpp`.
4. **Sprawdzić:** monitor `U = … V (przy 12,7 V; teraz … V przy szynie … V)`; szyna zgodna z multimetrem
   (`KALIBRACJA_ZASIL`); DSO na 30 + test VENT → brak fałszywych alarmów; aerozol → alarm; wyjęcie zasilacza
   z gniazdka (praca z akumulatora) → `ZANIK ZASIL.`, LCD bez krzaków, DSO gra dalej.
5. Potem lista na czwartek: pomiar prądu centrali, kartka z odpowiedziami na uwagi z seminarium, bilans akumulatora,
   GitHub (`SapMain.zip` ze starym `Secrets.h`), film.

---

## ⏳ Wersja 2.9 (01.12) — linia konwencjonalna z czujką DOR-40, kasowanie czujek przekaźnikiem (tylko centrala)

> Wersja „przed czwartkiem” (spotkanie z promotorem 03.12). Etap 3.0 (konfigurator) czeka.

### Pomiary na stole (01.12) — zaliczone
Zasilacz 12,70 V. Bez rezystora czujka w dozorowaniu działa (dioda zgaszona = normalnie), ale **alarmu bez rezystora
nie wywoływać**. Seria z 500 Ω: alarm 9,77 V (różnica tylko 2,9 V) → wybrany **1 kΩ**: czuwanie 12,69 V, alarm 8,43 V,
prąd alarmu ok. 4,3 mA. **Alarm trzyma się do odcięcia zasilania; po odcięciu czujka wraca do dozorowania.**
Gniazdo G-40: „+” wejściowy i wyjściowy łączy **czujka** (po wyjęciu brak przejścia) → EOL na wyjściu wykrywa także
wyjętą czujkę. Z EOL 5,1 kΩ (napięcie na węźle C):

| Stan | U [V] | Próg w `Config.h` |
|---|---|---|
| przerwa / brak czujki | 12,71 | > 11,7 → usterka PRZERWA |
| czuwanie | 10,61 | 9,2 – 11,7 |
| alarm | 7,72 | 5,0 – 9,2 → ALARM |
| zwarcie | 0,5 (ESP32 widzi ok. 2,8) | < 5,0 → usterka ZWARCIE |

Rezystancja czujki bez zasilania: 0,58 MΩ.

**Test z ESP32 (01.12, linia zablokowana, monitor portu):** czuwanie / alarm / przerwa / zwarcie rozpoznane.
- Kalibracja `KALIBRACJA_LINII = 1,075` (multimetr/ESP32: 1,071 czuwanie, 1,091 alarm, 1,07 przerwa — błąd prawie proporcjonalny).
- ADC ESP32 ma „martwą strefę” ok. 140 mV: zwarcie (0,5 V) widziane jako ok. 2,8 V → próg zwarcia 5,0 V.
- Szum i wyskoki ADC (do +200 mV na pinie przy ok. 530 mV, prawdopodobnie Wi-Fi / zasilanie): kondensator 100 nF
  na D35 + **mediana z 1 s** zamiast średniej → czuwanie stabilne ±0,15 V.
- **Słaby styk przy zwieraniu linii zworką** dawał chwilowo napięcie z pasma alarmu: częściowe zwarcie przez rezystancję
  ok. 2 kΩ jest elektrycznie nie do odróżnienia od czujki w alarmie (do opisu w pracy — prawdziwe centrale
  konwencjonalne mają to samo ograniczenie). Ograniczone w kodzie: alarm z DOR-40 musi być **stabilny 1 s**
  i ≥ 60% pomiarów z ostatniej sekundy w paśmie alarmu (czujka trzyma alarm do odcięcia zasilania, drgający styk — nie).
- Kasowanie zadymionej czujki → ponowny alarm (poprawnie).
- **01.12 wieczór — przekaźnik kasowania (kanał 2) zaliczony:** start centrali i kasowanie B → linia 0 V przez 3 s
  (pin 142 mV), czujka gaśnie, po ok. 8 s CZUWANIE ok. 10,5 V. Pełny cykl: aerozol → ALARM WSTĘPNY z L2 → A → B →
  kasowanie → czuwanie. PRZERWA L2 (wyjęta czujka) i ZWARCIE L2 (zworka) zgłaszane bez alarmu.
- **Zasilanie rezerwowe (test 01.12):** moduł przełączający YX860 (przekaźnik, bez ładowania) + akumulator żelowy
  12 V 1,2 Ah. Centrala pracuje dalej z akumulatora, ale przełączenie przekaźnika (kilka–kilkanaście ms) resetowało
  LCD (krzaki do restartu ESP32). Kondensatory 4 × 100 µF na szynie 12 V nie wystarczyły →
  **rozwiązanie programowe:** linia DOR-40 jest zasilana z tej samej szyny, więc spadek jej napięcia do zera na
  < 3 s (`ZANIK_ZASILANIA_MAX_MS`) = chwilowy zanik 12 V → wpis `ZANIK ZASIL. | CHWILOWY`, po 0,3 s ponowna
  inicjalizacja LCD, DFPlayer: głośność od nowa i bieżący komunikat od początku (alarm nie milknie).
  Dłuższy spadek = zwarcie linii (bez re-init). Działa tylko z aktywną linią analogową (P35).
  Docelowo: pomiar napięcia zasilania na VP (GPIO 36) — usterka ZASILANIE / praca z akumulatora.
- **Spadki szyny 12 V pod obciążeniem (test 01.12, 22:46) → fałszywe alarmy:** przy DSO na głośności 30 i teście VENT
  czuwanie linii spadało z ok. 10,5 V do 8,8–9,4 V (szyna ok. 12,7 → 10,8 V), poniżej progu alarmu 9,2 V. Alarm wyciszał
  DSO / wyłączał wentylator, napięcie wracało — „znikające” alarmy. **Rozwiązanie: pomiar szyny 12 V i kompensacja**
  (`PIN_ZASILANIE 36`): linia przeliczana do 12,7 V (U_linii × 12,7 / U_szyny), progi z pomiarów bez zmian. Ten sam
  pomiar wykrywa zanik zasilania wprost (krótki i długi) i rozróżnia go od zwarcia linii. Dzielnik szyny:
  szyna +12 V (przed przekaźnikiem) → 5,0 kΩ → VP (GPIO 36) → 330 Ω → GND (12,7 V → ok. 0,79 V; mała rezystancja
  dzielnika jest tu dopuszczalna — szyna jest mocna, prąd ok. 2,4 mA). Do pracy: tak samo robią to centrale
  (stabilizacja albo pomiar napięcia linii względem zasilania); osobno warto sprawdzić, czy spadek jest w zasilaczu,
  czy na przewodach płytki (pomiar na zaciskach zasilacza i na szynie przy DSO na 30).
- **02.12 — diagnoza: to NIE zasilacz, tylko przesunięcie masy.** Zasilacz (zaciski): 12,68 V dozór → 12,49 VENT →
  12,4 VENT+DSO; szyna 12 V płytki: 12,6 → 12,3 → 12,2 V. Multimetr na „+” gniazda: 10,29 V (VENT), 10,25 V (VENT+DSO),
  a ESP32 pokazywał 8,4–9,6 V. **Napięcie GND ESP32 względem minusa zasilacza: 72 mV (dozór), 179 mV (VENT),
  230–250 mV (VENT+DSO).** Pomiar jest odniesiony do GND ESP32, a dzielnik/linia do masy szyny 12 V — przesunięcie
  ×19,6 (dzielnik × kalibracja) daje ok. 1 V pozornego spadku linii → fałszywe alarmy. Układ zasilania: zasilacz →
  moduł przełączający (akumulator) → szyna 12 V (czujka, wentylator) → przetwornica → szyna 5 V (DFPlayer, przekaźniki,
  reszta); ESP32 na USB. **Naprawa:** masa pomiarowa = pin GND ESP32 (dolny koniec 6,1 kΩ, kondensator 100 nF, „−”
  gniazda G-40, później 330 Ω dzielnika szyny); szukanie spadków mV na odcinkach masy pod obciążeniem.
- **02.12, 14:13 — masa pomiarowa przełożona (rząd 30 = GND ESP32: 6,1 kΩ, kondensator, „−” G-40) — ZALICZONE.**
  Pin stabilny (ok. 560–595 mV, bez wyskoków do 700+), czuwanie przy VENT ok. −4%, przy VENT+DSO ok. −7% (to już
  rzeczywisty spadek szyny), brak fałszywych alarmów; alarm, kasowanie, PRZERWA, ZWARCIE wykrywane. Multimetr: rząd 24
  względem minusa zasilacza 750 mV → 850–990 mV z DSO (przesunięcie masy nadal jest, ale pomiar go już nie widzi).
  **Kalibracja `KALIBRACJA_LINII` 1,075 → 1,00:** dawne „zaniżenie ADC” było przesunięciem masy; z 1,075 czuwanie
  pokazywało 11,5 V, za blisko progu przerwy 11,7 V.
- **Pętla główna zwalnia, gdy wyłączone są urządzenia I2C** (12 V odcięte, ESP32 na USB: LCD i klawiatura nie
  odpowiadają, każde wywołanie czeka na timeout) — mediana linii schodziła ok. 90 s. W pracy jako słaby punkt;
  poprawka (krótszy timeout I2C) po 03.12. Licznik `pom./s` w monitorze pokazuje to wprost.

### Podłączenie
```
 +12 V ──[ COM2 ── NC2 ]──[ 1 kΩ ]── węzeł C ── „+” wej. G-40      „+” wyj. ──┐
        przekaźnik kanał 2              │                                      [5,1 kΩ] EOL
 GND ─────────────────────────────────┼───── „−” wej. G-40      „−” wyj. ──┘
                                        │
                     węzeł C ── 105 kΩ ─┴─┬── GPIO 35 (D35)
                                          ├── 6,1 kΩ ── GND (wspólna z ESP32!)
                                          └── 100 nF ── GND (zalecany: mniej szumu)
 Moduł przekaźników: IN2 → GPIO 18, zworka S2 na High
```
- Dzielnik 105k/6,1k (z części na stanie, proporcja 18,2): czuwanie ok. 0,58 V, bez czujki ok. 0,70 V na D35 —
  **Zener nie jest potrzebny**. Dzielnik podpięty **za** rezystorem 1 kΩ (węzeł C), nie od strony szyny 12 V
  (tam zawsze jest pełne zasilanie — błąd wyłapany 01.12).
- ESP32 mierzy w zakresie **0 dB** (do ok. 0,95 V — najdokładniejszy), 16 próbek co 10 ms + filtr; alarm z linii
  analogowej po **300 ms** (pierwszy odczyt bez tych poprawek: 8,7–9,8 V przy 10,5 V — szum i zaniżenie).
  Po wgraniu: `KALIBRACJA_LINII` = U z multimetru / U z monitora.
- **GND zasilacza 12 V musi być połączona z GND ESP32** (także gdy ESP32 jest zasilany z USB laptopa).
- Rezystor 1 kΩ: przy zwarciu ok. 0,16 W — zwykły 0,25 W wystarcza.
- **ADR-20N nie za rezystorem 1 kΩ** — jeśli ma się kasować tym samym przekaźnikiem: za NC2, przed rezystorem.
- **GPIO 35** to wejście analogowe ADC1 (działa przy włączonym Wi-Fi), tylko wejście, bez podciągania.
- Przekaźnik kanał 2 w spoczynku: COM2–NC2 zwarte → linia zasilona. GPIO 18 = HIGH → linia bez zasilania (kasowanie).
- Kanał 1 (wentylator, GPIO 15) bez zmian.

### Zmiany w centrali
- Lista pinów wejść: **P18 → P35**. GPIO 18 steruje teraz kasowaniem linii. Wejście z pinem P18 w zapisanej
  konfiguracji dostaje automatycznie swój pin domyślny (komunikat w monitorze).
- **Wejście z pinem P35 jest czytane analogowo** (napięcie na czujce), pozostałe jak dotąd (transoptor, stan niski = alarm).
  Konfiguracja w menu bez zmian: KONFIGURACJA → WEJSCIA/LINIE → np. WE2: AKTYWNE TAK, PIN P35, LINIA L2, strefa, nazwa.
- Stany linii DOR-40 — progi z pomiarów (tabela wyżej). Alarm: filtr 100 ms (jak ADR-20N). Usterki **ZWARCIE Lx** i
  **PRZERWA Lx** (np. wyjęta czujka) po 1 s: lista USTERKI na ekranie głównym, wpisy `ZWARCIE LINII` / `PRZERWA LINII`,
  po ustąpieniu `LINIA SPRAWNA`. Usterka to nie alarm.
- **Kasowanie alarmu (B)** → przekaźnik odcina linię na **3 s** (`RESET_LINII_MS`), potem **5 s** rozruchu czujek
  (`STABILIZACJA_MS`); w tym czasie linie nie są sprawdzane. Jeśli dym nadal jest — czujka zgłosi alarm ponownie (poprawnie).
- Kasowanie odbywa się też **na starcie centrali** (czujka mogła pamiętać alarm sprzed restartu).
- **Strefa w teście**: próba DOR-40 → ALARM TESTOWY → centrala sama kasuje czujkę → po ok. 8 s gotowa do kolejnej próby.
- Monitor portu: wpis **przy zmianie stanu** linii (np. `LINIA L2 (DOR): -> ALARM, U = 7.50 V (pin 380 mV, 98 pom./s)`)
  i wpis kontrolny co 60 s (`LINIA_DIAG_MS`; 0 = tylko zmiany). Oczekiwane ok. 100 pomiarów/s.

**Wgranie:** `Config.h`, `SensorManager.h`, `SensorManager.cpp`, `LiniaConfig.h`, `LiniaConfig.cpp`, `EkranGlowny.cpp`,
`DsoManager.h`, `DsoManager.cpp`. Panel WWW bez zmian (jeśli 2.8 już na Pages).

### Weryfikacja krok po kroku (najpierw bez ESP32)
Z instrukcji DOR-40 znane są tylko: **napięcie pracy 12–28 V, prąd dozorowania ≤ 60 µA, prąd alarmowania 20 mA**.
Napięcia w alarmie, czasu kasowania i czasu rozruchu producent nie podaje — dlatego etap A.
Gniazdo G-40: 6 zacisków — dwie pary „+”/„−” (wejście i wyjście linii) i dwa zaciski wskaźnika WZ-31.

| Etap | Co | Zaliczone, gdy | Jeśli nie |
|---|---|---|---|
| A1 | 12 V → 500 Ω → „+” gniazda, „−” do GND; czuwanie | U na czujce ≈ U zasilacza (spadek ok. 0,03 V) | sprawdzić zaciski / polaryzację |
| A2 | Aerozol → alarm | dioda świeci stale, U na czujce wyraźnie niżej (różnica > 3 V), alarm trwa po wywietrzeniu | czujka gaśnie sama → mniejszy rezystor (330 Ω); różnica < 3 V → plan B (WZ) |
| A3 | Odłączyć 12 V na 3 s | dioda gaśnie, po podłączeniu U wraca do czuwania | dłuższy czas (5 s) → `RESET_LINII_MS` |
| A4 | Po podłączeniu: kiedy czujka znów reaguje na aerozol | zmierzyć czas | → `STABILIZACJA_MS` |
| A5 | W alarmie: napięcie między zaciskami WZ | zapisać (plan B) | – |
| B1 | Dzielnik 100k/10k na płytce, **bez ESP32**: napięcie na węźle D35 | ok. 0,96 V (czuwanie), 1,15 V (bez czujki) | sprawdzić rezystory |
| B2 | Podłączyć D35, wgrać 2.9, WE2 → P35 | monitor: `U = …` zgodne z multimetrem (±0,3 V) | `KALIBRACJA_LINII` |
| C1 | Przekaźnik kanał 2: IN2 → GPIO 18, S2 = High | przy starcie klik, przez 3 s linia 0 V | moduł nie reaguje na 3,3 V → zworka/zasilanie modułu |
| D | Pełny scenariusz (lista „Test” niżej) | alarm → B → klik → czuwanie po ok. 8 s | – |

**Ważne przy montażu:**
- **ADR-20N nie może być za rezystorem 500 Ω.** Jeśli ma być kasowana tym samym przekaźnikiem, podłącz ją za NC2,
  ale **przed** rezystorem (równolegle do gałęzi „500 Ω + DOR-40”). Inaczej jej prąd w alarmie zaniży napięcie na DOR-40.
- **Rezystor 500 Ω min. 0,5 W**: przy zwarciu linii wydziela ok. 12² / 500 ≈ 0,29 W (rezystor 0,25 W by się grzał).
  Bez zakupów: dwa 1 kΩ 0,25 W równolegle = 500 Ω / 0,5 W.
- **Plan B (bez dzielnika):** jeśli różnica napięć czuwanie/alarm okaże się za mała, wyjście WZ czujki można podać
  na wolny kanał transoptora (jak ADR-20N) — wtedy DOR-40 to zwykłe wejście cyfrowe, a kod 2.9 potrzebny tylko do kasowania.

### Pomiary na stole (przed podłączeniem do ESP32)
**1. DOR-40: 12 V przez 500 Ω** (bez ESP32, multimetr):

| Pomiar | Gdzie | Czuwanie | Alarm (aerozol) |
|---|---|---|---|
| U zasilacza | +12 V – GND | | |
| U na czujce | (+) gniazda – GND | | |
| U na rezystorze 500 Ω | oba końce rezystora | | |
| I linii = U_rez / 500 Ω | (obliczyć) | | |

- Alarm: dioda czujki świeci stale? Ile sekund od aerozolu do alarmu?
- Kasowanie: odłącz +12 V na **3 s** → podłącz → czy czujka wróciła do czuwania (dioda, napięcie)? Jeśli nie — spróbuj 5 s
  i wpisz w `RESET_LINII_MS`.
- Po podłączeniu zasilania: po ilu sekundach napięcie jest stabilne? (→ `STABILIZACJA_MS`)
- **Progi:** `PROG_ALARM_V` = mniej więcej środek między napięciem czuwania a alarmu, np. czuwanie 11,9 V, alarm 6 V → 9 V.

**2. Prąd całej centrali** — multimetr (zakres 10 A / mA) **szeregowo w przewodzie +12 V z zasilacza**,
**USB od laptopa odłączony** (inaczej ESP32 bierze część prądu z USB i wynik jest zaniżony):

| Stan | Co działa | I [mA] |
|---|---|---|
| Czuwanie | ESP32 + Wi-Fi, LCD, linie | |
| Alarm II stopnia | + DSO gra (głośno), wentylator, przekaźnik | |
| (opcjonalnie) szczyt | moment startu wentylatora / głośny fragment | |

Z tych dwóch liczb robimy bilans energetyczny (72 h czuwania + 30 min alarmu) i dobór akumulatora.

**3. Kalibracja po podłączeniu do ESP32:** porównaj `U = … V` z monitora z multimetrem na czujce. Jeśli różnią się,
`KALIBRACJA_LINII` = U_multimetr / U_centrala (np. 11,9 / 11,6 = 1,026).

### Test (lista kontrolna)
- [ ] Monitor przy starcie: `kasowanie czujek - linia bez zasilania przez 3000 ms`, słychać klik przekaźnika
- [ ] Menu: WE2 → PIN P35, LINIA L2 → zapis KONF; monitor: `WE2 (GPIO 35, ANALOG DOR-40) = linia L2`
- [ ] Czuwanie: `U ≈ 11–12 V -> CZUWANIE`
- [ ] Aerozol → `ALARM z linii L2 (WE2, DOR-40, U = … V)` → T1 → … → B → klik przekaźnika → po ok. 8 s CZUWANIE
- [ ] ADR-20N na L1 działa jak dotąd
- [ ] Zwarcie linii (na chwilę zworka na czujce) → USTERKI: 1, `ZWARCIE L2`, bez alarmu

---

## 📝 Etap 3.0 — wprowadzenie: konfigurator i zdalne wgrywanie konfiguracji

> Dokument startowy na następną sesję. Prace jeszcze nie ruszyły. Zebrane wcześniejsze ustalenia (sekcje M, M2, M3 i
> „Etap 5” w planie) oraz propozycja, od czego zacząć. Punkty „do decyzji” rozstrzygamy na początku sesji 3.0.

### Cel
Konfigurację centrali (wejścia, linie, strefy, czasy T1/T2) można przygotować **w panelu WWW**, a nie tylko
klawiaturą 4×4, i wgrać ją do centrali na dwa sposoby:
1. **lokalnie** — plik przez kabel USB-C (bez internetu, np. przy uruchomieniu obiektu);
2. **zdalnie** — przez MQTT, ale zmiana zaczyna działać dopiero po wpisaniu **kodu autoryzacji na klawiaturze centrali**.

W obu drogach **ostatnie słowo ma centrala**: sama sprawdza poprawność i wymaga zatwierdzenia na miejscu.

### Co już mamy (punkt wyjścia)
- Model **8 wejść** w `LiniaConfig.h/.cpp`, zapis w NVS (przestrzeń `sap_linie`), wersja **KONF vN** rośnie przy zapisie.
- Pola wejścia: `aktywne`, `pin` (z listy P4, P13, P14, P18, P25, P26, P27, P32, P33 — unikalny), `linia` 1–8 (unikalna),
  `strefaNr` 1–99, nazwa strefy (lista: BIURO, PIWNICA, PARTER, I PIETRO, II PIETRO, „STREFA nn”, a **`nazwaIdx = 6` —
  własna nazwa, max 9 znaków — przygotowana właśnie z myślą o panelu**), `czujki` 1–32, `jednostopniowy`; do tego T1, T2.
- Mechanizm z M3: **kopia robocza → walidacja → pytanie → zapis jako nowa wersja** + wpis `KONFIG. vN | …` w pamięci
  zdarzeń; alarm w trakcie odrzuca kopię roboczą. Nowe źródła (plik, MQTT) mają wejść **w ten sam mechanizm**, nie obok.
- Role w panelu (operator / serwis / admin), audyt w D1, worker jako jedyny nadawca do `sap/in/*` (konto `sap-relay`).
- Blokady linii i personel **nie są** częścią konfiguracji (stan eksploatacyjny) — tak zostaje.

### Ustalenia z wcześniejszych rozmów
- Konfigurator WWW dla **serwisu i admina**; konfiguracja ma **nazwę i wersję**, zapis jako plik **JSON**.
- Wgranie lokalne: **Web Serial** (Chrome/Edge, z poziomu panelu) albo wklejenie w Monitor portu. Na LCD
  `NOWA KONF. Z USB?`, zatwierdzenie na klawiaturze (**P3**). Do tego **odczyt bieżącej konfiguracji do pliku** (kopia zapasowa).
- Zdalnie: zmiana zapisana w D1 jako **oczekująca**, autor dostaje **6-cyfrowy kod ważny ok. 30 min**; centrala dostaje
  zmianę przez `sap/in/config`, ale stosuje ją dopiero po wpisaniu kodu w menu **`ZDALNA ZMIANA` (P3)**, tylko w CZUWANIU.
  Audyt: kto przygotował, kiedy, z jakiego IP, kto zatwierdził na centrali; nowa wersja w INFO.
- **Zdalnie nie zmieniamy sprzętu:** przypisania wejść do pinów i typu linii — tylko lokalnie (P3, klawiatura lub USB).
  Zdalnie: nazwy stref, numery stref, liczba czujek, tryb 1/2-stopniowy, T1/T2, (włączenie/wyłączenie wejścia — do decyzji).
- EMQX: `sap-esp32` subskrybuje `sap/in/config`, `sap-relay` może tam publikować.

### Proponowany podział na wersje
| Wersja | Zakres | Gdzie |
|---|---|---|
| **3.0** | Format pliku konfiguracji (JSON + suma kontrolna), **odczyt** konfiguracji z centrali do panelu (stan retained `sap/out/config`), strona **`/konfig`** w panelu: podgląd i edytor z walidacją jak w centrali, zapis/odczyt pliku. Bez wgrywania. | panel + centrala (tylko publikacja stanu) |
| **3.1** | Wgranie przez **USB-C** (Web Serial / Monitor portu): centrala parsuje, waliduje, pokazuje różnice na LCD, P3 zatwierdza → zapis jak w M3. Kopia zapasowa do pliku. | centrala + panel |
| **3.2** | **Zdalna zmiana z kodem**: D1 `konfig_oczekujace`, kod 6 cyfr (w D1 tylko skrót), `sap/in/config`, menu `ZDALNA ZMIANA`, odpowiedź w `sap/out/config`, audyt i historia wersji. | centrala + panel + EMQX |
| 3.3 (opcja) | Historia konfiguracji w D1 (kto/kiedy/co zmienił, porównanie wersji), przywrócenie poprzedniej, eksport do pracy inżynierskiej. | panel |

Kolejność ma sens, bo każda wersja da się przetestować osobno, a format pliku z 3.0 jest wspólny dla USB i MQTT.

### Szkic formatu (do dopracowania w 3.0)
```json
{
  "format": "SAP-KONF", "wer_formatu": 1,
  "nazwa": "Obiekt testowy", "konf": 6, "autor": "igor", "utworzono": "2026-12-01T10:00:00Z",
  "t1": 45, "t2": 60,
  "wejscia": [
    {"we": 1, "aktywne": 1, "pin": 4,  "linia": 1, "strefa": 1, "nazwa": "BIURO",  "czujki": 1, "jednostopniowy": 0},
    {"we": 2, "aktywne": 0, "pin": 25, "linia": 2, "strefa": 2, "nazwa": "",       "czujki": 1, "jednostopniowy": 0}
  ],
  "crc": "…"
}
```
- `konf` = wersja, na której plik bazuje — centrala ostrzeże, gdy w międzyczasie ktoś zmienił konfigurację na klawiaturze.
- Rozmiar: 8 wejść ≈ 1 KB. Przez MQTT prawdopodobnie zwięzła forma tekstowa (jak polecenia DSO) zamiast pełnego
  JSON — ESP32 ma ograniczone bufory (obecnie 256 B na wiadomość). **Do decyzji w 3.0.**

### Bezpieczeństwo (do opisu w pracy)
- Dwa niezależne zabezpieczenia zdalnej zmiany: **rola w panelu** (sprawdza worker) + **kod wpisany fizycznie na
  centrali** (potwierdza obecność osoby przy urządzeniu). Kod jednorazowy, z terminem ważności, związany z jedną zmianą.
- Walidacja w centrali zawsze, niezależnie od panelu (zakresy, unikalność linii i pinów, długość nazwy, znaki dozwolone na LCD).
- Zmiana tylko w CZUWANIU; alarm przerywa i odrzuca; wszystko w pamięci zdarzeń i audycie WWW.

### Do decyzji na starcie sesji 3.0
- [ ] Czy zdalnie wolno **włączać/wyłączać wejście** (to już prawie zmiana sprzętowa)?
- [ ] Własne nazwy stref: tylko wielkie litery A–Z, cyfry, spacja, kropka, myślnik (to, co pokaże LCD)?
- [ ] USB: Web Serial w panelu czy wystarczy Monitor portu z Arduino IDE (prostsze, działa wszędzie)?
- [ ] Czy panel ma trzymać **historię wersji** w D1 od razu w 3.0, czy dopiero w 3.3?
- [ ] Czas ważności kodu (30 min?) i co, gdy przyjdzie druga zmiana przed zatwierdzeniem pierwszej (nowa zastępuje starą?).
- [ ] Format przesyłu przez MQTT: pełny JSON (większy bufor) czy zwięzły tekst.

**Na start następnej sesji wystarczy napisać:** „Zaczynamy 3.0” — i odpowiedzieć na powyższe decyzje.

---

## ✅ Wersja 2.8 (27.11) — trzy głośności, edycja i eksport katalogu (centrala + panel)

> **Wgraj razem centralę 2.8 i folder `panel/`** — zmienił się format poleceń `VOL` i `STOP` oraz stan DSO
> (`vm`/`vk`/`va` zamiast `vol`). Stary panel z nową centralą (i odwrotnie) nie ustawi poprawnie głośności.

- **Głośność w trzech poziomach** (każdy 0–30, zapis w pamięci centrali; stara głośność staje się startową dla wszystkich trzech):

  | Poziom | Kto zmienia | Gdzie | Kiedy |
  |---|---|---|---|
  | Muzyka | operator, serwis, admin | suwak 🎵 na górnym pasku, obok „Zalogowany” | zawsze poza alarmem; bez wpisu w pamięci zdarzeń |
  | Komunikaty (własne, serwisowe, testy) | serwis, admin | Ustawienia DSO | tylko w czuwaniu; wpis „DSO GL.KOM n” |
  | Alarm (alarm, ewakuacja, odwołanie) | tylko admin, **bez dolnej granicy** | Ustawienia DSO | tylko w czuwaniu; wpis „DSO GL.AL n” |

  Centrala sama przełącza głośność przy zmianie programu (komunikat przerywa muzykę → głośność komunikatów; po nim muzyka wraca ze swoją).
- **STOP dla admina** działa na każdy komunikat — także alarm, ewakuację i odwołanie (z potwierdzeniem; wpis „DSO STOP SYS”).
  Operator i serwis jak dotąd zatrzymują tylko komunikaty z panelu.
- **Katalog:** wiersze tylko do odczytu, przy każdym **„✎ Edytuj”** (okno edycji z Zapisz / Usuń / Anuluj) i 🗑 (od 0021).
  „＋ Dodaj nagranie” podpowiada pierwszy wolny numer. W oknie można **zmienić numer** nagrania (0021+) — playlisty
  same się przenumerują. Serwis w nagraniach 0001–0020 zmienia tylko nazwę i powtórzenia.
- **Kategorie:** „Ewakuacja” nazywa się teraz **„Alarm ewakuacja”** (w pliku oba zapisy są równoważne); nowa kategoria **„Inne”**.
- **Import CSV** — nowe zasady:
  - Muzyka: język i głos są pomijane (wiersz przyjęty).
  - Nieznana lub pusta kategoria → **„Inne”** (z dopiskiem w podglądzie).
  - Język: dowolny kod (np. `IT`); pełne nazwy skracane do 3 liter (`polski` → PL, `angielski` → EN, `włoski` → WLO, `Deutsch` → DEU).
  - Głos: M/K, cokolwiek innego → puste, bez błędu.
  - Wiersze 0001–0020 są **pomijane** (szare), a nie blokują importu — dzięki temu eksport da się wczytać z powrotem.
  - Nowe poprawne pozycje podświetlone na **zielono**.
- **Eksport katalogu** — „⤓ Eksport katalogu (CSV)” obok szablonu i importu: kopia zapasowa `katalog_DSO_RRRR-MM-DD.csv`
  w tym samym układzie co szablon (otwiera się w Excelu).
- **Muzyka po komunikacie** dalej gra od początku utworu — wznawianie od miejsca przerwania odłożone (szkic `test_advert` zostaje w narzędziach).
- **Wgranie:** firmware (wszystkie pliki z `firmware/`, własny `Secrets.h` bez zmian) + folder `panel/`. Worker sam doda kategorię „Inne”.

**Sprawdź po wgraniu:** wersja 2.8 w stopce panelu i na LCD; suwak muzyki na górze rusza głośność utworu; komunikat
gra głośnością z Ustawień; admin ustawia alarm np. na 2 i zatrzymuje ALARM TEST przyciskiem STOP; eksport → import tego
samego pliku z „aktualizuj istniejące” bez błędów.

---

## ✅ Wersja 2.7 (27.11) — autor utworu, import z pliku CSV (tylko panel)

- **Autor:** w katalogu kolumna „Język · głos / autor” — dla muzyki pole **autor / wykonawca** (język i głos nie dotyczą
  piosenek), dla komunikatów jak dotąd język i głos. W nazwie sam tytuł. Listy utworów w kreatorze pokazują tytuł
  i autora w całości (zawijanie zamiast ucinania); sortowanie utworów: wg tytułu / autora / numeru.
- **Import katalogu z pliku** (serwis, admin): „⬇ Szablon pliku” → wypełnij w Excelu → **Zapisz jako „CSV UTF-8”** →
  „⬆ Wczytaj z pliku CSV”. Kolumny: `nr;nazwa;autor;kategoria;jezyk;glos;powtorzenia;ostrzezenie;aktywny`
  (kategoria: Muzyka / Własne / Serwisowe / Systemowe / Ewakuacja; powtórzenia 1–5 albo „pętla”; tak/nie).
  - Przed zapisem **podgląd z kontrolą błędów**: numery **0001–0020 zarezerwowane** dla centrali, **numer powtórzony
    w pliku**, numer już w katalogu (dozwolony tylko po zaznaczeniu „aktualizuj istniejące”), zła kategoria / nazwa /
    powtórzenia. Przy jakimkolwiek błędzie przycisk „Importuj” jest zablokowany — **wszystko albo nic**; worker
    sprawdza to samo jeszcze raz. Do 300 pozycji na plik.
  - Separator `;` lub `,` rozpoznawany sam; polskie znaki: UTF-8 (także stary Excel — Windows-1250).
- **Muzyka z kafelka** (sekcja Komunikaty) gra **od razu, jednokrotnie** — bez okna potwierdzenia.
- **Górny „Odtwarzacz”** pokazuje pauzę muzyki („⏸ … muzyka — pauza”), a nie „gra”.
- **Baner alarmu** to przycisk: „Przejdź do alarmu →” — cały baner prowadzi do panelu centrali.
- Usunięta notka o przeciąganiu w trybie „Kolejność własna”.
- **Wgranie:** folder `panel/` (`dso.html`, `_worker.js`, `index.html`). Centrala bez zmian (2.6).
  Worker sam doda kolumnę `autor` w katalogu.

**Muzyka po komunikacie od miejsca przerwania — test modułu** (`narzedzia/test_advert/test_advert.ino`):
jednorazowy szkic (nie centrala!). Na kartę: `/MP3/0801.mp3` (piosenka) i `/ADVERT/0001.mp3` (kopia krótkiego
komunikatu). Wgraj, słuchaj i skopiuj cały monitor portu (115200). Sprawdzamy: czy piosenka gra dalej od miejsca
przerwania i czy koniec komunikatu widać na BUSY albo w wiadomościach modułu. Potem wgraj z powrotem centralę.

**Głośność:** zrobione w 2.8.

---

## ✅ Wersja 2.6 (27.11) — odtwarzacz muzyki i kreator playlist

**Priorytety — powrót do prostej logiki z 2.3:** muzyka (tło) < komunikat z panelu < TEST DSO < ewakuacja z panelu <
odwołanie < alarm. Każdy komunikat przerywa muzykę. Kolumna „Priorytet” i oznaczenie WAŻNY usunięte (kolumna w bazie
zostaje, nieużywana).

**Odtwarzacz muzyki** (jak w aplikacjach muzycznych): 🔀 losowo · ⏮ poprzedni · ▶/⏸ odtwórz–pauza · ⏭ następny ·
🔁 powtarzanie · ■ stop. Losowo i powtarzanie to przełączniki — włączony ma kolor i kropkę pod ikoną (jak w Spotify):

| 🔀 | 🔁 | Odtwarzanie |
|---|---|---|
| – | ✓ | po kolei, w pętli (domyślnie) |
| – | – | po kolei, raz |
| ✓ | ✓ | losowo, w pętli (każda runda w nowej kolejności, bez powtórzenia utworu pod rząd) |
| ✓ | – | losowo, raz (każdy utwór dokładnie raz) |

- Przełączniki działają także w trakcie odtwarzania (włączenie losowego: bieżący utwór gra dalej, reszta tasowana;
  wyłączenie: powrót do kolejności playlisty). Ustawienie zapamiętuje przeglądarka.
- ⏸ **pauza i wznowienie od tego samego miejsca** (polecenie pauzy modułu DFPlayer).
- ⏮ jak w odtwarzaczach: w pierwszych 3 s utworu — poprzedni, później — bieżący od początku.
- Pauza + komunikat: po komunikacie muzyka zostaje w pauzie; ▶ wznawia utwór od początku (moduł grał w międzyczasie komunikat).

**Kreator playlist** (każda rola, także operator) — trzy kolumny:
- **lewa:** lista playlist (klik = otwórz, ▶ = odtwórz), „＋ Nowa”;
- **środek:** otwarta playlista — nazwa, kolejność odtwarzania: **własna / wg nazwy / wg numeru / wg daty dodania**,
  utwory **przeciągane myszą** (zmiana kolejności w trybie „własna”), ✕ usuwa, „Usuń playlistę”;
- **prawa:** utwory z kategorii Muzyka (sortowanie wg nazwy / numeru) — **przeciągnij na playlistę** albo ＋ (na koniec).
- **Ten sam utwór nie trafi na playlistę dwa razy** (w panelu wyszarzony z ✓, worker odrzuca duplikat).
- Zmiany zapisują się od razu („zapisano ✓”). Data dodania utworu do playlisty jest zapamiętywana.
- Na telefonie (brak przeciągania palcem w przeglądarce): ＋ dodaje, strzałki ↑↓ zmieniają kolejność.

**Komunikat w środku piosenki — czy da się wrócić do tego samego miejsca?** Tak, technicznie: DFPlayer ma funkcję
„advertisement” — nagranie z folderu `/ADVERT/` wstrzymuje bieżący utwór, a po jego końcu moduł **sam wznawia piosenkę
od miejsca przerwania**. Warunki: działa tylko, gdy coś gra; komunikaty muszą być skopiowane do `/ADVERT/` (te same
numery); część klonów tej funkcji nie obsługuje; w trakcie „reklamy” przewód BUSY nie pokazuje jej końca, więc
powtórzenia i pary PL+EN trzeba liczyć czasem. **Do sprawdzenia na Twoim module** (krótki test) — jeśli zadziała,
dodamy to jako tryb dla komunikatów przerywających muzykę. Do tego czasu muzyka wraca od początku utworu.

**MQTT:** `LISTA;id;tryb(0-3);pliki;login`, `PAUSE / RESUME / PREV / NEXT;id;login`, `MODE;id;tryb;login`;
stan `sap/out/dso` ma też `lt` (tryb) i `pz` (pauza). Klasa w PLAY: 0 muzyka, 1 komunikat, 3 ewakuacja.

**Wgranie (razem):** firmware `DsoManager.h/.cpp`, `DsoPanel.h/.cpp`, `Config.h` (2.6); panel: folder `panel/`.
Worker sam doda do tabeli playlist kolumny daty dodania i sortowania.

**Test:**
- [ ] Operator: „＋ Nowa” → nazwa → przeciągnij 3 utwory → kolejność przeciąganiem → odśwież stronę: kolejność zachowana
- [ ] Ten sam utwór drugi raz — nie da się upuścić
- [ ] Sortowanie wg nazwy → ▶ gra w kolejności alfabetycznej
- [ ] ⏸ w połowie utworu → ▶ gra dalej od tego miejsca; ⏭ / ⏮
- [ ] 🔀 + 🔁 → losowo w pętli; wyłącz 🔁 → po ostatnim cisza
- [ ] Dzwonek w trakcie muzyki → po dzwonku muzyka wraca (bieżący utwór od początku)

---

## ↩ Wersja 2.5 (27.11) — pasma priorytetów (wycofane w 2.6), role DSO, playlisty

**Pasma priorytetów** (od najniższego; komunikat o niższym priorytecie nie przerywa wyższego):

| Poziom | Co | Kto nadaje |
|-------|----|-----------|
| 0 Tło | muzyka, playlisty | admin w katalogu (domyślnie kategoria Muzyka) |
| 1 Komunikat | dzwonek, katering, prace serwisowe… | admin w katalogu (domyślnie pozostałe) |
| 2 **Komunikat ważny** | np. zamknięcie obiektu | admin w katalogu |
| 3 TEST DSO | menu centrali | **zarezerwowany** |
| 4 Ewakuacja z panelu | kategoria Ewakuacja | **zarezerwowany** |
| 5 Odwołanie | centrala | **zarezerwowany** |
| 6 Alarm II stopnia | centrala | **zarezerwowany** |

- Kolumna **Priorytet** w katalogu: tło / komunikat / komunikat ważny — zmienia tylko admin (serwis widzi).
  Kafelki komunikatów ważnych mają oznaczenie **WAŻNY**.
- Po komunikacie (zwykłym lub ważnym) muzyka/playlista wraca; alarm I stopnia przerywa tło, komunikat i komunikat ważny
  (ewakuacji z panelu nie).
- Przy pierwszym uruchomieniu worker dodaje kolumnę `priorytet` (muzyka = tło, reszta = komunikat).

**Role w panelu DSO:**

| Funkcja | Operator | Serwis | Admin |
|---|:-:|:-:|:-:|
| Podgląd stanu, dziennik DSO | ✓ | ✓ | ✓ |
| Komunikaty Własne, Serwisowe, muzyka (×1–×5, pętla); odtwarzacz muzyki | ✓ | ✓ | ✓ |
| Odwołanie (duży przycisk) | ✓ | ✓ | ✓ |
| Ewakuacja | tylko w pętli | ×1–×5 lub pętla | ×1–×5 lub pętla |
| STOP komunikatów z panelu, następny utwór | ✓ | ✓ | ✓ |
| STOP alarmu, ewakuacji i odwołania centrali (od 2.8) | – | – | ✓ |
| Głośność muzyki — suwak na górnym pasku (od 2.8) | ✓ | ✓ | ✓ |
| Język, głos, głośność komunikatów, odsłuch testowy | – | ✓ | ✓ |
| Głośność alarmu (od 2.8, bez dolnej granicy) | – | – | ✓ |
| Katalog: eksport do CSV (od 2.8), import z CSV (od 2.7) | – | ✓ | ✓ |
| Katalog: dodawanie, edycja, wyłączanie, usuwanie (21+) | – | ✓ | ✓ |
| Playlisty: układanie, edycja, usuwanie (od 2.6) | ✓ | ✓ | ✓ |
| Nagrania 1–20: kategoria, język, głos, ostrzeżenie, włączenie | – | – (tylko nazwa i powtórzenia) | ✓ |
| Konta i role | – | – | ✓ |

**Muzyka i playlisty** (karta „Muzyka i playlisty”):
- Playlista = do **16 utworów** z kategorii Muzyka, kolejność układana strzałkami ↑↓, tryb **po kolei w pętli /
  po kolei raz / losowo w pętli** (losowo bez powtórzenia tego samego utworu pod rząd).
- Odtwarzanie: każda rola (przycisk ▶ Odtwórz). W trakcie: tytuł, „utwór 2 z 5”, **⏭ Następny utwór**, Stop muzyki.
- Playlistę gra **sama centrala** (panel może być zamknięty). Komunikat przerywa playlistę; po nim playlista wraca
  **od bieżącego utworu** i gra dalej. Wyłączone w katalogu utwory są pomijane.
- Pamięć zdarzeń: `DSO PLAYLISTA | MUZ 5 ola`; audyt: `DSO MUZYKA`, `DSO NASTĘPNY`, `DSO PLAYLISTA` (zmiany).
- MQTT: `LISTA;id;tryb;31,32,33;login`, `NEXT;id;login`; stan `sap/out/dso` ma `lp`/`ln` (pozycja/długość).
- Pliki na karcie SD: kolejne numery, np. `/MP3/0031.mp3`, `0032.mp3`… + wpis w katalogu (kategoria Muzyka).

**Polecenie PLAY:** klasa 0 tło, 1 komunikat, 2 komunikat ważny, **3 ewakuacja** (w 2.3 ewakuacja miała 2 —
dlatego centrala i panel muszą być wgrane razem).

**Wgranie (razem):**
- firmware: `DsoManager.h`, `DsoManager.cpp`, `DsoPanel.h`, `DsoPanel.cpp`, `Config.h` (2.5)
  (jeśli nie wgrywałeś 2.3 — te same pliki; wszystko jest w paczce)
- panel: folder `panel/`

**Test:**
- [ ] Admin: Katering → priorytet „komunikat ważny” → kafelek WAŻNY; w trakcie Kateringu Dzwonek → „trwa ważniejszy komunikat”
- [ ] Serwis: nagranie 0005 — kategoria/aktywny zablokowane, nazwa edytowalna; ewakuacja z wyborem ×1
- [ ] Serwis: nowa playlista (2–3 utwory, losowo) → zapis; operator: ▶ Odtwórz → gra po kolei / losowo; ⏭ Następny
- [ ] Playlista + Dzwonek → po dzwonku wraca ten sam utwór i gra dalej
- [ ] Playlista + alarm I stopnia → cisza; w alarmie ▶ Odtwórz zablokowany

---

## ✅ Wersja 2.4 (27.11) — katalog nagrań (tylko panel)

- Katalog znów jako **jedna lista**; **klik w nagłówek kolumny** (Nr, Nazwa, Język, Głos, Kategoria, Powt., Ostrz., Aktywny)
  sortuje rosnąco, ponowny klik — malejąco (▲/▼). Domyślnie wg numeru.
- **Kolorowy pasek kategorii** przy numerze — jak na kafelkach: Ewakuacja czerwony, Systemowe pomarańczowy,
  Serwisowe żółty, **Własne** niebieski, Muzyka fioletowy.
- Kategoria **„Codzienne” nazywa się teraz „Własne”** (w bazie bez zmian — klucz `CODZIENNE`, nic nie trzeba migrować).
- Ostrzeżenie ewakuacji: „Komunikat EWAKUACYJNY. Odtworzenie z panelu nie uruchamia **alarmu pożarowego** w centrali SAP.”
- Usunięte zdanie o parze PL+EN pod ustawieniami.
- **Wgranie:** folder `panel/` (`dso.html`, `_worker.js`, `index.html`). Centrala bez zmian (2.3).

---

## ✅ Wersja 2.3 (27.11) — PL+EN, muzyka, ewakuacja z panelu

**Ustawienia DSO** (serwis, admin) — trzy proste pola i jeden przycisk „Zapisz ustawienia”:
- **Język komunikatów:** PL / EN / **PL+EN**, **Głos komunikatu:** Kobieta / Mężczyzna, **Głośność:** suwak 0–30.
- Domyślnie (bez zmian w panelu) centrala gra **PL, Mężczyzna = pliki 0001–0005**.
- **PL+EN:** po nagraniu polskim gra angielskie; para to **jedno powtórzenie**, np. odwołanie ×3 =
  (0002›0012) (0002›0012) (0002›0012); alarm w pętli = 0001›0011›0001›0011…; TEST DSO ON = (0003›0013)×2.
  Kafelki w panelu (filtr „Wersja centrali”) pokazują wtedy pary z oznaczeniem `PL+EN`.

**Komunikaty**
- Powtórzenia: ×1, ×2, ×3, ×4, ×5, w pętli (non stop).
- **Ewakuacja z panelu:** operator i serwis uruchamiają ją **zawsze w pętli** (do STOP albo do alarmu centrali);
  liczbę powtórzeń (np. ×1, ×5) wybiera **tylko admin**. Ma własny priorytet: nie przerwie jej komunikat ręczny,
  muzyka ani TEST DSO; alarm I stopnia jej nie zatrzymuje (w alarmie II stopnia zastępuje ją alarm centrali).
- Komunikaty z ostrzeżeniem (ewakuacja, odwołanie): zamiast „ptaszka” **jeden duży czerwony przycisk
  „POTWIERDZAM ODTWORZENIE KOMUNIKATU”**. Tekst przy ewakuacji: „Komunikat EWAKUACYJNY. Odtworzenie z panelu
  nie uruchamia alarmu w centrali SAP.” Usunięta notka o dzienniku.
- **„Ostatnie polecenie · godzina · kto”** w polu Odtwarzacz: opis polecenia i odpowiedź centrali, także dla
  polecenia innego operatora i po ponownym wejściu na stronę (opis pobierany z audytu po numerze polecenia).

**Muzyka** (nowa kategoria w katalogu, ♪): podkład np. do lobby, najniższy priorytet.
- Każdy komunikat **przerywa ją natychmiast** (DFPlayer od razu przełącza plik).
- Po **komunikacie ręcznym** muzyka **wraca sama** (od początku utworu); panel pokazuje „muzyka 0031 wróci po komunikacie”.
- Po alarmie, odwołaniu, TEST DSO, ewakuacji i po STOP — **nie wraca**. Alarm I stopnia ją zatrzymuje.
- Pliki muzyki: np. `/MP3/0031.mp3`… na karcie SD + wpis w katalogu z kategorią „Muzyka” (domyślnie w pętli).

**Priorytety (od najniższego):** muzyka 0 < komunikat ręczny 1 < TEST DSO 2 < ewakuacja z panelu 3 <
odwołanie 4 < alarm centrali 5. STOP z panelu zatrzymuje 0, 1 i 3.

**Katalog nagrań** pogrupowany wg kategorii (Ewakuacja, Systemowe, Serwisowe, Codzienne, Muzyka), w grupie wg numeru.

**Pamięć zdarzeń:** `DSO 0001 PETL | EWAK igor`, `DSO 0031 PETL | MUZ ola`, `DSO 0003 x1 | +0013 ola` (para),
`DSO PL+EN/M | serwis`.

**Polecenie MQTT:** `PLAY;id;plik;powt;plik2;klasa;login` (klasa 0 muzyka, 1 komunikat, 2 ewakuacja);
`WER;id;0-2;glos;login` (2 = PL+EN). Stan `sap/out/dso` ma też `plik2` i `muz`.

**Wgranie (centrala i panel razem — nowy format polecenia):**
- firmware: `DsoManager.h`, `DsoManager.cpp`, `DsoPanel.h`, `DsoPanel.cpp`, `Config.h`
- panel: folder `panel/` (`_worker.js`, `dso.html`, `index.html`)

**Test:**
- [ ] Ustawienia: PL+EN / Mężczyzna → Prace serwisowe (para) ×2 → 0005›0015›0005›0015
- [ ] Alarm II stopnia w PL+EN → 0001›0011 na zmianę; kasowanie → odwołanie (0002›0012)×3
- [ ] Muzyka w pętli → Dzwonek ×1 → po dzwonku muzyka wraca; muzyka → STOP → cisza
- [ ] Operator: Alarm – ewakuacja → duży przycisk → gra w pętli; Dzwonek → „trwa ważniejszy komunikat”; STOP → cisza
- [ ] Admin: Alarm – ewakuacja ×1 → gra raz
- [ ] Wejście na /dso po czasie → „Ostatnie polecenie · godzina · kto”

---

## ✅ Wersja 2.2 (27.11) — poprawka odbioru poleceń DSO

**Objaw (test 2.1 na sprzęcie):** w monitorze `RX [MQTT]: odrzucono niepoprawne polecenie DSO` przy każdym
poleceniu, w panelu `brak potwierdzenia z centrali`.
**Przyczyna:** w `DsoPanel.cpp` górny limit numeru polecenia zapisany jako `4000000000L`. Na ESP32 typ `long`
ma **32 bity** — liczba się nie mieści i staje się ujemna (−294 967 296), więc każdy numer był „za duży”.
Na komputerze (`long` 64-bitowy) testy przechodziły, stąd błąd wyszedł dopiero na sprzęcie.
**Poprawka:** liczby w poleceniach liczone na `int32_t` (identycznie na każdej platformie), numer polecenia
do 999 999 999. Dodatkowo:
- polecenie odrzucone jako niepoprawne, ale z czytelnym numerem → centrala odpowiada **`FORMAT`**, panel pokazuje
  „Centrala odrzuciła polecenie jako niepoprawne” zamiast czekać 7 s;
- monitor portu pokazuje treść odrzuconego polecenia: `RX [MQTT]: odrzucono niepoprawne polecenie DSO: PLAY;…`.

**Wgranie:**
- firmware: `DsoPanel.h`, `DsoPanel.cpp`, `SapNetwork.cpp`, `Config.h` (wersja 2.2)
- panel: folder `panel/` (`dso.html`: opis wyniku FORMAT; numer wersji 2.2 w `index.html` i `dso.html`)

**Test:** `/dso` → `Prace serwisowe` ×1 → w panelu „Centrala przyjęła polecenie”, gra raz, w pamięci zdarzeń
`DSO 0005 x1 | igor`. Potem lista kontrolna z sekcji 2.1.

---

## ✅ Wersja 2.1 (27.11) — panel operatora DSO i role

**Co nowego**
- **Strona `/dso`** (ten sam login, przycisk „🔊 Panel DSO” na pasku panelu): stan odtwarzacza na żywo
  (co gra, priorytet, ile powtórzeń zostało, wersja PL/EN M/K, głośność), kafelki komunikatów z katalogu,
  **STOP** komunikatów ręcznych, dziennik działań DSO. Działa też na telefonie. Strona w **jasnym motywie** (panel centrali
  zostaje ciemny).
- **Konta:** panel DSO używa **tych samych kont i tej samej sesji** co panel centrali WWW (jedno logowanie
  na oba). Kody P1–P3 na klawiaturze centrali to osobna rzecz (z `Secrets.h`) i nie mają związku z kontami WWW.
- **Każde nagranie z katalogu** można odtworzyć ręcznie: okno potwierdzenia z wyborem powtórzeń (×1/×2/×3/×5/w pętli).
  Komunikaty oznaczone ⚠ (alarm-ewakuacja, odwołanie) wymagają **dodatkowego** zaznaczenia „Rozumiem…”.
  Ręczne 0001 odtwarza **tylko nagranie** — nie uruchamia alarmu w centrali (bez sygnalizacji, oddymiania).
- **Katalog nagrań w D1** (tabela `dso_katalog`): przy pierwszym uruchomieniu 20 nagrań centrali; serwis/admin
  dopisuje nowe (np. `0021 Dzwonek na przerwę`, `0022 Katering w hollu głównym`), zmienia nazwy, kategorie
  (Ewakuacja / Systemowe / Serwisowe / Codzienne), domyślne powtórzenia, ostrzeżenie, wyłącza. Nagranie
  bez języka/głosu jest widoczne w każdej wersji. Plik na karcie SD: `/MP3/00NN.mp3`. Plików 1–20 nie można usunąć.
- **Ustawienia DSO** (serwis, admin; tylko w czuwaniu — także z otwartym menu centrali): wersja PL/EN, głos M/K,
  **głośność 0–30 (zapis w pamięci centrali, działa od razu)**, odsłuch testowy ×1 dowolnego nagrania (też wyłączonego).
- **Role**: `operator` (obsługa panelu + komunikaty na żądanie + STOP), `serwis` (wszystko poza kontami),
  `admin` (wszystko + konta). Przy pierwszym uruchomieniu worker sam dodaje kolumnę `role`: **igor = admin,
  pozostali = operator**. Zmiana roli działa od razu, bez ponownego logowania.
- **Strona `/konta`** (tylko admin, przycisk „👤 Konta”): zakładanie kont (hasło hashowane po stronie serwera),
  zmiana hasła (wylogowuje inne urządzenia konta), rola, blokada (natychmiastowe wylogowanie). Zawsze zostaje
  co najmniej jeden aktywny admin; nie można zablokować siebie.

**Zasady w centrali (`DsoPanel.cpp`)**
| Sytuacja | Zachowanie | Wpis w pamięci zdarzeń |
|----------|-----------|------------------------|
| komunikat ręczny w czuwaniu | gra (priorytet RĘCZNY) | `DSO 0021 x2` / `DSO 0005 PETL` + login |
| komunikat ręczny w T1 / T2 / II stopniu | odrzucony (wynik `ALARM`) | `DSO ODRZUCONY` + login |
| gra odwołanie lub TEST DSO | ręczny odrzucony (`PRIORYTET`) | `DSO ODRZUCONY` + login |
| nowy ręczny, gdy gra ręczny | zastępuje poprzedni | `DSO 0022 x1` + login |
| alarm (już T1) w trakcie ręcznego | ręczny przerwany | `DSO PRZERWANY` ALARM |
| STOP | tylko ręczny; systemowy → `NIE_RECZNY` | `DSO STOP` + login |
| głośność / wersja | tylko w czuwaniu (`STAN` w alarmie) | `DSO GLOSN. 18` / `DSO WER EN/K` + login |

Panel czeka na wynik polecenia (numer polecenia = numer wpisu w audycie) i pokazuje go słownie; bez odpowiedzi
w 7 s: „brak potwierdzenia z centrali”. W audycie WWW: `DSO KOMUNIKAT`, `DSO ODSŁUCH`, `DSO STOP`,
`DSO USTAWIENIA`, `DSO KATALOG`, `KONTA`.

**MQTT (bez zmian w uprawnieniach EMQX — `sap/#` już obejmuje nowe tematy)**
- `sap/in/dso` (przekaźnik WWW → centrala): `PLAY;id;plik;powt;login`, `STOP;id;login`, `VOL;id;0-30;login`,
  `WER;id;jezyk;glos;login`. Centrala sprawdza format w zadaniu sieciowym, wykonuje w pętli głównej.
- `sap/out/dso` (retained): `{"gra","plik","prio","poz","vol","jez","glos","st","awaria","id","wyn","fw"}` —
  publikowany po każdej zmianie i ponownie po odnowieniu połączenia z brokerem.

**Wgranie — kolejność**
1. **Panel (Pages)**: wgraj cały folder `panel/` jak dotychczas (`_worker.js`, `index.html`, `login.html`
   oraz nowe **`dso.html`** i **`konta.html`**).
2. Otwórz panel i zaloguj się jako `igor` — worker utworzy kolumnę `role` i katalog DSO. Sprawdzenie w konsoli D1:
   `SELECT login, role, active FROM users;` (igor = admin) oraz `SELECT COUNT(*) FROM dso_katalog;` (20).
   Na pasku panelu: odznaka „administrator”, przyciski „Panel DSO” i „Konta”.
3. **Firmware**: nowe pliki **`DsoPanel.h`, `DsoPanel.cpp`**; zmienione `DsoManager.h/.cpp`, `SapNetwork.h/.cpp`,
   `SapMain.ino`, `Config.h` (wersja 2.1, tematy DSO). `Secrets.h` **bez zmian**. Monitor portu: `=== CENTRALA SAP v2.1 ===`.
   Głośność startowa 5 (jak dotąd) — po pierwszej zmianie z panelu zostaje zapisana w pamięci.

**Test na sprzęcie (lista kontrolna)**
- [ ] `/dso`: „Centrala ONLINE · v2.1”, Cisza, PL · głos męski, 5/30
- [ ] `Prace serwisowe` ×2 → gra 2 razy, panel: „Centrala przyjęła”, w pamięci zdarzeń `DSO 0005 x2 | igor`
- [ ] komunikat w pętli → STOP z panelu → cisza, wpis `DSO STOP`
- [ ] TEST DSO z menu centrali → w panelu „TEST DSO (menu centrali)”, STOP nieaktywny, ręczny → „PRIORYTET”
- [ ] w trakcie ręcznego wywołaj alarm I stopnia → komunikat milknie, `DSO PRZERWANY | ALARM`, panel: baner alarmu, kafelki zablokowane
- [ ] głośność 15 → słychać różnicę od razu; po restarcie centrali nadal 15
- [ ] wersja EN/K → kafelki 0016–0020; alarm w centrali gra wersję EN/K
- [ ] konto testowe jako operator: brak ustawień i katalogu; `/konta` przekierowuje na panel

---

## ⏳ Wersja 2.0 (26.11) — punkt odniesienia

Od tej wersji każda kolejna zmiana dostaje numer **2.1, 2.2, …** (centrala: `SAP_WERSJA` w `Config.h`,
panel: `PANEL_WERSJA` w `panel/index.html`) i wpis w tabeli postępu.

**Zakres 2.0** (wszystko od początku projektu do etapu R): broker EMQX z TLS, logowanie i audyt WWW, sieć
i DSO w osobnych zadaniach z watchdogiem, alarmowanie stanowiska, model 8 wejść/linii ze strefami,
konfiguracja w centrali z wersją KONF, blokady linii (też w alarmie), personel obecny/nieobecny, alarm 1/2-stopniowy,
testy stref/DSO/VENT z alarmami testowymi, katalog komunikatów DSO z pętlą, powtórzeniami i priorytetami.

**Zmiany kosmetyczne panelu WWW w 2.0:**
- Wyświetlacz WWW nie zamienia już liter na wielkie — `KONF v5` zamiast `KONF V5` (teksty z centrali i tak są
  wielkimi literami). Tytuł `KONFIGURACJA * v4` skracany do `KONFIG. v4 *` (mieści się w 16 znakach).
- Pytanie `ZAPISAC KONF.?`: pod TAK/NIE wyjaśnienie `NIE = BRAK / ZAPISU I / ODRZUCENIE / WPROWADZONYCH / ZMIAN`.
- Diagnostyka: wiersz **„Wersja centrali / panelu: v2.0 / v2.0”** (przed wgraniem firmware 2.0 widać `v1.x / v2.0`).
- Centrala przy starcie: `=== CENTRALA SAP v2.0 ===` w monitorze portu.

**Wgranie:**
- panel: `panel/index.html` (wystarczy do kosmetyki)
- firmware (numer wersji): `Config.h`, `SapMain.ino`, `SapNetwork.cpp`

---

## ✅ R. Logika komunikatów DSO (26.11)

**Karta SD (`/MP3/`, nagrania speechgen.io):**

| Komunikat | PL / M | PL / K | EN / M | EN / K | Powtórzenia |
|-----------|--------|--------|--------|--------|-------------|
| 1. Alarm (ewakuacja) | 0001 | 0006 | 0011 | 0016 | w pętli do skasowania |
| 2. Odwołanie alarmu | 0002 | 0007 | 0012 | 0017 | 3× |
| 3. Rozpoczęcie testów | 0003 | 0008 | 0013 | 0018 | 2× |
| 4. Zakończenie testów | 0004 | 0009 | 0014 | 0019 | 2× |
| 5. Prace serwisowe | 0005 | 0010 | 0015 | 0020 | 2× |

Numer pliku = (język×2 + głos)×5 + komunikat. Wersja (język/głos) zapisana w centrali, domyślnie **PL / M**;
wybór — w panelu DSO (etap 6).

**Kto uruchamia który komunikat:**

| Komunikat | Kiedy | Ile razy |
|-----------|-------|----------|
| Alarm (0001) | **stan centrali**: alarm II stopnia (także jednostopniowy) | w pętli do skasowania |
| Odwołanie alarmu (0002) | **stan centrali**: skasowanie alarmu, **tylko gdy był alarm II stopnia** | 3× |
| Rozpoczęcie testów (0003) | **menu centrali**: TESTOWANIE → TEST DSO → **ON** | 2× |
| Zakończenie testów (0004) | **menu centrali**: TESTOWANIE → TEST DSO → **OFF** | 2× |
| Prace serwisowe (0005) | **tylko panel operatora DSO** (etap 6) | 2× |

- Skasowanie w weryfikacji (alarm I stopnia) — bez komunikatu.
- TEST STREF i TEST VENT — DSO milczy.
- Alarm w trakcie testu DSO: komunikat o testach jest **zatrzymywany** (nie może grać „nie reagujcie” w alarmie),
  test się kończy **bez** komunikatu „zakończenie testów”; wpis `TEST DSO | PRZERW.ALARM`.

**Priorytety:** ALARM (3) > ODWOŁANIE (2) > TEST DSO z menu centrali (1) > komunikat ręczny z panelu DSO (0).
Komunikat o niższym priorytecie nie przerywa wyższego (jest odrzucany); alarm przerywa wszystko.

**Powtórzenia i pętla** liczone przez centralę na podstawie przewodu **BUSY → GPIO 34** (`DSO_PIN_BUSY 34`
ustawione na stałe): po końcu nagrania (1 s ciszy) — kolejne odtworzenie albo koniec. Monitor:
`DSO: PLAY /MP3/0002.mp3 (x3)`, `DSO: koniec nagrania - ponownie …`, `DSO: komunikat … zakonczony`.

**Wgranie:** `DsoManager.h`, `DsoManager.cpp`, `SystemController.cpp`, `SensorManager.cpp`, `Testy.h`, `Testy.cpp`
(+ z sekcji Q: `LiniaConfig.h`, `LiniaConfig.cpp`, `SapMain.ino`).

**Testy:**
- [ ] Alarm II stopnia → `0001` w kółko; B (kasowanie) → cisza, potem `0002` dokładnie 3 razy
- [ ] Alarm I stopnia → potwierdzenie → kasowanie w weryfikacji → **bez** komunikatu odwołania
- [ ] Alarm jednostopniowy (personel nieobecny) → kasowanie → odwołanie ×3
- [ ] TESTOWANIE: `1.ALARMY TEST.`, `2.TEST STREF`, `3.TEST DSO`, `4.TEST VENT`
- [ ] TEST DSO ON → `0003` dwa razy; test zostaje aktywny (`TESTY: 1`); OFF → `0004` dwa razy
- [ ] TEST DSO ON + alarm → komunikat o testach przerwany, w alarmie II stopnia gra `0001`
- [ ] TEST STREF / TEST VENT → DSO milczy

---

## ✅ Q. Panel WWW a fizyczna klawiatura + pętla DSO przez BUSY (25.11)

**Błąd:** w ekranach list (KONFIGURACJA, BLOKOWANIE, TESTOWANIE) przewijanie **fizyczną klawiaturą** nie wysyłało
telemetrii — panel WWW odświeżał się dopiero po ok. 60 s (lub po kliknięciu w panelu). Dodatkowo zmiana
w ciągu 200 ms od poprzedniej wysyłki mogła przepaść.
**Poprawka:** skrót zawartości ekranu listy w wykrywaniu zmian + „zaległa wysyłka” (zmiana zawsze dotrze).
**Wgranie:** `LiniaConfig.h`, `LiniaConfig.cpp`, `SapMain.ino`.

**Pętla DSO — klon ignoruje polecenie „powtarzaj”.** Rozwiązanie sprzętowe (działa na każdym klonie):
1. Przewód z nóżki **16 (BUSY)** DFPlayera do **GPIO 34** ESP32. BUSY = LOW gdy gra, HIGH gdy cisza
   (poziom 3,3 V — bezpieczny dla ESP32; GPIO 34 jest tylko wejściem, nie koliduje z niczym).
2. W `DsoManager.cpp`: `#define DSO_PIN_BUSY 34`.
3. Centrala po 1 s ciszy w trakcie komunikatu w pętli sama wysyła PLAY ponownie
   (w monitorze: `DSO: koniec nagrania - odtwarzanie od nowa (BUSY)`).

**Weryfikacja panelu WWW** (dzisiejsze ekrany — sprawdzone w symulacji; do sprawdzenia na żywo):
- [ ] Czuwanie: lista `P2 | CZUWANIE`, `PERS. NIEOBECNY`, `USTERKI`, `BLOKOWANIA`, `TESTY` z kursorem; przewijanie
      z klawiatury WWW i fizycznej widoczne od razu
- [ ] KONFIGURACJA → wejście: wszystkie pola (w tym `ALARM: 1-STOPN.`), `*` przy edycji, pytania `ZATWIERDZIC WE…?` / `ZAPISAC KONF.?`
- [ ] TESTOWANIE: `1.ALARMY TEST:1`, `TEST STREF ON`, `TEST DSO ON`; lista ALARMY TESTOWE
- [ ] Alarm testowy: komunikat `ALARM TESTOWY / L:4 | S:01` na wyświetlaczu WWW
- [ ] Alarm → D (P2) → lista `BLOKADA LINII:` na wyświetlaczu WWW
- [ ] Personel nieobecny + czujka → panel od razu czerwona ramka ALARM II STOPNIA (bez okna T1)
- [ ] Pamięć zdarzeń WWW: wpisy `KONFIG. vN`, `PERSONEL`, `ALARM TESTOWY`, `TEST DSO`, `BLOKADA L…`

---

## ✅ P. Alarmy testowe i komunikaty DSO w pętli (25.11)

**Menu 3.TESTOWANIE — nowa kolejność:**
```
 1.ALARMY TEST.        <- "1.ALARMY TEST:2" gdy są alarmy testowe
 2.TEST STREF ON       <- "ON" = jakaś strefa w teście
 3.TEST DSO   ON
 4.TEST VENT
```
**ALARMY TESTOWE:** zadziałanie czujki w strefie w teście:
- komunikat na centrali (3 s): `ALARM TESTOWY` / `L:4 | S:01`,
- wpis w pamięci zdarzeń (z czasem): `ALARM TESTOWY | S:BIURO | L:4` (na LCD miejsce na zmianę z czasem),
- pozycja na liście `1.ALARMY TEST.` → `ALARMY TESTOWE:` / `>L:4 S:01 14:32` (najnowsze pierwsze, do 10,
  od uruchomienia centrali; przewijanie 8/2, C powrót). Pusta lista: `BRAK ALARMOW` / `TESTOWYCH`.
- (Teksty wpisów w pamięci zdarzeń dopracujemy przy finalizacji centrali.)

**DSO w pętli:** komunikat ewakuacyjny (alarm II stopnia) i test DSO grają **w kółko** do skasowania alarmu /
wyłączenia testu (OFF) albo przerwania testu przez alarm. Komunikaty jednorazowe (np. przyszłe „odwołanie alarmu”)
— `playDsoMessage(nr, false)`.
- Mechanizm 1 (bez zmian w kablach): po PLAY centrala wysyła do modułu polecenie „powtarzaj bieżący utwór”
  (DFPlayer, komenda 0x19). Przy STOP pętla jest wyłączana.
- Mechanizm 2 (rezerwowy, gdyby klon ignorował polecenie pętli): przewód z nóżki **BUSY** DFPlayera (LOW = gra)
  do wolnego wejścia ESP32, np. **GPIO 34**, i w `DsoManager.cpp` ustawić `#define DSO_PIN_BUSY 34`.
  Centrala sama wznowi odtwarzanie, gdy moduł przestanie grać.

**Wgranie:** `Testy.h`, `Testy.cpp`, `DsoManager.h`, `DsoManager.cpp`.

**Testy:**
- [ ] TESTOWANIE: kolejność ALARMY TEST., TEST STREF, TEST DSO, TEST VENT
- [ ] Strefa w teście + zadymienie → `ALARM TESTOWY / L:4 | S:01`, wpis w pamięci zdarzeń, pozycja na liście ALARMY TESTOWE
- [ ] TEST DSO ON → nagranie gra w kółko (po końcu zaczyna od nowa); OFF → cisza
- [ ] Alarm II stopnia → komunikat ewakuacyjny w kółko do skasowania (B)
- [ ] Jeśli nagranie NIE zapętla się: podłączyć BUSY → GPIO 34 i ustawić `DSO_PIN_BUSY 34`

---

## ✅ O. Testowanie stref i poprawki ekranu głównego (25.11)

**Komunikaty:**
- Blokada: `BLOKADA L2 / AKTYWNA`, odblokowanie: `BLOKADA L2 / NIEAKTYWNA`.
- Testy: `TEST DSO / AKTYWNY` → powrót do ekranu `TEST DSO:` / `>ON`; wyłączenie: `TEST DSO / NIEAKTYWNY`
  (analogicznie `TEST VENT`, `TEST STREFY S01`).

**Menu 3.TESTOWANIE** (nowy moduł `Testy.h/.cpp`):
```
 1.TEST DSO   ON      <- "ON" = test trwa
 2.TEST VENT
 3.TEST STREFY
```
- DSO / VENT: ekran `TEST DSO:` / `>ON` (lub `>OFF`), kursor ustawiony na aktualnym stanie, # przełącza.
- **Test trwa do ręcznego wyłączenia (OFF).** Wyjście z ekranu klawiszem C **nie zatrzymuje** komunikatu DSO
  ani wentylacji.
- **Alarm przerywa test DSO i wentylacji bez komunikatu na ekranie** (żeby nie robić zamieszania); w pamięci
  zdarzeń zostaje `TEST DSO | PRZERW.ALARM`.
- **TEST STREFY** (testujemy strefy, nie linie — strefa może mieć kilka linii): lista stref istniejących
  w konfiguracji, `>S01 BIURO   NIE`, # włącza/wyłącza test. Czujka na **dowolnej linii strefy w teście** nie
  uruchamia procedury alarmowej: komunikat `TEST STREFY S01 / L2 CZUJKA OK` (3 s), wpis `TEST S01 | L2 ZADZIALALA`;
  po ustaniu sygnału czujka jest od razu gotowa do kolejnej próby. Alarm z innych stref działa normalnie.
  Test strefy **nie jest pamiętany po restarcie** (po restarcie strefa wraca do dozoru — bezpieczny kierunek).
- Aktywne testy liczą się na ekranie głównym (`TESTY: 1`) i są na liście podglądu (`TEST DSO`, `S01 BIURO`).

**Ekran główny:**
- Kursor na starcie (i po 30 s bez klawisza) na `>P1 | CZUWANIE`.
- Druga linia na LCD **płynie**: `PERSONEL OBECNY --- PERSONEL OBECNY ---` / `PERSONEL NIEOBECNY --- …`
  (panel WWW pokazuje `PERSONEL OBECNY` / `PERS. NIEOBECNY`).
- # na PERSONEL (P2) → wybór `>OBECNY` / ` NIEOBECNY` (kursor na aktualnym), # zatwierdza, C rezygnuje;
  powrót do ekranu głównego.
- Bez numeracji, liczby przy prawej krawędzi: `USTERKI:      0`, `BLOKOWANIA:   1`, `TESTY:        0`.

**Wgranie:**
- **nowe:** `Testy.h`, `Testy.cpp`
- zmienione: `EkranGlowny.h`, `EkranGlowny.cpp`, `LiniaConfig.h`, `LiniaConfig.cpp`, `SensorManager.cpp`,
  `SystemController.h`, `SystemController.cpp`

**Testy:**
- [ ] TEST DSO → ON → `TEST DSO / AKTYWNY`, komunikat gra; C (wyjście) → komunikat gra dalej; `TESTY: 1`
- [ ] TEST DSO → OFF → `NIEAKTYWNY`, cisza
- [ ] TEST VENT ON + alarm z czujki → wentylator: tryb alarmowy, brak komunikatu „NIEAKTYWNY”, wpis `PRZERW.ALARM`
- [ ] TEST STREFY S01 → ON; zadymienie czujki w S01 → `L1 CZUJKA OK`, brak alarmu; ponowna próba działa
- [ ] Czujka w innej strefie podczas testu S01 → normalny alarm
- [ ] Ekran główny: `>P1 | CZUWANIE`, płynący napis personelu, liczby z prawej
- [ ] PERSONEL → wybór NIEOBECNY → # → ekran główny, `PERSONEL NIEOBECNY` płynie

---

## ✅ N. Ekran główny, personel, tryb alarmu linii (25.11)

**Ekran główny (CZUWANIE)** — lista przewijana kursorem jak menu (8 w dół, 2 w górę), bez naprzemiennego
migania. Widok startowy (i powrót po 30 s bez klawisza):
```
 P1 | CZUWANIE
>PERSONEL OBECNY
 1.USTERKI: 0
 2.BLOKOWANIA: 1
 3.TESTY: 0
```
- **#** na pozycji wymaga **P2**. Bez P2 centrala prosi o kod, a **po zalogowaniu od razu wykonuje wybraną pozycję**:
  - `PERSONEL OBECNY` ↔ `PERS. NIEOBECNY` — przełączenie, komunikat, wpis `PERSONEL | NIEOBECNY`, stan pamiętany po restarcie;
  - `USTERKI` / `BLOKOWANIA` / `TESTY` — **tylko podgląd** listy (nagłówek `USTERKI (2):`, pozycje 8/2, C powrót).
    Pusta lista: `BRAK USTEREK` / `W SYSTEMIE!` (analogicznie blokowania i testy). Edycja blokad — w MENU.
- `P1 | CZUWANIE` + # → logowanie (podniesienie poziomu). Na P3 # nic nie robi.
- Usterki wykrywane już teraz: `BRAK SIECI WIFI`, `BRAK POL.BROKERA`, `AWARIA DSO` (nadzór linii i zasilania — etap 4).
  Testy: na razie zawsze 0 (test linii — etap 3).
- Panel WWW pokazuje tę samą listę z kursorem.
- Komunikat blokady: `BLOKADA L2 / AKTYWNA` (zamiast „ZAKTYWOWANA”).

**Tryb alarmu linii** (KONFIGURACJA → WEJSCIA/LINIE, nowe pole): `ALARM: 2-STOPN.` (T1 → potwierdzenie → T2) albo
`ALARM: 1-STOPN.` (od razu alarm II stopnia).
**Reguła:** alarm jest jednostopniowy, gdy linia ma `1-STOPN.` **albo** personel jest nieobecny.
Dwustopniowy tylko przy `2-STOPN.` i obecnym personelu.

| Linia | Personel obecny | Personel nieobecny |
|-------|-----------------|--------------------|
| 2-STOPN. | T1 → T2 → II stopień | od razu II stopień |
| 1-STOPN. | od razu II stopień | od razu II stopień |

Zapisana konfiguracja jest przepisywana automatycznie (wszystkie linie 2-stopniowe, jak dotąd).

**Wgranie:**
- **nowe:** `EkranGlowny.h`, `EkranGlowny.cpp`
- zmienione: `LiniaConfig.h`, `LiniaConfig.cpp`, `SystemController.h`, `SystemController.cpp`, `LcdManager.h`,
  `LcdManager.cpp`, `SapNetwork.cpp`, `SapMain.ino`; panel `panel/index.html`

**Testy:**
- [ ] Czuwanie: `P1 | CZUWANIE` / `>PERSONEL OBECNY`, przewijanie 8/2 do `3.TESTY`, brak migania
- [ ] Z P1: # na PERSONEL → kod 2222 (P2) → od razu `PERSONEL / NIEOBECNY`, ekran `>PERS. NIEOBECNY`
- [ ] Personel nieobecny + alarm z czujki → od razu ALARM II STOPNIA (bez T1/T2)
- [ ] Personel obecny + linia `1-STOPN.` → od razu ALARM II STOPNIA; linia `2-STOPN.` → T1 jak dotąd
- [ ] # na BLOKOWANIA (z blokadą) → `BLOKOWANIA (1):` / `>L1 …`; bez blokad → `BRAK BLOKOWAN / W SYSTEMIE!`
- [ ] Odłączenie Wi-Fi → `1.USTERKI: 1`, lista `BRAK SIECI WIFI`
- [ ] Restart → stan personelu zachowany

---

## ✅ M3. KONFIGURACJA jako całość (25.11)

**Zasada:** wszystko, co zmieniasz w KONFIGURACJI (wejścia/linie, T1, T2), trafia do **kopii roboczej**. Centrala
działa dalej na zapisanej konfiguracji. Zapis do pamięci i nowa wersja **KONF vN** — dopiero przy wyjściu
z KONFIGURACJI, po potwierdzeniu.

**Przebieg:**
```
KONFIGURACJA * v4         <- "*" = są niezapisane zmiany
 >1.WEJSCIA/LINIE
  2.CZAS T1: 45s          <- # = edycja (*), 2/8 zmiana co 5 s, # OK, C anuluj
  3.CZAS T2: 60s
```
1. **Edycja wejścia** (pola: AKTYWNE, PIN, LINIA, STREFA NR, NAZWA, CZUJEK). Pozycja „ZAPISZ ZMIANY” usunięta.
   **C** w widoku wejścia: jeśli coś zmieniono → `ZATWIERDZIC WE1?` / `>TAK  NIE`
   (2/8 lub 4/6 wybór, # OK, C powrót do edycji). TAK = sprawdzenie unikalności linii i pinu
   (błąd → powrót do pola), zmiany wejścia w kopii roboczej. NIE = zmiany tego wejścia odrzucone.
2. **C w głównej liście KONFIGURACJI:** bez zmian → zwykłe wyjście. Ze zmianami → `ZAPISAC KONF.?` / `>TAK  NIE`.
   TAK = zapis wejść i czasów, `KONF v5`, wpis w pamięci zdarzeń np. `KONFIG. v5 | W1W2 T1` (co się zmieniło).
   NIE = wszystkie zmiany odrzucone („ZMIANY ODRZUCONE”). C = powrót do listy (zmiany zostają w kopii).
3. Alarm w trakcie konfiguracji → kopia robocza odrzucona (nic nie zapisane).
4. **Strzałki w edycji wartości:** **8 (w dół) = następna** (P4 → P13 → P14…, L1 → L2…, 30 s → 35 s),
   **2 (w górę) = poprzednia**. Dotyczy wszystkich pól, także T1/T2.
5. Komunikaty o konflikcie (`PIN P4 ZAJETY`, `LINIA L1 ZAJETA`) wyświetlane dłużej: 3,5 s.
6. Ekran blokad na LCD (w menu i w alarmie po D): 1. wiersz `BLOKADA LINII:`, 2. wiersz wskazana linia
   (`>L4 STREFA 1 NIE`), 8/2 przewijanie, # zmiana.
7. Blokady linii nie są częścią konfiguracji — zapis konfiguracji ich nie zmienia (wyłączenie wejścia zdejmuje blokadę).

**Wgranie (M2 + M3 razem):** `LiniaConfig.h`, `LiniaConfig.cpp`, `SensorManager.cpp`, `SystemController.h`,
`SystemController.cpp`, `LcdManager.cpp`, `SapNetwork.cpp`, `SapMain.ino`; panel `panel/index.html`.

**Testy:**
- [ ] Edycja PIN i LINIA: strzałka w dół daje następną wartość (P4 → P13, L1 → L2)
- [ ] Zmiana wejścia → C → `ZATWIERDZIC WE1?` → TAK → na liście nowe wartości, w tytule `*`
- [ ] Zmiana T1 → C (w liście KONFIGURACJI) → `ZAPISAC KONF.?` → TAK → `ZAPISANO KONF v…`, nowy T1 działa w alarmie
- [ ] To samo z NIE → „ZMIANY ODRZUCONE”, konfiguracja i wersja bez zmian
- [ ] Wyjście bez zmian → bez pytań
- [ ] Pamięć zdarzeń: `KONFIG. vN` z listą zmian
- [ ] Konflikt pinu/linii: komunikat widoczny ok. 3,5 s
- [ ] Alarm → D → LCD `BLOKADA LINII:` / `>L1 …`

---

## ✅ M2. Poprawki konfiguracji wejść/linii (25.11, po pierwszym teście)

**Błędy znalezione w teście i naprawione:**
- **C w menu wejść wychodził od razu do MENU**, a menu wejść zostawało „otwarte w tle” (stary ekran, pole w trybie
  edycji `*`). Skutek: po ponownym wejściu w KONFIGURACJĘ strzałka 8 przeskakiwała do edycji linii, a pole czujek
  dalej było edytowane. Teraz C cofa **krok po kroku** (edycja pola → edycja wejścia → lista wejść → KONFIGURACJA),
  a każde wejście w KONFIGURACJĘ zaczyna od czystego stanu (niezapisane zmiany porzucone).
- **Klawisz D z poziomem P2 w trakcie alarmu wchodził do MENU i wyprowadzał centralę z alarmu.** Teraz w alarmie
  D otwiera **wyłącznie listę blokad** (patrz niżej); centrala zostaje w alarmie.

**Zmiany:**
- **KONFIGURACJA:** `1.WEJSCIA/LINIE`, `2.CZAS T1`, `3.CZAS T2`.
- **Pin wejścia edytowalny w menu** (bez zmian w kodzie): pole `PIN: P25`, wybór z listy dozwolonych pinów
  **P4, P13, P14, P18, P25, P26, P27, P32, P33** (wewnętrzne podciąganie, nie są pinami startowymi, nie są zajęte
  przez DFPlayer, I2C, TM1637, wentylator ani LED). Pin musi być unikalny („PIN P4 ZAJETY / UZYWA GO WE1”).
  Wpis w pamięci zdarzeń zawiera pin: `KONFIG.WE2 | L:2 P25 S:24`.
- Oznaczenia pinów `P4`, `P25`… (zamiast `G4`).
- Wyłączenie wejścia **zdejmuje jego blokadę** (żeby po ponownym włączeniu nie wróciła „ukryta” blokada).
- BLOKOWANIE bez aktywnych linii: komunikat `BRAK AKT. LINII`.
- **Blokowanie linii w alarmie (P2):** w alarmie I st., weryfikacji i alarmie II st. klawisz **D** (od P2) otwiera
  listę linii; # blokuje/odblokowuje, C wraca do ekranu alarmu. Służy do odcięcia **fałszywie alarmującej linii**:
  bez tego po skasowaniu (B) czujka, która dalej daje sygnał, natychmiast wywołałaby kolejny alarm.
  Procedura: D → zablokuj linię → C → B (kasowanie). Wpis `BLOKADA L1 | ON`; linia widoczna jako zablokowana.
  Zmiana stanu alarmu (np. T1 → II stopień) zamyka listę i pokazuje ekran alarmu.
- Zapisana konfiguracja z pierwszej wersji 2a jest **przepisywana automatycznie** (piny domyślne, reszta bez zmian).

**Wgranie:** `LiniaConfig.h`, `LiniaConfig.cpp`, `SensorManager.cpp`, `SystemController.h`, `SystemController.cpp`,
`LcdManager.cpp`, `SapNetwork.cpp`, `SapMain.ino`; panel `panel/index.html`.

**Testy:**
- [ ] KONFIGURACJA: kolejność `WEJSCIA/LINIE`, `CZAS T1`, `CZAS T2`; edycja T1 i T2 zapisuje właściwy czas
- [ ] W edycji pola (`*`) C → wycofanie zmiany pola; kolejne C → lista wejść → KONFIGURACJA; ponowne wejście = czysta lista
- [ ] Wyjście z menu w trakcie edycji i ponowne wejście → brak `*`, brak przeskakiwania
- [ ] WE2: PIN P4 (zajęty) → „PIN P4 ZAJETY”; P25 → zapis OK; lista pokazuje `2:P25 L2 S..`
- [ ] Alarm → D (P2) → lista blokad → zablokuj linię → C → B → centrala w CZUWANIU, linia nie alarmuje ponownie
- [ ] Alarm → D (P1) → logowanie; w trakcie listy blokad upływa T1 → ekran alarmu II stopnia

---

## ✅ M. Etap 2a: wejścia i linie dozorowe (25.11)

**Co nowego:**
- Nowy moduł `LiniaConfig.h/.cpp`: model **8 wejść** (kanały transoptora WE1–WE8) zapisany w pamięci centrali
  (NVS, przestrzeń `sap_linie`) z numerem wersji **KONF vN** (rośnie przy każdym zapisie).
- Domyślne przypisanie wejść do pinów (od M2 pin można zmienić w menu):

| Wejście | WE1 | WE2 | WE3 | WE4 | WE5 | WE6 | WE7 | WE8 |
|---------|-----|-----|-----|-----|-----|-----|-----|-----|
| GPIO | 4 | 25 | 26 | 27 | 32 | 33 | 13 | 14 |

- **Pierwsze uruchomienie:** konfiguracja domyślna = dotychczasowa (WE1/GPIO 4 aktywne, L1, `STREFA 1`,
  1 czujka). Pozostałe wejścia wyłączone.
- Odczyt wszystkich aktywnych, niezablokowanych linii; filtr zakłóceń **100 ms**; pamięć alarmu każdej linii
  do skasowania. Alarm z dowolnej linii → ta sama procedura dwustopniowa, z miejscem tej linii.

**Menu KONFIGURACJA → 3.WEJSCIA/LINIE** (poziom P3):
1. Lista wejść: `1:G4  L1 S01`, `2:G25 WYL.` … (8/2 przewijanie, # wybór, C powrót).
2. Edycja wejścia (8/2 wybór pola, # edycja, w edycji 2 = w górę / 8 = w dół, # OK, C anuluj zmianę pola):
   - `AKTYWNE: TAK/NIE`
   - `LINIA: L1` … `L8` — **numer musi być unikalny** (przy zapisie: „LINIA L1 ZAJETA / UZYWA JEJ WE1”)
   - `STREFA NR: 01` … `99`
   - `NAZWA:` `BIURO`, `PIWNICA`, `PARTER`, `I PIETRO`, `II PIETRO` albo `STREFA nn` (od numeru strefy)
   - `CZUJEK: 01` … `32`
   - (zapis — zmieniony w M3: pytania przy wyjściu, wersja KONF obejmuje całą konfigurację)

**Menu 2.BLOKOWANIE:** lista aktywnych linii (`L1 STREFA 1 NIE`, `L2 II PIETR TAK`), # przełącza blokadę
wskazanej linii; wpis `BLOKADA L2 | ON/OFF`. Blokady zapamiętywane po restarcie.

**Panel WWW:** menu wejść i blokad pokazuje całą listę naraz (tytuł, pozycje, kursor, podpowiedź klawiszy).
Okno alarmu i wyświetlacz pokazują strefę, linię i czujkę z modelu (np. `ADR-20N x3`).

**Podłączenie drugiej ADR-20N:** wolny kanał transoptora → **GPIO 25** (WE2), drugi biegun do GND
(tak jak WE1 na GPIO 4). Potem w menu aktywować WE2 i nadać linię L2. Czujki **nie łączyć** przez I/O
(połączone alarmowałyby razem jako jedna linia).

**Wgranie:**
- **nowe:** `LiniaConfig.h`, `LiniaConfig.cpp`
- zmienione: `SensorManager.h`, `SensorManager.cpp`, `SystemController.h`, `SystemController.cpp`,
  `LcdManager.cpp`, `SapNetwork.h`, `SapNetwork.cpp`, `SapMain.ino`
- panel: `panel/index.html`

**Testy:**
- [ ] Start: w monitorze `Linie: utworzono konfiguracje domyslna…`, potem `Linie: KONF v1, aktywnych linii: 1`
- [ ] Alarm z ADR-20N na WE1 działa jak dotąd (`S:STREFA 1 | L:1`)
- [ ] KONFIGURACJA → 3.WEJSCIA/LINIE bez P3 → „BRAK UPRAWNIEN”; z P3 lista 8 wejść
- [ ] WE1: zmiana nazwy strefy np. na `BIURO` → ZAPISZ → alarm pokazuje `S:BIURO | L:1`, w INFO/menu `KONF v2`
- [ ] WE2: aktywacja z linią L1 → „LINIA L1 ZAJETA”; z L2 → zapis OK
- [ ] Druga ADR-20N na GPIO 25 → alarm z `L:2`
- [ ] BLOKOWANIE: blokada tylko L2 → L2 nie alarmuje, L1 alarmuje; ekran czuwania `BLOKADA LINII`
- [ ] Restart → konfiguracja i blokady zachowane
- [ ] W trakcie edycji wejścia alarm → edycja przerwana, nic nie zapisane

---

## ✅ L. Kosmetyka LCD i pamięci zdarzeń (20.11, popołudnie)

**Ekran alarmu na LCD 16×2** — tylko stan i miejsce, **bez podpowiedzi klawiszy i bez odliczania**
(odliczanie T1/T2 jest na wyświetlaczu 7-segmentowym TM1637); nic nie miga:

| Stan | Linia 1 | Linia 2 |
|------|---------|---------|
| Alarm I stopnia | `ALARM I STOPNIA` | `S:STREFA 1 \| L:1` |
| Weryfikacja | `WERYFIKACJA` | `S:STREFA 1 \| L:1` |
| Alarm II stopnia | `ALARM II STOPNIA` | `S:STREFA 1 \| L:1` |

(Panel WWW nadal pokazuje pełną instrukcję — tam jest miejsce.)

**Format miejsca:** `S:STREFA 1 | L:1` (16 znaków). Gdy nazwa strefy jest dłuższa, zapis zwarty
`S:II PIETRO|L:2`. Nazwa strefy do 9 znaków mieści się zawsze.

**Pamięć zdarzeń na LCD:**
- Wpisy alarmowe (z miejscem) — 1. linia opis, 2. linia **na zmianę miejsce i czas** (bez zmian, zaakceptowane):
  `AL.I STOPNIA`, `POTW.AL.I ST.`, `AL.II STOPNIA`, `KAS.AL.I ST.`, `KAS.AL.II ST.`.
- Pozostałe wpisy — **całość w 1. linii, w 2. linii stale czas**, np. `07.LOGOWANIE P2`, `08.START WERYF.`,
  `09.ZEGAR NTP OFF`. Jeśli wpis nie mieści się w 16 znakach (np. `RESTART WATCHDOG`), szczegół pokazuje się
  na zmianę z czasem.
- `LOGOWAN.` → `LOGOWANIE`; `START WERYF.` bez dopisku `T2=…s`.
- Wpisy zapisane dziś rano są **przepisywane automatycznie** do nowego formatu (bez kasowania pamięci).

**Wgranie:** firmware `EventLogger.h`, `EventLogger.cpp`, `SensorManager.cpp`, `SystemController.cpp`,
`SapMain.ino`, `LcdManager.cpp`.

**Testy:**
- [ ] Start: pamięć zdarzeń zachowana, stare wpisy z miejscem w nowym formacie `S:… | L:1`
- [ ] Alarm I stopnia → LCD `ALARM I STOPNIA` / `S:STREFA 1 | L:1`, bez migania i podpowiedzi; odliczanie na TM1637
- [ ] Weryfikacja i alarm II stopnia → analogicznie
- [ ] Pamięć zdarzeń: `LOGOWANIE P2` w jednej linii + czas; `START WERYF.` + czas; wpisy alarmowe z miejscem na zmianę z czasem

---

## ✅ J. Pamięć zdarzeń i błędne hasło (20.11)

**Zmiany:**
- **Błędne hasło** (także w alarmie): komunikat „BLEDNE HASLO / PODAJ PONOWNIE” i od razu ponowne
  logowanie (C = rezygnacja).
- **Wpisy alarmowe** z pełną nazwą i miejscem (`S:` strefa, `L` linia). Opis ma max 13 znaków, bo na LCD
  16×2 w 1. linii mieści się „NN.” + opis:

| Zdarzenie | Opis (pole `st`) | Miejsce (pole `zo`) |
|-----------|------------------|---------------------|
| Alarm I stopnia | `AL.I STOPNIA` | `S:STREFA 1 L1` |
| Potwierdzenie alarmu I stopnia | `POTW.AL.I ST.` | `S:STREFA 1 L1` |
| Rozpoczęcie weryfikacji | `START WERYF.` | `T2=120s L1` |
| Alarm II stopnia | `AL.II STOPNIA` | `S:STREFA 1 L1` |
| Kasowanie alarmu I stopnia (w weryfikacji) | `KAS.AL.I ST.` | `S:STREFA 1 L1` |
| Kasowanie alarmu II stopnia | `KAS.AL.II ST.` | `S:STREFA 1 L1` |

- **LCD 16×2, menu PAMIĘĆ ZDARZEŃ:** 1. linia „NN.opis”, 2. linia co 2 s na zmianę miejsce i czas.
  Panel WWW pokazuje opis, miejsce i czas jednocześnie.
- Pola wpisu wydłużone (16 bajtów). **Przy pierwszym starcie nowego firmware lokalne wpisy zostaną
  wyczyszczone** (stary format nie jest zgodny). Licznik zdarzeń zostaje, a kopia wpisów jest w D1.

**Wgranie (J i K razem):** firmware `EventLogger.h`, `EventLogger.cpp`, `SensorManager.h`, `SensorManager.cpp`,
`SapMain.ino`, `SystemController.cpp`, `LcdManager.h`, `LcdManager.cpp`, `SapNetwork.cpp`; panel `panel/index.html`.

**Testy:**
- [x] Start: w monitorze „EventLogger: Nowy format pamieci zdarzen - wpisy lokalne wyczyszczone.” (tylko raz)
- [x] Alarm → A → B (z logowaniem P2): w pamięci kolejno `AL.I STOPNIA`, `POTW.AL.I ST.`, `START WERYF.`,
      `LOGOWAN. P2`, `KAS.AL.I ST.` — z miejscem
- [x] Alarm → T1 bez potwierdzenia → `AL.II STOPNIA` → kasowanie → `KAS.AL.II ST.`
- [x] Błędne hasło w alarmie → „BLEDNE HASLO / PODAJ PONOWNIE” → ekran logowania
- [x] Menu → PAMIĘĆ ZDARZEŃ na LCD: 2. linia zmienia się co 2 s (miejsce ↔ czas)

---

## ✅ K. Etap 1: zegar i ekran LCD (20.11)

**Zegar:**
- Wyłączenie NTP w menu ZEGAR **naprawdę zatrzymuje synchronizację** (`esp_sntp_stop`) — wcześniej NTP
  po chwili nadpisywało ręcznie ustawiony czas. Po połączeniu z Wi-Fi NTP startuje tylko, gdy jest włączone.
- Ręczne ustawienie godziny **nie zmienia daty** (zostaje dzisiejsza zamiast 23.02).
- Bez NTP: czas zapisywany w pamięci co 10 min i przy ręcznym ustawieniu; po restarcie przywracany ostatni zapisany.
- Strefa czasowa PL (CET/CEST, zmiana czasu) ustawiona zawsze, także bez NTP.
- Klawisz A (sync na żądanie) przy wyłączonym NTP: komunikat „NTP WYLACZONE”.

**Ekran główny LCD 16×2:** czuwanie `P1 | CZUWANIE` / `PERSONEL OBECNY` (zaakceptowane). Ekran alarmu — zob. sekcja L.

**Menu:** alarm przerywa każdą czynność (edycję ustawień, test, logowanie) i pokazuje ekran alarmu.

**Testy:**
- [x] Menu ZEGAR → NTP NIE → ustaw ręcznie 10:00 → po kilku minutach czas nadal ręczny (nie wraca do NTP), data dzisiejsza
- [x] NTP NIE → restart centrali → czas zbliżony do ostatnio zapisanego, data poprawna
- [x] NTP TAK → czas z internetu
- [x] Czuwanie: LCD `P1 | CZUWANIE` / `PERSONEL OBECNY`
- [ ] W trakcie edycji w menu alarm przerywa edycję i pokazuje ekran alarmu

**Prezentacja u promotora:** przełożona na inny termin. Hotspot przetestowany 20.11 rano.
Na prezentację: zasilacz 12 V, kabel USB, zapasowa bateria 9 V; laptop na ładowarce;
demonstracja przyciskiem TEST na czujce ADR-20N.

---

## ✅ I. Wyświetlacz w alarmie (19.11, noc)

**Problem:** w POŻARZE po zalogowaniu (np. na P2) wyświetlacz WWW „zastygał” na „ZALOGOWANO”.
Przyczyna: w POŻARZE centrala wysyłała telemetrię tylko przy zmianie lub co 60 s, więc jedna zgubiona
wiadomość zostawiała komunikat na ekranie. Dodatkowo każde zalogowanie w alarmie dopisywało kolejny „POZAR” do pamięci zdarzeń.

**Poprawki:**
- Telemetria co 1 s także w POŻARZE; panel sam wraca do ekranu stanu po 3 s od komunikatu.
- Wpis do pamięci zdarzeń tylko przy **prawdziwej** zmianie stanu (odświeżenie ekranu nie dubluje „POZAR”).
- Alarm wysyła opis linii: **strefa, numer linii, czujka** (`strefyLinii`, `numeryLinii`, `nazwyLinii` w `SensorManager.cpp`).
- Wyświetlacz WWW (16 znaków × 13 linii):
  - T1: „ALARM I STOPNIA” + opis linii + „ABY POTWIERDZIC / ALARM WCISNIJ / POTWIERDZ (A)”
  - T2: „WERYFIKACJA / ALARMU I STOPNIA” + opis linii + „ABY SKASOWAC / ALARM WCISNIJ / KASOWANIE (B)”
  - II stopień: „ALARM II STOPNIA / POZAR-EWAKUACJA” + opis linii + ta sama instrukcja kasowania
  - poziom dostępu zawsze w ostatniej linii; logowanie z podpowiedziami „ZATWIERDZ (#)” i „COFNIJ (C)”
- Nazwy wpisów w pamięci zdarzeń: zob. sekcja J.

**Testy:**
- [ ] T1 → okno z linią i czujką → Potwierdź → wyświetlacz „WERYFIKACJA … KASOWANIE (B) … P1”
- [ ] B → logowanie z „ZATWIERDZ (#)” → dobre hasło → „ZALOGOWANO” → ekran weryfikacji z P2 → B → CZUWANIE
- [ ] To samo w POŻARZE: brak zastygania na „ZALOGOWANO”, w pamięci zdarzeń jeden „POZAR”

---

## ✅ G. Alarmowanie na stanowisku operatora

**Wdrożenie:** folder `panel` (`index.html`, `_worker.js`) → `sap-wizualizacja` → Deployments → Create deployment.

**Przebieg alarmu (specyfikacja operatora, 19.11):**
1. **CZUWANIE:** nic.
2. **ALARM I STOPNIA (T1):** jedyne okno w panelu. Notka „Potwierdź alarm, aby rozpocząć weryfikację.
   Pozostały czas:”, odliczanie T1, pola Strefa / Linia / Czujka / Od, jeden przycisk **„✔ Potwierdź alarm”**
   (klawisz A do centrali, dźwięk milknie od razu). Dźwięk do chwili potwierdzenia, żółta pulsująca ramka.
   Jeśli centrala nie przejdzie w T2 w ciągu 6 s, przycisk i dźwięk wracają.
3. **WERYFIKACJA (T2):** bez okna, bez dźwięku, **stała żółta ramka**; nad wyświetlaczem „T2 mm:ss”.
   Kasowanie tylko klawiaturą panelu, według instrukcji na wyświetlaczu.
4. **ALARM II STOPNIA:** bez okna, bez dźwięku, **czerwona pulsująca ramka** do skasowania klawiaturą.
   Tak samo, gdy T1 upłynie bez potwierdzenia.
5. **BRAK ŁĄCZNOŚCI / AWARIA:** bez okna — pasek u góry (nie zasłania panelu), dźwięk, „Wycisz stanowisko”.

**Dźwięk:**
- Przycisk **„Dźwięk alarmów: WŁĄCZONY / WYŁĄCZONY”** w nagłówku działa jak przełącznik (zapamiętywany
  w przeglądarce) i jest dostępny **także w trakcie alarmu** (nagłówek jest nad oknem T1), żeby procedurę
  przeprowadzić w ciszy.
- Wyciszenie dotyczy tylko tej przeglądarki. Centrali z panelu nie da się wyciszyć.
- Przeglądarka wymaga jednego kliknięcia na stronie, zanim odtworzy dźwięk.
- Karta w tle: powiadomienie systemowe, migający tytuł i ikonka; blokada wygaszania ekranu.

**Testy:**
- [ ] Czujka → okno „ALARM I STOPNIA”, dźwięk, odliczanie T1; „Potwierdź alarm” → cisza, okno znika, stała żółta ramka, nad wyświetlaczem „T2 mm:ss”
- [ ] T1 → A → T2 upływa → ALARM II STOPNIA: brak okna, cisza, czerwona pulsująca ramka; kasowanie klawiaturą
- [ ] T1 bez potwierdzenia → ALARM II STOPNIA: jak wyżej
- [ ] W trakcie T1: przycisk w nagłówku wycisza i włącza dźwięk; stan zostaje po odświeżeniu strony
- [ ] Zminimalizuj przeglądarkę i wywołaj alarm → powiadomienie systemowe Windows
- [ ] Odłącz zasilanie centrali → po ok. 20–25 s pasek „BRAK ŁĄCZNOŚCI” z dźwiękiem

---

## ✅ H. Sieć i DSO w osobnych wątkach + watchdog

**Problem (19.11):** centrala „zatrzaskiwała się”, panel tracił łączność, DSO nie ruszało przy pożarze.
Przyczyny: wysyłka MQTT po TLS blokowała pętlę główną; polecenia do DFPlayera potrafiły zawiesić centralę.

**Rozwiązanie:**
- Komunikacja (Wi-Fi, TLS, MQTT) w **osobnym zadaniu FreeRTOS** (rdzeń 0); pętla główna nigdy nie czeka na sieć.
- DFPlayer w **osobnym zadaniu** z kolejką poleceń; zawieszony moduł nie blokuje centrali.
- Przy POŻARZE: **najpierw DSO i oddymianie**, potem zapis i powiadomienia.
- **Watchdog pętli głównej** (20 s) → restart, wpis „RESTART WATCHDOG”; spadek napięcia → „RESTART ZASILAN.”.
- Zawieszone zadanie sieciowe (> 2 min) → restart tylko w CZUWANIU („RESTART SIEC ZAWIS”).

**DSO nic nie grało — przyczyna i poprawka (19.11, noc):**
- Moduł (klon DFPlayera) **nie odsyła odpowiedzi**, ale polecenia wykonuje. Kod resetował moduł i od razu
  wysyłał PLAY, a moduł w trakcie restartu ignoruje polecenia.
- Teraz: **bez resetu i bez ACK**, 2 s na rozruch modułu, polecenia zawsze wysyłane („wyślij i zapomnij”).
  Brak odpowiedzi nie jest wpisywany jako awaria.
- Po ponownym włożeniu karty SD DSO zagrało — część problemu to prawdopodobnie słaby styk karty.
- Nagrania na karcie: `/MP3/0001.mp3` … `0004.mp3`. Numery w `DsoManager.h`: `DSO_TRACK_EWAKUACJA` = 1,
  `DSO_TRACK_TEST` = 2. **Przypisanie plików do zdarzeń — etap 6 (panel DSO).**

**Testy:**
- [ ] Start: `WATCHDOG: aktywny (petla glowna).`, `Laczenie z MQTT...Polaczono!`, brak „ZAWIESZENIE” DSO
- [ ] Menu → 3 TESTOWANIE → TEST DSO → ON: `DSO: Wyslano polecenie PLAY /MP3/0002.mp3` i dźwięk
- [ ] Pełny alarm aż do POŻARU: DSO i wentylator startują
- [ ] Kilkanaście minut pracy z otwartym panelem: brak zrywania łączności

---

## Sprzęt centrali (stan na 20.11)

| Element | Podłączenie |
|---------|-------------|
| ESP32 (płytka deweloperska) | zasilanie USB (komputer lub laptop) |
| Czujka ADR-20N (Polon-Alfa, autonomiczna, bateria 9 V; druga sztuka w zapasie) | zaciski I/O i GND → transoptor 8-kanałowy (817) → GPIO 4 (INPUT_PULLUP, alarm = LOW) |
| LCD 16×2 | I2C, SDA 21 / SCL 22, adres 0x27 |
| Klawiatura 4×4 | ekspander I2C PCF8575, adres 0x20 |
| Wyświetlacz TM1637 | CLK 19, DIO 23 |
| Przekaźnik wentylatora (oddymianie) | GPIO 15 |
| DFPlayer Mini + głośnik (DSO) | UART2: RX 16, TX 17; karta SD `/MP3/0001–0004.mp3` |
| Zasilacz 12 V 3 A | pozostałe elementy |

**Wnioski z instrukcji ADR-20N:**
- ADR-20N **nie ma styku alarmowego**. Zacisk I/O służy do łączenia czujek między sobą: w alarmie czujka
  sama podaje napięcie na I/O (to zapala transoptor), a napięcie podane z zewnątrz na I/O **włącza alarm czujki**.
- Dlatego **na ADR-20N nie da się zrobić nadzoru linii** (rezystor końca linii, przerwa, zwarcie): prąd
  nadzorczy na I/O mógłby wywołać alarm. **Nie podawać niczego z zewnątrz na I/O.**
- Czujki autonomiczne nie są przeznaczone do pracy z centralą — to dobry wątek do pracy pisemnej.

**Czujka konwencjonalna do pełnego nadzoru linii (na stanie: seria 40 + gniazdo):**
- Polon-Alfa seria 40 (np. DOR-40, DUR-40, DOT-40) — **bez protokołu**, sygnalizacja poborem prądu z linii:
  napięcie pracy 12–28 V, dozorowanie ≤ 60 µA, alarm ok. 20 mA. Montaż w gnieździe **G-40**.
  Uwaga: czujki **adresowalne** (np. DOR-4043, DIO-4046) mają własny protokół i działają tylko z centralami Polon — nie nadają się.
- Alarm czujki jest zwykle **podtrzymywany** do chwilowego odcięcia zasilania linii → kasowanie (B) = przekaźnik
  lub tranzystor wyłącza linię na 2–3 s, jak w prawdziwej centrali.
- Zasilanie linii **24 V z przetwornicy step-up** (MT3608 lub XL6009) z zasilacza 12 V (pobór < 0,1 A).
  **Napięcie ustawić multimetrem przed podłączeniem czujki.** 12 V bez przetwornicy jest na granicy minimum.
- 24 V **nigdy bezpośrednio na pin ESP32** (max 3,3 V): pomiar przez dzielnik (wspólna masa) albo przez
  transoptor (wtedy przetwornica izolowana, np. B1224S, jeśli izolacja ma zostać).
- Wejścia analogowe tylko na **ADC1** (GPIO 32, 33, 34, 35, 36, 39) — ADC2 (np. GPIO 4) nie działa przy Wi-Fi.

---

## Plan do finalizacji projektu (aktualizacja 20.11, decyzje po burzy mózgów)

**Stan 27.11 (wersja 2.8):** etap 2.x (panel DSO, role, muzyka, katalog) zaliczony. Następny: **3.0 — konfigurator i zdalna konfiguracja** (wprowadzenie na górze dokumentu). Został duży krok:
1. ~~**Panel operatora DSO** (etap 6)~~ ✅ kod gotowy w 2.1 (sekcja „Wersja 2.1”).
2. **Fizyczna rozbudowa centrali** — kolejne czujki autonomiczne ADR-20N i konwencjonalne Polon serii 40
   (etap 4: nadzór linii, stan AWARIA), diody sygnalizacyjne, na końcu dedykowana obudowa.
Drobniejsze: INFO z wersją konfiguracji (2b); z etapu 5 zostają konfigurator WWW, plik przez USB-C i zdalna zmiana z kodem.

### Założenia
- **Bez dokupowania czujek.** Na stanie: 2× ADR-20N (jedna nieużywana), czujka konwencjonalna Polon
  **serii 40** z gniazdem, transoptor **8-kanałowy**. Drobne elementy (diody, rezystory, przetwornica) — dopuszczalne.
- **Fundamentem jest model wejść i linii dozorowych** zapisany w centrali. Wszystkie kolejne funkcje
  (liczniki, testy, personel, DSO, zdalna konfiguracja) z niego korzystają.
- Wszystko, co zmienia zachowanie centrali, działa tylko w CZUWANIU i trafia do pamięci zdarzeń.

### Parametry systemu (do opisu w pracy)
- **8 linii dozorowych** (8 kanałów wejściowych transoptora), numeracja L1–L8, numer linii unikalny.
- **Strefy 1–99**; jedna strefa może obejmować kilka linii (np. strefa „I PIETRO” = L3 i L4).
- **Linia konwencjonalna z nadzorem** (czuwanie / alarm / przerwa / zwarcie): pomiar prądu na wejściu
  analogowym ADC1 (GPIO 32–39, max 6 takich wejść). Przyjęte do opisu: **do 32 czujek na linię**
  (typowa wartość dla linii konwencjonalnych; prąd dozorowania 32 × 60 µA ≈ 2 mA).
- **Linia ADR (autonomiczna)**: tylko alarm, bez nadzoru; liczba czujek opisowa (połączone przez I/O).
- Wejścia na kanałach transoptora: WE1–WE8 = GPIO 4, 25, 26, 27, 32, 33, 13, 14 (wszystkie z wewn. podciąganiem).

### Etap 1 — Domknięcie ✅ wgrane i przetestowane (J, K); kosmetyka L do wgrania

### Etap 2 — Wejścia, linie, strefy + ekran główny z licznikami (2a ✅ kod gotowy — sekcja M; 2b: ekran główny, INFO)
**Konfiguracja w centrali (menu KONFIGURACJA → WEJSCIA, poziom P3):**
1. Lista wejść (np. `WE1 GPIO4`); wejście trzeba **aktywować**, dopiero wtedy można je skonfigurować.
2. Dla aktywnego wejścia:
   - **typ**: ADR (autonomiczna, przez transoptor) / KONW (konwencjonalna, pomiar prądu),
   - **numer linii** 1–8 — centrala nie pozwoli zapisać numeru, który ma już inne wejście,
   - **strefa**: numer 1–99 i nazwa wybierana z listy: `BIURO`, `PIWNICA`, `PARTER`, `I PIETRO`,
     `II PIETRO` albo automatyczna `STREFA nn` (od numeru strefy),
   - **liczba czujek** na linii (1–32).
  (Edycja wartości w menu: 2/8 zmienia, # zatwierdza, C anuluje — jak w obecnych ustawieniach T1/T2.)
3. Zapis w pamięci centrali (NVS) + wpis w pamięci zdarzeń `KONFIG. L2` (kto: poziom P3).
4. Nazwę strefy można potem zmienić w panelu WWW (etap 5). **Max 9 znaków** (`S:II PIETRO|L:2` mieści się na LCD).

**Ekran główny (czuwanie), dostęp już na P1 — przewijany jak menu:**
- Na LCD 16×2 widać zawsze 2 wiersze z listy; strzałki **8 / 2** przewijają, kursor `>` jak w menu,
  **#** otwiera wskazaną pozycję, **C** wraca (z listy do ekranu głównego). Klawisze 2/8/#/C są w czuwaniu
  wolne, więc nie ma konfliktu z innymi funkcjami (A, B, D, * bez zmian).
- Lista:
  ```
  P1 | CZUWANIE          <- widok startowy (bez kursora)
  PERSONEL OBECNY
  >USTERKI: 0            <- od etapu 4 (do tego czasu zawsze 0)
   BLOKOWANIA: 1
   TESTY: 0
  ```
- Przykład: 8 → `PERSONEL OBECNY` / `>USTERKI: 0`; jeszcze 8 → `>BLOKOWANIA: 1`; # → lista blokad
  (`L1 S:BIURO`, przewijanie 8/2); C → powrót. Przy zerze: „BRAK BLOKAD” / „Brak blokad w systemie!”.
- Po 30 s bez naciśnięcia klawisza ekran wraca do widoku startowego.
- Alarm przerywa przeglądanie i od razu pokazuje ekran alarmu.
- Panel WWW (więcej miejsca): wszystkie pozycje naraz — `STAN: CZUWANIE`, `POZIOM DOSTEPU: 1`,
  `PERSONEL: OBECNY`, `--- SYSTEM ---`, `USTERKI: 0`, `BLOKOWANIA: 1`, `TESTY: 0`, z tym samym kursorem `>`.
- Blokada osobno dla każdej linii (rozszerzenie obecnej blokady jednej linii).
- **INFO**: nazwa i wersja konfiguracji (np. `KONF v3 20.11`), liczba aktywnych linii, sieć, broker.

### Etap 3 — Diody (gdy będzie sprzęt); personel obecny/nieobecny ✅ (N); test stref ✅ (O)
- **Test linii** (P2): zadziałanie czujki na linii w teście nie uruchamia procedury alarmowej, DSO ani
  oddymiania — tylko „TEST L2 OK” na LCD, wpis w pamięci zdarzeń, informacja w panelu. Alarm z innych linii
  działa normalnie. **Bez automatycznego wyjścia z testu** (decyzja: włączający bierze odpowiedzialność);
  licznik `T:n` na ekranie głównym i dioda TEST.
- **Personel obecny / nieobecny** (P2, przełączenie stanu — **nie** związane z wylogowaniem):
  obecny = alarm dwustopniowy (T1/T2); nieobecny = każdy alarm od razu II stopień.
  Informacja na ekranie głównym LCD i w panelu WWW; wpis do pamięci zdarzeń przy każdej zmianie.
- **Diody** (przy fizycznej rozbudowie): ALARM, USZKODZENIE, BLOKADA, TEST, (PERSONEL), ZASILANIE —
  na 8 wolnych wyjściach ekspandera PCF8575 (katoda do pinu, anoda przez 330 Ω–1 kΩ do 3,3 V);
  odwzorowane w panelu WWW.

### Etap 4 — Linia konwencjonalna i stan AWARIA (sprzęt)
- Czujka serii 40 w gnieździe G-40, linia 24 V z przetwornicy (MT3608/XL6009), pomiar prądu na ADC1,
  rezystor końca linii; czuwanie / alarm / przerwa / zwarcie; kasowanie przez chwilowe odcięcie zasilania linii.
- AWARIA: linia (przerwa/zwarcie), zasilanie 12 V (dzielnik → ADC1), brak DSO, długa utrata sieci/brokera.
  Licznik `U:n`, lista usterek (klawisz 1), pasek w panelu, wpisy w pamięci zdarzeń.
- Do decyzji: czy awaria kończy się sama po ustąpieniu, czy wymaga potwierdzenia operatora.

### Etap 5 — Role w panelu WWW (✅ 2.1) i zdalna konfiguracja z kodem autoryzacji
**Role kont panelu** (✅ wdrożone w 2.1, strona `/konta`) (kolumna `role` w tabeli `users`):

| Rola | Uprawnienia |
|------|-------------|
| **admin** | wszystko + zarządzanie kontami i nadawanie ról |
| **serwis** | wszystko poza zarządzaniem kontami: konfiguracja linii/stref, konfiguracja DSO |
| **operator** | obsługa: podgląd, klawiatura, komunikat DSO na żądanie |

(Role panelu WWW są niezależne od poziomów P1–P3 centrali, które nadal wymagają PIN-u na klawiaturze.)

**Konfigurator w panelu WWW + wgranie przez USB-C (bez internetu):**
- Panel WWW (serwis/admin) przygotowuje pełną konfigurację (wejścia, linie, strefy z własnymi nazwami, T1/T2)
  i zapisuje ją jako plik (JSON) z nazwą i wersją.
- Wgranie do centrali kablem USB-C z poziomu przeglądarki (**Web Serial** w Chrome/Edge) albo z Monitora portu:
  centrala sprawdza plik (zakresy, unikalność linii i pinów), pokazuje na LCD `NOWA KONF. Z USB?` i wymaga
  **zatwierdzenia na klawiaturze (P3)**; zapis jak w M3 (nowa wersja KONF, wpis w pamięci zdarzeń).
- Kopia zapasowa: odczyt bieżącej konfiguracji z centrali do pliku.

**Zdalna zmiana z kodem autoryzacji:**
1. Serwis/admin przygotowuje zmianę w panelu (np. nazwa strefy, liczba czujek) i nadaje jej nazwę konfiguracji.
2. Panel zapisuje zmianę w D1 jako „oczekującą” i pokazuje autorowi **6-cyfrowy kod** (ważny np. 30 min).
3. Centrala dostaje zmianę (MQTT `sap/in/config`), ale **nie stosuje jej**, dopóki ktoś na miejscu
   nie wpisze kodu w menu `ZDALNA ZMIANA` (poziom P3).
4. Po wpisaniu kodu: zastosowanie (tylko w CZUWANIU), wpis w pamięci zdarzeń `KONFIG #12`, w audycie WWW:
   kto przygotował, kiedy, z jakiego IP, kto zatwierdził na centrali; nowa wersja konfiguracji widoczna w INFO.
- Zdalnie **nie** zmienia się przypisania wejść/pinów i typów linii (sprzęt → tylko lokalnie, P3).
- Uprawnienia EMQX: `sap-esp32` subskrybuje `sap/in/config`, `sap-relay` może tam publikować.

### Etap 6 — Panel DSO ✅ kod gotowy w 2.1 (osobna strona `/dso`)
Podstawa w centrali gotowa (sekcja R): katalog komunikatów, wersje język/głos, powtórzenia, priorytety.
- **Komunikaty na żądanie** (operator i wyżej): prace serwisowe (oraz rozpoczęcie/zakończenie testów, jeśli
  potrzebne poza menu centrali)
  (domyślnie ×2, liczba powtórzeń do wyboru), okno potwierdzenia, wpis w audycie WWW i w pamięci zdarzeń
  (kto, jaki komunikat, ile razy). **Zablokowane w każdym stanie alarmowym** (T1, T2, II stopień);
  komunikat w trakcie przerywa alarm (priorytet).
- **Konfiguracja DSO** (serwis, admin): wersja komunikatów **PL/EN** i **głos M/K**, głośność 0–30,
  odsłuch/test nagrania, liczba powtórzeń odwołania; zmiany tylko w CZUWANIU, w audycie.
- **Stan odtwarzacza** w panelu: co gra (nazwa komunikatu, plik), cisza, awaria DSO.
- Katalog nagrań z opisami w D1 (numer, komunikat, język, głos — jak w tabeli w sekcji R), żeby dodanie
  nowych nagrań nie wymagało zmiany kodu.
- Nowy temat MQTT `sap/in/dso` (lub rozszerzenie `sap/in/control`) — polecenia DSO tylko z panelu, z kontrolą roli.

### Etap 7 — Stabilność i wydanie v1.0
- Test długotrwały 24–48 h; GitHub: porządek, README, v1.0 (bez sekretów)
- Materiały do pracy: architektura, model linii i stref, role i autoryzacja zmian, protokół testów, zrzuty ekranu

### Otwarte decyzje / do przygotowania
- [ ] Które wejścia (GPIO) są podłączone do których kanałów transoptora (8 kanałów)
- [ ] Awaria kończy się sama czy po potwierdzeniu (etap 4)
- [ ] Diody: kolory i rezystory, gdy będzie fizyczna rozbudowa

**Opcjonalnie:** syrena czujek ADR-20N w alarmie II stopnia (pobudzenie przez I/O); Cloudflare Zero Trust.

---

## Firmware ESP32 — konfiguracja (`Secrets.h`)

`Secrets.example.h` to tylko wzór; **nie** nadpisuj nim swojego `Secrets.h` i nigdy go nie commituj.

| Pole | Skąd wziąć |
|------|------------|
| `WIFI_SSID`, `WIFI_PASSWORD` | domowe Wi-Fi (albo hotspot na prezentację) |
| `MQTT_SERVER` | `u0a009b2.ala.eu-central-1.emqxsl.com` |
| `MQTT_PASSWORD` | hasło konta `sap-esp32` z EMQX |
| `CLOUD_API_KEY` | ten sam co `API_KEY` w Cloudflare (`sap-api`) |
| `PIN_P1`, `PIN_P2`, `PIN_P3` | same cyfry, 1–4 znaki, różne od siebie |

| Komunikat w monitorze (115200) | Przyczyna |
|-----------|-----------|
| `Blad rc=5` lub `rc=4` | złe hasło lub login `sap-esp32` w `Secrets.h` |
| `Blad rc=-2` + `TLS: ...` | zły adres brokera w `MQTT_SERVER` |
| `Cloud D1: ... -> 401` | `CLOUD_API_KEY` różni się od sekretu w Cloudflare |
| `Association refused` / `WiFi ERROR` | chwilowy problem z routerem; centrala ponawia co 15 s |

Worker `sap-api`: Workers & Pages → `sap-api` → Edit code → wklej `worker/worker.js` → Deploy.

---

## Zarządzanie kontami panelu

**Od 2.1:** konta, hasła, role i blokady — na stronie **`/konta`** (tylko admin). Konsola D1 i generator
`narzedzia/dodaj-uzytkownika.html` (teraz z wyborem roli) zostają na sytuacje awaryjne, np. pierwszy admin
albo zapomniane hasło jedynego admina. Polecenie wklejasz w:
**Storage & databases → D1 → sap-db → Console → Execute**

| Co | Polecenie |
|----|-----------|
| nowe konto / nowe hasło | wygeneruj polecenie w generatorze (ten sam login = zmiana hasła) |
| lista kont | `SELECT login, role, active, created_at FROM users;` |
| nadaj rolę | `UPDATE users SET role = 'serwis' WHERE login = 'jan';` (`operator` / `serwis` / `admin`) |
| zablokuj / odblokuj | `UPDATE users SET active = 0 WHERE login = 'jan';` (`1` = odblokuj) |
| usuń konto | `DELETE FROM users WHERE login = 'jan';` |
| wyloguj ze wszystkich urządzeń | `DELETE FROM sessions WHERE login = 'jan';` |
| kto jest zalogowany | `SELECT login, ip, created_at, expires_at FROM sessions;` |

⚠️ `UPDATE` i `DELETE` zawsze z `WHERE login = '...'`. Bez tego zmienią **wszystkie** konta.

---

## Architektura (do pracy inżynierskiej)

```
 Przeglądarka ──HTTPS──► Pages "sap-wizualizacja" (_worker.js)
      │                     ├─ logowanie, sesje 24 h (D1: users, sessions)
      │                     ├─ audyt każdej akcji (D1: audit)
      │                     └─ klawisze ──MQTT/TLS (konto sap-relay, tylko zapis)──┐
      │                                                                            ▼
      └──WSS/TLS (konto sap-web, tylko odczyt sap/out/#)──────────────► EMQX Serverless
                                                                                   ▲
 ESP32 (centrala) ──MQTT/TLS 8883 (konto sap-esp32, weryfikacja certyfikatu)───────┘
      └──HTTPS + klucz API──► Worker "sap-api" ──► D1: logs (pamięć zdarzeń)
```

Tematy MQTT: `sap/out/*` (centrala → świat: telemetry, alarms, logs, status, activity),
`sap/in/control` (świat → centrala, tylko `KEY:x`). Alarm zawiera opis linii: `strefa`, `line`, `det`.
Od 2.1: `sap/in/dso` (polecenia panelu DSO, tylko przez worker po sprawdzeniu roli i zapisie audytu) i
`sap/out/dso` (stan odtwarzacza, retained). D1: także `dso_katalog`, kolumna `users.role`.

Wewnątrz ESP32: pętla główna (logika pożarowa, rdzeń 1) + zadania FreeRTOS: sieć (MQTT/TLS), DSO (DFPlayer),
zapis do chmury (D1); komunikacja przez kolejki; watchdog pętli głównej 20 s.

---

## Decyzje projektowe

- **Brak blokad po błędnych hasłach (centrala i panel WWW).** W systemie pożarowym operator w stresie musi móc
  próbować dalej. Zamiast blokady: w centrali co 3 błędne PIN-y wpis „BLEDNY PIN xN”; w panelu WWW audyt
  i rosnące opóźnienie odpowiedzi (1 s … max 5 s) przy serii błędów z jednego IP.
- **Okno (pop-up) tylko dla alarmu I stopnia.** Weryfikacja i alarm II stopnia sygnalizowane ramką i instrukcją
  na wyświetlaczu — okna zasłaniały klawiaturę i utrudniały kasowanie. Kasowanie wyłącznie klawiaturą panelu,
  jak na centrali fizycznej. Dźwięk stanowiska tylko do potwierdzenia alarmu I stopnia.
- **Wyciszenie tylko stanowiska.** Z panelu WWW nie da się wyciszyć centrali ani DSO.
- **Utrata Wi-Fi:** centrala pracuje lokalnie dalej (poprawne zachowanie SAP), sieć odzyskuje w tle co 15 s.
  Restart tylko w ostateczności: po 10 min bez sieci, wyłącznie w CZUWANIU, najwyżej 3 razy z rzędu.
  Wpisy z czasu bez sieci czekają w kolejce i trafiają do D1 po powrocie sieci.
- **Logika pożarowa nigdy nie czeka na peryferia:** sieć, chmura i DSO działają w osobnych zadaniach.
  DSO „wyślij i zapomnij”, bo klony DFPlayera nie odsyłają potwierdzeń.
- **Audyt na żywo:** logowania (udane i nieudane), wylogowania, otwarcia panelu i klawisze są natychmiast
  rozsyłane do wszystkich otwartych paneli (temat `sap/out/activity`).
- **Nadzór linii tylko na czujce konwencjonalnej.** ADR-20N (autonomiczna) zostaje jako linia wyłącznie alarmowa.
- **Przypisanie pinów do linii tylko lokalnie (P3), z listy dozwolonych pinów.** Zdalnie można zmieniać opisy i tryby, nie sprzęt.
- **Blokowanie tylko istniejących (aktywnych) linii.** Blokada „na zapas” linii, której nie ma, po późniejszym
  dodaniu wejścia zostałaby niezauważona i linia od początku nie dozorowałaby. Wyłączenie wejścia zdejmuje jego blokadę.
- **W alarmie dostępne jest tylko blokowanie linii (P2).** Pozwala odciąć fałszywie alarmującą linię przed kasowaniem,
  ale nie wyprowadza centrali z alarmu.
- **Komunikat ewakuacyjny ma najwyższy priorytet.** Komunikat na żądanie nie może go zagłuszyć ani zablokować.
- **Ewakuacja z panelu DSO w pętli dla operatora.** W stresie operator nie wybiera liczby powtórzeń — jeden duży
  przycisk i komunikat gra do STOP lub alarmu centrali; tylko admin może ograniczyć liczbę powtórzeń.
- **Muzyka zawsze ustępuje komunikatom** i wraca tylko po komunikacie ręcznym (nie po alarmie i nie po STOP).
- **Trzy głośności zamiast jednej (2.8):** muzyka zmienia operator na bieżąco, komunikaty serwis, alarm tylko admin —
  nikt poza adminem nie ściszy komunikatu ewakuacyjnego.
- **Stałe priorytety zamiast konfigurowalnych** (pasma z 2.5 wycofane w 2.6): muzyka < komunikat < TEST DSO <
  ewakuacja < odwołanie < alarm. Prostsze w obsłudze i nie da się ich źle ustawić.
- **Playlistę odtwarza centrala, nie przeglądarka** — muzyka gra także po zamknięciu panelu, a alarm i komunikaty
  przejmują głośniki bez udziału WWW.
- **Testowanie od poziomu P2** (jak w typowych centralach zgodnych z EN 54-2: wejście w stan testu to funkcja
  poziomu 2; konfiguracja i kasowanie pamięci — P3).
- **Panel DSO zatrzymuje tylko komunikaty ręczne** — operator i serwis nie wyciszą alarmu, odwołania ani TEST DSO.
  Od 2.8 wyjątek: **admin** może zatrzymać każdy komunikat (po potwierdzeniu; wpis „DSO STOP SYS”). Alarm przerywa komunikat ręczny już w T1.
- **Ręczne odtworzenie nagrania alarmowego nie wywołuje alarmu.** To tylko komunikat głosowy; dlatego wymaga
  dodatkowego potwierdzenia i trafia do audytu i pamięci zdarzeń z nazwą użytkownika.
- **Katalog nagrań w bazie, nie w kodzie.** Nowe nagranie = plik na karcie SD + wpis w panelu, bez zmiany firmware.
- **Kontrola ról w workerze, kontrola stanu w centrali.** Worker wie, kto pyta; tylko centrala wie, czy trwa alarm.
- **Zdalna zmiana konfiguracji wymaga kodu wpisanego na centrali.** Kod potwierdza obecność osoby przy
  centrali (fizyczna klawiatura), a para „autor w panelu + zatwierdzający na centrali” daje pełny ślad zmiany.
- **Test STREF (nie linii) bez limitu czasu.** Strefa może obejmować kilka linii, więc test obejmuje całą strefę.
  Włączający test bierze odpowiedzialność; aktywne testy są stale widoczne (licznik TESTY na ekranie głównym,
  lista podglądu, docelowo dioda TEST). Test strefy nie przetrwa restartu (bezpieczny kierunek).
- **Testy DSO/wentylacji trwają do ręcznego wyłączenia;** alarm przerywa je bez komunikatu na ekranie.
- **Nazwy stref w centrali z listy, własne nazwy z panelu.** Wpisywanie liter klawiaturą 4×4 (gdzie 2 i 8
  to jednocześnie strzałki) byłoby niewygodne i podatne na błędy.
