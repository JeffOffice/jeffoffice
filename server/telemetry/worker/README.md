# JeffOffice telemetry, as a Cloudflare Worker

This folder is the telemetry server (`../main.py`) rewritten as a Cloudflare Worker with a D1 database. It takes the same
messages, keeps the same tables, and serves the same pages. The one change that shows: the country of each message comes
from Cloudflare when the message arrives, so there is no country-list download and no address handling.

Nothing here has been deployed. The Python server is untouched and keeps running until you switch over.

## What is where

| File | What it does |
| --- | --- |
| `src/index.js` | The Worker: routes, body limit, answers; the daily schedule calls `runDaily`. |
| `src/parse.js` | The rules for a ping and a crash report. |
| `src/store.js` | Every write: ping and counts, crash (with its 10-a-day limit), purge, downloads, the `state` table. |
| `src/stats.js`, `src/render.js` | The `/stats` and `/crashes` numbers (all in SQL) and their pages. |
| `src/downloads.js`, `src/snap.js` | The daily GitHub, apt (Cloudflare analytics), and Snap Store counts. |
| `src/auth.js` | The password check for `/stats` and `/crashes`. |
| `migrations/0001_init.sql` | The tables, the same as `main.py` plus `state` (which replaces the two Snap files). |
| `wrangler.jsonc` | Settings. Logging is off. One daily schedule, 04:37 UTC. |
| `forget.mjs` | Deletes everything kept for one install id. |
| `export-sql.mjs` | Turns the Python server's SQLite file into SQL for D1. |
| `parity.mjs`, `parity_server.py` | Runs `main.py` and the Worker on the same data and requests and compares them. |
| `cpu.mjs` | Estimates the Worker's CPU time per request and counts database queries. |

## Test it

You need Node 22 or newer.

    cd server/telemetry/worker
    npm install
    npm test

The tests run the Worker in Miniflare (Cloudflare's local runtime) with a local D1 database. They call no outside service:
GitHub, Cloudflare, and the Snap Store are replaced by fakes. `npm run parity -- /path/to/telemetry.db` compares against
`main.py` (needs `python3`); it copies the file and never changes it.

Set `WRANGLER_SEND_METRICS=false` if you run `npx wrangler` yourself; it keeps Wrangler from sending usage data.

## Deploy

1. `npx wrangler login`, then `npx wrangler d1 create jeffoffice-telemetry`. Put the printed `database_id` in `wrangler.jsonc`
   (it holds a placeholder now).
2. `npx wrangler d1 migrations apply DB --remote`
3. Set the secrets, one at a time (Wrangler asks for each value; nothing goes in a file):
   - `npx wrangler secret put STATS_PASSWORD`
   - `npx wrangler secret put CF_ANALYTICS_TOKEN` (the apt download counts)
   - `npx wrangler secret put SNAP_METRICS_CREDENTIALS` (the Snap Store counts)
   - optional: `CF_ZONE_ID` and `SNAP_ID` if they differ from the built-in defaults
4. Move the old numbers over (see the next section), then `npx wrangler deploy`.
5. `wrangler.jsonc` names `telemetry.jeffoffice.com` as a custom domain, so that deploy moves the address. Delete the old DNS
   record for the name first: Cloudflare refuses a custom domain whose name already has one.

Without `STATS_PASSWORD` the two private pages refuse everyone.

## Move the old data

    node export-sql.mjs /path/to/telemetry.db > data.sql
    npx wrangler d1 execute DB --remote --file data.sql

Work from a copy of the file. `data.sql` holds every install id: delete it afterward and never commit it. Load it before the
first real message arrives, or into an empty database, because it inserts rows and does not merge.

## Forget one install

    node forget.mjs 0f8fad5b-d9cb-469f-a165-70867728950e --remote

This deletes that install's pings, counts, and crash reports. The id must be a lowercase UUID; anything else is refused before
a command runs. Without `--remote` it works on the local test database.

## Limits to know about (Cloudflare Workers Free plan)

- 10 ms of CPU per request, and 50 outside requests and 50 database queries per run. A ping uses 2 queries, a crash report 1,
  `/stats` 16 (in one batch), `/crashes` 1. `cpu.mjs` measures the CPU part.
- At most 100 bound values per query. Bulk writes pass one JSON text and unpack it in SQL (`json_each`).
- D1 free plan reads 5 million rows a day. `/stats` scans the GitHub download rows once per page view.
