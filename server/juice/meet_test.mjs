// Two games' sides find each other through the meeting point and libjuice
import { spawn, execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";

const server = dirname(dirname(fileURLToPath(import.meta.url))), PORT = 8921;
const env = { ...process.env, MSYS_NO_PATHCONV: "1", WRANGLER_SEND_METRICS: "false", CI: "1" };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const PEER = "$HOME/h3coop-juice/linux/peer", ip = "10.77.9.1";
const nets = (what) => execFileSync("wsl", ["bash", "juice/nets.sh", what], { env, cwd: server });
const peer = (home, ...a) => { // (home: in which closed-off network, 0: outside)
  const p = spawn("wsl", ["bash", "-c", `exec ${home ? `ip netns exec h3home${home} ` : ""}${PEER} ${a.join(" ")}`], { env });
  const lines = createInterface({ input: p.stdout })[Symbol.asyncIterator]();
  p.stderr.on("data", (d) => process.stderr.write(d));
  return { say: (s) => p.stdin.write(s + "\n"), end: () => p.stdin.end(), hear: async () => (await lines.next()).value ?? "" };
};

const turnApi = createServer((q, a) => a.writeHead(201).end(JSON.stringify({ iceServers: [{ urls: [`turn:${ip}:34780?transport=udp`], username: "madeup", credential: "madeup2" }] })));
await new Promise((r) => turnApi.listen(0, "127.0.0.1", r));
nets("up");
const turn = peer(0, "turn", 34780, "madeup", "madeup2", ip), dir = mkdtempSync(join(tmpdir(), "h3juice"));
console.log((await turn.hear()) === "TURN" ? "the test's own TURN server runs" : "no TURN server");
const w = spawn(process.execPath, [join(server, "node_modules/wrangler/bin/wrangler.js"), "dev", "--local", "--ip", "127.0.0.1", "--port", PORT, "--persist-to", dir, "--show-interactive-dev-session=false",
  ...["GROUP_KEY:made-up-group-key-long-enough", "TURN_KEY_ID:i", "TURN_KEY_TOKEN:t", `TURN_API:http://127.0.0.1:${turnApi.address().port}`].flatMap((x) => ["--var", x])], { cwd: server, env, stdio: "ignore" });
const ask = async (path, body) => (await fetch(`http://127.0.0.1:${PORT}/v1/${path}`, { method: "POST", body: JSON.stringify({ group: "made-up-group-key-long-enough", ...body }) })).json();
for (let i = 0; i < 120; i++) { try { await ask("ping", {}); break; } catch { await sleep(250); } }
const plain = (l) => l.slice(4).replaceAll("||", "\r\n").replaceAll("|", "\r\n"), wire = (s) => "ICE " + s.replaceAll("\r\n", "|");

let bad = 0;
async function game(homes, detour) {
  const h = await ask("host", { proto: 36, version: "0.41.0" });
  const j = await ask("join", { code: h.code, me: "ab".repeat(16), proto: 36 });
  const t = detour ? [j.turn.host, j.turn.ports[0], j.turn.user, j.turn.pass] : ["-", 0, "-", "-"];
  const J = peer(homes[0], "joiner", "-", ...t), O = peer(homes[1], "host", "-", ...t);
  await ask("sync", { code: h.code, token: j.token, ice: plain(await J.hear()) });
  const seat = (await ask("sync", { code: h.code, token: h.token })).seats[0];
  O.say(wire(seat.ice));
  await ask("sync", { code: h.code, token: h.token, ice: { 1: { n: seat.n, ice: plain(await O.hear()) } } });
  J.say(wire((await ask("sync", { code: h.code, token: j.token })).ice));
  return Promise.all([J.hear(), O.hear()]);
}
const [direct, relay, none] = await Promise.all([game([1, 1], true), game([1, 2], true), game([1, 2], false)]);
const show = (what, r, ok) => { console.log(`${ok ? "ok  " : "FAIL"} ${what}\n       joiner: ${r[0]}\n       host:   ${r[1]}`); bad += !ok; };
const all = (r) => r.every((x) => / got 300 bad 0 refused 0 /.test(x));
show("both in the same home: directly, everything arrives, unchanged", direct, all(direct) && direct.every((x) => !/relay/.test(x)));
show("two homes that let nothing in: by the detour, everything arrives, unchanged", relay, all(relay) && relay.some((x) => /way relay|\/relay/.test(x)));
show("the same without a detour: no connection, and it says so", none, none.every((x) => /^FAILED/.test(x)));
turn.end();
nets("down");
turnApi.close();
try { process.platform === "win32" ? execFileSync("taskkill", ["/T", "/F", "/PID", String(w.pid)], { stdio: "ignore" }) : w.kill(); } catch {}
await sleep(400);
try { rmSync(dir, { recursive: true, force: true, maxRetries: 5 }); } catch {}
process.exit(bad ? 1 : 0);
