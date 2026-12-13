// Download counts (GitHub, apt, Snap Store), fetched once a day by the scheduled job.
// Each source is asked for its counts and the totals go in the downloads table:
//   downloads(day, source, item, n), one row per day, source, and item. Items, by source:
//     github  "release:<tag>:<platform>"  the CUMULATIVE count GitHub shows for that release's installers
//             (platform: windows, macos, linux), as of day; downloads in a period = differences between snapshots.
//     apt     "kind:deb" / "kind:update-check"  requests that day answered 200, 206, or 304 for a .deb or for
//             dists/*/(In)Release; "version:<v>" .deb requests by version; "country:<CC>" update checks by country.
//     snap    "kind:total", "version:<v>", "country:<CC>"  the weekly installed base in the bucket dated day.
// The network call is a parameter, http(url, headers, body) -> parsed JSON, so tests run with no network.
// A fetcher returns the number of rows it stored, or null when its credentials aren't set; errors propagate to
// runDownloadFetchers(), which logs the error's type and nothing else (never a URL or a secret).
import { httpJson } from "./downloads-http.js";
import { VERSION_LOOSE, isInt } from "./parse.js";
import { purge, storeDownloads } from "./store.js";
import { fetchSnap } from "./snap.js";
import { addDays, errorType, utcToday } from "./util.js";

export const GITHUB_RELEASES = "https://api.github.com/repos/JeffOffice/jeffoffice/releases?per_page=100";
export const CF_GRAPHQL = "https://api.cloudflare.com/client/v4/graphql";
export const CF_DEFAULT_ZONE = "1ca02c63d10f2fe1b656aa2bdb7e1196";
export const APT_HOST = "apt.jeffoffice.com";
export const APT_BACKFILL_DAYS = 7;   // earlier days fetched when missing; Cloudflare keeps adaptive data at least 31 days on every plan
const APT_OK_STATUS = [200, 206, 304];

export const PLATFORMS = [["windows", "Windows installer"], ["macos", "Mac disk image"], ["linux", "Linux .deb, AppImage"]];   // all from GitHub
const ASSET_PLATFORM = [[/^JeffOffice-Setup.*\.exe$/, "windows"], [/\.dmg$/, "macos"], [/\.(deb|AppImage)$/, "linux"]];
const DEB_VERSION = /_([0-9][0-9A-Za-z.+~-]*?)_[a-z0-9]+\.deb$/;
const APT_RELEASE_PATH = /^\/dists\/[^/]+\/(InRelease|Release)\n?$/;

function assetPlatform(name) {
  const hit = ASSET_PLATFORM.find(([rx]) => rx.test(name));
  return hit ? hit[1] : null;
}

/** A snapshot of the release download counters, stored under today's date (no credentials needed).
 *  Only the first page (100 releases) is read. */
export async function fetchGithub({ db, http = httpJson, today = utcToday() }) {
  const releases = await http(GITHUB_RELEASES, { Accept: "application/vnd.github+json" });
  const items = new Map();
  for (const rel of releases) {
    const tag = rel.tag_name;
    if (rel.draft || typeof tag !== "string" || !VERSION_LOOSE.test(tag.replace(/^v+/, ""))) continue;
    for (const a of rel.assets ?? []) {
      const plat = typeof a.name === "string" ? assetPlatform(a.name) : null;
      if (plat && isInt(a.download_count)) {
        const key = `release:${tag}:${plat}`;
        items.set(key, (items.get(key) ?? 0) + a.download_count);
      }
    }
  }
  return storeDownloads(db, "github", new Map([[today, items]]));
}

const APT_QUERY = "query($zone:string!,$day:Date!,$host:string!){viewer{zones(filter:{zoneTag:$zone}){" +
  "httpRequestsAdaptiveGroups(limit:10000,filter:{date:$day,clientRequestHTTPHost:$host},orderBy:[count_DESC]){" +
  "count dimensions{clientRequestPath clientCountryName edgeResponseStatus}}}}}";

