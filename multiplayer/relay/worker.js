// Room codes for Christmas Park (decision 0120). The games' packets don't come through here, only through Cloudflare's TURN relay.
//   POST /host                         -> code, secret, TURN user name, TURN password (a line each)
//   POST /open  code secret relay      the host's relay address, "ip:port"
//   POST /join  code ip                -> the host's relay address; tells the host who is coming
//   POST /who   code secret            -> addresses of the people who are coming (a line each)
// Everything needs the family key (header X-Park-Key), which is only on our SD cards: this code is public.
import { DurableObject } from "cloudflare:workers";
const LETTERS = "BCDFGHJKLMNPRSTVWXZ"; // no vowels: no accidental words
const HOURS = 4, ROOMS_A_DAY = 100;
const text = (t, status = 200) => new Response(t + "\n", { status });
const ipv4 = (t) => /^(\d{1,3})(\.\d{1,3}){3}$/.test(t ?? "") && t.split(".").every((n) => n < 256);

async function same(a, b) {
  const h = (t) => crypto.subtle.digest("SHA-256", new TextEncoder().encode(t));
  const [x, y] = await Promise.all([h(a ?? ""), h(b)]);
  return crypto.subtle.timingSafeEqual(x, y);
}

export class Room extends DurableObject {
  async create(secret) {
    if (await this.ctx.storage.get("secret")) return false; // taken
    await this.ctx.storage.put({ secret, people: [] });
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
        const code = [...crypto.getRandomValues(new Uint8Array(4))].map((n) => LETTERS[n % LETTERS.length]).join("");
        if (await room(code).create(secret)) return text([code, secret, ice.username, ice.credential].join("\n"));
      }
      return text("no room", 503);
    }
    const code = (body.get("code") ?? "").toUpperCase();
    if (code.length !== 4 || [...code].some((c) => !LETTERS.includes(c))) return text("no such room", 404);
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
