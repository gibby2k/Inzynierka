// =====================================================================
//  PANEL SAP - backend (Cloudflare Pages, tryb "advanced": plik _worker.js)
//
//  Wlasne logowanie (bez Cloudflare Access): konta i sesje w bazie D1.
//   - hasla przechowywane jako PBKDF2-SHA256 (100 000 iteracji, losowa sol)
//   - sesja wazna 12 h, ciasteczko HttpOnly + Secure + SameSite=Strict
//   - w bazie trzymany jest tylko SKROT tokenu sesji (wyciek bazy != przejecie sesji)
//   - BEZ blokady kont (ktos w stresie podczas alarmu musi moc sie zalogowac);
//     zamiast tego rosnace opoznienie odpowiedzi po kolejnych bledach z jednego IP
//     (max 5 s) - spowalnia automatyczne zgadywanie, czlowieka nie blokuje
//
//  POST /api/login   -> logowanie (login + haslo) -> ciasteczko sesji
//  POST /api/logout  -> wylogowanie
//  GET  /api/session -> czy sesja jest wazna (200 / 401); bez wpisu w audycie (v2.9, sesja.js)
//  GET  /api/config  -> dane zalogowanego + poswiadczenia MQTT "tylko odczyt"
//  POST /api/key     -> klawisz z panelu: AUDYT w D1 -> przekazanie do centrali
//  POST /api/ack     -> operator potwierdzil / wyciszyl alarm na SWOIM stanowisku (audyt + czas reakcji)
//  GET  /api/logs    -> pamiec zdarzen centrali (tabela logs)
//  GET  /api/audit   -> dziennik dzialan uzytkownikow WWW (tabela audit)
//
//  PANEL OPERATORA DSO (v2.1) - strona /dso:
//  GET  /api/dso/katalog        -> katalog nagran (tabela dso_katalog)
//  POST /api/dso/katalog        -> dodanie / zmiana / usuniecie pozycji   (serwis, admin)
//  POST /api/dso/katalog/import -> wiele pozycji z pliku CSV (serwis, admin); 0001-0020 zarezerwowane
//  POST /api/dso/play           -> komunikat reczny (kazda rola); odsluch testowy (serwis, admin)
//                                  nr2 = drugi plik pary (PL+EN); ewakuacja: operator/serwis zawsze w petli,
//                                  liczbe powtorzen wybiera tylko admin
//  POST /api/dso/stop           -> zatrzymanie komunikatu RECZNEGO (kazda rola)
//  GET/POST /api/dso/playlisty  -> playlisty muzyki (kazda rola: lista, ukladanie, sortowanie)
//  POST /api/dso/playlista      -> odtworzenie playlisty z trybem (losowo / powtarzanie)
//  POST /api/dso/muzyka         -> pauza, wznow, poprzedni, nastepny, tryb (kazda rola)
//  POST /api/dso/ustawienia     -> glosnosc, jezyk, glos                  (serwis, admin)
//  KONTA (v2.1) - strona /konta (tylko admin):
//  GET  /api/users, POST /api/users -> lista, nowe konto, haslo, rola, blokada
//
//  ROLE:  operator - obsluga panelu i komunikaty DSO na zadanie
//         serwis   - wszystko poza kontami (m.in. konfiguracja DSO i katalog)
//         admin    - wszystko + konta i role
//  /konsola          -> zdalna konsola (serwis + admin): podglad Serial centrali przez MQTT
//  /diagnostyka      -> v2.11: dane diagnostyczne centrali na zadanie (serwis + admin), POST /api/diag
//  /wizualizacja     -> v4.0: rzut budynku ze strefami i elementami (podglad: wszyscy, edycja: serwis + admin)
//  /login            -> strona logowania (jedyna dostepna bez sesji)
//  Wszystko inne     -> panel (tylko po zalogowaniu)
//
//  Wymagane w Pages -> Settings:
//   Bindings:   D1 database  DB -> sap-db
//   Variables:  MQTT_HOST          np. xxxx.ala.eu-central-1.emqxsl.com
//               MQTT_WS_PORT       opcjonalnie, domyslnie 8084 (WebSocket + TLS)
//   Secrets:    MQTT_WEB_USER / MQTT_WEB_PASS      (broker: tylko subskrypcja sap/out/#)
//               MQTT_RELAY_USER / MQTT_RELAY_PASS  (broker: tylko publikacja sap/#)
// =====================================================================

import { connect } from "cloudflare:sockets";

const TOPICS = {
  telemetry: "sap/out/telemetry",
  alarms: "sap/out/alarms",
  logs: "sap/out/logs",
  status: "sap/out/status",
  activity: "sap/out/activity",
  control: "sap/in/control",
  dso: "sap/out/dso",          // stan odtwarzacza DSO (retained, z centrali)
  konsola: "sap/out/konsola",  // zdalna konsola: kopia Serial z centrali (bez retained)
  wiz: "sap/out/wiz",          // v4.0: konfiguracja linii/wyjsc + stany na zywo (retained) - wizualizacja
};
const TOPIC_DSO_IN = "sap/in/dso";   // polecenia panelu DSO -> centrala (tylko przez ten worker)

// --- Role ---
const ROLES = { operator: 1, serwis: 2, admin: 3 };
const ROLE_NAMES = { operator: "operator", serwis: "serwis", admin: "administrator" };
const FIRST_ADMIN = "igor";          // przy dodaniu kolumny "role" to konto zostaje administratorem
const hasRole = (session, role) => (ROLES[session.role] || 0) >= ROLES[role];

// --- Katalog DSO ---
const DSO_KATEGORIE = ["EWAKUACJA", "SYSTEMOWE", "SERWISOWE", "CODZIENNE", "MUZYKA", "INNE"];
const KATEGORIE_NAZWY = { EWAKUACJA: "Alarm ewakuacja", SYSTEMOWE: "Systemowe", SERWISOWE: "Serwisowe", CODZIENNE: "Własne", MUZYKA: "Muzyka", INNE: "Inne" };
// Klasa odtwarzania w centrali (priorytet): 0 = tlo (muzyka - przerywa ja kazdy komunikat), 1 = komunikat,
// 3 = ewakuacja z panelu. (v2.6: pasma priorytetow z v2.5 wycofane - klasa wynika z kategorii.)
const klasaNagrania = (k) => (k.kategoria === "EWAKUACJA" ? 3 : k.kategoria === "MUZYKA" ? 0 : 1);
// Tryb odtwarzania playlisty = przyciski odtwarzacza: +1 bez powtarzania, +2 losowo
const TRYBY_LISTY = { 0: "po kolei, w pętli", 1: "po kolei, raz", 2: "losowo, w pętli", 3: "losowo, raz" };
const SORT_LISTY = { 0: "kolejność własna", 1: "nazwa", 2: "numer", 3: "data dodania" };
const LISTA_MAX = 16;
const utwory = (n) => `${n} ${n === 1 ? "utwór" : n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 10 || n % 100 >= 20) ? "utwory" : "utworów"}`;
// Nagrania z centrali (Tresci.rtf): numer pliku = (jezyk*2 + glos)*5 + komunikat
const DSO_KATALOG_START = (() => {
  const kom = [
    ["Alarm – ewakuacja", "EWAKUACJA", 3, 1], ["Odwołanie alarmu", "SYSTEMOWE", 3, 1],
    ["Rozpoczęcie testów", "SERWISOWE", 2, 0], ["Zakończenie testów", "SERWISOWE", 2, 0],
    ["Prace serwisowe", "SERWISOWE", 2, 0],
  ];
  const out = [];
  [["PL", "M"], ["PL", "K"], ["EN", "M"], ["EN", "K"]].forEach(([jez, glos], w) =>
    kom.forEach(([nazwa, kat, powt, ostrz], k) => out.push({ nr: w * 5 + k + 1, nazwa, jezyk: jez, glos, kategoria: kat, powt, ostrzezenie: ostrz })));
  return out;
})();
const DSO_SYSTEMOWE_MAX = 20;        // pliki 1-20 uzywa sama centrala - nie mozna ich usunac z katalogu

