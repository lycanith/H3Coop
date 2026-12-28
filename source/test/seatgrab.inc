// 3834-3838: SEATEDGRAB_OFF
static void SeatGrabTest(const std::function<void(bool, const char*)>& check) {
    enum { SG_ROOT = 3834, SG_GRAB, SG_DROP }; static int grabs, drops; static FObj* got; grabs = drops = 0; got = nullptr;
    auto ggWas = GG; auto naWas = NA; auto holdWas = IT.offHoldInteractable; auto playerWas = g_netPlayer; HeldIn inWas[2] = {g_heldIn[0], g_heldIn[1]}; static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    g_net.clear(); g_net.reserve(8); IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; FObj* hand = g_hand[1]; Drop(0); Drop(1);
    GG = {}; GG.ok = true; GG.mRoot = MI(SG_ROOT); GG.mGrab = MI(SG_GRAB); NA.mHandDrop = MI(SG_DROP); if (!NA.offGrabPoint) NA.offGrabPoint = 0x40;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        FObj* h = g_hand[1];
        if (m == GG.mRoot) { *exc = nullptr; for (auto* st : g_world) if (Live(st) && InterOf(st) == self) { FObj* r = (FObj*)KeyVrb((Il2CppObject*)VrbOf(st)); for (auto* o : g_world) if (Live(o) && VrbOf(o) == r) return (Il2CppObject*)InterOf(o); } return (Il2CppObject*)self; }
        if (m == GG.mGrab) { *exc = nullptr; grabs++; for (auto* st : g_world) if (Live(st) && InterOf(st) == a[0]) got = st, FLD(h, O_HOLD, FObj*) = st, FLD(h, O_HOLD_IN, FObj*) = InterOf(st); return nullptr; }
        if (m == NA.mHandDrop) { *exc = nullptr; drops++; FLD(h, O_HOLD, FObj*) = nullptr; FLD(h, O_HOLD_IN, FObj*) = nullptr; return nullptr; }
        return was(m, self, a, exc); };
    FObj *gun = MakeItem("Item_Pistol", {700, 1, 0}, 0), *mag = MakeItem("Item_Mag", {700, 1, 0}, 0);
    auto add = [&](uint32_t id, FObj* o, uint8_t kind, uint32_t parent, uint8_t flags) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.epoch = 1; n.kind = n.curKind = kind; n.parent = parent; n.flags = flags; n.key = (Il2CppObject*)VrbOf(o); n.handle = il2cpp_gchandle_new(n.key, false); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
    add(3801, gun, NK_WORLD, 0, 0); add(3802, mag, NK_ITEM, 3801, NF_LOCKED);
    FObj* gp = New(&kObj); auto close = [&](FObj* o) { FLD(hand, O_HOLD, FObj*) = o; FLD(hand, O_HOLD_IN, FObj*) = InterOf(o); FLD(hand, NA.offGrabPoint, FObj*) = gp; PollGrabs((Il2CppObject*)g_player); };
    // the beam
    FObj* magT = CompOf(mag->go, &kReachT); FObj* gunT = CompOf(gun->go, &kReachT); auto beam = [&] { return (FObj*)FetchInstead((Il2CppObject*)magT); };
    check(magT && gunT && beam() == gunT, "3834: your friend's gun lies there and your beam is at its magazine: the gun comes, as in the game (120)");
    NetById(3802)->flags = 0; const bool half = beam() == magT; NetById(3802)->flags = NF_LOCKED; NetById(3801)->kind = NetById(3801)->curKind = NK_RIGHT; const bool held = beam() == magT; NetById(3801)->kind = NetById(3801)->curKind = NK_WORLD; NetById(3802)->kind = NK_WORLD; const bool loose = beam() == magT; NetById(3802)->kind = NK_ITEM;
    check(half && held && loose, "3835: ...one that hangs half out, lies there by itself, or is in a gun your friend holds: as before (120)");
    // the hand
    PollGrabs((Il2CppObject*)g_player); close(mag); const NetItem *g = NetById(3801), *m = NetById(3802);
    printf("  (the hand on the magazine: gun yours %d, magazine yours %d, let go %d, grabs %d, has the %s)\n", g && g->mine, m && m->mine, drops, grabs, got == gun ? "gun" : got == mag ? "magazine" : "nothing");
    check(g && g->mine && m && m->mine && drops == 1 && grabs == 1, "3836: your hand on the magazine of their lying gun: the gun is yours, with the magazine (120)");
    check(HostOf(*m) == g, "3837: ...and the magazine stays in it (120)");
    il2cpp_runtime_invoke = was; GG = ggWas; NA = naWas; IT.offHoldInteractable = holdWas; g_netPlayer = playerWas; for (int h = 0; h < 2; h++) g_heldIn[h] = inWas[h]; FLD(hand, O_HOLD, FObj*) = nullptr; FLD(hand, O_HOLD_IN, FObj*) = nullptr; PollGrabs((Il2CppObject*)g_player); g_net.clear(); Kill(gun->go); Kill(mag->go);
}
