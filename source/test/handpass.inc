// Part of "units": one hand on the friend's gun, the other open beside it goes through that gun only (120, src/handbody.inc)
static void HandPassTest(const std::function<void(bool, const char*)>& check) {
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke; static std::set<std::pair<void*, void*>> lets; static bool fingerOn; lets.clear(); fingerOn = false;
    const auto mmWas = MM; const auto hbWas = HB; const auto colWas = U.colliderType; const auto blWas = BL.mClosest; const auto trackWas = g_track; const size_t hcWas = NU.offHandCol; const auto h0 = g_held[0], h1 = g_held[1];
    const auto part0 = g_partHold[0], part1 = g_partHold[1]; const auto meets0 = g_heldMeets[0], meets1 = g_heldMeets[1]; const uint16_t flagsWas = g_remote.flags; const bool layersWas = g_solidLayers, cfgWas = g_cfg.handBody; const double seenWas = g_handsSeen, recvWas = g_lastRecv; const bool remoteWas = g_haveRemote;
    HeldIn inWas[2] = {g_heldIn[0], g_heldIn[1]}; for (auto& k : g_heldIn) k = HeldIn(); g_held[0] = g_held[1] = {}; Il2CppObject* playerWas = g_netPlayer; g_netPlayer = (Il2CppObject*)g_player;
    MM.tried = true; MM.mIgnore = MI(3409); MM.mTrigger = MI(3410); BL.mClosest = MI(3411); HB.mShapeOn = MI(3412); HB.tried = HB.ok = HB.bodies = true; HB.noHands = false; HB.offPalm = 0x38, HB.offFinger = 0x40, HB.offHolding = 0x21, HB.offClear = 0x22, HB.offWrist = 0x20; NU.offHandCol = 0x40; U.colliderType = (Il2CppObject*)&kMeetCol;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; union { bool v; Vec3 p; }; } box = {};
        if (m == MM.mTrigger) { *exc = nullptr; box.v = FLD((FObj*)self, 0x20, bool); return (Il2CppObject*)&box; }
        if (m == HB.mShapeOn) { *exc = nullptr; box.v = fingerOn; return (Il2CppObject*)&box; }
        if (m == BL.mClosest) { *exc = nullptr; box.p = ((FObj*)self)->go->pos; return (Il2CppObject*)&box; }
        if (m == MM.mIgnore) { *exc = nullptr; std::pair<void*, void*> k(a[0], a[1]); if (*(bool*)a[2]) lets.insert(k); else lets.erase(k); return nullptr; }
        return was(m, self, a, exc); };
    auto col = [&](FObj* o, bool trig) { FObj* c = New(&kMeetCol); c->go = o->go; o->go->comps.push_back(c); FLD(c, 0x20, bool) = trig; return c; };
    FObj *theirs = MakeItem("Item_Pistol", {700, 1, 0}, 0), *mine = MakeItem("Item_Pistol", {720, 1, 0}, 0), *table = MakeItem("Item_Can", {700.1f, 1, 0}, 0);
    FObj *gun = col(theirs, false), *latch = col(theirs, true), *mag = col(theirs, false), *own = col(mine, false), *other = col(table, false);
    g_net.clear(); g_net.reserve(8); auto add = [&](uint32_t id, FObj* o, bool my, uint8_t kind) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.mine = my; n.kind = n.curKind = kind; n.key = (Il2CppObject*)VrbOf(o); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
    add(1501, theirs, false, NK_RIGHT); add(1502, mine, true, NK_RIGHT); add(1503, table, false, NK_WORLD);
    void* hcWas0 = FLD(g_hand[0], 0x40, void*); FObj *hc = New(&kObj), *palm = New(&kMeetCol), *tip = New(&kMeetCol), *at = New(&kGO, "palm"); palm->go = tip->go = at; at->pos = {700.05f, 1, 0}; FLD(g_hand[0], 0x40, FObj*) = hc; FLD(hc, 0x38, FObj*) = palm; FLD(hc, 0x40, FObj*) = tip;
    PuppetStandIn(1, 0, nullptr, 1501); g_partHold[0] = g_partHold[1] = PartHold(); g_partHold[1].entry = 0; g_partHold[1].gun = 1501;
    double t = NowSec(); auto step = [&](float s) { t += s; MyHandPasses(t); PupPalms(); };
    step(0.01f); const bool wrist = FLD(hc, 0x20, bool); const int told = MyHandsSolid(g_netPlayer);
    check(lets.count({palm, gun}) && lets.count({tip, gun}) && lets.count({palm, mag}) && !lets.count({palm, latch}) && !lets.count({palm, other}) && !lets.count({palm, own}), "3409: your right hand is on your friend's gun: your open left one goes through that gun, and through nothing else (HANDPASS_OFF)");
    check(!wrist && (told & 5) == 5, "3410: ...it stays solid to all the rest, and your friend is told both (HANDPASS_OFF)");
    lets.erase({tip, gun}); fingerOn = true; HandPassStep(0); check(lets.count({tip, gun}), "3411: ...the game switches the finger's shape on: it goes through the gun in the same step");
    theirs->go->comps.erase(std::find(theirs->go->comps.begin(), theirs->go->comps.end(), mag)); step(0.6f); check(lets.count({palm, gun}) && !lets.count({palm, mag}), "3412: ...the magazine drops out of it: solid to your hand again");
    g_partHold[1].entry = -1; step(0.1f); const bool in = lets.count({palm, gun}); at->pos = {700.5f, 1, 0}; step(0.1f); check(in && lets.empty() && !g_handPass[0].id && (MyHandsSolid(g_netPlayer) & 4) == 0, "3413: you let go of the gun: your other hand is solid to it once it's out of it, so nothing is shoved, and no pair is left behind");
    {   // their game: the gun is yours, their left hand is the open one
        g_solidLayers = true; g_cfg.handBody = true; g_track = FriendTrack(); g_track.pace = 1; g_haveRemote = true; g_lastRecv = NowSec(); setenv("HELD_TEST", "1", 1); FObj* box[2]; HandBody bodyWas[2] = {g_handBody[0], g_handBody[1]};
        for (int h = 0; h < 2; h++) { FObj *go = New(&kGO, "hand"), *rb = New(&kVrb), *c = New(&kMeetCol); rb->go = c->go = go; go->pos = {720, 1, 0}; box[h] = c; HandBody& b = g_handBody[h]; b.go = b.tr = (Il2CppObject*)go; b.rb = (Il2CppObject*)rb; b.col = (Il2CppObject*)c; b.on = true; b.away = false; b.busyAt = -1e9; b.leftAt = 0; }
        g_heldMeets[0] = g_heldMeets[1] = HeldMeet(); g_heldMeets[1].id = 1502; NetById(1501)->kind = NK_WORLD; g_remote.flags = 3 << 4 | 1 << 6; auto theirs2 = [&](float s) { t += s; g_handsSeen = t; g_lastRecv = NowSec(); TheirHandsFrame(t); };
        theirs2(0.01f); check(g_handBody[0].on && lets.count({box[0], own}) && !lets.count({box[1], own}) && !lets.count({box[0], other}), "3414: in the game of the one who holds it: their open hand goes through that gun, it's solid to the rest (HANDPASS_OFF)");
        g_remote.flags = 3 << 4; theirs2(0.1f); const bool still = lets.count({box[0], own}); ((FObj*)(Il2CppObject*)g_handBody[0].go)->pos = {720.5f, 1, 0}; theirs2(0.1f); const bool out = lets.empty();
        g_remote.flags = 3 << 4 | 1 << 6; theirs2(0.1f); const bool again = !lets.empty(); for (auto& b : g_handBody) b.on = false; g_handsSeen = -1e9; TheirHandsFrame(t); check(still && out && again && lets.empty(), "3415: ...solid to it again once it's out, and when they're gone");
        for (int h = 0; h < 2; h++) g_handBody[h] = bodyWas[h]; unsetenv("HELD_TEST");
    }
    for (int h = 0; h < 2; h++) HandPassEnd(g_handPass[h]);
    PuppetStandInOff(); FLD(g_hand[0], 0x40, void*) = hcWas0; g_net.clear(); g_partHold[0] = part0, g_partHold[1] = part1; g_heldMeets[0] = meets0, g_heldMeets[1] = meets1; g_remote.flags = flagsWas; g_solidLayers = layersWas; g_cfg.handBody = cfgWas; g_handsSeen = seenWas; g_lastRecv = recvWas; g_haveRemote = remoteWas;
    g_heldIn[0] = inWas[0], g_heldIn[1] = inWas[1]; g_held[0] = h0, g_held[1] = h1; g_netPlayer = playerWas; il2cpp_runtime_invoke = was; MM = mmWas; HB = hbWas; U.colliderType = colWas; BL.mClosest = blWas; g_track = trackWas; NU.offHandCol = hcWas; for (FObj* o : {theirs, mine, table}) Kill(o->go);
}
// Your hand on a front grip of the friend's gun as the game takes one's own (120, src/partgrip.inc)
static void GripReachTest(const std::function<void(bool, const char*)>& check) {
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke; static FClass kGpR{"GrabPoint"}; const auto ggWas = GG; const auto mmWas = MM; const auto acWas = AC; const auto colWas = U.colliderType; const auto blWas = BL.mClosest; const size_t parWas = NA.offGpParents, vrbWas = NA.offInteractableVrb;
    const auto part0 = g_partHold[0], part1 = g_partHold[1]; const auto say0 = g_theirGrip[0], say1 = g_theirGrip[1]; const auto actsWas = g_actItems; g_partHold[0] = g_partHold[1] = PartHold(); g_actItems.clear();
    enum { G_PAR = 0x20, G_OWN = 0x28, G_OUT = 0x2c, G_TWO = 0x30, G_AREA = 0x38 };
    GG.ok = true; GG.type = (Il2CppObject*)&kGpR; GG.mNearest = nullptr; GG.mInside = MI(3420); GG.offOwnArea = G_OWN; GG.offArea = G_AREA; GG.offOutside = G_OUT; GG.offTwo = G_TWO; NA.offGpParents = G_PAR; NA.offInteractableVrb = 0x28; MM.mTrigger = MI(3421); BL.mClosest = MI(3422); U.colliderType = (Il2CppObject*)&kMeetCol;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; union { bool v; Vec3 p; }; } box = {}; FObj* o = (FObj*)self;
        if (m == MM.mTrigger) { *exc = nullptr; box.v = false; return (Il2CppObject*)&box; }
        if (m == GG.mInside) { *exc = nullptr; box.v = Dist2(o->pos, *(Vec3*)a[0]) < 0.15f * 0.15f; return (Il2CppObject*)&box; }
        if (m == BL.mClosest) { *exc = nullptr; const Vec3 h = *(Vec3*)a[0], c = o->pos; if (g_shapeOnTest && !o->active) return box.p = h, (Il2CppObject*)&box; box.p = {fmaxf(c.x - 0.3f, fminf(c.x + 0.3f, h.x)), c.y, c.z}; return (Il2CppObject*)&box; }  // a rod of 60 cm, along the gun
        return was(m, self, a, exc); };
    FObj *it = MakeItem("Item_Shotgun", {800, 1, 0}, 0), *body = VrbOf(it), *bgo = New(&kGO, "_Barrel"), *barrel = New(&kVrb), *hinge = New(&kObj), *arm = New(&kObj); barrel->go = bgo; bgo->pos = {800.4f, 1, 0}; bgo->comps.push_back(barrel);
    auto grip = [&](FObj* go, FObj* of, Vec3 p, bool own) { FObj *g = New(&kGpR), *in = New(&kInter), *at = New(&kGO, "_Grip"); FLD(in, 0x28, FObj*) = of; at->pos = p; at->active = true; g->go = at; go->comps.push_back(g); FLD(g, G_PAR, char*) = MkList({in}); FLD(g, G_OWN, bool) = own; FObj* v = New(&kObj); v->pos = p; FLD(g, G_AREA, FObj*) = v; return g; };
    FObj *rod = New(&kMeetCol); rod->go = it->go; rod->pos = {800.3f, 1, 0}; it->go->comps.push_back(rod);
    FObj *mainG = grip(it->go, body, {800, 1, 0}, false), *fore = grip(it->go, body, {800.3f, 1, 0}, true);
    g_net.clear(); g_net.reserve(4); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 1601; n.kind = n.curKind = NK_RIGHT; n.key = (Il2CppObject*)body; n.init = true;
    g_theirGrip[1] = GripSaid(); g_theirGrip[0] = GripSaid(); g_theirGrip[1].id = 1601; g_theirGrip[1].on = true; g_theirGrip[1].at = {0, 0, 0}; g_theirGrip[1].t = NowSec();
    auto at = [&](float x, float y, bool* far) { PartSpot s; const bool yes = GripReach(n, {800 + x, 1 + y, 0}, s); *far = s.reached; return yes ? (FObj*)s.gp : nullptr; };
    bool f1, f2, f3, f4, f5; FObj *near = at(0.33f, 0, &f1), *off = at(0.43f, 0.03f, &f2); at(0.5f, 0, &f3); at(0.43f, 0.12f, &f4); at(0.05f, 0, &f5);
    check(near == fore && !f1, "3416: your hand right at the front grip of your friend's gun, as before");
    check(off == fore && f2, "3417: 13 cm from its middle, on the gun: yours too, as the game takes one's own (GRIPREACH_OFF)");
    check(!f3 && !f4 && !f5, "3418: ...not out of the grip's own area, nor when your hand doesn't touch the gun, nor where their own hand is nearer");
    FLD(fore, G_OWN, bool) = false; bool f6, f7; FObj* along = at(0.55f, 0, &f6); at(0.08f, 0, &f7); check(along == fore && f6 && !f7, "3419: a grip without an area: from anywhere on the gun it's the nearest one of (GRIPREACH_OFF), their main grip counts twice as far");
    {   // a round in their hand: its shape is off, and Unity gives back the hand's own place for it
        { static FClass kSlapT{"BoltCatchReleaseTrigger"}; auto typeWas = g_slapTypes[0]; g_slapTypes[0] = (Il2CppObject*)&kSlapT; FObj* spot = New(&kSlapT); spot->go = it->go; it->go->comps.push_back(spot); const Vec3 sp = GetPos(CallObj0(H.mCompTransform, (Il2CppObject*)spot)); const bool near = SlapSpot(n, {sp.x + 0.05f, sp.y, sp.z}), far = SlapSpot(n, {sp.x + 0.12f, sp.y, sp.z}); g_slapTypes[0] = typeWas; it->go->comps.pop_back(); check(near && !far, "6032: your palm on a part that's slapped (a bolt catch) doesn't press on the gun; beside it, it does (120, SLAPPRESS_OFF)"); }
        g_shapeOnTest = MI(+[](Il2CppObject* c, const MethodInfo*) { return ((FObj*)c)->active; }); rod->active = false; bool f9, fA; at(0.55f, 0, &f9); Vec3 on; const bool push = PushMeets(n, {800.5f, 1.4f, 0}, 0.07f, &on);
        rod->active = true; at(0.55f, 0, &fA); const bool push2 = PushMeets(n, {800.5f, 1.05f, 0}, 0.07f, &on); g_shapeOnTest = nullptr;
        check(!f9 && !push && fA && push2, "3620: a shape that's switched off is touched by no hand, neither to hold on nor to push; switched on it is (120, 133)");
    }
    it->go->comps.erase(std::find(it->go->comps.begin(), it->go->comps.end(), fore)); FObj* front = grip(bgo, barrel, {800.4f, 1, 0}, true); AC.hingeOk = true; AC.offHinge = 0x20; AC.offBarrel = 0x20; FLD(arm, 0x20, FObj*) = hinge; FLD(hinge, 0x20, FObj*) = barrel; auto& act = g_actItems[1601]; act.gun = il2cpp_gchandle_new((Il2CppObject*)arm, false);
    bool f8; check(at(0.42f, 0, &f8) == front, "3420: a break action's front grip is on its barrel, a body of its own: your hand finds it, open or shut (BARRELGRIP_OFF)");
    (void)mainG; il2cpp_runtime_invoke = was; GG = ggWas; MM = mmWas; AC = acWas; U.colliderType = colWas; BL.mClosest = blWas; NA.offGpParents = parWas; NA.offInteractableVrb = vrbWas; g_partHold[0] = part0, g_partHold[1] = part1; g_theirGrip[0] = say0, g_theirGrip[1] = say1; g_actItems = actsWas; g_net.clear(); Kill(it->go);
}
