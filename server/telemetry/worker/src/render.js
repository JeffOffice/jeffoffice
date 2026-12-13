// The render layer: HTML and CSS only. It takes the plain data gatherStats() returns and knows nothing about SQL,
// so the page's design can be swapped on its own. The pages are the Python collector's, character for character,
// except for the sentences about where the country comes from.
import { COUNTRIES } from "./countries.js";
import { PLATFORMS } from "./downloads.js";
import { APPS } from "./parse.js";
import { DEFAULT_DAYS, PERIODS } from "./stats.js";
import { ABOUT, COUNTRY_SOURCE, FOOTER_LINKS, MAP_JS, STYLE, ATLAS_SCRIPTS } from "./static.js";
import { esc as e, fixed, pyJson } from "./util.js";

export { ABOUT };

const OS_NAMES = new Map([["windows", "Windows"], ["macos", "macOS"], ["linux", "Linux"]]);

function pageUrl(page, app = null, days = null) {
  const query = [];
  if (app !== null) query.push(`app=${encodeURIComponent(app)}`);
  if (days !== null && days !== DEFAULT_DAYS) query.push(`days=${days}`);
  return "/" + page + (query.length ? "?" + query.join("&") : "");
}

/** options: [text, url, value] triples; the one equal to current is marked. */
function chips(options, current, label) {
  const links = options.map(([t, u, v]) => `<a href="${e(u)}"${v === current ? " aria-current=page" : ""}>${e(t)}</a>`).join("");
  return `<nav class="chips" aria-label="${e(label)}">${links}</nav>`;
}

function appChips(page, app, days = null) {
  const options = [["All", pageUrl(page, null, days), null], ...[...APPS].map(([a, name]) => [name, pageUrl(page, a, days), a])];
  return chips(options, app, "App");
}

const pct = (n, total) => (total ? `${fixed((100 * n) / total, 0)}%` : "0%");

/** rows: [value, count]: label, a bar relative to the biggest, and the count (the share is in the hover text). */
function barList(rows, { empty = "none yet", label = (v) => v, wide = false } = {}) {
  if (!rows.length) return `<p class="muted">${e(empty)}</p>`;
  const total = rows.reduce((sum, [, n]) => sum + n, 0);
  const top = Math.max(...rows.map(([, n]) => n));
  const items = rows.map(([v, n]) => `<li title="${e(String(label(v)))}: ${n} (${pct(n, total)})"><span class="l">${e(String(label(v)))}</span>` +
    `<span class="t"><span style="width:${fixed((100 * n) / top, 1)}%"></span></span><span class="n">${n}</span></li>`).join("");
  return `<ul class="rows${wide ? " wide" : ""}">${items}</ul>`;
}

/** The change against the previous equal period, as a small line under a number. */
function delta(cur, prev, fewerIsBetter = false) {
  if (prev === 0) return cur === 0 && !fewerIsBetter ? '<span class="delta">no earlier data</span>' : '<span class="delta">was 0</span>';
  const change = (100 * (cur - prev)) / prev;
  const cls = change === 0 ? "" : change > 0 !== fewerIsBetter ? "up" : "down";   // the class picks the color: up is green, down is red
  return `<span class="delta ${cls}">${change > 0 ? "+" : ""}${fixed(change, 0)}%</span>`;
}

function sparkline(values, color, label) {
  const w = 160, h = 30, pad = 5;
  const peak = Math.max(1, ...values);
  const n = values.length;
  const pts = values.map((v, i) => [pad + (w - 2 * pad) * (i / Math.max(n - 1, 1)), h - pad - ((h - 2 * pad) * v) / peak]);
  const f1 = (x) => fixed(x, 1);
  const line = pts.map(([x, y]) => `${f1(x)},${f1(y)}`).join(" ");
  const area = `${f1(pts[0][0])},${h - pad} ${line} ${f1(pts[n - 1][0])},${h - pad}`;
  const [x, y] = pts[n - 1];
  return `<svg width="${w}" height="${h}" viewBox="0 0 ${w} ${h}" preserveAspectRatio="none" role="img" aria-label="${e(label)}">` +
    `<title>${e(label)}</title><polygon points="${area}" fill="${color}" fill-opacity=".12"/>` +
    `<polyline points="${line}" fill="none" stroke="${color}" stroke-width="2" stroke-linejoin="round" stroke-linecap="round"/>` +
    `<circle cx="${f1(x)}" cy="${f1(y)}" r="3.5" fill="${color}" stroke="var(--card)" stroke-width="2"/></svg>`;
}

