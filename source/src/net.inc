// net.inc: the one way in and out
// Owner: the host
#include "../third_party/monocypher/monocypher.h"
#include <sys/random.h>

enum : uint8_t { NT_INIT = 0xC1, NT_REPLY = 0xC2, NT_DATA = 0xC3 };  // 0xC4-0xC7 kept for later
enum { kNetWire = 1200, kNetOver = 32, kNetHdr = 16, kInitLen = 88, kReplyLen = 76 };
enum { kNetRows = 8, kNetPsks = 8, kNetWindow = 1024 };
static_assert(kNetMaxPlain + kNetOver <= kNetWire, "packets must stay under 1200 bytes");
// How many may join a host
static int PlayJoiners() {
    static const bool two = TEST_SWITCH("TWO_PLAYERS");
    return two ? 1 : kMaxPlayers - 1;
}
enum : uint8_t { ROW_FREE, ROW_PENDING, ROW_LIVE };
enum : uint8_t { PSK_TEST = 1, PSK_ROOM, PSK_PAIR, PSK_LAN };

struct NetPsk {
    uint8_t key[32];
    uint8_t kind;
    uint8_t seat;  // 0: from any address; else only from this seat of the meeting point (meet.inc), and that's their player number
};
// A friend who came through the meeting point has a made-up address, 240.0.0.<seat>
static sockaddr_in SeatAddr(int seat) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(0xF0000000u | (uint32_t)seat);
    a.sin_port = htons(1);
    return a;
}
static int SeatOf(const sockaddr_in& a) {
    uint32_t v = ntohl(a.sin_addr.s_addr);
    return (v & 0xFFFFFF00u) == 0xF0000000u ? (int)(v & 0xFF) : 0;
}
// One joiner (host side), or the host (joiner side: rows[0])
struct NetRow {
    uint8_t state, player, psk;
    uint32_t myCid, theirCid;  // DATA to me carries myCid; to them theirCid
    uint8_t tx[32], rx[32];
    uint64_t txCtr, rxMax, rxWin[kNetWindow / 64];
    uint8_t who[16], init[kInitLen], reply[kReplyLen], theirE[32];
    sockaddr_in addr;
    double born, lastRx, lastReply;
    bool announce;  // the game forgot them: tell it again at their next packet
    bool known;     // (Net::ids) they've said who they are, and may be here: guests.inc
    uint8_t away;   // ...or have to go: why (GS_...)
    float without;  // seconds they've been here without saying it
};
struct NetJoin {  // the joiner's own handshake
    bool have;
    uint8_t e[32], init[kInitLen];
    uint32_t cid;
    double nextInit, lastLog;
};
struct Net {
    bool host, noRandom;
    bool ids;  // the host wants to know who comes: until then nothing goes to them but a ping, and nothing of theirs is read
    uint8_t who[16];  // this game, for this launch: only ever sent encrypted
    NetPsk psks[kNetPsks];
    int npsk;
    NetRow rows[kNetRows];
    NetJoin j;
    double bucket, bucketAt, dhAt, lastBadLog, lastFullLog, lastVerLog;
    uint32_t bad, unknown, replayed;
    // how a packet leaves (the game: sendto on g_sock), and what happens when a friend arrives, or their address changes (moved)
    void (*tx)(const uint8_t* p, size_t n, const sockaddr_in& to);
    void (*onLive)(NetRow& r, bool moved);
};
static Net g_link;

// ==== random numbers: from the system, never the clock ====
static bool (*g_netRandomHook)(uint8_t*, size_t) = nullptr;  // tests
static bool NetRandom(void* out, size_t n) {
    if (g_netRandomHook) return g_netRandomHook((uint8_t*)out, n);
    uint8_t* p = (uint8_t*)out;
    size_t got = 0;
    while (got < n) {
        ssize_t r = getrandom(p + got, n - got, 0);
        if (r > 0) got += (size_t)r;
        else if (r < 0 && errno == EINTR) continue;
        else break;
    }
    if (got == n) return true;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return false;
    while (got < n) {
        ssize_t r = read(fd, p + got, n - got);
        if (r > 0) got += (size_t)r;
        else if (r < 0 && errno == EINTR) continue;
        else break;
    }
    close(fd);
    return got == n;
}

static void Put32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
static uint32_t Get32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void Put64(uint8_t* p, uint64_t v) { memcpy(p, &v, 8); }
static uint64_t Get64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }

