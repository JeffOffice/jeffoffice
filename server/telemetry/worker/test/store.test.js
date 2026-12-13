// The database layer, called directly with Miniflare's D1: the schema, purging, adding up, and the stats numbers.
import test, { after, before, beforeEach, describe } from "node:test";
import assert from "node:assert/strict";
import { migrationStatements, ping, rows, startWorker } from "./helpers.js";
import { parsePing } from "../src/parse.js";
import { cutoff, purge, recordCrash, recordPing, storeDownloads } from "../src/store.js";
import { gatherStats } from "../src/stats.js";
import { addDays, dayNumber, dayText, utcToday } from "../src/util.js";

let w, db;
before(async () => { w = await startWorker(); db = w.db; });
after(async () => { await w.stop(); });
beforeEach(async () => { await db.batch(["pings", "counts", "crashes", "downloads", "state"].map((t) => db.prepare(`DELETE FROM ${t}`))); });

const parsed = (over) => parsePing(JSON.stringify(ping(over)));
const uuid = () => crypto.randomUUID();

describe("the schema", () => {
  test("has the Python collector's columns, keys, and indexes, and the state table", async () => {
    const shape = async (table) => (await rows(db, `SELECT name, type, "notnull", dflt_value, pk FROM pragma_table_info('${table}')`)).map((r) => [r.name, r.type, r.notnull, r.dflt_value, r.pk]);
    assert.deepEqual(await shape("pings"), [["day", "TEXT", 1, null, 1], ["install", "TEXT", 1, null, 2], ["app", "TEXT", 1, "'jeffpub'", 3], ["version", "TEXT", 0, null, 0],
      ["os", "TEXT", 0, null, 0], ["os_version", "TEXT", 0, null, 0], ["lang", "TEXT", 0, null, 0], ["launches", "INTEGER", 1, "0", 0], ["country", "TEXT", 0, null, 0]]);
    assert.deepEqual(await shape("counts"), [["day", "TEXT", 1, null, 1], ["install", "TEXT", 1, null, 2], ["app", "TEXT", 1, "'jeffpub'", 3], ["feature", "TEXT", 1, null, 4], ["n", "INTEGER", 1, null, 0]]);
    assert.deepEqual(await shape("crashes"), [["id", "INTEGER", 0, null, 1], ["received", "TEXT", 1, null, 0], ["happened", "TEXT", 1, null, 0], ["install", "TEXT", 1, null, 0],
      ["version", "TEXT", 1, null, 0], ["os", "TEXT", 1, null, 0], ["kind", "TEXT", 1, null, 0], ["code", "INTEGER", 1, null, 0], ["frames", "TEXT", 1, null, 0], ["app", "TEXT", 1, "'jeffpub'", 0]]);
    assert.deepEqual(await shape("downloads"), [["day", "TEXT", 1, null, 1], ["source", "TEXT", 1, null, 2], ["item", "TEXT", 1, null, 3], ["n", "INTEGER", 1, null, 0]]);
    assert.deepEqual(await shape("state"), [["key", "TEXT", 0, null, 1], ["value", "TEXT", 1, null, 0]]);
    const indexes = (await rows(db, "SELECT name, tbl_name FROM sqlite_master WHERE type = 'index' AND name NOT LIKE 'sqlite_%' ORDER BY name")).map((r) => [r.name, r.tbl_name]);
    assert.deepEqual(indexes, [["counts_day", "counts"], ["crashes_received", "crashes"]]);
    const keys = (await rows(db, "SELECT name FROM sqlite_master WHERE sql LIKE '%AUTOINCREMENT%'")).map((r) => r.name);
    assert.deepEqual(keys, ["crashes"]);
  });

  test("a second row for one install, day, and app is refused", async () => {
    const insert = "INSERT INTO pings (day, install, app, version) VALUES ('2026-10-01', 'x', ?1, '1')";
    await db.prepare(insert).bind("jeffpub").run();
    await assert.rejects(db.prepare(insert).bind("jeffpub").run());
    await db.prepare(insert).bind("jeffdeck").run();
  });

  test("the migration is one plain file of statements", () => {
    assert.equal(migrationStatements().length, 7);
  });
});

