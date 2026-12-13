// Pure functions, no database and no Worker: the field rules, Python-compatible number formatting, and guards on the source.
import test, { describe } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { ROOT, crash } from "./helpers.js";
import { COUNTRIES } from "../src/countries.js";
import { parseCrash, parsePing } from "../src/parse.js";
import { b64decode, b64encode, esc, fixed, pyJson } from "../src/util.js";

const json = JSON.stringify;

describe("crash report fields", () => {
  test("the edges of every limit are accepted", () => {
    const today = "2026-10-11";
    const edge = crash({ when: "2026-09-11", code: 2 ** 32 - 1, frames: [{ module: "A".repeat(64), offset: 2 ** 48 - 1 }, ...Array(63).fill({ module: "a.b-c_d+e", offset: 0 })] });
    assert.notEqual(parseCrash(json(edge), today), null);
    assert.notEqual(parseCrash(json(crash({ when: "2026-10-11", code: -(2 ** 31), frames: [] })), today), null);
    assert.equal(parseCrash(json(crash({ when: "2026-09-10" })), today), null);
    assert.equal(parseCrash(json(crash({ when: "2026-10-12" })), today), null);
  });

  test("frames come back as compact JSON built here, never the sender's text", () => {
    const sent = '{"install":"0f8fad5b-d9cb-469f-a165-70867728950e","version":"1","os":"linux","kind":"signal","code":11,"when":"2026-10-11","frames":[ { "offset" : 5 , "module":"a.so" } ]}';
    assert.equal(parseCrash(sent, "2026-10-11").frames, '[{"module":"a.so","offset":5}]');
  });

  test("the crash date is a real date, counted in days", () => {
    assert.equal(parseCrash(json(crash({ when: "2028-02-29" })), "2028-03-01").happened, "2028-02-29");
    assert.equal(parseCrash(json(crash({ when: "2027-02-29" })), "2027-03-01"), null);
  });
});

describe("ping fields", () => {
  const ok = (over) => parsePing(json({ install: "0f8fad5b-d9cb-469f-a165-70867728950e", version: "1.0", os: "linux", ...over }));

  test("what is left out has a default, and the os and version are required", () => {
    const p = ok({});
    assert.deepEqual([p.app, p.osVersion, p.lang, p.launches, p.counts], ["jeffpub", "", "", 0, {}]);
    assert.equal(ok({ os: undefined }), null);
    assert.equal(parsePing(json({ install: "0f8fad5b-d9cb-469f-a165-70867728950e", os: "linux" })), null);
    assert.equal(parsePing("[]"), null);
    assert.equal(parsePing("null"), null);
    assert.equal(parsePing(new Uint8Array([0x7b, 0xff, 0x7d])), null);
  });

  test("text fields follow the Python collector's patterns, including its end-of-line quirk", () => {
    for (const [field, good, bad] of [["version", ["1", "0.1.37", "1.0-beta+2", "a".repeat(20)], ["", "a".repeat(21), "1 0", "1_0", "é"]],
      ["os", ["linux", "a"], ["Linux", "", "linux1", "a".repeat(17)]], ["osVersion", ["", "10.0.22631", "Ubuntu 24.04 (x)", "a".repeat(40)], ["a".repeat(41), "a/b", "a\\b"]],
      ["lang", ["", "en-US", "en_US", "a".repeat(20)], ["en US", "a".repeat(21), "en1"]]]) {
      for (const v of good) assert.notEqual(ok({ [field]: v }), null, `${field}=${v}`);
      for (const v of bad) assert.equal(ok({ [field]: v }), null, `${field}=${v}`);
    }
    // Python's `$` also matches before one final newline, so the old collector took these. So does this one.
    for (const field of ["version", "os", "osVersion", "lang"]) assert.notEqual(ok({ [field]: "linux\n".replace("linux", field === "version" ? "1.0" : field === "os" ? "linux" : "") }), null, field);
    assert.equal(ok({ os: "linux\n\n" }), null);
    assert.equal(ok({ os: "linux\r\n" }), null);
    assert.notEqual(parsePing(json({ install: "0f8fad5b-d9cb-469f-a165-70867728950e\n", version: "1", os: "linux" })), null);
    assert.equal(parseCrash(json(crash({ install: "0f8fad5b-d9cb-469f-a165-70867728950e\n" }))), null);   // a crash report is strict
  });

  test("feature names", () => {
    for (const k of ["a", "0", "file.open.pub", "a-b_c.d", "a".repeat(48)]) assert.notEqual(ok({ counts: { [k]: 1 } }), null, k);
    for (const k of ["", "A", ".a", "-a", "_a", "a b", "a/b", "a".repeat(49), "é"]) assert.equal(ok({ counts: { [k]: 1 } }), null, JSON.stringify(k));
  });

  test("numbers must be whole numbers in range", () => {
    for (const v of [0, 1, 1000]) assert.notEqual(ok({ launches: v }), null);
    for (const v of [-1, 1001, 1.5, "1", true, false, null, 1e400, NaN]) assert.equal(ok({ launches: v }), null, String(v));
    assert.equal(Object.is(ok({ launches: -0 }).launches, 0), true);
  });
});

