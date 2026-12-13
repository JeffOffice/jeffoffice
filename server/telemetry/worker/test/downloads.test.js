// The three download fetchers (with the network replaced by the test), the period arithmetic, the Snap Store login
// refresh, and the Downloads section of the page. Nothing here reaches GitHub, Cloudflare, or the Snap Store.
import test, { after, before, beforeEach, describe } from "node:test";
import assert from "node:assert/strict";
import { createHmac } from "node:crypto";
import { rows, startWorker } from "./helpers.js";
import { CF_DEFAULT_ZONE, aptDayItems, fetchApt, fetchGithub, runDaily, runDownloadFetchers } from "../src/downloads.js";
import { HttpError, NetworkError } from "../src/downloads-http.js";
import { renderStats } from "../src/render.js";
import { SnapFetchFailed, fetchSnap, snapAuthHeader, snapStatus } from "../src/snap.js";
import { gatherStats } from "../src/stats.js";
import { getState, setState, storeDownloads } from "../src/store.js";
import { b64decode } from "../src/util.js";

let w, db;
before(async () => { w = await startWorker(); db = w.db; });
after(async () => { await w.stop(); });
beforeEach(async () => { await db.batch(["downloads", "state"].map((t) => db.prepare(`DELETE FROM ${t}`))); });

/** What the program prints while fn runs, line by line. */
async function logged(fn) {
  const lines = [], original = console.log;
  console.log = (...a) => lines.push(a.join(" "));
  try { await fn(); } finally { console.log = original; }
  return lines;
}

const store = (source, byDay) => storeDownloads(db, source, new Map(Object.entries(byDay).map(([d, items]) => [d, new Map(Object.entries(items))])));
const stored = async (source) => (await rows(db, `SELECT day, source, item, n FROM downloads${source ? " WHERE source = ?1" : ""} ORDER BY day, source, item`, ...(source ? [source] : [])))
  .map((r) => [r.day, r.source, r.item, r.n]);
const page = async (env, today, days = 30) => renderStats(await gatherStats(db, env, days, today));
const githubRelease = (tag, assets) => ({ tag_name: tag, draft: false, assets: Object.entries(assets).map(([name, n]) => ({ name, download_count: n })) });

