// Room codes for Christmas Park (decision 0120). The games' packets don't come through here, only through Cloudflare's TURN relay.
//   POST /host                         -> code, secret, TURN user name, TURN password (a line each)
//   POST /open  code secret relay      the host's relay address, "ip:port"
//   POST /join  code ip                -> the host's relay address; tells the host who is coming
//   POST /who   code secret            -> addresses of the people who are coming (a line each)
// Park server rooms (decision 0147): the games run on our own server (../server), which only lets in people with a ticket from here.
//   POST /server/status                -> "on" and the rooms open there, or "off"
//   POST /server/host                  -> code, ticket, the server's address "ip:port" (a line each); "off" (503) when it's off
//   POST /server/join  code            -> ticket, the server's address; "off" (503), "no such room" (404)
//   POST /server/alive rooms people    the server says it's on, every minute (its run.sh). On for 150 s after the last one
//   POST /server/off                   the GitHub button turned it off: say "off" at once, not 150 s later
// A ticket is "CODE.EXP.ROLE.RID.SIG": ROLE h (opened it) or j, RID the room's own number, SIG the first 16 bytes of
// HMAC-SHA256(FAMILY_KEY, "park-server-1:CODE.EXP.ROLE.RID") in hex. The server checks it with the same key (server/ticket.c).
// The server's address comes from the secret PARK_SERVER ("name-or-ip:port"), never from this public code; a name is looked up here.
// Everything needs the family key (header X-Park-Key), which is only on our SD cards: this code is public.
// Known and accepted (decision 0147): /server/alive and /server/off need only that key too, so someone with a copied card
// could make the Park server tab say ON while it's off (joining then just fails) or OFF while it's on (until the server's
// next minute message). They can't get into rooms without the key either way. A server-only key would fix it, at the cost
// of one more secret to set up.
import { DurableObject } from "cloudflare:workers";
const HOURS = 4, ROOMS_A_DAY = 100;
const text = (t, status = 200) => new Response(t + "\n", { status });
const ipv4 = (t) => /^(\d{1,3})(\.\d{1,3}){3}$/.test(t ?? "") && t.split(".").every((n) => n < 256);

async function same(a, b) {
  const h = (t) => crypto.subtle.digest("SHA-256", new TextEncoder().encode(t));
  const [x, y] = await Promise.all([h(a ?? ""), h(b)]);
  return crypto.subtle.timingSafeEqual(x, y);
}

