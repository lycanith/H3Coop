// H3Coop's meeting point: two games that know the same short code swap how to reach each other
// Everything is a POST with a small JSON body
import { DurableObject } from "cloudflare:workers";

const MAX_BODY = 16384, MAX_ICE = 4096, MAX_PLAYERS = 4, MAX_FRIENDS = 32;
const LETTERS = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // (32, none that looks like another one: no I, L, O, U)

const num = (env, name, or) => { const n = Number(env[name]); return Number.isFinite(n) && n > 0 ? n : or; };
// for what costs money: only a missing number is the usual one; 0 is off, and so is what can't be read
const cost = (env, name, or) => { const v = env[name]; if (v === undefined) return or; const n = Number(v); return String(v).trim() && Number.isFinite(n) && n > 0 ? n : 0; };
const random = (n) => crypto.getRandomValues(new Uint8Array(n));
const hex = (b) => [...new Uint8Array(b)].map((x) => x.toString(16).padStart(2, "0")).join("");
const newCode = () => [...random(6)].map((x) => LETTERS[x & 31]).join("");

/** What was typed, as the code it means, or null. */
export function readCode(s) {
  if (typeof s !== "string" || s.length > 16) return null;
  s = s.toUpperCase().replace(/[\s-]/g, "").replace(/[IL]/g, "1").replace(/O/g, "0");
  return s.length === 6 && [...s].every((c) => LETTERS.includes(c)) ? s : null;
}

/** Only what libjuice writes: a room is no place to leave anything else, and the other game reads it. */
export function goodIce(s) {
  if (typeof s !== "string" || !s || s.length > MAX_ICE) return false;
  const lines = s.split(/\r?\n/).filter((x) => x);
  if (lines.length > 40) return false;
  return lines.every((x) =>
    /^a=ice-ufrag:[A-Za-z0-9+/]{4,256}$/.test(x) || /^a=ice-pwd:[A-Za-z0-9+/]{22,256}$/.test(x) ||
    /^a=(end-of-candidates|ice-lite)$/.test(x) || /^a=ice-options:[a-z0-9 -]{1,40}$/.test(x) ||
    /^a=candidate:[A-Za-z0-9+/]{1,32} \d{1,3} (UDP|udp|TCP|tcp) \d{1,10} [0-9A-Fa-f:.]{2,45} \d{1,5} typ (host|srflx|prflx|relay)( [a-z]+ [0-9A-Fa-f:.a-z]{1,45}){0,4}$/.test(x)
  ) && lines.some((x) => x.startsWith("a=ice-ufrag:")) && lines.some((x) => x.startsWith("a=ice-pwd:"));
}

/** The same without any address but the detour's: what two strangers may know of each other. */
export function onlyDetour(ice) {
  return ice.split(/\r?\n/).filter((x) => x).map((x) => {
    if (!x.startsWith("a=candidate:")) return x;
    const m = /^(a=candidate:\S+ \d+ \S+ \d+ \S+ \d+ typ relay)( |$)/.exec(x); // (raddr and rport hold the real address)
    return m ? m[1] + " raddr 0.0.0.0 rport 0" : null;
  }).filter((x) => x).join("\r\n") + "\r\n";
}

// insults, turned by 13 letters so that nobody has to read them here
const turned = (s) => s.replace(/[a-z]/g, (c) => String.fromCharCode((c.charCodeAt(0) - 84) % 26 + 97));
const words = (s, a, b) => new RegExp(a + "(" + turned(s).split(" ").map((w) => [...w].map((c) => c + "+").join("")).join("|") + ")" + b);
const BAD = words("avttre avttn snttbg shpx phag ovgpu juber fyhg ergneq genaal nffubyr qvpxurnq cravf chffl encvfg uvgyre cbeauho svpxra uhera nefpuybpu jvpufre sbgmr", "", "");
const BAD_ALONE = words("snt xvxr fcvp puvax pbba cnxv anmv anmvf encr fuvg nff pbpx qvpx phz cvff cbea gvgf", "(^| )", "( |$)");
const LEET = { 0: "o", 1: "i", 3: "e", 4: "a", 5: "s", 7: "t", "!": "i" };