describe("GitHub", () => {
  test("assets are classified and summed per release", async () => {
    const releases = [githubRelease("v0.27.1", { "JeffOffice-Setup.exe": 8, "JeffOffice-windows.zip": 2, "JeffOffice-0.27.1.dmg": 1, "jeffoffice_0.27.1_amd64.deb": 3,
      "JeffPub-0.27.1-x86_64.AppImage": 4, "JeffDeck-0.27.1-x86_64.AppImage": 1, SHA256SUMS: 9 }),
      { ...githubRelease("v0.99.0", { "JeffOffice-Setup.exe": 50 }), draft: true }];
    const seen = [];
    await fetchGithub({ db, today: "2026-11-10", http: async (url, headers) => { seen.push([url, headers]); return releases; } });
    assert.deepEqual(await stored("github"), [["2026-11-10", "github", "release:v0.27.1:linux", 8], ["2026-11-10", "github", "release:v0.27.1:macos", 1],
      ["2026-11-10", "github", "release:v0.27.1:windows", 8]]);
    assert.ok(seen[0][0].includes("api.github.com/repos/JeffOffice/jeffoffice/releases"));
    assert.equal(seen[0][1].Accept, "application/vnd.github+json");
  });

  test("a second snapshot the same day replaces the first", async () => {
    for (const n of [1, 2]) await fetchGithub({ db, today: "2026-11-10", http: async () => [githubRelease("v1.0.0", { "JeffOffice-Setup.exe": n })] });
    assert.deepEqual((await stored("github")).map((r) => r[3]), [2]);
  });

  test("period downloads are snapshot differences from the baseline", async () => {
    await store("github", {
      "2026-11-01": { "release:v1:windows": 10 }, "2026-11-02": { "release:v1:windows": 13 },
      "2026-11-03": { "release:v1:windows": 13, "release:v2:windows": 4 }, "2026-11-04": { "release:v1:windows": 15, "release:v2:windows": 9 } });
    const g = (await gatherStats(db, {}, 3, "2026-11-04")).downloads.github;
    assert.equal(g.since, "2026-11-01");
    assert.deepEqual(g.platforms.windows.series, [3, 4, 7]);   // 11-01 is the baseline; v2 first seen on 11-03 counts whole
    assert.equal(g.platforms.windows.period, 14);
    assert.equal(g.platforms.windows.total, 24);                // 15 + 9, GitHub's own running totals
    assert.deepEqual(Object.fromEntries(g.versions), { 1: 5, 2: 9 });
    assert.deepEqual(g.platforms.macos, { total: 0, series: [0, 0, 0], period: 0 });
  });

  test("a count that went down is not a negative download, and a deleted release keeps its last total", async () => {
    await store("github", { "2026-11-01": { "release:v1:linux": 10, "release:v0:linux": 7 }, "2026-11-02": { "release:v1:linux": 8 }, "2026-11-03": { "release:v1:linux": 12 } });
    const g = (await gatherStats(db, {}, 3, "2026-11-03")).downloads.github;
    assert.deepEqual(g.platforms.linux.series, [0, 0, 4]);
    assert.equal(g.platforms.linux.total, 12 + 7);
  });

  test("with no snapshots there is no baseline yet", async () => {
    const d = await gatherStats(db, {}, 30, "2026-11-04");
    assert.equal(d.downloads.github.since, null);
    assert.ok((await page({}, "2026-11-04")).includes("GitHub's counts start with the first daily snapshot"));
  });

  test("tags with several leading v's and a v-less tag are one release per number", async () => {
    await store("github", { "2026-11-01": { "release:v1.0:linux": 1, "release:1.0:macos": 1 }, "2026-11-02": { "release:v1.0:linux": 3, "release:1.0:macos": 4 } });
    const g = (await gatherStats(db, {}, 2, "2026-11-02")).downloads.github;
    assert.deepEqual(Object.fromEntries(g.versions), { "1.0": 5 });
  });
});

describe("apt", () => {
  const answer = (groups) => ({ data: { viewer: { zones: [{ httpRequestsAdaptiveGroups: groups }] } }, errors: null });
  const group = (path, status, n, cc = "US") => ({ count: n, dimensions: { clientRequestPath: path, clientCountryName: cc, edgeResponseStatus: status } });
  const env = (extra = {}) => ({ CF_ANALYTICS_TOKEN: "tok-abc", ...extra });

  test("is skipped without a token", async () => {
    const called = [];
    assert.equal(await fetchApt({ db, env: {}, today: "2026-11-10", http: async () => called.push(1) }), null);
    assert.deepEqual([called, await stored()], [[], []]);
  });

  test("groups become deb versions and update checks", async () => {
    const groups = [group("/pool/main/j/jeffoffice/jeffoffice_0.27.1_amd64.deb", 200, 5), group("/pool/main/j/jeffoffice/jeffoffice_0.27.1_amd64.deb", 206, 1),
      group("/pool/main/j/jeffoffice/jeffoffice_0.27.0_amd64.deb", 404, 9), group("/dists/stable/InRelease", 200, 7, "DE"), group("/dists/stable/InRelease", 304, 3, "DE"),
      group("/dists/stable/Release", 200, 2, "US"), group("/dists/stable/Packages.gz", 200, 8), group("/dists/stable/InRelease", 200, 4, "T1")];
    const calls = [];
    assert.ok(await fetchApt({ db, env: env(), today: "2026-11-10", http: async (url, headers, body) => { calls.push([url, headers, body]); return answer(groups); } }) > 0);
    const items = Object.fromEntries((await stored("apt")).filter((r) => r[0] === "2026-11-09").map((r) => [r[2], r[3]]));
    assert.deepEqual(items, { "kind:deb": 6, "version:0.27.1": 6, "kind:update-check": 16, "country:DE": 10, "country:US": 2 });
    assert.equal(calls[0][1].Authorization, "Bearer tok-abc");
    assert.deepEqual(calls[0][2].variables, { zone: CF_DEFAULT_ZONE, day: "2026-11-09", host: "apt.jeffoffice.com" });
    assert.equal(calls.length, 8);   // yesterday and the seven days before, none stored yet
  });

  test("fetches only the missing earlier days and takes the zone from the environment", async () => {
    await store("apt", Object.fromEntries([3, 4, 5, 6, 7, 8].map((d) => [`2026-11-0${d}`, { "kind:update-check": 1 }])));
    const calls = [];
    await fetchApt({ db, env: env({ CF_ZONE_ID: "zone42" }), today: "2026-11-10", http: async (u, h, b) => { calls.push(b.variables); return answer([]); } });
    assert.deepEqual(calls.map((c) => c.day), ["2026-11-09", "2026-11-02"]);   // 11-09 always; 11-02 is the one missing
    assert.equal(calls[0].zone, "zone42");
    assert.deepEqual((await stored("apt"))[0], ["2026-11-02", "apt", "kind:deb", 0]);   // an empty day is stored too, so it isn't asked again
  });

  test("a GraphQL error stores nothing", async () => {
    await assert.rejects(fetchApt({ db, env: env(), today: "2026-11-10", http: async () => ({ data: null, errors: [{ message: "nope" }] }) }), /graphql/);
    assert.deepEqual(await stored(), []);
  });

  test("days fetched before a failure are kept", async () => {
    let n = 0;
    await assert.rejects(fetchApt({ db, env: env(), today: "2026-11-10", http: async () => { if (++n === 3) throw new NetworkError(); return answer([group("/dists/x/Release", 200, 1)]); } }), NetworkError);
    assert.deepEqual([...new Set((await stored("apt")).map((r) => r[0]))], ["2026-11-08", "2026-11-09"]);
  });

  test("the numbers come out of the page's queries", async () => {
    const groups = aptDayItems([group("/pool/a_1.0_amd64.deb", 200, 4), group("/dists/s/InRelease", 200, 20, "FR")]);
    assert.deepEqual([...groups], [["kind:deb", 4], ["kind:update-check", 20], ["version:1.0", 4], ["country:FR", 20]]);
  });
});

