// =====================================================================
//  SAP API - Cloudflare Worker + D1
//  (odczyt logów przeniesiony do panelu: /api/logs, za logowaniem)
//  POST   /log    -> zapis wpisu        (tylko centrala, naglowek X-API-Key)
//  DELETE /clear  -> czyszczenie bazy   (tylko centrala, naglowek X-API-Key)
//
//  Wymagane w ustawieniach Workera:
//   - powiazanie D1 o nazwie: DB            (bez zmian)
//   - sekret: API_KEY                       (NOWE)
// =====================================================================

// Zabezpieczenie CORS - pozwala stronie WWW (z dowolnego adresu) odpytywać API
const corsHeaders = {
  "Access-Control-Allow-Origin": "*",
  "Access-Control-Allow-Methods": "POST, DELETE, OPTIONS",
  "Access-Control-Allow-Headers": "Content-Type, X-API-Key"
};

// Porównanie w stałym czasie (utrudnia zgadywanie klucza po czasie odpowiedzi)
function safeEqual(a, b) {
  if (typeof a !== "string" || typeof b !== "string" || a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return diff === 0;
}

// Tylko centrala zna klucz - zapis i kasowanie bez niego są odrzucane
function isAuthorized(request, env) {
  if (!env.API_KEY) return false; // brak skonfigurowanego sekretu = blokada zapisu
  return safeEqual(request.headers.get("X-API-Key") || "", env.API_KEY);
}

function unauthorized() {
  return new Response("Brak autoryzacji", { status: 401, headers: corsHeaders });
}

// Przycinanie tekstu do bezpiecznej długości (ochrona bazy przed śmieciami)
const clean = (v, max) => String(v ?? "").slice(0, max);

export default {
  async fetch(request, env) {
    if (request.method === "OPTIONS") {
      return new Response(null, { headers: corsHeaders });
    }

    const url = new URL(request.url);

    // 1. ODCZYT LOGÓW - PRZENIESIONY do panelu (/api/logs za Cloudflare Access).
    //    Publiczny odczyt pamięci zdarzeń został wyłączony.

    // 2. ZAPIS NOWEGO LOGU (Z ESP32) - wymaga klucza
    if (request.method === "POST" && url.pathname === "/log") {
      if (!isAuthorized(request, env)) return unauthorized();
      try {
        const body = await request.json().catch(() => null);

        // Walidacja: id musi być liczbą całkowitą >= 0 (0 = wpis audytowy resetu)
        if (!body || !Number.isInteger(body.id) || body.id < 0) {
          return new Response("Niepoprawne dane", { status: 400, headers: corsHeaders });
        }

        await env.DB.prepare("INSERT INTO logs (event_id, state, zone, timestamp) VALUES (?, ?, ?, ?)")
          .bind(body.id, clean(body.st, 16), clean(body.zo, 16), clean(body.ts, 24))
          .run();
        return new Response("OK Zapisano", { status: 201, headers: corsHeaders });
      } catch (e) {
        return new Response(e.message, { status: 500, headers: corsHeaders });
      }
    }

    // 3. CZYSZCZENIE BAZY (Po wykonaniu resetu w menu centrali) - wymaga klucza
    if (request.method === "DELETE" && url.pathname === "/clear") {
      if (!isAuthorized(request, env)) return unauthorized();
      try {
        // Oba polecenia w jednej transakcji (batch) - albo oba, albo żadne
        await env.DB.batch([
          env.DB.prepare("DELETE FROM logs"),
          // Resetowanie licznika AUTOINCREMENT, żeby po resecie znów liczyło od nowa
          env.DB.prepare("DELETE FROM sqlite_sequence WHERE name='logs'")
        ]);
        return new Response("Baza wyczyszczona", { status: 200, headers: corsHeaders });
      } catch (e) {
        return new Response(e.message, { status: 500, headers: corsHeaders });
      }
    }

    return new Response("Nie znaleziono endpointu", { status: 404, headers: corsHeaders });
  }
}