/** A name or a place as everybody may see it: plain letters, digits, few signs. "" if nothing decent is left. */
export function clean(s, most) {
  if (typeof s !== "string" || s.length > 200) return "";
  s = s.normalize("NFKD").replace(/[^A-Za-z0-9 _.'!?&()+-]/g, "").replace(/ +/g, " ").trim().slice(0, most).trim();
  if (!/[A-Za-z0-9]/.test(s)) return "";
  const l = s.toLowerCase().replace(/[013457!]/g, (c) => LEET[c]);
  return BAD.test(l.replace(/[^a-z]/g, "")) || BAD_ALONE.test(l.replace(/[^a-z]+/g, " ")) ? "" : s;
}

const ufrag = (ice) => /a=ice-ufrag:(\S+)/.exec(ice)?.[1];

/** The same or not, without telling how much of it was right. */
function same(a, b) {
  if (typeof a !== "string" || typeof b !== "string") return false;
  const x = new TextEncoder().encode(a), y = new TextEncoder().encode(b);
  return x.byteLength === y.byteLength && crypto.subtle.timingSafeEqual(x, y);
}

/** Whose tries are counted: the address, or for IPv6 the home it belongs to (its first 64 bits). */
export function caller(ip) {
  if (!ip) return "?";
  if (!ip.includes(":")) return ip;
  const [head, tail] = ip.toLowerCase().split("::");
  const a = head ? head.split(":") : [], b = tail ? tail.split(":") : [];
  const all = tail === undefined ? a : [...a, ...Array(Math.max(0, 8 - a.length - b.length)).fill("0"), ...b];
  return all.slice(0, 4).map((x) => x.replace(/^0+(?=.)/, "")).join(":");
}

// ==== one room ====
export class Room extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.room = undefined; // (what's stored, once read)
    this.ice = {}; // seat -> {join, host, at}: how to reach them. Only here in memory, never stored
    this.seen = 0; // when the host last asked
  }

  async load() {
    if (this.room === undefined) this.room = (await this.ctx.storage.get("room")) ?? null;
    if (this.room && Date.now() >= this.room.end) await this.drop();
    return this.room;
  }

  // a guess at a code nobody has makes an object, but never writes: nothing is left of it
  async save() {
    const r = this.room, now = Date.now();
    r.seen = this.seen;
    try {
      await this.ctx.storage.put("room", r);
      await this.ctx.storage.setAlarm(now < r.until ? r.until : Math.max(now + 1000, r.end));
    } catch (e) {
      this.room = undefined; // (not stored: read again what is)
      throw e;
    }
  }

  async drop() {
    const id = this.room?.list?.id;
    this.room = null;
    this.ice = {};
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
    if (id) try { await theList(this.env).off(id); } catch {} // (else it's gone from there in a few minutes)
  }

  // The code is too old: a room nobody came to goes
  async alarm() {
    try {
      const r = await this.load();
      if (!r) return;
      if (Date.now() >= r.until && !Object.keys(r.seats).length) await this.drop();
      else await this.save();
    } catch { // (the day's free amount is used up, say: Cloudflare gives up after six tries, we don't)
      await this.ctx.storage.setAlarm(Date.now() + 3600_000);
    }
  }

  /** What a seat's two sides told, for 10 minutes. */
  told(k) {
    const i = this.ice[k];
    if (i && Date.now() >= i.at + num(this.env, "TOLD_SECONDS", 600) * 1000) delete this.ice[k];
    return this.ice[k];
  }

  // ==== the list ====
  /** What the list says about this room, as it is now. Full: off it, until a place is free. "": all right */
  async tell() {
    const r = this.room, l = r?.list, now = Date.now();
    if (!l) return "";
    this.beat = now;
    await this.ctx.storage.put("beat", now);
    const here = 1 + Object.keys(r.seats).length;
    if (here >= l.most) {
      await theList(this.env).off(l.id);
      return "";
    }
    return theList(this.env).put({ id: l.id, room: this.ctx.id.toString(), name: l.name, place: l.place, version: r.version, proto: r.proto, in: here, most: l.most, storage: l.storage, home: l.home });
  }
  /** (somebody came or left: never a reason for that to fail) */
  async retell() {
    try { await this.tell(); } catch {}
  }

  /** The host: into the list, with what it says there, or off it. */
  async show(token, l, home) {
    const r = await this.load();
    if (this.who(token) !== 0) return { error: "gone" };
    const was = r.list?.id;
    if (!l) {
      if (was) {
        r.list = null;
        await this.save(); // (first: from here on nobody gets in by the list, whatever it still says)
        await theList(this.env).off(was);
      }
      return { on: false };
    }
    this.seen = Date.now();
    r.list = { id: was ?? hex(random(12)), name: l.name, place: l.place, storage: l.storage, most: Math.min(l.players ?? r.max, r.max), home };
    await this.save();
    const no = await this.tell();
    if (no) {
      r.list = null;
      await this.save();
      return { error: "wait", seconds: 300 }; // (the list is full, or their home has enough lobbies in it)
    }
    return { on: true };
  }

  /** false: somebody has this code already */
  async open(token, proto, version, players) {
    if (await this.load()) return false;
    const now = Date.now();
    this.room = {
      token, proto, version, max: players, seats: {}, tries: 0,
      until: now + num(this.env, "CODE_SECONDS", 600) * 1000,
      end: now + num(this.env, "ROOM_SECONDS", 21600) * 1000,
    };
    this.seen = now;
    await this.save();
    return true;
  }

  /** how: {home}, and lobby: from the list, by this id; again: with the room's own name, only for a seat they still have */
  async join(me, proto, friend, how = {}) {
    const r = await this.load(), listed = how.lobby !== undefined;
    if (!r) return { error: listed || how.again ? "gone" : "code" };
    if (listed) {
      this.beat ??= (await this.ctx.storage.get("beat")) ?? 0;
      if (!r.list || !same(r.list.id, how.lobby) || Date.now() - Math.max(this.seen, r.seen, this.beat) > num(this.env, "LIST_SECONDS", 300) * 1000) return { error: "gone" };
    }
    // the same game again, after a crash: its own seat, also when the code is too old by now, with a new secret
    let seat = Object.keys(r.seats).find((n) => same(r.seats[n].me, me));
    if (how.again && !seat) return { error: "gone" };
    if (r.away?.some((a) => same(a.me, me) || (how.home && a.home === how.home))) return { error: "away" };
    if (!seat && Date.now() >= r.until && !listed) return { error: "code" };
    if (r.proto !== proto) return { error: "version", theirs: r.version };
    if (!seat && listed && 1 + Object.keys(r.seats).length >= r.list.most) return { error: "full" };
    for (let n = 1; n < r.max && !seat; n++) if (!r.seats[n]) seat = String(n);
    if (!seat) return { error: "full" };
    const old = r.seats[seat];
    r.seats[seat] = { me, token: hex(random(16)), secret: hex(random(32)), turn: old?.turn ?? null, turnTry: old?.turnTry ?? 0, n: 0 };
    if (how.home) r.seats[seat].home = how.home;
    if (listed || old?.list) r.seats[seat].list = true; // (came by the list once: by the detour, as long as the seat is theirs)
    delete this.ice[seat];
    const needTurn = friend && this.mayAsk(r.seats[seat]);
    await this.save();
    await this.retell();
    if (r.seats[seat].list) return { needTurn, answer: { seat: Number(seat), token: r.seats[seat].token, secret: r.seats[seat].secret, turn: this.login(r.seats[seat]), wait: 1, room: this.ctx.id.toString(), detour: true } };
    return { needTurn, answer: { seat: Number(seat), token: r.seats[seat].token, secret: r.seats[seat].secret, turn: this.login(r.seats[seat]), wait: 1 } };
  }

  login(s) {
    return s.turn && Date.now() < s.turn.end ? s.turn.login : null;
  }

  /** Whether this seat wants a login now. Only one question a minute: the next ones wait for what comes of it. */
  mayAsk(s) {
    const now = Date.now();
    if (now < s.turnTry || (s.turn && (now < s.turn.half || now < s.turn.end - 1800_000))) return false;
    s.turnTry = now + 60_000;
    return true;
  }

  /** Whose token it is: 0 the host, 1.. a joiner, -1 nobody's */
  who(token) {
    const r = this.room;
    if (!r) return -1;
    if (same(r.token, token)) return 0;
    for (const n of Object.keys(r.seats)) if (same(r.seats[n].token, token)) return Number(n);
    return -1;
  }

  async sync(token, ice, friend) {
    const r = await this.load(), n = this.who(token);
    if (n < 0) return { error: "gone" };
    if (ice && (typeof ice === "string") !== n > 0) return { error: "bad" }; // (the joiner one, the host answers per seat)
    const now = Date.now();
    let changed = false;
    if (n === 0) {
      const life = num(this.env, "ROOM_SECONDS", 21600) * 1000;
      if (r.end - now < life / 2) { // (the host still uses it: it stays, and so does its code)
        r.end = now + life;
        if (now < r.until) r.until = Math.max(r.until, now + num(this.env, "CODE_SECONDS", 600) * 1000);
        changed = true;
      }
      this.seen = now;
      if (now - r.seen > 300_000) changed = true;
      if (r.list) {
        this.beat ??= (await this.ctx.storage.get("beat")) ?? 0;
        if (now - this.beat >= num(this.env, "BEAT_SECONDS", 120) * 1000) await this.retell();
      }
      for (const [k, a] of Object.entries(ice ?? {})) {
        const i = r.seats[k] && this.told(k);
        if (i?.join && a.n === r.seats[k].n) i.host = r.seats[k].list ? onlyDetour(a.ice) : a.ice; // (else an answer to an earlier try: too late)
      }
    } else if (ice) {
      if (r.seats[n].list) ice = onlyDetour(ice);
      const i = this.told(n);
      if (i && ufrag(i.join) === ufrag(ice)) i.join = ice; // (the same try, more ways found)
      else {
        r.seats[n].n = ++r.tries;
        this.ice[n] = { join: ice, host: null, at: now };
        changed = true;
      }
    }
    const show = (k, w) => {
      const s = r.seats[k];
      const a = { seat: Number(k), secret: s.secret, turn: this.login(s), ice: this.told(k)?.[w] ?? null, n: s.n };
      return s.list ? { ...a, detour: true } : a;
    };
    // needTurn: one seat that has no login for the detour, or one that ends soon; the Worker gets it
    const mine = n > 0 ? [String(n)] : Object.keys(r.seats);
    const needTurn = friend ? Number(mine.find((k) => this.mayAsk(r.seats[k])) ?? 0) : 0;
    if (changed) await this.save();
    if (n > 0) return { me: n, needTurn, answer: { ...show(n, "host"), mine: !!this.told(n), host: Math.round((now - Math.max(this.seen, r.seen)) / 1000), wait: this.told(n)?.host ? 2 : 1 } };
    return { me: 0, needTurn, answer: { seats: mine.map((k) => show(k, "join")), open: Math.max(0, Math.ceil((r.until - now) / 1000)), wait: 1, ...(r.list ? { public: true, wait: num(this.env, "PUBLIC_WAIT", 12) } : {}) } };
  }

  /** The login that came for a seat's detour. Both sides get the same one. */
  async turn(seat, token, login, seconds) {
    const r = await this.load(), n = this.who(token), s = r?.seats[seat], now = Date.now();
    if (!s || (n !== 0 && n !== seat)) return;
    s.turn = { login, half: now + seconds * 500, end: now + seconds * 1000 };
    await this.save();
  }

  /** may: they may come back. Else whoever the host sends away stays out of this room, by their game's number and their home */
  async leave(token, seat, may) {
    const r = await this.load(), n = this.who(token);
    if (n < 0) return { error: "gone" };
    if (n === 0 && !seat) await this.drop();
    else {
      const k = n === 0 ? seat : n, s = r.seats[k];
      if (n === 0 && s && !may) r.away = [...(r.away ?? []), { me: s.me, home: s.home }].slice(-100);
      delete r.seats[k];
      delete this.ice[k];
      await this.save();
      await this.retell();
    }
    return {};
  }
}

