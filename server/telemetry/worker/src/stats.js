// The data layer of the pages: gatherStats() runs the queries and returns plain data, and render.js
// (which knows nothing about SQL) turns it into HTML.
//
// All the adding up happens in SQL and everything goes to the database in ONE db.batch() call, so the page
// costs one round trip and a handful of rows, not a table's worth of rows. A batch counts each statement as a
// query: this one sends 16.
import { APPS } from "./parse.js";
import { PLATFORMS } from "./downloads.js";
import { SNAP_STALE_DAYS, SNAP_STATUS_KEY, snapStatusFrom } from "./snap.js";
import { addDays, dayNumber } from "./util.js";

export const PERIODS = [7, 30, 90];
export const DEFAULT_DAYS = 30;

// One row per install (its newest ping in the period) so a person isn't counted twice.
const latest = (expr, group = "install") =>
  `SELECT c, COUNT(*) AS n FROM (SELECT ${expr} AS c, MAX(day) FROM pings WHERE day >= ?1 GROUP BY ${group}) GROUP BY c ORDER BY 2 DESC, 1`;

// The numbers per app, then the same numbers over all apps (the row whose app is NULL).
const ACTIVE = `
  SELECT app, COUNT(DISTINCT CASE WHEN day >= ?1 THEN install END) AS cur, COUNT(DISTINCT CASE WHEN day <= ?2 THEN install END) AS prev
    FROM pings WHERE day >= ?3 AND day <= ?4 GROUP BY app
  UNION ALL
  SELECT NULL, COUNT(DISTINCT CASE WHEN day >= ?1 THEN install END), COUNT(DISTINCT CASE WHEN day <= ?2 THEN install END)
    FROM pings WHERE day >= ?3 AND day <= ?4`;

// An install's first day, per app and over all apps (an install that uses several apps is new once there).
const NEW = `
  WITH f AS (SELECT install, app, MIN(day) AS d0 FROM pings GROUP BY install, app)
  SELECT app, SUM(d0 >= ?1 AND d0 <= ?2) AS cur, SUM(d0 >= ?3 AND d0 <= ?4) AS prev FROM f GROUP BY app
  UNION ALL
  SELECT NULL, SUM(d0 >= ?1 AND d0 <= ?2), SUM(d0 >= ?3 AND d0 <= ?4) FROM (SELECT MIN(d0) AS d0 FROM f GROUP BY install)`;

const CRASHED = `
  SELECT app, COUNT(CASE WHEN received >= ?1 THEN 1 END) AS cur, COUNT(CASE WHEN received <= ?2 THEN 1 END) AS prev
    FROM crashes WHERE received >= ?3 AND received <= ?4 GROUP BY app
  UNION ALL
  SELECT NULL, COUNT(CASE WHEN received >= ?1 THEN 1 END), COUNT(CASE WHEN received <= ?2 THEN 1 END)
    FROM crashes WHERE received >= ?3 AND received <= ?4`;

const SERIES = `
  SELECT day, app, COUNT(*) AS n FROM pings WHERE day >= ?1 GROUP BY day, app
  UNION ALL
  SELECT day, NULL, COUNT(DISTINCT install) FROM pings WHERE day >= ?1 GROUP BY day`;

// GitHub's counters are running totals, one snapshot a day. A release's downloads on a day are its count minus its
// previous snapshot (never below 0); the first snapshot day of all is the baseline (nothing counted); a release first
// seen later counts whole. The window functions find each snapshot's predecessor and each release's newest snapshot.
const GITHUB = `
  WITH g AS MATERIALIZED (
    SELECT day, n, item,
           LAG(n) OVER (PARTITION BY item ORDER BY day) AS prev,
           ROW_NUMBER() OVER (PARTITION BY item ORDER BY day DESC) AS rn
      FROM downloads WHERE source = 'github'),
  p AS (
    SELECT day, n, rn, prev,
           substr(item, length(rtrim(item, replace(item, ':', ''))) + 1) AS plat,
           substr(item, 9, length(item) - 9 - length(substr(item, length(rtrim(item, replace(item, ':', ''))) + 1))) AS tag
      FROM g),
  gg AS (
    SELECT day, n, rn, plat, tag,
           CASE WHEN prev IS NOT NULL THEN MAX(n - prev, 0) WHEN day = (SELECT MIN(day) FROM g) THEN 0 ELSE n END AS gain
      FROM p)
  SELECT 'day' AS k, day AS a, plat AS b, SUM(gain) AS v FROM gg WHERE day >= ?1 AND day <= ?2 GROUP BY day, plat
  UNION ALL
  SELECT 'ver', ltrim(tag, 'v'), NULL, SUM(gain) FROM gg WHERE day >= ?1 AND day <= ?2 GROUP BY ltrim(tag, 'v') HAVING SUM(gain) > 0
  UNION ALL
  SELECT 'tot', plat, NULL, SUM(n) FROM gg WHERE rn = 1 GROUP BY plat
  UNION ALL
  SELECT 'since', MIN(day), NULL, NULL FROM g`;

