// The collector over HTTP: the real Worker in Miniflare, a real D1 database, requests like the apps' and the owner's.
import test, { after, before, beforeEach, describe } from "node:test";
import assert from "node:assert/strict";
import { INSTALL, crash, ping, rows, startWorker } from "./helpers.js";
import { MAX_BODY } from "../src/parse.js";
import { utcToday } from "../src/util.js";

let w;
before(async () => { w = await startWorker(); });
after(async () => { await w.stop(); });
beforeEach(async () => { await w.db.prepare("DELETE FROM crashes").run(); });

const day = (offset = 0) => { const d = new Date(); d.setUTCDate(d.getUTCDate() + offset); return utcToday(d); };
const status = async (path, body, extra) => (await w.post(path, body, extra)).status;
const sendPing = (over, extra) => status("/v1/ping", ping(over), extra);
const sendCrash = (over) => status("/v1/crash", crash(over));
const crashRows = (where = "1", ...args) => rows(w.db, `SELECT received, happened, install, version, os, kind, code, frames FROM crashes WHERE ${where} ORDER BY id`, ...args);
const appRows = (table, install, app) => rows(w.db, `SELECT * FROM ${table} WHERE install = ?1 AND app = ?2`, install, app);

describe("pings", () => {
  test("add up by day", async () => {
    assert.equal(await sendPing(), 204);
    assert.equal(await sendPing({ counts: { "file.open.pub": 3 } }), 204);
    const [{ launches }] = await rows(w.db, "SELECT launches FROM pings WHERE install = ?1", INSTALL);
    const [{ n }] = await rows(w.db, "SELECT SUM(n) AS n FROM counts WHERE install = ?1 AND feature = 'file.open.pub'", INSTALL);
    assert.equal(launches, 2);
    assert.equal(n, 5);
  });

  test("a ping with no app is JeffPub's", async () => {
    const install = crypto.randomUUID();
    assert.ok(!("app" in ping()));
    assert.equal(await sendPing({ install }), 204);
    assert.equal((await appRows("pings", install, "jeffpub")).length, 1);
    assert.deepEqual(await appRows("pings", install, "jeffdeck"), []);
    assert.equal(await sendPing({ install, app: "jeffpub", counts: { "file.open.pub": 1 } }), 204);
    assert.equal((await appRows("pings", install, "jeffpub"))[0].launches, 2);
  });

  test("each app has its own ping and counts for the day", async () => {
    const install = crypto.randomUUID();
    assert.equal(await sendPing({ install, app: "jeffpub", launches: 2, counts: { "file.open.pub": 3 } }), 204);
    assert.equal(await sendPing({ install, app: "jeffdeck", launches: 1, counts: { "file.open.pptx": 4, "file.save": 1 } }), 204);
    assert.equal(await sendPing({ install, app: "jeffdeck", launches: 1, counts: { "file.open.pptx": 1 } }), 204);
    assert.deepEqual(await rows(w.db, "SELECT app, launches FROM pings WHERE install = ?1 ORDER BY app", install),
      [{ app: "jeffdeck", launches: 2 }, { app: "jeffpub", launches: 2 }]);
    assert.deepEqual(await rows(w.db, "SELECT app, feature, n FROM counts WHERE install = ?1 ORDER BY app, feature", install), [
      { app: "jeffdeck", feature: "file.open.pptx", n: 5 }, { app: "jeffdeck", feature: "file.save", n: 1 }, { app: "jeffpub", feature: "file.open.pub", n: 3 }]);
  });

  test("the app is checked", async () => {
    const install = crypto.randomUUID();
    for (const bad of ["", "JeffDeck", "jeffdeck1", "jeff-deck", "jeff deck", "jeffdeck\n", "jeffmail", "x", "a".repeat(17),
      "../jeffpub", 5, null, true, ["jeffdeck"], { jeffdeck: 1 }, "constructor", "toString"]) {
      assert.equal(await sendPing({ install, app: bad }), 400, JSON.stringify(bad));
    }
    assert.equal((await rows(w.db, "SELECT COUNT(*) AS n FROM pings WHERE install = ?1", install))[0].n, 0);
  });

  test("bad pings are refused", async () => {
    assert.equal(await sendPing({ install: "not-a-uuid" }), 400);
    assert.equal(await sendPing({ counts: { "C:\\Users\\jeff\\letter.pub": 1 } }), 400);
    assert.equal(await sendPing({ counts: { x: -1 } }), 400);
    assert.equal(await sendPing({ lang: "<script>" }), 400);
    assert.equal(await status("/v1/ping", "{not json"), 400);
    assert.equal(await status("/v1/ping", "[".repeat(16000)), 400);   // nested too deep for the parser
    assert.equal(await status("/v1/ping", "x".repeat(MAX_BODY + 1)), 413);
  });

  test("a JSON true or false where a number belongs is refused, and so are strings and floats", async () => {
    for (const launches of [true, false, "1", 1.5, null, -1, 1001, [1], {}]) assert.equal(await sendPing({ launches }), 400, JSON.stringify(launches));
    for (const v of [true, "5", 2.5, null, -1, 100001]) assert.equal(await sendPing({ counts: { "a.b": v } }), 400, JSON.stringify(v));
    assert.equal(await sendPing({ launches: 1000, counts: { "a.b": 100000 } }), 204);
    assert.equal(await sendPing({ launches: 0, counts: {} }), 204);
    assert.equal(await sendPing({ counts: [] }), 400);
    assert.equal(await sendPing({ counts: null }), 400);
  });

  test("up to 400 counts are stored, no more", async () => {
    const many = (n) => Object.fromEntries(Array.from({ length: n }, (_, i) => [`f${i}`, 1]));
    const install = crypto.randomUUID();
    assert.equal(await sendPing({ install, counts: many(400) }), 204);
    assert.equal((await rows(w.db, "SELECT COUNT(*) AS n FROM counts WHERE install = ?1", install))[0].n, 400);
    assert.equal(await sendPing({ install: crypto.randomUUID(), counts: many(401) }), 400);
  });

  test("a count of 0 is not stored", async () => {
    const install = crypto.randomUUID();
    assert.equal(await sendPing({ install, counts: { "a.b": 0, "c.d": 2 } }), 204);
    assert.deepEqual(await rows(w.db, "SELECT feature, n FROM counts WHERE install = ?1", install), [{ feature: "c.d", n: 2 }]);
  });

  test("a ping and its counts are stored together or not at all", async () => {
    const install = crypto.randomUUID();
    await w.db.prepare("CREATE TRIGGER refuse_counts BEFORE INSERT ON counts BEGIN SELECT RAISE(ABORT, 'no'); END").run();
    try {
      assert.equal(await sendPing({ install }), 500);
      assert.deepEqual(await appRows("pings", install, "jeffpub"), []);
    } finally {
      await w.db.prepare("DROP TRIGGER refuse_counts").run();
    }
    assert.equal(await sendPing({ install }), 204);
    assert.equal((await appRows("counts", install, "jeffpub")).length, 2);
  });

  test("the country is the one Cloudflare names, and only a real one", async () => {
    const country = async (cf) => {
      const install = crypto.randomUUID();
      assert.equal(await sendPing({ install }, { cf }), 204);
      return (await appRows("pings", install, "jeffpub"))[0].country;
    };
    assert.equal(await country({ country: "DE" }), "DE");
    assert.equal(await country({ country: "US" }), "US");
    for (const bad of ["XX", "T1", "de", "USA", "D", "", "1A"]) assert.equal(await country({ country: bad }), null, String(bad));
  });

  test("a same-day ping keeps the newest known country", async () => {
    const install = crypto.randomUUID();
    for (const country of ["US", "XX", "CA", "T1"]) assert.equal(await sendPing({ install, counts: {} }, { cf: { country } }), 204);
    assert.deepEqual((await appRows("pings", install, "jeffpub")).map((r) => r.country), ["CA"]);
  });

  test("the address is never read, stored, or logged", async () => {
    const addresses = ["8.8.8.8", "2a00::77", "203.0.113.9", "198.51.100.4"];
    const install = crypto.randomUUID();
    w.logs.length = 0;
    const headers = { "CF-Connecting-IP": addresses[0], "X-Real-IP": addresses[1], "X-Forwarded-For": addresses[2], "True-Client-IP": addresses[3] };
    assert.equal(await sendPing({ install }, { headers: { ...headers, "Content-Type": "application/json" }, cf: { country: "DE" } }), 204);
    await w.get(`/stats?x=${addresses[0]}`, "secret", { headers });
    await w.post("/v1/crash", crash({ install }), { headers });
    assert.equal((await appRows("pings", install, "jeffpub"))[0].country, "DE");   // the header's address plays no part
    const everything = JSON.stringify(await Promise.all(["pings", "counts", "crashes", "downloads", "state"].map((t) => rows(w.db, `SELECT * FROM ${t}`))));
    const logged = w.logs.join("\n");
    for (const ip of addresses) {
      assert.ok(!everything.includes(ip), ip);
      assert.ok(!logged.includes(ip), ip);
    }
    assert.ok(!logged.includes(install));
  });

  test("a failure logs only its type, not the request", async () => {
    const install = crypto.randomUUID();
    w.logs.length = 0;
    await w.db.prepare("CREATE TRIGGER refuse_counts BEFORE INSERT ON counts BEGIN SELECT RAISE(ABORT, 'secret reason'); END").run();
    try {
      assert.equal(await sendPing({ install }), 500);
    } finally {
      await w.db.prepare("DROP TRIGGER refuse_counts").run();
    }
    const logged = w.logs.join("\n");
    assert.match(logged, /request failed: \w+/);
    assert.ok(!logged.includes(install));
    assert.ok(!logged.includes("secret reason"));
  });
});

