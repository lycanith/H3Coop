// The meeting point as it runs at Cloudflare: does all of it work there?
import { spawn, execFileSync } from "node:child_process";
import { createInterface } from "node:readline";

const [url, detour] = process.argv.slice(2);
if (!/^(https:\/\/[a-z0-9.-]+|http:\/\/127\.0\.0\.1:\d+)\/?$/.test(url ?? "")) { console.log("node online_test.mjs https://h3coop-meet.NAME.workers.dev [detour]"); process.exit(2); }
const typed = () => new Promise((done) => {
  if (!process.stdin.isTTY) return createInterface({ input: process.stdin }).once("line", (l) => done(l.trim()));
  process.stdout.write("The group's password (it isn't shown): ");
  let s = "";
  process.stdin.setRawMode(true).setEncoding("utf8").on("data", function take(d) {
    for (const c of d) {
      if (c === "\u0003") process.exit(1);
      if (c === "\r" || c === "\n") { process.stdin.setRawMode(false).off("data", take).pause(); console.log(); return done(s.trim()); }
      s = c === "\b" || c === "\u007f" ? s.slice(0, -1) : s + c;
    }
  });
});
const group = detour && detour !== "open" && detour !== "public" ? await typed() : undefined;

let bad = 0;
const check = (ok, what, more = "") => { console.log(`${ok ? "ok   " : "WRONG"} ${what}${ok ? "" : " " + more}`); bad += !ok; };
const ask = async (path, body = {}) => {
  const r = await fetch(`${url.replace(/\/$/, "")}/v1/${path}`, { method: "POST", headers: { "Content-Type": "application/json", "User-Agent": "H3Coop/0.42" }, body: JSON.stringify(body), signal: AbortSignal.timeout(10000) });
  const text = await r.text();
  try { return { status: r.status, ...JSON.parse(text) }; } catch { return { status: r.status, error: "no JSON: " + (/error code: \d+/.exec(text)?.[0] ?? "a web page") }; }
};
const why = (r) => `(${r.status} ${r.error ?? ""})`;
const me = () => [...crypto.getRandomValues(new Uint8Array(16))].map((x) => x.toString(16).padStart(2, "0")).join("");

let r;
for (let i = 0; i < 12; i++) { // (a new address takes a moment until everybody knows it)
  r = await ask("ping").catch((e) => ({ status: 0, error: e.cause?.code ?? e.name }));
  if (r.status === 200) break;
  await new Promise((d) => setTimeout(d, 5000));
}
check(r.status === 200, "it's there and answers over HTTPS", why(r));
if (r.status !== 200) process.exit(1);

if (detour === "public") { // public lobbies (0.49): a host, somebody from the list. In the list for a few seconds, for a version nobody has
  const h = await ask("host", { proto: 1, version: "0.0.1", players: 2 }), host = (path, b) => ask(path, { code: h.code, token: h.token, ...b });
  check(h.status === 200 && h.code, "a room opens", why(h));
  r = await host("public", { on: true, name: "Test lobby", place: "Nowhere", storage: false, players: 2 });
  check(r.on === true, "it goes into the list", why(r));
  r = await ask("lobbies", { proto: 1, find: "test lob" });
  const row = r.lobbies?.find((l) => l.name === "Test lobby");
  check(row?.fits && row.place === "Nowhere" && row.storage === false && row.in === 1 && row.most === 2, "it's found by a part of its name", why(r));
  check(!JSON.stringify(r).includes(h.code) && !JSON.stringify(r).includes(h.token), "its code isn't in there");
  const who = me(), j = await ask("join", { lobby: row?.id ?? "", me: who, proto: 1 });
  check(j.status === 200 && j.detour === true && !!j.turn && !JSON.stringify(j).includes(h.code), "joined from the list: a login for the detour, and no code", why(j));
  const ice = ["a=ice-ufrag:abcd", "a=ice-pwd:abcdefghijklmnopqrstuv", "a=candidate:1 1 UDP 2122317823 192.0.2.7 40000 typ host", "a=candidate:2 1 UDP 1686109951 192.0.2.8 40000 typ srflx raddr 192.0.2.7 rport 40000", "a=candidate:3 1 UDP 1000 198.51.100.9 41000 typ relay raddr 192.0.2.8 rport 40000"].join("\r\n") + "\r\n";
  await ask("sync", { room: j.room, token: j.token, ice });
  r = await host("sync", {});
  const told = JSON.stringify(r);
  check(told.includes("198.51.100.9") && !told.includes("192.0.2."), "the host is told the detour's address only, not the joiner's own", why(r));
  r = await ask("lobbies", { proto: 1, find: "test lob" });
  check(r.lobbies?.length === 0, "full: not in the list", why(r));
  r = await host("leave", { seat: j.seat });
  r = await ask("lobbies", { proto: 1, find: "test lob" });
  check(r.lobbies?.length === 1, "sent away: in the list again", why(r));
  r = await ask("join", { lobby: r.lobbies?.[0]?.id ?? "", me: who, proto: 1 });
  check(r.error === "away", "...but not for who was sent away", why(r));
  r = await host("public", { on: false });
  check(r.on === false && (await ask("lobbies", { proto: 1, find: "test lob" })).lobbies?.length === 0, "private again: off the list", why(r));
  await host("leave", {});
  console.log(bad ? `${bad} wrong` : "all right");
  process.exit(bad ? 1 : 0);
}

