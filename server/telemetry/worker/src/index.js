// JeffOffice's anonymous usage statistics: the collector and its stats page, as a Cloudflare Worker.
//
// Each JeffOffice app sends at most one ping a day (see libs/shell/app/telemetry.cpp), unless the person using
// them turned this off (one choice, for the whole suite):
//
//     POST /v1/ping  {"app": "jeffdeck", "install": "<random UUID>", "version": "0.8.0",
//                     "os": "windows", "osVersion": "10.0.22631", "lang": "en-US",
//                     "launches": 2, "counts": {"file.open.pptx": 3, ...}}
//     POST /v1/crash {"app": "jeffdeck", "install": "<the same UUID>", "version": "0.8.0", "os": "windows",
//                     "kind": "exception", "code": 3221225477,
//                     "frames": [{"module": "JeffDeck.exe", "offset": 6699}, ...], "when": "2026-10-11"}
//
// 204 means stored; for a crash, 202 means this install's app already sent 10 reports today and this one was
// dropped; 400 or 413 means refused. The rules for every field are in parse.js.
//
//     GET /                      what's collected (public)
//     GET /stats[?days=7|30|90]  the dashboard: every app side by side (HTTP basic auth, password STATS_PASSWORD)
//     GET /crashes[?app=...]     the 100 newest crash reports, identical ones grouped (same auth)
//     GET /health                "ok"
//
// The country of a ping is the one Cloudflare names for the connection (request.cf.country), and nothing else
// about where it came from is read: no address header is looked at, and nothing about the connection is logged.
// A ping's address is never seen by this code. Everything is kept for 24 months, then deleted (scheduled job).
//
// Secrets (environment bindings): STATS_PASSWORD, CF_ANALYTICS_TOKEN (and CF_ZONE_ID), SNAP_METRICS_CREDENTIALS
// (and SNAP_ID). The database is the D1 binding DB.
import { authorized } from "./auth.js";
import { runDaily } from "./downloads.js";
import { APPS, MAX_BODY, parseCrash, parsePing } from "./parse.js";
import { ABOUT, renderCrashes, renderStats } from "./render.js";
import { DEFAULT_DAYS, PERIODS, gatherStats, newestCrashes } from "./stats.js";
import { recordCrash, recordPing } from "./store.js";
import { errorType, utcToday } from "./util.js";

const TEXT = "text/plain; charset=utf-8";
const HTML = "text/html; charset=utf-8";

/** A response. Like the Python collector's, it carries a Content-Type only when it has a body. */
function reply(request, status, body = "", type = TEXT, extra = {}) {
  const headers = new Headers(extra);
  if (body) headers.set("Content-Type", type);
  const bytes = new TextEncoder().encode(body);
  if (status !== 204) headers.set("Content-Length", String(bytes.length));
  // A HEAD answer has the headers a GET would have and no body.
  return new Response(request.method === "HEAD" || status === 204 || !bytes.length ? null : bytes, { status, headers });
}

/** The two-letter country Cloudflare names for the connection, or null: "XX" (unknown) and "T1" (Tor) are not countries. */
export function countryOf(request) {
  const country = request.cf && request.cf.country;
  return typeof country === "string" && /^[A-Z]{2}$/.test(country) && country !== "XX" ? country : null;
}

/** The declared length of a request's body the way the Python collector read it: no header is 0, junk is -1. */
function declaredLength(request) {
  const header = request.headers.get("Content-Length");
  if (header === null) return 0;
  return /^\s*[+-]?[0-9]+\s*$/.test(header) ? Number(header.trim()) : -1;
}

/** The body's bytes, or null when more than MAX_BODY arrive (however many the header said). */
async function readBody(request) {
  if (!request.body) return new Uint8Array(0);
  const reader = request.body.getReader();
  const chunks = [];
  let size = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    size += value.length;
    if (size > MAX_BODY) {
      await reader.cancel();
      return null;
    }
    chunks.push(value);
  }
  const body = new Uint8Array(size);
  let at = 0;
  for (const c of chunks) {
    body.set(c, at);
    at += c.length;
  }
  return body;
}

async function post(request, env, path) {
  const length = declaredLength(request);
  if (length <= 0 || length > MAX_BODY) return reply(request, length > MAX_BODY ? 413 : 400, "Bad request");
  const body = await readBody(request);
  if (body === null) return reply(request, 413, "Bad request");
  const today = utcToday();
  if (path === "/v1/crash") {
    const crash = parseCrash(body, today);
    if (crash === null) return reply(request, 400, "Bad request");
    return reply(request, (await recordCrash(env.DB, crash, today)) ? 204 : 202);
  }
  const ping = parsePing(body);
  if (ping === null) return reply(request, 400, "Bad request");
  await recordPing(env.DB, ping, today, countryOf(request));
  return reply(request, 204);
}

async function get(request, env, url) {
  const path = url.pathname;
  if (path === "/health") return reply(request, 200, "ok");
  // no-transform keeps Cloudflare from adding its visitor-counting script: the privacy policy promises no analytics.
  if (path === "/") return reply(request, 200, ABOUT, HTML, { "Cache-Control": "no-transform" });
  if (path !== "/stats" && path !== "/crashes") return reply(request, 404, "Not found");
  if (!(await authorized(request, env))) {
    return reply(request, 401, "Password needed", TEXT, { "WWW-Authenticate": 'Basic realm="JeffOffice usage"' });
  }
  // /crashes?app= names one app the collector knows (else all of them); /stats?days= is one of PERIODS (else 30).
  const query = url.searchParams;
  const asked = query.getAll("app"), span = query.getAll("days");
  const spanOk = span.length === 0 || (span.length === 1 && PERIODS.map(String).includes(span[0]));
  if (asked.length > 1 || (asked.length === 1 && !APPS.has(asked[0])) || !spanOk || (path === "/stats" && asked.length > 0)) {
    return reply(request, 404, "Not found");
  }
  const page = path === "/stats"
    ? renderStats(await gatherStats(env.DB, env, span.length ? Number(span[0]) : DEFAULT_DAYS, utcToday()))
    : renderCrashes(await newestCrashes(env.DB, asked.length ? asked[0] : null), asked.length ? asked[0] : null);
  return reply(request, 200, page, HTML, { "Cache-Control": "no-store, no-transform" });
}

export default {
  async fetch(request, env) {
    try {
      const url = new URL(request.url);
      if (request.method === "GET" || request.method === "HEAD") return await get(request, env, url);
      if (request.method === "POST") {
        const path = url.pathname;
        if (path !== "/v1/ping" && path !== "/v1/crash") return reply(request, 404, "Not found");
        return await post(request, env, path);
      }
      return reply(request, 501, "Unsupported method");
    } catch (e) {
      console.log(`request failed: ${errorType(e)}`);   // the type only: never the request, an address, or an id
      return reply(request, 500, "Server error");
    }
  },

  // Once a day (see wrangler.jsonc): delete what's older than 24 months, then fetch the download counts.
  async scheduled(controller, env) {
    await runDaily({ db: env.DB, env });
  },
};
