#!/usr/bin/env node
// Turns the Python collector's SQLite file into INSERT statements for the D1 database (one statement per line,
// each under 90 KB, which D1 accepts). Use it once, to move the existing numbers:
//
//   node export-sql.mjs /path/to/telemetry.db > data.sql
//   npx wrangler d1 execute DB --local  --file data.sql     # try it on your own machine first
//   npx wrangler d1 execute DB --remote --file data.sql     # the live database
//
// The file is only read. It carries the four data tables; the Snap Store notes are not in it (the program
// writes them again at its next daily fetch). Never commit the output: it holds every install id.
import { DatabaseSync } from "node:sqlite";
import { fileURLToPath } from "node:url";

// The tables, with their columns in the order the D1 schema has them, and the order rows go in.
const TABLES = [
  ["pings", ["day", "install", "app", "version", "os", "os_version", "lang", "launches", "country"], "rowid"],
  ["counts", ["day", "install", "app", "feature", "n"], "rowid"],
  ["crashes", ["id", "received", "happened", "install", "version", "os", "kind", "code", "frames", "app"], "id"],
  ["downloads", ["day", "source", "item", "n"], "rowid"],
];
const MAX_STATEMENT = 90 * 1024;
const MAX_ROWS = 100;

function literal(value) {
  if (value === null || value === undefined) return "NULL";
  if (typeof value === "number") return String(value);
  if (typeof value === "bigint") return value.toString();
  // Quote it, and spell newlines out so a statement stays on one line.
  return "'" + String(value).replace(/'/g, "''").replace(/\r/g, "' || char(13) || '").replace(/\n/g, "' || char(10) || '") + "'";
}

/** The INSERT statements (without the trailing semicolon) for every row of the file at `path`. */
export function exportStatements(path) {
  const db = new DatabaseSync(path, { readOnly: true });
  try {
    const out = [];
    for (const [table, columns, order] of TABLES) {
      const head = `INSERT INTO ${table} (${columns.join(", ")}) VALUES `;
      let values = [], size = head.length;
      const flush = () => {
        if (values.length) out.push(head + values.join(", "));
        values = [];
        size = head.length;
      };
      // all(), not iterate(): Node 22.13 can free the statement while iterate() is still reading ("statement has been finalized").
      for (const row of db.prepare(`SELECT ${columns.join(", ")} FROM ${table} ORDER BY ${order}`).all()) {
        const tuple = "(" + columns.map((c) => literal(row[c])).join(", ") + ")";
        if (values.length >= MAX_ROWS || size + tuple.length + 2 > MAX_STATEMENT) flush();
        values.push(tuple);
        size += tuple.length + 2;
      }
      flush();
    }
    return out;
  } finally {
    db.close();
  }
}

if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1]) {
  if (process.argv.length !== 3) {
    console.error("usage: node export-sql.mjs <telemetry.db> > data.sql");
    process.exitCode = 2;
  } else {
    process.stdout.write(exportStatements(process.argv[2]).map((s) => s + ";\n").join(""));
  }
}
