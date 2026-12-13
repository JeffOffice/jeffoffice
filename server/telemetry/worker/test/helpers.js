// Shared test setup: a real Worker running locally in Miniflare (workerd) with an empty D1 database, a fake
// outside world (every outbound request is answered by the test, never sent), and small request helpers.
import { Miniflare, convertV4MiniflareOptions } from "miniflare";
import { readFileSync, readdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

export const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
export const INSTALL = "0f8fad5b-d9cb-469f-a165-70867728950e";
export const PASSWORD = "secret";
export const COMPATIBILITY_DATE = "2026-11-01";

/** The Worker's source files, the entry point first. Miniflare 5 doesn't follow imports by itself. */
function workerModules() {
  const files = readdirSync(join(ROOT, "src")).filter((f) => f.endsWith(".js") && f !== "index.js");
  return ["index.js", ...files].map((f) => ({ type: "ESModule", path: join(ROOT, "src", f) }));
}

/** The statements of the migration file, one by one. */
export function migrationStatements(file = "0001_init.sql") {
  const sql = readFileSync(join(ROOT, "migrations", file), "utf8").replace(/^--.*$/gm, "");
  return sql.split(";").map((s) => s.trim()).filter(Boolean);
}

export async function applyMigrations(db) {
  for (const sql of migrationStatements()) await db.prepare(sql).run();
}

/**
 * Starts the Worker. Options: bindings (secrets as plain strings, STATS_PASSWORD set unless overridden),
 * outbound(request) -> Response for anything the Worker fetches (default: refuse and record it).
 * Returns { mf, db, logs, outbound, get, head, post, scheduled, stop } where `logs` collects what the Worker printed.
 */
export async function startWorker({ bindings = {}, outbound } = {}) {
  const logs = [];
  const outboundCalls = [];
  const mf = new Miniflare(convertV4MiniflareOptions({
    modules: workerModules(),
    modulesRoot: join(ROOT, "src"),
    compatibilityDate: COMPATIBILITY_DATE,
    d1Databases: { DB: "test-db" },
    bindings: { STATS_PASSWORD: PASSWORD, ...bindings },
    cf: false,                       // never fetch Cloudflare's cf.json; each request says its own
    telemetry: { enabled: false },
    logRequests: false,
    handleStructuredLogs: (log) => logs.push(String(log.message)),
    outboundService: async (request) => {
      outboundCalls.push({ url: request.url, method: request.method, headers: Object.fromEntries(request.headers), body: await request.text() });
      return outbound ? outbound(request) : new Response("refused by the test", { status: 500 });
    },
  }));
  let db;
  try {
    await mf.ready;
    db = await mf.getD1Database("DB");
    await applyMigrations(db);
  } catch (e) {
    await mf.dispose();
    throw e;
  }

  const basic = (password) => ({ Authorization: "Basic " + Buffer.from("jeff:" + password).toString("base64") });
  const run = async (method, path, { password, body, headers = {}, cf } = {}) => {
    const response = await mf.dispatchFetch("http://telemetry.test" + path, {
      method, body, headers: { ...(password === undefined ? {} : basic(password)), ...headers }, cf,
    });
    return { status: response.status, headers: response.headers, text: await response.text() };
  };
  return {
    mf, db, logs, outboundCalls,
    basic,
    get: (path, password, extra) => run("GET", path, { password, ...extra }),
    head: (path, password, extra) => run("HEAD", path, { password, ...extra }),
    post: (path, body, extra) => run("POST", path, { body: typeof body === "string" || body instanceof Uint8Array ? body : JSON.stringify(body), ...extra }),
    run,
    async scheduled() {
      const worker = await mf.getWorker();
      return worker.scheduled({ cron: "37 4 * * *" });
    },
    stop: () => mf.dispose(),
  };
}

export function ping(over = {}) {
  return { install: INSTALL, version: "0.1.37", os: "windows", osVersion: "10.0.22631", lang: "en-US", launches: 1,
    counts: { "file.open.pub": 2, "export.pdf": 1 }, ...over };
}

export function crash(over = {}) {
  return { install: crypto.randomUUID(), version: "0.6.5", os: "windows", kind: "exception", code: 0xC0000005,
    frames: [{ module: "JeffPub.exe", offset: 0x1A2B }, { module: "ntdll.dll", offset: 0x9F3A1 }],
    when: new Date().toISOString().slice(0, 10), ...over };
}

export const rows = async (db, sql, ...args) => (await db.prepare(sql).bind(...args).all()).results;