// ==== the list of public lobbies ====
const theList = (env) => env.LOBBIES.get(env.LOBBIES.idFromName("all"));
export class Lobbies extends DurableObject {
  async all() {
    this.map ??= new Map([...(await this.ctx.storage.list({ prefix: "l " })).values()].map((e) => [e.id, e]));
    return this.map;
  }
  fresh(e) {
    return Date.now() - e.at < num(this.env, "LIST_SECONDS", 300) * 1000;
  }
  /** "" or why not. A lobby says this again every BEAT_SECONDS, or it's taken off. */
  async put(e) {
    const m = await this.all(), was = m.get(e.id);
    if (!was) {
      const now = [...m.values()].filter((x) => this.fresh(x));
      if (now.length >= num(this.env, "LIST_MAX", 200)) return "full";
      if (now.filter((x) => x.home === e.home).length >= num(this.env, "LIST_PER_HOME", 3)) return "many";
    }
    e = { ...e, at: Date.now(), since: was?.since ?? Date.now() };
    m.set(e.id, e);
    await this.ctx.storage.put("l " + e.id, e);
    if (!(await this.ctx.storage.getAlarm())) await this.ctx.storage.setAlarm(Date.now() + num(this.env, "LIST_SECONDS", 300) * 1000);
    return "";
  }
  async off(id) {
    if ((await this.all()).delete(id)) await this.ctx.storage.delete("l " + id);
  }
  /** Which room it is, or null. */
  async room(id) {
    const e = (await this.all()).get(id);
    return e && this.fresh(e) ? e.room : null;
  }
  /** One page, those with the same version of the mod first, then the newest. */
  async look(proto, find, page) {
    const n = num(this.env, "LIST_PAGE", 6), f = find.toLowerCase();
    const l = [...(await this.all()).values()].filter((e) => this.fresh(e) && (!f || e.name.toLowerCase().includes(f)));
    l.sort((a, b) => (b.proto === proto) - (a.proto === proto) || b.since - a.since || (a.id < b.id ? -1 : 1));
    return {
      lobbies: l.slice(page * n, page * n + n).map((e) => ({ id: e.id, name: e.name, place: e.place, version: e.version, fits: e.proto === proto, in: e.in, most: e.most, storage: e.storage })),
      more: l.length > page * n + n, page,
    };
  }
  async alarm() { // (names don't stay here: what's old goes, also when nobody looks)
    try {
      const m = await this.all();
      for (const e of [...m.values()]) if (!this.fresh(e)) await this.off(e.id);
      if (m.size) await this.ctx.storage.setAlarm(Date.now() + num(this.env, "LIST_SECONDS", 300) * 1000);
    } catch {
      this.map = undefined;
      await this.ctx.storage.setAlarm(Date.now() + 3600_000);
    }
  }
}