// BLAKE2b keyed with the psk over a label and some parts
static void NetKdf(uint8_t* out, size_t outLen, const uint8_t psk[32], const char* label, const uint8_t* a, size_t an,
                   const uint8_t* b = nullptr, size_t bn = 0) {
    crypto_blake2b_ctx c;
    crypto_blake2b_keyed_init(&c, outLen, psk, 32);
    crypto_blake2b_update(&c, (const uint8_t*)label, strlen(label));
    crypto_blake2b_update(&c, a, an);
    if (b) crypto_blake2b_update(&c, b, bn);
    crypto_blake2b_final(&c, out);
}
static const uint8_t kZero24[24] = {};

static void NetAddPsk(Net& n, const uint8_t key[32], uint8_t kind) {
    if (n.npsk >= kNetPsks) return;
    memcpy(n.psks[n.npsk].key, key, 32);
    n.psks[n.npsk].kind = kind;
    n.psks[n.npsk].seat = 0;
    n.npsk++;
}
// The secret the meeting point gave for a seat: a new one takes the old one's place
static void NetSetSeatKey(Net& n, int seat, const uint8_t key[32]) {
    for (int i = 0; i < n.npsk; i++)
        if (n.psks[i].seat == seat) {
            if (!memcmp(n.psks[i].key, key, 32)) return;
            memcpy(n.psks[i].key, key, 32);
            if (!n.host) crypto_wipe(&n.j, sizeof(n.j));  // the knock under way was made with the old one
            for (auto& r : n.rows)  // whoever knocked with the old one and never got in
                if (r.state == ROW_PENDING && r.psk == i) crypto_wipe(&r, sizeof(r));
            return;
        }
    int at = n.npsk;
    NetAddPsk(n, key, PSK_ROOM);
    if (n.npsk > at) n.psks[at].seat = (uint8_t)seat;
}
// The pretend friend's (test_friend)
static void NetTestPsk(uint8_t out[32]) {
    const char* s = "H3Coop test friend on this PC";
    crypto_blake2b(out, 32, (const uint8_t*)s, strlen(s));
}

// ==== the handshake's pieces, pure (known-answer tests call these with fixed secrets) ====
static void NetBuildInit(uint8_t out[kInitLen], const uint8_t psk[32], const uint8_t e[32], uint32_t cid,
                         const uint8_t who[16]) {
    memset(out, 0, kInitLen);
    out[0] = NT_INIT;
    out[1] = kProtocol;
    Put32(out + 4, cid);
    crypto_x25519_public_key(out + 8, e);
    uint8_t payload[32] = {}, k[32];
    memcpy(payload, who, 16);
    NetKdf(k, 32, psk, "H3Coop init 1", out, 40);
    crypto_aead_lock(out + 40, out + 72, k, kZero24, out, 40, payload, 32);
    crypto_wipe(k, 32);
}
// The INIT's payload, or false (doesn't verify under this psk)
static bool NetOpenInit(const uint8_t in[kInitLen], const uint8_t psk[32], uint8_t payload[32]) {
    uint8_t k[32];
    NetKdf(k, 32, psk, "H3Coop init 1", in, 40);
    bool ok = crypto_aead_unlock(payload, in + 72, k, kZero24, in, 40, in + 40, 32) == 0;
    crypto_wipe(k, 32);
    return ok;
}
// Both data keys from the exchange: K[0..31] joiner to host, K[32..63] host to joiner
static bool NetDerive(uint8_t K[64], uint8_t kReply[32], const uint8_t psk[32], const uint8_t mine[32],
                      const uint8_t theirE[32], const uint8_t init[kInitLen], const uint8_t reply44[44]) {
    uint8_t ss[32], th[32];
    crypto_x25519(ss, mine, theirE);
    static const uint8_t zero[32] = {};
    if (crypto_verify32(ss, zero) == 0) {
        crypto_wipe(ss, 32);
        return false;
    }
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, 32);
    crypto_blake2b_update(&c, init, kInitLen);
    crypto_blake2b_update(&c, reply44, 44);
    crypto_blake2b_final(&c, th);
    NetKdf(kReply, 32, psk, "H3Coop reply 1", ss, 32, th, 32);
    NetKdf(K, 64, psk, "H3Coop data 1", ss, 32, th, 32);
    crypto_wipe(ss, 32);
    return true;
}
static bool NetBuildReply(uint8_t out[kReplyLen], uint8_t K[64], const uint8_t psk[32], const uint8_t e[32],
                          const uint8_t init[kInitLen], uint32_t cid, uint8_t player, const uint8_t who[16]) {
    memset(out, 0, kReplyLen);
    out[0] = NT_REPLY;
    out[1] = kProtocol;
    out[2] = 0;  // status: welcome
    out[3] = player;
    memcpy(out + 4, init + 4, 4);
    Put32(out + 8, cid);
    crypto_x25519_public_key(out + 12, e);
    uint8_t kr[32];
    if (!NetDerive(K, kr, psk, e, init + 8, init, out)) return false;
    crypto_aead_lock(out + 44, out + 60, kr, kZero24, out, 44, who, 16);
    crypto_wipe(kr, 32);
    return true;
}

