// Part of "units": a power-up capsule crushed in the friend's hand bursts here too, and the menus' texts out of h3coop-texts.txt
static FClass kCap{"PowerupCapsule"}, kCpRb{"Rigidbody"}, kCpPs{"ParticleSystem"}, kCpFly{"ParticlesFlyToHands"};
enum { CP_SHOW = 2701, CP_MAIN, CP_SPACE, CP_SETSPACE, CP_SETCOLOR, CP_GRADIENT, CP_MOST, CP_GET, CP_SET, CP_TIME, CP_LONG, CP_CURVE, CP_ENABLE };
struct CpBit { Vec3 at, v, size; float rest; };
static struct {
    FObj *shard, *cloud, *ps, *fly;
    std::vector<std::pair<FObj*, Pose>> shown;
    CpBit bits[3];
    int alive, space, tints, updates;
    float tint[4], time;
    bool flyOn, crush;
    std::vector<Vec3> vel, spin;
} g_cp;
static decltype(il2cpp_runtime_invoke) g_cpWas = nullptr;
static Il2CppObject* CpInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static union { char c[0x40]; double d; } box[4];
    static int nb = 0;
    auto num = [&](auto v) { char* b = box[nb++ & 3].c; memcpy(b + 0x10, &v, sizeof(v)); return (Il2CppObject*)b; };
    auto is = [&](const MethodInfo* w) { return w && m == w; };
    *exc = nullptr;
    if (is(CAP.mShow)) {
        Vec3 at = *(Vec3*)a[0]; Quat q = *(Quat*)a[1];
        g_cp.shown.push_back({(FObj*)self, {at.x, at.y, at.z, q.x, q.y, q.z, q.w}});
        FObj* go = New(&kGO, "effect");
        if (self == g_cp.cloud) go->comps = {g_cp.ps, g_cp.fly}; else { FObj* rb = New(&kCpRb); rb->go = go; go->comps = {rb}; }
        return (Il2CppObject*)go;
    }
    if (is(CAP.mMain)) return num(0.f);
    if (is(CAP.mSpace)) return num(g_cp.space);
    if (is(CAP.mSetSpace)) return g_cp.space = *(int*)a[0], nullptr;
    if (is(CAP.mGradient)) return memcpy(self, a[0], 16), nullptr;
    if (is(CAP.mSetColor)) return g_cp.tints++, memcpy(g_cp.tint, a[0], 16), nullptr;
    if (is(CAP.mMost)) return num(3);
    if (is(CAP.mGet)) return memcpy((char*)a[0] + 0x20, g_cp.bits, sizeof(g_cp.bits)), num(g_cp.alive);
    if (is(CAP.mSet)) return memcpy(g_cp.bits, (char*)a[0] + 0x20, sizeof(CpBit) * *(int*)a[1]), nullptr;
    if (is(CAP.mTime)) return num(g_cp.time);
    if (is(CAP.mLong)) return num(1.f);
    if (is(CAP.mCurve)) return num(*(float*)a[0]);
    if (is(CAP.mEnable)) return g_cp.flyOn = *(bool*)a[0], nullptr;
    if (is(H.mRbLinVel)) return g_cp.vel.push_back(*(Vec3*)a[0]), nullptr;
    if (is(H.mRbAngVel)) return g_cp.spin.push_back(*(Vec3*)a[0]), nullptr;
    return g_cpWas(m, self, a, exc);
}
static void CapsulesTest(const std::function<void(bool, const char*)>& check) {
    auto capWas = CAP; auto itWas = IT; auto hWas = H; auto levelWas = g_netLevel; auto peerWas = E.peerSession; auto mineWas = g_mySession; auto smoothWas = g_smooth[2]; auto arrWas = il2cpp_array_new; auto origWas = orig_CapUpdate; const bool hidWas = g_friendHidden;
    const bool on = !getenv("CAPBURST_OFF");
    IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return t == root; });
    H.mRbLinVel = MI(9101); H.mRbAngVel = MI(9102);
    g_cp = {};
    CAP = {}; CAP.tried = true; CAP.ok = CAP.cloud = on;
    CAP.type = (Il2CppObject*)&kCap; CAP.rbType = (Il2CppObject*)&kCpRb; CAP.psType = (Il2CppObject*)&kCpPs; CAP.flyType = (Il2CppObject*)&kCpFly;
    CAP.crushed = 0x20; CAP.vfx = 0x28; CAP.shards = 0x30; CAP.color = 0x38;
    CAP.sPose = 0; CAP.sVel = 28; CAP.sSpin = 40; CAP.sRndVel = 52; CAP.sRndSpin = 64; CAP.sVfx = 80; CAP.sSize = 88;
    CAP.fPs = 0x20; CAP.fCurve = 0x28; CAP.fStrength = 0x30; CAP.fSpeed = 0x34; CAP.fVary = 0x38;
    CAP.pPos = offsetof(CpBit, at); CAP.pVel = offsetof(CpBit, v); CAP.pSize = offsetof(CpBit, size); CAP.pStride = sizeof(CpBit); CAP.gradient = 16;
    CAP.mShow = MI(CP_SHOW); CAP.mMain = MI(CP_MAIN); CAP.mSpace = MI(CP_SPACE); CAP.mSetSpace = MI(CP_SETSPACE); CAP.mSetColor = MI(CP_SETCOLOR); CAP.mGradient = MI(CP_GRADIENT); CAP.mMost = MI(CP_MOST);
    CAP.mGet = MI(CP_GET); CAP.mSet = MI(CP_SET); CAP.mTime = MI(CP_TIME); CAP.mLong = MI(CP_LONG); CAP.mCurve = MI(CP_CURVE); CAP.mEnable = MI(CP_ENABLE);
    g_cpWas = il2cpp_runtime_invoke;
    il2cpp_runtime_invoke = CpInvoke;
    il2cpp_array_new = [](Il2CppClass*, uintptr_t n) -> Il2CppObject* { char* a = (char*)calloc(1, 0x20 + n * sizeof(CpBit)); *(int*)(a + 0x18) = (int)n; *(void**)(a + 0x10) = (void*)1; return (Il2CppObject*)a; };
    g_net.clear(); g_net.reserve(8); M.out.clear(); g_havePeer = g_haveRemote = true; g_mySession = 6; E.peerSession = 5; g_netLevel = 7; g_lastRecv = NowSec(); g_friendHidden = false;
    g_cp.shard = New(&kObj, "shard"); g_cp.cloud = New(&kObj, "cloud"); g_cp.ps = New(&kCpPs); g_cp.fly = New(&kCpFly);
    FObj* curve = New(&kObj);
    FLD(g_cp.fly, 0x20, FObj*) = g_cp.ps; FLD(g_cp.fly, 0x28, FObj*) = curve; FLD(g_cp.fly, 0x30, float) = 20; FLD(g_cp.fly, 0x34, float) = 3; FLD(g_cp.fly, 0x38, float) = 0;
    static char shards[0x20 + 2 * 88]; memset(shards, 0, sizeof(shards)); *(int*)(shards + 0x18) = 2;
    for (int i = 0; i < 2; i++) {
        char* s = shards + 0x20 + i * 88; Pose p = {0.1f * (i + 1), 0, 0, 0, 0, 0, 1}; Vec3 v = {0, 0, 1};
        memcpy(s, &p, sizeof(p)); memcpy(s + 28, &v, 12); *(FObj**)(s + 80) = g_cp.shard;
    }
    FObj *caps[2], *item[2];
    auto make = [&] {
        g_net.clear();
        for (int i = 0; i < 2; i++) {  // 0: the friend's copy, 1: yours
            item[i] = MakeItem("Item_Capsule", {2, 1, 0}, 0); item[i]->go->rot = {0, 0.70710678f, 0, 0.70710678f};
            caps[i] = New(&kCap); caps[i]->go = item[i]->go; item[i]->go->comps.push_back(caps[i]);
            FLD(caps[i], 0x28, FObj*) = g_cp.cloud; FLD(caps[i], 0x30, void*) = shards; const float c[4] = {0.9f, 0.2f, 0.1f, 1}; memcpy(&FLD(caps[i], 0x38, float), c, 16);
            g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5401 + i; n.epoch = 3; n.mine = i; n.heldLocal = i; n.heldHand = 1; n.kind = i ? NK_RIGHT : NK_WORLD; n.key = (Il2CppObject*)VrbOf(item[i]);
        }
        M.out.clear(); g_cp.shown.clear();
    };
    orig_CapUpdate = [](Il2CppObject* self, const MethodInfo*) { g_cp.updates++; if (g_cp.crush) FLD((FObj*)self, 0x20, bool) = true; };
    auto gone = [&] {  // your item is gone: what your game says, read by the friend's
        OwnItems(NowSec());
        std::string s; for (auto& f : M.out) if (f.data[0] == NM_GONE) s = f.data;
        M.out.clear();
        if (s.size() >= 5) { const uint32_t id = 5401; memcpy(&s[1], &id, 4); }
        return s;
    };
    make();
    hk_CapUpdate((Il2CppObject*)caps[1], nullptr); check(g_cp.updates == 1 && !g_net[1].crushed, "a capsule in your hand, not crushed: nothing is noted (152, 3076)");
    g_cp.crush = true; hk_CapUpdate((Il2CppObject*)caps[0], nullptr); check(!g_net[0].crushed, "...the friend's copy never counts as crushed by you (152, 3077)"); FLD(caps[0], 0x20, bool) = false;
    if (on) hk_CapUpdate((Il2CppObject*)caps[1], nullptr); Kill(item[1]->go);
    std::string s = gone();
    check(!s.empty() && s.back() == 2 && s.size() == 14, "you crush one in your right hand: \"it's gone\" says so, and which hand (152, 3078)");
    g_smooth[2] = {5, 1, 0, 0, 0, 0, 1}; g_cp.space = 2; g_cp.flyOn = true; g_cp.alive = 3;
    if (!s.empty()) ReadMessage(s);
    int nShard = 0, nCloud = 0; for (auto& p : g_cp.shown) p.first == g_cp.shard ? nShard++ : nCloud++;
    check(nShard == 2 && nCloud == 1, "...the friend sees both shards and the cloud (152, 3079)");
    check(nShard == 2 && fabsf(g_cp.shown[0].second.px - 2) < 0.001f && fabsf(g_cp.shown[0].second.pz + 0.1f) < 0.001f && fabsf(g_cp.shown[1].second.pz + 0.2f) < 0.001f, "...where the capsule was, turned as it was (152, 3080)");
    check(g_cp.vel.size() == 2 && g_cp.spin.size() == 2 && fabsf(g_cp.vel[0].x - 1) < 0.001f && fabsf(g_cp.vel[0].z) < 0.001f, "...and they fly off to the capsule's side, as the game throws them (152, 3097)");
    check(g_cp.tints == 1 && fabsf(g_cp.tint[0] - 0.9f) < 0.001f && fabsf(g_cp.tint[1] - 0.2f) < 0.001f, "...in the capsule's colour (152, 3081)");
    check(!g_cp.flyOn && g_cp.space == 1, "...the cloud doesn't fly to your hand, and doesn't go along with you (152, 3082)");
    check(g_net.size() == 0 || !NetById(5401), "...and the copy is gone, as before (152, 3083)");
    for (int i = 0; i < 3; i++) g_cp.bits[i] = {{2, 1, 0.1f * i}, {0, 0, 0}, {1, 1, 1}, 7};
    g_cp.time = 0.8f;
    const double t0 = NowSec() + 1; CapsulesFrame(t0);
    for (int i = 1; i <= 60; i++) { CapsulesFrame(t0 + i / 90.0); for (auto& b : g_cp.bits) if (b.size.x) b.at.x += b.v.x / 90, b.at.y += b.v.y / 90, b.at.z += b.v.z / 90; }
    check(on && g_cp.bits[0].at.x > 3.2f && g_cp.bits[0].v.x > 2.5f && g_cp.bits[2].rest == 7, "its bits fly to the friend's hand (152, 3084)");
    for (int i = 61; i <= 160; i++) { CapsulesFrame(t0 + i / 90.0); for (auto& b : g_cp.bits) if (b.size.x) b.at.x += b.v.x / 90, b.at.y += b.v.y / 90, b.at.z += b.v.z / 90; }
    check(on && !g_cp.bits[0].size.x && !g_cp.bits[1].size.x && !g_cp.bits[2].size.x, "...and are gone when they're there (152, 3085)");
    CapsulesFrame(t0 + 20); check(g_capClouds.empty(), "...nothing of it is kept (152, 3086)");
    make(); g_cp.crush = false; Kill(item[1]->go); s = gone(); if (!s.empty()) ReadMessage(s);
    check(s.size() == 13 && g_cp.shown.empty(), "an item that's gone for another reason: no byte more, no burst (152, 3087)");
    make(); g_friendHidden = true; Wr w; w.u8(NM_GONE), w.u32(5401), w.u32(3), w.u32(7), w.u8(2); ReadMessage(w.s); check(g_cp.shown.empty(), "a friend who isn't in this level: no burst here (152, 3088)"); g_friendHidden = false;
    make(); Wr x; x.u8(NM_GONE), x.u32(5401), x.u32(3), x.u32(7), x.u8(9); ReadMessage(x.s); check(g_cp.shown.empty(), "a hand nobody has: no burst (152, 3089)");
    il2cpp_runtime_invoke = g_cpWas; il2cpp_array_new = arrWas; orig_CapUpdate = origWas; CAP = capWas; IT = itWas; H = hWas; g_netLevel = levelWas; E.peerSession = peerWas; g_mySession = mineWas; g_smooth[2] = smoothWas; g_friendHidden = hidWas; g_net.clear(); M.out.clear();
}
static void MenuTextTest(const std::function<void(bool, const char*)>& check) {
    auto was = g_texts; g_texts.clear();
    check(!strcmp(TX("Host"), "Host") && TF("Players {1}/{2}", {"2", "4"}) == "Players 2/4", "no file: the menus say what's in the code (3090)");
    FILE* f = tmpfile();
    fputs("\xEF\xBB\xBF# comment\r\n[Host]\r\nMake a lobby\r\n\r\n[One|two]\r\nOne, two|three  \r\n[{1} went to {2}]\r\n{2}: here comes {1}\r\n[Join]\r\nJoin\r\n[Left]\r\n[Right]\r\nRight side\r\n", f); rewind(f);
    TextsRead(f); fclose(f);
    check(!strcmp(TX("Host"), "Make a lobby") && !strcmp(TX("Join"), "Join") && g_texts.size() == 4, "a changed text is shown, an unchanged one isn't kept (3091)");
    check(!strcmp(TX("One\ntwo"), "One, two\nthree"), "...with its new lines (3092)");
    check(TF("{1} went to {2}", {"{2}", "the Hub"}) == "the Hub: here comes {2}", "...names and numbers in another order, and a name is never read as one of them (3093)");
    check(!strcmp(TX("Left"), "Left") && !strcmp(TX("Right"), "Right side"), "...a line left out: that text stays as it was (3094)");
    check(TF("Page {1}{3}", {"3"}) == "Page 3" && TextPlace("Facility - The Yard") == "Facility - The Yard" && TextPlace("Hub") == "Hub", "a number too many shows nothing; places are shown as they are (3095)");
    g_texts = was;
}
