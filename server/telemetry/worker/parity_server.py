"""The Python collector (../main.py) for the parity check: the same handler and the same database code, started on a free
loopback port with nothing that could reach the network.

Run by parity.mjs, never by hand. main.py itself, started as `python main.py`, would do three things this must not:
  - geo_daily() fetches DB-IP's country list at once, with no delay;
  - download_daily() asks GitHub, Cloudflare, and the Snap Store after DOWNLOAD_START_DELAY (60 seconds);
  - purge_daily() deletes rows older than 24 months (done here once, as it does at start).
Here neither of the first two threads is started, no token is in the environment, and any connection or name lookup that is
not to this machine raises (and is counted in the log line "BLOCKED"). The only files it touches are in DATA_DIR.
"""
import os
import socket
import sys

sys.dont_write_bytecode = True   # no __pycache__ in the repository
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

for name in ("CF_ANALYTICS_TOKEN", "CF_ZONE_ID", "SNAP_METRICS_CREDENTIALS", "SNAP_ID"):
    os.environ.pop(name, None)

LOCAL = ("127.0.0.1", "::1", "localhost")
blocked = 0


def _refuse(what):
    global blocked
    blocked += 1
    print(f"BLOCKED {what} {blocked}", flush=True)
    raise OSError("parity run: no network")


_connect = socket.socket.connect
_getaddrinfo = socket.getaddrinfo


def guarded_connect(self, address):
    host = address[0] if isinstance(address, tuple) else address
    if self.family != socket.AF_UNIX and host not in LOCAL:
        _refuse("connect")
    return _connect(self, address)


def guarded_getaddrinfo(host, *args, **kwargs):
    if host not in LOCAL and host is not None:
        _refuse("lookup")
    return _getaddrinfo(host, *args, **kwargs)


socket.socket.connect = guarded_connect
socket.getaddrinfo = guarded_getaddrinfo

import main  # noqa: E402  (reads DATA_DIR and STATS_PASSWORD from the environment)

# A bug in main.py that this run steps around: gather_downloads() passes github_rollup() a set of days, and the function builds
# the GitHub "per day" series by walking it, so those three sparklines come out in a different order each time the program
# starts (string hashes are randomized). The Worker draws them oldest day first, which is what the page means. Handing the
# function a sorted list gives the same order here, so the pages can be compared.
_rollup = main.github_rollup
main.github_rollup = lambda rows, dates: _rollup(rows, sorted(dates))

main.init()
print(f"download delay {main.DOWNLOAD_START_DELAY} geo files {len(main.geo_files())} token {bool(os.environ.get('CF_ANALYTICS_TOKEN'))}", flush=True)
print(f"purged {main.purge()}", flush=True)
server = main.ThreadingHTTPServer(("127.0.0.1", 0), main.Handler)
server.daemon_threads = True
print(f"listening {server.server_address[1]}", flush=True)
server.serve_forever()
