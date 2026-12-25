// The meeting point, tried on this PC only: "node test.mjs"
import { spawn, execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url)), sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let bad = 0, good = 0;
const check = (ok, what, more = "") => { ok ? good++ : bad++; console.log(`  ${ok ? "ok  " : "FAIL"} ${what}${ok ? "" : "   " + JSON.stringify(more)}`); };

// ==== the pretend TURN service ====
const GROUP = "made-up-group-key-long-enough", KEY = "made-up-turn-token";
const USAGE = "made-up-usage-token", revoked = [];
let used = null, usageAsked = 0;
let turnAsked = 0, turnBroken = false, turnWrong = 0, turnSlow = 0;
const turn = createServer((q, a) => {
  let body = "";
  q.on("data", (d) => (body += d)).on("end", () => {
    if (q.url.endsWith("/revoke")) { revoked.push(decodeURIComponent(q.url.split("/").at(-2))); return a.writeHead(q.headers.authorization === "Bearer " + KEY && q.url.startsWith("/v1/turn/keys/made-up-id/credentials/") ? 204 : 403).end(); }
    if (q.url === "/usage") {
      usageAsked++;
      if (q.headers.authorization !== "Bearer " + USAGE || JSON.parse(body).variables.a !== "made-up-account") return a.writeHead(403).end();
      if (used === "broken") return a.writeHead(200, { "content-type": "application/json" }).end('{"data":null,"errors":[{"message":"no"}]}');
      return a.writeHead(200, { "content-type": "application/json" }).end(JSON.stringify({ data: { viewer: { accounts: [{ callsTurnUsageAdaptiveGroups: used === null ? [] : [{ sum: { egressBytes: used } }] }] } }, errors: null }));
    }
    turnAsked++;
    if (q.url !== "/v1/turn/keys/made-up-id/credentials/generate-ice-servers" || q.headers.authorization !== "Bearer " + KEY || !(JSON.parse(body).ttl > 0)) turnWrong++;
    if (turnSlow) return void setTimeout(() => a.destroy(), turnSlow);
    if (turnBroken) return a.writeHead(500).end("no");
    a.writeHead(201, { "content-type": "application/json" }).end(JSON.stringify({
      iceServers: [
        { urls: ["stun:stun.cloudflare.com:3478", "stun:stun.cloudflare.com:443"] },
        { urls: ["turn:turn.cloudflare.com:3478?transport=udp", "turn:turn.cloudflare.com:3478?transport=tcp", "turns:turn.cloudflare.com:5349?transport=tcp", "turn:turn.cloudflare.com:443?transport=udp"],
          username: "user" + turnAsked, credential: "pass" + turnAsked },
      ],
    }));
  });
});
await new Promise((r) => turn.listen(0, "127.0.0.1", r));

// ==== the Worker ====
const dirs = [], procs = [];
let out = "";
async function start(port, vars) {
  const dir = mkdtempSync(join(tmpdir(), "h3meet"));
  dirs.push(dir);
  const all = { TURN_API: `http://127.0.0.1:${turn.address().port}`, ...vars };
  const p = spawn(process.execPath, [join(here, "node_modules/wrangler/bin/wrangler.js"), "dev", "--local", "--ip", "127.0.0.1", "--port", String(port), "--inspector-port", String(port + 1000),
    "--persist-to", dir, "--show-interactive-dev-session=false", ...Object.entries(all).flatMap(([k, v]) => ["--var", `${k}:${v}`])],
    { cwd: here, env: { ...process.env, WRANGLER_SEND_METRICS: "false", CI: "1" } });
  procs.push(p);
  p.stdout.on("data", (d) => (out += d));
  p.stderr.on("data", (d) => (out += d));
  for (let i = 0; i < 120; i++) {
    try { if ((await fetch(`http://127.0.0.1:${port}/v1/ping`, { method: "POST" })).ok) return port; } catch {}
    await sleep(250);
  }
  throw new Error("the Worker didn't start:\n" + out);
}
let from = "203.0.113.1"; // (who is calling; the real Cloudflare fills this in itself)
const ask = async (port, path, body, ip = from) => {
  const r = await fetch(`http://127.0.0.1:${port}/v1/${path}`, { method: "POST", headers: { "cf-connecting-ip": ip, "user-agent": "H3Coop-test" }, body: typeof body === "string" || body instanceof Uint8Array ? body : JSON.stringify(body) });
  let o = null;
  try { o = await r.json(); } catch {}
  return { status: r.status, ...o };
};
const me = () => [...crypto.getRandomValues(new Uint8Array(16))].map((x) => x.toString(16).padStart(2, "0")).join("");
const ICE = (u, ip = "198.51.100.7") => `a=ice-ufrag:${u}\r\na=ice-pwd:abcdefghijklmnopqrstuv\r\na=candidate:1 1 UDP 2122317823 192.168.1.5 27777 typ host\r\na=candidate:2 1 UDP 1686109951 ${ip} 27777 typ srflx raddr 0.0.0.0 rport 0\r\na=end-of-candidates\r\na=ice-options:ice2\r\n`;
const H = { proto: 36, version: "0.41.0" };

