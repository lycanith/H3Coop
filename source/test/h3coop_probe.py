#!/usr/bin/env python3
"""
H3Coop probe: a fake friend, for testing the mod alone (mod version 0.12.0, protocol 5).

It speaks the mod's network protocol and shows up in your game as a ghost.

    Ghost walking in a circle around you (your game in host mode, probe on the same PC):
        python source/test/h3coop_probe.py --connect 127.0.0.1

    ...holding an item (use a name your log printed after "you picked up"):
        python source/test/h3coop_probe.py --connect 127.0.0.1 --hold Item_Pistol_M1911

    ...wearing other gloves (use a name your log printed after "you now wear (gloveRight):"):
        python source/test/h3coop_probe.py --connect 127.0.0.1 --gloves Gloves_Leather

    Echo mode: the ghost is YOU, a couple of seconds late and standing to one side.
    It copies everything: your movement, fingers, gloves, what you hold, the sounds your
    items make, and every item you pick up or spawn: a real copy of it appears 1.5 m to
    the side and moves like yours. Grab that copy and it's yours, like taking an item from
    your friend (in echo mode that makes a spare: it's only for testing):
        python source/test/h3coop_probe.py --connect 127.0.0.1 --echo
        python source/test/h3coop_probe.py --connect 127.0.0.1 --echo --delay 1 --offset 0,0,2
        python source/test/h3coop_probe.py --connect 127.0.0.1 --echo --gloves Gloves_Leather

    Your game in join mode, probe pretending to be the host:
        python source/test/h3coop_probe.py --listen
        (add test_friend=join to the game's h3coop.cfg and restart it; for the other way, test_friend=host)
    Pretend the host is in a Facility run with a given seed:
        python source/test/h3coop_probe.py --listen --seed 424242

It also prints what your game is sending, a quick way to check the mod is alive.
"""
import argparse
import math
import socket
import struct
import time

import h3crypto  # the mod's encryption (net.inc), in plain Python

VERSION = 66
FMT = "<4sBBHII" + "7f" * 3 + "q" + ("B" + "104h") * 2 + "fI"  # must match StatePacket in h3coop.cpp
NO_FINGERS = [0] + [0] * 104  # count + 26 bones x 4
SIZE = struct.calcsize(FMT)

# ItemPacket: magic, seq, scene, 2 x slot, 9 x what they wear
ITEM_MAGIC = b"H3I4"
ITEM_FMT = "<4sII" + "III3f4f" * 2 + "9I"
ITEM_SIZE = struct.calcsize(ITEM_FMT)
ITEM_SLOT = 40
ITEM_GLOVE_OFFSET = 12 + 2 * ITEM_SLOT + 6 * 4
ECHO_FLIP = 0x40000000  # echoed shared items get other numbers than yours

# Event channel: the game only talks about shared items once it knows the friend's game, which it learns from these
EV_FMT = "<4sIIIIIB3x"
# Shared items: reliable message channel (netitems.inc), header + fragments
MSG_FMT = "<4sIIIIIB3x"
FRAG_FMT = "<IHBx"
POSE_HEADER = 24        # NetPosePacket (shareditems.inc): magic, session, level, seq, count, pad[3], at
POSE_ENTRY = 36         # id, epoch, parent, kind, flags, pad[2], 3f, 4h
NK_WORLD = 0            # (a pose relative to the world; the others are relative to a hand, a body, an item)
# message types (shareditems.inc, economy.inc)
NM_SPAWN, NM_STATE, NM_CLAIM, NM_GONE, NM_STATE_NOW, NM_ROUNDS, NM_WANT, NM_USED = range(1, 9)
EC_HELLO, EC_WANT, EC_NO = 32, 33, 34
PROBE_SESSION = 0x0B0B0B0B
WORLD_HEADER = 16
WORLD_ENTRY = 36

def fnv(s):
    h = 2166136261
    for b in s.encode("utf-8"):
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h

def shift_world(data, off):
    """The game's world-item packet with every item moved by `off`."""
    b = bytearray(data)
    count = b[12]
    for i in range(count):
        p = WORLD_HEADER + i * WORLD_ENTRY + 16
        if p + 12 > len(b):
            break
        x, y, z = struct.unpack_from("<3f", b, p)
        struct.pack_into("<3f", b, p, x + off[0], y + off[1], z + off[2])
    return bytes(b)