const byCountThenName = ([ka, a], [kb, b]) => b - a || (ka < kb ? -1 : ka > kb ? 1 : 0);

function renderMap(d) {
  const known = new Map();
  let unknown = 0;
  for (const [code, n] of d.countries) {
    if (COUNTRIES.has(code)) known.set(code, n);
    else unknown += n;
  }
  const data = new Map([...known].map(([c, n]) => [COUNTRIES.get(c)[0], [n, COUNTRIES.get(c)[1]]]));
  const payload = pyJson(data).replaceAll("<", "\\u003c");
  const top = [...known].sort(byCountThenName).slice(0, 8);
  const since = d.countries_since;
  const note = since ? `Countries are known for reports since ${e(since)}.` : "No country is known yet: it is recorded for reports from now on.";
  const rows = barList(top, { empty: "no countries yet", label: (c) => COUNTRIES.get(c)[1] });
  return `<div class="two"><section class="card"><h2>Active installs by country, ${d.days} days</h2>` +
    `<div class="mapbox"><svg id="map" viewBox="0 0 960 480" role="img" aria-label="World map of active installs by country"></svg>` +
    `<p id="map-status" class="muted small">Loading the map…</p></div>` +
    `<script type="application/json" id="country-data">${payload}</script>` +
    `<p class="muted small">Active installs in the last ${d.days} days from every source: Windows, Mac, apt, Snap, and direct downloads. Each install is counted once, in the country its newest report came from. Only installs with usage statistics turned on are included. ${note}</p></section>` +
    `<section class="card"><h2>Active installs, top countries</h2>${rows}<p>Unknown: ${unknown}</p><p class="muted small">The same installs as the map.</p></section></div>`;
}

/** The Downloads section: a table like the per-app one, then small cards when there is something to list. */
function renderDownloads(d) {
  const { downloads: dl, days } = d;
  const { github: gh, apt, snap } = dl;
  const named = (name, source) => `${e(name)}<span class="delta">${e(source)}</span>`;
  const row = (name, source, series, label, main, sub = "", total = "", color = "var(--bar)") => {
    const spark = series.length ? sparkline(series, color, label) : "";
    return `<tr><td class="app">${named(name, source)}</td><td class="spark">${spark}</td><td class="r">${main}${sub}</td><td class="r">${total}</td></tr>`;
  };
  const off = (name, source, what) => `<tr><td class="app">${named(name, source)}</td><td class="muted" colspan="3">${e(what)}: not connected yet</td></tr>`;

  let body = "";
  for (const [plat, name] of PLATFORMS) {
    const p = gh.platforms[plat];
    body += row(name, "GitHub releases", p.series, `${name}: ${p.period} in ${days} days`, p.period, "", p.total);
  }
  if (!apt.connected) {
    body += off("apt", "apt.jeffoffice.com", "apt");
  } else {
    const sub = `<span class="delta">${apt.checks} update checks</span>`;
    body += row("apt (.deb)", "apt.jeffoffice.com", apt.check_series, `apt update checks per day: ${apt.checks} in ${days} days`, apt.deb, sub, "");
  }
  if (!snap.connected) {
    body += off("Snap Store", "snapcraft.io", "Snap Store");
  } else if (snap.day) {
    body += row("Snap Store", "snapcraft.io", snap.series, `Snap installed base, week of ${snap.day}: ${snap.now}`, snap.now,
      '<span class="delta">installed now</span>', "");
  } else {
    body += `<tr><td class="app">${named("Snap Store", "snapcraft.io")}</td><td class="muted" colspan="3">no data yet</td></tr>`;
  }
  if (snap.connected && (snap.expired || snap.stale)) {
    const what = snap.expired ? `the saved login has expired; last number is from ${snap.day || "never"}` : `last fetched ${snap.fetched}`;
    body += `<tr><td class="muted small" colspan="4">Snap Store: ${e(what)}</td></tr>`;
  }
  const since = gh.since;
  let notes = since
    ? `GitHub counts downloads, not people: repeats count, and automatic programs, including our own release jobs, download most files at least once per release. The Windows .zip is not included. Daily counts start on ${e(since)}. All time is GitHub's own total. `
    : "GitHub's counts start with the first daily snapshot, which hasn't been taken yet. ";
  if (apt.connected) {
    notes += "For apt, the number is .deb downloads, and the graph shows update checks. For Snap, the number and graph show computers with the snap installed, not downloads.";
  }
  const table = `<section class="card"><h2>Downloads</h2><div class="tablewrap"><table class="dl"><tr><th></th><th class="spark">Per day</th>` +
    `<th class="r">Last ${days} days</th><th class="r">All time</th></tr>${body}</table></div>` +
    `<p class="muted small">${notes}</p></section>`;
  const top = (m) => [...m].sort(byCountThenName).slice(0, 8);
  const country = (c) => (COUNTRIES.has(c) ? COUNTRIES.get(c)[1] : c);
  const cards = [
    [`Downloads by version, ${days} days`, top(dl.versions), (v) => v,
      "GitHub and apt downloads added together. Snap is not included."],
    ["Snap Store installs by country", top(snap.countries), country,
      "Computers with the snap installed, as counted by the Snap Store for its newest week. Snap only."],
    [`apt update checks by country, ${days} days`, top(apt.countries), country,
      "Times a computer asked the apt repository for updates. One computer can ask many times, so this is not a number of people."],
  ].filter(([, rows]) => rows.length)
    .map(([title, rows, label, about]) => `<section class="card"><h2>${e(title)}</h2>${barList(rows, { label })}<p class="muted small">${about}</p></section>`).join("");
  return table + (cards ? `<div class="cards">${cards}</div>` : "");
}