const VALID_KEY = /^[0-9A-D*#]$/;
const KEY_LABELS = {
  A: "A (POTWIERDŹ)", B: "B (KASOWANIE)", C: "C (COFNIJ)", D: "D (MENU)",
  "#": "# (ENTER)", "*": "* (WYLOGUJ)",
  "2": "2 (GÓRA)", "4": "4 (LEWO)", "6": "6 (PRAWO)", "8": "8 (DÓŁ)",
};

const SESSION_HOURS = 12;
const SESSION_COOKIE = "sap_session";
const PBKDF2_ITERATIONS = 100000;           // maksimum obslugiwane przez Cloudflare Workers
const FAILED_LOGIN_WINDOW_MIN = 15;         // okno liczenia nieudanych prob z jednego IP
const SLOWDOWN_AFTER = 3;                   // od 3. bledu w oknie: opoznienie odpowiedzi...
const MAX_DELAY_MS = 5000;                  // ...rosnace o 1 s, maksymalnie 5 s
const LIVE_FAILED_LIMIT = 10;               // powyzej tylu bledow z IP nie rozsylamy ich na zywo (ochrona limitu brokera)

// ---------------------------------------------------------------------
//  Odpowiedzi
// ---------------------------------------------------------------------
function json(data, status = 200, extraHeaders = {}) {
  return new Response(JSON.stringify(data), {
    status,
    headers: { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store", ...extraHeaders },
  });
}

// ---------------------------------------------------------------------
//  Kryptografia: hasla i tokeny sesji
// ---------------------------------------------------------------------
const enc = new TextEncoder();
const toHex = (buf) => [...new Uint8Array(buf)].map((b) => b.toString(16).padStart(2, "0")).join("");
const fromHex = (hex) => new Uint8Array(hex.match(/../g).map((h) => parseInt(h, 16)));

async function hashPassword(password, saltHex) {
  const key = await crypto.subtle.importKey("raw", enc.encode(password), "PBKDF2", false, ["deriveBits"]);
  const bits = await crypto.subtle.deriveBits(
    { name: "PBKDF2", hash: "SHA-256", salt: fromHex(saltHex), iterations: PBKDF2_ITERATIONS }, key, 256
  );
  return toHex(bits);
}

async function sha256Hex(text) {
  return toHex(await crypto.subtle.digest("SHA-256", enc.encode(text)));
}

// Porownanie w stalym czasie
function safeEqual(a, b) {
  if (typeof a !== "string" || typeof b !== "string" || a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return diff === 0;
}

function getCookie(request, name) {
  const header = request.headers.get("Cookie") || "";
  for (const part of header.split(";")) {
    const [k, ...v] = part.trim().split("=");
    if (k === name) return v.join("=");
  }
  return null;
}

function sessionCookie(token, maxAgeSec) {
  return `${SESSION_COOKIE}=${token}; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=${maxAgeSec}`;
}

// Zwraca zalogowanego uzytkownika albo null
async function getSession(request, env) {
  const token = getCookie(request, SESSION_COOKIE);
  if (!token || !/^[0-9a-f]{64}$/.test(token)) return null;
  const row = await env.DB.prepare(
    `SELECT s.login, s.created_at, s.expires_at, u.role FROM sessions s
     JOIN users u ON u.login = s.login AND u.active = 1
     WHERE s.token_hash = ?`
  ).bind(await sha256Hex(token)).first();
  if (!row || row.expires_at <= new Date().toISOString()) return null;
  return { login: row.login, role: ROLES[row.role] ? row.role : "operator",
           createdAt: row.created_at, expiresAt: row.expires_at, tokenHash: await sha256Hex(token) };
}

// Ochrona przed atakiem CSRF: zadania zmieniajace stan musza pochodzic z tej samej strony
function sameOrigin(request, url) {
  const origin = request.headers.get("Origin");
  return !origin || origin === url.origin;
}

// ---------------------------------------------------------------------
//  Minimalny klient MQTT 3.1.1 (TCP + TLS) - tylko CONNECT / PUBLISH QoS1
//  Worker laczy sie na chwile, publikuje i rozlacza (ok. 0,2-0,5 s).
// ---------------------------------------------------------------------

function encodeLength(n) {
  const out = [];
  do {
    let b = n % 128;
    n = Math.floor(n / 128);
    if (n > 0) b |= 0x80;
    out.push(b);
  } while (n > 0);
  return out;
}

function mqttString(str) {
  const b = enc.encode(str);
  return [b.length >> 8, b.length & 0xff, ...b];
}

function buildConnect(clientId, username, password, keepAlive = 30) {
  // Flagi 0xC2: username + password + clean session
  const body = [...mqttString("MQTT"), 4, 0xc2, keepAlive >> 8, keepAlive & 0xff,
    ...mqttString(clientId), ...mqttString(username), ...mqttString(password)];
  return new Uint8Array([0x10, ...encodeLength(body.length), ...body]);
}

function buildPublishQos1(topic, payload, packetId, retain = false) {
  const body = [...mqttString(topic), packetId >> 8, packetId & 0xff, ...enc.encode(payload)];
  return new Uint8Array([0x32 | (retain ? 1 : 0), ...encodeLength(body.length), ...body]);
}

const DISCONNECT = new Uint8Array([0xe0, 0x00]);

// Czyta z gniazda pelne pakiety MQTT (naglowek + dlugosc + tresc)
function packetReader(reader) {
  let buf = new Uint8Array(0);
  async function fill(n) {
    while (buf.length < n) {
      const { value, done } = await reader.read();
      if (done) throw new Error("Broker zamknal polaczenie");
      const merged = new Uint8Array(buf.length + value.length);
      merged.set(buf);
      merged.set(value, buf.length);
      buf = merged;
    }
  }
  return async function next() {
    await fill(2);
    let len = 0, mult = 1, i = 1, byte;
    do {
      await fill(i + 1);
      byte = buf[i++];
      len += (byte & 0x7f) * mult;
      mult *= 128;
    } while (byte & 0x80);
    await fill(i + len);
    const packet = { type: buf[0] >> 4, body: buf.slice(i, i + len) };
    buf = buf.slice(i + len);
    return packet;
  };
}

function withTimeout(promise, ms, what) {
  let t;
  const timeout = new Promise((_, rej) => { t = setTimeout(() => rej(new Error(`Przekroczono czas: ${what}`)), ms); });
  return Promise.race([promise, timeout]).finally(() => clearTimeout(t));
}

// openSocket - podmienialne w testach; w Cloudflare: TCP + TLS
async function mqttPublish(env, messages, openSocket = defaultSocket) {
  const socket = openSocket(env.MQTT_HOST, 8883);
  const writer = socket.writable.getWriter();
  const reader = socket.readable.getReader();
  const next = packetReader(reader);

  const run = async () => {
    const clientId = "sap-relay-" + crypto.randomUUID().slice(0, 8);
    await writer.write(buildConnect(clientId, env.MQTT_RELAY_USER, env.MQTT_RELAY_PASS));

    const connack = await next();
    if (connack.type !== 2) throw new Error("Brak CONNACK");
    const rc = connack.body[1];
    if (rc !== 0) throw new Error(rc === 4 || rc === 5 ? "Broker odrzucil login przekaznika" : `CONNACK rc=${rc}`);

    let packetId = 1;
    for (const m of messages) {
      const id = packetId++;
      await writer.write(buildPublishQos1(m.topic, m.payload, id, !!m.retain));
      const ack = await next();
      if (ack.type !== 4 || ((ack.body[0] << 8) | ack.body[1]) !== id) throw new Error("Brak PUBACK");
    }
    await writer.write(DISCONNECT);
  };

  try {
    await withTimeout(run(), 6000, "polaczenie z brokerem MQTT");
  } finally {
    try { await writer.close(); } catch {}
    try { socket.close(); } catch {}
  }
}

function defaultSocket(host, port) {
  return connect({ hostname: host, port }, { secureTransport: "on" });
}

// ---------------------------------------------------------------------
//  D1 - tabele (tworza sie same przy pierwszym uzyciu)
// ---------------------------------------------------------------------
let schemaReady = false;
async function ensureSchema(env) {
  if (schemaReady) return;
  await env.DB.batch([
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS audit (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      ts TEXT NOT NULL,
      email TEXT NOT NULL,
      ip TEXT,
      country TEXT,
      action TEXT NOT NULL,
      detail TEXT,
      session_iat INTEGER
    )`),
    env.DB.prepare("CREATE INDEX IF NOT EXISTS idx_audit_ip_action ON audit(ip, action, ts)"),
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS users (
      login TEXT PRIMARY KEY,
      pass_hash TEXT NOT NULL,
      salt TEXT NOT NULL,
      active INTEGER NOT NULL DEFAULT 1,
      role TEXT NOT NULL DEFAULT 'operator',
      created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now'))
    )`),
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS sessions (
      token_hash TEXT PRIMARY KEY,
      login TEXT NOT NULL,
      created_at TEXT NOT NULL,
      expires_at TEXT NOT NULL,
      ip TEXT
    )`),
    // v4.0: wizualizacja - kondygnacje (rzut jako data URL, pomniejszony w przegladarce) i uklad elementow/stref
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS wiz_pietra (
      id INTEGER PRIMARY KEY, nazwa TEXT NOT NULL, plan TEXT, w INTEGER NOT NULL DEFAULT 0, h INTEGER NOT NULL DEFAULT 0,
      elementy TEXT NOT NULL DEFAULT '[]', strefy TEXT NOT NULL DEFAULT '[]', zmieniono TEXT, autor TEXT)`),
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS wiz_ustawienia (klucz TEXT PRIMARY KEY, wartosc TEXT NOT NULL)`),
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS dso_katalog (
      nr INTEGER PRIMARY KEY,
      nazwa TEXT NOT NULL,
      jezyk TEXT NOT NULL DEFAULT '',
      glos TEXT NOT NULL DEFAULT '',
      kategoria TEXT NOT NULL DEFAULT 'CODZIENNE',
      powt INTEGER NOT NULL DEFAULT 2,
      ostrzezenie INTEGER NOT NULL DEFAULT 0,
      aktywny INTEGER NOT NULL DEFAULT 1,
      priorytet INTEGER NOT NULL DEFAULT 1
    )`),
    env.DB.prepare(`CREATE TABLE IF NOT EXISTS dso_playlisty (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      nazwa TEXT NOT NULL,
      pliki TEXT NOT NULL,
      tryb INTEGER NOT NULL DEFAULT 0,
      dodane TEXT NOT NULL DEFAULT '{}',
      sort INTEGER NOT NULL DEFAULT 0
    )`),
  ]);

  // v2.7: autor utworu (muzyka) w katalogu
  const { results: kolK } = await env.DB.prepare("PRAGMA table_info(dso_katalog)").all();
  if (!kolK.some((c) => c.name === "autor")) {
    await env.DB.prepare("ALTER TABLE dso_katalog ADD COLUMN autor TEXT NOT NULL DEFAULT ''").run();
  }
  // v2.6: playlisty z v2.5 - data dodania utworow i sortowanie
  const { results: kolPl } = await env.DB.prepare("PRAGMA table_info(dso_playlisty)").all();
  if (!kolPl.some((c) => c.name === "sort")) {
    await env.DB.batch([
      env.DB.prepare("ALTER TABLE dso_playlisty ADD COLUMN dodane TEXT NOT NULL DEFAULT '{}'"),
      env.DB.prepare("ALTER TABLE dso_playlisty ADD COLUMN sort INTEGER NOT NULL DEFAULT 0"),
    ]);
  }
  // v2.5: kolumna priorytet (od v2.6 nieuzywana, zostaje dla zgodnosci)
  const { results: kolKat } = await env.DB.prepare("PRAGMA table_info(dso_katalog)").all();
  if (!kolKat.some((c) => c.name === "priorytet")) {
    await env.DB.batch([
      env.DB.prepare("ALTER TABLE dso_katalog ADD COLUMN priorytet INTEGER NOT NULL DEFAULT 1"),
      env.DB.prepare("UPDATE dso_katalog SET priorytet = 0 WHERE kategoria = 'MUZYKA'"),
    ]);
  }

  // v2.1: kolumna "role" w istniejacej tabeli kont (jednorazowo)
  const { results: cols } = await env.DB.prepare("PRAGMA table_info(users)").all();
  if (!cols.some((c) => c.name === "role")) {
    await env.DB.batch([
      env.DB.prepare("ALTER TABLE users ADD COLUMN role TEXT NOT NULL DEFAULT 'operator'"),
      env.DB.prepare("UPDATE users SET role = 'admin' WHERE login = ?").bind(FIRST_ADMIN),
    ]);
  }
  // Bez zadnego administratora nikt nie moglby zarzadzac kontami - konto FIRST_ADMIN przejmuje te role
  const { a: admins } = await env.DB.prepare("SELECT COUNT(*) AS a FROM users WHERE role = 'admin' AND active = 1").first();
  if (admins === 0) await env.DB.prepare("UPDATE users SET role = 'admin' WHERE login = ?").bind(FIRST_ADMIN).run();

  // v2.1: katalog DSO - 20 nagran centrali przy pierwszym uruchomieniu
  const { n } = await env.DB.prepare("SELECT COUNT(*) AS n FROM dso_katalog").first();
  if (n === 0) {
    await env.DB.batch(DSO_KATALOG_START.map((k) => env.DB.prepare(
      "INSERT OR IGNORE INTO dso_katalog (nr, nazwa, jezyk, glos, kategoria, powt, ostrzezenie) VALUES (?, ?, ?, ?, ?, ?, ?)"
    ).bind(k.nr, k.nazwa, k.jezyk, k.glos, k.kategoria, k.powt, k.ostrzezenie)));
  }
  schemaReady = true;
}