describe("Python-compatible formatting", () => {
  test("fixed() rounds exact ties to even like Python, and everything else like toFixed", () => {
    const python = [[12.5, 0, "12"], [13.5, 0, "14"], [0.5, 0, "0"], [1.5, 0, "2"], [2.5, 0, "2"], [-2.5, 0, "-2"], [0.25, 1, "0.2"], [0.75, 1, "0.8"],
      [2.675, 2, "2.67"], [1.005, 2, "1.00"], [33.3333, 0, "33"], [66.6667, 0, "67"], [100, 0, "100"], [0, 0, "0"], [-0.3, 0, "-0"], [5, 1, "5.0"], [37.5, 0, "38"],
      [62.5, 0, "62"], [87.5, 0, "88"], [12.125, 2, "12.12"], [12.375, 2, "12.38"], [99.95, 1, "100.0"], [0.05, 1, "0.1"], [1e-7, 1, "0.0"]];
    for (const [x, d, want] of python) assert.equal(fixed(x, d), want, `${x} with ${d} decimals`);
  });

  test("pyJson writes what json.dumps writes", () => {
    assert.equal(pyJson(new Map([[276, [3, "Germany"]], [4, [1, "Åland Islands"]]])), '{"276": [3, "Germany"], "4": [1, "\\u00c5land Islands"]}');
    assert.equal(pyJson(new Map()), "{}");
    assert.equal(pyJson(["a\"b", "c\\d", "é", "\n", "\u007f", "😀", "<"]), '["a\\"b", "c\\\\d", "\\u00e9", "\\n", "\\u007f", "\\ud83d\\ude00", "<"]');
  });

  test("esc() is html.escape", () => {
    assert.equal(esc(`<a href="x">'&'</a>`), "&lt;a href=&quot;x&quot;&gt;&#x27;&amp;&#x27;&lt;/a&gt;");
    assert.equal(esc(5), "5");
  });

  test("base64 skips stray characters and missing padding, like Python's decoder", () => {
    const text = Buffer.from("hello, world!").toString("base64");
    assert.equal(Buffer.from(b64decode(text.replace(/=+$/, ""))).toString(), "hello, world!");
    assert.equal(Buffer.from(b64decode(text.slice(0, 4) + "\n" + text.slice(4))).toString(), "hello, world!");
    assert.equal(Buffer.from(b64decode("-_-_", true)).toString("hex"), Buffer.from("+/+/", "base64").toString("hex"));
    assert.throws(() => b64decode("A"));
    assert.equal(b64encode(new Uint8Array([1, 2, 3])), "AQID");
  });
});

describe("the country table", () => {
  test("holds the Python collector's 249 countries with their map numbers", () => {
    assert.equal(COUNTRIES.size, 249);
    assert.deepEqual(COUNTRIES.get("DE"), [276, "Germany"]);
    assert.deepEqual(COUNTRIES.get("CI"), [384, "Côte d'Ivoire"]);
    assert.deepEqual(COUNTRIES.get("AF"), [4, "Afghanistan"]);
    assert.equal(COUNTRIES.has("XX"), false);
    assert.equal(COUNTRIES.has("constructor"), false);
  });
});

describe("the source", () => {
  // The code with its comments taken out (a comment may say what the code must not do).
  const strip = (text) => text.replace(/^\s*\/\/.*$/gm, "").replace(/\s\/\/ .*$/gm, "");
  const sources = readdirSync(join(ROOT, "src")).filter((f) => f.endsWith(".js") && f !== "static.js").map((f) => [f, strip(readFileSync(join(ROOT, "src", f), "utf8"))]);

  test("never reads an address header or the connecting address", () => {
    for (const [file, text] of sources) {
      for (const forbidden of [/cf-connecting-ip/i, /x-real-ip/i, /x-forwarded-for/i, /true-client-ip/i, /x-client-ip/i, /forwarded/i, /\bremoteAddr/i, /connecting-ipv6/i, /\.cf\.(?!country\b)/]) {
        assert.ok(!forbidden.test(text), `${file} mentions ${forbidden}`);
      }
    }
  });

  test("the only place a request's cf data is read is the country", () => {
    const uses = sources.flatMap(([file, text]) => [...text.matchAll(/\.cf\b[^;\n]*/g)].map((m) => `${file}: ${m[0]}`));
    assert.deepEqual(uses, ["index.js: .cf && request.cf.country"]);
  });

  test("logs only error types: no console call prints a request, header, or address", () => {
    const calls = sources.flatMap(([file, text]) => [...text.matchAll(/console\.\w+\([^\n]*/g)].map((m) => `${file}: ${m[0]}`));
    for (const call of calls) assert.ok(!/request|header|install|body|\.url|ip\b/i.test(call.replace("request failed", "")), call);
  });

  test("no secret value is written into the project", () => {
    const files = ["wrangler.jsonc", "package.json", ...readdirSync(join(ROOT, "migrations")).map((f) => `migrations/${f}`)];
    for (const f of files) assert.ok(!/(STATS_PASSWORD|CF_ANALYTICS_TOKEN|SNAP_METRICS_CREDENTIALS)"?\s*[:=]\s*"[^"]/.test(readFileSync(join(ROOT, f), "utf8")), f);
  });
});
