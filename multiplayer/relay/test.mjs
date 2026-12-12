// Tests the room code service offline, with node (no Cloudflare account, nothing online): node test.mjs
// node test.mjs --print-ticket KEY: prints an opener ticket for a new Park server room, for ../server/test.sh
// node test.mjs --print-tickets KEY: the same, then a joiner's ticket for that room (../server/test.sh's end-to-end test)
// node test.mjs --serve KEY PORT SERVER: the service on http://127.0.0.1:PORT for far.sh, with the Park server at SERVER ("127.0.0.1:55998"),
//   on, until it's stopped. Only for ../server/test.sh: on this computer, with a test key
import { registerHooks } from "node:module";
import assert from "node:assert/strict";
registerHooks({ // worker.js imports this from Cloudflare; here it's a stand-in
  resolve: (spec, ctx, next) => spec === "cloudflare:workers" ? { url: "data:text/javascript,export class DurableObject { constructor(ctx, env) { this.ctx = ctx; this.env = env; } }", shortCircuit: true } : next(spec, ctx),
});
crypto.subtle.timingSafeEqual ??= (a, b) => (a = new Uint8Array(a), b = new Uint8Array(b), a.length === b.length && a.every((v, i) => v === b[i])); // Cloudflare has it, node not
const { default: worker, Room } = await import("./worker.js");

const objects = new Map();
function storage() {
  const m = new Map();
  return { get: async (k) => m.get(k), put: async (k, v) => { if (typeof k === "object") for (const [a, b] of Object.entries(k)) m.set(a, b); else m.set(k, v); }, deleteAll: async () => m.clear(), setAlarm: async () => {} };
}
const printing = process.argv[2] === "--print-ticket" || process.argv[2] === "--print-tickets" || process.argv[2] === "--serve";
const KEY = printing ? process.argv[3] : "test-family-key-0123456789";
const env = {
  FAMILY_KEY: KEY, TURN_KEY_ID: "id", TURN_KEY_TOKEN: "token", PARK_SERVER: "203.0.113.7:55446", // an address for documentation (RFC 5737), never a real one
  ROOMS: { idFromName: (n) => n, get: (id) => { if (!objects.has(id)) objects.set(id, new Room({ storage: storage() }, {})); return objects.get(id); } },
};
const realFetch = globalThis.fetch;
globalThis.fetch = async (url) => { // the TURN service and the name lookup, pretend
  if (String(url).startsWith("https://rtc.live.cloudflare.com/")) return new Response(JSON.stringify({ iceServers: [{ urls: ["turn:x"], username: "u", credential: "p" }] }));
  if (String(url).startsWith("https://cloudflare-dns.com/")) return new Response(JSON.stringify({ Answer: [{ type: 5, data: "x." }, { type: 1, data: "198.51.100.9" }] }));
  return realFetch(url);
};
const ask = async (path, form = {}, key = KEY, ip = "192.0.2.50") => {
  const r = await worker.fetch(new Request("https://park.example" + path, { method: "POST", headers: { "X-Park-Key": key, "CF-Connecting-IP": ip }, body: new URLSearchParams(form).toString() }), env);
  return { status: r.status, lines: (await r.text()).trim().split("\n") };
};

if (process.argv[2] === "--serve") {
  const { createServer } = await import("node:http");
  env.PARK_SERVER = process.argv[5];
  await ask("/server/alive", { rooms: 0 });
  setInterval(() => ask("/server/alive", { rooms: 0 }), 60e3); // like the server's run.sh
  createServer((req, res) => {
    let body = "";
    req.on("data", (d) => body += d);
    req.on("end", async () => {
      const r = await worker.fetch(new Request("https://park.example" + req.url, { method: "POST", headers: { "X-Park-Key": req.headers["x-park-key"] ?? "", "CF-Connecting-IP": "127.0.0.1", "content-type": "application/x-www-form-urlencoded" }, body }), env);
      res.writeHead(r.status); res.end(await r.text());
    });
  }).listen(+process.argv[4], "127.0.0.1");
  await new Promise(() => {}); // serves until it's stopped; the tests below never run
} else if (printing) {
  await ask("/server/alive", { rooms: 0 });
  const [scode, opener] = (await ask("/server/host")).lines;
  console.log(opener);
  if (process.argv[2] === "--print-tickets") console.log((await ask("/server/join", { code: scode })).lines[0]);
  process.exit(0);
}

let n = 0;
const test = async (name, f) => { await f(); n++; console.log("ok   " + name); };