// ==== rows ====
static void NetWipeRow(NetRow& r) { crypto_wipe(&r, sizeof(r)); }
static void NetSetKeys(NetRow& r, const uint8_t K[64], bool host) {
    memcpy(r.tx, K + (host ? 32 : 0), 32);
    memcpy(r.rx, K + (host ? 0 : 32), 32);
    r.txCtr = 1;
    r.rxMax = 0;
    memset(r.rxWin, 0, sizeof(r.rxWin));
}
static NetRow* NetRowByCid(Net& n, uint32_t cid) {
    for (auto& r : n.rows)
        if (r.state != ROW_FREE && r.myCid == cid) return &r;
    return nullptr;
}
static uint32_t NetNewCid(Net& n) {
    for (int tries = 0; tries < 16; tries++) {
        uint32_t c = 0;
        if (!NetRandom(&c, 4)) return 0;
        if (c && !NetRowByCid(n, c)) return c;
    }
    return 0;
}
static bool SameAddr(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

static bool NetWindowFresh(const NetRow& r, uint64_t ctr) {
    if (ctr == 0) return false;
    if (ctr > r.rxMax) return true;
    if (r.rxMax - ctr >= kNetWindow - 64) return false;
    return !(r.rxWin[(ctr / 64) % (kNetWindow / 64)] >> (ctr % 64) & 1);
}
static void NetWindowMark(NetRow& r, uint64_t ctr) {  // only after the packet verified
    const int words = kNetWindow / 64;
    if (ctr > r.rxMax) {  // the words after the newest one's, up to ctr's, start empty
        uint64_t from = r.rxMax / 64 + 1, to = ctr / 64;
        if (to >= from + words) memset(r.rxWin, 0, sizeof(r.rxWin));
        else
            for (uint64_t w = from; w <= to; w++) r.rxWin[w % words] = 0;
        r.rxMax = ctr;
    }
    r.rxWin[(ctr / 64) % words] |= 1ull << (ctr % 64);
}

// ==== sending: seal a packet for one row ====
static size_t NetSealFor(NetRow& r, uint8_t from, const void* plain, size_t len, uint8_t* out, uint8_t to = 0) {
    if (r.state != ROW_LIVE || len > kNetMaxPlain || r.txCtr >= (1ull << 62)) return 0;
    out[0] = NT_DATA;
    out[1] = kProtocol;
    out[2] = from;
    out[3] = to;
    Put32(out + 4, r.theirCid);
    Put64(out + 8, r.txCtr++);
    uint8_t nonce[24] = {};
    memcpy(nonce, out + 8, 8);
    crypto_aead_lock(out + kNetHdr, out + kNetHdr + len, r.tx, nonce, out, kNetHdr, (const uint8_t*)plain, len);
    return kNetHdr + len + 16;
}
static bool NetMay(const Net& n, const NetRow& r) { return r.state == ROW_LIVE && (!n.ids || r.known); }  // known: guests.inc
// to: 0 everybody, else a player number + 1
static void NetSendAll(Net& n, const void* plain, size_t len, uint8_t to = 0) {
    uint8_t out[kNetWire];
    for (auto& r : n.rows) {
        if (!NetMay(n, r) || (n.host && to && r.player != to - 1)) continue;
        size_t m = NetSealFor(r, n.host ? 0 : r.player, plain, len, out, n.host ? 0 : to);
        if (m && n.tx) n.tx(out, m, r.addr);
    }
}
// The host: a joiner's packet to the other joiners
static void NetPassOn(Net& n, uint8_t from, uint8_t to, const void* plain, size_t len) {
    uint8_t out[kNetWire];
    if (!n.host || to == 1) return;
    for (auto& r : n.rows) {
        if (!NetMay(n, r) || r.player == from || (to && r.player != to - 1)) continue;
        size_t m = NetSealFor(r, from, plain, len, out);
        if (m && n.tx) n.tx(out, m, r.addr);
    }
}
static void NetSendRow(Net& n, NetRow& r, const void* plain, size_t len) {  // to one of them, known or not
    uint8_t out[kNetWire];
    size_t m = NetSealFor(r, n.host ? 0 : r.player, plain, len, out);
    if (m && n.tx) n.tx(out, m, r.addr);
}
static bool NetLive(const Net& n) {
    for (auto& r : n.rows)
        if (r.state == ROW_LIVE) return true;
    return false;
}

// ==== the joiner: knock until the host answers ====
static void NetJoinStart(Net& n) {
    if (n.j.have || n.noRandom || !n.npsk) return;
    uint32_t cid = 0;
    if (!NetRandom(n.j.e, 32) || !NetRandom(n.who, 16) || !(cid = NetNewCid(n))) {
        n.noRandom = true;
        LOG("no secure random numbers on this device; co-op is off");
        return;
    }
    n.j.cid = cid;
    NetBuildInit(n.j.init, n.psks[0].key, n.j.e, cid, n.who);
    n.j.have = true;
    n.j.nextInit = 0;
    n.j.lastLog = NowSec();
}

// Once a frame (from Receive). target: where the host is, or null if not known yet
static void NetTick(Net& n, double now, const sockaddr_in* target) {
    n.dhAt = 0;  // one key exchange per frame at most
    if (n.host) {
        for (auto& r : n.rows)  // a joiner who never got going, or stopped (someone else plays)
            if (r.state == ROW_PENDING && now - r.lastRx > 15.0) NetWipeRow(r);
        return;
    }
    if (!target) return;
    NetJoinStart(n);
    if (!n.j.have) return;
    NetRow& r = n.rows[0];
    // not connected: every 0.25 s; connected but nothing heard for 2 s: every second
    double every = r.state != ROW_LIVE ? 0.25 : (now - r.lastRx >= 2.0 ? 1.0 : -1);
    if (every < 0 || now < n.j.nextInit) return;
    uint8_t jitter = 128;
    NetRandom(&jitter, 1);
    n.j.nextInit = now + every + (jitter / 255.0 - 0.5) * 0.1;
    if (n.tx) n.tx(n.j.init, kInitLen, r.state == ROW_LIVE ? r.addr : *target);
    if (r.state != ROW_LIVE && now - n.j.lastLog > 10.0) {
        n.j.lastLog = now;
        if (SeatOf(*target)) LOG("connected through the meeting point, but the host's game doesn't answer yet");
        else LOG("the host doesn't answer yet (wrong address, host not running, another H3Coop version, or another code)");
    }
}

// The game gave the friend up (gone a long time)
static void NetForget(Net& n, int player) {
    if (n.host) {
        for (auto& r : n.rows)
            if (r.state == ROW_LIVE && r.player == player) r.announce = true;
        return;
    }
    for (auto& r : n.rows) NetWipeRow(r);
    crypto_wipe(&n.j, sizeof(n.j));
}

// ==== the host: a joiner knocks ====
static void NetOnInit(Net& n, const uint8_t* p, size_t len, const sockaddr_in& from, double now) {
    if (!n.host || len != kInitLen) return;
    if (p[1] != kProtocol) {
        if (now - n.lastVerLog > 10) {
            n.lastVerLog = now;
            LOG("a joiner has H3Coop protocol v%d, you have v%d: update both sides", p[1], kProtocol);
        }
        return;
    }
    for (auto& r : n.rows)  // the same knock again (our answer was lost): the same answer, no work
        if (r.state != ROW_FREE && !memcmp(r.init, p, kInitLen)) {
            if (now - r.lastReply >= 0.1 && n.tx) {
                r.lastReply = now;
                n.tx(r.reply, kReplyLen, from);
            }
            return;
        }
    n.bucket = fmin(5.0, n.bucket + (now - n.bucketAt) * 10.0);  // 10 new knocks a second at most
    n.bucketAt = now;
    if (n.bucket < 1.0) return;
    n.bucket -= 1.0;
    uint8_t payload[32];
    int psk = -1;
    for (int i = 0; i < n.npsk && psk < 0; i++)  // a seat's key only from that seat: nobody passes for another one
        if (n.psks[i].seat == SeatOf(from) && NetOpenInit(p, n.psks[i].key, payload)) psk = i;
    if (psk < 0) {
        n.bad++;
        if (now - n.lastBadLog > 60) {
            n.lastBadLog = now;
            LOG("a join request matched no code (another game, or someone else)");
        }
        return;
    }
    if (n.dhAt) return;  // one exchange per frame; they knock again in 0.25 s
    n.dhAt = now;
    NetRow* row = nullptr;
    for (auto& r : n.rows)
        if (r.state == ROW_FREE) { row = &r; break; }
    if (!row)  // the oldest stranger who never got going makes room
        for (auto& r : n.rows)
            if (r.state == ROW_PENDING && (!row || r.born < row->born)) row = &r;
    if (!row) return;
    NetWipeRow(*row);
    uint8_t e[32], K[64];
    uint32_t cid = NetNewCid(n);
    if (!cid || !NetRandom(e, 32)) return;
    uint8_t player = 1;  // by code it's the seat; else the lowest number nobody plays as, or whose player has fallen silent
    for (uint8_t want = 1; want <= PlayJoiners(); want++) {
        bool used = false;
        for (auto& r : n.rows)
            used |= &r != row && r.player == want && ((r.state == ROW_LIVE && now - r.lastRx < 2.0 && memcmp(r.who, payload, 16)) || (r.state == ROW_PENDING && now - r.born < 1.0));
        if (!used) { player = want; break; }
    }
    if (n.psks[psk].seat) player = n.psks[psk].seat;
    bool ok = NetBuildReply(row->reply, K, n.psks[psk].key, e, p, cid, player, n.who);
    crypto_wipe(e, 32);
    if (!ok) {  // not a real key
        crypto_wipe(K, 64);
        n.bad++;
        return;
    }
    row->state = ROW_PENDING;
    row->player = player;
    row->psk = (uint8_t)psk;
    row->myCid = cid;
    row->theirCid = Get32(p + 4);
    memcpy(row->who, payload, 16);
    memcpy(row->init, p, kInitLen);
    memcpy(row->theirE, p + 8, 32);
    row->addr = from;
    row->born = row->lastRx = row->lastReply = now;
    NetSetKeys(*row, K, true);
    crypto_wipe(K, 64);
    crypto_wipe(payload, 32);
    if (n.tx) n.tx(row->reply, kReplyLen, from);
}

// ==== the joiner: the host answers ====
static void NetOnReply(Net& n, const uint8_t* p, size_t len, const sockaddr_in& from, double now) {
    if (n.host || !n.j.have || len != kReplyLen || p[1] != kProtocol || Get32(p + 4) != n.j.cid) return;
    NetRow& r = n.rows[0];
    bool wasLive = r.state == ROW_LIVE;
    if (wasLive && !memcmp(r.theirE, p + 12, 32)) return;  // the same answer again
    if (wasLive && now - r.lastRx < 1.5) return;  // all is well: an old answer can't switch us
    if (p[2] != 0) return;  // a status other than "welcome": not sent yet
    if (n.dhAt) return;
    n.dhAt = now;
    uint8_t K[64], kr[32], who[16];
    if (!NetDerive(K, kr, n.psks[0].key, n.j.e, p + 12, n.j.init, p)) {
        n.bad++;
        return;
    }
    bool ok = crypto_aead_unlock(who, p + 60, kr, kZero24, p, 44, p + 44, 16) == 0;
    crypto_wipe(kr, 32);
    if (!ok) {
        crypto_wipe(K, 64);
        n.bad++;
        return;
    }
    NetWipeRow(r);
    r.state = ROW_LIVE;
    r.player = p[3];
    r.psk = 0;
    r.myCid = n.j.cid;
    r.theirCid = Get32(p + 8);
    memcpy(r.who, who, 16);
    memcpy(r.theirE, p + 12, 32);
    r.addr = from;
    r.born = r.lastRx = now;
    NetSetKeys(r, K, false);
    crypto_wipe(K, 64);
    LOG(wasLive ? "the host restarted; connecting again (encrypted)"
                : "connected to the host as player %d; the connection is encrypted", r.player);
    if (n.onLive) n.onLive(r, false);
    uint8_t out[kNetHdr + 16];  // an empty packet at once, so the host knows the keys work
    size_t m = NetSealFor(r, r.player, nullptr, 0, out);
    if (m && n.tx) n.tx(out, m, r.addr);
}

// ==== data: true and the packet in `out` (len *outLen) if it's from a friend and new ====
static bool NetOnData(Net& n, const uint8_t* p, size_t len, const sockaddr_in& from, double now, uint8_t* out,
                      size_t* outLen, int* player) {
    if (len < kNetOver || len > kNetWire || p[1] != kProtocol) return false;  // `out` holds no more
    NetRow* r = NetRowByCid(n, Get32(p + 4));
    if (!r) {
        n.unknown++;
        return false;
    }
    uint64_t ctr = Get64(p + 8);
    if (!NetWindowFresh(*r, ctr)) {
        n.replayed++;
        return false;
    }
    uint8_t nonce[24] = {};
    memcpy(nonce, p + 8, 8);
    size_t m = len - kNetOver;
    if (crypto_aead_unlock(out, p + len - 16, r->rx, nonce, p, kNetHdr, p + kNetHdr, m)) {
        n.bad++;
        return false;
    }
    bool newest = ctr > r->rxMax;
    NetWindowMark(*r, ctr);
    r->lastRx = now;
    if (r->state == ROW_PENDING) {  // the host: this joiner's keys work; may they play?
        NetRow* live = nullptr;  // whoever plays under that number now
        for (auto& o : n.rows)
            if (o.state == ROW_LIVE && &o != r && (o.player == r->player || !memcmp(o.who, r->who, 16))) live = &o;
        bool take = !live || !memcmp(live->who, r->who, 16);
        if (!take) {
            bool sameIp = live->addr.sin_addr.s_addr == r->addr.sin_addr.s_addr;
            take = now - live->lastRx >= (sameIp ? 2.0 : 10.0);
        }
        if (!take) {
            if (now - n.lastFullLog > 10) {
                n.lastFullLog = now;
                LOG("someone else is trying to join as player %d, who is here; ignored", r->player + 1);
            }
            return false;
        }
        if (live && live->known && !memcmp(live->who, r->who, 16)) r->known = true;  // the same game with new keys
        if (live) NetWipeRow(*live);  // its late packets now have no row: dropped
        r->state = ROW_LIVE;
        r->addr = from;
        LOG("a friend connected (player %d, %s); the connection is encrypted", r->player,
            n.psks[r->psk].kind == PSK_TEST ? "the test friend on this PC" : "by code");
        if (n.onLive) n.onLive(*r, false);
    } else {
        if (newest && !SameAddr(r->addr, from)) {  // only a new packet may move the friend
            r->addr = from;
            LOG("your friend's network changed; carrying on");
            if (n.onLive) n.onLive(*r, true);
        }
        if (r->announce) {
            r->announce = false;
            LOG("your friend is back (player %d)", r->player);
            if (n.onLive) n.onLive(*r, false);
        }
    }
    if (player) *player = n.host ? r->player : p[2];
    *outLen = m;
    return m > 0;  // empty: only "I'm here"
}

// Everything that arrived: true and the plain packet for DATA from a friend
static bool NetOpen(Net& n, const uint8_t* p, size_t len, const sockaddr_in& from, double now, uint8_t* out,
                    size_t* outLen, int* player) {
    if (len < 1) return false;
    switch (p[0]) {
        case NT_INIT: NetOnInit(n, p, len, from, now); return false;
        case NT_REPLY: NetOnReply(n, p, len, from, now); return false;
        case NT_DATA: return NetOnData(n, p, len, from, now, out, outLen, player);
    }
    return false;
}

// In the main menu nothing of the game is sent, but both sides should know the other one is there
static void NetPing(Net& n, double now) {
    static double last = 0;
    if (now - last < 1.0 && now >= last) return;
    last = now;
    uint8_t out[kNetHdr + 16];
    for (auto& r : n.rows) {
        size_t m = NetSealFor(r, n.host ? 0 : r.player, nullptr, 0, out);
        if (m && n.tx) n.tx(out, m, r.addr);
    }
}
// Seconds since anything was heard from a friend who's connected; a lot when nobody is
static double NetSilent(const Net& n, double now) {
    double best = 1e9;
    for (auto& r : n.rows)
        if (r.state == ROW_LIVE) best = fmin(best, now - r.lastRx);
    return best;
}

// A line a minute about what was refused (nothing if nothing was)
static void NetReport(Net& n, double now) {
    static double last = 0;
    if (now - last < 60) return;
    last = now;
    if (n.bad || n.replayed)
        LOG("connection: %u packet(s) failed to verify (damaged, or from someone else), %u arrived twice", n.bad,
            n.replayed);
    n.bad = n.replayed = n.unknown = 0;
}

// ==== the game's side ====
static void MeetTx(int seat, const uint8_t* p, size_t n);  // meet.inc
static void GuestHello(NetRow& r, bool anew);  // guests.inc
static bool BanOff();
static void NetTx(const uint8_t* p, size_t n, const sockaddr_in& to) {
    if (int seat = SeatOf(to)) MeetTx(seat, p, n);
    else if (g_sock >= 0) sendto(g_sock, p, n, 0, (const sockaddr*)&to, sizeof(to));
}
static void NetOnLiveGame(NetRow& r, bool moved) {
    g_peer = r.addr;  // only ever used to reach them: never logged
    if (moved) return;
    if (!g_link.host && r.player > 0 && r.player < kMaxPlayers) g_myNumber = r.player;
    Who who(r.player);
    g_havePeer = true;
    g_haveRemote = false;  // counts their packets from the start
    if (!g_link.host) GuestHello(r, true);
}
// room: the friends come by code (meet.inc), each with a key of their own; TEST is never loaded then
static void NetInit(bool room = false) {
    crypto_wipe(&g_link, sizeof(g_link));
    g_link = Net();
    g_link.host = g_cfg.mode == Config::HOST;
    g_link.ids = room && g_link.host && !BanOff();
    g_link.tx = NetTx;
    g_link.onLive = NetOnLiveGame;
    if (!room && (g_cfg.mode == Config::HOST || g_cfg.mode == Config::JOIN)) {
        uint8_t k[32];
        NetTestPsk(k);
        NetAddPsk(g_link, k, PSK_TEST);
    }
    if (g_link.host && !NetRandom(g_link.who, 16)) {
        g_link.noRandom = true;
        LOG("no secure random numbers on this device; co-op is off");
    }
}

static std::string g_netTooBig;

// What the mod sends and receives, by kind, logged every 15 s with the worst second
struct TrafficKind {
    char m[5];
    uint32_t outP, outB, inP, inB;
};
static TrafficKind g_traffic[32];
static int g_trafficN = 0;
static uint32_t g_netInner = 0, g_netWire = 0;  // all sent since the start: what's put together, and what goes out
static uint32_t g_trafWireOut = 0, g_trafWireOutB = 0, g_trafWireIn = 0, g_trafWireInB = 0;
static uint32_t g_trafSecOut = 0, g_trafSecIn = 0, g_trafWorstOut = 0, g_trafWorstIn = 0, g_trafSecOutB = 0, g_trafWorstOutB = 0;
static double g_trafSec = 0, g_trafSince = 0;
static void TrafficNote(const void* data, size_t len, bool out) {
    if (len < 4) return;
    TrafficKind* k = nullptr;
    for (int i = 0; i < g_trafficN; i++)
        if (!memcmp(g_traffic[i].m, data, 4)) k = &g_traffic[i];
    if (!k) {
        if (g_trafficN >= 32) return;
        k = &g_traffic[g_trafficN++];
        *k = TrafficKind();
        memcpy(k->m, data, 4);
        for (int i = 0; i < 4; i++)
            if (k->m[i] < 32 || k->m[i] > 126) k->m[i] = '?';
    }
    if (out) k->outP++, k->outB += (uint32_t)len;
    else k->inP++, k->inB += (uint32_t)len;
}
// what actually goes over the air: one packet may carry several kinds, 102
static void TrafficWire(size_t len, bool out) {
    if (out) g_trafWireOut++, g_trafWireOutB += (uint32_t)len, g_trafSecOut++, g_trafSecOutB += (uint32_t)len;
    else g_trafWireIn++, g_trafWireInB += (uint32_t)len, g_trafSecIn++;
}
static void TrafficReport(double now) {
    if (g_trafSince == 0) g_trafSince = g_trafSec = now;
    if (now - g_trafSec >= 1.0) {  // the worst second
        if (g_trafSecOut > g_trafWorstOut) g_trafWorstOut = g_trafSecOut;
        if (g_trafSecIn > g_trafWorstIn) g_trafWorstIn = g_trafSecIn;
        if (g_trafSecOutB > g_trafWorstOutB) g_trafWorstOutB = g_trafSecOutB;
        g_trafSecOut = g_trafSecIn = g_trafSecOutB = 0;
        g_trafSec = now;
    }
    double span = now - g_trafSince;
    if (span < 15.0) return;
    uint32_t op = g_trafWireOut, ob = g_trafWireOutB, ip = g_trafWireIn, ib = g_trafWireInB;
    char kinds[1400];
    size_t kl = 0;
    kinds[0] = 0;
    for (int i = 1; i < g_trafficN; i++)  // busiest first
        for (int j = i; j > 0 && g_traffic[j].outP + g_traffic[j].inP > g_traffic[j - 1].outP + g_traffic[j - 1].inP; j--) {
            TrafficKind t = g_traffic[j];
            g_traffic[j] = g_traffic[j - 1];
            g_traffic[j - 1] = t;
        }
    for (int i = 0; i < g_trafficN; i++) {
        TrafficKind& t = g_traffic[i];
        if (!t.outP && !t.inP) continue;
        if (kl < sizeof(kinds) - 100)
            kl += snprintf(kinds + kl, sizeof(kinds) - kl, "%s%s %.0f/%.0f (%.1f/%.1f KB)", kl ? ", " : "", t.m, t.outP / span, t.inP / span,
                           t.outB / span / 1024, t.inB / span / 1024);
    }
    if (op || ip)
        LOG("traffic, a second over the last %.0f s: sent %.0f packets (%.1f KB), received %.0f (%.1f KB); worst second: sent %u (%.1f KB), received %u; by kind (put together in fewer packets), sent/received: %s",
            span, op / span, ob / span / 1024, ip / span, ib / span / 1024, g_trafWorstOut, g_trafWorstOutB / 1024.0, g_trafWorstIn, kinds);
    for (int i = 0; i < g_trafficN; i++) g_traffic[i].outP = g_traffic[i].outB = g_traffic[i].inP = g_traffic[i].inB = 0;
    g_trafWorstOut = g_trafWorstIn = g_trafWorstOutB = 0;
    g_trafWireOut = g_trafWireOutB = g_trafWireIn = g_trafWireInB = 0;
    g_trafSince = now;
}
// A budget: sent all at once, what's told on joining is 100 KB in one second, and a streamed headset's picture stutters
static const double kBudgetRate = 36 * 1024, kBudgetBurst = 6 * 1024;
struct ByteBudget {
    double left = kBudgetBurst, at = 0;
    void Fill(double now) {
        const int n = FriendsIn() > 1 ? FriendsIn() : 1;  // every friend's copy is charged
        left = fmax(-8192.0 * n, fmin(kBudgetBurst * n, left + (now - at) * kBudgetRate * n));
        at = now;
    }
};
static ByteBudget g_budget;
// The one place everything for the friend goes out: encrypted, to each friend who plays
static void NetSendNow(const void* data, size_t len, bool bundle, uint8_t to = 0) {
    if (g_sock < 0 || !g_havePeer || g_link.noRandom) return;
    if (len > kNetMaxPlain) {
        char m[5] = {};
        memcpy(m, data, 4);
        if (g_netTooBig.find(m) == std::string::npos) {
            g_netTooBig += m;
            LOG("a %s packet of %d bytes is too big to send; left out", m, (int)len);
        }
        return;
    }
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && (!g_link.host || !to || r.player == to - 1)) {
            if (!bundle) TrafficNote(data, len, true), g_netInner++, g_budget.left -= (double)len + 2;
            TrafficWire(len, true);
            g_netWire++;
        }
    NetSendAll(g_link, data, len, to);
}

