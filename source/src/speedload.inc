// ==== a speedloader into the revolver your friend holds ====
// "can't put speedloaders into others revolvers"
// RevolverSpeedloaderSocket.Update takes one only while the cylinder is open, by RevolverCylinder.cranePosNrm
typedef void (*SocketFn)(Il2CppObject*, const MethodInfo*);
static struct {
    bool ok = false;
    size_t gun = 0, in = 0;                                       // RevolverSpeedloaderSocket._revolver, ._insertedSpeedloader
    const MethodInfo *mUpdate = nullptr, *mReset = nullptr;       // its Update; RevolverCylinder.ResetZPosVel (may be missing)
    SocketFn orig = nullptr;
} SPL;
static struct { uint32_t gun = 0, loader = 0; double at = -1e9; } g_spdIn;  // your speedloader that's in the cylinder of a gun of theirs
struct SpdPut { uint32_t gun, chamber, no; NetItem::ChamberState round; double at; bool yes; };
static std::vector<SpdPut> g_spdPuts;
static bool SpeedOn() { return SPL.ok && PieceOn("SPEEDLOAD_OFF"); }
static NetItem* LoaderItem(Il2CppObject* loader) {
    Il2CppObject* v = UAlive(loader) ? RefAt(loader, HL.offLoaderVrb) : nullptr;
    return UAlive(v) ? NetByKey(v) : nullptr;
}
static void hk_SpeedSocket(Il2CppObject* self, const MethodInfo* mi) {
    Il2CppObject* gun = NetOn() && UAlive(self) && SpeedOn() ? RefAt(self, SPL.gun) : nullptr;
    NetItem* n = UAlive(gun) ? NetItemAt(CallObj0(H.mCompTransform, gun)) : nullptr;
    Il2CppObject* c = n && !n->mine && !n->lookalike && CylOn() ? CylOf(gun) : nullptr;
    if (!c || CylShownOpen(c) < fmaxf(0.5f, FloatAt(c, CY.open) - 0.05f)) return SPL.orig(self, mi);
    const float was = FloatAt(c, CY.pos);
    const bool free = BoolAt(c, CY.unlocked);
    FloatAt(c, CY.pos) = 1, *(bool*)((char*)c + CY.unlocked) = true;
    SPL.orig(self, mi);
    FloatAt(c, CY.pos) = was, *(bool*)((char*)c + CY.unlocked) = free;
    NetItem* l = LoaderItem(RefAt(self, SPL.in));
    if (!l || !l->mine) return;
    if (g_spdIn.gun != n->id || g_spdIn.loader != l->id || NowSec() - g_spdIn.at > 1) NLOG("your %s is in the cylinder of your friend's %s (120)", NN(*l), NN(*n));
    g_spdIn.gun = n->id, g_spdIn.loader = l->id, g_spdIn.at = NowSec();
}
static void ChamberRedraw(NetItem& n, uint32_t k) {
    Il2CppObject* ch = ChamberOf(BarrelsOf(n), k);
    if (ch && NA.mChamberVisuals) SafeInvoke(NA.mChamberVisuals, ch, nullptr, "showing a chamber");
}
// ApplyChambers: chamber k of this copy has a round and theirs hasn't
static bool RoundPutIn(NetItem& n, uint32_t k, Il2CppObject* holder, double now) {
    for (auto& p : g_spdPuts)
        if (p.gun == n.id && p.chamber == k) return true;
    if (g_spdIn.gun != n.id || now - g_spdIn.at > 1.0 || !SpeedOn() || !PeerLive()) return false;
    const NetItem::ChamberState c = ReadChamber(holder);
    if (!c.has) return false;
    static uint32_t nos = 0x40000000u;
    g_spdPuts.push_back({n.id, k, ++nos, c, now, false});
    Wr w;
    w.u8(NM_LOAD), w.u32(n.id), w.u32(0), w.u32(g_netLevel), w.u8(LOAD_PUT), w.u32(nos);
    w.u8((uint8_t)k), w.u32(c.defHash), w.u8(c.fired);
    To to(LoadTo(n.who));
    MsgSend(w.s);
    return true;
}
static void SpeedBack(const SpdPut& p) {  // it isn't in after all
    NetItem *n = NetById(p.gun), *l = NetById(g_spdIn.loader);
    if (n && !n->mine && UAlive(n->key))
        if (Il2CppObject* h = ChamberHolder(BarrelsOf(*n), p.chamber)) WriteHolder(h, {}), ChamberRedraw(*n, p.chamber);
    bool loader = false, back = false;
    Il2CppObject* o = l && l->mine && UAlive(l->key) ? RoundCarrierOf(*l, &loader) : nullptr;
    void* slots = o && loader ? RefAt(o, HL.offSlots) : nullptr;
    for (uint32_t i = 0, c = slots ? il2cpp_array_length(slots) : 0; i < c && !back; i++) {
        Il2CppObject *s = (Il2CppObject*)ArrayAt(slots, i), *h = s ? RefAt(s, HL.offSlotHolder) : nullptr;
        if (h && ReadHolder(h).empty()) back = WriteHolder(h, {{p.round.defHash, p.round.fired}});
    }
    if (n) NLOG("...one of its rounds didn't go into your friend's %s: %s (120)", NN(*n), back ? "back in your speedloader" : "it's gone");
}
static bool SpeedAnswer(uint32_t no, bool yes) {
    for (size_t i = 0; i < g_spdPuts.size(); i++) {
        if (g_spdPuts[i].no != no) continue;
        SpdPut& p = g_spdPuts[i];
        if (yes) {  // kept a moment longer: a picture of their gun from before may still come
            p.yes = true, p.at = NowSec();
            return true;
        }
        const SpdPut was = p;
        g_spdPuts.erase(g_spdPuts.begin() + (long)i);
        SpeedBack(was);
        return true;
    }
    return false;
}
// The gun's game: their round goes into this chamber
static bool SpeedPutDo(NetItem& n, uint32_t k, uint32_t def, bool fired) {
    Il2CppObject* h = NA.chambersOk ? ChamberHolder(BarrelsOf(n), k) : nullptr;
    if (!h || ReadChamber(h).has || !WriteHolder(h, {{def, fired}})) return false;
    Il2CppObject* c = CylOn() ? CylOf(RevolverOf(n)) : nullptr;
    int at = (int)k;
    void* a[1] = {&at};
    if (c && SPL.mReset) SafeInvoke(SPL.mReset, c, a, "a round lies in its chamber");  // one thrown out before had left it half out
    ChamberRedraw(n, k);
    return true;
}
static void SpeedFrame(double now) {
    for (size_t i = g_spdPuts.size(); i-- > 0;) {
        const SpdPut p = g_spdPuts[i];
        if (now - p.at < (p.yes ? 0.4 : 2.0) && NetById(p.gun)) continue;
        g_spdPuts.erase(g_spdPuts.begin() + (long)i);
        if (!p.yes) SpeedBack(p);
    }
    if (NetItem* g = now - g_spdIn.at < 0.3 ? NetById(g_spdIn.gun) : nullptr) g->lastChamberApply = -1e9;  // looked at every picture meanwhile
    // theirs near the revolver in your hand doesn't push it about: it's lined up in their hand
    static double look = -1e9;
    if (!SpeedOn() || now - look < 0.1) return;
    look = now;
    for (auto& l : g_net) {
        if (l.mine || l.lookalike || (l.kind != NK_LEFT && l.kind != NK_RIGHT) || l.carrier != 2 || !UAlive(l.key)) continue;
        for (auto& g : g_net)
            if (g.mine && g.heldLocal && UAlive(g.key) && Dist2(GetPos(KeyTransform(g.key)), GetPos(KeyTransform(l.key))) < 0.4f * 0.4f && CylOf(RevolverOf(g))) MagMeetWant(l, KeyVrb(g.key), false, now);
    }
}
static void InstallSpeedload() {
    Il2CppClass *S = FindClass("Footlong", "RevolverSpeedloaderSocket"), *G = FindClass("Footlong", "Revolver"), *C = G ? FieldClass(G, "cylinder") : nullptr;
    if (!HL.tried) ResolveHolders();
    if (S && C && HL.loaderOk) {
        SPL.gun = FieldOff(S, "_revolver"), SPL.in = FieldOff(S, "_insertedSpeedloader"), SPL.mUpdate = FindMethod(S, "Update", 0), SPL.mReset = FindMethod(C, "ResetZPosVel", 1);
        if (SPL.gun && SPL.in && SPL.mUpdate && MethodPtr(SPL.mUpdate)) SwapMethodPtr(SPL.mUpdate, (void*)hk_SpeedSocket, (void**)&SPL.orig);
        SPL.ok = SPL.orig != nullptr;
    }
    LOG("a speedloader into your friend's revolver: %s (120)", !SPL.ok ? "missing" : PieceOn("SPEEDLOAD_OFF") ? "it goes in" : "off");
}
