// =====================================================================
//  v2.9: WSPOLNA SESJA WSZYSTKICH KART
//  - "Wyloguj" na jednej karcie zamyka od razu pozostale karty panelu w tej przegladarce,
//  - sesja jest sprawdzana co 60 s i po powrocie do karty (wygasniecie po 12 h, wylogowanie,
//    zablokowanie konta) - karta nie zostaje na ekranie bez waznej sesji.
//  Sterowanie i tak blokuje serwer (401 bez waznej sesji) - to jest warstwa dla uzytkownika.
// =====================================================================
const Sesja = (() => {
    const KLUCZ = "sapWylogowano";
    let koniecTrwa = false, kanal = null;

    function koniec() {
        if (koniecTrwa) return;
        koniecTrwa = true;
        location.replace("/login");
    }
    function powiadomKarty() {
        try { if (kanal) kanal.postMessage("wyloguj"); } catch (e) {}
        try { localStorage.setItem(KLUCZ, String(Date.now())); } catch (e) {}   // zapas dla starszych przegladarek
    }
    async function wyloguj() {
        try {
            const r = await fetch("/api/logout", { method: "POST", credentials: "same-origin" });
            if (!r.ok && r.status !== 401) throw new Error("HTTP " + r.status);
        } catch (e) {
            alert("Nie udało się wylogować — sprawdź połączenie z Internetem i spróbuj ponownie.");
            return;
        }
        powiadomKarty();
        koniec();
    }
    async function sprawdz() {
        if (koniecTrwa) return;
        try {
            const r = await fetch("/api/session", { credentials: "same-origin", cache: "no-store" });
            if (r.status === 401) koniec();
        } catch (e) {}                       // brak sieci to nie koniec sesji
    }

    try { kanal = new BroadcastChannel("sap-sesja"); kanal.onmessage = (e) => { if (e.data === "wyloguj") koniec(); }; } catch (e) {}
    window.addEventListener("storage", (e) => { if (e.key === KLUCZ && e.newValue) koniec(); });
    window.addEventListener("pageshow", (e) => { if (e.persisted) sprawdz(); });
    document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") sprawdz(); });
    setInterval(sprawdz, 60000);

    return { wyloguj, koniecTrwa: () => koniecTrwa };
})();