describe("Snap Store", () => {
  // A macaroon in the v1 binary form: "NNNN<key> <value>\n" packets, the signature last.
  const macaroonV1 = (location, ident, sig) => {
    const packet = (key, value) => {
      const body = Buffer.concat([Buffer.from(key + " "), value, Buffer.from("\n")]);
      return Buffer.concat([Buffer.from((body.length + 4).toString(16).padStart(4, "0")), body]);
    };
    const raw = Buffer.concat([packet("location", Buffer.from(location)), packet("identifier", Buffer.from(ident)), packet("signature", Buffer.from(sig))]);
    return raw.toString("base64url");
  };
  const range = (from, to) => Uint8Array.from({ length: to - from }, (_, i) => from + i);
  const credentials = () => {
    const rootSig = range(0, 32), disSig = range(32, 64);
    const root = macaroonV1("snapcraft", "root-id", rootSig), dis = macaroonV1("login", "dis-id", disSig);
    return { creds: Buffer.from(JSON.stringify({ t: "u1-macaroon", v: { r: root, d: dis } })).toString("base64"), root, dis, rootSig, disSig };
  };
  const newDischarge = () => macaroonV1("login", "new-dis-id", range(64, 96));
  const snapAnswer = () => ({ metrics: [
    { status: "OK", metric_name: "weekly_installed_base_by_version", snap_id: "sid", buckets: ["2026-11-02", "2026-11-09"],
      series: [{ name: "0.27.1", values: [10, 12] }, { name: "0.27.0", values: [4, null] }] },
    { status: "OK", metric_name: "weekly_installed_base_by_country", snap_id: "sid", buckets: ["2026-11-02", "2026-11-09"],
      series: [{ name: "US", values: [9, 8] }, { name: "DE", values: [5, 4] }, { name: "Unknown", values: [1, 1] }] }] });
  const needsRefresh = (header = true) => new HttpError(401, header ? "Macaroon needs_refresh=1" : "",
    header ? '{"error_list": [{"message": "Expired macaroon", "code": "macaroon-needs-refresh"}]}' : '{"error_list": []}');
  const env = (extra = {}) => { const { creds } = credentials(); return { SNAP_METRICS_CREDENTIALS: creds, SNAP_ID: "sid", ...extra }; };

  /** A fake network: the store refuses `storeFailures` calls with needs-refresh; the sign-on service answers `refresh`. */
  function refreshHttp(refresh, storeFailures = 1) {
    const calls = { store: [], refresh: [] };
    const http = async (url, headers, body) => {
      if (url.includes("/api/v2/tokens/refresh")) {
        calls.refresh.push([url, headers, body]);
        if (refresh instanceof Error) throw refresh;
        return refresh;
      }
      calls.store.push([url, headers, body]);
      if (calls.store.length <= storeFailures) throw needsRefresh();
      return snapAnswer();
    };
    return { http, calls };
  }

  test("is skipped without credentials", async () => {
    assert.equal(await fetchSnap({ db, env: {}, today: "2026-11-10", http: async () => { throw new Error("no"); } }), null);
    assert.equal(await fetchSnap({ db, env: { SNAP_METRICS_CREDENTIALS: "  " }, today: "2026-11-10", http: async () => { throw new Error("no"); } }), null);
  });

  test("the header binds the discharge to the root", async () => {
    const { creds, root, rootSig, disSig } = credentials();
    const header = await snapAuthHeader(creds);
    const h = (d) => createHmac("sha256", Buffer.alloc(32)).update(d).digest();
    const expect = h(Buffer.concat([h(Buffer.from(rootSig)), h(Buffer.from(disSig))]));
    assert.ok(header.startsWith(`Macaroon root=${root}, discharge=`));
    const bound = Buffer.from(b64decode(header.split("discharge=").pop(), true));
    assert.deepEqual(bound.subarray(-33), Buffer.concat([expect, Buffer.from("\n")]));
    assert.ok(bound.includes("identifier dis-id"));
  });

  test("a version 2 macaroon is bound at its own signature position", async () => {
    const v2 = (sig) => Buffer.concat([Buffer.from([2, 1, 4]), Buffer.from("abcd"), Buffer.from([0, 6, 32]), Buffer.from(sig)]).toString("base64url");
    const rootSig = range(0, 32), disSig = range(32, 64);
    const creds = Buffer.from(JSON.stringify({ r: v2(rootSig), d: v2(disSig) })).toString("base64");
    const bound = Buffer.from(b64decode((await snapAuthHeader(creds)).split("discharge=").pop(), true));
    const h = (d) => createHmac("sha256", Buffer.alloc(32)).update(d).digest();
    assert.deepEqual(bound.subarray(-32), h(Buffer.concat([h(Buffer.from(rootSig)), h(Buffer.from(disSig))])));
    assert.deepEqual(bound.subarray(0, -32), Buffer.concat([Buffer.from([2, 1, 4]), Buffer.from("abcd"), Buffer.from([0, 6, 32])]));
  });

  test("metrics become weekly installed base rows", async () => {
    const calls = [];
    const e = env(); delete e.SNAP_ID;
    await fetchSnap({ db, env: e, today: "2026-11-10", http: async (url, headers, body) => { calls.push([url, headers, body]); return body === null ? { snaps: { 16: { jeffoffice: { "snap-id": "sid" } } } } : snapAnswer(); } });
    const items = Object.fromEntries((await stored("snap")).map((r) => [`${r[0]} ${r[2]}`, r[3]]));
    assert.equal(items["2026-11-09 kind:total"], 12);
    assert.equal(items["2026-11-02 kind:total"], 14);
    assert.equal(items["2026-11-09 country:US"], 8);
    assert.ok(!("2026-11-09 version:0.27.0" in items));
    assert.ok(!Object.keys(items).some((k) => k.includes("Unknown") || k.includes("UNKNOWN")));
    assert.ok(calls[0][0].endsWith("/dev/api/account") && calls[1][0].endsWith("/dev/api/snaps/metrics"));
    assert.deepEqual(calls[1][2].filters[0], { snap_id: "sid", metric_name: "weekly_installed_base_by_version", start: "2026-10-26", end: "2026-11-09" });
    assert.ok(calls[1][1].Authorization.startsWith("Macaroon root="));
  });

  test("a snap id from the environment skips the account call", async () => {
    const calls = [];
    await fetchSnap({ db, env: env(), today: "2026-11-10", http: async (u) => { calls.push(u); return snapAnswer(); } });
    assert.equal(calls.length, 1);
  });

  test("a needs-refresh answer refreshes once and retries with the new discharge", async () => {
    const e = env(), { creds, dis } = credentials(), fresh = newDischarge();
    const { http, calls } = refreshHttp({ discharge_macaroon: fresh });
    const lines = await logged(() => fetchSnap({ db, env: e, today: "2026-11-10", http }));
    assert.equal(calls.refresh.length, 1);
    const [url, headers, body] = calls.refresh[0];
    assert.equal(url, "https://login.ubuntu.com/api/v2/tokens/refresh");
    assert.deepEqual(body, { discharge_macaroon: dis });
    assert.ok(!("Authorization" in headers));
    assert.equal(calls.store.length, 2);
    assert.equal(calls.store[1][1].Authorization, await snapAuthHeader(creds, fresh));
    assert.notEqual(calls.store[0][1].Authorization, calls.store[1][1].Authorization);
    assert.ok((await stored("snap")).some((r) => r[2] === "kind:total"));
    assert.equal((await getState(db, "snap-login")).discharge, fresh);
    assert.deepEqual(await snapStatus(db, e), { fetched_on: "2026-11-10", expired_on: null });
    assert.ok(lines.includes("downloads snap: login refreshed"));
    // the next run starts with the refreshed discharge: no refresh needed
    const next = refreshHttp({ discharge_macaroon: "unused" }, 0);
    await fetchSnap({ db, env: e, today: "2026-11-11", http: next.http });
    assert.equal(next.calls.refresh.length, 0);
    assert.equal(next.calls.store[0][1].Authorization, await snapAuthHeader(creds, fresh));
  });

  test("a refused refresh is tried once and the page says the login expired", async () => {
    const e = env({ CF_ANALYTICS_TOKEN: "t" });
    await store("snap", { "2026-11-02": { "kind:total": 14 } });
    const { http, calls } = refreshHttp(new HttpError(403, "", "{}"));
    let done;
    const lines = await logged(async () => { done = await runDownloadFetchers({ db, env: e, today: "2026-11-10", http, fetchers: [["snap", fetchSnap]] }); });
    assert.equal(done.snap, null);
    assert.deepEqual([calls.refresh.length, calls.store.length], [1, 1]);
    assert.ok(lines.includes("downloads snap failed: HTTP 401 needs refresh; refresh failed: HTTPError"), lines.join("|"));
    assert.equal((await snapStatus(db, e)).expired_on, "2026-11-10");
    assert.ok((await page(e, "2026-11-10")).includes("Snap Store: the saved login has expired; last number is from 2026-11-02"));
  });

  test("a network failure of the refresh is not called an expired login", async () => {
    const e = env();
    const { http } = refreshHttp(new NetworkError());
    const lines = await logged(() => runDownloadFetchers({ db, env: e, today: "2026-11-10", http, fetchers: [["snap", fetchSnap]] }));
    assert.ok(lines.some((l) => l.includes("refresh failed: URLError")));
    assert.equal((await snapStatus(db, e)).expired_on, null);
  });

  test("a 401 without needs-refresh does not refresh", async () => {
    const calls = [];
    await assert.rejects(fetchSnap({ db, env: env(), today: "2026-11-10", http: async (u) => { calls.push(u); throw needsRefresh(false); } }), HttpError);
    assert.equal(calls.length, 1);
    assert.equal((await snapStatus(db, env())).expired_on, null);
  });

  test("a body-only needs-refresh code counts, and so does the header alone", async () => {
    for (const error of [new HttpError(401, "", '{"error_list":[{"code":"macaroon-needs-refresh"}]}'), new HttpError(401, "Macaroon needs_refresh=1", "not json")]) {
      await db.prepare("DELETE FROM state").run();
      const { http, calls } = refreshHttp({ discharge_macaroon: newDischarge() }, 0);
      let first = true;
      await fetchSnap({ db, env: env(), today: "2026-11-10", http: async (...a) => { if (first && !a[0].includes("tokens/refresh")) { first = false; throw error; } return http(...a); } });
      assert.equal(calls.refresh.length, 1);
    }
  });

  test("the refresh and the retry happen once even if the store keeps asking", async () => {
    const { http, calls } = refreshHttp({ discharge_macaroon: newDischarge() }, 99);
    const lines = await logged(() => runDownloadFetchers({ db, env: env(), today: "2026-11-10", http, fetchers: [["snap", fetchSnap]] }));
    assert.deepEqual([calls.refresh.length, calls.store.length], [1, 2]);
    assert.ok(lines.includes("downloads snap failed: HTTP 401 needs refresh; refreshed; retry failed: HTTPError"), lines.join("|"));
  });

  test("one refresh serves the whole run", async () => {
    const e = env(); delete e.SNAP_ID;
    const calls = { refresh: 0, store: 0 };
    const http = async (url) => {
      if (url.includes("tokens/refresh")) { calls.refresh++; return { discharge_macaroon: newDischarge() }; }
      calls.store++;
      if (calls.store === 1 || calls.store === 3) throw needsRefresh();   // the account call, then the metrics call: both refused
      return { snaps: { 16: { jeffoffice: { "snap-id": "sid" } } } };
    };
    await assert.rejects(fetchSnap({ db, env: e, today: "2026-11-10", http }), SnapFetchFailed);
    assert.deepEqual(calls, { refresh: 1, store: 3 });
  });

  test("a saved discharge for another root is ignored", async () => {
    const e = env(), { creds } = credentials();
    await setState(db, "snap-login", { root: macaroonV1("snapcraft", "other-root", range(100, 132)), discharge: newDischarge() });
    const { http, calls } = refreshHttp(null, 0);
    await fetchSnap({ db, env: e, today: "2026-11-10", http });
    assert.equal(calls.store[0][1].Authorization, await snapAuthHeader(creds));
  });

  test("a login the owner issues later clears the expired state", async () => {
    const e = env({ CF_ANALYTICS_TOKEN: "t" });
    const { http } = refreshHttp(new HttpError(400, "", "{}"));
    await logged(() => runDownloadFetchers({ db, env: e, today: "2026-11-10", http, fetchers: [["snap", fetchSnap]] }));
    assert.equal((await snapStatus(db, e)).expired_on, "2026-11-10");
    const root = macaroonV1("snapcraft", "reissued", range(7, 39));
    const blob = JSON.stringify({ t: "u1-macaroon", v: { r: root, d: newDischarge() } });
    assert.deepEqual(await snapStatus(db, { ...e, SNAP_METRICS_CREDENTIALS: Buffer.from(blob).toString("base64") }), { fetched_on: null, expired_on: null });
  });

  test("no login part reaches the log", async () => {
    const e = env(), { creds, root, dis } = credentials(), fresh = newDischarge();
    const secrets = [creds, root, dis, fresh, await snapAuthHeader(creds), await snapAuthHeader(creds, fresh)];
    for (const refresh of [{ discharge_macaroon: fresh }, new HttpError(401, dis, root), new Error(root), new HttpError(500, "", `${dis} ${root}`)]) {
      await db.prepare("DELETE FROM state").run();
      const { http } = refreshHttp(refresh);
      const lines = (await logged(() => runDownloadFetchers({ db, env: e, today: "2026-11-10", http, fetchers: [["snap", fetchSnap]] }))).join("\n");
      assert.ok(lines.includes("downloads snap"));
      for (const secret of secrets) assert.ok(!lines.includes(secret));
      for (const part of [root.slice(0, 20), dis.slice(0, 20), fresh.slice(0, 20)]) assert.ok(!lines.includes(part));
    }
  });

  test("the page notes when the Snap fetch is more than three days old", async () => {
    const e = env();
    await store("snap", { "2026-11-09": { "kind:total": 30 } });
    await fetchSnap({ db, env: e, today: "2026-11-10", http: refreshHttp(null, 0).http });
    assert.ok(!(await page(e, "2026-11-13")).includes("Snap Store: last fetched"));
    assert.ok((await page(e, "2026-11-14")).includes("Snap Store: last fetched 2026-11-10"));
    assert.ok(!(await page(e, "2026-11-14")).includes("has expired"));
  });

  test("credentials that are not a login are skipped quietly on the page and fail the fetch", async () => {
    const bad = { SNAP_METRICS_CREDENTIALS: "not a login" };
    assert.deepEqual(await snapStatus(db, bad), { fetched_on: null, expired_on: null });
    await assert.rejects(fetchSnap({ db, env: bad, today: "2026-11-10", http: async () => 1 }));
    assert.ok((await page(bad, "2026-11-10")).includes("Snap Store"));
  });
});