// Far away / Direct: exactly as before
await test("wrong key: 403", async () => assert.equal((await ask("/host", {}, "nope")).status, 403));
let code, secret;
await test("/host gives code, secret, TURN user and password", async () => {
  const r = await ask("/host"); assert.equal(r.status, 200); assert.equal(r.lines.length, 4); [code, secret] = r.lines;
  assert.match(code, /^\d{4}$/); assert.deepEqual(r.lines.slice(2), ["u", "p"]);
});
await test("/join before /open: no such room", async () => assert.equal((await ask("/join", { code, ip: "192.0.2.1" })).status, 404));
await test("/open with the wrong secret: no", async () => assert.equal((await ask("/open", { code, secret: "x", relay: "192.0.2.9:4000" })).status, 400));
await test("/open, /join, /who", async () => {
  assert.equal((await ask("/open", { code, secret, relay: "192.0.2.9:4000" })).lines[0], "ok");
  assert.equal((await ask("/join", { code, ip: "192.0.2.1" })).lines[0], "192.0.2.9:4000");
  assert.equal((await ask("/join", { code })).lines[0], "192.0.2.9:4000"); // without ip: the address it came from
  assert.deepEqual((await ask("/who", { code, secret })).lines, ["192.0.2.1", "192.0.2.50"]);
});

// Park server
await test("off until the server says it's on", async () => {
  assert.deepEqual((await ask("/server/status")).lines, ["off"]);
  assert.deepEqual(await ask("/server/host"), { status: 503, lines: ["off"] });
});
let scode, tick;
await test("on: /server/host gives code, opener ticket, address", async () => {
  assert.equal((await ask("/server/alive", { rooms: 2 })).lines[0], "ok");
  assert.deepEqual((await ask("/server/status")).lines, ["on", "2"]);
  const r = await ask("/server/host"); assert.equal(r.status, 200); [scode, tick] = r.lines;
  assert.match(tick, new RegExp(`^${scode}\\.\\d+\\.h\\.[0-9a-f]{8}\\.[0-9a-f]{32}$`)); assert.equal(r.lines[2], "203.0.113.7:55446");
});
await test("the ticket is HMAC-SHA256 with the family key", async () => {
  const [c, exp, role, rid, sig] = tick.split(".");
  const { createHmac } = await import("node:crypto");
  assert.equal(sig, createHmac("sha256", KEY).update(`park-server-1:${c}.${exp}.${role}.${rid}`).digest("hex").slice(0, 32));
  assert.ok(exp - Date.now() / 1000 > 3.9 * 3600);
});
await test("/server/join: a joiner ticket for the same room", async () => {
  const r = await ask("/server/join", { code: scode }); assert.equal(r.status, 200);
  const [c, , role, rid] = r.lines[0].split("."); assert.deepEqual([c, role, rid], [scode, "j", tick.split(".")[3]]); assert.equal(r.lines[1], "203.0.113.7:55446");
});
await test("/server/join: a Far away room's code is no server room", async () => assert.equal((await ask("/server/join", { code })).status, 404));
await test("/join: a server room's code is no Far away room", async () => assert.equal((await ask("/join", { code: scode, ip: "192.0.2.1" })).status, 404));
await test("a name for the server is looked up", async () => {
  env.PARK_SERVER = "park-example.fly.dev:55446";
  assert.equal((await ask("/server/host")).lines[2], "198.51.100.9:55446");
  env.PARK_SERVER = "203.0.113.7:55446";
});
await test("a failed lookup uses the last good address for 10 minutes, then says off", async () => {
  env.PARK_SERVER = "park-example.fly.dev:55446";
  assert.equal((await ask("/server/host")).lines[2], "198.51.100.9:55446"); // looked up and kept
  const fetchBefore = globalThis.fetch, nowBefore = Date.now;
  globalThis.fetch = async (url) => { if (String(url).startsWith("https://cloudflare-dns.com/")) throw new Error("DNS down"); return fetchBefore(url); };
  try {
    assert.equal((await ask("/server/host")).lines[2], "198.51.100.9:55446");
    env.PARK_SERVER = "other-app.fly.dev:55446"; // another name: the kept address isn't its
    assert.deepEqual(await ask("/server/host"), { status: 503, lines: ["off"] });
    env.PARK_SERVER = "park-example.fly.dev:55446";
    Date.now = () => nowBefore() + 11 * 60e3;
    await ask("/server/alive"); // still on, 11 minutes later
    assert.deepEqual(await ask("/server/host"), { status: 503, lines: ["off"] });
  } finally { globalThis.fetch = fetchBefore; Date.now = nowBefore; env.PARK_SERVER = "203.0.113.7:55446"; }
});
await test("/server/off: off at once", async () => {
  await ask("/server/off"); assert.deepEqual((await ask("/server/status")).lines, ["off"]);
  assert.equal((await ask("/server/join", { code: scode })).status, 503);
});
await test("without the PARK_SERVER secret it stays off", async () => {
  await ask("/server/alive"); delete env.PARK_SERVER; assert.deepEqual((await ask("/server/status")).lines, ["off"]);
});
console.log(`all ${n} good`);