// ==== friends: locked notes from one game to another, for a few minutes ====
export class Friends extends DurableObject {
  async all() {
    this.map ??= new Map([...(await this.ctx.storage.list({ prefix: "f " })).entries()].map(([k, e]) => [k.slice(2), e]));
    return this.map;
  }
  fresh(e) {
    return Date.now() - e.at < num(this.env, "FRIEND_SECONDS", 180) * 1000;
  }
  /** Puts in what one game says, and gives what others left for it. Too much from one home, or in all: only the giving. */
  async trade(put, get, home) {
    const m = await this.all(), now = Date.now();
    let full = false;
    if (put.length) {
      let mine = 0, live = 0;
      for (const e of m.values()) if (this.fresh(e)) live++, mine += e.home === home;
      const write = {};
      for (const p of put) {
        const was = m.get(p.to), old = was && this.fresh(was);
        if (!old && (mine >= num(this.env, "FRIEND_PER_HOME", 150) || live >= num(this.env, "FRIEND_MAX", 4000))) { full = true; continue; }
        if (!old) mine++, live++;
        const e = { box: p.box, at: now, home };
        m.set(p.to, e);
        write["f " + p.to] = e;
      }
      if (Object.keys(write).length) await this.ctx.storage.put(write);
      if (!(await this.ctx.storage.getAlarm())) await this.ctx.storage.setAlarm(now + num(this.env, "FRIEND_SECONDS", 180) * 1000);
    }
    const got = [];
    for (const from of get) {
      const e = m.get(from);
      if (e && this.fresh(e)) got.push({ from, box: e.box, age: Math.max(0, Math.round((now - e.at) / 1000)) });
    }
    return { got, ...(full ? { full } : {}) };
  }
  async alarm() {
    try {
      const m = await this.all(), old = [...m].filter(([, e]) => !this.fresh(e)).map(([k]) => k);
      for (let i = 0; i < old.length; i += 128) await this.ctx.storage.delete(old.slice(i, i + 128).map((k) => "f " + k));
      for (const k of old) m.delete(k);
      if (m.size) await this.ctx.storage.setAlarm(Date.now() + num(this.env, "FRIEND_SECONDS", 180) * 1000);
    } catch {
      this.map = undefined;
      await this.ctx.storage.setAlarm(Date.now() + 3600_000);
    }
  }
}