const APT = `
  SELECT 'd' AS k, day AS a, item AS b, n AS v FROM downloads
    WHERE source = 'apt' AND day >= ?1 AND day <= ?2 AND item IN ('kind:deb', 'kind:update-check')
  UNION ALL
  SELECT 'v', substr(item, 9), NULL, SUM(n) FROM downloads
    WHERE source = 'apt' AND day >= ?1 AND day <= ?2 AND substr(item, 1, 8) = 'version:' GROUP BY item
  UNION ALL
  SELECT 'c', substr(item, 9), NULL, SUM(n) FROM downloads
    WHERE source = 'apt' AND day >= ?1 AND day <= ?2 AND substr(item, 1, 8) = 'country:' GROUP BY item
  UNION ALL
  SELECT 'any', NULL, NULL, COUNT(*) FROM downloads WHERE source = 'apt' AND day >= ?1`;

const SNAP = `
  SELECT 'max' AS k, MAX(day) AS a, NULL AS b, NULL AS v FROM downloads WHERE source = 'snap'
  UNION ALL
  SELECT 'row', item, NULL, n FROM downloads
    WHERE source = 'snap' AND day = (SELECT MAX(day) FROM downloads WHERE source = 'snap')
      AND (item = 'kind:total' OR substr(item, 1, 8) = 'country:')
  UNION ALL
  SELECT 'total', day, NULL, n FROM (SELECT day, n FROM downloads WHERE source = 'snap' AND item = 'kind:total' ORDER BY day DESC LIMIT 26)`;

/**
 * Everything the dashboard shows, as plain data: one row per app plus one for all apps, the country,
 * version, system, language, and command lists, the crash counts by version, and the downloads.
 * `today` is a "YYYY-MM-DD" day.
 */
export async function gatherStats(db, env, days, today) {
  const start = addDays(today, -(days - 1));
  const prevStart = addDays(start, -days);
  const prevEnd = addDays(start, -1);   // the previous period is prevStart..prevEnd
  const dates = Array.from({ length: days }, (_, i) => addDays(start, i));
  const p = (sql, ...args) => db.prepare(sql).bind(...args);
  const results = await db.batch([
    p(ACTIVE, start, prevEnd, prevStart, today),                                   //  0
    p(NEW, start, today, prevStart, prevEnd),                                      //  1
    p(CRASHED, start, prevEnd, prevStart, today),                                  //  2
    p(SERIES, start),                                                              //  3
    p(latest("country"), start),                                                   //  4
    p(latest("version", "install, app"), start),                                   //  5
    p(latest("os"), start),                                                        //  6
    p(latest("lang"), start),                                                      //  7
    p("SELECT feature, app, SUM(n) AS times, COUNT(DISTINCT install) AS installs FROM counts WHERE day >= ?1 GROUP BY feature, app ORDER BY feature, app", start),   //  8
    p("SELECT feature, SUM(n) AS times, COUNT(DISTINCT install) AS installs FROM counts WHERE day >= ?1 GROUP BY feature", start),   //  9
    p("SELECT version, COUNT(*) AS n, COUNT(DISTINCT install) AS installs FROM crashes WHERE received >= ?1 GROUP BY version ORDER BY 2 DESC, 1", start),   // 10
    p("SELECT MIN(day) AS d FROM pings WHERE country IS NOT NULL"),                // 11
    p(GITHUB, start, today),                                                       // 12
    p(APT, start, today),                                                          // 13
    p(SNAP),                                                                       // 14
    p("SELECT value FROM state WHERE key = ?1", SNAP_STATUS_KEY),                  // 15
  ]);
  const rows = (i) => results[i].results;

  // Per app (and, under null, over all of them): numbers for this period and the one before.
  const byApp = (list) => new Map(list.map((r) => [r.app, r]));
  const active = byApp(rows(0)), fresh = byApp(rows(1)), crashed = byApp(rows(2));
  const series = new Map();
  for (const r of rows(3)) {
    if (!series.has(r.app)) series.set(r.app, new Map());
    series.get(r.app).set(r.day, r.n);
  }
  const num = (m, app, field) => (m.get(app) ? m.get(app)[field] ?? 0 : 0);
  const appRows = [...APPS.keys(), null].map((a) => ({
    app: a, name: a ? APPS.get(a) : "All apps",
    series: dates.map((day) => (series.get(a) && series.get(a).get(day)) || 0),
    active: num(active, a, "cur"), active_prev: num(active, a, "prev"),
    new: num(fresh, a, "cur"), new_prev: num(fresh, a, "prev"),
    crashes: num(crashed, a, "cur"), crashes_prev: num(crashed, a, "prev"),
  }));

  const perFeature = new Map();   // feature -> app -> [times, installs]
  for (const r of rows(8)) {
    if (!perFeature.has(r.feature)) perFeature.set(r.feature, new Map());
    perFeature.get(r.feature).set(r.app, [r.times, r.installs]);
  }
  const commands = rows(9).map((r) => ({ feature: r.feature, times: r.times, installs: r.installs, apps: perFeature.get(r.feature) ?? new Map() }))
    .sort((a, b) => b.installs - a.installs || b.times - a.times || (a.feature < b.feature ? -1 : a.feature > b.feature ? 1 : 0));

  const data = {
    days, today, start, dates, rows: appRows,
    countries: rows(4).map((r) => [r.c, r.n]), countries_since: rows(11)[0].d,
    versions: rows(5).map((r) => [r.c, r.n]), systems: rows(6).map((r) => [r.c, r.n]), langs: rows(7).map((r) => [r.c, r.n]),
    commands, crash_versions: rows(10).map((r) => [r.version, r.n, r.installs]),
  };
  data.downloads = await downloadsFrom(env, today, dates, rows(12), rows(13), rows(14), rows(15));
  data.kpi = appRows.find((r) => r.app === null);   // all apps, for callers that want one set of numbers
  return data;
}

