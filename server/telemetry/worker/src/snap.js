// The Snap Store's weekly installed base, fetched with the owner's store login.
//
// How the Snap Store login works (read from canonical/craft-store and canonical/snapcraft; see the Python
// collector's notes for the file names):
//   - `snapcraft export-login` prints base64 of JSON {"t": "u1-macaroon", "v": {"r": <root>, "d": <discharge>}}
//     (the bare {"r", "d"} form is accepted too). That text is the secret SNAP_METRICS_CREDENTIALS.
//   - Every store request carries "Authorization: Macaroon root=<root>, discharge=<bound>", the discharge bound to
//     the root (see bindDischarge).
//   - The discharge is issued by Ubuntu One (https://login.ubuntu.com) and expires. The store answers 401 with
//     "macaroon-needs-refresh" (or a WWW-Authenticate "needs_refresh=1"); then POST <sso>/api/v2/tokens/refresh with
//     JSON {"discharge_macaroon": <stored discharge>} answers {"discharge_macaroon": <new>}. The root stays, the
//     discharge is replaced and saved, and the request is repeated once.
//   - Any other 401, or a refused refresh, means the login is no longer valid: export a new one.
// The refreshed discharge and the last fetch's outcome live in the state table ("snap-login", "snap-status").
import { VERSION_LOOSE, isInt } from "./parse.js";
import { HttpError, httpJson } from "./downloads-http.js";
import { getState, parseState, setState, setStateStatement, storeDownloads } from "./store.js";
import { addDays, b64decode, b64urlencode, errorType, sha256Hex, utcToday, utf8Decode } from "./util.js";

export const SNAP_NAME = "jeffoffice";
export const SNAP_API = "https://dashboard.snapcraft.io/dev/api";
export const SNAP_METRICS = ["weekly_installed_base_by_version", "weekly_installed_base_by_country"];
export const SNAP_WINDOW_DAYS = 14;
export const SNAP_SSO = "https://login.ubuntu.com";
export const SNAP_REFRESH_PATH = "/api/v2/tokens/refresh";
export const SNAP_STALE_DAYS = 3;
export const SNAP_LOGIN_KEY = "snap-login";     // the refreshed discharge (a store login of ours): never shown on a page
export const SNAP_STATUS_KEY = "snap-status";   // fetched_on, expired_on, login (a hash of the root): no secrets, read by the page

/** A failure whose note is safe to log (no login, macaroon, or header in it). */
export class SnapFetchFailed extends Error {
  constructor(note) {
    super(note);
    this.name = "SnapFetchFailed";
    this.note = note;
  }
}

const isObject = (v) => typeof v === "object" && v !== null && !Array.isArray(v);

/** [root, discharge] of a login exported with `snapcraft export-login` (see above). Throws when it isn't one. */
export function snapLoginParts(credentials) {
  const text = credentials.trim();
  let data;
  try {
    data = JSON.parse(utf8Decode(b64decode(text)));
  } catch {
    data = JSON.parse(text);
  }
  if (isObject(data) && "v" in data) data = typeof data.v === "string" ? JSON.parse(data.v) : data.v;
  const root = isObject(data) ? data.r || data.root : null;
  const discharge = isObject(data) ? data.d || data.discharge : null;
  if (!(typeof root === "string" && typeof discharge === "string")) throw new Error("credentials");
  return [root, discharge];
}

const hmac = async (key, data) => new Uint8Array(await crypto.subtle.sign("HMAC", key, data));

/**
 * The discharge macaroon bound to the root, serialized as received (v1 or v2 binary, base64): the same bytes with
 * the 32-byte signature replaced by HMAC-SHA256(key, HMAC(key, root sig) + HMAC(key, discharge sig)), key = 32 zero
 * bytes. This is pymacaroons' Macaroon.prepare_for_request (HashSignaturesBinder), which craft-store calls.
 */
