#!/usr/bin/env node
// Deletes everything kept for one install id (its pings, counts, and crash reports), for a person who asks.
// The privacy notice at https://www.jeffoffice.com/privacy says how a person asks.
//
//   node forget.mjs <install id>             the database on your machine (`wrangler dev` and tests), to see it work
//   node forget.mjs <install id> --remote    the live database (needs `npx wrangler login` first; Wrangler asks before it runs)
//
// The id is checked first: it must be a UUID in the form the apps send (lowercase, with dashes), so nothing else can
// reach the SQL. The same statements are what you'd paste into `wrangler d1 execute DB --remote --command "..."`.
import { spawnSync } from "node:child_process";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
const TABLES = ["pings", "counts", "crashes"];

/** The DELETE statements for one install, one per table. Throws when `install` isn't a UUID. */
export function forgetStatements(install) {
  if (typeof install !== "string" || !UUID.test(install)) {
    throw new Error("That is not an install id (a lowercase UUID like 0f8fad5b-d9cb-469f-a165-70867728950e).");
  }
  return TABLES.map((table) => `DELETE FROM ${table} WHERE install = '${install}'`);
}

function main(argv) {
  const [install, ...flags] = argv;
  const extra = flags.filter((f) => f !== "--remote");
  if (!install || extra.length) {
    console.error("usage: node forget.mjs <install id> [--remote]");
    return 2;
  }
  let statements;
  try {
    statements = forgetStatements(install);
  } catch (e) {
    console.error(e.message);
    return 2;
  }
  const where = flags.includes("--remote") ? "--remote" : "--local";
  const wrangler = join(dirname(fileURLToPath(import.meta.url)), "node_modules", "wrangler", "bin", "wrangler.js");
  const run = spawnSync(process.execPath, [wrangler, "d1", "execute", "DB", where, "--command", statements.join("; ")], {
    stdio: "inherit", env: { ...process.env, WRANGLER_SEND_METRICS: "false" },
  });
  return run.status ?? 1;
}

if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1]) process.exitCode = main(process.argv.slice(2));
