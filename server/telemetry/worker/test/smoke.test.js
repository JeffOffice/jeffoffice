import test from "node:test";
import assert from "node:assert/strict";
import { startWorker, ping } from "./helpers.js";

test("smoke", async () => {
  const w = await startWorker();
  try {
    assert.equal((await w.get("/health")).text, "ok");
    const r = await w.post("/v1/ping", ping(), { cf: { country: "DE" } });
    assert.equal(r.status, 204);
    console.log(await w.db.prepare("SELECT * FROM pings").all());
    const s = await w.get("/stats", "secret");
    console.log(s.status, s.text.length);
    const h = await w.head("/stats", "secret");
    console.log(h.status, [...h.headers], JSON.stringify(h.text));
  } finally { await w.stop(); }
});
