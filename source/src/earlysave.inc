// ==== the host's save while the joiner's Hub is still loading ====
// The joiner's game builds the Hub from its own save, gets the host's a second later
static const char kEarlyMagic[4] = {'H', '3', 'W', 'S'};
static const size_t kEarlyPiece = 1000, kEarlyMost = 400 * kEarlyPiece;  // a save is 15 to 60 KB
#pragma pack(push, 1)
struct EarlyAsk { char magic[4]; uint8_t what, n; uint16_t want[64]; };                                       // what 1; n 0: the first question. want: the pieces that are missing
struct EarlyGive { char magic[4]; uint8_t what, none; uint32_t hash; uint16_t piece, of; uint32_t size; };  // what 2; then the piece
#pragma pack(pop)
static bool PackSaveFiles(Wr& w, int* count, size_t* bytes);  // economy.inc
static struct {  // the joiner
    double asked = -1e9, began = 0;
    uint32_t hash = 0, size = 0;
    std::vector<std::string> piece;
    std::string whole;       // all of it: how it stands in EC_FILES
    bool none = false, used = false, failed = false;
    double loading = 0;      // the swap was made while a place loads: since then
} g_ahead;
static PerFriend<std::string> g_earlyFor;  // the host: what this one is getting
static PerFriend<double> g_earlyMade(-1e9);
static bool EarlyOn() { return g_cfg.shareEconomy && WholeSave() && PieceOn("EARLYSAVE_OFF"); }
static void EarlyForget() { g_ahead = {}; }
static uint32_t EarlyHash(const std::string& s) {  // Fnv stops at a zero
    uint32_t h = 2166136261u;
    for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
    return h ? h : 1;
}