// ==== what somebody has tried lately, and how many detours were handed out today ====
export class Gate extends DurableObject {
  /** Counts one, first of all: many at once don't get past it. How many seconds to wait, or 0. When full, nothing is written. */
  async count(limit, seconds) {
    const now = Date.now();
    let c = await this.ctx.storage.get("c");
    if (!c || now >= c.end) c = { n: 0, end: now + seconds * 1000 };
    if (c.n >= limit) return Math.ceil((c.end - now) / 1000);
    const first = c.n === 0;
    c.n++;
    await this.ctx.storage.put("c", c);
    if (first) await this.ctx.storage.setAlarm(c.end + 1000);
    return 0;
  }
  /** It was all right: that one doesn't count. */
  async back() {
    const c = await this.ctx.storage.get("c");
    if (c?.n > 0) await this.ctx.storage.put("c", { ...c, n: c.n - 1 });
  }
  async alarm() {
    try {
      await this.ctx.storage.deleteAll();
    } catch {
      await this.ctx.storage.setAlarm(Date.now() + 3600_000);
    }
  }
}

// ==== the front door ====
async function readBody(request) {
  if (Number(request.headers.get("content-length") ?? 0) > MAX_BODY || !request.body) return null;
  const parts = [];
  let size = 0;
  for await (const p of request.body) {
    size += p.byteLength;
    if (size > MAX_BODY) return null;
    parts.push(p);
  }
  const all = new Uint8Array(size);
  let at = 0;
  for (const p of parts) { all.set(p, at); at += p.byteLength; }
  try {
    const o = JSON.parse(new TextDecoder("utf-8", { fatal: true }).decode(all));
    return o && typeof o === "object" && !Array.isArray(o) ? o : null;
  } catch {
    return null;
  }
}

