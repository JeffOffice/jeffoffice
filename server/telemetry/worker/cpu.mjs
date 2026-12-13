#!/usr/bin/env node
// How much JavaScript time the Worker spends per request, and how many database queries and outside requests each job makes.
//
//   node cpu.mjs /path/to/telemetry.db [runs]
//
// Method: Node runs the Worker's own code (src/index.js) in this process, with a stand-in for the D1 binding that runs the
// same SQL in node:sqlite on a copy of the file. process.cpuUsage() is read around each request; the time spent inside SQLite
// (measured with performance.now() around every database call, all of which are synchronous here) is taken off, because on
// Cloudflare that work happens in D1 and isn't charged to the Worker's CPU limit. What remains is the Worker's own JavaScript:
// parsing, rendering, hashing, and the Response. V8 is the same engine in Node and workerd, so the figure is a good estimate,
// not a measurement from Cloudflare (wrangler dev and Miniflare don't report CPU time). The first request is shown separately
// (code compiles and the page cache is cold); the rest are the median and the slowest of `runs` requests.
// Nothing leaves this machine: fetch is replaced by a fake that answers the download calls with large made-up bodies.
import { copyFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { performance } from "node:perf_hooks";
import { DatabaseSync } from "node:sqlite";
import worker from "./src/index.js";

const source = process.argv[2];
const RUNS = Number(process.argv[3] || 50);
if (!source) {
  console.error("usage: node cpu.mjs /path/to/telemetry.db [runs]");
  process.exit(2);
}
const PASSWORD = "cpu-test-password";   // made up, for this run only
const dir = mkdtempSync(join(tmpdir(), "cpu-"));
copyFileSync(source, join(dir, "t.db"));
const sqlite = new DatabaseSync(join(dir, "t.db"));
// the schema the Worker adds on top of the old file (the state table), in case the copy lacks it
sqlite.exec("CREATE TABLE IF NOT EXISTS state (key TEXT PRIMARY KEY, value TEXT NOT NULL)");

// Node 22 has no crypto.subtle.timingSafeEqual (workerd does); same comparison, only for this harness.
if (!crypto.subtle.timingSafeEqual) {
  const { timingSafeEqual } = await import("node:crypto");
  crypto.subtle.timingSafeEqual = (a, b) => timingSafeEqual(new Uint8Array(a instanceof ArrayBuffer ? a : a.buffer), new Uint8Array(b instanceof ArrayBuffer ? b : b.buffer));
}

// ---- the D1 stand-in, counting
const counts = { statements: 0, calls: 0, sqliteMs: 0 };
const timed = (fn) => {
  const t = performance.now();
  try {
    return fn();
  } finally {
    counts.sqliteMs += performance.now() - t;
  }
};
const meta = (changes = 0) => ({ changes, duration: 0, rows_read: 0, rows_written: 0 });
class Statement {
  constructor(sql) { this.sql = sql; this.args = []; }
  bind(...args) { this.args = args; return this; }
  _run(kind) {
    const s = sqlite.prepare(this.sql);
    // node:sqlite binds a numbered parameter (?1) by name, not by position
    const used = new Set([...this.sql.matchAll(/\?(\d+)/g)].map((m) => m[1]));
    const named = Object.fromEntries(this.args.map((v, i) => ["?" + (i + 1), v]).filter(([k]) => used.has(k.slice(1))));
    if (kind === "all") return { results: s.all(named), success: true, meta: meta() };
    const r = s.run(named);
    return { results: [], success: true, meta: meta(Number(r.changes)) };
  }
  async all() { counts.calls++; counts.statements++; return timed(() => this._run("all")); }
  async first(col) { const { results } = await this.all(); const row = results[0] ?? null; return col && row ? row[col] : row; }
  async run() { counts.calls++; counts.statements++; return timed(() => this._run("run")); }
}
const DB = {
  prepare: (sql) => new Statement(sql),
  async batch(statements) {
    counts.calls++;
    counts.statements += statements.length;
    return timed(() => {
      sqlite.exec("BEGIN");
      try {
        const out = statements.map((st) => (/^\s*(SELECT|WITH)/i.test(st.sql) ? st._run("all") : st._run("run")));
        sqlite.exec("COMMIT");
        return out;
      } catch (e) {
        sqlite.exec("ROLLBACK");
        throw e;
      }
    });
  },
};

// ---- fake outside world for the daily job
let fetches = 0;
function fakeFetch(url, init = {}) {
  fetches++;
  const u = String(url);
  let body;
  if (u.includes("api.github.com")) {
    // 100 releases, each with 12 assets (the most the first page can hold), like a long-lived project
    body = Array.from({ length: 100 }, (_, i) => ({
      tag_name: `v0.${i}.0`, draft: false,
      assets: Array.from({ length: 12 }, (_, k) => ({ name: ["JeffOffice-Setup-x64.exe", "JeffPub.dmg", "jeffpub_1_amd64.deb", "JeffDeck.AppImage"][k % 4], download_count: 1000 + i + k })),
    }));
  } else if (u.includes("api.cloudflare.com")) {
    // 10,000 groups is the most one query can return
    const groups = Array.from({ length: 10000 }, (_, i) => ({ count: 1 + (i % 7), dimensions: { clientRequestPath: i % 3 ? `/pool/main/j/jeffpub/jeffpub_0.${i % 90}.0_amd64.deb` : "/dists/stable/InRelease", clientCountryName: ["DE", "US", "FR", "JP", "BR"][i % 5], edgeResponseStatus: i % 11 ? 200 : 404 } }));
    body = { data: { viewer: { zones: [{ httpRequestsAdaptiveGroups: groups }] } } };
  } else {
    body = {};
  }
  return Promise.resolve(new Response(JSON.stringify(body), { status: 200, headers: { "content-type": "application/json" } }));
}
globalThis.fetch = fakeFetch;
if (!process.env.SHOW_LOGS) console.log = () => {};   // the Worker's one-line logs

// ---- measuring
const env = { DB, STATS_PASSWORD: PASSWORD, CF_ANALYTICS_TOKEN: "made-up-token" };
const auth = "Basic " + Buffer.from("x:" + PASSWORD).toString("base64");
const request = (path, init = {}) => {
  // workerd gives a POST its Content-Length from the wire; a Request built here has none, so it is set the way a client would
  if (init.body !== undefined) init = { ...init, headers: { ...init.headers, "content-length": String(Buffer.byteLength(init.body)) } };
  return Object.assign(new Request("https://telemetry.test" + path, init), { cf: { country: "DE" } });
};

async function once(make, call) {
  counts.statements = counts.calls = 0; counts.sqliteMs = 0; fetches = 0;
  const c0 = process.cpuUsage(), t0 = performance.now();
  const r = await call(make());
  const c1 = process.cpuUsage(c0), wall = performance.now() - t0;
  const cpu = (c1.user + c1.system) / 1000;
  return { status: r && r.status, cpu, js: Math.max(0, cpu - counts.sqliteMs), sqlite: counts.sqliteMs, statements: counts.statements, calls: counts.calls, fetches, wall };
}
const median = (a) => [...a].sort((x, y) => x - y)[Math.floor(a.length / 2)];
async function measure(label, make, call, runs = RUNS) {
  const first = await once(make, call);
  const rest = [];
  for (let i = 0; i < runs; i++) rest.push(await once(make, call));
  const js = rest.map((r) => r.js);
  process.stdout.write(
    `${label.padEnd(34)} status ${first.status}  first ${first.js.toFixed(1)} ms   median ${median(js).toFixed(1)} ms   slowest ${Math.max(...js).toFixed(1)} ms   ` +
    `(SQLite ${median(rest.map((r) => r.sqlite)).toFixed(1)} ms, not counted)   D1 statements ${first.statements} in ${first.calls} calls, outside requests ${first.fetches}\n`);
}

const doc = (n) => ({ install: crypto.randomUUID(), version: "0.9.1", os: "linux", osVersion: "Ubuntu 24.04", lang: "en-US", launches: 1, counts: Object.fromEntries(Array.from({ length: n }, (_, i) => [`feature.number.${i}`, i + 1])) });
const ping = (n) => () => request("/v1/ping", { method: "POST", body: JSON.stringify(doc(n)) });
const report = () => request("/v1/crash", { method: "POST", body: JSON.stringify({ install: crypto.randomUUID(), version: "0.6.5", os: "windows", kind: "exception", code: 3221225477,
  frames: Array.from({ length: 20 }, (_, i) => ({ module: "JeffPub.exe", offset: 6699 + i })), when: new Date().toISOString().slice(0, 10) }) });
const run = (fn) => (req) => fn(req, env);

await measure("ping, 3 counts", ping(3), run((r, e) => worker.fetch(r, e)));
await measure("ping, 40 counts", ping(40), run((r, e) => worker.fetch(r, e)));
await measure("ping, 400 counts (the most)", ping(400), run((r, e) => worker.fetch(r, e)));
await measure("crash report, 20 frames", report, run((r, e) => worker.fetch(r, e)));
for (const days of [7, 30, 90]) {
  await measure(`/stats?days=${days}`, () => request(`/stats?days=${days}`, { headers: { Authorization: auth } }), run((r, e) => worker.fetch(r, e)));
}
await measure("/crashes", () => request("/crashes", { headers: { Authorization: auth } }), run((r, e) => worker.fetch(r, e)));
await measure("the public page", () => request("/"), run((r, e) => worker.fetch(r, e)));
await measure("daily job (no Snap login set)", () => ({}), () => worker.scheduled({ cron: "37 4 * * *", scheduledTime: Date.now() }, env, { waitUntil() {} }), 10);

sqlite.close();
rmSync(dir, { recursive: true, force: true });
