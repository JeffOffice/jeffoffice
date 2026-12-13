// HTTP basic auth for the stats pages: any user name, the password in the STATS_PASSWORD secret.
import { b64decode, utf8Decode } from "./util.js";

const encoder = new TextEncoder();

/** Equal texts, compared without stopping at the first difference. Both are hashed first, so the comparison
 *  always looks at two 32-byte values whatever their lengths. */
export async function sameSecret(a, b) {
  const [x, y] = await Promise.all([a, b].map(async (t) => crypto.subtle.digest("SHA-256", encoder.encode(t))));
  return crypto.subtle.timingSafeEqual(x, y);
}

/** True when the request carries the right password. With no password set, nothing gets in. */
export async function authorized(request, env) {
  const password = env.STATS_PASSWORD;
  if (!password) return false;
  const header = request.headers.get("Authorization") || "";
  if (!header.startsWith("Basic ")) return false;
  let userPass;
  try {
    userPass = utf8Decode(b64decode(header.slice(6)));
  } catch {
    return false;
  }
  const colon = userPass.indexOf(":");
  return sameSecret(colon < 0 ? "" : userPass.slice(colon + 1), password);
}