// Sent at the end of the frame (NetFlush) and before anything is received
static const char kBundleMagic[4] = {'H', '3', 'X', '1'};
// One for everybody, and one for each who's told something alone (To)
struct Bundle {
    uint8_t data[kNetMaxPlain];
    size_t len = 0, first = 0;
    int n = 0;
};
static Bundle g_bundles[kMaxPlayers + 1];
// 0: everybody
static uint8_t WireTo() { return g_to && FriendsIn() > (FriendIn(g_to) ? 1 : 0) ? (uint8_t)(NumberOf(g_to) + 1) : 0; }
static void NetFlush(uint8_t to) {
    Bundle& b = g_bundles[to];
    if (!b.n) return;
    if (b.n == 1)  // alone: as it is
        NetSendNow(b.data + 6, b.first, true, to);
    else
        NetSendNow(b.data, b.len, true, to);
    b.n = 0;
    b.len = 0;
}
static void NetFlush() {
    for (int to = 0; to <= kMaxPlayers; to++) NetFlush((uint8_t)to);
}
static void NetSend(const void* data, size_t len) {
    static const bool off = TEST_SWITCH("BATCH_OFF");
    if (g_sock < 0 || !g_havePeer || g_link.noRandom) return;
    const uint8_t to = WireTo();
    Bundle& b = g_bundles[to];
    if (off || len + 6 > kNetMaxPlain || len < 4) {
        NetFlush(to);  // keeps the order
        NetSendNow(data, len, false, to);
        return;
    }
    if (b.len + 2 + len > kNetMaxPlain) NetFlush(to);
    if (!b.len) {
        memcpy(b.data, kBundleMagic, 4);
        b.len = 4;
        b.first = len;
    }
    uint16_t l = (uint16_t)len;
    memcpy(b.data + b.len, &l, 2);
    memcpy(b.data + b.len + 2, data, len);
    b.len += 2 + len;
    b.n++;
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && (!g_link.host || !to || r.player == to - 1)) TrafficNote(data, len, true), g_netInner++, g_budget.left -= (double)len + 2;
}