export function renderStats(d) {
  const days = d.days;
  let body = "";
  for (const r of d.rows) {
    const color = r.app ? `var(--c-${r.app})` : "var(--gray)";
    const swatch = r.app ? `<span class="sw" style="background:${color}"></span>` : "";
    const last = r.series.length ? r.series[r.series.length - 1] : 0;
    const spark = sparkline(r.series, color, `${r.name}: ${last} active on ${d.today}`);
    body += `<tr><td class="app">${swatch}${e(r.name)}</td><td class="spark">${spark}</td>` +
      `<td class="r">${r.active}${delta(r.active, r.active_prev)}</td>` +
      `<td class="r">${r.new}${delta(r.new, r.new_prev)}</td>` +
      `<td class="r">${r.crashes}${delta(r.crashes, r.crashes_prev, true)}</td></tr>`;
  }
  const table = `<section class="card"><div class="tablewrap"><table><tr><th>App</th><th class="spark">Active per day</th>` +
    `<th class="r">Active, ${days} days</th><th class="r">New</th><th class="r">Crashes</th></tr>${body}</table></div>` +
    `<p class="muted small">Active and New count installs with usage statistics turned on, from every source. Crashes counts crash reports. The small figures compare with the ${days} days before. ` +
    `An install that uses several apps is counted once in each app and once in All apps.</p></section>`;
  const unknown = (v) => v || "(unknown)";
  const cards = [
    ["Version", barList(d.versions, { label: unknown })],
    ["Operating system", barList(d.systems, { label: (v) => (OS_NAMES.has(v) ? OS_NAMES.get(v) : v) || "(unknown)" })],
    ["Language", barList(d.langs.slice(0, 8), { label: unknown })],
    ["Top commands", barList(d.commands.slice(0, 8).map((c) => [c.feature, c.installs]), { wide: true })],
  ].map(([title, rows]) => `<section class="card"><h2>${e(title)}</h2>${rows}</section>`).join("");

  const cmds = d.commands;
  const crows = cmds.map((c) => `<tr><td>${e(c.feature)}</td><td>${e([...c.apps].filter(([a]) => APPS.has(a)).map(([a, v]) => `${APPS.get(a)} ${v[1]}`).join(", "))}</td>` +
    `<td class="r">${c.times}</td><td class="r">${c.installs}</td></tr>`).join("");
  const allcmds = cmds.length
    ? `<details><summary>Show all ${cmds.length} commands</summary><div class="card"><div class="tablewrap"><table>` +
      `<tr><th>Command</th><th>Installs by app</th><th class="r">Times</th><th class="r">Installs</th></tr>${crows}</table></div></div></details>`
    : "";
  const crashRows = d.crash_versions.map(([v, n, i]) => `<tr><td>${e(v)}</td><td class="r">${n}</td><td class="r">${i}</td></tr>`).join("");
  const crashes = crashRows
    ? `<div class="tablewrap"><table><tr><th>Version</th><th class="r">Reports</th><th class="r">Installs</th></tr>${crashRows}</table></div>`
    : '<p class="muted">No crashes in this period.</p>';
  const period = chips(PERIODS.map((n) => [`${n} days`, pageUrl("stats", null, n), n]), days, "Period");
  return `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>JeffOffice usage</title>
<style>${STYLE}</style>
<main>
<div class="head"><h1>JeffOffice usage</h1><div class="right"><span class="muted small">Times are UTC</span>${period}</div></div>
${table}
${renderDownloads(d)}
${renderMap(d)}
<p class="muted small">The four lists below also count active installs with usage statistics turned on. Under Version, an install that uses several apps is counted once for each app.</p>
<div class="cards">${cards}</div>
${allcmds}
<section class="card"><h2>Crashes by version, last ${days} days</h2>${crashes}<p><a href="/crashes">The newest crash reports</a></p></section>
<footer>Download counts from GitHub, Cloudflare, and the Snap Store. ${e(COUNTRY_SOURCE)}<br>${FOOTER_LINKS}</footer>
</main>
${ATLAS_SCRIPTS.map((u) => `<script defer src="${u}"></script>`).join("")}
<script>${MAP_JS}</script>
`;
}