describe("the runner, the schedule, and the page", () => {
  test("a failure is logged as its type only and the others still run", async () => {
    const e = { CF_ANALYTICS_TOKEN: "SECRET-TOKEN" };
    const http = async (url) => {
      if (url.includes("github")) return [githubRelease("v1.0.0", { "JeffOffice-Setup.exe": 3 })];
      throw new NetworkError();
    };
    let done;
    const text = (await logged(async () => { done = await runDownloadFetchers({ db, env: e, today: "2026-11-10", http }); })).join("\n");
    assert.ok(text.includes("downloads apt failed: URLError"));
    assert.ok(text.includes("downloads snap: skipped"));
    assert.ok(!text.includes("SECRET"));
    assert.ok(!text.includes("http"));
    assert.deepEqual([done.github, done.apt, done.snap], [1, null, null]);
  });

  test("the daily run purges, then fetches; one that throws doesn't stop the rest", async () => {
    await store("github", { "2020-01-01": { "release:v1:linux": 1 } });
    const order = [];
    const fetchers = [["a", async () => { order.push("a"); throw new Error("boom"); }], ["b", async () => { order.push("b"); return 5; }]];
    const lines = await logged(async () => { assert.deepEqual(await runDaily({ db, env: {}, today: "2026-11-14", fetchers }), { a: null, b: 5 }); });
    assert.deepEqual(order, ["a", "b"]);
    assert.ok(lines[0].startsWith("purged 1 rows"), lines[0]);
    assert.deepEqual(await stored(), []);
  });

  test("the daily run fetches even when the purge fails", async () => {
    await db.prepare("CREATE TRIGGER no_delete BEFORE DELETE ON counts BEGIN SELECT RAISE(ABORT, 'no'); END").run();
    await db.prepare("INSERT INTO counts (day, install, app, feature, n) VALUES ('2020-01-01', 'x', 'jeffpub', 'a', 1)").run();
    const ran = [];
    try {
      const lines = await logged(() => runDaily({ db, env: {}, today: "2026-11-14", fetchers: [["x", async () => { ran.push(1); return 1; }]] }));
      assert.ok(lines.some((l) => l.startsWith("purge failed:")));
    } finally {
      await db.prepare("DROP TRIGGER no_delete").run();
      await db.prepare("DELETE FROM counts").run();
    }
    assert.deepEqual(ran, [1]);
  });

  test("the page says which sources are not connected", async () => {
    const text = await page({}, "2026-11-14");
    for (const part of ["<h2>Downloads</h2>", "apt: not connected yet", "Snap Store: not connected yet", "Windows installer", "Download counts from GitHub, Cloudflare, and the Snap Store."]) assert.ok(text.includes(part), part);
    assert.ok(!text.includes("counting since"));
    assert.ok(text.indexOf("Active per day") < text.indexOf("<h2>Downloads</h2>"));
    assert.ok(text.indexOf("<h2>Downloads</h2>") < text.indexOf("Active installs by country"));
  });

  test("the page shows the numbers and cards when data exists", async () => {
    const e = { CF_ANALYTICS_TOKEN: "t", SNAP_METRICS_CREDENTIALS: "c" };
    const today = "2026-11-14";
    for (const [i, n] of [[10, 5], [9, 8], [1, 11]]) {
      const day = new Date(Date.UTC(2026, 10, 14 - i)).toISOString().slice(0, 10);
      await store("github", { [day]: { "release:v0.28.0:windows": n, "release:v0.28.0:macos": 1 } });
    }
    await store("apt", { "2026-11-12": { "kind:deb": 4, "kind:update-check": 20, "version:0.28.0": 4, "version:0.27.1": 0, "country:FR": 20 } });
    await store("snap", { "2026-11-09": { "kind:total": 30, "country:DE": 12, "version:0.28.0": 30 } });
    const d = await gatherStats(db, e, 30, today);
    assert.equal(d.downloads.github.platforms.windows.period, 6);
    assert.equal(d.downloads.versions.get("0.28.0"), 10);   // 6 from GitHub, 4 from apt
    assert.equal(d.downloads.versions.get("0.27.1"), 0);
    assert.deepEqual([d.downloads.snap.day, d.downloads.snap.now, [...d.downloads.snap.countries]], ["2026-11-09", 30, [["DE", 12]]]);
    const text = renderStats(d);
    for (const part of ["Daily counts start on 2026-11-04", "Downloads by version, 30 days", "Snap Store installs by country", "apt update checks by country, 30 days", "Germany", "France",
      "week of 2026-11-09", "installed now"]) assert.ok(text.includes(part), part);
    assert.ok(!text.includes("not connected yet"));
  });

  test("the stats page still serves with a period", async () => {
    for (const days of [7, 90]) assert.ok((await page({}, "2026-11-14", days)).includes(`Last ${days} days`));
  });

  test("the scheduled job, run by the Worker itself, uses only the sources it should and stores what they say", async () => {
    const fake = async (request) => {
      const url = request.url;
      if (url.startsWith("https://api.github.com/")) return Response.json([githubRelease("v1.0.0", { "JeffOffice-0.dmg": 4 })]);
      if (url === "https://api.cloudflare.com/client/v4/graphql") return Response.json({ data: { viewer: { zones: [{ httpRequestsAdaptiveGroups: [{ count: 3, dimensions: { clientRequestPath: "/dists/s/Release", clientCountryName: "DE", edgeResponseStatus: 200 } }] }] } } });
      return new Response("no", { status: 404 });
    };
    const scheduled = await startWorker({ bindings: { CF_ANALYTICS_TOKEN: "cf-token" }, outbound: fake });
    try {
      await scheduled.scheduled();
      assert.equal(scheduled.outboundCalls.filter((c) => c.url.startsWith("https://api.github.com/")).length, 1);
      const graphql = scheduled.outboundCalls.filter((c) => c.url === "https://api.cloudflare.com/client/v4/graphql");
      assert.equal(graphql.length, 8);
      assert.ok(graphql.every((c) => c.headers.authorization === "Bearer cf-token" && c.method === "POST"));
      assert.deepEqual([...new Set(scheduled.outboundCalls.map((c) => new URL(c.url).host))].sort(), ["api.cloudflare.com", "api.github.com"]);   // no Snap Store: no credentials
      assert.deepEqual((await rows(scheduled.db, "SELECT DISTINCT source FROM downloads ORDER BY source")).map((r) => r.source), ["apt", "github"]);
      assert.ok(scheduled.logs.join("\n").includes("downloads github: 1 rows"));
    } finally {
      await scheduled.stop();
    }
  });

  test("when one source is down in the scheduled job, the others are still stored", async () => {
    const fake = async (request) => (request.url.startsWith("https://api.github.com/") ? new Response("down", { status: 503 }) : Response.json({ data: { viewer: { zones: [{ httpRequestsAdaptiveGroups: [] }] } } }));
    const scheduled = await startWorker({ bindings: { CF_ANALYTICS_TOKEN: "cf-token" }, outbound: fake });
    try {
      await scheduled.scheduled();
      assert.deepEqual((await rows(scheduled.db, "SELECT DISTINCT source FROM downloads")).map((r) => r.source), ["apt"]);
      const log = scheduled.logs.join("\n");
      assert.ok(log.includes("downloads github failed: HTTPError"));
      assert.ok(!log.includes("503") && !log.includes("cf-token"));
    } finally {
      await scheduled.stop();
    }
  });
});