async function addAudit(env, entry) {
  const r = await env.DB.prepare(
    "INSERT INTO audit (ts, email, ip, country, action, detail) VALUES (?, ?, ?, ?, ?, ?)"
  ).bind(entry.ts, entry.email, entry.ip, entry.country, entry.action, entry.detail).run();
  return r.meta?.last_row_id;
}

const activityMsg = (e) => ({
  topic: TOPICS.activity,
  payload: JSON.stringify({ ts: e.ts, email: e.email, ip: e.ip, action: e.action, detail: e.detail }),
});

// Sol "na pusto" - liczymy hash takze dla nieistniejacego loginu, zeby czas
// odpowiedzi nie zdradzal, czy dany login istnieje
const DUMMY_SALT = "00000000000000000000000000000000";

// ---------------------------------------------------------------------
//  Logowanie
// ---------------------------------------------------------------------
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function handleLogin(request, env, base, ctx) {
  const since = new Date(Date.now() - FAILED_LOGIN_WINDOW_MIN * 60000).toISOString();
  const { n } = await env.DB.prepare(
    "SELECT COUNT(*) AS n FROM audit WHERE ip = ? AND action = 'LOGOWANIE NIEUDANE' AND ts > ?"
  ).bind(base.ip, since).first();

  // Bez blokady - tylko spowolnienie przy seriach bledow z tego samego IP
  if (n >= SLOWDOWN_AFTER - 1) await sleep(Math.min((n - SLOWDOWN_AFTER + 2) * 1000, MAX_DELAY_MS));

  const body = await request.json().catch(() => null);
  const login = String(body?.login ?? "").trim().toLowerCase().slice(0, 64);
  const password = String(body?.password ?? "").slice(0, 200);

  const user = login
    ? await env.DB.prepare("SELECT login, pass_hash, salt FROM users WHERE login = ? AND active = 1").bind(login).first()
    : null;
  const computed = await hashPassword(password, user ? user.salt : DUMMY_SALT);

  if (!user || !safeEqual(computed, user.pass_hash)) {
    const entry = { ...base, email: login || "(pusty)", action: "LOGOWANIE NIEUDANE", detail: "błędny login lub hasło" };
    await addAudit(env, entry);
    if (n < LIVE_FAILED_LIMIT) ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
    return json({ error: "Błędny login lub hasło." }, 401);
  }

  const token = toHex(crypto.getRandomValues(new Uint8Array(32)));
  const now = new Date();
  const expires = new Date(now.getTime() + SESSION_HOURS * 3600000);
  await env.DB.batch([
    env.DB.prepare("DELETE FROM sessions WHERE expires_at <= ?").bind(now.toISOString()),
    env.DB.prepare("INSERT INTO sessions (token_hash, login, created_at, expires_at, ip) VALUES (?, ?, ?, ?, ?)")
      .bind(await sha256Hex(token), user.login, now.toISOString(), expires.toISOString(), base.ip),
  ]);

  const entry = { ...base, email: user.login, action: "LOGOWANIE", detail: `udane logowanie, sesja ${SESSION_HOURS} h` };
  await addAudit(env, entry);
  ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));   // na zywo do otwartych paneli
  return json({ ok: true }, 200, { "Set-Cookie": sessionCookie(token, SESSION_HOURS * 3600) });
}

// ---------------------------------------------------------------------
//  Wspolne: audyt -> polecenie do centrali (komenda bez wpisu w dzienniku nie wyjdzie)
// ---------------------------------------------------------------------
async function auditAndSend(env, entry, buildPayload) {
  const auditId = (await addAudit(env, entry)) || 0;
  try {
    await mqttPublish(env, [
      { topic: TOPIC_DSO_IN, payload: buildPayload(auditId) },
      activityMsg(entry),
    ]);
  } catch (e) {
    if (auditId) {
      await env.DB.prepare("UPDATE audit SET detail = detail || ' — NIE WYSŁANO' WHERE id = ?").bind(auditId).run();
    }
    return json({ error: "Nie udało się wysłać do centrali", detail: e.message }, 502);
  }
  return json({ ok: true, id: auditId });
}

