// The encrypted connection on its own: one process plays host, joiner and strangers in memory, with a fake clock and simulated loss
#include "../src/h3coop.cpp"
#include <vector>
#include <deque>
#include <functional>

extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

static int failures = 0;
static void check(bool ok, const char* what) {
    printf("  %-72s %s\n", what, ok ? "OK" : "FAIL");
    if (!ok) failures++;
}

// ==== a tiny network: each side has an address (port), packets go into a queue ====
struct Side;
struct Wire { sockaddr_in from, to; std::vector<uint8_t> b; };
static std::deque<Wire> g_air;
static Side* g_cur = nullptr;
static int g_lossPct = 0;
static std::vector<Wire> g_heard;  // everything ever sent (for replays)

struct Side {
    Net n;
    sockaddr_in addr;
    int lives = 0, moves = 0;
    std::vector<std::vector<uint8_t>> got;  // plain packets received
};
static std::vector<Side*> g_sides;

static sockaddr_in Addr(uint32_t ip, uint16_t port) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(ip);
    a.sin_port = htons(port);
    return a;
}
static void Tx(const uint8_t* p, size_t n, const sockaddr_in& to) {
    Wire w{g_cur->addr, to, std::vector<uint8_t>(p, p + n)};
    g_heard.push_back(w);
    if (rand() % 100 < g_lossPct) return;
    g_air.push_back(w);
}
static void OnLiveCb(NetRow&, bool moved) { moved ? g_cur->moves++ : g_cur->lives++; }

static Side* NewSide(bool host, uint32_t ip, uint16_t port, const uint8_t psk[32]) {
    Side* s = new Side();
    s->n.host = host;
    s->n.tx = Tx;
    s->n.onLive = OnLiveCb;
    s->addr = Addr(ip, port);
    NetAddPsk(s->n, psk, PSK_TEST);
    if (host) NetRandom(s->n.who, 16);
    g_sides.push_back(s);
    return s;
}
static void Forget(Side* s) {
    for (auto& x : g_sides)
        if (x == s) x = nullptr;
}
static Side* SideAt(const sockaddr_in& a) {
    for (auto* s : g_sides)
        if (s && SameAddr(s->addr, a)) return s;
    return nullptr;
}
// Deliver one packet to whoever has that address
static bool Deliver(const Wire& w, double now) {
    Side* s = SideAt(w.to);
    if (!s) return false;
    g_cur = s;
    uint8_t out[kNetWire];
    size_t m = 0;
    bool ok = NetOpen(s->n, w.b.data(), w.b.size(), w.from, now, out, &m, nullptr);
    if (ok) s->got.emplace_back(out, out + m);
    return ok;
}
static void Flush(double now) {
    for (int i = 0; i < 10000 && !g_air.empty(); i++) {
        Wire w = g_air.front();
        g_air.pop_front();
        Deliver(w, now);
    }
}
static void Tick(Side* s, double now, const sockaddr_in* target) {
    g_cur = s;
    NetTick(s->n, now, target);
}
static void Send(Side* s, const char* text) {
    g_cur = s;
    NetSendAll(s->n, text, strlen(text));
}
static bool IsLive(Side* s, int row = 0) { return s->n.rows[row].state == ROW_LIVE; }
static int LiveRows(Side* s) {
    int c = 0;
    for (auto& r : s->n.rows) c += r.state == ROW_LIVE;
    return c;
}
// Run frames of 11 ms: everyone ticks (the joiners knock at `host`), sends a packet a frame, flush
static void Run(double& now, double secs, Side* host, std::vector<Side*> joiners, bool talk = true) {
    for (double end = now + secs; now < end; now += 0.011) {
        Tick(host, now, nullptr);
        for (auto* j : joiners) Tick(j, now, &host->addr);
        if (talk) {
            Send(host, "host says hi");
            for (auto* j : joiners) Send(j, "joiner says hi");
        }
        Flush(now);
    }
}
static void Reset() {
    for (auto* s : g_sides) delete s;
    g_sides.clear();
    g_air.clear();
    g_heard.clear();
    g_lossPct = 0;
}

static void Hex(const char* name, const uint8_t* p, size_t n) {
    printf("%s ", name);
    for (size_t i = 0; i < n; i++) printf("%02x", p[i]);
    printf("\n");
}