async function main() {
  const [A, B, C, D] = await Promise.all([
    start(8911, { TURN_KEY_ID: "made-up-id", TURN_KEY_TOKEN: KEY, GROUP_KEY: GROUP }),
    start(8912, { CODE_SECONDS: 3, TOLD_SECONDS: 3, ROOM_SECONDS: 9, TRIES: 5, TRIES_SECONDS: 5, TURN_KEY_ID: "made-up-id", TURN_KEY_TOKEN: KEY, GROUP_KEY: GROUP, TURN_PER_DAY: 2 }),
    start(8913, { GROUP_KEY: "short" }), // (as it is before anybody has put a key in)
    start(8914, { TURN_KEY_ID: "made-up-id", TURN_KEY_TOKEN: KEY, GROUP_KEY: GROUP, TURN_PER_DAY: 0 }),
  ]);
  let h, j, r, s;

  console.log("two games meet");
  h = await ask(A, "host", H);
  check(/^[0-9A-HJKMNP-TV-Z]{6}$/.test(h.code) && h.token.length === 32 && h.open === 43200, "the host gets a code of six", h);
  r = await ask(A, "sync", { code: h.code, token: h.token });
  check(r.status === 200 && r.seats.length === 0 && r.open > 43190, "nobody there yet", r);
  const typed = h.code.toLowerCase().slice(0, 3) + " " + h.code.slice(3).replace(/0/g, "o").replace(/1/g, "l");
  j = await ask(A, "join", { code: typed, me: me(), proto: 36, group: GROUP }, "203.0.113.2");
  check(j.status === 200 && j.seat === 1 && /^[0-9a-f]{64}$/.test(j.secret), "the right code, typed carelessly, gets in", j);
  check(j.turn?.host === "turn.cloudflare.com" && j.turn.ports.join() === "3478,443" && j.turn.user && turnWrong === 0, "...with a login for the detour, UDP only", j);
  r = await ask(A, "sync", { code: h.code, token: j.token, ice: ICE("joinA") });
  check(r.status === 200 && r.ice === null && r.n === 1, "the joiner says how to reach them; no answer yet", r);
  s = await ask(A, "sync", { code: h.code, token: h.token });
  check(s.seats[0]?.secret === j.secret && s.seats[0].ice === ICE("joinA") && s.seats[0].turn?.user === j.turn.user, "the host sees them: the same secret, the same login", s);
  await ask(A, "sync", { code: h.code, token: h.token, ice: { 1: { n: 1, ice: ICE("hostA") } } });
  r = await ask(A, "sync", { code: h.code, token: j.token });
  check(r.ice === ICE("hostA") && !("seats" in r), "the joiner gets the host's answer, and nothing about others", r);
  r = await ask(A, "sync", { code: h.code, token: j.token, ice: ICE("joinA", "198.51.100.9") });
  check(r.n === 1 && r.ice === ICE("hostA") && r.mine && r.host <= 2, "one more way found: still the same try", r);

  console.log("the connection is lost, both try again");
  r = await ask(A, "sync", { code: h.code, token: j.token, ice: ICE("joinB") });
  check(r.n === 2 && r.ice === null, "a new try: the old answer is gone", r);
  await ask(A, "sync", { code: h.code, token: h.token, ice: { 1: { n: 1, ice: ICE("late") } } });
  r = await ask(A, "sync", { code: h.code, token: j.token });
  check(r.ice === null, "a late answer to the old try is not passed on", r);
  await ask(A, "sync", { code: h.code, token: h.token, ice: { 1: { n: 2, ice: ICE("hostB") } } });
  r = await ask(A, "sync", { code: h.code, token: j.token });
  check(r.ice === ICE("hostB"), "the new answer is", r);

  const again = await ask(A, "sync", { code: h.code, token: j.token, ice: ICE("joinC") });
  await ask(A, "leave", { code: h.code, token: j.token });
  j = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.2");
  s = await ask(A, "sync", { code: h.code, token: j.token, ice: ICE("other") });
  await ask(A, "sync", { code: h.code, token: h.token, ice: { 1: { n: again.n, ice: ICE("hostC") } } });
  r = await ask(A, "sync", { code: h.code, token: j.token });
  check(s.n > again.n && r.ice === null, "somebody else takes the seat: they never get the answer meant for the one before", [again, s, r]);

  console.log("one too many, somebody else, another version");
  r = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.3");
  check(r.status === 409 && r.error === "full" && !r.secret, "a third one in a game for two: full", r);
  const mine = me();
  h = await ask(A, "host", { ...H, players: 4 });
  r = await Promise.all([1, 2, 3, 4, 5].map((i) => ask(A, "join", { code: h.code, me: i === 1 ? mine : me(), proto: 36 }, "203.0.113.4" + i)));
  check(r.filter((x) => x.status === 200).length === 3 && r.filter((x) => x.error === "full").length === 2 && new Set(r.map((x) => x.seat).filter(Boolean)).size === 3, "five at once in a game for four: three get in, each their own seat", r);
  check(new Set(r.map((x) => x.secret).filter(Boolean)).size === 3, "...and each their own secret", r);
  j = r[0].status === 200 ? r[0] : null;
  if (j) {
    s = await ask(A, "join", { code: h.code, me: mine, proto: 36 }, "203.0.113.41");
    check(s.seat === j.seat && s.secret !== j.secret, "the same game again after a crash: its old seat, a new secret", s);
    r = await ask(A, "sync", { code: h.code, token: j.token });
    check(r.error === "gone", "...and the old token is worth nothing", r);
    s = await ask(A, "sync", { code: h.code, token: s.token, ice: { 2: { n: 1, ice: ICE("evil") } } });
    check(s.error === "bad", "a joiner can't answer for the host", s);
  }
  s = await ask(A, "leave", { code: h.code, token: h.token, seat: 2 });
  r = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.50");
  check(s.status === 200 && r.seat === 2, "the host sends one away: the seat is free again", r);
  h = await ask(A, "host", H);
  r = await ask(A, "join", { code: h.code, me: me(), proto: 35 }, "203.0.113.5");
  check(r.error === "version" && r.theirs === "0.41.0", "another version: says so, and which one the host has", r);
  r = await ask(A, "sync", { code: h.code, token: me() });
  check(r.status === 410 && !r.seats, "a made-up token: nothing", r);
  r = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.6");
  check(r.status === 200 && r.turn === null && r.secret, "without the group's key: in, but no detour", r);
  s = await ask(A, "sync", { code: h.code, token: r.token, group: "wrong" });
  check(s.turn === null && s.group === "wrong", "with a wrong one: no detour either, and it says so", s);
  s = await ask(A, "sync", { code: h.code, token: h.token, group: GROUP });
  check(s.seats[0].turn?.user, "the host knows it: a login for both", s);
  r = await ask(A, "sync", { code: h.code, token: r.token });
  check(r.turn?.user === s.seats[0].turn?.user, "...and the joiner gets the same one", r);
  await ask(A, "leave", { code: h.code, token: h.token });
  r = await ask(A, "sync", { code: h.code, token: h.token });
  check(r.error === "gone", "the host closes the room: it's gone", r);

  console.log("both press Host, both press Join");
  const [h1, h2] = await Promise.all([ask(A, "host", H, "203.0.113.7"), ask(A, "host", H, "203.0.113.8")]);
  check(h1.code !== h2.code && h1.token !== h2.token, "both host: two rooms, two codes", [h1, h2]);
  r = await ask(A, "sync", { code: h1.code, token: h2.token });
  check(r.error === "gone", "...and one's token doesn't open the other's", r);
  const none = [..."ABCDEF"].reverse().join("");
  const [j1, j2] = await Promise.all([ask(A, "join", { code: none, me: me(), proto: 36 }, "203.0.113.9"), ask(A, "join", { code: none, me: me(), proto: 36 }, "203.0.113.10")]);
  check(j1.error === "code" && j2.error === "code", "both join, nobody hosts: no such code", [j1, j2]);

  console.log("without any key put in");
  h = await ask(C, "host", H);
  j = await ask(C, "join", { code: h.code, me: me(), proto: 36, group: "" });
  check(j.status === 200 && j.secret && j.turn === null, "meeting works, there's just no detour", j);
  j = await ask(C, "join", { code: h.code, me: me(), proto: 36, group: undefined });
  check(j.error === "full" || j.turn === null, "no key set, none sent: that isn't a match", j);
  h = await ask(C, "host", H);
  j = await ask(C, "join", { code: h.code, me: me(), proto: 36, group: "short" });
  check(j.status === 200 && j.turn === null, "a group's key short enough to be guessed counts as none", j);

  console.log("time runs out (3 seconds here)");
  h = await ask(B, "host", H, "203.0.113.20");
  const h3 = await ask(B, "host", H, "203.0.113.21");
  const his = me();
  j = await ask(B, "join", { code: h3.code, me: his, proto: 36 }, "203.0.113.21");
  await ask(B, "sync", { code: h3.code, token: j.token, ice: ICE("soon") });
  await sleep(3600);
  r = await ask(B, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.22");
  check(r.error === "code", "a code that's too old: like a wrong one", r);
  r = await ask(B, "sync", { code: h.code, token: h.token });
  check(r.error === "gone", "nobody came: the room is gone", r);
  r = await ask(B, "sync", { code: h3.code, token: h3.token });
  check(r.seats?.length === 1 && r.open === 0 && r.seats[0].ice === null && r.seats[0].secret === j.secret, "somebody came: the room stays, their address is deleted", r);
  r = await ask(B, "join", { code: h3.code, me: me(), proto: 36 }, "203.0.113.22");
  check(r.error === "code", "...but the code lets nobody in any more", r);
  r = await ask(B, "sync", { code: h3.code, token: j.token });
  check(r.ice === null && r.mine === false && r.host <= 2, "the joiner is told that theirs is gone, so nobody waits forever", r);
  r = await ask(B, "join", { code: h3.code, me: his, proto: 36 }, "203.0.113.21");
  check(r.seat === 1 && r.secret !== j.secret, "the friend's game crashed: back into their own seat, though the code is old", r);
  j = r;
  await ask(B, "sync", { code: h3.code, token: j.token, ice: ICE("again") });
  await sleep(2500);
  r = await ask(B, "sync", { code: h3.code, token: j.token });
  check(r.host >= 2, "the joiner sees how long the host has been silent", r);
  r = await ask(B, "sync", { code: h3.code, token: h3.token });
  check(r.seats?.[0].ice === ICE("again"), "both can still find each other again", r);

  console.log("guessing, and too much of it");
  const t0 = Date.now();
  r = [];
  for (let i = 0; i < 9; i++) r.push(await ask(B, "join", { code: "ZZZZZ" + i, me: me(), proto: 36 }, "203.0.113.30"));
  check(r.slice(0, 5).every((x) => x.error === "code") && r.slice(5).every((x) => x.error === "wait" && x.seconds > 0), "five wrong codes, then: wait", r);
  h = await ask(B, "host", H, "203.0.113.31");
  r = await ask(B, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.30");
  check(r.error === "wait" || Date.now() - t0 > 4500, "...even with the right one now", r);
  r = await ask(B, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.32");
  check(r.status === 200, "somebody else isn't held up", r);
  const v6 = [];
  for (let i = 0; i < 6; i++) v6.push(await ask(B, "join", { code: "YYYYY" + i, me: me(), proto: 36 }, `2001:db8:1:2::${i + 1}`));
  check(v6[5].error === "wait", "another IPv6 address of the same home doesn't help", v6);
  r = await ask(B, "join", { code: "YYYYY1", me: me(), proto: 36 }, "2001:db8:1:3::1");
  check(r.error === "code", "...another home isn't held up", r);
  r = [];
  for (let i = 0; i < 12; i++) r.push(await ask(B, "host", H, "203.0.113.33"));
  check(r[9].code && r[10].error === "wait", "ten rooms, then: wait", r.slice(8));
  r = await Promise.all(Array.from({ length: 60 }, (_, i) => ask(B, "join", { code: "XXXX" + String(i).padStart(2, "0"), me: me(), proto: 36 }, "203.0.113.34")));
  check(r.filter((x) => x.error === "code").length === 5 && r.filter((x) => x.error === "wait").length === 55, "sixty guesses at the same moment: five are looked at", r.slice(0, 9));
  await sleep(Math.max(0, 5300 - (Date.now() - t0)));
  r = await ask(B, "join", { code: "ZZZZZ1", me: me(), proto: 36 }, "203.0.113.30");
  check(r.error === "code", "later they may try again", r);

  console.log("the detour's daily limit, and Cloudflare in trouble");
  r = [];
  for (let i = 0; i < 4; i++) {
    h = await ask(B, "host", H, "203.0.113.6" + i);
    r.push(await ask(B, "join", { code: h.code, me: me(), proto: 36, group: GROUP }, "203.0.113.6" + i));
  }
  check(r.slice(0, 2).every((x) => x.turn) && r.slice(2).every((x) => x.status === 200 && x.turn === null), "two logins a day here, then only the direct way", r);
  turnBroken = true;
  h = await ask(A, "host", { ...H, players: 4 }, "203.0.113.70");
  let asked = turnAsked;
  j = await ask(A, "join", { code: h.code, me: mine, proto: 36, group: GROUP }, "203.0.113.70");
  check(j.status === 200 && j.secret && j.turn === null, "no answer from Cloudflare's TURN: in all the same", j);
  for (let i = 0; i < 45; i++) await ask(A, "sync", { code: h.code, token: h.token, group: GROUP }, "203.0.113.71");
  check(turnAsked - asked === 1, "...and it isn't asked again at every question", turnAsked - asked);
  turnBroken = false;
  asked = turnAsked;
  const h4 = await ask(A, "host", H, "203.0.113.72");
  const m4 = me(), j4 = [];
  for (let i = 0; i < 4; i++) j4.push(await ask(A, "join", { code: h4.code, me: m4, proto: 36, group: GROUP }, "203.0.113.72"));
  check(j4.every((x) => x.turn?.user === j4[0].turn?.user && x.turn) && turnAsked - asked === 1, "it works again: a login at once, and the same game joining again keeps it", j4);
  turnSlow = 9000;
  await Promise.all([1, 2].map(() => ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.73")));
  let t1 = Date.now();
  r = await ask(A, "sync", { code: h.code, token: h.token, group: GROUP }, "203.0.113.71");
  t1 = Date.now() - t1;
  check(r.seats?.length === 3 && t1 < 4000, `TURN hangs: the host still hears about all three, after ${t1} ms`, r);
  turnSlow = 0;
  h = await ask(A, "host", H, "203.0.113.74");
  j = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.74");
  r = [];
  for (let i = 0; i < 12; i++) r.push(await ask(A, "sync", { code: h.code, token: j.token, group: "guess number " + i }, "203.0.113.75"));
  r.push(await ask(A, "sync", { code: h.code, token: j.token, group: GROUP }, "203.0.113.75"));
  check(r.every((x) => x.status === 200 && x.turn === null && x.group === "wrong"), "guessing the group's key: after ten even the right one is refused", r.slice(-2));
  const h5 = await ask(D, "host", H), j5 = await ask(D, "join", { code: h5.code, me: me(), proto: 36, group: GROUP });
  check(j5.status === 200 && j5.turn === null, "TURN_PER_DAY 0 really is off", j5);

  console.log("the detour for everybody");
  const O = await start(8915, { TURN_KEY_ID: "made-up-id", TURN_KEY_TOKEN: KEY, GROUP_KEY: GROUP, USAGE_TOKEN: USAGE, ACCOUNT_ID: "made-up-account", USAGE_API: `http://127.0.0.1:${turn.address().port}/usage`, OPEN_PER_HOME: 2, OPEN_PER_DAY: 5, METER_SECONDS: 2 });
  const come = async (ip, more = {}) => { const h = await ask(O, "host", H, ip); return { h, j: await ask(O, "join", { code: h.code, me: me(), proto: 36, ...more }, ip) }; };
  let a1 = await come("203.0.113.100");
  check(a1.j.turn?.user && a1.j.group === undefined, "nobody's password, nothing used yet: a login all the same", a1.j);
  s = await ask(O, "sync", { code: a1.h.code, token: a1.h.token }, "203.0.113.100");
  check(s.seats[0].turn?.user === a1.j.turn.user, "the host gets the same one", s);
  r = [await come("203.0.113.100"), await come("203.0.113.100")];
  check(r[0].j.turn && r[1].j.status === 200 && r[1].j.turn === null, "a home gets so many a day, then only the direct way", r.map((x) => x.j));
  r = await come("203.0.113.100", { group: GROUP });
  check(r.j.turn?.user, "the group's password works there as before", r.j);
  const theirs = r.j.turn.user;
  used = 500e9;
  await sleep(4500);
  check(revoked.includes(a1.j.turn.user) && revoked.length === 2, "the month's limit is reached: the logins handed out are cancelled", revoked);
  check(!revoked.includes(theirs), "...but not the group's");
  r = await come("203.0.113.101");
  check(r.j.status === 200 && r.j.secret && r.j.turn === null, "...and there are no new ones, meeting still works", r.j);
  r = await come("203.0.113.101", { group: GROUP });
  check(r.j.turn?.user, "...the group still gets one", r.j);
  used = 1e9;
  await sleep(2200);
  r = await come("203.0.113.102");
  check(r.j.turn?.user, "less again: logins again", r.j);
  used = "broken";
  await sleep(4500);
  check(revoked.includes(r.j.turn.user), "nobody can say what's used: that counts as too much", revoked);
  r = await come("203.0.113.103");
  check(r.j.status === 200 && r.j.turn === null, "...no new ones either", r.j);
  used = 0;
  await sleep(2200);
  r = [];
  for (let i = 0; i < 4; i++) r.push((await come("203.0.113.11" + i)).j);
  check(r[0].turn && r[1].turn && !r[2].turn && !r[3].turn, "five a day for all strangers together", r);
  let n0 = usageAsked;
  await sleep(100);
  await Promise.all([1, 2, 3].map((i) => come("203.0.113.12" + i)));
  check(usageAsked - n0 <= 1, "what's used isn't asked for at every login", usageAsked - n0);

  console.log("garbage");
  h = await ask(A, "host", H, "203.0.113.76");
  j = await ask(A, "join", { code: h.code, me: me(), proto: 36 }, "203.0.113.76");
  const G = (path, body) => ask(A, path, body, "203.0.113.80");
  const junk = ["", "{", "null", "[]", "5", '"x"', "{}", '{"code":5}', '{"__proto__":{"a":1}}', new Uint8Array([255, 254, 0, 1]), "x".repeat(20000), "[".repeat(9000)];
  const hosts = [{}, { proto: "36", version: "1" }, { proto: 1.5, version: "1" }, { ...H, players: 1 }, { ...H, players: 5 }, { ...H, version: "<b>" }, { ...H, version: "1".repeat(99) }, { ...H, version: null }];
  const ices = ["x", "a=ice-ufrag:abcd", ICE("a b"), ICE("ok12") + "hello\r\n", ICE("ok12") + "a=candidate:1 1 UDP 1 $(rm) 1 typ host\r\n", ICE("ok12").repeat(9), "a".repeat(5000), 5, [], true, { 9: { n: 1, ice: ICE("ok12") } }, { 1: ICE("ok12") }];
  r = [];
  for (const x of junk) for (const p of ["host", "join", "sync", "leave"]) r.push(await G(p, x));
  for (const x of hosts) r.push(await G("host", x));
  for (const x of ices) r.push(await G("sync", { code: h.code, token: h.token, ice: x }));
  for (const x of [{ me: "x" }, { me: 5 }, { me: me().toUpperCase() + "g" }, { proto: -1, me: me() }]) r.push(await G("join", { code: h.code, proto: 36, ...x }));
  for (const x of [0, 4, "1", -1, null]) r.push(await G("leave", { code: h.code, token: h.token, seat: x }));
  check(r.every((x) => x.status >= 400 && x.status < 500 && x.error), `${r.length} kinds of garbage: each refused, none breaks it`, r.filter((x) => !(x.status >= 400 && x.status < 500)));
  r = await fetch(`http://127.0.0.1:${A}/`);
  s = await fetch(`http://127.0.0.1:${A}/v1/host`);
  check(r.status === 400 && s.status === 400, "a browser that looks in: nothing to see");
  r = await ask(A, "sync", { code: h.code, token: h.token });
  check(r.status === 200, "the room is still fine", r);

  console.log("a flood");
  const many = (await Promise.all(Array.from({ length: 420 }, () => ask(A, "sync", { code: h.code, token: h.token }, "203.0.113.90")))).map((x) => x.status);
  const through = many.filter((x) => x === 200).length;
  check(through <= 310 && many.every((x) => x === 200 || x === 429), `420 questions at once: ${through} answered, the rest told to wait`);
  r = await ask(A, "sync", { code: h.code, token: h.token }, "203.0.113.91");
  check(r.status === 200, "others get through meanwhile", r);

  console.log("public lobbies");
  used = 0;
  const P = await start(8916, { TURN_KEY_ID: "made-up-id", TURN_KEY_TOKEN: KEY, USAGE_TOKEN: USAGE, ACCOUNT_ID: "made-up-account", USAGE_API: `http://127.0.0.1:${turn.address().port}/usage`, METER_SECONDS: 2, LIST_SECONDS: 5, BEAT_SECONDS: 1, LIST_PAGE: 3, OPEN_PER_DAY: 500, TRIES: 20 });
  let ip = 0;
  const from2 = () => `203.0.113.${130 + (ip++ % 100)}`; // (a new home each time)
  const open = async (l = {}, more = {}, at = from2()) => {
    const h = await ask(P, "host", { ...H, ...more }, at), p = await ask(P, "public", { code: h.code, token: h.token, on: true, name: "Casey", place: "Hub", storage: false, ...l }, at);
    return { ...h, p, at };
  };
  const list = async (find, page, proto = 36) => ask(P, "lobbies", { proto, ...(find === undefined ? {} : { find }), ...(page === undefined ? {} : { page }) }, from2());
  const bye = (h) => ask(P, "leave", { code: h.code, token: h.token });
  const RELAY = (u) => ICE(u).replace("a=end-of", "a=candidate:3 1 UDP 5 104.30.1.2 40000 typ relay raddr 203.0.113.77 rport 5555\r\na=end-of");
  const DET = (u) => `a=ice-ufrag:${u}\r\na=ice-pwd:abcdefghijklmnopqrstuv\r\na=candidate:3 1 UDP 5 104.30.1.2 40000 typ relay raddr 0.0.0.0 rport 0\r\na=end-of-candidates\r\na=ice-options:ice2\r\n`;
  r = await list();
  check(r.status === 200 && r.lobbies.length === 0 && r.more === false, "nobody there: an empty list", r);
  h = await open({ storage: true });
  check(h.p.status === 200 && h.p.on === true && Object.keys(h.p).length === 2, "the host goes public", h.p);
  r = await list();
  let e = r.lobbies[0];
  check(r.lobbies.length === 1 && e.name === "Casey" && e.place === "Hub" && e.version === "0.41.0" && e.fits && e.in === 1 && e.most === 2 && e.storage, "...and is in the list", r);
  check(!JSON.stringify(r).includes(h.code) && !JSON.stringify(r).includes(h.token) && Object.keys(e).sort().join() === "fits,id,in,most,name,place,storage,version", "...without the code, or anything else that isn't for everybody", r);
  const stranger = me(), sip = from2();
  j = await ask(P, "join", { lobby: e.id, me: stranger, proto: 36 }, sip);
  check(j.status === 200 && j.seat === 1 && j.detour === true && j.turn?.user && /^[0-9a-f]{64}$/.test(j.room) && !JSON.stringify(j).includes(h.code), "somebody joins from the list: a seat by the detour, and no code told", j);
  r = await list();
  check(r.lobbies.length === 0, "full: off the list", r);
  r = await ask(P, "sync", { room: j.room, token: j.token, ice: RELAY("joinL") }, sip);
  check(r.status === 200 && r.detour === true && r.n === 1, "they say how to reach them, with the room's own name instead of the code", r);
  s = await ask(P, "sync", { code: h.code, token: h.token }, h.at);
  check(s.seats[0].detour === true && s.public === true && s.wait === 12 && s.seats[0].ice === DET("joinL"), "the host is told only the detour's address, and that it is one of those seats", s);
  check(!/192\.168|198\.51|203\.0\.113|typ (host|srflx)/.test(s.seats[0].ice), "...no other address, not in raddr either", s);
  await ask(P, "sync", { code: h.code, token: h.token, ice: { 1: { n: 1, ice: RELAY("hostL") } } }, h.at);
  r = await ask(P, "sync", { room: j.room, token: j.token }, sip);
  check(r.ice === DET("hostL"), "...and they only the host's", r);
  const sly = ICE("slyA").replace(" typ host", " typ host typ relay").replace("typ srflx raddr 0.0.0.0", "typ srflx relay 1.2.3.4 raddr 0.0.0.0");
  await ask(P, "sync", { room: j.room, token: j.token, ice: sly }, sip);
  s = await ask(P, "sync", { code: h.code, token: h.token }, h.at);
  check(s.seats[0].ice && !s.seats[0].ice.includes("candidate:"), "an address made to look like the detour's doesn't get through", s.seats[0]);
  r = await ask(P, "join", { room: j.room, me: stranger, proto: 36 }, sip);
  check(r.status === 200 && r.seat === 1 && r.detour === true && r.secret !== j.secret, "their game crashed: back into their seat without the list, still by the detour", r);
  j = r;
  r = await ask(P, "join", { code: h.code, me: stranger, proto: 36 }, sip);
  check(r.detour === true && r.turn, "...also if they got to know the code: the seat stays one by the detour", r);
  j = r;
  r = await ask(P, "join", { room: j.room, me: me(), proto: 36 }, from2());
  check(r.error === "gone", "the room's own name lets nobody else in", r);

  console.log("sending somebody away");
  s = await ask(P, "leave", { room: j.room, token: j.token, seat: 1 }, sip);
  const h6 = await open({ name: "Away" });
  e = (await list("away")).lobbies[0];
  j = await ask(P, "join", { lobby: e.id, me: stranger, proto: 36 }, sip);
  r = await ask(P, "leave", { code: h6.code, token: h6.token, seat: 1 }, h6.at);
  s = await ask(P, "sync", { room: j.room, token: j.token }, sip);
  check(r.status === 200 && s.error === "gone", "the host sends them away: their seat is gone", [r, s]);
  e = (await list("away")).lobbies[0];
  check(e?.in === 1, "...and the lobby is back in the list", e);
  r = [await ask(P, "join", { lobby: e.id, me: stranger, proto: 36 }, sip), await ask(P, "join", { code: h6.code, me: stranger, proto: 36 }, from2()), await ask(P, "join", { lobby: e.id, me: me(), proto: 36 }, sip), await ask(P, "join", { room: j.room, me: stranger, proto: 36 }, sip)];
  check(r.slice(0, 3).every((x) => x.status === 403 && x.error === "away") && r[3].error === "gone", "they don't come back in: by the list, by the code, or as somebody else from the same home", r);
  r = await ask(P, "join", { lobby: e.id, me: me(), proto: 36 }, from2());
  check(r.status === 200, "...others do", r);
  r = await ask(P, "leave", { code: h6.code, token: h6.token, seat: 1, may: true }, h6.at);
  const calm = me(), cip = from2();
  j = await ask(P, "join", { lobby: e.id, me: calm, proto: 36 }, cip);
  await ask(P, "leave", { code: h6.code, token: h6.token, seat: 1, may: true }, h6.at);
  r = await ask(P, "join", { lobby: e.id, me: calm, proto: 36 }, cip);
  check(j.status === 200 && r.status === 200, "a seat only freed (their game was gone): they may come back", [j, r]);

  console.log("private again, closed, gone, and by code");
  const h7 = await open({ name: "Seven" });
  let id7 = (await list("sev")).lobbies[0].id;
  j = await ask(P, "join", { code: h7.code, me: me(), proto: 36 }, from2());
  check(j.status === 200 && !("detour" in j) && !("room" in j), "by the code into a public lobby: directly, as before", j);
  await ask(P, "sync", { code: h7.code, token: j.token, ice: RELAY("codeA") });
  s = await ask(P, "sync", { code: h7.code, token: h7.token });
  check(s.seats[0].ice === RELAY("codeA") && !("detour" in s.seats[0]), "...with every address, as before", s);
  await ask(P, "leave", { code: h7.code, token: j.token });
  check((await list("seven")).lobbies.length === 1, "they leave: a free place, back in the list");
  r = await ask(P, "public", { code: h7.code, token: h7.token, on: false });
  check(r.on === false && (await list("seven")).lobbies.length === 0, "private: off the list at once", r);
  r = await ask(P, "join", { lobby: id7, me: me(), proto: 36 }, from2());
  check(r.error === "gone", "...and an id somebody still has on their screen is worth nothing", r);
  s = await ask(P, "sync", { code: h7.code, token: h7.token });
  check(!("public" in s), "...the host's answers are as before", s);
  r = await ask(P, "public", { code: h7.code, token: h7.token, on: true, name: "Seven" });
  e = (await list("seven")).lobbies[0];
  check(e && e.id !== id7 && e.place === "", "public again: another id", e);
  await bye(h7);
  check((await list("seven")).lobbies.length === 0, "the host closes the lobby: off the list");
  const h8 = await open({ name: "Eight" }), h9 = await open({ name: "Nine" });
  for (let i = 0; i < 14; i++) await sleep(500), await ask(P, "sync", { code: h8.code, token: h8.token });
  r = await list();
  check(r.lobbies.some((x) => x.name === "Eight") && !r.lobbies.some((x) => x.name === "Nine"), "a host nobody has heard of for a while is off it, one who still asks stays", r);

  console.log("what's in it");
  r = await open({ name: "<size=900>Ann</size>\u0007 \u202eB\u00e9\u{1f600}" + "x".repeat(60), place: "Hub\n<b>" });
  e = (await list("ann")).lobbies[0];
  check(e && e.name.length <= 20 && !/[<>=\/]/.test(e.name) && /^[\x20-\x7e]+$/.test(e.name) && e.place === "Hubb", "a name is cut and cleaned", e);
  await bye(r);
  r = [];
  for (const n of ["fuck you", "F.U.C.K", "xX_n1gg3r_Xx", "", "   ", "\u{1f600}", 5]) { const o = await open({ name: n }); r.push((await list("player")).lobbies[0]?.name); await bye(o); }
  check(r.every((x) => x === "Player"), "an insult, or nothing: \"Player\"", r);
  r = [];
  for (const n of ["Classic Bass", "Niger", "Hancock", "O'Neil-2"]) { const o = await open({ name: n }); r.push((await list(n)).lobbies[0]?.name); await bye(o); }
  check(r.join() === "Classic Bass,Niger,Hancock,O'Neil-2", "...names that only contain something aren't", r);
  const many2 = [await open({ name: "Page A" }), await open({ name: "Page B" }), await open({ name: "Page C" }), await open({ name: "Page D" }), await open({ name: "Page Old" }, { proto: 35, version: "0.40.0" })];
  r = [await list("page"), await list("PAGE", 1), await list("page", 2)];
  check(r[0].lobbies.length === 3 && r[0].more && r[1].lobbies.length === 2 && !r[1].more && r[2].lobbies.length === 0, "page by page", r);
  check(new Set(r.flatMap((x) => x.lobbies.map((y) => y.id))).size === 5 && r[1].lobbies[1].name === "Page Old" && r[1].lobbies[1].fits === false && r[0].lobbies[0].fits, "another version comes last, and says it doesn't fit", r[1]);
  r = await ask(P, "join", { lobby: r[1].lobbies[1].id, me: me(), proto: 36 }, from2());
  check(r.error === "version" && r.theirs === "0.40.0", "...and can't be joined", r);
  for (const x of many2) await bye(x);

  console.log("too much of it, no detour, garbage");
  const one = from2(), o4 = [];
  for (let i = 0; i < 4; i++) o4.push(await open({ name: "Same" }, {}, one));
  check(o4.slice(0, 3).every((x) => x.p.on) && o4[3].p.error === "wait", "three lobbies in the list for one home", o4.map((x) => x.p));
  s = await ask(P, "sync", { code: o4[3].code, token: o4[3].token });
  check(s.status === 200 && !("public" in s), "...the fourth stays private", s);
  for (const x of o4) await bye(x);
  r = [];
  for (let i = 0; i < 40; i++) r.push((await ask(P, "lobbies", { proto: 36 }, "203.0.113.250")).status);
  check(r.filter((x) => x === 200).length === 30 && r[39] === 429, "looking thirty times a minute, then: wait", r);
  const h10 = await open({ name: "Ten", }, { players: 4 }), id10 = (await list("ten")).lobbies[0].id;
  r = [];
  for (let i = 0; i < 14; i++) { const x = await ask(P, "join", { lobby: id10, me: me(), proto: 36 }, "203.0.113.251"); r.push(x); if (x.token) await ask(P, "leave", { room: x.room, token: x.token }, "203.0.113.251"); }
  check(r.slice(0, 12).every((x) => x.status === 200) && r.slice(12).every((x) => x.error === "detour"), "twelve times a day from the list for one home: each is a login for the detour", r.slice(10));
  s = await ask(P, "sync", { code: h10.code, token: h10.token });
  check(s.seats.length === 0, "...and who gets no login keeps no seat", s);
  used = 500e9;
  await sleep(2500);
  r = [await list(), await ask(P, "join", { lobby: id10, me: me(), proto: 36 }, from2()), (await open({ name: "Eleven" })).p];
  check(r.every((x) => x.status === 503 && x.error === "detour"), "the month's detour is used up: no public lobbies, and it says why", r);
  r = await ask(P, "public", { code: h10.code, token: h10.token, on: false });
  check(r.on === false, "...going private always works", r);
  used = 0;
  await sleep(2500);
  h = await ask(A, "host", H, "203.0.113.75");
  r = [await ask(A, "lobbies", { proto: 36 }), await ask(A, "public", { code: h.code, token: h.token, on: true, name: "A" })];
  check(r.every((x) => x.error === "detour"), "a server that has no detour for everybody: the same", r);
  h = await open({ name: "Good" });
  r = [];
  const T = { code: h.code, token: h.token };
  for (const x of [{}, { ...T }, { ...T, on: 1 }, { ...T, on: true, players: 9 }, { ...T, on: true, players: "2" }, { ...T, token: me(), on: true }, { ...T, code: "ZZZZZZ", on: true }, { room: "x", token: h.token, on: true }, { room: "0".repeat(64), token: h.token, on: true }]) r.push(await ask(P, "public", x, "203.0.113.252"));
  for (const x of [{}, { proto: "36" }, { proto: 36, page: -1 }, { proto: 36, page: 1.5 }, { proto: 36, page: 1e9 }, { proto: 36, find: 5 }, { proto: 36, find: "a".repeat(999) }]) r.push(await ask(P, "lobbies", x, "203.0.113.252"));
  for (const x of [{ lobby: "x" }, { lobby: 5 }, { lobby: "0".repeat(24) }, { room: "0".repeat(64) }, { room: 5 }, { room: null }]) r.push(await ask(P, "join", { me: me(), proto: 36, ...x }, "203.0.113.252"));
  check(r.every((x) => x.status >= 400 && x.status < 500 && x.error), `${r.length} kinds of garbage: each refused`, r.filter((x) => !(x.status >= 400 && x.status < 500)));
  check((await list("good")).lobbies.length === 1, "...and the list is still fine");

  console.log("what it writes down");
  check(!/203\.0\.113|198\.51\.100|2001:db8/.test(out), "no address in its log");
  check(!out.includes(KEY) && !out.includes(USAGE) && !out.includes(GROUP) && !out.includes(h.code) && !out.includes(h.token), "no key, code or token in its log");
}
try {
  await main();
} catch (e) {
  bad++;
  console.log("  FAIL it stopped:", e);
} finally {
  for (const p of procs) {
    try { process.platform === "win32" ? execFileSync("taskkill", ["/T", "/F", "/PID", String(p.pid)], { stdio: "ignore" }) : p.kill(); } catch {}
  }
  turn.close();
  await sleep(500);
  for (const d of dirs) try { rmSync(d, { recursive: true, force: true, maxRetries: 5 }); } catch {}
}
console.log(`${good} ok, ${bad} wrong`);
if (bad && process.env.SHOW) console.log(out.slice(-3000));
process.exit(bad ? 1 : 0);