// Pozycja katalogu (formularz i import CSV). Muzyka: autor zamiast jezyka/glosu.
const IMPORT_MAX = 300;
function walidujPozycje(b) {
  if (!b || typeof b !== "object") return { error: "pusty wiersz" };
  const nr = b.nr;
  if (!isInt(nr, 1, 999)) return { error: "numer pliku: 1–999" };
  const nazwa = String(b.nazwa ?? "").trim().replace(/\s+/g, " ").slice(0, 60);
  const autor = String(b.autor ?? "").trim().replace(/\s+/g, " ").slice(0, 60);
  const kategoria = String(b.kategoria ?? "");
  const muzyka = kategoria === "MUZYKA";
  const jezyk = muzyka ? "" : String(b.jezyk ?? "");
  const glos = muzyka ? "" : String(b.glos ?? "");
  const { powt, ostrzezenie, aktywny } = b;
  if (nazwa.length < 2) return { error: "nazwa / tytuł: co najmniej 2 znaki" };
  if (!DSO_KATEGORIE.includes(kategoria)) return { error: "nieznana kategoria" };
  if (!/^([A-Z]{2,3})?$/.test(jezyk) || !["M", "K", ""].includes(glos)) return { error: "język: kod 2–3 liter (PL, EN, IT…) albo brak, głos: M/K/brak" };
  if (!isInt(powt, 0, 9)) return { error: "powtórzenia: 1–5 albo pętla" };
  if (!isInt(ostrzezenie, 0, 1) || !isInt(aktywny, 0, 1)) return { error: "ostrzeżenie / aktywny: tak lub nie" };
  return { nr, nazwa, autor: muzyka ? autor : "", jezyk, glos, kategoria, powt, ostrzezenie, aktywny };
}

// Kolejnosc odtwarzania playlisty wg wybranego sortowania (0 wlasna, 1 nazwa, 2 numer, 3 data dodania)
function posortujPlayliste(pliki, sort, nazwy, dodane) {
  const p = [...pliki];
  if (sort === 1) p.sort((a, b) => String(nazwy.get(a) || "").localeCompare(String(nazwy.get(b) || ""), "pl") || a - b);
  else if (sort === 2) p.sort((a, b) => a - b);
  else if (sort === 3) p.sort((a, b) => { const x = String(dodane[a] || "~"), y = String(dodane[b] || "~"); return (x < y ? -1 : x > y ? 1 : 0) || a - b; });
  return p;
}

const forbidden = (what) => json({ error: "Brak uprawnień", detail: what }, 403);
const isInt = (v, min, max) => Number.isInteger(v) && v >= min && v <= max;
const nr4 = (n) => String(n).padStart(4, "0");
const powtOpis = (p) => (p === 0 ? "w pętli (do STOP)" : `×${p}`);