// ==== the detour for everybody: what it has used, and an end to it before it costs anything ====
export class Meter extends DurableObject {
  /** May somebody without the group's password have a login? */
  async open() {
    if (!this.env.USAGE_TOKEN || !this.env.ACCOUNT_ID) return false;
    const m = await this.ctx.storage.get("m");
    return this.fine(m && Date.now() - m.at < num(this.env, "METER_SECONDS", 300) * 1000 ? m : await this.look());
  }
  fine(m) {
    return m.used !== null && m.used < cost(this.env, "OPEN_GB", 100) * 1e9;
  }
  /** What the account's TURN has sent in the last 31 days. null: couldn't be found out. */
  async look() {
    const day = (n) => new Date(Date.now() - n * 86400_000).toISOString().slice(0, 10);
    let used = null;
    try {
      const r = await fetch(this.env.USAGE_API ?? "https://api.cloudflare.com/client/v4/graphql", {
        method: "POST",
        headers: { authorization: `Bearer ${this.env.USAGE_TOKEN}`, "content-type": "application/json" },
        body: JSON.stringify({
          query: "query($a: string!, $f: Date!, $t: Date!) { viewer { accounts(filter: { accountTag: $a }) { callsTurnUsageAdaptiveGroups(limit: 1, filter: { date_geq: $f, date_leq: $t }) { sum { egressBytes } } } } }",
          variables: { a: this.env.ACCOUNT_ID, f: day(31), t: day(0) },
        }),
        signal: AbortSignal.timeout(2500),
      });
      const o = r.ok ? await r.json() : null, list = o?.errors?.length ? null : o?.data?.viewer?.accounts?.[0]?.callsTurnUsageAdaptiveGroups;
      if (Array.isArray(list)) used = list.length ? Number(list[0]?.sum?.egressBytes) : 0; // (none at all: an empty list)
      if (!Number.isFinite(used)) used = null;
    } catch {}
    const m = { used, at: Date.now() };
    await this.ctx.storage.put("m", m);
    return m;
  }
  /** One was handed out: it's watched until it runs out. */
  async gave(user, end) {
    await this.ctx.storage.put("u " + user, end);
    if (!(await this.ctx.storage.getAlarm())) await this.ctx.storage.setAlarm(Date.now() + num(this.env, "METER_SECONDS", 300) * 1000);
  }
  async alarm() {
    const now = Date.now(), all = await this.ctx.storage.list({ prefix: "u " });
    for (const [k, end] of all) if (now >= end) await this.ctx.storage.delete(k), all.delete(k);
    if (!all.size) return;
    if (!this.fine(await this.look())) {
      for (const k of all.keys()) {
        try {
          const r = await fetch(`${this.env.TURN_API}/v1/turn/keys/${this.env.TURN_KEY_ID}/credentials/${encodeURIComponent(k.slice(2))}/revoke`, {
            method: "POST", headers: { authorization: `Bearer ${this.env.TURN_KEY_TOKEN}` }, signal: AbortSignal.timeout(2500) });
          if (r.ok) await this.ctx.storage.delete(k), all.delete(k);
        } catch {}
      }
    }
    if (all.size) await this.ctx.storage.setAlarm(Date.now() + num(this.env, "METER_SECONDS", 300) * 1000); // (also those that couldn't be cancelled)
  }
}

