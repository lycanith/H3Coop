"""A pretend meeting point for meet_test: what server/src/index.js answers, without Cloudflare. It can also be told to
misbehave: POST /ctl {"down": true} (closes at once), {"html": true}, {"tries": n}, {"make": {...}} (a room of another
version, or a full one), {"kill": true} (all rooms gone), {"stats": true}, {"old": true} (as before 0.49: no list), {"nodetour": true},
{"rows": [...]} (the list says this). Usage: meetpoint.py PORT [TURNPORT]: the detour, on this PC"""
import hashlib, json, re, secrets, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

L = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
rooms, ctl, asked, lock = {}, {}, {}, threading.Lock()

def code_of(s):
    s = re.sub(r"[\s-]", "", str(s).upper()).replace("I", "1").replace("L", "1").replace("O", "0")
    return s if len(s) == 6 and all(c in L for c in s) else None

def host(b):
    if not re.fullmatch(r"[0-9.]{1,16}", b.get("version", "")) or b.get("players") not in (2, 3, 4) or not isinstance(b.get("proto"), int):
        return {"error": "bad"}
    code = "".join(secrets.choice(L) for _ in range(6))
    life = ctl.get("life", 600)
    rooms[code] = {"token": secrets.token_hex(16), "proto": b["proto"], "version": b["version"], "max": b["players"], "seats": {}, "tries": 0, "until": time.time() + life, "seen": time.time()}
    return {"code": code, "token": rooms[code]["token"], "open": life, "wait": 1}

TURN = {"host": "127.0.0.1", "ports": [int(sys.argv[2])], "user": "u", "pass": "p"} if len(sys.argv) > 2 else None
name_of = lambda code: hashlib.sha256(code.encode()).hexdigest()  # the room's own name

def find(b):
    if "room" in b:
        return next((c for c in rooms if name_of(c) == b["room"]), None)
    return code_of(b.get("code"))

def only_detour(ice):
    return "".join(re.sub(r"( typ relay).*", r"\1 raddr 0.0.0.0 rport 0", x) + "\r\n" for x in ice.split("\r\n") if x and (not x.startswith("a=candidate") or " typ relay" in x))

def public(b):
    r = rooms.get(find(b))
    if not r or r["token"] != b.get("token"):
        return {"error": "gone"}
    if b["on"] and ctl.get("nodetour"):
        return {"error": "detour"}
    r["list"] = {"id": (r.get("list") or {}).get("id") or secrets.token_hex(12), "name": b["name"], "place": b["place"], "storage": b["storage"], "most": min(b["players"], r["max"])} if b["on"] else None
    return {"on": b["on"]}

def lobbies(b):
    if ctl.get("nodetour"):
        return {"error": "detour"}
    if ctl.get("tries"):
        return {"error": "wait", "seconds": ctl["tries"]}
    l = ctl.get("rows") or [{**r["list"], "version": r["version"], "fits": r["proto"] == b["proto"], "in": 1 + len(r["seats"])}
                            for r in rooms.values() if r.get("list") and len(r["seats"]) + 1 < r["list"]["most"] and b["find"].lower() in r["list"]["name"].lower()]
    return {"lobbies": l[b["page"] * 6:b["page"] * 6 + 6], "more": len(l) > b["page"] * 6 + 6, "page": b["page"]}

def join(b):
    if ctl.get("tries"):
        return {"error": "wait", "seconds": ctl["tries"]}
    if not re.fullmatch(r"[0-9a-f]{32}", b.get("me", "")):
        return {"error": "bad"}
    listed = "lobby" in b
    code = next((c for c, r in rooms.items() if (r.get("list") or {}).get("id") == b["lobby"]), None) if listed else find(b)
    r = rooms.get(code)
    if not r:
        return {"error": "gone" if listed or "room" in b else "code"}
    if b["me"] in r.get("away", []):
        return {"error": "away"}
    seat = next((k for k, s in r["seats"].items() if s["me"] == b["me"]), None)
    if not seat and "room" in b:
        return {"error": "gone"}
    if not seat and time.time() > r["until"]:
        return {"error": "code"}
    if r["proto"] != b["proto"]:
        return {"error": "version", "theirs": r["version"]}
    seat = seat or next((str(n) for n in range(1, r["max"]) if str(n) not in r["seats"]), None)
    if not seat:
        return {"error": "full"}
    was = r["seats"].get(seat)
    s = r["seats"][seat] = {"me": b["me"], "token": secrets.token_hex(16), "secret": secrets.token_hex(32), "n": 0, "join": None, "host": None, "list": listed or bool(was and was["list"])}
    if s["list"]:
        return {"seat": int(seat), "token": s["token"], "secret": s["secret"], "turn": TURN, "wait": 1, "room": name_of(code), "detour": True}
    return {"seat": int(seat), "token": s["token"], "secret": s["secret"], "turn": None, "wait": 1, **({"group": "wrong"} if b.get("group") else {})}

