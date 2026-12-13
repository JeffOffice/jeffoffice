// Small helpers shared by the other files: dates as "YYYY-MM-DD" text, HTML escaping, number formatting that
// matches the Python collector, and base64 that skips stray characters the way Python's decoder does.

// ---------------------------------------------------------------- dates
// A day is the text "YYYY-MM-DD" (UTC). Calendar math goes through a day number so years below 100 and
// every month length come out right (Date.UTC would map year 99 to 1999).

function daysFromCivil(y, m, d) {
  y -= m <= 2 ? 1 : 0;
  const era = Math.floor(y / 400);
  const yoe = y - era * 400;
  const doy = Math.floor((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5) + d - 1;
  const doe = yoe * 365 + Math.floor(yoe / 4) - Math.floor(yoe / 100) + doy;
  return era * 146097 + doe - 719468;
}

function civilFromDays(z) {
  z += 719468;
  const era = Math.floor(z / 146097);
  const doe = z - era * 146097;
  const yoe = Math.floor((doe - Math.floor(doe / 1460) + Math.floor(doe / 36524) - Math.floor(doe / 146096)) / 365);
  const y = yoe + era * 400;
  const doy = doe - (365 * yoe + Math.floor(yoe / 4) - Math.floor(yoe / 100));
  const mp = Math.floor((5 * doy + 2) / 153);
  const d = doy - Math.floor((153 * mp + 2) / 5) + 1;
  const m = mp + (mp < 10 ? 3 : -9);
  return [y + (m <= 2 ? 1 : 0), m, d];
}

const pad = (n, width) => String(n).padStart(width, "0");

export function monthLength(y, m) {
  return [31, y % 4 === 0 && (y % 100 !== 0 || y % 400 === 0) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][m - 1];
}

/** The day number of a "YYYY-MM-DD" text, or null when it isn't a real date in years 1 to 9999. */
export function dayNumber(text) {
  const m = /^([0-9]{4})-([0-9]{2})-([0-9]{2})$/.exec(text);
  if (!m) return null;
  const [y, mo, d] = [Number(m[1]), Number(m[2]), Number(m[3])];
  if (y < 1 || mo < 1 || mo > 12 || d < 1 || d > monthLength(y, mo)) return null;
  return daysFromCivil(y, mo, d);
}

export function dayText(number) {
  const [y, m, d] = civilFromDays(number);
  return `${pad(y, 4)}-${pad(m, 2)}-${pad(d, 2)}`;
}

export function addDays(day, n) {
  return dayText(dayNumber(day) + n);
}

/** Today's date in UTC. */
export function utcToday(now = new Date()) {
  return `${pad(now.getUTCFullYear(), 4)}-${pad(now.getUTCMonth() + 1, 2)}-${pad(now.getUTCDate(), 2)}`;
}

// ---------------------------------------------------------------- text and numbers

const ESCAPES = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#x27;" };

/** Python's html.escape with quote=True. */
export function esc(value) {
  return String(value).replace(/[&<>"']/g, (c) => ESCAPES[c]);
}

/**
 * Python's format(x, ".<digits>f"). Python rounds an exact tie to the even digit and JavaScript's toFixed
 * rounds it up, so a value like 12.5 shown with no decimals is "12" in Python and "13" in JavaScript.
 */
export function fixed(x, digits) {
  const plain = x.toFixed(digits);
  if (!Number.isFinite(x)) return plain;
  const long = Math.abs(x).toFixed(digits + 30);
  if (!/50{29}$/.test(long)) return plain;
  const kept = long.slice(0, -30).replace(/\.$/, "");   // the digits before the tie
  if (Number(kept[kept.length - 1]) % 2 !== 0) return plain;   // odd: rounding up is the even choice
  return (x < 0 ? "-" : "") + kept;
}

/** json.dumps for the few values the pages embed (numbers, strings, arrays, and [key, value] pairs for objects):
 *  Python's separators (", " and ": ") and its \uXXXX escapes for everything outside printable ASCII. */
export function pyJson(value) {
  if (value === null) return "null";
  if (typeof value === "number") return String(value);
  if (typeof value === "string") {
    return '"' + value.replace(/[\\"]|[^ -~]/g, (c) => {
      if (c === "\\" || c === '"') return "\\" + c;
      const named = { "\n": "\\n", "\r": "\\r", "\t": "\\t", "\b": "\\b", "\f": "\\f" }[c];
      return named || "\\u" + c.charCodeAt(0).toString(16).padStart(4, "0");
    }) + '"';
  }
  if (Array.isArray(value)) return "[" + value.map(pyJson).join(", ") + "]";
  if (value instanceof Map) return "{" + [...value].map(([k, v]) => pyJson(String(k)) + ": " + pyJson(v)).join(", ") + "}";
  throw new TypeError("pyJson");
}

// ---------------------------------------------------------------- base64

const B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/** Bytes of base64 text. Like Python's b64decode, characters outside the alphabet are skipped and
 *  the text may be missing its "=" padding. `urlsafe` also reads "-" and "_" as "+" and "/". */
export function b64decode(text, urlsafe = false) {
  let clean = "";
  for (const c of text) {
    const ch = urlsafe ? (c === "-" ? "+" : c === "_" ? "/" : c) : c;
    if (B64.includes(ch)) clean += ch;
    else if (c === "=") break;
  }
  if (clean.length % 4 === 1) throw new Error("base64");
  const binary = atob(clean + "=".repeat((4 - (clean.length % 4)) % 4));
  return Uint8Array.from(binary, (c) => c.charCodeAt(0));
}

/** URL-safe base64 text of some bytes, with the "=" padding. */
export function b64urlencode(bytes) {
  let binary = "";
  for (const b of bytes) binary += String.fromCharCode(b);
  return btoa(binary).replace(/\+/g, "-").replace(/\//g, "_");
}

/** Standard base64 text of some bytes. */
export function b64encode(bytes) {
  let binary = "";
  for (const b of bytes) binary += String.fromCharCode(b);
  return btoa(binary);
}

const utf8 = new TextDecoder("utf-8", { fatal: true });
/** Text of some UTF-8 bytes; throws on bytes that aren't UTF-8. */
export function utf8Decode(bytes) {
  return utf8.decode(bytes);
}

export async function sha256Hex(text) {
  const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text)));
  return [...digest].map((b) => b.toString(16).padStart(2, "0")).join("");
}

/** The kind of an error, for the log: its type name and nothing else (no message, URL, or secret). */
export function errorType(e) {
  return (e && (e.name || (e.constructor && e.constructor.name))) || "Error";
}
