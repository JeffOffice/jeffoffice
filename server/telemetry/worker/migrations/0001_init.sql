-- The tables the Python collector kept in SQLite, with the same columns, keys, and indexes,
-- plus "state" for the two small notes that used to be files (snap-login.json and snap-status.json).

CREATE TABLE pings (
    day TEXT NOT NULL, install TEXT NOT NULL, app TEXT NOT NULL DEFAULT 'jeffpub', version TEXT, os TEXT,
    os_version TEXT, lang TEXT, launches INTEGER NOT NULL DEFAULT 0, country TEXT,
    PRIMARY KEY (day, install, app));

CREATE TABLE counts (
    day TEXT NOT NULL, install TEXT NOT NULL, app TEXT NOT NULL DEFAULT 'jeffpub', feature TEXT NOT NULL,
    n INTEGER NOT NULL, PRIMARY KEY (day, install, app, feature));

CREATE TABLE crashes (
    id INTEGER PRIMARY KEY AUTOINCREMENT, received TEXT NOT NULL, happened TEXT NOT NULL,
    install TEXT NOT NULL, version TEXT NOT NULL, os TEXT NOT NULL, kind TEXT NOT NULL,
    code INTEGER NOT NULL, frames TEXT NOT NULL, app TEXT NOT NULL DEFAULT 'jeffpub');

CREATE TABLE downloads (
    day TEXT NOT NULL, source TEXT NOT NULL, item TEXT NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (day, source, item));

CREATE INDEX counts_day ON counts (day);
CREATE INDEX crashes_received ON crashes (received, install);

CREATE TABLE state (key TEXT PRIMARY KEY, value TEXT NOT NULL);