def item_packet(seq, scene, hold_hash, gloves_hash):
    slot_empty = (0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0)
    # the held item sits 10 cm in front of the right wrist
    slot_hold = (hold_hash, hold_hash, 0, 0.0, 0.0, 0.10, 0.0, 0.0, 0.0, 1.0) if hold_hash else slot_empty
    wear = [0] * 6 + [gloves_hash, gloves_hash, 0]
    return struct.pack(ITEM_FMT, ITEM_MAGIC, seq, scene, *slot_empty, *slot_hold, *wear)

def flip(b, at):
    """The other number an echoed item goes by (0 = none stays none)."""
    v = struct.unpack_from("<I", b, at)[0]
    if v:
        struct.pack_into("<I", b, at, v ^ ECHO_FLIP)

def move(b, at, off):
    x, y, z = struct.unpack_from("<3f", b, at)
    struct.pack_into("<3f", b, at, x + off[0], y + off[1], z + off[2])

class MsgEcho:
    """Speaks the game's shared-item channel: receives your game's item messages and sends
    them back as the fake friend's, renumbered and moved aside."""

    def __init__(self, off):
        self.off = off
        self.in_session = self.in_epoch = self.applied = 0
        self.early = {}
        self.assembling = b""
        self.need_ack = False
        self.out = []  # [fseq, flags, data, last_sent]
        self.next_fseq = 1
        self.epoch = 1
        self.delayed = []  # (time, message)
        self.items = set()
        self.last = {}  # item -> the newest full description of it, as sent
        self.last_send = 0.0

    def on_packet(self, data, now, delay):
        if len(data) < 28:
            return
        _, session, epoch, ack_s, ack_e, ack, count = struct.unpack_from(MSG_FMT, data)
        if (session, epoch) != (self.in_session, self.in_epoch):
            self.in_session, self.in_epoch, self.applied = session, epoch, 0
            self.early.clear()
            self.assembling = b""
        if ack_s == PROBE_SESSION and ack_e == self.epoch:
            self.out = [f for f in self.out if f[0] > ack]
        o = 28
        for _ in range(count):
            if o + 8 > len(data):
                return
            fseq, ln, flags = struct.unpack_from(FRAG_FMT, data, o)
            o += 8
            piece = data[o:o + ln]
            o += ln
            if fseq <= self.applied:
                continue
            self.early[fseq] = (flags, piece)
            while self.applied + 1 in self.early:
                self.applied += 1
                fl, pc = self.early.pop(self.applied)
                if fl & 1:
                    self.assembling = b""
                self.assembling += pc
                if fl & 2:
                    self.delayed.append((now + delay, self.assembling))
                    self.assembling = b""
        self.need_ack = True

    def transform(self, m):
        if m and m[0] >= EC_HELLO:  # the shared save: the echo has none
            return bytes([EC_NO]) if m[0] == EC_HELLO else None
        if len(m) < 13:
            return None
        typ, iid = struct.unpack_from("<BI", m)
        if typ == NM_WANT:  # the game lost its copy of one of the echo's items
            return self.last.get(iid)
        if typ == NM_USED:
            self.last.pop(iid, None)
            self.items.discard(iid)
            return struct.pack("<BIII", NM_GONE, iid, 0x7FFFFFFF, 0)
        if typ == NM_CLAIM or typ > NM_USED:  # your game took one of the echo's items: nothing to send back
            return None
        b = bytearray(m)
        flip(b, 1)
        iid ^= ECHO_FLIP
        if typ in (NM_SPAWN, NM_STATE, NM_STATE_NOW):
            if len(b) < 114:
                return None
            move(b, 17, self.off)
            move(b, 45, self.off)
            if b[73] == NK_WORLD:
                move(b, 79, self.off)
            flip(b, 75)
            b[107] = 0  # never level or enemy loot: the echo's things are yours, there's no twin to replace
            struct.pack_into("<IB", b, 108, 0, 0)
            for k in range(b[113]):
                flip(b, 114 + k * 8)
            if typ == NM_SPAWN and iid not in self.items:
                self.items.add(iid)
                print(f"echo: your item {iid ^ ECHO_FLIP:08x} comes back as a copy ({len(m)} bytes)")
            spawn = bytes([NM_SPAWN]) + bytes(b[1:])
            if typ == NM_SPAWN or iid in self.last:
                self.last[iid] = spawn
        if typ == NM_GONE:
            self.items.discard(iid)
            self.last.pop(iid, None)
        return bytes(b)

    def queue(self, msg):
        o = 0
        while True:
            piece = msg[o:o + 1000]
            flags = (1 if o == 0 else 0) | (2 if o + len(piece) >= len(msg) else 0)
            self.out.append([self.next_fseq, flags, piece, 0.0])
            self.next_fseq += 1
            o += len(piece)
            if o >= len(msg):
                break

    def pump(self, sock, peer, now):
        while self.delayed and self.delayed[0][0] <= now:
            m = self.transform(self.delayed.pop(0)[1])
            if m:
                self.queue(m)
        frags = []
        size = 28
        for f in self.out[:64]:
            if now - f[3] < 0.25:
                continue
            if size + 8 + len(f[2]) > 1200:
                break
            frags.append(f)
            size += 8 + len(f[2])
            f[3] = now
        if not frags and not self.need_ack and now - self.last_send < 1.0:
            return
        pkt = struct.pack(MSG_FMT, b"H3M1", PROBE_SESSION, self.epoch, self.in_session, self.in_epoch,
                          self.applied, len(frags))
        for f in frags:
            pkt += struct.pack(FRAG_FMT, f[0], len(f[2]), f[1]) + f[2]
        sock.sendto(pkt, peer)
        self.need_ack = False
        self.last_send = now