/** The Downloads section's numbers, from the three summaries the queries above return. */
async function downloadsFrom(env, today, dates, githubRows, aptRows, snapRows, stateRows) {
  const days = dates.length;
  // GitHub
  const perDay = new Map(), versionGains = new Map(), totals = new Map();
  let since = null;
  for (const r of githubRows) {
    if (r.k === "day") perDay.set(`${r.b}|${r.a}`, r.v);
    else if (r.k === "ver") versionGains.set(r.a, r.v);
    else if (r.k === "tot") totals.set(r.a, r.v);
    else if (r.k === "since") since = r.a;
  }
  const platforms = {};
  for (const [plat] of PLATFORMS) {
    const series = dates.map((day) => perDay.get(`${plat}|${day}`) ?? 0);
    platforms[plat] = { total: totals.get(plat) ?? 0, series, period: series.reduce((a, b) => a + b, 0) };
  }
  const github = { since, platforms, versions: versionGains };

  // apt
  const index = new Map(dates.map((d, i) => [d, i]));
  const deb = new Array(days).fill(0), checks = new Array(days).fill(0), aptVersions = new Map(), aptCountries = new Map();
  let aptAny = 0;
  for (const r of aptRows) {
    if (r.k === "d") {
      const i = index.get(r.a);
      if (i !== undefined) (r.b === "kind:deb" ? deb : checks)[i] += r.v;
    } else if (r.k === "v") aptVersions.set(r.a, r.v);
    else if (r.k === "c") aptCountries.set(r.a, r.v);
    else if (r.k === "any") aptAny = r.v;
  }
  const sum = (xs) => xs.reduce((a, b) => a + b, 0);
  const apt = {
    connected: Boolean(env.CF_ANALYTICS_TOKEN), has_data: aptAny > 0, deb_series: deb, deb: sum(deb),
    check_series: checks, checks: sum(checks), versions: aptVersions, countries: aptCountries,
  };

  // Snap Store: the weekly installed base, newest first
  let newest = null, now = 0;
  const snapCountries = new Map(), snapSeries = [];
  for (const r of snapRows) {
    if (r.k === "max") newest = r.a;
    else if (r.k === "row") {
      if (r.a === "kind:total") now = r.v;
      else snapCountries.set(r.a.slice(8), r.v);
    } else if (r.k === "total") snapSeries.push(r.v);
  }
  snapSeries.reverse();   // oldest first
  const snap = {
    connected: Boolean((env.SNAP_METRICS_CREDENTIALS || "").trim()), has_data: newest !== null, day: newest,
    now: newest ? now : 0, series: snapSeries, countries: snapCountries,
  };
  const st = await snapStatusFrom(env, stateRows.length ? stateRows[0].value : null);
  snap.expired = st.expired_on;
  const last = st.fetched_on;
  // data buckets are weekly, so staleness is judged by the last fetch (or, before there is one on record, by the newest bucket + 7)
  const limit = last ? SNAP_STALE_DAYS : SNAP_STALE_DAYS + 7;
  const seen = last || newest;
  snap.fetched = seen;
  const seenNumber = seen ? dayNumber(seen) : null;
  snap.stale = Boolean(seen) && seenNumber !== null && dayNumber(today) - seenNumber > limit;

  const combined = new Map(github.versions);
  for (const [v, n] of aptVersions) combined.set(v, (combined.get(v) ?? 0) + n);
  return { github, apt, snap, versions: combined };
}

/** The 100 newest crash reports (of one app, or of all) as rows. */
export async function newestCrashes(db, app = null) {
  const statement = app
    ? db.prepare("SELECT happened, version, os, kind, code, frames, app FROM crashes WHERE app = ?1 ORDER BY id DESC LIMIT 100").bind(app)
    : db.prepare("SELECT happened, version, os, kind, code, frames, app FROM crashes ORDER BY id DESC LIMIT 100");
  return (await statement.all()).results;
}

