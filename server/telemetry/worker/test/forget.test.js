// Forgetting one install: the statements, their guard, and the command line's refusal of anything but a UUID.
import test, { after, before } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { join } from "node:path";
import { ROOT, ping, rows, startWorker } from "./helpers.js";
import { forgetStatements } from "../forget.mjs";

let w;
before(async () => { w = await startWorker(); });
after(async () => { await w.stop(); });

test("deletes one install's pings, counts, and crash reports and nothing else", async () => {
  const [gone, kept] = [crypto.randomUUID(), crypto.randomUUID()];
  for (const install of [gone, kept]) {
    assert.equal((await w.post("/v1/ping", ping({ install }))).status, 204);
    assert.equal((await w.post("/v1/ping", ping({ install, app: "jeffdeck" }))).status, 204);
    const report = { install, version: "1", os: "linux", kind: "signal", code: 11, frames: [], when: new Date().toISOString().slice(0, 10) };
    assert.equal((await w.post("/v1/crash", report)).status, 204);
  }
  const statements = forgetStatements(gone);
  assert.equal(statements.length, 3);
  await w.db.batch(statements.map((s) => w.db.prepare(s)));
  for (const table of ["pings", "counts", "crashes"]) {
    assert.equal((await rows(w.db, `SELECT COUNT(*) AS n FROM ${table} WHERE install = ?1`, gone))[0].n, 0, table);
    assert.ok((await rows(w.db, `SELECT COUNT(*) AS n FROM ${table} WHERE install = ?1`, kept))[0].n > 0, table);
  }
});

test("refuses anything that is not a UUID, before it can reach the SQL", () => {
  for (const bad of ["", "x", "0F8FAD5B-D9CB-469F-A165-70867728950E", "0f8fad5b-d9cb-469f-a165-70867728950e\n", "0f8fad5b-d9cb-469f-a165-70867728950e'; DROP TABLE pings; --",
    "' OR '1'='1", "0f8fad5b-d9cb-469f-a165-70867728950", null, undefined, 5, ["0f8fad5b-d9cb-469f-a165-70867728950e"]]) {
    assert.throws(() => forgetStatements(bad), /not an install id/, String(bad));
  }
});

test("the command line says so and exits with 2, and never starts Wrangler for a bad id", () => {
  for (const args of [[], ["not-an-id"], ["0f8fad5b-d9cb-469f-a165-70867728950e", "--everything"], ["x'; DROP TABLE pings; --", "--remote"]]) {
    const run = spawnSync(process.execPath, [join(ROOT, "forget.mjs"), ...args], { encoding: "utf8", timeout: 20000 });
    assert.equal(run.status, 2, args.join(" "));
    assert.match(run.stderr, /usage|not an install id/);
    assert.equal(run.stdout, "");
  }
});