const H = { proto: 36, version: "0.41.0", players: 2 };
let h = await ask("host", H);
check(h.status === 200 && h.code, "a room opens", why(h));
r = await ask("join", { code: "000000", me: me(), proto: 36 });
check(r.error === "code", "a wrong code is refused", why(r));
r = await ask("join", { code: h.code, me: me(), proto: 35 });
check(r.error === "version", "another version is told so", why(r));
let j = await ask("join", { code: h.code, me: me(), proto: 36, group });
check(j.status === 200 && j.secret?.length === 64, "the right code gets in", why(j));
r = await ask("join", { code: h.code, me: me(), proto: 36 });
check(r.error === "full", "a third one is told it's full", why(r));
if (detour === "open") check(!!j.turn, "nobody's password: a login for the detour all the same", "(no login: are USAGE_TOKEN and ACCOUNT_ID in, is there some of OPEN_GB left, or was it too often today from here?)");
else if (group === undefined) console.log(`     without the group's password: ${j.turn ? "a login for the detour (it's open for everybody)" : "no login for the detour"}`);
else check(!!j.turn && j.group !== "wrong", "the group's password gets a login for the detour", j.group === "wrong" ? "(the password doesn't fit)" : "(no login: are all three keys in, and is the TURN key right?)");

let wsl = false;
try { execFileSync("wsl", ["bash", "-c", "test -x $HOME/h3coop-juice/linux/peer"], { stdio: "ignore" }); wsl = true; } catch {}
if (!wsl) console.log("     (no libjuice test program here: connecting isn't tried)");
else {
  const peer = (...a) => {
    const p = spawn("wsl", ["bash", "-c", `exec $HOME/h3coop-juice/linux/peer ${a.map((x) => `'${String(x).replaceAll("'", "")}'`).join(" ")}`], { env: { ...process.env, MSYS_NO_PATHCONV: "1" } });
    const lines = createInterface({ input: p.stdout })[Symbol.asyncIterator]();
    return { say: (s) => p.stdin.write(s + "\n"), hear: async () => (await lines.next()).value ?? "" };
  };
  const only = (s) => detour !== "open" ? s : s.split("\r\n").filter((l) => !l.startsWith("a=candidate:") || / typ relay/.test(l)).join("\r\n"); // (open: no other way is told)
  const plain = (l) => l.slice(4).replaceAll("|", "\r\n"), wire = (s) => "ICE " + (s ?? "").replaceAll("\r\n", "|");
  const t = j.turn ? [j.turn.host, j.turn.ports[0], j.turn.user, j.turn.pass] : ["-", 0, "-", "-"];
  const J = peer("joiner", "stun.cloudflare.com", ...t), O = peer("host", "stun.cloudflare.com", ...t);
  const his = plain(await J.hear());
  check(/ typ srflx/.test(his), "Cloudflare's STUN tells this home's address");
  if (j.turn) check(/ typ relay/.test(his), "Cloudflare's TURN takes the login: the detour is open");
  r = await ask("sync", { code: h.code, token: j.token, ice: only(his) });
  const seat = (await ask("sync", { code: h.code, token: h.token })).seats?.[0];
  check(!!seat?.ice, "the host hears how to reach the joiner", why(r));
  O.say(wire(seat?.ice));
  await ask("sync", { code: h.code, token: h.token, ice: { 1: { n: seat?.n, ice: only(plain(await O.hear())) } } });
  r = await ask("sync", { code: h.code, token: j.token });
  check(!!r.ice, "the joiner hears the host's answer", why(r));
  J.say(wire(r.ice));
  const both = await Promise.all([J.hear(), O.hear()]);
  check(both.every((x) => / got 300 bad 0 refused 0 /.test(x)), "both connect, 300 packets each way arrive unchanged", both.map((x) => (/^(DONE connected \d+ got \d+ bad \d+ refused \d+ way [a-z/]+|FAILED after \d+ ms)/.exec(x)?.[0] ?? "no answer")).join(" | "));
}
r = await ask("leave", { code: h.code, token: h.token });
check(r.status === 200 && (await ask("sync", { code: h.code, token: j.token })).error === "gone", "the room closes", why(r));
console.log(bad ? `${bad} WRONG` : "all right");
process.exit(bad ? 1 : 0);