static void OnEarlyAsk(const char* buf, size_t n) {  // host
    EarlyAsk q = {};
    memcpy(&q, buf, n < sizeof(q) ? n : sizeof(q));
    if (g_cfg.mode != Config::HOST || q.n > 64 || n < offsetof(EarlyAsk, want) + q.n * 2u) return;
    const double now = NowSec();
    std::string& s = g_earlyFor[g_who];
    if (!q.n && (s.empty() || now - g_earlyMade[g_who] > 5)) {
        s.clear(), g_earlyMade[g_who] = now;
        if (EarlyOn() && EA.ok && CurrentScope() && FairOk(FAIR_ASK)) {
            if (Il2CppObject* scope = CurrentScope(); scope != EC.hostScope) EC.hostScope = scope, EC.saveId = NewSession();  // as EconomyFrame does when somebody comes
            Wr w;
            int files = 0;
            size_t bytes = 0;
            if (PackSaveFiles(w, &files, &bytes) && files && w.s.size() <= kEarlyMost) s = w.s;
            LOG("somebody is on their way into your Hub: your save goes ahead (%d files, %d KB) (164)", files, (int)(bytes >> 10));
        }
    }
    To to(g_who);
    const uint16_t of = (uint16_t)((s.size() + kEarlyPiece - 1) / kEarlyPiece);
    auto give = [&](uint16_t i) {
        char b[sizeof(EarlyGive) + kEarlyPiece];
        EarlyGive h = {};
        memcpy(h.magic, kEarlyMagic, 4);
        h.what = 2, h.none = s.empty(), h.hash = EarlyHash(s), h.piece = i, h.of = of, h.size = (uint32_t)s.size();
        const size_t at = i * kEarlyPiece, len = at < s.size() ? std::min(kEarlyPiece, s.size() - at) : 0;
        memcpy(b, &h, sizeof(h));
        if (len) memcpy(b + sizeof(h), s.data() + at, len);
        NetSend(b, sizeof(h) + len);
    };
    if (s.empty()) return give(0);
    if (!q.n) for (uint16_t i = 0; i < of && i < 64; i++) give(i);
    for (int i = 0; i < q.n; i++) if (q.want[i] < of) give(q.want[i]);
}
static void OnEarlyGive(const char* buf, size_t n) {  // joiner
    EarlyGive h;
    if (g_cfg.mode != Config::JOIN || !FromHost() || n < sizeof(h) || !g_ahead.whole.empty()) return;
    memcpy(&h, buf, sizeof(h));
    if (h.none) return void(g_ahead.none = true);
    if (!h.of || h.piece >= h.of || h.size > kEarlyMost || h.of != (h.size + kEarlyPiece - 1) / kEarlyPiece) return;
    auto& e = g_ahead;
    if (e.hash != h.hash || e.size != h.size) e.hash = h.hash, e.size = h.size, e.piece.assign(h.of, "");
    const size_t len = h.piece + 1 < h.of ? kEarlyPiece : h.size - h.piece * kEarlyPiece;
    if (n != sizeof(h) + len) return;
    e.piece[h.piece].assign(buf + sizeof(h), len);
    std::string all;
    for (auto& p : e.piece) { if (p.empty()) return; all += p; }
    if (EarlyHash(all) != e.hash) return void((e.hash = 0, e.piece.clear()));
    e.whole.swap(all), e.piece.clear();
    LOG("the host's save is here ahead of the Hub: %d KB, %.1f s after it was asked for (164)", (int)(e.size >> 10), NowSec() - e.began);
}
static bool OnEarlyPacket(const char* buf, size_t n) {
    if (n < 6 || memcmp(buf, kEarlyMagic, 4)) return false;
    if (buf[4] == 1) OnEarlyAsk(buf, n);
    else if (buf[4] == 2) OnEarlyGive(buf, n);
    return true;
}
static void EarlyAskNow(double now) {
    auto& e = g_ahead;
    if (now - e.asked < (e.piece.empty() ? 0.6 : 0.35)) return;
    e.asked = now;
    if (!e.began) e.began = now;
    EarlyAsk q = {};
    memcpy(q.magic, kEarlyMagic, 4);
    q.what = 1;
    for (size_t i = 0; i < e.piece.size() && q.n < 64; i++) if (e.piece[i].empty()) q.want[q.n++] = (uint16_t)i;
    To to(g_who);
    NetSend(&q, offsetof(EarlyAsk, want) + std::max<size_t>(q.n, 1) * 2u);  // a packet of less than 8 bytes is thrown away on arrival, and so the first question was: found in the lab
}
static bool HubIsLoading() {
    if (!R.mLoading || !MethodPtr(R.mLoading) || !((bool (*)(const MethodInfo*))MethodPtr(R.mLoading))(R.mLoading)) return false;
    return SceneText(R.fLoading).find("SceneDef_Hub") != std::string::npos;
}
// In the main menu, every frame, connected or not
static bool EarlyKeeps(double now) {
    auto& e = g_ahead;
    if (!e.loading) return false;
    if (HubIsLoading() || now - e.loading < 1.0) return true;
    LOG("the Hub isn't loading any more: your own save is back (164)");
    return e.loading = 0, false;
}
static void EarlyMenuFrame(double now) {
    auto& e = g_ahead;
    if (g_cfg.mode != Config::JOIN || !EarlyOn()) return;
    Who host(SlotOf(0));
    if (!g_havePeer || NetSilent(g_link, now) > 3) return void(e.loading ? (void)0 : EarlyForget());
    if (!R.tried) ResolveRun();
    if (!IT.tried) ResolveItems();
    if (!NA.tried && IT.tried) ResolveNet();
    if (!EA.tried) EcoResolve();
    if (!EA.ok || e.none || e.failed || e.used) return;
    if (e.whole.empty()) return EarlyAskNow(now);
    if (!HubIsLoading()) return;
    e.used = true;
    const double t0 = NowSec();
    std::string whole;
    whole.swap(e.whole);
    Rd r(whole);
    if (EC.swapped || !SwapSave()) return void(e.failed = true);
    OnSaveFiles(r);
    if (!EC.hostIn) return void((e.failed = true, RestoreSave("the host's save couldn't be put in place yet")));
    EC.wantHub = EC.bare = false;
    e.loading = now;
    LOG("the host's save is in place before the Hub is built: it loads only once (%.0f ms) (164)", (NowSec() - t0) * 1000);
}