describe("keeping 24 months", () => {
  test("the cutoff is 24 months back", () => {
    assert.equal(cutoff("2028-11-03"), "2026-11-03");
    assert.equal(cutoff("2028-02-29"), "2026-02-28");
    assert.equal(cutoff("2028-03-31"), "2026-03-31");
    assert.equal(cutoff("2027-01-15"), "2025-01-15");
    assert.equal(cutoff("2028-12-31"), "2026-12-31");
  });

  test("records older than 24 months are purged", async () => {
    const [old, kept] = [uuid(), uuid()];
    await recordPing(db, parsed({ install: old }), "2026-11-02");
    await recordPing(db, parsed({ install: kept }), "2026-11-03");
    await recordCrash(db, { install: old, version: "1", os: "windows", kind: "signal", code: 1, frames: "[]", happened: "2026-11-01", app: "jeffpub" }, "2026-11-02");
    await storeDownloads(db, "github", new Map([["2026-11-02", new Map([["release:v1:linux", 1]])], ["2026-11-03", new Map([["release:v1:linux", 2]])]]));
    const gone = await purge(db, "2028-11-03");
    assert.equal(gone, 1 + 2 + 1 + 1);   // a ping, its two counts, the crash, the download row
    assert.deepEqual(await rows(db, "SELECT install FROM pings"), [{ install: kept }]);
    assert.equal((await rows(db, "SELECT COUNT(*) AS n FROM counts WHERE install = ?1", old))[0].n, 0);
    assert.deepEqual((await rows(db, "SELECT day FROM downloads")).map((r) => r.day), ["2026-11-03"]);
    assert.equal(await purge(db, "2028-11-03"), 0);
  });
});

describe("recording", () => {
  test("a ping with no counts is one row and no counts", async () => {
    const install = uuid();
    await recordPing(db, parsed({ install, counts: {} }), "2026-11-03", "DE");
    assert.equal((await rows(db, "SELECT COUNT(*) AS n FROM counts"))[0].n, 0);
    assert.deepEqual(await rows(db, "SELECT day, app, launches, country FROM pings"), [{ day: "2026-11-03", app: "jeffpub", launches: 1, country: "DE" }]);
  });

  test("counts of the same feature add up, and 400 of them go in one statement", async () => {
    const install = uuid();
    const counts = Object.fromEntries(Array.from({ length: 400 }, (_, i) => [`feature.${i}`, i + 1]));
    await recordPing(db, parsed({ install, counts }), "2026-11-03");
    await recordPing(db, parsed({ install, counts }), "2026-11-03");
    const [{ n, total }] = await rows(db, "SELECT COUNT(*) AS n, SUM(n) AS total FROM counts WHERE install = ?1", install);
    assert.deepEqual([n, total], [400, 2 * (400 * 401) / 2]);
  });

  test("a feature named like a JavaScript built-in is an ordinary feature", async () => {
    const install = uuid();
    await recordPing(db, parsed({ install, counts: { constructor: 2, valueof: 1, "123": 4 } }), "2026-11-03");
    assert.deepEqual((await rows(db, "SELECT feature, n FROM counts ORDER BY feature")), [{ feature: "123", n: 4 }, { feature: "constructor", n: 2 }, { feature: "valueof", n: 1 }]);
    const page = (await gatherStats(db, {}, 30, "2026-11-03")).commands.map((c) => c.feature).sort();
    assert.deepEqual(page, ["123", "constructor", "valueof"]);
  });

  test("a crash report goes in once, and the limit is counted in the insert", async () => {
    const report = { install: uuid(), version: "1", os: "windows", kind: "signal", code: 1, frames: "[]", happened: "2026-11-03", app: "jeffpub" };
    const answers = [];
    for (let i = 0; i < 11; i++) answers.push(await recordCrash(db, report, "2026-11-04"));
    assert.deepEqual(answers, [...Array(10).fill(true), false]);
    assert.equal(await recordCrash(db, report, "2026-11-05"), true);   // a new day starts over
  });
});