const ALIVE_SECONDS = 150;
const hex = (bytes) => [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, "0")).join("");
async function ticket(key, code, role, rid, now = Date.now()) {
  const body = `${code}.${Math.floor(now / 1000) + HOURS * 3600}.${role}.${rid}`;
  const k = await crypto.subtle.importKey("raw", new TextEncoder().encode(key), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  return `${body}.${hex(await crypto.subtle.sign("HMAC", k, new TextEncoder().encode("park-server-1:" + body))).slice(0, 32)}`;
}
const KEEP_ADDRESS_SECONDS = 600;
// "1.2.3.4:55446"; a name (the Fly.io app's) is looked up, so a new IP address needs no new secret. If the lookup fails,
// the last good answer (kept in "status", the park-server object) is used for 10 minutes, so a DNS hiccup doesn't say "off"
async function serverAddress(env, status) {
  const [host, port] = (env.PARK_SERVER ?? "").trim().split(":");
  if (!host || !(port > 0 && port < 65536)) return null;
  if (ipv4(host)) return `${host}:${port}`;
  let ip = null;
  try {
    const r = await fetch(`https://cloudflare-dns.com/dns-query?name=${encodeURIComponent(host)}&type=A`, { headers: { accept: "application/dns-json" } });
    ip = r.ok ? ((await r.json()).Answer ?? []).find((a) => a.type === 1 && ipv4(a.data))?.data ?? null : null;
  } catch { ip = null; }
  if (ip) { await status.remember(`${host}:${port}`, `${ip}:${port}`, Date.now()); return `${ip}:${port}`; }
  const kept = await status.remembered();
  return kept && kept.name === `${host}:${port}` && Date.now() - kept.at < KEEP_ADDRESS_SECONDS * 1000 ? kept.address : null;
}

export class Room extends DurableObject {
  async create(secret, more = {}) {
    if (await this.ctx.storage.get("secret")) return false; // taken
    await this.ctx.storage.put({ secret, people: [], ...more });
    await this.ctx.storage.setAlarm(Date.now() + HOURS * 3600e3);
    return true;
  }
  async alarm() { await this.ctx.storage.deleteAll(); }
  async open(secret, relay) {
    if (!secret || secret !== (await this.ctx.storage.get("secret"))) return false;
    await this.ctx.storage.put("relay", relay);
    return true;
  }
  async join(ip) {
    const relay = await this.ctx.storage.get("relay");
    if (!relay) return null;
    const people = (await this.ctx.storage.get("people")).filter((p) => p !== ip);
    await this.ctx.storage.put("people", [...people, ip].slice(-20));
    return relay;
  }
  async who(secret) { return secret && secret === (await this.ctx.storage.get("secret")) ? await this.ctx.storage.get("people") : null; }
  async serverRoom() { return (await this.ctx.storage.get("server")) ?? null; } // the room's number (RID) if it is a Park server room
  async alive(until, rooms) { await this.ctx.storage.put({ until, rooms }); } // only in the object named "park-server"
  async remember(name, address, at) { await this.ctx.storage.put("address", { name, address, at }); } // also only "park-server"
  async remembered() { return (await this.ctx.storage.get("address")) ?? null; }
  async serverState() { return { until: (await this.ctx.storage.get("until")) ?? 0, rooms: (await this.ctx.storage.get("rooms")) ?? 0 }; }
  async count() { // the object named "today-..." keeps the costs down if the key ever leaks
    const n = ((await this.ctx.storage.get("n")) ?? 0) + 1;
    await this.ctx.storage.put("n", n);
    await this.ctx.storage.setAlarm(Date.now() + 48 * 3600e3);
    return n;
  }
}

export default {
  async fetch(request, env) {
    if (request.method !== "POST" || !env.FAMILY_KEY || !(await same(request.headers.get("X-Park-Key"), env.FAMILY_KEY))) return text("no", 403);
    const path = new URL(request.url).pathname;
    const body = new URLSearchParams((await request.text()).slice(0, 500));
    const room = (code) => env.ROOMS.get(env.ROOMS.idFromName(code));
    if (path.startsWith("/server/")) return server(path, body, env, room);
    if (path === "/host") {
      if ((await room("today-" + new Date().toISOString().slice(0, 10)).count()) > ROOMS_A_DAY) return text("too many rooms today", 429);
      const r = await fetch(`https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`, {
        method: "POST", headers: { Authorization: `Bearer ${env.TURN_KEY_TOKEN}`, "Content-Type": "application/json" }, body: JSON.stringify({ ttl: HOURS * 3600 }),
      });
      if (!r.ok) return text("no relay", 502);
      const ice = [(await r.json()).iceServers].flat().find((s) => s.username);
      if (!ice) return text("no relay", 502);
      const secret = crypto.randomUUID();
      for (let i = 0; i < 10; i++) {
        const code = String(crypto.getRandomValues(new Uint32Array(1))[0] % 10000).padStart(4, "0");
        if (await room(code).create(secret)) return text([code, secret, ice.username, ice.credential].join("\n"));
      }
      return text("no room", 503);
    }
    const code = body.get("code") ?? "";
    if (!/^[0-9]{4}$/.test(code)) return text("no such room", 404);
    if (path === "/open") {
      const [ip, port] = (body.get("relay") ?? "").split(":");
      return ipv4(ip) && port > 0 && port < 65536 && (await room(code).open(body.get("secret"), `${ip}:${port}`)) ? text("ok") : text("no", 400);
    }
    if (path === "/join") {
      const ip = ipv4(body.get("ip")) ? body.get("ip") : request.headers.get("CF-Connecting-IP");
      const relay = ipv4(ip) ? await room(code).join(ip) : null;
      return relay ? text(relay) : text("no such room", 404);
    }
    if (path === "/who") {
      const people = await room(code).who(body.get("secret"));
      return people ? text(people.join("\n")) : text("no", 404);
    }
    return text("no", 404);
  },
};

async function server(path, body, env, room) {
  const status = room("park-server"); // not a 4-digit code, so never a room
  if (path === "/server/alive") {
    await status.alive(Date.now() + ALIVE_SECONDS * 1000, Math.max(0, Math.min(99, parseInt(body.get("rooms")) || 0)));
    return text("ok");
  }
  if (path === "/server/off") { await status.alive(0, 0); return text("ok"); }
  const state = await status.serverState(), on = state.until > Date.now() && env.PARK_SERVER;
  if (path === "/server/status") return text(on ? `on\n${state.rooms}` : "off");
  if (!on) return text("off", 503);
  const address = await serverAddress(env, status);
  if (!address) return text("off", 503);
  if (path === "/server/host") {
    if ((await room("today-" + new Date().toISOString().slice(0, 10)).count()) > ROOMS_A_DAY) return text("too many rooms today", 429);
    const secret = crypto.randomUUID(), rid = hex(crypto.getRandomValues(new Uint8Array(4)));
    for (let i = 0; i < 10; i++) {
      const code = String(crypto.getRandomValues(new Uint32Array(1))[0] % 10000).padStart(4, "0");
      if (await room(code).create(secret, { server: rid })) return text([code, await ticket(env.FAMILY_KEY, code, "h", rid), address].join("\n"));
    }
    return text("no room", 503);
  }
  if (path === "/server/join") {
    const code = body.get("code") ?? "";
    const rid = /^[0-9]{4}$/.test(code) ? await room(code).serverRoom() : null;
    return rid ? text([await ticket(env.FAMILY_KEY, code, "j", rid), address].join("\n")) : text("no such room", 404);
  }
  return text("no", 404);
}