// ---------------------------------------------------------------------
//  Panel operatora DSO
// ---------------------------------------------------------------------
async function handleDso(request, env, ctx, path, session, user) {
  // --- katalog nagran ---
  if (path === "/api/dso/katalog" && request.method === "GET") {
    const { results } = await env.DB.prepare(
      "SELECT nr, nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny FROM dso_katalog ORDER BY nr"
    ).all();
    return json(results);
  }
  if (path === "/api/dso/playlisty" && request.method === "GET") {
    const { results } = await env.DB.prepare("SELECT id, nazwa, pliki, dodane, sort FROM dso_playlisty ORDER BY nazwa").all();
    return json(results.map((l) => {
      let dodane = {}; try { dodane = JSON.parse(l.dodane || "{}"); } catch {}
      return { id: l.id, nazwa: l.nazwa, pliki: l.pliki ? l.pliki.split(",").map(Number) : [], dodane, sort: l.sort };
    }));
  }
  if (request.method !== "POST") return json({ error: "method" }, 405);
  const body = await request.json().catch(() => null);
  if (!body || typeof body !== "object") return json({ error: "bad request" }, 400);

  // --- import katalogu z pliku CSV (v2.7) ---
  if (path === "/api/dso/katalog/import") {
    if (!hasRole(session, "serwis")) return forbidden("katalog mogą zmieniać serwis i administrator");
    const wiersze = body.wiersze, nadpisz = body.nadpisz === true;
    if (!Array.isArray(wiersze) || wiersze.length < 1 || wiersze.length > IMPORT_MAX) {
      return json({ error: `Plik: od 1 do ${IMPORT_MAX} pozycji` }, 400);
    }
    const { results: ist } = await env.DB.prepare("SELECT nr FROM dso_katalog").all();
    const istnieje = new Set(ist.map((x) => x.nr));
    const bledy = [], dobre = [], widziane = new Set();
    wiersze.forEach((w, i) => {
      const v = walidujPozycje(w);
      const nrTxt = isInt(w?.nr, 0, 9999) ? nr4(w.nr) : "?";
      if (v.error) { bledy.push(`wiersz ${i + 1} (${nrTxt}): ${v.error}`); return; }
      if (v.nr <= DSO_SYSTEMOWE_MAX) { bledy.push(`wiersz ${i + 1} (${nrTxt}): numery 0001–${nr4(DSO_SYSTEMOWE_MAX)} są zarezerwowane dla komunikatów centrali`); return; }
      if (widziane.has(v.nr)) { bledy.push(`wiersz ${i + 1} (${nrTxt}): numer powtórzony w pliku`); return; }
      widziane.add(v.nr);
      if (istnieje.has(v.nr) && !nadpisz) { bledy.push(`wiersz ${i + 1} (${nrTxt}): numer jest już w katalogu (zaznacz „aktualizuj istniejące”)`); return; }
      dobre.push(v);
    });
    if (bledy.length) return json({ error: `Plik zawiera błędy (${bledy.length}) — nic nie zapisano`, bledy }, 400);
    await env.DB.batch(dobre.map((v) => env.DB.prepare(
      `INSERT INTO dso_katalog (nr, nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny, priorytet) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
       ON CONFLICT(nr) DO UPDATE SET nazwa = excluded.nazwa, autor = excluded.autor, jezyk = excluded.jezyk, glos = excluded.glos,
         kategoria = excluded.kategoria, powt = excluded.powt, ostrzezenie = excluded.ostrzezenie, aktywny = excluded.aktywny`
    ).bind(v.nr, v.nazwa, v.autor, v.jezyk, v.glos, v.kategoria, v.powt, v.ostrzezenie, v.aktywny, v.kategoria === "MUZYKA" ? 0 : 1)));
    const nowe = dobre.filter((v) => !istnieje.has(v.nr)).length;
    const entry = { ...user, action: "DSO KATALOG", detail: `import z pliku: dodano ${nowe}, zaktualizowano ${dobre.length - nowe}` };
    await addAudit(env, entry);
    ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
    return json({ ok: true, dodano: nowe, zaktualizowano: dobre.length - nowe });
  }

  if (path === "/api/dso/katalog") {
    if (!hasRole(session, "serwis")) return forbidden("katalog mogą zmieniać serwis i administrator");
    const nr = body.nr;
    if (!isInt(nr, 1, 999)) return json({ error: "Numer pliku: 1–999" }, 400);

    if (body.usun === true) {
      if (nr <= DSO_SYSTEMOWE_MAX) return json({ error: `Plików 1–${DSO_SYSTEMOWE_MAX} używa centrala — można je tylko wyłączyć` }, 400);
      const old = await env.DB.prepare("SELECT nazwa FROM dso_katalog WHERE nr = ?").bind(nr).first();
      if (!old) return json({ error: "Brak takiej pozycji" }, 404);
      await env.DB.prepare("DELETE FROM dso_katalog WHERE nr = ?").bind(nr).run();
      const entry = { ...user, action: "DSO KATALOG", detail: `usunięto ${nr4(nr)} „${old.nazwa}”` };
      await addAudit(env, entry);
      ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
      return json({ ok: true });
    }

    const v = walidujPozycje(body);
    if (v.error) return json({ error: v.error }, 400);
    const { nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny } = v;

    // Zmiana numeru (np. plik przeniesiony na karcie SD): nowy numer wolny, oba > 0020; playlisty poprawiane
    if (body.nowyNr !== undefined && body.nowyNr !== nr) {
      const nowy = body.nowyNr;
      if (!isInt(nowy, 1, 999)) return json({ error: "Numer pliku: 1–999" }, 400);
      if (nr <= DSO_SYSTEMOWE_MAX || nowy <= DSO_SYSTEMOWE_MAX) return json({ error: `Numery 0001–${nr4(DSO_SYSTEMOWE_MAX)} są zarezerwowane dla komunikatów centrali` }, 400);
      if (!(await env.DB.prepare("SELECT nr FROM dso_katalog WHERE nr = ?").bind(nr).first())) return json({ error: "Brak takiej pozycji" }, 404);
      if (await env.DB.prepare("SELECT nr FROM dso_katalog WHERE nr = ?").bind(nowy).first()) return json({ error: `Numer ${nr4(nowy)} jest już zajęty` }, 409);
      const { results: pl } = await env.DB.prepare("SELECT id, pliki, dodane FROM dso_playlisty").all();
      const zmiany = [env.DB.prepare(
        `UPDATE dso_katalog SET nr = ?, nazwa = ?, autor = ?, jezyk = ?, glos = ?, kategoria = ?, powt = ?, ostrzezenie = ?, aktywny = ? WHERE nr = ?`
      ).bind(nowy, nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny, nr)];
      for (const l of pl) {
        const pliki = l.pliki ? l.pliki.split(",").map(Number) : [];
        if (!pliki.includes(nr)) continue;
        let dodane = {}; try { dodane = JSON.parse(l.dodane || "{}"); } catch {}
        if (dodane[nr]) { dodane[nowy] = dodane[nr]; delete dodane[nr]; }
        zmiany.push(env.DB.prepare("UPDATE dso_playlisty SET pliki = ?, dodane = ? WHERE id = ?")
          .bind(pliki.map((n) => (n === nr ? nowy : n)).join(","), JSON.stringify(dodane), l.id));
      }
      await env.DB.batch(zmiany);
      const entry = { ...user, action: "DSO KATALOG", detail: `zmiana numeru ${nr4(nr)} → ${nr4(nowy)} „${nazwa}”` };
      await addAudit(env, entry);
      ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
      return json({ ok: true });
    }

    const old = await env.DB.prepare("SELECT * FROM dso_katalog WHERE nr = ?").bind(nr).first();
    const admin = hasRole(session, "admin");
    // Nagrania 1-20 (uzywa ich centrala): serwis zmienia tylko nazwe i domyslne powtorzenia
    if (!admin && nr <= DSO_SYSTEMOWE_MAX && old &&
        (old.kategoria !== kategoria || old.ostrzezenie !== ostrzezenie || old.aktywny !== aktywny || old.jezyk !== jezyk || old.glos !== glos)) {
      return forbidden(`w nagraniach 1–${DSO_SYSTEMOWE_MAX} kategorię, język, głos, ostrzeżenie i włączenie zmienia tylko administrator`);
    }
    await env.DB.prepare(
      `INSERT INTO dso_katalog (nr, nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny, priorytet) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
       ON CONFLICT(nr) DO UPDATE SET nazwa = excluded.nazwa, autor = excluded.autor, jezyk = excluded.jezyk, glos = excluded.glos,
         kategoria = excluded.kategoria, powt = excluded.powt, ostrzezenie = excluded.ostrzezenie, aktywny = excluded.aktywny`
    ).bind(nr, nazwa, autor, jezyk, glos, kategoria, powt, ostrzezenie, aktywny, kategoria === "MUZYKA" ? 0 : 1).run();
    const entry = { ...user, action: "DSO KATALOG",
      detail: `${old ? "zmieniono" : "dodano"} ${nr4(nr)} „${nazwa}” (${KATEGORIE_NAZWY[kategoria]}${aktywny ? "" : ", wyłączony"})` };
    await addAudit(env, entry);
    ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
    return json({ ok: true });
  }

  // --- komunikat reczny / odsluch testowy ---
  if (path === "/api/dso/play") {
    const odsluch = body.odsluch === true;
    if (odsluch && !hasRole(session, "serwis")) return forbidden("odsłuch testowy: serwis i administrator");
    const nr = body.nr;
    const nr2 = odsluch || body.nr2 === undefined || body.nr2 === 0 ? 0 : body.nr2;
    let powt = odsluch ? 1 : body.powt;
    if (!isInt(nr, 1, 999) || !isInt(powt, 0, 9) || !isInt(nr2, 0, 999) || nr2 === nr) return json({ error: "bad request" }, 400);
    if (body.potwierdzone !== true) return json({ error: "Komunikat wymaga potwierdzenia" }, 400);
    const k = await env.DB.prepare("SELECT nazwa, kategoria, aktywny, ostrzezenie FROM dso_katalog WHERE nr = ?").bind(nr).first();
    if (!k) return json({ error: "Brak nagrania w katalogu" }, 404);
    if (!k.aktywny && !odsluch) return json({ error: "Nagranie jest wyłączone w katalogu" }, 400);
    if (k.ostrzezenie && !odsluch && body.potwierdzoneOstrzezenie !== true) {
      return json({ error: "Ten komunikat wymaga dodatkowego potwierdzenia" }, 400);
    }
    if (nr2 && !(await env.DB.prepare("SELECT nr FROM dso_katalog WHERE nr = ?").bind(nr2).first())) {
      return json({ error: "Brak drugiego nagrania pary w katalogu" }, 404);
    }
    const klasa = odsluch ? 1 : klasaNagrania(k);
    // Ewakuacja: operator uruchamia ja w petli (do STOP / alarmu centrali); powtorzenia - serwis i admin
    if (klasa === 3 && !hasRole(session, "serwis")) powt = 0;
    const entry = {
      ...user,
      action: odsluch ? "DSO ODSŁUCH" : "DSO KOMUNIKAT",
      detail: `${nr4(nr)}${nr2 ? " + " + nr4(nr2) : ""} „${k.nazwa}” ${odsluch ? "×1 (odsłuch testowy)" : powtOpis(powt)}`,
    };
    return auditAndSend(env, entry, (id) => `PLAY;${id};${nr};${powt};${nr2};${klasa};${session.login}`);
  }

  // --- playlisty muzyki (v2.6: uklada kazda rola) ---
  if (path === "/api/dso/playlisty") {
    if (body.usun === true) {
      const old = await env.DB.prepare("SELECT nazwa FROM dso_playlisty WHERE id = ?").bind(body.id ?? -1).first();
      if (!old) return json({ error: "Brak takiej playlisty" }, 404);
      await env.DB.prepare("DELETE FROM dso_playlisty WHERE id = ?").bind(body.id).run();
      const entry = { ...user, action: "DSO PLAYLISTA", detail: `usunięto „${old.nazwa}”` };
      await addAudit(env, entry);
      ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
      return json({ ok: true });
    }
    const nazwa = String(body.nazwa ?? "").trim().replace(/\s+/g, " ").slice(0, 40);
    const pliki = body.pliki, sort = body.sort ?? 0;
    if (nazwa.length < 2) return json({ error: "Nazwa playlisty: co najmniej 2 znaki" }, 400);
    if (!Array.isArray(pliki) || pliki.length > LISTA_MAX || !pliki.every((n) => isInt(n, 1, 999))) {
      return json({ error: `Playlista: do ${LISTA_MAX} utworów` }, 400);
    }
    if (new Set(pliki).size !== pliki.length) return json({ error: "Ten sam utwór nie może być na playliście dwa razy" }, 400);
    if (!isInt(sort, 0, 3)) return json({ error: "bad request" }, 400);
    const { results: muz } = await env.DB.prepare("SELECT nr FROM dso_katalog WHERE kategoria = 'MUZYKA'").all();
    const muzSet = new Set(muz.map((x) => x.nr));
    const obce = pliki.filter((n) => !muzSet.has(n));
    if (obce.length) return json({ error: `Do playlisty tylko nagrania z kategorii Muzyka (nie: ${obce.map(nr4).join(", ")})` }, 400);
    let id = body.id, stare = {};
    if (id !== undefined) {
      const row = await env.DB.prepare("SELECT dodane FROM dso_playlisty WHERE id = ?").bind(id).first();
      if (!row) return json({ error: "Brak takiej playlisty" }, 404);
      try { stare = JSON.parse(row.dodane || "{}"); } catch { stare = {}; }
    }
    // data dodania utworu do playlisty: zostaje dla utworow, ktore juz byly; nowe - teraz
    const dodane = Object.fromEntries(pliki.map((n) => [n, stare[n] || new Date().toISOString()]));
    if (id !== undefined) {
      await env.DB.prepare("UPDATE dso_playlisty SET nazwa = ?, pliki = ?, dodane = ?, sort = ? WHERE id = ?")
        .bind(nazwa, pliki.join(","), JSON.stringify(dodane), sort, id).run();
    } else {
      id = (await env.DB.prepare("INSERT INTO dso_playlisty (nazwa, pliki, dodane, sort) VALUES (?, ?, ?, ?)")
        .bind(nazwa, pliki.join(","), JSON.stringify(dodane), sort).run()).meta?.last_row_id;
    }
    const entry = { ...user, action: "DSO PLAYLISTA",
      detail: `${body.id !== undefined ? "zmieniono" : "dodano"} „${nazwa}” (${utwory(pliki.length)}, ${SORT_LISTY[sort]})` };
    await addAudit(env, entry);
    ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
    return json({ ok: true, id });
  }

  if (path === "/api/dso/playlista") {
    const l = await env.DB.prepare("SELECT nazwa, pliki, dodane, sort FROM dso_playlisty WHERE id = ?").bind(body.id ?? -1).first();
    if (!l) return json({ error: "Brak takiej playlisty" }, 404);
    const tryb = body.tryb ?? 0;
    if (!isInt(tryb, 0, 3)) return json({ error: "bad request" }, 400);
    const { results: akt } = await env.DB.prepare("SELECT nr, nazwa FROM dso_katalog WHERE kategoria = 'MUZYKA' AND aktywny = 1").all();
    const nazwy = new Map(akt.map((x) => [x.nr, x.nazwa]));
    let dodane = {}; try { dodane = JSON.parse(l.dodane || "{}"); } catch {}
    const pliki = posortujPlayliste(l.pliki ? l.pliki.split(",").map(Number) : [], l.sort, nazwy, dodane)
      .filter((n) => nazwy.has(n)).slice(0, LISTA_MAX);
    if (!pliki.length) return json({ error: "Playlista nie ma aktywnych utworów" }, 400);
    const entry = { ...user, action: "DSO MUZYKA", detail: `playlista „${l.nazwa}” — ${utwory(pliki.length)}, ${TRYBY_LISTY[tryb]}` };
    return auditAndSend(env, entry, (id) => `LISTA;${id};${tryb};${pliki.join(",")};${session.login}`);
  }

  // --- odtwarzacz muzyki: pauza / wznow / poprzedni / nastepny / losowo-powtarzanie ---
  if (path === "/api/dso/muzyka" || path === "/api/dso/next") {
    const akcja = path === "/api/dso/next" ? "nastepny" : body.akcja;
    const POL = { pauza: ["PAUSE", "pauza"], wznow: ["RESUME", "wznowienie"], poprzedni: ["PREV", "poprzedni utwór"],
                  nastepny: ["NEXT", "następny utwór"], tryb: ["MODE", ""] };
    if (!POL[akcja]) return json({ error: "bad request" }, 400);
    if (akcja === "tryb" && !isInt(body.tryb, 0, 3)) return json({ error: "bad request" }, 400);
    const [cmd, opis] = POL[akcja];
    const entry = { ...user, action: "DSO MUZYKA", detail: akcja === "tryb" ? `tryb: ${TRYBY_LISTY[body.tryb]}` : opis };
    return auditAndSend(env, entry, (id) => akcja === "tryb" ? `MODE;${id};${body.tryb};${session.login}` : `${cmd};${id};${session.login}`);
  }

  if (path === "/api/dso/stop") {
    // admin zatrzymuje kazdy komunikat (takze alarm, odwolanie, TEST DSO); pozostali - tylko uruchomione z panelu
    const admin = hasRole(session, "admin");
    const entry = { ...user, action: "DSO STOP", detail: admin ? "zatrzymanie odtwarzania (administrator — także komunikatów systemowych)" : "zatrzymanie komunikatu z panelu" };
    return auditAndSend(env, entry, (id) => admin ? `STOP;${id};1;${session.login}` : `STOP;${id};${session.login}`);
  }

  if (path === "/api/dso/ustawienia") {
    if (body.vol !== undefined) {
      // trzy glosnosci: muzyka - kazda rola, komunikaty - serwis i admin, alarm - tylko admin (bez dolnej granicy)
      const R = { muzyka: [0, "operator", "muzyki"], komunikaty: [1, "serwis", "komunikatów"], alarm: [2, "admin", "alarmu"] }[body.rodzaj ?? "komunikaty"];
      if (!R) return json({ error: "bad request" }, 400);
      if (!hasRole(session, R[1])) return forbidden(`głośność ${R[2]}: ${R[1] === "admin" ? "administrator" : "serwis i administrator"}`);
      if (!isInt(body.vol, 0, 30)) return json({ error: "Głośność: 0–30" }, 400);
      const entry = { ...user, action: "DSO USTAWIENIA", detail: `głośność ${R[2]} ${body.vol}/30` };
      return auditAndSend(env, entry, (id) => `VOL;${id};${R[0]};${body.vol};${session.login}`);
    }
    if (!hasRole(session, "serwis")) return forbidden("ustawienia DSO: serwis i administrator");
    const jez = { PL: 0, EN: 1, "PL+EN": 2 }[body.jezyk] ?? -1;
    const glos = body.glos === "K" ? 1 : body.glos === "M" ? 0 : -1;
    if (jez < 0 || glos < 0) return json({ error: "bad request" }, 400);
    const entry = { ...user, action: "DSO USTAWIENIA",
      detail: `wersja komunikatów: ${body.jezyk}, głos ${glos ? "kobiecy" : "męski"}` };
    return auditAndSend(env, entry, (id) => `WER;${id};${jez};${glos};${session.login}`);
  }

  return json({ error: "not found" }, 404);
}