ufrag = lambda i: re.search(r"a=ice-ufrag:(\S+)", i).group(1)

def sync(b):
    code = find(b)
    r = rooms.get(code)
    if not r:
        return {"error": "gone"}
    ice = b.get("ice")
    if b.get("token") == r["token"]:
        if not r["seats"] and time.time() > r["until"]:
            del rooms[code]
            return {"error": "gone"}
        r["seen"] = time.time()
        for k, a in (ice or {}).items():
            s = r["seats"].get(k)
            if s and s["join"] and a["n"] == s["n"]:
                s["host"] = only_detour(a["ice"]) if s["list"] else a["ice"]
        return {"seats": [{"seat": int(k), "secret": s["secret"], "turn": TURN if s["list"] else None, "ice": s["join"], "n": s["n"], **({"detour": True} if s["list"] else {})} for k, s in r["seats"].items()],
                "open": max(0, int(r["until"] - time.time())), "wait": 1, **({"public": True, "wait": 4} if r.get("list") else {})}
    for k, s in r["seats"].items():
        if s["token"] == b.get("token"):
            if ice is not None and not isinstance(ice, str):
                return {"error": "bad"}
            if ice and not (s["join"] and ufrag(ice) == ufrag(s["join"])):
                ice = only_detour(ice) if s["list"] else ice
                r["tries"] += 1
                s.update(n=r["tries"], join=ice, host=None)
            return {"seat": int(k), "secret": s["secret"], "turn": TURN if s["list"] else None, "ice": s["host"], "n": s["n"], "mine": bool(s["join"]), "host": round(time.time() - r["seen"]) + ctl.get("hostage", 0), "wait": 1}
    return {"error": "gone"}

def leave(b):
    code = find(b)
    r = rooms.get(code)
    if r and b.get("token") == r["token"] and b.get("seat"):
        s = r["seats"].pop(str(b["seat"]), None)
        if s and not b.get("may") and not ctl.get("old"):
            r.setdefault("away", []).append(s["me"])
        return {}
    if r and b.get("token") == r["token"]:
        del rooms[code]
        return {}
    for k in list(r["seats"]) if r else []:
        if r["seats"][k]["token"] == b.get("token"):
            del r["seats"][k]
            return {}
    return {"error": "gone"}

class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_POST(self):
        b = json.loads(self.rfile.read(int(self.headers.get("content-length", 0))) or b"{}")
        what = self.path.rsplit("/", 1)[-1]
        with lock:
            if what == "ctl":
                a = {}
                if "make" in b:
                    a = host({"proto": 1, "version": "0.1.2", "players": 2, **b["make"]})
                    if b.get("fill"):
                        join({"code": a["code"], "me": "ab" * 16, "proto": rooms[a["code"]]["proto"]})
                elif b.get("take"):
                    a = join({"lobby": next(r["list"]["id"] for r in rooms.values() if r.get("list")), "me": "cd" * 16, "proto": next(iter(rooms.values()))["proto"]})
                elif b.get("kill"):
                    rooms.clear()
                elif b.get("stats"):
                    a = {**asked, "rooms": len(rooms), "seats": sum(len(r["seats"]) for r in rooms.values()), "public": sum(bool(r.get("list")) for r in rooms.values())}
                else:
                    ctl.update(b)
                return self.say(json.dumps(a), 200)
            if ctl.get("down"):
                return self.connection.close()
            if self.headers.get("User-Agent", "").split("/")[0] != "H3Coop" or self.headers.get("Content-Type") != "application/json":
                return self.say("error code: 1010", 403)
            if ctl.get("html"):
                return self.say("<html>Please log in to the hotel's Wi-Fi</html>", 200)
            asked[what] = asked.get(what, 0) + 1
            if what in ("public", "lobbies") and ctl.get("old"):
                return self.say(json.dumps({"error": "bad"}), 400)
            a = {"public": public, "lobbies": lobbies, "host": host, "join": join, "sync": sync, "leave": leave}[what](b)
        self.say(json.dumps(a), 200 if "error" not in a else {"wait": 429, "code": 404, "gone": 410}.get(a["error"], 409))

    def say(self, t, status):
        self.send_response(status)
        self.send_header("content-length", str(len(t)))
        self.end_headers()
        self.wfile.write(t.encode())

ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()
