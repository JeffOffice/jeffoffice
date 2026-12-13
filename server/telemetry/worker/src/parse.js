// What a ping or a crash report may contain. Every field is checked and nothing else is accepted, so no free
// text is ever stored. These are the same rules as the Python collector's parse_ping and parse_crash.
import { dayNumber, utcToday } from "./util.js";

export const MAX_BODY = 16 * 1024;
export const DEFAULT_APP = "jeffpub";   // whose a ping or report is when it doesn't say
// file name -> name shown; add an app here before it sends. A Map, so "constructor" is not an app.
export const APPS = new Map([["jeffpub", "JeffPub"], ["jeffdeck", "JeffDeck"], ["jeffwrite", "JeffWrite"], ["jeffcrunch", "JeffCrunch"]]);

export const MAX_FRAMES = 64;
export const MAX_CRASH_AGE = 30;          // days back that a crash's date may be
export const MAX_CRASHES_PER_DAY = 10;    // stored per install and app
export const CRASH_KINDS = ["signal", "exception"];
const CRASH_FIELDS = ["install", "version", "os", "kind", "code", "frames", "when"];   // and "app", if the sender says

// A ping's text fields end where Python's `$` does: at the end, or just before one final newline. That is how the
// Python collector read them (re.match), so a ping that ends in a newline is accepted the same way here.
const loose = (source) => new RegExp("^" + source + "\\n?$");
const strict = (source) => new RegExp("^" + source + "$");

const UUID_PART = "[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}";
const VERSION_PART = "[0-9A-Za-z.+-]{1,20}";
export const UUID = strict(UUID_PART);
export const VERSION = strict(VERSION_PART);
const UUID_PING = loose(UUID_PART);
const VERSION_PING = loose(VERSION_PART);
const VERSION_LOOSE = VERSION_PING;       // the download fetchers matched the same way
const OS = loose("[a-z]{1,16}");
const APP = strict("[a-z]{1,16}");
const OS_STRICT = strict("[a-z]{1,16}");
const OS_VERSION = loose("[0-9A-Za-z .()_+-]{0,40}");
const LANG = loose("[A-Za-z_-]{0,20}");
const FEATURE = loose("[a-z0-9][a-z0-9._-]{0,47}");
const MODULE = strict("[A-Za-z0-9._+-]{1,64}");
export { VERSION_LOOSE };

export const isInt = (v) => typeof v === "number" && Number.isInteger(v);
const isObject = (v) => typeof v === "object" && v !== null && !Array.isArray(v);
const has = (o, k) => Object.hasOwn(o, k);
const get = (o, k, fallback) => (has(o, k) ? o[k] : fallback);
const isApp = (v) => typeof v === "string" && APP.test(v) && APPS.has(v);

/** The parsed JSON of some bytes (or text), or undefined when it isn't valid UTF-8 JSON. */
export function parseJson(body) {
  try {
    const text = typeof body === "string" ? body : new TextDecoder("utf-8", { fatal: true }).decode(body);
    return JSON.parse(text);
  } catch {
    return undefined;   // not JSON, not UTF-8, or nested too deep
  }
}

/** The ping's fields, checked; null when anything is off. */
export function parsePing(body) {
  const p = parseJson(body);
  if (!isObject(p)) return null;
  const install = get(p, "install"), version = get(p, "version"), app = get(p, "app", DEFAULT_APP);
  const os = get(p, "os", ""), osVersion = get(p, "osVersion", ""), lang = get(p, "lang", "");
  const launches = get(p, "launches", 0), counts = get(p, "counts", {});
  if (!(typeof install === "string" && UUID_PING.test(install))) return null;
  if (!(typeof version === "string" && VERSION_PING.test(version))) return null;
  if (!isApp(app)) return null;
  if (!(typeof os === "string" && OS.test(os))) return null;
  if (!(typeof osVersion === "string" && OS_VERSION.test(osVersion))) return null;
  if (!(typeof lang === "string" && LANG.test(lang))) return null;
  if (!(isInt(launches) && launches >= 0 && launches <= 1000)) return null;
  if (!(isObject(counts) && Object.keys(counts).length <= 400)) return null;
  const clean = {};
  for (const [k, v] of Object.entries(counts)) {
    if (!(FEATURE.test(k) && isInt(v) && v >= 0 && v <= 100000)) return null;
    if (v > 0) clean[k] = v;   // a count of 0 adds nothing and isn't stored
  }
  return { install, version, os, osVersion, lang, launches: launches + 0, counts: clean, app };
}

/** A crash report's fields, checked; null when anything is off. The frames come back as compact JSON
 *  built here, never the sender's own text. `today` is a "YYYY-MM-DD" day. */
export function parseCrash(body, today = utcToday()) {
  const c = parseJson(body);
  if (!isObject(c)) return null;
  const keys = Object.keys(c);
  if (!CRASH_FIELDS.every((f) => keys.includes(f)) || !keys.every((k) => CRASH_FIELDS.includes(k) || k === "app")) return null;
  const { install, version, os, kind, code, frames, when } = c;
  const app = get(c, "app", DEFAULT_APP);
  if (!(typeof install === "string" && UUID.test(install))) return null;
  if (!(typeof version === "string" && VERSION.test(version))) return null;
  if (!(typeof os === "string" && OS_STRICT.test(os))) return null;
  if (!isApp(app)) return null;
  if (!CRASH_KINDS.includes(kind)) return null;
  if (!(isInt(code) && code >= -(2 ** 31) && code < 2 ** 32)) return null;
  if (!(Array.isArray(frames) && frames.length <= MAX_FRAMES)) return null;
  const clean = [];
  for (const f of frames) {
    if (!isObject(f)) return null;
    const fk = Object.keys(f);
    if (!(fk.length === 2 && fk.includes("module") && fk.includes("offset"))) return null;
    if (!(typeof f.module === "string" && MODULE.test(f.module))) return null;
    if (!(isInt(f.offset) && f.offset >= 0 && f.offset < 2 ** 48)) return null;
    clean.push({ module: f.module, offset: f.offset });
  }
  if (typeof when !== "string") return null;
  const then = dayNumber(when);   // null: not a date of the form YYYY-MM-DD, or not a real one
  if (then === null) return null;
  const age = dayNumber(today) - then;
  if (!(age >= 0 && age <= MAX_CRASH_AGE)) return null;
  return { install, version, os, kind, code, frames: JSON.stringify(clean), happened: when, app };
}