def echo_poses(data, off):
    """Your game's shared-item positions, as the echo's (renumbered, moved aside)."""
    if len(data) < POSE_HEADER:
        return None
    b = bytearray(data)
    struct.pack_into("<I", b, 4, PROBE_SESSION)
    for i in range(b[16]):
        p = POSE_HEADER + i * POSE_ENTRY
        if p + POSE_ENTRY > len(b):
            break
        flip(b, p)
        flip(b, p + 8)
        if b[p + 12] == NK_WORLD:
            move(b, p + 16, off)
    return bytes(b)

def echo_parts(data):
    """Moving parts (slides, hammers...) and rounds of an item you hold, as the echo's copy's."""
    if len(data) < 28:
        return None
    b = bytearray(data)
    struct.pack_into("<I", b, 4, PROBE_SESSION)
    flip(b, 16)
    return bytes(b)

def echo_fx(data, off):
    """Shots, sounds and casings (fx.inc), as the echo's."""
    if len(data) < 16:
        return None
    b = bytearray(data)
    struct.pack_into("<I", b, 4, PROBE_SESSION)
    o = 16
    for _ in range(b[12]):
        if o + 6 > len(b):
            break
        ln = struct.unpack_from("<H", b, o + 4)[0]
        o += 6
        if o + ln > len(b):
            break
        at = {1: 10, 2: 22, 3: 9}.get(b[o], 0)  # where the place is in a shot, a sound, a casing
        if at and ln >= at + 12:
            flip(b, o + 1)
            move(b, o + at, off)
        o += ln
    return bytes(b)