/** A home as a short number that says nothing about its address, another one for each "what". */
async function hashed(env, what, ip) {
  // keyed with a secret where there is one: an address could be guessed from a plain hash
  const key = await crypto.subtle.importKey("raw", new TextEncoder().encode("H3Coop gate " + (env.TURN_KEY_TOKEN ?? "")), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  return hex(await crypto.subtle.sign("HMAC", key, new TextEncoder().encode(what + " " + ip)));
}
async function gate(env, what, ip) {
  return env.GATES.get(env.GATES.idFromName(await hashed(env, what, ip)));
}

/** A login for Cloudflare's TURN that lasts a few hours, or null: then only the direct way is left. */
async function newTurn(env, friend, ip, listed = false) {
  if (!env.TURN_KEY_ID || !env.TURN_KEY_TOKEN) return null;
  const meter = friend ? null : env.METER.get(env.METER.idFromName("all"));
  if (meter && !(await meter.open())) return null;
  // counted apart: strangers can't use up the group's
  const home = friend ? null : await gate(env, listed ? "list home" : "open home", ip); // (from the list it's one login each time)
  if (home && (await home.count(listed ? cost(env, "LIST_LOGINS_PER_HOME", 12) : cost(env, "OPEN_PER_HOME", 4), 86400))) return null;
  const day = await gate(env, friend ? "day" : "open day", "all");
  if (await day.count(friend ? cost(env, "TURN_PER_DAY", 40) : cost(env, "OPEN_PER_DAY", 200), 86400)) {
    if (home) await home.back();
    return null;
  }
  try {
    const r = await fetch(`${env.TURN_API}/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`, {
      method: "POST",
      headers: { authorization: `Bearer ${env.TURN_KEY_TOKEN}`, "content-type": "application/json" },
      body: JSON.stringify({ ttl: num(env, "TURN_SECONDS", 21600) }),
      signal: AbortSignal.timeout(2500),
    });
    const list = [r.ok ? (await r.json()).iceServers : []].flat().filter((s) => s?.username && s?.credential);
    for (const s of list) { // (libjuice speaks UDP only; port 53 is blocked in many places)
      const m = [s.urls].flat().map((u) => /^turn:([a-z0-9.-]+):(\d+)(\?transport=udp)?$/.exec(u)).filter((x) => x && x[2] !== "53");
      if (m.length && meter) await meter.gave(s.username, Date.now() + num(env, "TURN_SECONDS", 21600) * 1000); // (first: one nobody watches isn't handed out)
      if (m.length) return { host: m[0][1], ports: m.filter((x) => x[1] === m[0][1]).map((x) => Number(x[2])), user: s.username, pass: s.credential };
    }
  } catch {}
  await day.back(); // (only what was handed out counts)
  if (home) await home.back();
  return null;
}

/** Whether they know the group's key: true, false (none sent), or "wrong". Guessing it is limited like the codes. */
async function knows(env, b, ip) {
  if (typeof b.group !== "string" || !b.group || !env.GROUP_KEY) return false;
  if (env.GROUP_KEY.length < 20) return false; // (one short enough to be guessed is none)
  const g = await gate(env, "group", ip);
  const wait = await g.count(num(env, "TRIES", 10), num(env, "TRIES_SECONDS", 600));
  if (wait || !same(b.group, env.GROUP_KEY)) return "wrong";
  await g.back();
  return true;
}

/** Whether the detour is there for everybody at all; Meter says whether it is right now. */
const everybody = (env) => !!(env.USAGE_TOKEN && env.ACCOUNT_ID && cost(env, "OPEN_GB", 100));

/** Whether a stranger could have the detour now, so whether there are public lobbies. Remembered for a minute. */
let detourSaid = { at: 0, ok: false };
async function detourOpen(env) {
  if (!env.TURN_KEY_ID || !env.TURN_KEY_TOKEN || !everybody(env)) return false;
  if (Date.now() - detourSaid.at > num(env, "METER_SECONDS", 300) * 200) detourSaid = { at: Date.now(), ok: await env.METER.get(env.METER.idFromName("all")).open() };
  return detourSaid.ok;
}

/** The room somebody means: by its code, or by its own name (who came from the list). null: neither */
function roomOf(env, b) {
  if (b.room === undefined) {
    const code = readCode(b.code);
    return code && env.ROOMS.get(env.ROOMS.idFromName(code));
  }
  if (typeof b.room !== "string" || !/^[0-9a-f]{64}$/.test(b.room)) return null;
  try { return env.ROOMS.get(env.ROOMS.idFromString(b.room)); } catch { return null; }
}

const reply = (o, status = 200) =>
  new Response(JSON.stringify(o), { status, headers: { "content-type": "application/json", "cache-control": "no-store" } });
const STATUS = { bad: 400, code: 404, gone: 410, full: 409, version: 409, wait: 429, server: 500, away: 403, detour: 503 };
const fail = (o) => reply(o, STATUS[o.error] ?? 400);

async function answer(request, env) {
  const path = new URL(request.url).pathname;
  if (request.method !== "POST" || !/^\/v1\/(host|join|sync|leave|ping|public|lobbies|friends)$/.test(path)) return fail({ error: "bad" });
  const ip = caller(request.headers.get("cf-connecting-ip"));
  if (env.FLOOD && !(await env.FLOOD.limit({ key: ip })).success) return fail({ error: "wait", seconds: 60 });
  if (path === "/v1/ping") return reply({});
  const b = await readBody(request);
  if (!b) return fail({ error: "bad" });
  const tries = num(env, "TRIES", 10), span = num(env, "TRIES_SECONDS", 600);
  const okProto = Number.isInteger(b.proto) && b.proto > 0 && b.proto < 1e6;
  if (path === "/v1/host") {
    const players = b.players ?? 2;
    if (!okProto || !Number.isInteger(players) || players < 2 || players > MAX_PLAYERS || typeof b.version !== "string" || !/^[0-9.]{1,16}$/.test(b.version)) return fail({ error: "bad" });
    const wait = await (await gate(env, "host", ip)).count(tries * 2, span);
    if (wait) return fail({ error: "wait", seconds: wait });
    for (let i = 0; i < 8; i++) {
      const code = newCode(), token = hex(random(16));
      if (await env.ROOMS.get(env.ROOMS.idFromName(code)).open(token, b.proto, b.version, players))
        return reply({ code, token, open: num(env, "CODE_SECONDS", 600), wait: 1 });
    }
    return fail({ error: "server" });
  }

  if (path === "/v1/lobbies") {
    const page = b.page ?? 0, find = b.find ?? "";
    if (!okProto || !Number.isInteger(page) || page < 0 || page > 999 || typeof find !== "string" || find.length > 200) return fail({ error: "bad" });
    if (env.LOOKS && !(await env.LOOKS.limit({ key: ip })).success) return fail({ error: "wait", seconds: 60 }); // (writes nothing, unlike a Gate)
    if (!(await detourOpen(env))) return fail({ error: "detour" });
    const f = clean(find, 20);
    return reply(find.trim() && !f ? { lobbies: [], more: false, page } : await theList(env).look(b.proto, f, page));
  }

  if (path === "/v1/friends") {
    const put = b.put ?? [], get = b.get ?? [], name = (x) => typeof x === "string" && /^[0-9a-f]{32}$/.test(x);
    if (!Array.isArray(put) || !Array.isArray(get) || put.length > MAX_FRIENDS || get.length > MAX_FRIENDS || !put.length && !get.length) return fail({ error: "bad" });
    if (!get.every(name) || !put.every((p) => p && name(p.to) && typeof p.box === "string" && /^([0-9a-f]{2}){40,200}$/.test(p.box))) return fail({ error: "bad" });
    if (env.PALS && !(await env.PALS.limit({ key: ip })).success) return fail({ error: "wait", seconds: 60 }); // (writes nothing, unlike a Gate)
    const r = await env.FRIENDS.get(env.FRIENDS.idFromName("all")).trade(put, get, (await hashed(env, "friends", ip)).slice(0, 32));
    return reply({ ...r, wait: num(env, "FRIEND_WAIT", 8), idle: num(env, "FRIEND_IDLE", 40) });
  }

  let room = null;
  if (path === "/v1/join") {
    if (!okProto || typeof b.me !== "string" || !/^[0-9a-f]{32}$/.test(b.me)) return fail({ error: "bad" });
    const listed = b.lobby !== undefined, again = !listed && b.room !== undefined;
    if (listed && (typeof b.lobby !== "string" || !/^[0-9a-f]{24}$/.test(b.lobby))) return fail({ error: "bad" });
    const g = await gate(env, listed || again ? "list join" : "join", ip);
    const wait = await g.count(listed || again ? tries * 2 : tries, span); // (from the list also the good ones count: seats are taken with it)
    if (wait) return fail({ error: "wait", seconds: wait });
    const friend = await knows(env, b, ip);
    if (listed) {
      if (friend !== true && !(await detourOpen(env))) return fail({ error: "detour" });
      const id = await theList(env).room(b.lobby);
      room = id && env.ROOMS.get(env.ROOMS.idFromString(id));
    } else room = roomOf(env, b);
    if (!room) return fail({ error: listed || again ? "gone" : "code" });
    const how = { home: (await hashed(env, "away " + room.id, ip)).slice(0, 32), ...(listed ? { lobby: b.lobby } : again ? { again } : {}) };
    const r = await room.join(b.me, b.proto, friend === true || everybody(env), how);
    if (r.error) return fail(r);
    if (!listed && !again) await g.back();
    if (r.needTurn) {
      const login = await newTurn(env, friend === true, ip, listed || again);
      if (login) {
        await room.turn(r.answer.seat, r.answer.token, login, num(env, "TURN_SECONDS", 21600));
        r.answer.turn = login;
      }
    }
    if (r.answer.detour && !r.answer.turn) { // (never directly instead)
      await room.leave(r.answer.token);
      return fail({ error: "detour" });
    }
    if (friend === "wrong") r.answer.group = "wrong";
    return reply(r.answer);
  }

  room = roomOf(env, b);
  if (!room || typeof b.token !== "string" || b.token.length !== 32) return fail({ error: "gone" });
  if (path === "/v1/public") {
    if (typeof b.on !== "boolean" || (b.players !== undefined && !(Number.isInteger(b.players) && b.players > 1 && b.players <= MAX_PLAYERS))) return fail({ error: "bad" });
    let l = null;
    if (b.on) { // (off always works, whatever the limits say)
      const wait = await (await gate(env, "public", ip)).count(tries * 3, span);
      if (wait) return fail({ error: "wait", seconds: wait });
      if (!(await detourOpen(env))) return fail({ error: "detour" });
      l = { name: clean(b.name, 20) || "Player", place: clean(b.place, 32), storage: b.storage === true, players: b.players };
    }
    const r = await room.show(b.token, l, l && (await hashed(env, "list", ip)).slice(0, 32));
    return r.error ? fail(r) : reply(r);
  }
  if (path === "/v1/leave") {
    if (b.seat !== undefined && !(Number.isInteger(b.seat) && b.seat > 0 && b.seat < MAX_PLAYERS)) return fail({ error: "bad" });
    const r = await room.leave(b.token, b.seat, b.may === true);
    return r.error ? fail(r) : reply(r);
  }
  if (b.ice !== undefined && b.ice !== null) {
    const answers = typeof b.ice === "object" && !Array.isArray(b.ice);
    if (answers ? !Object.entries(b.ice).every(([k, a]) => /^[1-3]$/.test(k) && Number.isInteger(a?.n) && goodIce(a.ice)) : !goodIce(b.ice)) return fail({ error: "bad" });
  }
  const friend = await knows(env, b, ip);
  const r = await room.sync(b.token, b.ice ?? null, friend === true || everybody(env));
  if (r.error) return fail(r);
  if (r.needTurn) {
    const login = await newTurn(env, friend === true, ip);
    if (login) {
      await room.turn(r.needTurn, b.token, login, num(env, "TURN_SECONDS", 21600));
      (r.me === 0 ? r.answer.seats.find((x) => x.seat === r.needTurn) : r.answer).turn = login;
    }
  }
  if (friend === "wrong") r.answer.group = "wrong";
  return reply(r.answer);
}

export default {
  async fetch(request, env) {
    try {
      return await answer(request, env);
    } catch (e) {
      console.error("failed:", e?.name ?? "error"); // (never the message: it could hold what was sent)
      return fail({ error: "server" });
    }
  },
};