static int Kat() {  // fixed secrets: the bytes must be the same as h3crypto.py --kat
    uint8_t psk[32], ei[32], er[32], who[16], whoH[16], init[kInitLen], reply[kReplyLen], K[64];
    NetTestPsk(psk);
    for (int i = 0; i < 32; i++) ei[i] = (uint8_t)(i + 1), er[i] = (uint8_t)(100 + i);
    for (int i = 0; i < 16; i++) who[i] = (uint8_t)(200 + i), whoH[i] = (uint8_t)(50 + i);
    NetBuildInit(init, psk, ei, 0x11223344, who);
    if (!NetBuildReply(reply, K, psk, er, init, 0x55667788, 1, whoH)) return 1;
    Hex("psk", psk, 32);
    Hex("init", init, kInitLen);
    Hex("reply", reply, kReplyLen);
    Hex("K", K, 64);
    NetRow r = {};
    r.state = ROW_LIVE;
    r.theirCid = 0x55667788;
    NetSetKeys(r, K, false);  // the joiner's: sends with K[0..31]
    uint8_t out[kNetWire];
    size_t m = NetSealFor(r, 1, "H3C1 hello", 10, out);
    Hex("data", out, m);
    return 0;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    srand(12345);
    ParseConfig("test_friend=host\ntest_port=1\n", "test");
    if (argc > 1 && !strcmp(argv[1], "--kat")) return Kat();
    uint8_t psk[32], other[32];
    NetTestPsk(psk);
    memset(other, 7, 32);
    const uint32_t IP_A = 0x0a000001, IP_B = 0x0a000002, IP_C = 0x0a000003;
    double now = 100;

    // 1. handshakes under loss
    {
        int fast = 0, all = 0;
        for (int i = 0; i < 200; i++) {
            Reset();
            g_lossPct = 30;
            Side* h = NewSide(true, IP_A, 1000, psk);
            Side* j = NewSide(false, IP_B, 2000, psk);
            double t0 = now, live = -1;
            for (; now < t0 + 5; now += 0.011) {
                Tick(h, now, nullptr);
                Tick(j, now, &h->addr);
                Send(j, "joiner says hi");
                Send(h, "host says hi");
                Flush(now);
                if (live < 0 && IsLive(j) && LiveRows(h) == 1) live = now - t0;
            }
            if (live >= 0) all++;
            if (live >= 0 && live <= 1.5) fast++;
        }
        printf("  (200 handshakes at 30%% loss: %d within 1.5 s, %d within 5 s)\n", fast, all);
        check(fast >= 190 && all == 200, "handshake under 30% loss: 95% within 1.5 s, all within 5 s");
    }

    // 2. data both ways, nothing else gets through
    Reset();
    Side* h = NewSide(true, IP_A, 1000, psk);
    Side* j = NewSide(false, IP_B, 2000, psk);
    Run(now, 1, h, {j});
    check(IsLive(j) && LiveRows(h) == 1 && h->lives == 1 && j->lives == 1, "connected: one friend each side, told once");
    check(!h->got.empty() && !j->got.empty() && h->got.back() == std::vector<uint8_t>((const uint8_t*)"joiner says hi", (const uint8_t*)"joiner says hi" + 14),
          "packets arrive unchanged both ways");

    // 3. tampering: every single bit of an INIT, a REPLY and a DATA
    {
        uint8_t init[kInitLen], reply[kReplyLen];
        Side* h2 = NewSide(true, IP_A, 1001, psk);
        Side* j2 = NewSide(false, IP_C, 3000, psk);
        Tick(j2, now, &h2->addr);
        Wire wi = g_air.back();
        g_air.clear();
        memcpy(init, wi.b.data(), kInitLen);
        int bad = 0;
        for (int bit = 0; bit < kInitLen * 8; bit++) {
            std::vector<uint8_t> b(init, init + kInitLen);
            b[bit / 8] ^= 1 << (bit % 8);
            g_cur = h2;
            uint8_t out[kNetWire];
            size_t m;
            NetTick(h2->n, now, nullptr);
            h2->n.bucket = 5;
            NetOpen(h2->n, b.data(), b.size(), j2->addr, now, out, &m, nullptr);
            bool answered = !g_air.empty();
            bad += answered || h2->n.dhAt != 0;
            g_air.clear();
            for (auto& r : h2->n.rows) NetWipeRow(r);
        }
        check(bad == 0, "every changed bit of a knock: no answer, no key exchange");
        // a real reply, then its bits
        g_cur = h2;
        NetTick(h2->n, now, nullptr);
        h2->n.bucket = 5;
        uint8_t out[kNetWire];
        size_t m;
        NetOpen(h2->n, init, kInitLen, j2->addr, now, out, &m, nullptr);
        check(g_air.size() == 1 && g_air.back().b.size() == kReplyLen, "a real knock gets one answer, smaller than the knock");
        memcpy(reply, g_air.back().b.data(), kReplyLen);
        g_air.clear();
        bad = 0;
        for (int bit = 0; bit < kReplyLen * 8; bit++) {
            std::vector<uint8_t> b(reply, reply + kReplyLen);
            b[bit / 8] ^= 1 << (bit % 8);
            g_cur = j2;
            NetTick(j2->n, now, &h2->addr);
            g_air.clear();
            NetOpen(j2->n, b.data(), b.size(), h2->addr, now, out, &m, nullptr);
            bad += IsLive(j2);
            NetWipeRow(j2->n.rows[0]);
        }
        check(bad == 0, "every changed bit of an answer: the joiner doesn't connect");
        // DATA
        Send(j, "a secret");
        Wire wd = g_air.back();
        g_air.clear();
        bad = 0;
        size_t before = h->got.size();
        for (size_t bit = 0; bit < wd.b.size() * 8; bit++) {
            Wire t = wd;
            t.b[bit / 8] ^= 1 << (bit % 8);
            Deliver(t, now);
        }
        check(h->got.size() == before, "every changed bit of a packet: dropped before anything reads it");
        check(Deliver(wd, now) && h->got.size() == before + 1, "...and the untouched packet still arrives");
        Forget(h2);
        Forget(j2);
    }

    // 4. cut-off and over-long packets, of every length
    {
        Send(j, "abcdefghij");
        Wire wd = g_air.back();
        g_air.clear();
        size_t before = h->got.size();
        for (size_t len = 0; len < wd.b.size(); len++) {
            Wire t = wd;
            t.b.resize(len);
            Deliver(t, now);
        }
        Wire t = wd;
        t.b.push_back(0);
        Deliver(t, now);
        check(h->got.size() == before, "cut-off or longer packets: all dropped");
    }

    // 5. repeats
    {
        Send(j, "once");
        Wire wd = g_air.back();
        g_air.clear();
        size_t before = h->got.size();
        Deliver(wd, now);
        Deliver(wd, now);
        now += 5;
        Deliver(wd, now);
        check(h->got.size() == before + 1, "a packet sent again (at once, 5 s later): taken once");
        // out of order within the window: each once
        std::vector<Wire> ws;
        for (int i = 0; i < 50; i++) {
            Send(j, "x");
            ws.push_back(g_air.back());
            g_air.clear();
        }
        before = h->got.size();
        for (int i = 49; i >= 0; i--) Deliver(ws[i], now);
        for (int i = 0; i < 50; i++) Deliver(ws[i], now);
        check(h->got.size() == before + 50, "50 packets backwards, then again: each taken once");
        // far behind
        Send(j, "old");
        Wire old = g_air.back();
        g_air.clear();
        for (int i = 0; i < 1000; i++) {
            Send(j, "new");
            Flush(now);
        }
        before = h->got.size();
        Deliver(old, now);
        check(h->got.size() == before, "a packet 1000 behind the newest: refused");
    }

    // 6. a repeated knock is answered from memory; an old answer doesn't switch a joiner
    {
        Wire knock;
        for (auto& w : g_heard)
            if (w.b.size() == kInitLen && SameAddr(w.from, j->addr)) knock = w;
        Wire answer;
        for (auto& w : g_heard)
            if (w.b.size() == kReplyLen && SameAddr(w.to, j->addr)) answer = w;
        g_cur = h;
        NetTick(h->n, now, nullptr);
        now += 0.3;
        Deliver(knock, now);
        check(h->n.dhAt == 0 && g_air.size() == 1 && g_air.back().b == answer.b, "the same knock again: the same answer, no new key exchange");
        g_air.clear();
        uint8_t txBefore[32];
        memcpy(txBefore, j->n.rows[0].tx, 32);
        Run(now, 0.2, h, {j});
        Deliver(answer, now);
        check(!memcmp(txBefore, j->n.rows[0].tx, 32), "an old answer arriving again doesn't change the joiner's keys");
    }

    // 7. another code
    {
        Side* x = NewSide(false, IP_C, 3001, other);
        for (int i = 0; i < 20; i++) {
            Tick(x, now, &h->addr);
            Tick(h, now, nullptr);
            Flush(now);
            now += 0.3;
        }
        check(!IsLive(x) && LiveRows(h) == 1 && h->n.bad > 0, "a knock with another code: no answer");
        Forget(x);
    }

    // 8. reflection: the host's own packet sent back to it
    {
        Send(h, "to joiner");
        Wire w = g_air.back();
        g_air.clear();
        size_t before = h->got.size();
        Wire back = w;
        back.to = h->addr;
        back.from = j->addr;
        Deliver(back, now);
        check(h->got.size() == before, "the host's own packet sent back to it: refused");
    }

    // 9. a third game with the same code, while the friend plays; then the friend goes quiet
    {
        Side* x = NewSide(false, IP_B, 2500, psk);  // same address, another port (a second game)
        int hLives = h->lives;
        Run(now, 1.0, h, {j, x});
        check(!IsLive(x, 0) || LiveRows(h) == 1, "a third game: never two friends at once");
        bool jStill = false;
        for (auto& r : h->n.rows) jStill |= r.state == ROW_LIVE && SameAddr(r.addr, j->addr);
        check(jStill && h->lives == hLives, "...and the friend who plays stays the one who plays");
        size_t xGot = h->got.size();
        Run(now, 2.5, h, {x});  // j is silent now
        bool xLive = false;
        for (auto& r : h->n.rows) xLive |= r.state == ROW_LIVE && SameAddr(r.addr, x->addr);
        check(xLive && h->lives == hLives + 1 && h->got.size() > xGot, "the friend silent 2 s (same address): the new game takes the seat");
        // the old one's late packets
        size_t before = h->got.size();
        g_cur = j;
        Send(j, "late");
        Flush(now);
        check(h->got.size() == before, "the old game's late packets: dropped");
        Forget(j);
        j = x;
    }

    // 10. the host restarts on the same address
    {
        Side* h2 = NewSide(true, IP_A, 1000, psk);
        Forget(h);
        h = h2;
        int lives = j->lives;
        double t0 = now, back = -1;
        for (; now < t0 + 6; now += 0.011) {
            Tick(h, now, nullptr);
            Tick(j, now, &h->addr);
            Send(h, "new host");
            Send(j, "joiner");
            Flush(now);
            if (back < 0 && j->lives > lives && LiveRows(h) == 1) back = now - t0;
        }
        printf("  (back after %.1f s)\n", back);
        check(back > 0 && back < 3.5, "the host restarted: connected again within 3.5 s");
    }

    // 11. the joiner's address changes (another port): same seat, no new handshake
    {
        int lives = h->lives;
        j->addr = Addr(IP_B, 2777);
        Run(now, 0.3, h, {j});
        bool moved = false;
        for (auto& r : h->n.rows) moved |= r.state == ROW_LIVE && SameAddr(r.addr, j->addr);
        check(moved && h->lives == lives && h->moves >= 1, "the joiner's address changes: same seat, the host follows it");
        // a copy of an old packet from yet another address doesn't move it
        Wire w;
        for (auto& x : g_heard)
            if (SameAddr(x.from, j->addr) && x.b.size() > kNetOver && x.b[0] == NT_DATA) w = x;
        w.from = Addr(IP_C, 9999);
        Deliver(w, now);
        moved = false;
        for (auto& r : h->n.rows) moved |= r.state == ROW_LIVE && SameAddr(r.addr, w.from);
        check(!moved, "an old packet sent again from elsewhere doesn't move the friend");
    }

    // 12. a key of all zeros (low order): no exchange
    {
        uint8_t e[32] = {}, init[kInitLen], who[16] = {};
        NetRandom(e, 32);
        NetBuildInit(init, psk, e, 777, who);
        // replace E_i by zero and sign again: a "valid" knock with a useless key
        uint8_t payload[32] = {}, k[32];
        memset(init + 8, 0, 32);
        NetKdf(k, 32, psk, "H3Coop init 1", init, 40);
        crypto_aead_lock(init + 40, init + 72, k, kZero24, init, 40, payload, 32);
        g_cur = h;
        NetTick(h->n, now, nullptr);
        h->n.bucket = 5;
        g_air.clear();
        uint8_t out[kNetWire];
        size_t m;
        NetOpen(h->n, init, kInitLen, Addr(IP_C, 1), now, out, &m, nullptr);
        check(g_air.empty(), "a knock with a key of all zeros: no answer");
    }

    // 13. sizes
    {
        uint8_t big[kNetMaxPlain + 1] = {}, out[kNetWire];
        size_t m1 = NetSealFor(j->n.rows[0], 1, big, kNetMaxPlain, out);
        size_t m2 = NetSealFor(j->n.rows[0], 1, big, kNetMaxPlain + 1, out);
        check(m1 == kNetWire && m2 == 0, "the biggest packet is 1200 bytes on the wire; one byte more isn't sent");
    }

    // 14. another protocol version
    {
        uint8_t init[kInitLen], e[32], who[16] = {};
        NetRandom(e, 32);
        NetBuildInit(init, psk, e, 778, who);
        init[1] = kProtocol - 1;
        g_cur = h;
        NetTick(h->n, now, nullptr);
        h->n.bucket = 5;
        g_air.clear();
        uint8_t out[kNetWire];
        size_t m;
        NetOpen(h->n, init, kInitLen, Addr(IP_C, 2), now, out, &m, nullptr);
        check(g_air.empty() && h->n.lastVerLog > 0, "a knock from another protocol version: logged, no answer");
    }

    // 15. random junk
    {
        size_t before = h->got.size() + j->got.size();
        int liveBefore = LiveRows(h);
        for (int i = 0; i < 100000; i++) {
            uint8_t b[1300];
            size_t n = rand() % sizeof(b);
            for (size_t k = 0; k < n; k++) b[k] = (uint8_t)rand();
            if (n && i % 3 == 0) b[0] = 0xC1 + rand() % 3;
            if (n > 8 && i % 5 == 0) memcpy(b + 4, &j->n.rows[0].theirCid, 4);  // a real connection number
            g_cur = i % 2 ? h : j;
            uint8_t out[kNetWire];
            size_t m;
            if (i % 50 == 0) NetTick(g_cur->n, now, g_cur == j ? &h->addr : nullptr);
            NetOpen(g_cur->n, b, n, Addr(IP_C, 3), now, out, &m, nullptr);
        }
        g_air.clear();
        check(h->got.size() + j->got.size() == before && LiveRows(h) == liveBefore, "100,000 random packets: nothing gets through, nobody is dropped");
    }

    // 16. a flood of knocks with the right code: at most one key exchange per frame, the friend stays
    {
        int answers = 0;
        size_t got = h->got.size();
        for (int f = 0; f < 90; f++, now += 0.011) {
            Tick(h, now, nullptr);
            for (int k = 0; k < 11; k++) {  // 1000 a second
                uint8_t e[32], init[kInitLen], who[16];
                NetRandom(e, 32);
                NetRandom(who, 16);
                NetBuildInit(init, psk, e, 1000 + f * 11 + k, who);
                g_cur = h;
                uint8_t out[kNetWire];
                size_t m;
                size_t was = g_air.size();
                NetOpen(h->n, init, kInitLen, Addr(IP_C, (uint16_t)(4000 + k)), now, out, &m, nullptr);
                answers += g_air.size() > was;
            }
            std::deque<Wire> keep;
            for (auto& w : g_air)
                if (!SameAddr(w.to, Addr(IP_C, 0)) && SideAt(w.to)) keep.push_back(w);
            g_air = keep;
            Send(j, "still here");
            Send(h, "still here");
            Flush(now);
        }
        printf("  (%d of 990 knocks answered in 1 s)\n", answers);
        check(answers <= 90 && answers <= 15, "1000 knocks a second: few answered, never more than one per frame");
        check(LiveRows(h) == 1 && h->got.size() > got, "...and the friend keeps playing");
    }

    // 17. no random numbers: co-op off, nothing sent
    {
        Reset();
        g_netRandomHook = [](uint8_t*, size_t) { return false; };
        Side* x = NewSide(false, IP_B, 2000, psk);
        sockaddr_in to = Addr(IP_A, 1000);
        Tick(x, now, &to);
        g_netRandomHook = nullptr;
        check(x->n.noRandom && g_air.empty(), "no secure random numbers: co-op is off, nothing is sent");
    }

    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