describe("crash reports", () => {
  test("a good report is stored", async () => {
    const install = crypto.randomUUID();
    assert.equal(await sendCrash({ install }), 204);
    const [row] = await crashRows("install = ?1", install);
    assert.equal(row.received, utcToday());
    assert.equal(row.happened, utcToday());
    assert.deepEqual([row.version, row.os, row.kind, row.code], ["0.6.5", "windows", "exception", 0xC0000005]);
    assert.equal(row.frames, '[{"module":"JeffPub.exe","offset":6699},{"module":"ntdll.dll","offset":652193}]');
  });

  test("a report says which app crashed", async () => {
    const [a, b, c] = [crypto.randomUUID(), crypto.randomUUID(), crypto.randomUUID()];
    assert.equal(await sendCrash({ install: a }), 204);                      // no app: JeffPub's, as before
    assert.equal(await sendCrash({ install: b, app: "jeffpub" }), 204);
    assert.equal(await sendCrash({ install: c, app: "jeffdeck" }), 204);
    const apps = Object.fromEntries((await rows(w.db, "SELECT install, app FROM crashes")).map((r) => [r.install, r.app]));
    assert.deepEqual(apps, { [a]: "jeffpub", [b]: "jeffpub", [c]: "jeffdeck" });
  });

  test("a report with a bad app is refused", async () => {
    for (const bad of ["", "JeffDeck", "jeffdeck1", "jeff deck", "jeffdeck\n", "jeffmail", "x", "a".repeat(17), "../jeffpub", 5, null, true, ["jeffdeck"], "constructor"]) {
      assert.equal(await sendCrash({ app: bad }), 400, JSON.stringify(bad));
    }
    assert.deepEqual(await crashRows(), []);
  });

  test("signals and signed Windows codes are accepted", async () => {
    assert.equal(await sendCrash({ kind: "signal", code: 11, os: "linux", frames: [] }), 204);
    assert.equal(await sendCrash({ code: -1073741819 }), 204);
    assert.equal(await sendCrash({ code: 0 }), 204);
    assert.deepEqual((await crashRows()).map((r) => r.code), [11, -1073741819, 0]);
  });

  test("the table holds no free text", async () => {
    const columns = (await rows(w.db, "SELECT name FROM pragma_table_info('crashes')")).map((r) => r.name);
    assert.deepEqual(columns, ["id", "received", "happened", "install", "version", "os", "kind", "code", "frames", "app"]);
  });

  test("bad crash reports are refused", async () => {
    const today = utcToday();
    const bad = {
      install: ["not-a-uuid", "", 5, null, "0F8FAD5B-D9CB-469F-A165-70867728950E", INSTALL + "x", INSTALL + "\n"],
      version: ["", "1".repeat(21), "1.0 beta", "../1", "0.6.5\n", 5, null, ["0.6.5"]],
      os: ["", "Windows", "win dows", "windows10", "windows\n", "a".repeat(17), 5, null],
      kind: ["", "Signal", "crash", "assert", 1, null, ["signal"]],
      code: ["11", 1.5, true, null, [11], 2 ** 32, -(2 ** 31) - 1, 1e40],
      frames: ["ntdll.dll+0x1", { module: "a.dll", offset: 1 }, null, 5, Array(65).fill({ module: "a.dll", offset: 1 }), ["ntdll.dll+0x1"], [null], [[]],
        [{ module: "a.dll" }], [{ offset: 1 }], [{}], [{ module: "a.dll", offset: 1, path: "C:\\Users\\jeff" }], [{ module: "a.dll", offset: 1, name: "x" }]],
      when: ["", "2026-13-01", "2026-02-30", "20261011", "2026-10-11T10:00:00", " " + today, today + "\n", "Oct 11 2026", 20261011, null,
        day(1), day(400), day(-31), "0001-01-01", "0000-01-01", "٢٠٢٦-١٠-١١"],
    };
    const modules = ["a/b.dll", "a\\b.dll", "C:\\Windows\\ntdll.dll", "/usr/lib/libc.so.6", "..\\x.dll", "../x.so", "", "x".repeat(65), "ntdll dll",
      "n\u00fcll.dll", "a\nb", "<b>.dll", "a:b", "a,b", 5, null, ["a.dll"]];
    const offsets = [-1, 2 ** 48, 1e30, 1.5, "16", true, null, [1]];
    for (const [field, values] of Object.entries(bad)) for (const value of values) assert.equal(await sendCrash({ [field]: value }), 400, `${field}=${JSON.stringify(value)}`);
    for (const module of modules) assert.equal(await sendCrash({ frames: [{ module, offset: 1 }] }), 400, JSON.stringify(module));
    for (const offset of offsets) assert.equal(await sendCrash({ frames: [{ module: "a.dll", offset }] }), 400, JSON.stringify(offset));
    assert.deepEqual(await crashRows(), []);
  });

  test("missing and unknown fields are refused", async () => {
    for (const field of ["install", "version", "os", "kind", "code", "frames", "when"]) {
      const report = crash();
      delete report[field];
      assert.equal(await status("/v1/crash", report), 400, field);
    }
    for (const extra of ["message", "text", "note", "path", "osVersion", "lang", "counts", "Install"]) assert.equal(await sendCrash({ [extra]: "hello" }), 400, extra);
    assert.deepEqual(await crashRows(), []);
  });

  test("whole bodies that are not reports are refused", async () => {
    for (const body of ["{not json", "null", "[]", '"text"', "5", "{}", '[{"install": 1}]', "[".repeat(10000), "1".repeat(5000)]) {
      assert.equal(await status("/v1/crash", body), 400, body.slice(0, 20));
    }
    assert.equal(await status("/v1/crash", new Uint8Array([0xff, 0xfe, 0x00])), 400);   // not UTF-8
    assert.equal(await status("/v1/crash", ""), 400);                                      // empty: no length
    assert.equal(await status("/v1/crash", "x".repeat(MAX_BODY + 1)), 413);
    assert.deepEqual(await crashRows(), []);
  });

  test("the biggest good report fits the body limit", async () => {
    const frames = Array(64).fill({ module: "m".repeat(64), offset: 2 ** 48 - 1 });
    const body = JSON.stringify(crash({ frames }), null, 2);
    assert.ok(body.length < MAX_BODY);
    assert.equal(await status("/v1/crash", body), 204);
  });

  test("ten reports a day are stored per install", async () => {
    const install = crypto.randomUUID();
    const answers = [];
    for (let i = 0; i < 12; i++) answers.push(await sendCrash({ install, code: i }));
    assert.deepEqual(answers, [...Array(10).fill(204), 202, 202]);
    assert.equal((await crashRows("install = ?1", install)).length, 10);
    assert.equal(await sendCrash(), 204);
    assert.equal(await sendCrash({ install }), 202);
    assert.equal((await crashRows("install = ?1", install)).length, 10);
  });

  test("the limit holds when reports arrive at the same moment", async () => {
    const install = crypto.randomUUID();
    const answers = await Promise.all(Array.from({ length: 30 }, (_, i) => sendCrash({ install, code: i })));
    assert.equal(answers.filter((s) => s === 204).length, 10);
    assert.equal(answers.filter((s) => s === 202).length, 20);
    assert.equal((await crashRows("install = ?1", install)).length, 10);
  });

  test("the limit is for each app of an install", async () => {
    const install = crypto.randomUUID();
    const answers = [];
    for (let i = 0; i < 11; i++) answers.push(await sendCrash({ install, app: "jeffdeck", code: i }));
    assert.deepEqual(answers, [...Array(10).fill(204), 202]);
    assert.equal(await sendCrash({ install, app: "jeffpub" }), 204);   // JeffPub's reports from the same install still get in
    assert.equal((await crashRows("install = ?1", install)).length, 11);
  });

  test("the limit starts over each day", async () => {
    const install = crypto.randomUUID();
    await w.db.prepare("INSERT INTO crashes (received, happened, install, version, os, kind, code, frames, app) " +
      "SELECT ?1, ?1, ?2, '1', 'windows', 'signal', value, '[]', 'jeffpub' FROM json_each(?3)").bind(day(-1), install, JSON.stringify([...Array(10).keys()])).run();
    assert.equal(await sendCrash({ install }), 204);   // yesterday's ten don't count today
    assert.equal((await crashRows("install = ?1", install)).length, 11);
  });
});