describe("the numbers on the stats page", () => {
  test("the rows count active, new, and the previous period", async () => {
    const today = utcToday();
    const [a, b] = [uuid(), uuid()];
    for (const [install, app, ago] of [[a, "jeffpub", 3], [a, "jeffdeck", 0], [b, "jeffpub", 45]]) {
      await recordPing(db, parsed({ install, app }), addDays(today, -ago));
    }
    const d = await gatherStats(db, {}, 30, today);
    const rowsByApp = Object.fromEntries(d.rows.map((r) => [r.app, r]));
    const key = ["active", "active_prev", "new", "new_prev"];
    assert.deepEqual(key.map((k) => rowsByApp.null[k]), [1, 1, 1, 1]);
    assert.deepEqual(key.map((k) => rowsByApp.jeffpub[k]), [1, 1, 1, 1]);
    assert.deepEqual(key.map((k) => rowsByApp.jeffdeck[k]), [1, 0, 1, 0]);
    assert.equal(rowsByApp.jeffpub.series.length, 30);
    assert.equal(rowsByApp.jeffdeck.series.at(-1), 1);
    assert.equal(rowsByApp.jeffpub.series.at(-4), 1);
    assert.deepEqual(d.dates.at(-1), today);
    assert.equal(d.kpi.app, null);
  });

  test("an install that uses two apps is one new install over all apps", async () => {
    const install = uuid();
    await recordPing(db, parsed({ install, app: "jeffpub" }), "2026-11-02");
    await recordPing(db, parsed({ install, app: "jeffdeck" }), "2026-11-03");
    const d = await gatherStats(db, {}, 7, "2026-11-03");
    const r = Object.fromEntries(d.rows.map((x) => [x.app, x]));
    assert.deepEqual([r.null.new, r.jeffpub.new, r.jeffdeck.new, r.null.active], [1, 1, 1, 1]);
  });

  test("an install is counted once, by its newest ping, in the lists", async () => {
    const install = uuid();
    await recordPing(db, parsed({ install, version: "1.0", os: "windows", lang: "en-US" }), "2026-11-01", "DE");
    await recordPing(db, parsed({ install, version: "2.0", os: "macos", lang: "de-DE" }), "2026-11-03", "FR");
    const d = await gatherStats(db, {}, 30, "2026-11-03");
    assert.deepEqual([d.versions, d.systems, d.langs, d.countries], [[["2.0", 1]], [["macos", 1]], [["de-DE", 1]], [["FR", 1]]]);
    assert.equal(d.countries_since, "2026-11-01");
  });
});

describe("dates", () => {
  test("day arithmetic works across months, leap years, and early years", () => {
    assert.equal(addDays("2028-02-28", 1), "2028-02-29");
    assert.equal(addDays("2027-02-28", 1), "2027-03-01");
    assert.equal(addDays("2026-01-01", -1), "2025-12-31");
    assert.equal(addDays("0099-12-31", 1), "0100-01-01");
    assert.equal(dayText(dayNumber("2026-10-11") + 30), "2026-11-10");
    assert.equal(dayNumber("2026-02-30"), null);
    assert.equal(dayNumber("2100-02-29"), null);
    assert.equal(dayNumber("2000-02-29") - dayNumber("2000-02-28"), 1);
    assert.equal(dayNumber("0000-01-01"), null);
    assert.equal(utcToday(new Date(Date.UTC(2026, 11, 31, 23, 59, 59))), "2026-12-31");
  });
});
