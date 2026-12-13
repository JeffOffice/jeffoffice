// The plain network call for the download fetchers, and the two errors it throws. It sits in its own file
// so snap.js and downloads.js can both use it.
export const HTTP_UA = "JeffOffice-telemetry/1.0 (+https://telemetry.jeffoffice.com)";

/** An answer that wasn't a success: its status, and what the 401 check reads. Never shows a URL or header. */
export class HttpError extends Error {
  constructor(status, wwwAuthenticate = "", body = "") {
    super(`HTTP ${status}`);
    this.name = "HTTPError";
    this.status = status;
    this.wwwAuthenticate = wwwAuthenticate;
    this.body = body;
  }
}

/** The network itself failed (no answer). Named like Python's URLError so old and new logs read the same. */
export class NetworkError extends Error {
  constructor() {
    super("network");
    this.name = "URLError";
  }
}

/** GET (no body) or POST (a JSON body) and parse the JSON answer; throws on any failure. */
export async function httpJson(url, headers = {}, body = null) {
  let response;
  try {
    response = await fetch(url, {
      method: body === null ? "GET" : "POST",
      headers: { "User-Agent": HTTP_UA, ...headers },
      body: body === null ? undefined : JSON.stringify(body),
      signal: AbortSignal.timeout(30000),
    });
  } catch {
    throw new NetworkError();
  }
  if (!response.ok) {
    const text = (await response.text().catch(() => "")).slice(0, 65536);
    throw new HttpError(response.status, response.headers.get("www-authenticate") || "", text);
  }
  return response.json();
}
