#!/usr/bin/env node
// Parity check: the Worker against the Python collector, on the same data and the same requests.
//
//   node parity.mjs /path/to/telemetry.db [--work DIR] [--keep]
//
// What it does:
//   1. Copies the SQLite file twice (the file itself is only read): one copy for ../main.py (through parity_server.py, which has
//      no network and no country list), one loaded into a local D1 database that runs the Worker in Miniflare.
//   2. Compares the schema, then the HTML of /stats for 7, 30, and 90 days, /crashes, /crashes?app= for each app, and the public
//      pages and error answers.
//   3. Sends the same list of valid and invalid pings and crash reports to both, in the same order, and compares each answer
//      (status and the headers the apps and the owner see), then every row of every table.
//   4. Compares the pages again on the changed data.
//   5. Sends a few pings with different Cloudflare countries to the Worker and the same pings to Python: the rows must match
//      except the country column, and the Worker's country must be the right one.
// Allowed differences, and the only ones: the sentences about where the country comes from (normalized before comparing) and the
// country values of step 5. A short list of requests where JavaScript cannot see what Python sees (3.0 against 3 in JSON, and a
// few more, below) is run too; each must give exactly the answers written down for it, and is reported on its own.
// Exit code 0 means no difference outside those.
import { spawn } from "node:child_process";
import { copyFileSync, mkdtempSync, openSync, readFileSync, rmSync, mkdirSync, existsSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { setTimeout as sleep } from "node:timers/promises";
import { fileURLToPath } from "node:url";
import { DatabaseSync } from "node:sqlite";
import { exportStatements } from "./export-sql.mjs";
import { PASSWORD, startWorker } from "./test/helpers.js";
import { utcToday } from "./src/util.js";

const HERE = dirname(fileURLToPath(import.meta.url));
const APPS = ["jeffpub", "jeffdeck", "jeffwrite", "jeffcrunch"];

// ---------------------------------------------------------------- arguments and setup
const args = process.argv.slice(2);
const keep = args.includes("--keep");
const workAt = args.indexOf("--work");
const workBase = workAt >= 0 ? args[workAt + 1] : tmpdir();
const source = args.find((a, i) => !a.startsWith("--") && args[i - 1] !== "--work");
if (!source || !existsSync(source)) {
  console.error("usage: node parity.mjs /path/to/telemetry.db [--work DIR] [--keep]");
  process.exit(2);
}

const work = mkdtempSync(join(workBase, "parity-"));
const pyDir = join(work, "py");
mkdirSync(pyDir);
copyFileSync(source, join(pyDir, "telemetry.db"));
const startDay = utcToday();

const results = { pass: 0, fail: 0, known: 0 };
const failures = [];
const note = (ok, what, detail = "") => {
  if (ok) results.pass++;
  else {
    results.fail++;
    failures.push(`${what}${detail ? "\n" + detail : ""}`);
  }
};
const section = (title) => console.log(`\n== ${title}`);

let python = null, worker = null, pyPort = 0;

async function startPython() {
  const log = openSync(join(work, "python.log"), "w");
  python = spawn("python3", ["-B", join(HERE, "parity_server.py")], {
    stdio: ["ignore", log, log],
    env: { ...process.env, DATA_DIR: pyDir, STATS_PASSWORD: PASSWORD, PYTHONDONTWRITEBYTECODE: "1" },
  });
  for (let i = 0; i < 100; i++) {   // at most 10 seconds
    const text = readFileSync(join(work, "python.log"), "utf8");
    const m = /listening (\d+)/.exec(text);
    if (m) return { port: Number(m[1]), log: text };
    if (python.exitCode !== null) throw new Error("python server exited: " + text.slice(-500));
    await sleep(100);
  }
  throw new Error("python server did not start");
}

const basic = (password) => ({ Authorization: "Basic " + Buffer.from("jeff:" + password).toString("base64") });

/** One request to each collector; the answers as {status, headers, text}. */
async function both(method, path, { body, headers = {}, password, cf } = {}) {
  const h = { ...(password === undefined ? {} : basic(password)), ...headers };
  const ask = async (send) => {
    try {
      const r = await send();
      return { status: r.status, type: r.headers.get("content-type"), challenge: r.headers.get("www-authenticate"), 
        // no-transform is only for Cloudflare (it keeps its visitor-counting script out), so the Python collector never sends it
        cache: (r.headers.get("cache-control") || "").replace(/(, )?no-transform/, "") || null,
        length: r.headers.get("content-length"), text: await r.text() };
    } catch (e) {
      return { status: "error", text: String(e.message) };
    }
  };
  const [py, wk] = await Promise.all([
    ask(() => fetch(`http://127.0.0.1:${pyPort}${path}`, { method, headers: h, body })),
    ask(() => worker.mf.dispatchFetch("http://telemetry.test" + path, { method, headers: h, body, cf })),
  ]);
  return { py, wk };
}

// ---------------------------------------------------------------- page normalization
const COUNTRY_SENTENCE = "{{the sentence about where the country comes from}}";
const normalizeStats = {
  py: (t) => t.replace('IP geolocation by <a href="https://db-ip.com">DB-IP</a>. ', "")
    .replace(`<span class="down">Country list: none loaded, so countries aren't being recorded.</span>`, COUNTRY_SENTENCE),
  wk: (t) => t.replace("Each message&#x27;s country comes from Cloudflare when the message arrives.", COUNTRY_SENTENCE),
};
const normalizePublic = {
  py: (t) => t.replace(/When a statistics message arrives, this program works out\nwhich country it came from, using the address of the connection and a database that lives on the server itself,\nand keeps only the country \(for example "DE"\)\. It doesn't keep or log the address, and doesn't send it anywhere\.\n/, COUNTRY_SENTENCE + "\n"),
  wk: (t) => t.replace(/When a statistics message arrives, Cloudflare, which runs\nthis service, tells the program which country the connection came from\. The program keeps only the country\n\(for example "DE"\) and never reads the address of the connection\. It doesn't keep or log the address, and doesn't send it anywhere\.\n/, COUNTRY_SENTENCE + "\n"),
};

function firstDifference(a, b) {
  const x = a.split("\n"), y = b.split("\n");
  for (let i = 0; i < Math.max(x.length, y.length); i++) {
    if (x[i] !== y[i]) {
      let k = 0;
      while (x[i] && y[i] && x[i][k] === y[i][k]) k++;
      const clip = (s) => (s ?? "<missing>").slice(Math.max(0, k - 60), k + 100);
      return `line ${i + 1}, column ${k}\n  python: ...${clip(x[i])}\n  worker: ...${clip(y[i])}`;
    }
  }
  return "";
}

async function comparePage(label, path, { password = PASSWORD, normalize, expectContains } = {}) {
  const { py, wk } = await both("GET", path, { password });
  let a = py.text, b = wk.text;
  if (normalize) {
    a = normalize.py(a);
    b = normalize.wk(b);
    note(a.includes(COUNTRY_SENTENCE) && b.includes(COUNTRY_SENTENCE), `${label}: the country sentence is where it should be`);
  }
  const same = py.status === wk.status && a === b && py.type === wk.type && py.challenge === wk.challenge && py.cache === wk.cache;
  note(same, `${label} (${path})`, same ? "" : `statuses ${py.status}/${wk.status}, types ${py.type}/${wk.type}\n` + firstDifference(a, b));
  if (expectContains) note(a.includes(expectContains), `${label}: python page has what we expect`);
  console.log(`${same ? "ok  " : "DIFF"} ${label.padEnd(34)} ${path.padEnd(28)} ${py.status}  ${a.length} characters`);
  return py;
}

async function comparePages(stage) {
  section(`pages, ${stage}`);
  for (const days of [7, 30, 90]) await comparePage(`/stats ${days} days`, `/stats?days=${days}`, { normalize: normalizeStats });
  await comparePage("/stats default", "/stats", { normalize: normalizeStats });
  await comparePage("/crashes all apps", "/crashes");
  for (const app of APPS) await comparePage(`/crashes ${app}`, `/crashes?app=${app}`);
  await comparePage("public page", "/", { password: undefined, normalize: normalizePublic });
  await comparePage("/health", "/health", { password: undefined });
}

/** The page text with the allowed differences taken out, for the paths that have any. */
function normalized(path, who, text) {
  if (path === "/") return normalizePublic[who](text);
  if (path.startsWith("/stats")) return normalizeStats[who](text);
  return text;
}

async function compareStatuses(label, cases) {
  section(label);
  for (const [name, method, path, opts] of cases) {
    const { py, wk } = await both(method, path, { ...opts, cf: { country: "XX" } });
    let same = py.status === wk.status && (opts.statusOnly || (py.type === wk.type && py.challenge === wk.challenge && py.cache === wk.cache));
    let detail = `python ${py.status} ${JSON.stringify(py.text.slice(0, 80))}, worker ${wk.status} ${JSON.stringify(wk.text.slice(0, 80))}`;
    if (same && !opts.statusOnly && method === "GET") {
      same = normalized(path, "py", py.text) === normalized(path, "wk", wk.text);
      detail = firstDifference(normalized(path, "py", py.text), normalized(path, "wk", wk.text));
    } else if (same && method === "HEAD" && py.status === 200) {
      // a HEAD answer promises the length a GET would have: each collector against its own page
      const get = await both("GET", path, opts);
      same = py.length === String(Buffer.byteLength(get.py.text)) && wk.length === String(Buffer.byteLength(get.wk.text)) && py.text === "" && wk.text === "";
      detail = `HEAD lengths python ${py.length} / worker ${wk.length}; GET lengths ${Buffer.byteLength(get.py.text)} / ${Buffer.byteLength(get.wk.text)}`;
    }
    note(same, `${name}: ${method} ${path}`, detail);
    if (!same) console.log(`DIFF ${name}: python ${py.status}, worker ${wk.status}`);
  }
  console.log(`${cases.length} requests`);
}

// ---------------------------------------------------------------- the battery
const I = (n) => `aaaaaaaa-0000-4000-8000-${String(n).padStart(12, "0")}`;
const bytes = (s) => Buffer.from(s, "utf8");
const ping = (n, over = {}) => ({ install: I(n), version: "0.9.1", os: "linux", osVersion: "Ubuntu 24.04", lang: "en-US", launches: 1, counts: { "file.open.pub": 2, "export.pdf": 1 }, ...over });
const day = (offset) => { const d = new Date(); d.setUTCDate(d.getUTCDate() + offset); return utcToday(d); };
const crash = (n, over = {}) => ({ install: I(n), version: "0.6.5", os: "windows", kind: "exception", code: 3221225477,
  frames: [{ module: "JeffPub.exe", offset: 6699 }, { module: "ntdll.dll", offset: 652193 }], when: day(0), ...over });
const manyCounts = (n) => Object.fromEntries(Array.from({ length: n }, (_, i) => [`feature.number.${i}`, i + 1]));
const withoutKey = (o, k) => { const c = { ...o }; delete c[k]; return c; };

/** Each case: [name, path, body, known?]. `known` = { python, worker, why } when the two are expected to answer differently. */
function pingCases(known = false) {
  const cases = [];
  const add = (name, body, known) => cases.push([name, "/v1/ping", body, known]);
  // valid
  add("minimal", { install: I(1), version: "1", os: "linux" });
  add("full", ping(2));
  add("same day again adds up", ping(2, { counts: { "file.open.pub": 3, "new.feature": 1 }, launches: 2 }));
  for (const app of APPS) add(`app ${app}`, ping(3, { app }));
  add("app jeffdeck again", ping(3, { app: "jeffdeck", counts: { "deck.only": 4 } }));
  add("launches 0 and no counts", ping(4, { launches: 0, counts: {} }));
  add("launches 1000, count 100000", ping(5, { launches: 1000, counts: { "big.number": 100000 } }));
  add("400 counts", ping(6, { counts: manyCounts(400) }));
  add("counts of 0 are skipped", ping(7, { counts: { "zero.one": 0, "one.one": 1 } }));
  add("no counts, osVersion, or lang", { install: I(8), version: "2.0", os: "macos" });
  add("version with plus and dash", ping(9, { version: "1.0-beta+2" }));
  add("version of 20 characters", ping(10, { version: "a".repeat(20) }));
  add("osVersion of 40 characters", ping(11, { osVersion: "a".repeat(40) }));
  add("os, version, and lang replaced the same day", ping(11, { os: "windows", version: "9.9", lang: "de-DE", osVersion: "11" }));
  add("lang with underscore", ping(12, { lang: "en_US" }));
  add("features named like JavaScript built-ins", ping(13, { counts: { constructor: 1, valueof: 2, "123": 3, hasownproperty: 4 } }));
  add("extra fields are ignored", ping(14, { extra: "x", nested: { a: [1, 2] } }));
  add("install with a final newline (Python's $)", ping(15, { install: I(15) + "\n" }));
  add("version with a final newline", ping(16, { version: "1.0\n" }));
  add("os with a final newline", ping(17, { os: "linux\n" }));
  add("lang with a final newline", ping(18, { lang: "en\n" }));
  add("feature with a final newline", ping(19, { counts: { "a.b\n": 1 } }));
  add("UTF-8 byte order mark", Buffer.concat([Buffer.from([0xef, 0xbb, 0xbf]), bytes(JSON.stringify(ping(20)))]));
  add("indented JSON", JSON.stringify(ping(21), null, 4));
  add("duplicate keys: the last wins", `{"install":"${I(22)}","version":"1","os":"linux","launches":1,"launches":5}`);
  add("escapes in strings", `{"install":"${I(23)}","version":"1\\u002e0","os":"li\\u006eux"}`);
  add("-0 launches", `{"install":"${I(24)}","version":"1","os":"linux","launches":-0}`);
  add("exactly 16 KB", JSON.stringify(ping(25, { counts: {} })).padEnd(16 * 1024, " "));
  add("nested 5,000 deep in an ignored field", `{"install":"${I(58)}","version":"1","os":"linux","x":${"[".repeat(5000)}${"]".repeat(5000)}}`);
  // refused
  const bad = (name, body) => add(name, body);
  bad("not JSON", "{not json");
  bad("empty body", "");
  bad("only spaces", "   ");
  bad("trailing text", JSON.stringify(ping(30)) + "x");
  bad("single quotes", "{'install': 'x'}");
  bad("comment in JSON", `{"install":"${I(30)}" /* x */,"version":"1","os":"linux"}`);
  bad("not UTF-8", Buffer.from([0x7b, 0xff, 0xfe, 0x7d]));
  bad("truncated", JSON.stringify(ping(30)).slice(0, 40));
  bad("deeply nested array", "[".repeat(16000));
  bad("array", "[]");
  bad("string", '"x"');
  bad("number", "5");
  bad("null", "null");
  bad("true", "true");
  bad("empty object", "{}");
  bad("missing install", withoutKey(ping(31), "install"));
  bad("missing version", withoutKey(ping(31), "version"));
  bad("missing os", withoutKey(ping(31), "os"));
  for (const [name, install] of [["install not a UUID", "not-a-uuid"], ["install in capitals", I(31).toUpperCase()], ["install without dashes", I(31).replaceAll("-", "")],
    ["install a number", 5], ["install null", null], ["install too long", I(31) + "0"], ["install with a space", I(31) + " "], ["install with two newlines", I(31) + "\n\n"]]) bad(name, ping(31, { install }));
  for (const [name, v] of [["empty", ""], ["21 characters", "a".repeat(21)], ["with a space", "1 0"], ["underscore", "1_0"], ["accent", "é"], ["a number", 1], ["null", null], ["a list", ["1"]]]) bad(`version ${name}`, ping(32, { version: v }));
  for (const [name, v] of [["capital", "Linux"], ["empty", ""], ["digit", "linux1"], ["17 characters", "a".repeat(17)], ["a number", 5], ["null", null]]) bad(`os ${name}`, ping(33, { os: v }));
  for (const [name, v] of [["41 characters", "a".repeat(41)], ["slash", "a/b"], ["backslash", "a\\b"], ["accent", "é"], ["a number", 10], ["null", null]]) bad(`osVersion ${name}`, ping(34, { osVersion: v }));
  for (const [name, v] of [["digit", "en1"], ["21 characters", "a".repeat(21)], ["space", "en US"], ["script tag", "<script>"], ["a number", 1], ["null", null]]) bad(`lang ${name}`, ping(35, { lang: v }));
  for (const [name, v] of [[-1, -1], [1001, 1001], ["a string", "1"], ["null", null], ["1.5", 1.5], ["a list", [1]], ["an object", {}], ["a huge number", 1e30]]) bad(`launches ${name}`, ping(36, { launches: v }));
  for (const [name, c] of [["a list", []], ["a string", "x"], ["null", null], ["a number", 5], ["401 features", manyCounts(401)]]) bad(`counts ${name}`, ping(37, { counts: c }));
  for (const k of ["", "A", ".a", "-a", "_a", "a b", "a/b", "a".repeat(49), "é", "C:\\Users\\jeff\\letter.pub", "a\nb", "a.b\n\n"]) bad(`feature ${JSON.stringify(k)}`, ping(38, { counts: { [k]: 1 } }));
  for (const v of [-1, "5", 1.5, null, 100001, [1], {}]) bad(`count value ${JSON.stringify(v)}`, ping(39, { counts: { "a.b": v } }));
  for (const v of ["", "JeffDeck", "jeffdeck1", "jeff-deck", "jeff deck", "jeffdeck\n", "jeffmail", "x", "a".repeat(17), "../jeffpub", 5, null, ["jeffdeck"], { jeffdeck: 1 }, "constructor", "toString", "__proto__"]) bad(`app ${JSON.stringify(v)}`, ping(40, { app: v }));
  bad("one byte over 16 KB", JSON.stringify(ping(41, { counts: {} })).padEnd(16 * 1024 + 1, " "));
  bad("far over 16 KB", "x".repeat(40000));
  // where JavaScript cannot tell what Python can
  const ping204 = (name, body, why) => add(name, body, { python: 204, worker: 400, why });
  add("launches 1.0 (a float)", `{"install":"${I(50)}","version":"1","os":"linux","launches":1.0}`, { python: 400, worker: 204, why: "JSON 1.0 and 1 are the same number in JavaScript" });
  add("launches 1e2 (a float)", `{"install":"${I(51)}","version":"1","os":"linux","launches":1e2}`, { python: 400, worker: 204, why: "JSON 1e2 and 100 are the same number in JavaScript" });
  add("count 2.0 (a float)", `{"install":"${I(52)}","version":"1","os":"linux","counts":{"a.b":2.0}}`, { python: 400, worker: 204, why: "JSON 2.0 and 2 are the same number in JavaScript" });
  ping204("launches true", `{"install":"${I(53)}","version":"1","os":"linux","launches":true}`, "Python counts true as the number 1; the decided design refuses it");
  ping204("count value true", `{"install":"${I(54)}","version":"1","os":"linux","counts":{"a.b":true}}`, "Python counts true as the number 1; the decided design refuses it");
  ping204("NaN in an ignored field", `{"install":"${I(55)}","version":"1","os":"linux","extra":NaN}`, "Python's JSON reader accepts NaN and Infinity; standard JSON does not");
  ping204("UTF-16 body", Buffer.concat([Buffer.from([0xff, 0xfe]), Buffer.from(JSON.stringify(ping(56)), "utf16le")]), "Python's JSON reader detects UTF-16 and UTF-32; this one reads UTF-8 only");
  return cases.filter((c) => Boolean(c[3]) === known);
}

function crashCases(known = false) {
  const cases = [];
  const add = (name, body, known) => cases.push([name, "/v1/crash", body, known]);
  add("good report", crash(60));
  add("no app is JeffPub's", crash(61));
  for (const app of APPS) add(`app ${app}`, crash(62, { app }));
  add("signal", crash(63, { kind: "signal", code: 11, os: "linux", frames: [] }));
  add("signed Windows code", crash(64, { code: -1073741819 }));
  add("code 0", crash(64, { code: 0 }));
  add("biggest code", crash(65, { code: 2 ** 32 - 1 }));
  add("smallest code", crash(65, { code: -(2 ** 31) }));
  add("date 30 days back", crash(66, { when: day(-30) }));
  add("date today", crash(66, { when: day(0) }));
  add("64 frames, longest module, biggest offset", crash(67, { frames: Array(64).fill({ module: "m".repeat(64), offset: 2 ** 48 - 1 }) }));
  add("indented JSON", JSON.stringify(crash(68), null, 2));
  add("frames written in the other key order", `{"install":"${I(69)}","version":"1","os":"linux","kind":"signal","code":11,"when":"${day(0)}","frames":[{"offset":5,"module":"a.so"}]}`);
  add("UTF-8 byte order mark", Buffer.concat([Buffer.from([0xef, 0xbb, 0xbf]), bytes(JSON.stringify(crash(70)))]));
  for (let i = 0; i < 12; i++) add(`report ${i + 1} of 12 from one install`, crash(71, { code: i }));
  for (let i = 0; i < 11; i++) add(`report ${i + 1} of 11 from one app`, crash(72, { app: "jeffdeck", code: i }));
  add("the other app of that install still gets in", crash(72, { app: "jeffpub" }));
  const bad = (name, body) => add(name, body);
  bad("not JSON", "{not json");
  bad("empty body", "");
  bad("null", "null");
  bad("array", "[]");
  bad("string", '"text"');
  bad("empty object", "{}");
  bad("not UTF-8", Buffer.from([0xff, 0xfe, 0x00]));
  bad("deeply nested", "[".repeat(10000));
  for (const f of ["install", "version", "os", "kind", "code", "frames", "when"]) bad(`missing ${f}`, withoutKey(crash(80), f));
  for (const k of ["message", "text", "note", "path", "osVersion", "lang", "counts", "Install"]) bad(`extra field ${k}`, crash(80, { [k]: "hello" }));
  const fields = {
    install: ["not-a-uuid", "", 5, null, I(80).toUpperCase(), I(80) + "x", I(80) + "\n"],
    version: ["", "1".repeat(21), "1.0 beta", "../1", "0.6.5\n", 5, null, ["0.6.5"]],
    os: ["", "Windows", "win dows", "windows10", "windows\n", "a".repeat(17), 5, null],
    kind: ["", "Signal", "crash", "assert", 1, null, ["signal"]],
    code: ["11", 1.5, null, [11], 2 ** 32, -(2 ** 31) - 1, 1e40, true, false],
    frames: ["ntdll.dll+0x1", { module: "a.dll", offset: 1 }, null, 5, Array(65).fill({ module: "a.dll", offset: 1 }), ["ntdll.dll+0x1"], [null], [[]], [{ module: "a.dll" }],
      [{ offset: 1 }], [{}], [{ module: "a.dll", offset: 1, path: "C:\\Users\\jeff" }], [{ module: "a.dll", offset: 1, name: "x" }]],
    when: ["", "2026-13-01", "2026-02-30", "20261011", "2026-10-11T10:00:00", " " + day(0), day(0) + "\n", "Oct 11 2026", 20261011, null, day(1), day(400), day(-31), "0001-01-01", "0000-01-01",
      "9999-12-31", "٢٠٢٦-١٠-١١", "2100-02-29"],
    app: ["", "JeffDeck", "jeffdeck1", "jeff deck", "jeffdeck\n", "jeffmail", "x", "a".repeat(17), "../jeffpub", 5, null, true, ["jeffdeck"], "constructor"],
  };
  for (const [field, values] of Object.entries(fields)) for (const v of values) bad(`${field} ${JSON.stringify(v)}`, crash(81, { [field]: v }));
  for (const m of ["a/b.dll", "a\\b.dll", "C:\\Windows\\ntdll.dll", "/usr/lib/libc.so.6", "..\\x.dll", "../x.so", "", "x".repeat(65), "ntdll dll", "nüll.dll", "a\nb", "<b>.dll", "a:b", "a,b", 5, null, ["a.dll"]]) bad(`module ${JSON.stringify(m)}`, crash(82, { frames: [{ module: m, offset: 1 }] }));
  for (const o of [-1, 2 ** 48, 1e30, 1.5, "16", true, null, [1]]) bad(`offset ${JSON.stringify(o)}`, crash(82, { frames: [{ module: "a.dll", offset: o }] }));
  bad("one byte over 16 KB", JSON.stringify(crash(83, { frames: [] })).padEnd(16 * 1024 + 1, " "));
  add("code 11.0 (a float)", `{"install":"${I(84)}","version":"1","os":"linux","kind":"signal","code":11.0,"frames":[],"when":"${day(0)}"}`, { python: 400, worker: 204, why: "JSON 11.0 and 11 are the same number in JavaScript" });
  add("offset 1.0 (a float)", `{"install":"${I(85)}","version":"1","os":"linux","kind":"signal","code":11,"frames":[{"module":"a.so","offset":1.0}],"when":"${day(0)}"}`, { python: 400, worker: 204, why: "JSON 1.0 and 1 are the same number in JavaScript" });
  add("NaN where a number belongs", `{"install":"${I(86)}","version":"1","os":"linux","kind":"signal","code":NaN,"frames":[],"when":"${day(0)}"}`);
  return cases.filter((c) => Boolean(c[3]) === known);
}

function httpCases() {
  const ping1 = JSON.stringify(ping(90));
  return [
    ["no password", "GET", "/stats", {}], ["wrong password", "GET", "/stats", { password: "wrong" }], ["password with a different length", "GET", "/crashes", { password: "secre" }],
    ["empty password", "GET", "/stats", { password: "" }], ["HEAD of the stats", "HEAD", "/stats", { password: PASSWORD }], ["HEAD without the password", "HEAD", "/stats", {}],
    ["HEAD of the public page", "HEAD", "/", {}], ["HEAD of /health", "HEAD", "/health", {}], ["HEAD of an unknown path", "HEAD", "/nope", {}],
    ["other scheme", "GET", "/stats", { headers: { Authorization: "Bearer secret" } }], ["lowercase basic", "GET", "/stats", { headers: { Authorization: "basic " + Buffer.from("a:secret").toString("base64") } }],
    ["no colon in the credentials", "GET", "/stats", { headers: { Authorization: "Basic " + Buffer.from("secret").toString("base64") } }],
    ["a colon in the user name", "GET", "/stats", { headers: { Authorization: "Basic " + Buffer.from("a:b:secret").toString("base64") } }],
    ["another user name", "GET", "/stats", { headers: { Authorization: "Basic " + Buffer.from("someone:secret").toString("base64") } }],
    ["credentials that are not UTF-8", "GET", "/stats", { headers: { Authorization: "Basic " + Buffer.from([0xff, 0x3a, 0x73]).toString("base64") } }],
    ["credentials that are not base64", "GET", "/stats", { headers: { Authorization: "Basic !!!" } }],
    ["app on /stats", "GET", "/stats?app=jeffdeck", { password: PASSWORD }], ["bad app on /crashes", "GET", "/crashes?app=jeffmail", { password: PASSWORD }],
    ["empty app", "GET", "/crashes?app=", { password: PASSWORD }], ["two apps", "GET", "/crashes?app=jeffpub&app=jeffdeck", { password: PASSWORD }], ["app without a value", "GET", "/crashes?app", { password: PASSWORD }],
    ["a name like a built-in", "GET", "/crashes?app=constructor", { password: PASSWORD }], ["bad days", "GET", "/stats?days=10", { password: PASSWORD }], ["empty days", "GET", "/stats?days=", { password: PASSWORD }],
    ["two days", "GET", "/stats?days=7&days=30", { password: PASSWORD }], ["days with a zero", "GET", "/stats?days=07", { password: PASSWORD }], ["encoded days", "GET", "/stats?days=%37", { password: PASSWORD }],
    ["days on /crashes", "GET", "/crashes?days=7", { password: PASSWORD }], ["unknown parameter", "GET", "/stats?other=1", { password: PASSWORD }],
    ["bad app but no password", "GET", "/stats?app=jeffdeck", {}], ["trailing slash", "GET", "/stats/", { password: PASSWORD }], ["unknown path", "GET", "/nope", {}],
    ["encoded path", "GET", "/%73tats", { password: PASSWORD }], ["GET of the ping path", "GET", "/v1/ping", {}], ["GET of the crash path", "GET", "/v1/crash", {}],
    ["POST to an unknown path", "POST", "/v1/crashes", { body: ping1 }], ["POST to a longer path", "POST", "/v1/ping/x", { body: ping1 }], ["POST to /stats", "POST", "/stats", { body: "x" }],
    ["POST with no body", "POST", "/v1/ping", {}], ["POST to an unknown path with no body", "POST", "/nope", {}], ["PUT", "PUT", "/v1/ping", { body: ping1, statusOnly: true }], ["DELETE", "DELETE", "/v1/ping", { statusOnly: true }],
    ["OPTIONS", "OPTIONS", "/", { statusOnly: true }], ["PATCH", "PATCH", "/v1/ping", { body: ping1, statusOnly: true }], ["POST with a query string", "POST", "/v1/ping?x=1", { body: ping1 }],
  ];
}

/** Sends one case to both; `known` cases must show exactly the written-down difference. */
async function sendCase([name, path, body, known], cf, tally) {
  const { py, wk } = await both("POST", path, { body: typeof body === "string" || Buffer.isBuffer(body) ? body : JSON.stringify(body), cf });
  if (known) {
    const as = py.status === known.python && wk.status === known.worker;
    note(as, `known difference "${name}": expected python ${known.python} / worker ${known.worker}`, `got python ${py.status}, worker ${wk.status}`);
    results.known++;
    tally.known.push(`${name}: python ${py.status}, worker ${wk.status} (${known.why})`);
    return;
  }
  const same = py.status === wk.status && py.type === wk.type;   // (no lengths: Miniflare's local server sends bodies compressed and chunked)
  note(same, `${path} ${name}`, `python ${py.status}, worker ${wk.status}`);
  tally[same ? "same" : "diff"]++;
  tally.statuses[py.status] = (tally.statuses[py.status] || 0) + 1;
  if (!same) console.log(`DIFF ${path} ${name}: python ${py.status}, worker ${wk.status}`);
}

// ---------------------------------------------------------------- table rows
const KNOWN = /-0000000000(5[0-7]|8[4-6])$/;   // the installs of the known-difference requests
const TABLES = [["pings", "day, install, app"], ["counts", "day, install, app, feature"], ["crashes", "id"], ["downloads", "day, source, item"]];

function pythonRows(table, order, without = []) {
  const db = new DatabaseSync(join(pyDir, "telemetry.db"), { readOnly: true });
  try {
    return db.prepare(`SELECT * FROM ${table} ORDER BY ${order}`).all().filter((r) => !KNOWN.test(r.install)).map((r) => Object.fromEntries(Object.entries(r).filter(([k]) => !without.includes(k))));
  } finally {
    db.close();
  }
}

async function workerRows(table, order, without = []) {
  return (await worker.db.prepare(`SELECT * FROM ${table} ORDER BY ${order}`).all()).results.filter((r) => !KNOWN.test(r.install)).map((r) => Object.fromEntries(Object.entries(r).filter(([k]) => !without.includes(k))));
}

async function compareTables(label, without = {}) {
  section(`table rows, ${label}`);
  for (const [table, order] of TABLES) {
    const skip = without[table] || [];
    const a = pythonRows(table, order, skip), b = await workerRows(table, order, skip);
    let at = -1;
    for (let i = 0; i < Math.max(a.length, b.length); i++) if (JSON.stringify(a[i]) !== JSON.stringify(b[i])) { at = i; break; }
    note(at < 0, `${table} rows`, at < 0 ? "" : `row ${at}: python ${JSON.stringify(a[at])}\n        worker ${JSON.stringify(b[at])}`);
    console.log(`${at < 0 ? "ok  " : "DIFF"} ${table.padEnd(10)} ${a.length} rows in Python, ${b.length} in the Worker${skip.length ? ` (not compared: ${skip.join(", ")})` : ""}`);
  }
}

async function compareSchema() {
  section("schema");
  const db = new DatabaseSync(join(pyDir, "telemetry.db"), { readOnly: true });
  for (const [table] of TABLES) {
    const q = `SELECT name, type, "notnull", dflt_value, pk FROM pragma_table_info('${table}')`;
    const a = db.prepare(q).all().map((r) => JSON.stringify(r));
    const b = (await worker.db.prepare(q).all()).results.map((r) => JSON.stringify(r));
    note(JSON.stringify(a) === JSON.stringify(b), `columns of ${table}`, `python ${a.join(" ")}\nworker ${b.join(" ")}`);
  }
  const idx = "SELECT name, tbl_name FROM sqlite_master WHERE type = 'index' AND name NOT LIKE 'sqlite_%' ORDER BY name";
  const a = db.prepare(idx).all().map((r) => `${r.name}:${r.tbl_name}`), b = (await worker.db.prepare(idx).all()).results.map((r) => `${r.name}:${r.tbl_name}`);
  note(JSON.stringify(a) === JSON.stringify(b), "indexes", `python ${a}\nworker ${b}`);
  console.log(`indexes: ${b.join(", ")}`);
  db.close();
}

// ---------------------------------------------------------------- run
let exitCode = 0;
try {
  section("setup");
  const started = await startPython();
  pyPort = started.port;
  console.log(started.log.split("\n").filter((l) => !l.startsWith("listening")).join("\n").trim());
  worker = await startWorker();
  const statements = exportStatements(join(pyDir, "telemetry.db"));
  for (let i = 0; i < statements.length; i += 20) await worker.db.batch(statements.slice(i, i + 20).map((s) => worker.db.prepare(s)));
  console.log(`loaded ${statements.length} statements into the local D1 database`);
  await compareSchema();
  await compareTables("as loaded");

  await comparePages("as loaded");
  const answers = await both("GET", "/stats?days=30", { password: PASSWORD });
  note(answers.py.text.includes("Downloads") && answers.py.text.length > 20000, "the real copy gives a full stats page");

  await compareStatuses("requests that are not pings or reports", httpCases());

  const tally = { same: 0, diff: 0, known: [], statuses: {} };
  section("pings and crash reports, sent to both in the same order (the country is Cloudflare's \"XX\", so no row has one)");
  for (const c of [...pingCases(), ...crashCases()]) await sendCase(c, { country: "XX" }, tally);
  console.log(`${tally.same} requests answered the same, ${tally.diff} differently; statuses seen: ${JSON.stringify(tally.statuses)}`);
  await compareTables("after the requests");
  await comparePages("after the requests");

  // These are sent last, and the rows they leave (which differ, as written down) are left out of every comparison after this.
  section("known differences (each must show exactly the answers written down for it)");
  for (const c of [...pingCases(true), ...crashCases(true)]) await sendCase(c, { country: "XX" }, tally);
  for (const line of tally.known) console.log(line);

  section("countries (the Worker takes Cloudflare's; Python has no country list here, so it stores none)");
  const countryCases = [["DE", 100], ["US", 101], ["XX", 102], ["T1", 103], ["de", 104], ["FR", 105], [undefined, 106]];
  const sent = [];
  for (const [country, n] of countryCases) {
    const body = ping(n, { launches: 3 });
    const { py, wk } = await both("POST", "/v1/ping", { body: JSON.stringify(body), cf: country === undefined ? { country: "XX" } : { country } });
    note(py.status === 204 && wk.status === 204, `country ${country}: both answered 204`);
    sent.push([n, country]);
  }
  const later = await both("POST", "/v1/ping", { body: JSON.stringify(ping(100, { counts: {} })), cf: { country: "XX" } });   // same day, unknown country: DE stays
  note(later.py.status === 204 && later.wk.status === 204, "same-day ping with an unknown country");
  await compareTables("after the country pings, country not compared", { pings: ["country"] });
  const expect = { 100: "DE", 101: "US", 102: null, 103: null, 104: null, 105: "FR", 106: null };
  const got = Object.fromEntries((await worker.db.prepare("SELECT install, country FROM pings WHERE install LIKE 'aaaaaaaa-0000-4000-8000-0000000001%'").all()).results.map((r) => [Number(r.install.slice(-12)), r.country]));
  const pyGot = Object.fromEntries(pythonRows("pings", "day, install, app").filter((r) => r.install.startsWith("aaaaaaaa-0000-4000-8000-0000000001")).map((r) => [Number(r.install.slice(-12)), r.country]));
  for (const [n, want] of Object.entries(expect)) {
    note(got[n] === want, `Worker country for ping ${n}`, `wanted ${want}, got ${got[n]}`);
    note(pyGot[n] === null, `Python country for ping ${n} is empty`, String(pyGot[n]));
  }
  console.log("Worker countries:", JSON.stringify(got), "\nPython countries:", JSON.stringify(pyGot));

  section("network");
  const pyLog = readFileSync(join(work, "python.log"), "utf8");
  const blocked = (pyLog.match(/^BLOCKED/gm) || []).length;
  note(blocked === 0, "Python tried no network connection", `${blocked} blocked`);
  note(worker.outboundCalls.length === 0, "the Worker made no outside request", JSON.stringify(worker.outboundCalls.map((c) => new URL(c.url).host)));
  console.log(`Python: ${blocked} blocked attempts; Worker: ${worker.outboundCalls.length} outside requests`);

  note(utcToday() === startDay, "the UTC date did not change during the run", `${startDay} -> ${utcToday()}`);
} catch (e) {
  console.error(e);
  exitCode = 1;
} finally {
  if (python && python.exitCode === null) python.kill();   // our own child, by its own pid
  if (worker) await worker.stop();
  if (!keep) rmSync(work, { recursive: true, force: true });
  else console.log(`\nwork files kept in ${work}`);
}

console.log(`\n== result: ${results.pass} checks passed, ${results.fail} failed, ${results.known} known differences confirmed`);
for (const f of failures) console.log(`FAILED: ${f}`);
process.exit(exitCode || (results.fail ? 1 : 0));