describe("the pages", () => {
  test("stats need the password", async () => {
    await sendPing();
    assert.equal((await w.get("/stats")).status, 401);
    assert.equal((await w.get("/stats", "wrong")).status, 401);
    assert.equal((await w.get("/stats", "secre")).status, 401);
    const challenge = await w.get("/stats");
    assert.equal(challenge.headers.get("www-authenticate"), 'Basic realm="JeffOffice usage"');
    assert.equal(challenge.text, "Password needed");
    const ok = await w.get("/stats", "secret");
    assert.equal(ok.status, 200);
    assert.equal(ok.headers.get("cache-control"), "no-store, no-transform");   // no-transform: Cloudflare adds no script
    assert.equal(ok.headers.get("content-type"), "text/html; charset=utf-8");
    assert.ok(ok.text.includes("0.1.37"));
    assert.ok(ok.text.includes("export.pdf"));
  });

  test("any user name works; the password is what follows the first colon", async () => {
    const withColon = { Authorization: "Basic " + Buffer.from("a:b:secret").toString("base64") };
    assert.equal((await w.get("/crashes", undefined, { headers: withColon })).status, 401);   // the password would be "b:secret"
    const plain = { Authorization: "Basic " + Buffer.from("anyone:secret").toString("base64") };
    assert.equal((await w.get("/crashes", undefined, { headers: plain })).status, 200);
    const noColon = { Authorization: "Basic " + Buffer.from("secret").toString("base64") };
    assert.equal((await w.get("/crashes", undefined, { headers: noColon })).status, 401);
    for (const header of ["Basic", "Basic ", "Bearer secret", "basic " + Buffer.from("a:secret").toString("base64"), "Basic !!!", "Basic " + Buffer.from([0xff, 0x3a, 0x73]).toString("base64")]) {
      assert.equal((await w.get("/crashes", undefined, { headers: { Authorization: header } })).status, 401, header);
    }
  });

  test("with no password set, nothing gets in", async () => {
    const open = await startWorker({ bindings: { STATS_PASSWORD: "" } });
    try {
      for (const password of ["", "secret", "undefined"]) assert.equal((await open.get("/stats", password)).status, 401);
      assert.equal((await open.get("/health")).status, 200);
    } finally {
      await open.stop();
    }
  });

  test("public pages", async () => {
    const health = await w.get("/health");
    assert.deepEqual([health.status, health.text], [200, "ok"]);
    const page = await w.get("/");
    assert.equal(page.headers.get("cache-control"), "no-transform");
    assert.equal(page.status, 200);
    assert.ok(page.text.includes("Never your files"));
  });

  test("the public page names every app", async () => {
    const text = (await w.get("/")).text.split(/\s+/).join(" ");
    assert.ok(text.includes("<title>JeffOffice usage statistics</title>"));
    assert.ok(text.includes("JeffPub, JeffDeck, JeffWrite, and JeffCrunch"));
    assert.ok(text.includes("which app"));
    assert.ok(!text.includes("JeffDeck sends no"));
  });

  test("the public page explains crash reports", async () => {
    const text = (await w.get("/")).text.toLowerCase().split(/\s+/).join(" ");
    for (const part of ["crash report", "next time it starts", "usage statistics are on", "documents", "names", "contents", "typed", "memory"]) assert.ok(text.includes(part), part);
  });

  test("the public page says why, links the notices, and says plainly where the country comes from", async () => {
    const { text: page } = await w.get("/");
    assert.ok(page.includes("Why we collect this"));
    assert.ok(page.indexOf("Why we collect this") < page.indexOf("<ul>"));
    for (const url of ["https://www.jeffoffice.com/privacy/", "https://www.jeffoffice.com/terms/", "https://github.com/JeffOffice/jeffoffice/blob/main/LICENSE",
      "https://www.jeffoffice.com/third-party/", "https://github.com/JeffOffice/jeffoffice/tree/main/server/telemetry"]) assert.ok(page.includes(`href="${url}"`), url);
    assert.ok(page.includes("Third-party licenses"));
    const flat = page.split(/\s+/).join(" ");
    assert.ok(flat.includes("Cloudflare, which runs this service, tells the program which country the connection came from."), "Cloudflare tells the program");
    assert.ok(flat.includes('The program keeps only the country (for example "DE") and never reads the address of the connection.'));
    assert.ok(flat.includes("It doesn't keep or log the address, and doesn't send it anywhere."));
    for (const gone of ["database that lives on the server", "works out", "db-ip", "DB-IP"]) assert.ok(!flat.includes(gone), gone);
  });

  test("stats are one dashboard with every section", async () => {
    await sendPing({ app: "jeffdeck", version: "8.8.1", counts: { "deck.only": 3 }, os: "macos", lang: "fr-FR" });
    const { status: code, text: page } = await w.get("/stats", "secret");
    assert.equal(code, 200);
    for (const text of ["<h1>JeffOffice usage</h1>", "Times are UTC", "Active per day", "Active, 30 days", "All apps", "Active installs by country", "Active installs, top countries",
      "Unknown:", "<h2>Version</h2>", "<h2>Operating system</h2>", "<h2>Language</h2>", "<h2>Top commands</h2>", "Show all", "Crashes by version",
      "d3@7.9.0", "topojson-client@3.1.0", "world-atlas@2.0.2", 'href="/stats?days=7"', 'href="/stats?days=90"', 'href="/crashes"',
      "var(--c-jeffdeck)", "8.8.1", "deck.only", "fr-FR", "JeffPub", "JeffDeck", "JeffWrite", "JeffCrunch"]) assert.ok(page.includes(text), text);
    assert.equal((await w.get("/stats?days=7", "secret")).status, 200);
    assert.ok((await w.get("/stats?days=90", "secret")).text.includes("Active, 90 days"));
  });

  test("the footer says the country comes from Cloudflare and names no list or database", async () => {
    const { text: page } = await w.get("/stats", "secret");
    assert.ok(page.includes("Download counts from GitHub, Cloudflare, and the Snap Store. Each message&#x27;s country comes from Cloudflare when the message arrives.<br>"));
    for (const gone of ["db-ip", "DB-IP", "Country list", "geolocation"]) assert.ok(!page.includes(gone), gone);
  });

  test("the map keeps its space while it loads", async () => {
    const { text: page } = await w.get("/stats", "secret");
    assert.ok(page.includes('<div class="mapbox"><svg id="map" viewBox="0 0 960 480"'));
    assert.ok(page.includes("aspect-ratio:2/1"));
    assert.ok(page.includes("Loading the map"));
    assert.ok(page.includes(".mapbox p[hidden]{display:none}"));
  });

  test("each download row names its source", async () => {
    const { text: page } = await w.get("/stats", "secret");
    assert.equal(page.split('<span class="delta">GitHub releases</span>').length - 1, 3);
    assert.ok(page.includes('<span class="delta">apt.jeffoffice.com</span>'));
    assert.ok(page.includes('<span class="delta">snapcraft.io</span>'));
  });

  test("stats take no app filter", async () => {
    assert.equal((await w.get("/stats?app=jeffdeck", "secret")).status, 404);
  });

  test("an app or period that is not known has no page, and the password still comes first", async () => {
    for (const path of ["/stats?app=jeffmail", "/stats?app=", "/stats?app=JeffDeck", "/stats?app=jeffdeck&app=x", "/crashes?app=jeffmail", "/crashes?app=%00",
      "/crashes?app=constructor", "/crashes?app", "/crashes?app=jeffpub&app=jeffpub", "/stats?days=10", "/stats?days=", "/stats?days=7&days=30", "/stats?days=07"]) {
      assert.equal((await w.get(path, "secret")).status, 404, path);
    }
    assert.equal((await w.get("/stats?days=%37", "secret")).status, 200);   // "%37" is "7"
    assert.equal((await w.get("/stats?app=jeffdeck")).status, 401);
    assert.equal((await w.get("/stats?other=1", "secret")).status, 200);
  });

  test("unknown paths, other methods, and HEAD", async () => {
    for (const path of ["/nope", "/stats/", "/crashes/", "/health/", "/v1/ping", "/v1/crash", "/%73tats"]) assert.equal((await w.get(path, "secret")).status, 404, path);
    assert.equal((await w.post("/v1/crashes", crash())).status, 404);
    assert.equal((await w.post("/v1/ping/x", ping())).status, 404);
    assert.equal((await w.post("/stats", "x")).status, 404);
    assert.equal((await w.run("PUT", "/v1/ping", { body: "x" })).status, 501);
    assert.equal((await w.run("DELETE", "/v1/ping")).status, 501);
    assert.equal((await w.run("OPTIONS", "/")).status, 501);
    const head = await w.head("/health");
    assert.deepEqual([head.status, head.text, head.headers.get("content-length")], [200, "", "2"]);
    const headStats = await w.head("/stats", "secret");
    assert.deepEqual([headStats.status, headStats.text], [200, ""]);
    assert.ok(Number(headStats.headers.get("content-length")) > 1000);
    assert.equal((await w.head("/stats")).status, 401);
    assert.equal((await w.head("/nope")).status, 404);
    assert.equal((await w.post("/v1/ping?x=1", ping())).status, 204);   // a query string doesn't change the route
  });

  test("a body needs a length, and no more than 16 KB", async () => {
    assert.equal(await status("/v1/ping", ""), 400);
    const exact = JSON.stringify(ping({ lang: "" })).padEnd(MAX_BODY, " ");
    assert.equal(exact.length, MAX_BODY);
    assert.equal(await status("/v1/ping", exact), 204);       // exactly the limit is fine (spaces are JSON whitespace)
    assert.equal(await status("/v1/ping", exact + " "), 413);
    assert.equal(await status("/v1/crash", exact + " "), 413);
    // No Content-Length (a chunked body): the Python collector answered 400, so does this one.
    const stream = new ReadableStream({ start(c) { c.enqueue(new TextEncoder().encode(JSON.stringify(ping()))); c.close(); } });
    const chunked = await w.mf.dispatchFetch("http://telemetry.test/v1/ping", { method: "POST", body: stream, duplex: "half" });
    assert.equal(chunked.status, 400);
  });

  test("crashes page needs the password", async () => {
    await sendCrash();
    assert.equal((await w.get("/crashes")).status, 401);
    assert.equal((await w.get("/crashes", "wrong")).status, 401);
    const answer = await w.get("/crashes", "secret");
    assert.equal(answer.status, 200);
    assert.ok(answer.text.includes("ntdll.dll+0x9f3a1"));
  });

  test("crashes page groups identical frames", async () => {
    const same = [{ module: "JeffPub.exe", offset: 0x1A2B }, { module: "Qt6Core.dll", offset: 0x4D2 }];
    const other = [{ module: "libfoo.so.6", offset: 0xBEEF }];
    const installs = Array.from({ length: 4 }, () => crypto.randomUUID());
    await sendCrash({ install: installs[0], frames: same, version: "0.6.5" });
    await sendCrash({ install: installs[1], frames: same, version: "0.6.6", os: "macos" });
    await sendCrash({ install: installs[2], frames: other, kind: "signal", code: 11, os: "linux" });
    await sendCrash({ install: installs[3], frames: same, version: "0.6.5" });
    const { status: code, text: page } = await w.get("/crashes", "secret");
    assert.equal(code, 200);
    const count = (s) => page.split(s).length - 1;
    assert.equal(count("JeffPub.exe+0x1a2b"), 1);
    assert.equal(count("Qt6Core.dll+0x4d2"), 1);
    assert.equal(count("libfoo.so.6+0xbeef"), 1);
    for (const part of ["<td>3</td>", "<td>1</td>", "0.6.5, 0.6.6", "macOS", "0xC0000005", "<td>signal</td><td>11</td>"]) assert.ok(page.includes(part), part);
    for (const install of installs) assert.ok(!page.includes(install));
  });

  test("crashes page lists the newest hundred", async () => {
    for (let i = 0; i < 105; i++) await sendCrash({ install: crypto.randomUUID(), frames: [{ module: "a.dll", offset: i }] });
    const { status: code, text: page } = await w.get("/crashes", "secret");
    assert.equal(code, 200);
    assert.equal(page.split("a.dll+0x").length - 1, 100);
    assert.ok(page.includes("a.dll+0x68<"));
    assert.ok(!page.includes("a.dll+0x4<"));
    assert.ok(page.includes("a.dll+0x5<"));
  });

  test("crashes page with no reports, and one with no frames", async () => {
    assert.ok((await w.get("/crashes", "secret")).text.includes("none yet"));
    await sendCrash({ frames: [] });
    const { text: page } = await w.get("/crashes", "secret");
    assert.ok(page.includes("<td>1</td>"));
    assert.ok(page.includes("<td><i>no frames</i></td></tr>"));
  });

  test("stats count crashes per version for 30 days", async () => {
    await sendCrash({ version: "9.9.9" });
    await sendCrash({ version: "9.9.9" });
    await sendCrash({ version: "9.9.9", install: INSTALL });
    await sendCrash({ version: "9.9.9", install: INSTALL });
    await sendCrash({ version: "9.9.8" });
    await w.db.prepare("INSERT INTO crashes (received, happened, install, version, os, kind, code, frames, app) VALUES (?1, ?1, ?2, '8.8.8', 'windows', 'signal', 1, '[]', 'jeffpub')")
      .bind(day(-30), crypto.randomUUID()).run();
    const { status: code, text: page } = await w.get("/stats", "secret");
    assert.equal(code, 200);
    assert.ok(page.includes("Crashes"));
    assert.ok(page.includes('<td>9.9.9</td><td class="r">4</td><td class="r">3</td>'));
    assert.ok(page.includes('<td>9.9.8</td><td class="r">1</td><td class="r">1</td>'));
    assert.ok(!page.includes("8.8.8"));
    assert.ok(page.includes('href="/crashes"'));
  });

  test("stats count each app's crashes apart", async () => {
    await sendCrash({ app: "jeffdeck", version: "6.6.6" });
    await sendCrash({ app: "jeffdeck", version: "6.6.6" });
    await sendCrash({ app: "jeffpub", version: "6.6.5" });
    const { text: page } = await w.get("/stats", "secret");
    assert.ok(page.includes('<td>6.6.6</td><td class="r">2</td><td class="r">2</td>'));
  });

  test("stats say so when nothing crashed", async () => {
    assert.ok((await w.get("/stats", "secret")).text.includes("No crashes in this period"));
  });

  test("crashes are split by app", async () => {
    await sendCrash({ app: "jeffpub", frames: [{ module: "JeffPub.exe", offset: 0x1A2B }] });
    await sendCrash({ app: "jeffdeck", frames: [{ module: "JeffDeck.exe", offset: 0x3C4D }], version: "8.8.2" });
    await sendCrash({ frames: [{ module: "JeffPub.exe", offset: 0x1A2B }] });   // no app: JeffPub's
    const [pub, deck, everyone] = (await Promise.all(["/crashes?app=jeffpub", "/crashes?app=jeffdeck", "/crashes"].map((p) => w.get(p, "secret")))).map((r) => r.text);
    assert.ok(everyone.includes("JeffPub.exe") && everyone.includes("JeffDeck.exe"));
    assert.ok(pub.includes("JeffPub.exe+0x1a2b") && !pub.includes("JeffDeck.exe"));
    assert.ok(pub.includes("<td>2</td>"));   // the two JeffPub reports share a row
    assert.ok(deck.includes("JeffDeck.exe+0x3c4d") && !deck.includes("JeffPub.exe"));
    assert.ok(deck.includes("<h1>JeffDeck: crashes</h1>"));
    for (const page of [pub, deck]) {
      assert.ok(page.includes('href="/crashes?app=jeffpub"'));
      assert.ok(page.includes('href="/crashes?app=jeffdeck"'));
    }
  });
});