export async function bindDischarge(root, discharge) {
  const r = b64decode(root, true), d = b64decode(discharge, true);
  // The signature is the last field: v1 packet "NNNNsignature <32 bytes>\n", v2 [6, 32, <32 bytes>].
  const sigAt = (raw) => raw.length - (raw[0] !== 2 ? 33 : 32);
  const sig = (raw) => raw.slice(sigAt(raw), sigAt(raw) + 32);
  const key = await crypto.subtle.importKey("raw", new Uint8Array(32), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const joined = new Uint8Array(64);
  joined.set(await hmac(key, sig(r)), 0);
  joined.set(await hmac(key, sig(d)), 32);
  const bound = await hmac(key, joined);
  const i = sigAt(d);
  const out = new Uint8Array(d.length);
  out.set(d.slice(0, i), 0);
  out.set(bound, i);
  out.set(d.slice(i + 32), i + 32);
  return b64urlencode(out).replace(/=+$/, "");
}

/** The Authorization header for dashboard.snapcraft.io. `discharge` replaces the login's own (a refreshed one). */
export async function snapAuthHeader(credentials, discharge = null) {
  const [root, own] = snapLoginParts(credentials);
  return `Macaroon root=${root}, discharge=${await bindDischarge(root, discharge || own)}`;
}

const snapLoginId = async (root) => (await sha256Hex(root)).slice(0, 16);

/** {fetched_on, expired_on} (day strings or null) of the newest daily fetch, for the login the environment holds now.
 *  `statusText` is the state table's "snap-status" value (as stored), so a page can read it with its other queries. */
export async function snapStatusFrom(env, statusText) {
  const none = { fetched_on: null, expired_on: null };
  let root;
  try {
    root = snapLoginParts(env.SNAP_METRICS_CREDENTIALS || "")[0];
  } catch {
    return none;
  }
  const st = parseState(statusText);
  if (st.login !== (await snapLoginId(root))) return none;   // a login the owner issued since: nothing is known about it yet
  return { fetched_on: st.fetched_on ?? null, expired_on: st.expired_on ?? null };
}

export async function snapStatus(db, env) {
  const row = await db.prepare("SELECT value FROM state WHERE key = ?1").bind(SNAP_STATUS_KEY).first();
  return snapStatusFrom(env, row && row.value);
}

async function setSnapStatus(db, env, root, fields) {
  const st = { ...(await snapStatus(db, env)), ...fields, login: await snapLoginId(root) };
  await setStateStatement(db, SNAP_STATUS_KEY, st).run();
}

/** True for a 401 that asks for a new discharge: WWW-Authenticate "needs_refresh=1" or the error code
 *  "macaroon-needs-refresh" in the body. */
function needsRefresh(e) {
  if (!(e instanceof HttpError) || e.status !== 401) return false;
  if (e.wwwAuthenticate.includes("needs_refresh=1")) return true;
  try {
    const errors = JSON.parse(e.body).error_list;
    return Array.isArray(errors) && errors.some((x) => isObject(x) && x.code === "macaroon-needs-refresh");
  } catch {
    return false;
  }
}

/** The Snap Store's weekly installed base by version and by country (POST /dev/api/snaps/metrics
 *  {"filters": [{"snap_id", "metric_name", "start", "end"}]} answers {"metrics": [{"status", "buckets": [dates],
 *  "series": [{"name", "values": [...]}]}]}). */
export async function fetchSnap({ db, env, http = httpJson, today = utcToday() }) {
  const creds = env.SNAP_METRICS_CREDENTIALS || "";
  if (!creds.trim()) return null;
  const [root, envDischarge] = snapLoginParts(creds);
  const saved = await getState(db, SNAP_LOGIN_KEY);   // a refreshed discharge wins while it belongs to the root the secret holds
  const login = { discharge: saved.root === root && typeof saved.discharge === "string" ? saved.discharge : envDischarge, refreshed: false, tried: false };

  async function call(url, body = null) {
    const headers = { Authorization: await snapAuthHeader(creds, login.discharge), Accept: "application/json", "Content-Type": "application/json" };
    try {
      return await http(url, headers, body);
    } catch (e) {
      if (!needsRefresh(e)) throw e;
      if (login.tried) throw new SnapFetchFailed("HTTP 401 needs refresh again after a refresh this run");
    }
    login.tried = true;   // one refresh and one retry per run
    let fresh;
    try {
      const answer = await http(SNAP_SSO + SNAP_REFRESH_PATH, { Accept: "application/json", "Content-Type": "application/json" },
        { discharge_macaroon: login.discharge });
      fresh = answer.discharge_macaroon;
      if (!(typeof fresh === "string" && fresh)) throw new Error("refresh answer");
    } catch (e) {
      if (e instanceof HttpError && e.status >= 400 && e.status < 500) await setSnapStatus(db, env, root, { expired_on: today });
      throw new SnapFetchFailed(`HTTP 401 needs refresh; refresh failed: ${errorType(e)}`);
    }
    login.discharge = fresh;
    login.refreshed = true;
    await setState(db, SNAP_LOGIN_KEY, { root, discharge: fresh });
    try {
      return await http(url, { ...headers, Authorization: await snapAuthHeader(creds, fresh) }, body);
    } catch (e) {
      throw new SnapFetchFailed(`HTTP 401 needs refresh; refreshed; retry failed: ${errorType(e)}`);
    }
  }

  let snapId = env.SNAP_ID || "";
  if (!snapId) {
    const account = await call(SNAP_API + "/account");   // {"snaps": {"16": {"jeffoffice": {"snap-id": ...}}}}
    snapId = account.snaps["16"][SNAP_NAME]["snap-id"];
  }
  const end = addDays(today, -1);
  const start = addDays(end, -SNAP_WINDOW_DAYS);
  const answer = await call(SNAP_API + "/snaps/metrics", {
    filters: SNAP_METRICS.map((m) => ({ snap_id: snapId, metric_name: m, start, end })),
  });
  await setSnapStatus(db, env, root, { fetched_on: today, expired_on: null });
  if (login.refreshed) console.log("downloads snap: login refreshed");
  const byDay = new Map();
  for (const metric of answer.metrics) {
    if (metric.status !== "OK") continue;
    const kind = metric.metric_name.endsWith("version") ? "version" : "country";
    for (const series of metric.series) {
      let name = series.name;
      if (kind === "country") {
        name = name.toUpperCase();
        if (!([...name].length === 2 && /^\p{L}{2}$/u.test(name))) continue;
      } else if (!VERSION_LOOSE.test(name)) {
        continue;
      }
      const n = Math.min(metric.buckets.length, series.values.length);
      for (let i = 0; i < n; i++) {
        const bucket = metric.buckets[i], v = series.values[i];
        if (isInt(v) && /^[0-9]{4}-[0-9]{2}-[0-9]{2}$/.test(bucket)) {
          if (!byDay.has(bucket)) byDay.set(bucket, new Map());
          const items = byDay.get(bucket);
          items.set(`${kind}:${name}`, v);
          if (kind === "version") items.set("kind:total", (items.get("kind:total") ?? 0) + v);
        }
      }
    }
  }
  return byDay.size ? storeDownloads(db, "snap", byDay) : 0;
}
