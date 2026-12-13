// Writes to the database. Every function takes the D1 binding first. Anything that must hold together goes
// in one db.batch(), which D1 runs as a single transaction: all of it or none.
import { MAX_CRASHES_PER_DAY } from "./parse.js";
import { monthLength } from "./util.js";

export const KEEP_MONTHS = 24;

/**
 * Stores a checked ping: the day's row for this install and app, and its counts, together or not at all.
 * Another ping the same day adds to the row's launches and to each count; a country found now replaces an
 * older one, and a missing country leaves it alone.
 */
export async function recordPing(db, ping, day, country = null) {
  const { install, version, os, osVersion, lang, launches, counts, app } = ping;
  const statements = [
    db.prepare(
      `INSERT INTO pings (day, install, app, version, os, os_version, lang, launches, country)
       VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)
       ON CONFLICT (day, install, app) DO UPDATE SET version = excluded.version,
         os = excluded.os, os_version = excluded.os_version, lang = excluded.lang,
         launches = launches + excluded.launches,
         country = COALESCE(excluded.country, country)`,
    ).bind(day, install, app, version, os, osVersion, lang, launches, country),
  ];
  if (Object.keys(counts).length > 0) {
    // All the counts in one statement: the feature names and numbers travel as one JSON text.
    statements.push(
      db.prepare(
        `INSERT INTO counts (day, install, app, feature, n)
         SELECT ?1, ?2, ?3, key, value FROM json_each(?4) WHERE 1
         ON CONFLICT (day, install, app, feature) DO UPDATE SET n = n + excluded.n`,
      ).bind(day, install, app, JSON.stringify(counts)),
    );
  }
  await db.batch(statements);
}

/**
 * Stores a checked crash report; false (and nothing stored) when the install has already sent its share for
 * the day from that app. The limit is part of the INSERT, so reports that arrive at the same moment can't
 * slip past it: SQLite runs one write at a time and counts inside the statement that writes.
 */
export async function recordCrash(db, crash, received) {
  const { install, version, os, kind, code, frames, happened, app } = crash;
  const result = await db.prepare(
    `INSERT INTO crashes (received, happened, install, version, os, kind, code, frames, app)
     SELECT ?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9
     WHERE (SELECT COUNT(*) FROM crashes WHERE received = ?1 AND install = ?3 AND app = ?9) < ?10`,
  ).bind(received, happened, install, version, os, kind, code, frames, app, MAX_CRASHES_PER_DAY).run();
  return result.meta.changes === 1;
}

/** The first day still kept: KEEP_MONTHS before today (Feb 29 falls back to Feb 28). */
export function cutoff(today) {
  const [y, m, d] = today.split("-").map(Number);
  const months = y * 12 + m - 1 - KEEP_MONTHS;
  const year = Math.floor(months / 12), month = (months % 12) + 1;
  let day = d;
  while (day > monthLength(year, month)) day -= 1;
  return `${String(year).padStart(4, "0")}-${String(month).padStart(2, "0")}-${String(day).padStart(2, "0")}`;
}

/** Deletes pings, counts, crash reports, and download rows older than KEEP_MONTHS; returns how many rows went. */
export async function purge(db, today) {
  const first = cutoff(today);
  const results = await db.batch([
    db.prepare("DELETE FROM pings WHERE day < ?1").bind(first),
    db.prepare("DELETE FROM counts WHERE day < ?1").bind(first),
    db.prepare("DELETE FROM crashes WHERE received < ?1").bind(first),
    db.prepare("DELETE FROM downloads WHERE day < ?1").bind(first),
  ]);
  return results.reduce((sum, r) => sum + r.meta.changes, 0);
}

/**
 * The two statements that replace download rows: byDay is a Map of day -> Map of item -> count, and each
 * (day, source) is replaced whole. Returns { statements, rows }. The rows travel as one JSON text, so any
 * number of them is two statements and two bound values.
 */
export function downloadStatements(db, source, byDay) {
  const rows = [];
  for (const [day, items] of byDay) for (const [item, n] of items) rows.push([day, item, Math.trunc(Number(n))]);
  const statements = [
    db.prepare("DELETE FROM downloads WHERE source = ?1 AND day IN (SELECT value FROM json_each(?2))").bind(source, JSON.stringify([...byDay.keys()])),
  ];
  if (rows.length > 0) {
    statements.push(
      db.prepare(
        `INSERT INTO downloads (day, source, item, n)
         SELECT json_extract(value, '$[0]'), ?1, json_extract(value, '$[1]'), json_extract(value, '$[2]') FROM json_each(?2)`,
      ).bind(source, JSON.stringify(rows)),
    );
  }
  return { statements, rows: rows.length };
}

/** byDay: Map of day -> Map of item -> count. Each (day, source) is replaced whole. Returns the rows stored. */
export async function storeDownloads(db, source, byDay) {
  const { statements, rows } = downloadStatements(db, source, byDay);
  await db.batch(statements);
  return rows;
}

// ---------------------------------------------------------------- small notes the program keeps for itself
// The state table holds two things: the Snap Store login's newest discharge ("snap-login") and the last
// fetch's outcome ("snap-status"). Each value is JSON text.

export async function getState(db, key) {
  const row = await db.prepare("SELECT value FROM state WHERE key = ?1").bind(key).first();
  return parseState(row && row.value);
}

export function parseState(text) {
  try {
    const data = JSON.parse(text);
    return data && typeof data === "object" && !Array.isArray(data) ? data : {};
  } catch {
    return {};
  }
}

export function setStateStatement(db, key, data) {
  return db.prepare("INSERT INTO state (key, value) VALUES (?1, ?2) ON CONFLICT (key) DO UPDATE SET value = excluded.value")
    .bind(key, JSON.stringify(data));
}

export async function setState(db, key, data) {
  await setStateStatement(db, key, data).run();
}