// ---------------------------------------------------------------------
//  Konta i role (tylko administrator)
// ---------------------------------------------------------------------
async function handleUsers(request, env, ctx, session, user) {
  if (!hasRole(session, "admin")) return forbidden("zarządzanie kontami: administrator");

  if (request.method === "GET") {
    const { results } = await env.DB.prepare(
      `SELECT u.login, u.role, u.active, u.created_at,
              (SELECT MAX(ts) FROM audit a WHERE a.email = u.login AND a.action = 'LOGOWANIE') AS last_login
       FROM users u ORDER BY u.login`
    ).all();
    return json(results);
  }
  if (request.method !== "POST") return json({ error: "method" }, 405);

  const body = await request.json().catch(() => null);
  const login = String(body?.login ?? "").trim().toLowerCase();
  if (!/^[a-z0-9._-]{2,64}$/.test(login)) return json({ error: "Login: 2–64 znaki a-z, 0-9, kropka, myślnik, podkreślnik" }, 400);
  const akcja = body?.akcja;
  const target = await env.DB.prepare("SELECT login, role, active FROM users WHERE login = ?").bind(login).first();

  // Zawsze musi zostac co najmniej jeden aktywny administrator
  const adminsLeftWithout = async () => (await env.DB.prepare(
    "SELECT COUNT(*) AS n FROM users WHERE role = 'admin' AND active = 1 AND login <> ?"
  ).bind(login).first()).n;

  let detail;
  if (akcja === "utworz" || akcja === "haslo") {
    const haslo = String(body?.haslo ?? "");
    if (haslo.length < 8 || haslo.length > 200) return json({ error: "Hasło: 8–200 znaków" }, 400);
    const salt = toHex(crypto.getRandomValues(new Uint8Array(16)));
    const hash = await hashPassword(haslo, salt);
    if (akcja === "utworz") {
      if (target) return json({ error: "Takie konto już istnieje" }, 409);
      const rola = ROLES[body?.rola] ? body.rola : "operator";
      await env.DB.prepare("INSERT INTO users (login, pass_hash, salt, role) VALUES (?, ?, ?, ?)").bind(login, hash, salt, rola).run();
      detail = `nowe konto ${login} (${ROLE_NAMES[rola]})`;
    } else {
      if (!target) return json({ error: "Brak konta" }, 404);
      await env.DB.batch([
        env.DB.prepare("UPDATE users SET pass_hash = ?, salt = ? WHERE login = ?").bind(hash, salt, login),
        // inne zalogowane urzadzenia tego konta musza sie zalogowac nowym haslem
        env.DB.prepare("DELETE FROM sessions WHERE login = ? AND token_hash <> ?").bind(login, session.tokenHash),
      ]);
      detail = `zmiana hasła konta ${login}`;
    }
  } else if (akcja === "rola") {
    if (!target) return json({ error: "Brak konta" }, 404);
    const rola = body?.rola;
    if (!ROLES[rola]) return json({ error: "Nieznana rola" }, 400);
    if (target.role === "admin" && rola !== "admin" && (await adminsLeftWithout()) === 0) {
      return json({ error: "To jedyny aktywny administrator — najpierw nadaj tę rolę komuś innemu" }, 400);
    }
    await env.DB.prepare("UPDATE users SET role = ? WHERE login = ?").bind(rola, login).run();
    detail = `rola konta ${login}: ${ROLE_NAMES[target.role] || target.role} → ${ROLE_NAMES[rola]}`;
  } else if (akcja === "aktywny") {
    if (!target) return json({ error: "Brak konta" }, 404);
    const aktywny = body?.aktywny === true ? 1 : 0;
    if (!aktywny && login === session.login) return json({ error: "Nie można zablokować własnego konta" }, 400);
    if (!aktywny && target.role === "admin" && (await adminsLeftWithout()) === 0) {
      return json({ error: "To jedyny aktywny administrator" }, 400);
    }
    const stmts = [env.DB.prepare("UPDATE users SET active = ? WHERE login = ?").bind(aktywny, login)];
    if (!aktywny) stmts.push(env.DB.prepare("DELETE FROM sessions WHERE login = ?").bind(login));   // natychmiastowe wylogowanie
    await env.DB.batch(stmts);
    detail = `${aktywny ? "odblokowano" : "zablokowano"} konto ${login}`;
  } else {
    return json({ error: "Nieznana akcja" }, 400);
  }

  const entry = { ...user, action: "KONTA", detail };
  await addAudit(env, entry);
  ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
  return json({ ok: true });
}