def main():
    ap = argparse.ArgumentParser()
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--connect", metavar="GAME_IP", help="act as the joining friend")
    g.add_argument("--listen", action="store_true", help="act as the host")
    ap.add_argument("--port", type=int, default=27777)
    ap.add_argument("--seed", type=int, help="host run seed to advertise (with --listen)")
    ap.add_argument("--echo", action="store_true", help="ghost copies you, delayed and moved aside")
    ap.add_argument("--delay", type=float, default=2.0, help="echo delay in seconds (default 2)")
    ap.add_argument("--offset", default="1.5,0,0", help="echo offset x,y,z in meters (default 1.5,0,0)")
    ap.add_argument("--hold", metavar="ITEM", help="ghost holds this item in its right hand (ItemDef name)")
    ap.add_argument("--gloves", metavar="GLOVES", help="ghost wears these gloves (glove name from your log)")
    a = ap.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setblocking(False)
    if a.listen:
        sock.bind(("127.0.0.1", a.port))
        sock = h3crypto.SecureSock(sock)
        peer = None
        role = 1
        print(f"listening on UDP {a.port}; the game needs test_friend=join in its h3coop.cfg")
    else:
        sock.bind(("0.0.0.0", 0))  # Windows needs a bound socket before recvfrom
        peer = (a.connect, a.port)
        sock = h3crypto.SecureSock(sock, connect=peer)
        role = 2
        print(f"sending to {a.connect}:{a.port}; the game needs test_friend=host in its h3coop.cfg")
    hold_hash = fnv(a.hold) if a.hold else 0
    gloves_hash = fnv(a.gloves) if a.gloves else 0
    if a.hold:
        print(f"ghost holds {a.hold} (type {hold_hash:08x}); your log says 'your friend is holding ...' when it shows")
    if a.gloves:
        print(f"ghost wears {a.gloves} ({gloves_hash:08x}); your log says \"your friend wears (gloveLeft): ...\" when it's on")

    seq = 0
    item_seq = 0
    scene = 0
    history = []  # (time, raw packet fields) for echo mode
    item_hist = []  # (time, bytes)
    world_hist = []  # (time, bytes)
    off = [float(v) for v in a.offset.split(",")]
    center = (0.0, 1.6, 0.0)
    last_print = 0.0
    state_sent = (None, 0.0)  # echo: (which of the game's packets, when)
    got = items_got = world_got = events_got = fx_got = 0
    world_items = {}  # id -> flags, from the game's world packets
    msgs_got = 0
    echo_msgs = MsgEcho(off)
    pose_hist = []  # (time, bytes)
    parts_hist = []  # (time, bytes): moving parts of held items
    fx_hist = []  # (time, bytes): shots, sounds, casings
    game_ev = [0, 0, 0]  # the game's event session, epoch, highest event seen
    last_ev = 0.0
    start = time.time()
    while True:
        while True:
            try:
                data, addr = sock.recvfrom(4096)
            except BlockingIOError:
                break
            except (ConnectionResetError, OSError) as e:
                # Windows reports "port unreachable" (no game listening yet) as an error
                if getattr(e, "winerror", None) in (10054, 10035) or isinstance(e, ConnectionResetError):
                    break
                raise
            now = time.time()
            magic = data[:4]
            if magic == ITEM_MAGIC:
                items_got += 1
                if len(data) == ITEM_SIZE and a.echo:
                    item_hist.append((now, data))
                continue
            if magic == b"H3M1":
                msgs_got += 1
                if a.echo:
                    echo_msgs.on_packet(data, now, a.delay)
                continue
            if magic == b"H3N2":
                if a.echo:
                    pose_hist.append((now, data))
                continue
            if magic == b"H3K2":
                if a.echo:
                    parts_hist.append((now, data))
                continue
            if magic == b"H3F1":
                fx_got += 1
                if a.echo:
                    fx_hist.append((now, data))
                continue
            if magic == b"H3E1" and len(data) >= 28:
                events_got += 1
                _, gs, ge, _, _, _, cnt = struct.unpack_from(EV_FMT, data)
                game_ev[0], game_ev[1] = gs, ge
                for k in range(min(cnt, 24)):  # acknowledge the game's events (seq is the first field)
                    if 28 + k * 32 + 4 <= len(data):
                        game_ev[2] = max(game_ev[2], struct.unpack_from("<I", data, 28 + k * 32)[0])
                continue
            if magic == b"H3W1":
                world_got += 1
                if len(data) >= WORLD_HEADER:
                    for i in range(data[12]):
                        p = WORLD_HEADER + i * WORLD_ENTRY
                        if p + WORLD_ENTRY <= len(data):
                            iid, flags = struct.unpack_from("<I", data, p)[0], data[p + 12]
                            if flags & 4:
                                world_items.pop(iid, None)
                            else:
                                world_items[iid] = flags
                if a.echo:
                    world_hist.append((now, data))
                continue
            if magic == b"H3P2":
                continue
            if magic in (b"H3I1", b"H3I2", b"H3I3"):
                print("game runs an older mod; this probe is for 0.12.0 or newer. Install the new APK.")
                continue
            if len(data) != SIZE:
                if len(data) >= 5 and magic == b"H3C1":
                    print(f"game sends protocol v{data[4]} ({len(data)} bytes); this probe speaks v{VERSION}. Update the probe or the mod.")
                continue
            f = struct.unpack(FMT, data)
            if f[0] != b"H3C1" or f[1] != VERSION:
                continue
            if a.listen:
                peer = addr
            got += 1
            scene = f[5]
            center = (f[6], f[7], f[8])  # their head position
            if a.echo:
                history.append((now, f))
            has_seed = f[3] & 1
            if now - last_print > 2:
                last_print = now
                held = sum(1 for fl in world_items.values() if fl & 1)
                print(f"game: role={'host' if f[2] == 1 else 'join'} scene={scene:#010x} "
                      f"head=({f[6]:.2f},{f[7]:.2f},{f[8]:.2f}) run_seed={f[27] if has_seed else '-'} | "
                      f"packets: state {got}, items {items_got}, item data {msgs_got}, events {events_got}, shots/sounds {fx_got}"
                      + (f" | echoed items: {len(echo_msgs.items)}" if a.echo else ""))
        t = time.time() - start
        if peer and a.echo:
            # replay the game's own packets from `delay` seconds ago, shifted by the offset
            cutoff = time.time() - a.delay
            while len(history) > 1 and history[1][0] <= cutoff:
                history.pop(0)
            if history and history[0][0] == state_sent[0] and time.time() - state_sent[1] < 0.1:
                pass  # that one went out already (the loop runs much faster than the game sends these)
            elif history and history[0][0] <= cutoff:
                state_sent = (history[0][0], time.time())
                f = list(history[0][1])
                for base in (6, 13, 20):  # head, left, right positions
                    f[base] += off[0]
                    f[base + 1] += off[1]
                    f[base + 2] += off[2]
                seq += 1
                f[2] = role
                f[3] = 0  # never advertise a run seed when echoing
                f[4] = seq
                f[5] = scene
                f[27] = 0
                sock.sendto(struct.pack(FMT, *f), peer)
            elif time.time() - state_sent[1] > 1 / 30:
                state_sent = (None, time.time())
                # nothing to echo yet
                seq += 1
                sock.sendto(struct.pack(FMT, b"H3C1", VERSION, role, 0, seq, 0, *([0.0] * 6 + [1.0]) * 3, 0,
                                        *NO_FINGERS, *NO_FINGERS, 0.0, 0), peer)
            # held items, gloves and item sounds: relative to the hands, so sent as they were
            while item_hist and item_hist[0][0] <= cutoff:
                pkt = bytearray(item_hist.pop(0)[1])
                for h in range(2):  # the echo holds its copies of your shared items
                    p = 12 + h * ITEM_SLOT + 8
                    nid = struct.unpack_from("<I", pkt, p)[0]
                    if nid:
                        struct.pack_into("<I", pkt, p, nid ^ ECHO_FLIP)
                if gloves_hash:
                    struct.pack_into("<II", pkt, ITEM_GLOVE_OFFSET, gloves_hash, gloves_hash)
                sock.sendto(bytes(pkt), peer)
            # items you spawned or dropped: moved aside like the ghost
            while world_hist and world_hist[0][0] <= cutoff:
                sock.sendto(shift_world(world_hist.pop(0)[1], off), peer)
            # shared items: copies of yours, renumbered, moving like yours
            echo_msgs.pump(sock, peer, time.time())
            while pose_hist and pose_hist[0][0] <= cutoff:
                pk = echo_poses(pose_hist.pop(0)[1], off)
                if pk:
                    sock.sendto(pk, peer)
            while parts_hist and parts_hist[0][0] <= cutoff:
                pk = echo_parts(parts_hist.pop(0)[1])
                if pk:
                    sock.sendto(pk, peer)
            while fx_hist and fx_hist[0][0] <= cutoff:
                pk = echo_fx(fx_hist.pop(0)[1], off)
                if pk:
                    sock.sendto(pk, peer)
            # say who we are on the event channel once a second (and acknowledge its events)
            if time.time() - last_ev > 1.0:
                last_ev = time.time()
                sock.sendto(struct.pack(EV_FMT, b"H3E1", PROBE_SESSION, 1, game_ev[0], game_ev[1], game_ev[2], 0), peer)
        elif peer:
            ang = t * 0.8
            hx, hy, hz = center[0] + 1.5 * math.cos(ang), center[1], center[2] + 1.5 * math.sin(ang)
            yaw = -ang - math.pi / 2  # face the middle of the circle
            q = (0.0, math.sin(yaw / 2), 0.0, math.cos(yaw / 2))
            wave = 0.25 * math.sin(t * 4)
            head = (hx, hy, hz) + q
            left = (hx - 0.3 * math.sin(ang), hy - 0.4 + wave, hz + 0.3 * math.cos(ang)) + q
            right = (hx + 0.3 * math.sin(ang), hy - 0.4 - wave, hz - 0.3 * math.cos(ang)) + q
            seq += 1
            flags = 1 if (a.listen and a.seed is not None) else 0
            pkt = struct.pack(FMT, b"H3C1", VERSION, role, flags, seq, scene, *head, *left, *right,
                              a.seed if flags else 0, *NO_FINGERS, *NO_FINGERS, 0.0, 0)
            sock.sendto(pkt, peer)
            if hold_hash or gloves_hash:
                item_seq += 1
                sock.sendto(item_packet(item_seq, scene, hold_hash, gloves_hash), peer)
        # the game sends moving gun parts every frame: pass each on at its own moment, not in bunches
        time.sleep(0.003 if a.echo else 1 / 30)

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