/** The 100 newest reports (of one app, or of all); the ones that stopped in the same place share a row. */
export function renderCrashes(rows, app = null) {
  const groups = new Map();
  for (const { happened, version, os, kind, code, frames, app: a } of rows) {
    const key = JSON.stringify([kind, code, frames, a]);
    if (!groups.has(key)) groups.set(key, { kind, code, frames, a, n: 0, latest: happened, versions: [], systems: [] });
    const g = groups.get(key);
    g.n += 1;
    if (happened > g.latest) g.latest = happened;
    if (!g.versions.includes(version)) g.versions.push(version);
    if (!g.systems.includes(os)) g.systems.push(os);
  }
  const name = app ? APPS.get(app) : "All apps";

  const row = (g) => {
    const shown = g.kind === "exception" ? `0x${(g.code >>> 0).toString(16).toUpperCase().padStart(8, "0")}` : String(g.code);
    const stack = JSON.parse(g.frames).map((f) => e(`${f.module}+0x${f.offset.toString(16)}`)).join("<br>");
    const cells = [g.n, ...(app ? [] : [APPS.has(g.a) ? APPS.get(g.a) : g.a]), g.latest, g.versions.join(", "),
      g.systems.map((x) => (OS_NAMES.has(x) ? OS_NAMES.get(x) : x)).join(", "), g.kind, shown];
    const where = stack ? `<code>${stack}</code>` : "<i>no frames</i>";
    return "<tr>" + cells.map((c) => `<td>${e(String(c))}</td>`).join("") + `<td>${where}</td></tr>`;
  };

  const heads = ["Reports", ...(app ? [] : ["App"]), "Latest", "Version", "System", "Kind", "Code", "Where it stopped"];
  const body = [...groups.values()].map(row).join("") || `<tr><td colspan="${heads.length}">none yet</td></tr>`;
  const head = heads.map((h) => `<th>${h}</th>`).join("");
  return `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>JeffOffice crashes</title>
<style>${STYLE}</style>
<main>
<div class="head"><h1>${e(name)}: crashes</h1><span class="muted small">Dates are UTC. <a href="/stats">Back to the numbers</a></span></div>
<div style="margin-bottom:1rem">${appChips("crashes", app)}</div>
<section class="card"><p class="muted">The newest 100 crash reports, with the ones that stopped in the same place on one row.</p>
<div class="tablewrap"><table><tr>${head}</tr>${body}</table></div></section>
<footer>${FOOTER_LINKS}</footer>
</main>
`;
}