// ---------------------------------------------------------------------
//  v4.0: WIZUALIZACJA (rzut budynku, strefy, rozmieszczenie elementow)
//  Odczyt: kazdy zalogowany. Zmiany: serwis i administrator.
// ---------------------------------------------------------------------
const WIZ_PIETRA = 2;
const WIZ_PLAN_MAX = 1500000;        // znaki data URL (D1: wiersz do 2 MB)
const okWsp = (v) => typeof v === "number" && isFinite(v) && v >= 0 && v <= 1;

function walidujUklad(b) {
  if (!Array.isArray(b.elementy) || b.elementy.length > 400) return "elementy";
  for (const e of b.elementy) {
    if (!e || typeof e.id !== "string" || !/^(L[1-8]\.\d{1,2}|W1|W2|PK4|G\d{1,2}|CSP)$/.test(e.id) || !okWsp(e.x) || !okWsp(e.y)) return "element " + (e && e.id);
  }
  if (!Array.isArray(b.strefy) || b.strefy.length > 60) return "strefy";
  for (const z of b.strefy) {
    if (!z || !Number.isInteger(z.s) || z.s < 1 || z.s > 99) return "numer strefy";
    if (!Array.isArray(z.pkt) || z.pkt.length < 3 || z.pkt.length > 60) return "punkty strefy";
    for (const p of z.pkt) if (!Array.isArray(p) || p.length !== 2 || !okWsp(p[0]) || !okWsp(p[1])) return "punkt strefy";
  }
  return null;
}

async function handleWiz(request, env, ctx, path, session, user) {
  if (path === "/api/wiz" && request.method === "GET") {
    const { results } = await env.DB.prepare("SELECT id, nazwa, w, h, (plan IS NOT NULL) AS ma_plan, elementy, strefy, zmieniono, autor FROM wiz_pietra ORDER BY id").all();
    const pietra = [];
    for (let id = 1; id <= WIZ_PIETRA; id++) {
      const r = results.find((x) => x.id === id);
      pietra.push(r ? { id, nazwa: r.nazwa, w: r.w, h: r.h, maPlan: !!r.ma_plan, elementy: JSON.parse(r.elementy || "[]"),
                        strefy: JSON.parse(r.strefy || "[]"), zmieniono: r.zmieniono, autor: r.autor }
                     : { id, nazwa: id === 1 ? "PARTER" : "I PIĘTRO", w: 0, h: 0, maPlan: false, elementy: [], strefy: [] });
    }
    const g = await env.DB.prepare("SELECT wartosc FROM wiz_ustawienia WHERE klucz = 'glosniki'").first();
    return json({ pietra, glosniki: g ? Number(g.wartosc) : 2, edycja: hasRole(session, "serwis") });
  }
  if (path === "/api/wiz/plan" && request.method === "GET") {
    const id = Number(new URL(request.url).searchParams.get("p"));
    const r = await env.DB.prepare("SELECT plan FROM wiz_pietra WHERE id = ?").bind(id).first();
    return json({ plan: r?.plan || null }, 200, { "Cache-Control": "private, max-age=60" });
  }
  if (request.method !== "POST") return json({ error: "method" }, 405);
  if (!hasRole(session, "serwis")) return json({ error: "Edycja wizualizacji: tylko serwis i administrator" }, 403);
  const body = await request.json().catch(() => null);
  if (path === "/api/wiz/glosniki") {                    // liczba glosnikow DSO w obiekcie (symbole G1..Gn)
    const n = Number(body?.n);
    if (!Number.isInteger(n) || n < 0 || n > 32) return json({ error: "Liczba głośników: 0–32" }, 400);
    await env.DB.prepare("INSERT INTO wiz_ustawienia (klucz, wartosc) VALUES ('glosniki', ?) ON CONFLICT(klucz) DO UPDATE SET wartosc = excluded.wartosc").bind(String(n)).run();
    const entry = { ...user, action: "WIZUALIZACJA", detail: `liczba głośników DSO: ${n}` };
    await addAudit(env, entry);
    ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
    return json({ ok: true });
  }
  const id = Number(body?.pietro);
  if (!Number.isInteger(id) || id < 1 || id > WIZ_PIETRA) return json({ error: "kondygnacja" }, 400);
  const teraz = new Date().toISOString();
  const domyslna = id === 1 ? "PARTER" : "I PIĘTRO";
  await env.DB.prepare("INSERT OR IGNORE INTO wiz_pietra (id, nazwa) VALUES (?, ?)").bind(id, domyslna).run();
  let detail;

  if (path === "/api/wiz/plan") {
    const plan = body.plan;
    if (plan === null) {
      await env.DB.prepare("UPDATE wiz_pietra SET plan = NULL, w = 0, h = 0, zmieniono = ?, autor = ? WHERE id = ?").bind(teraz, session.login, id).run();
      detail = `usunięto rzut kondygnacji ${id}`;
    } else {
      if (typeof plan !== "string" || !/^data:image\/(jpeg|png|webp);base64,[A-Za-z0-9+/=]+$/.test(plan)) return json({ error: "Niepoprawny obraz" }, 400);
      if (plan.length > WIZ_PLAN_MAX) return json({ error: "Rzut za duży (po pomniejszeniu nadal ponad 1,5 MB)" }, 413);
      const w = Number(body.w), h = Number(body.h);
      if (!Number.isInteger(w) || !Number.isInteger(h) || w < 50 || h < 50 || w > 5000 || h > 5000) return json({ error: "wymiary" }, 400);
      await env.DB.prepare("UPDATE wiz_pietra SET plan = ?, w = ?, h = ?, zmieniono = ?, autor = ? WHERE id = ?").bind(plan, w, h, teraz, session.login, id).run();
      detail = `wgrano rzut kondygnacji ${id} (${w}×${h}, ${Math.round(plan.length / 1024)} kB)`;
    }
  } else if (path === "/api/wiz/nazwa") {
    const nazwa = String(body.nazwa || "").trim().slice(0, 30);
    if (!nazwa) return json({ error: "nazwa" }, 400);
    await env.DB.prepare("UPDATE wiz_pietra SET nazwa = ?, zmieniono = ?, autor = ? WHERE id = ?").bind(nazwa, teraz, session.login, id).run();
    detail = `kondygnacja ${id}: nazwa „${nazwa}”`;
  } else if (path === "/api/wiz/uklad") {
    const blad = walidujUklad(body);
    if (blad) return json({ error: "Niepoprawny układ: " + blad }, 400);
    const el = body.elementy.map((e) => ({ id: e.id, x: +e.x.toFixed(4), y: +e.y.toFixed(4) }));
    const st = body.strefy.map((z) => ({ s: z.s, pkt: z.pkt.map((p) => [+p[0].toFixed(4), +p[1].toFixed(4)]) }));
    await env.DB.prepare("UPDATE wiz_pietra SET elementy = ?, strefy = ?, zmieniono = ?, autor = ? WHERE id = ?")
      .bind(JSON.stringify(el), JSON.stringify(st), teraz, session.login, id).run();
    detail = `kondygnacja ${id}: zapisano układ (${el.length} elem., ${st.length} stref)`;
  } else return json({ error: "not found" }, 404);

  const entry = { ...user, action: "WIZUALIZACJA", detail };
  await addAudit(env, entry);
  ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
  return json({ ok: true, zmieniono: teraz });
}