/** The downloads items for one day's Cloudflare groups. clientCountryName is Cloudflare's two-letter code. */
export function aptDayItems(groups) {
  const items = new Map([["kind:deb", 0], ["kind:update-check", 0]]);
  const add = (key, n) => items.set(key, (items.get(key) ?? 0) + n);
  for (const g of groups) {
    const dim = g.dimensions || {}, n = g.count || 0;
    if (!APT_OK_STATUS.includes(dim.edgeResponseStatus) || !isInt(n)) continue;
    const path = dim.clientRequestPath || "";
    if (path.endsWith(".deb")) {
      add("kind:deb", n);
      const m = DEB_VERSION.exec(path);
      if (m && VERSION_LOOSE.test(m[1])) add("version:" + m[1], n);
    } else if (APT_RELEASE_PATH.test(path)) {
      add("kind:update-check", n);
      const cc = dim.clientCountryName || "";
      if (/^[A-Za-z]{2}$/.test(cc)) add("country:" + cc.toUpperCase(), n);
    }
  }
  return items;
}

/** Yesterday's (UTC) apt traffic from Cloudflare's GraphQL Analytics API, and any of the 7 days before that not
 *  stored yet. One query per day: that stays inside every plan's one-day query window. Counts are Cloudflare's
 *  sampled estimates. Days already fetched are stored even if a later day fails. */
export async function fetchApt({ db, env, http = httpJson, today = utcToday() }) {
  const token = env.CF_ANALYTICS_TOKEN || "";
  if (!token) return null;
  const zone = env.CF_ZONE_ID || CF_DEFAULT_ZONE;
  const yesterday = addDays(today, -1);
  const earliest = addDays(yesterday, -APT_BACKFILL_DAYS);
  const { results } = await db.prepare("SELECT day FROM downloads WHERE source = 'apt' AND item = 'kind:update-check' AND day >= ?1").bind(earliest).all();
  const have = new Set(results.map((r) => r.day));
  const days = [yesterday];
  for (let i = 1; i <= APT_BACKFILL_DAYS; i++) if (!have.has(addDays(yesterday, -i))) days.push(addDays(yesterday, -i));
  const byDay = new Map();
  let failure = null;
  try {
    for (const day of days) {
      const answer = await http(CF_GRAPHQL, { Authorization: "Bearer " + token, "Content-Type": "application/json" },
        { query: APT_QUERY, variables: { zone, day, host: APT_HOST } });
      if (answer.errors && answer.errors.length) throw new Error("graphql errors");
      const zones = ((answer.data || {}).viewer || {}).zones || [];
      if (!zones.length) throw new Error("no zone");
      byDay.set(day, aptDayItems(zones[0].httpRequestsAdaptiveGroups || []));
    }
  } catch (e) {
    failure = e;
  }
  const rows = byDay.size ? await storeDownloads(db, "apt", byDay) : 0;
  if (failure) throw failure;
  return rows;
}

export const FETCHERS = [["github", fetchGithub], ["apt", fetchApt], ["snap", fetchSnap]];

/** Runs each fetcher; a failure is logged as one short line (the error's type only) and the others still run. */
export async function runDownloadFetchers({ db, env, today = utcToday(), http = httpJson, fetchers = FETCHERS }) {
  const done = {};
  for (const [name, fetcher] of fetchers) {
    try {
      done[name] = await fetcher({ db, env, today, http });
      console.log(`downloads ${name}: ${done[name] === null ? "skipped, not connected" : done[name] + " rows"}`);
    } catch (e) {
      done[name] = null;
      console.log(`downloads ${name} failed: ${e && e.note ? e.note : errorType(e)}`);
    }
  }
  return done;
}

/** What the daily schedule does: delete what's older than 24 months, then fetch the three download counts.
 *  One step failing doesn't stop the others. */
export async function runDaily({ db, env, today = utcToday(), http = httpJson, fetchers = FETCHERS }) {
  try {
    console.log(`purged ${await purge(db, today)} rows older than 24 months`);
  } catch (e) {
    console.log(`purge failed: ${errorType(e)}`);
  }
  return runDownloadFetchers({ db, env, today, http, fetchers });
}