// ---------------------------------------------------------------------
//  Router
// ---------------------------------------------------------------------
export default {
  async fetch(request, env, ctx) {
    const url = new URL(request.url);
    const path = url.pathname;
    const isLoginPage = path === "/login" || path === "/login.html";

    const base = {
      ts: new Date().toISOString(),
      ip: request.headers.get("CF-Connecting-IP") || "?",
      country: request.cf?.country || "",
    };

    try {
      await ensureSchema(env);

      // --- Logowanie (jedyne API dostepne bez sesji) ---
      if (path === "/api/login") {
        if (request.method !== "POST") return json({ error: "method" }, 405);
        if (!sameOrigin(request, url)) return json({ error: "forbidden" }, 403);
        return await handleLogin(request, env, base, ctx);
      }

      // --- Strona logowania jest publiczna ---
      if (isLoginPage) return env.ASSETS.fetch(request);

      const session = await getSession(request, env);

      // --- Bez sesji: strona -> przekierowanie na logowanie, API -> 401 ---
      if (!session) {
        if (!path.startsWith("/api/")) return Response.redirect(new URL("/login", url).toString(), 302);
        return json({ error: "unauthorized" }, 401);
      }

      // --- Panel i jego pliki (strona kont tylko dla administratora) ---
      if (!path.startsWith("/api/")) {
        if ((path === "/konta" || path === "/konta.html") && !hasRole(session, "admin")) {
          return Response.redirect(new URL("/", url).toString(), 302);
        }
        if ((path === "/konsola" || path === "/konsola.html" || path === "/diagnostyka" || path === "/diagnostyka.html") && !hasRole(session, "serwis")) {
          return Response.redirect(new URL("/", url).toString(), 302);
        }
        return env.ASSETS.fetch(request);
      }

      if (request.method === "POST" && !sameOrigin(request, url)) return json({ error: "forbidden" }, 403);
      const user = { ...base, email: session.login };

      // --- Wylogowanie ---
      if (request.method === "POST" && path === "/api/logout") {
        await env.DB.prepare("DELETE FROM sessions WHERE token_hash = ?").bind(session.tokenHash).run();
        const entry = { ...user, action: "WYLOGOWANIE", detail: "ręczne wylogowanie" };
        await addAudit(env, entry);
        ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
        return json({ ok: true }, 200, { "Set-Cookie": sessionCookie("", 0) });
      }

      // --- Sprawdzenie sesji przez otwarte karty (co 60 s, bez audytu) ---
      if (request.method === "GET" && path === "/api/session") {
        return json({ ok: true, expires: session.expiresAt });
      }

      // --- Konfiguracja panelu + rejestracja wejscia ---
      if (request.method === "GET" && path === "/api/config") {
        const strona = { dso: "otwarcie panelu DSO", konta: "otwarcie strony kont", konsola: "otwarcie konsoli", diagnostyka: "otwarcie diagnostyki", wizualizacja: "otwarcie wizualizacji" }[url.searchParams.get("strona")] || "otwarcie panelu";
        const entry = { ...user, action: "PANEL", detail: strona };
        await addAudit(env, entry);
        // Powiadomienie innych operatorow w tle (nie spowalnia ladowania strony)
        ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));

        return json({
          user: { email: session.login, role: session.role, roleName: ROLE_NAMES[session.role],
                  ip: base.ip, country: base.country, sessionExpires: session.expiresAt },
          mqtt: { host: env.MQTT_HOST, port: Number(env.MQTT_WS_PORT || 8084), path: "/mqtt",
                  username: env.MQTT_WEB_USER, password: env.MQTT_WEB_PASS },
          topics: TOPICS,
        });
      }

      // --- Klawisz z wirtualnej klawiatury ---
      if (request.method === "POST" && path === "/api/key") {
        const body = await request.json().catch(() => null);
        const key = body && typeof body.key === "string" ? body.key : "";
        if (!VALID_KEY.test(key)) return json({ error: "niedozwolony klawisz" }, 400);

        // Cyfr wpisywanych jako haslo NIE zapisujemy w dzienniku
        const isDigit = /^[0-9]$/.test(key);
        const detail = body.masked && isDigit ? "cyfra hasła (ukryta)" : (KEY_LABELS[key] || key);
        const entry = { ...user, action: "KLAWISZ", detail };

        // 1) najpierw audyt - komenda bez wpisu w dzienniku nie wyjdzie do centrali
        const auditId = await addAudit(env, entry);
        // 2) potem przekazanie do centrali + powiadomienie operatorow
        try {
          await mqttPublish(env, [
            { topic: TOPICS.control, payload: "KEY:" + key },
            activityMsg(entry),
          ]);
        } catch (e) {
          if (auditId) {
            await env.DB.prepare("UPDATE audit SET detail = detail || ' — NIE WYSŁANO' WHERE id = ?")
              .bind(auditId).run();
          }
          return json({ error: "Nie udalo sie wyslac do centrali", detail: e.message }, 502);
        }
        return json({ ok: true });
      }

      // --- Przyjecie alarmu na stanowisku (wyciszenie TYLKO przegladarki) ---
      if (request.method === "POST" && path === "/api/ack") {
        const ACK_NAMES = { fire: "POŻAR", verification: "WERYFIKACJA (T2)", prealarm: "ALARM WSTĘPNY (T1)",
                            offline: "BRAK ŁĄCZNOŚCI", fault: "AWARIA" };
        const body = await request.json().catch(() => null);
        const name = ACK_NAMES[body?.condition];
        const sec = Number(body?.reactionSec);
        if (!name || !Number.isInteger(sec) || sec < 0 || sec > 86400) return json({ error: "bad request" }, 400);
        const how = body.kind === "confirm" ? "potwierdzono na stanowisku" : "stanowisko wyciszone";
        const entry = { ...user, action: "ALARM PRZYJĘTY", detail: `${name} — ${how} po ${sec} s` };
        await addAudit(env, entry);
        ctx.waitUntil(mqttPublish(env, [activityMsg(entry)]).catch(() => {}));
        return json({ ok: true });
      }

      // --- Pamiec zdarzen centrali ---
      if (request.method === "GET" && path === "/api/logs") {
        // v2.11: kolejne strony starszych wpisow (?przed=<id najstarszego wczytanego>)
        const przed = parseInt(url.searchParams.get("przed") || "0", 10);
        const { results } = przed > 0
          ? await env.DB.prepare("SELECT id, event_id, state, zone, timestamp FROM logs WHERE id < ? ORDER BY id DESC LIMIT 100").bind(przed).all()
          : await env.DB.prepare("SELECT id, event_id, state, zone, timestamp FROM logs ORDER BY id DESC LIMIT 100").all();
        return json(results);
      }

      // --- v2.11: diagnostyka centrali na zadanie (serwis, admin) - centrala przez 60 s wysyla dane na konsole ---
      if (request.method === "POST" && path === "/api/diag") {
        if (!hasRole(session, "serwis")) return json({ error: "brak uprawnien" }, 403);
        try { await mqttPublish(env, [{ topic: TOPICS.control, payload: "DIAG" }]); }
        catch (e) { return json({ error: "Nie udalo sie wyslac do centrali", detail: e.message }, 502); }
        return json({ ok: true });
      }

      // --- Dziennik audytu WWW ---
      if (request.method === "GET" && path === "/api/audit") {
        const { results } = await env.DB.prepare(
          "SELECT id, ts, email, ip, country, action, detail FROM audit ORDER BY id DESC LIMIT 150"
        ).all();
        return json(results);
      }

      // --- Panel DSO i konta ---
      if (path.startsWith("/api/dso/")) return await handleDso(request, env, ctx, path, session, user);
      if (path === "/api/users") return await handleUsers(request, env, ctx, session, user);
      if (path === "/api/wiz" || path.startsWith("/api/wiz/")) return await handleWiz(request, env, ctx, path, session, user);

      return json({ error: "not found" }, 404);
    } catch (e) {
      return json({ error: "server error", detail: e.message }, 500);
    }
  },
};
