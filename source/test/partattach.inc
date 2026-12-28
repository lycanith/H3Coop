static double g_toldAfter = -1;
// Run by run_parts.sh beside "parts"
static FClass kInputC{"Input"}, kAttC{"Attachment"}, kMountC{"AttachmentMount"};
enum { AT_FITS = 0x20, AT_AT = 0x28, AT_NEAR = 0x30, AT_WAIT = 0x34, AT_ON = 0x38, AT_TURNS = 0x40, AT_RAIL = 0x44, AT_SLOT = 0x48, AT_FLIP = 0x4c, AT_INTER = 0x50, AT_SCREWED = 0x58, AT_INDEX = 0x5c };
static bool g_attachPlay = false, g_mountFull = false; static int g_attached = 0, g_collOff = 0;
static void AddAttach(FObj* go, const char* def) {  // MakeItem
    if (!g_attachPlay) return;
    if (!strcmp(def, "Item_Scope")) { FObj *a = New(&kAttC), *g = New(&kObj), *in = CompOf(go, &kInter); a->go = g->go = go; go->comps.push_back(a); FLD(a, AT_INTER, FObj*) = in; FLD(in, 0x60, char*) = MkList({g}); }
    if (!strcmp(def, "Item_Pistol")) { FObj* m = New(&kMountC); m->go = go; FLD(m, 0x20, FObj*) = CompOf(go, &kVrb); FLD(m, 0x30, void*) = MkArray({New(&kObj), New(&kObj)}); go->comps.push_back(m); }
}
static void JoinPart(FObj* a, FObj* mount) {  // Attachment onto a mount: one more body of the gun's group
    FObj *gv = FLD(mount, 0x20, FObj*), *c = FLD(gv, O_VRB_PARENT, FObj*); std::vector<FObj*> v = {gv};
    if (char* l = c ? FLD(c, O_COMP_CHILDREN, char*) : nullptr) for (int i = 0; i < *(int*)(l + 0x18); i++) if (FObj* k = ((FObj**)(*(char**)(l + 0x10) + 0x20))[i]) if (k != gv) v.push_back(k);
    v.push_back(CompOf(a->go, &kVrb)); NewGroup(v); FLD(a, AT_ON, FObj*) = mount; FLD(a, AT_FITS, bool) = false; FLD(a, AT_AT, FObj*) = nullptr;
}
static FObj* AttOf(FObj* st) { return CompOf(st->go, &kAttC); }
static void AttachUpdate(FObj* st) {  // Attachment.Update: hovering, while it's in a hand
    FObj* a = AttOf(st); int& wait = FLD(a, AT_WAIT, int); if (wait > 0) wait--;
    FObj* at = nullptr; if (InterOf(st)->held && !FLD(a, AT_ON, FObj*))
        for (auto* p : g_world) if (Live(p) && CompOf(p->go, &kMountC) && Dist2(p->go->pos, st->go->pos) < 0.15f * 0.15f) at = CompOf(p->go, &kMountC);
    FLD(a, AT_FITS, bool) = at != nullptr; FLD(a, AT_AT, FObj*) = at; FLD(a, AT_NEAR, float) = at ? fmin(1.f, FLD(a, AT_NEAR, float) + 0.05f) : 0;
}
static void AttachDrop(int h) {  // letting go: Attachment.Interactable_OnDrop
    FObj *st = FLD(g_hand[h], O_HOLD, FObj*), *a = st ? AttOf(st) : nullptr; Drop(h); if (!a) return;
    if (FLD(a, AT_FITS, bool) && FLD(a, AT_NEAR, float) >= 0.1f && FLD(a, AT_WAIT, int) <= 0) JoinPart(a, FLD(a, AT_AT, FObj*));
}
static int AttachPlay(bool netHost, double secs) {
    const bool host = netHost != (getenv("ATTACH_SWAP") != nullptr);  // who holds the pistol (ATTACH_SWAP: the joiner)
    g_attachPlay = true; NA.offAssetRef = O_DEF_REF; FLD(Def("Item_Scope"), O_DEF_REF, Il2CppString*) = MkStr("scope");
    AddAttach(Find("Item_Pistol")->go, "Item_Pistol");
    IT.mIsChildOf = MI(+[](Il2CppObject*, Il2CppObject*, const MethodInfo*) { return false; });
    PT.tried = AA.tried = AA.ok = true; AA.att = (Il2CppObject*)&kAttC; AA.mount = (Il2CppObject*)&kMountC; AA.offFits = AT_FITS; AA.offAt = AT_AT; AA.offNear = AT_NEAR; AA.offWait = AT_WAIT; AA.offOn = AT_ON; AA.offOnTurns = AT_TURNS; AA.offVrb = 0x20;
    AA.mTryFit = MI(2001); AA.mCanFit = MI(2002); AA.mAttach = MI(2003); AA.mDetach = MI(2004); AA.mColl = MI(2005);
    AO.tried = AO.ok = true; AO.offScrewed = AT_SCREWED; AO.offIndex = AT_INDEX; AO.offMounts = 0x30; AO.offFixed = 0x20; AO.offInter = AT_INTER; AO.offGps = 0x60; AO.mRoot = MI(2006); AO.mGrab = MI(2007); AO.mButton = MI(2010); AO.input = (Il2CppObject*)&kInputC; AO.offXr = 0x38; AO.offSubOf = 0x28; FLD(g_hand[1], 0x38, int) = 1;
    H.mFindByType = MI(+[](Il2CppObject* type, int, int, const MethodInfo*) -> void* { static FObj* in = New(&kInputC); return type == (Il2CppObject*)&kInputC ? MkArray({in}) : f_findByType(type, 0, 0, nullptr); });
    TU = {}; TU.tried = TU.ok = true; TU.mTotal = MI(2009);  // a mount with a thread of 5 turns
    static bool grip = false, button = false; static FObj* hp; hp = New(&kTr); g_hand[0]->rot = {0, 0, 0, 1};
    if (!host) { PT.ok = true; PT.offHover = 0x30; PT.mGrip = MI(2008); FLD(g_hand[0], 0x30, FObj*) = hp; }
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {}; box.v = true;
        if (m == AA.mTryFit) { *exc = nullptr; *(int*)a[2] = 1; *(int*)a[3] = 0; *(float*)a[5] = 0.25f; *(bool*)a[6] = true; return (Il2CppObject*)&box; }
        if (m == AA.mCanFit) { *exc = nullptr; box.v = !g_mountFull; *(float*)a[5] = *(float*)a[3]; return (Il2CppObject*)&box; }
        if (m == AA.mAttach) { *exc = nullptr; FObj* at = (FObj*)self; JoinPart(at, (FObj*)a[0]); FLD(at, AT_SLOT, int) = *(int*)a[1]; FLD(at, AT_RAIL, float) = *(float*)a[3]; FLD(at, AT_TURNS, float) = *(float*)a[5]; FLD(at, AT_FLIP, bool) = *(bool*)a[4]; g_attached++; return (Il2CppObject*)&box; }
        if (m == AA.mDetach) { *exc = nullptr; FObj* at = (FObj*)self; FLD(at, AT_ON, FObj*) = nullptr; for (auto* st : g_world) if (st->go == at->go) TakeOff(st); return (Il2CppObject*)&box; }
        if (m == TU.mTotal) { *exc = nullptr; static struct { void* k; void* mon; float f; } five = {nullptr, nullptr, 5}; return (Il2CppObject*)&five; }
        if (m == AA.mColl) { *exc = nullptr; g_collOff += !*(bool*)a[0]; return nullptr; }
        if (m == AO.mRoot) { *exc = nullptr; return (Il2CppObject*)self; }
        if (m == AO.mGrab) { *exc = nullptr; for (auto* st : g_world) if (InterOf(st) == a[0]) Grab(self == g_hand[1], st, true); return nullptr; }
        if (m == AO.mButton) { *exc = nullptr; box.v = button && *(int*)a[0] == 0 && *(int*)a[1] == 0; return (Il2CppObject*)&box; }
        if (m == PT.mGrip && m) { *exc = nullptr; box.v = grip && self == g_hand[0]; return (Il2CppObject*)&box; }
        return was(m, self, a, exc);
    };
    auto items = [&]() { int n = 0; for (auto& x : g_net) n += Live((FObj*)x.key) && ((FObj*)x.key)->go->name == "Item_Scope"; return n; };
    auto itemOf = [&](FObj* st) { return st ? NetByKey((Il2CppObject*)VrbOf(st)) : nullptr; };
    FObj *gun = Find("Item_Pistol"), *s1 = nullptr, *s2 = nullptr, *s3 = nullptr; int phase = 0; double start = NowSec(), last = start, doubled = 0, longest = 0;
    bool held1 = false, joined1 = false, one = false, theirs = false, hostOne = false, right = false, tip = false, hostAlone = false, back2 = false, lying = false, lyingHost = false, gave3 = false, seen2 = false, wasOn = false, pulled = false, offHost = false, keptOn = false, refused = false, handOn = false, along = false; Vec3 put = {};
    auto reach = [&]() { Vec3 g = Find("Item_Pistol")->go->pos; g_handT[0]->pos = {g.x, g.y + 0.05f, g.z - 0.1f}; };
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!netHost && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) { static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7; SendNoLoss(&sp, sizeof(sp)); }
        SendEvents(false);
        g_smooth[1] = {0.3f, 1.25f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        static double onAt = 0, toldAt = 0;
        if (host) {
            if (!onAt && g_attached == 1) onAt = NowSec();
            if (onAt && !toldAt && items() == 0) toldAt = NowSec(), g_toldAfter = toldAt - onAt;
            if (phase == 0 && t > 0.3) Hover(1, gun);  // seen where it lay: the friend's game puts its own away
            if (phase == 0 && t > 0.5) { phase = 1; Grab(1, gun); }
            if (phase == 1 && t > 4.0) {
                phase = 2; hostOne = g_attached == 1 && HasPart(VrbOf(gun)) && items() == 0 && Seen("Item_Scope") == 1; hostAlone = FLD(g_hand[1], O_HOLD, FObj*) == gun && !g_forceDrops && NetByKey((Il2CppObject*)VrbOf(gun))->mine;
                if (FObj* s = Find("Item_Scope")) right = FLD(AttOf(s), AT_SLOT, int) == 1 && FLD(AttOf(s), AT_RAIL, float) == 0.25f && FLD(AttOf(s), AT_FLIP, bool), tip = FLD(AttOf(s), AT_TURNS, float) == 5;
            }
            if (phase == 2 && !handOn && t > 4.1) if (FObj* s = Find("Item_Scope")) handOn = true, Grab(0, s);
            if (phase == 2 && handOn && t > (netHost ? 5.5 : 5.1) && FLD(g_hand[0], O_HOLD, FObj*)) {  // they pressed at 5.2 of this clock: your hand is on it
                keptOn = HasPart(VrbOf(gun)) && items() == 0 && g_held[0].vrb == (Il2CppObject*)VrbOf(Find("Item_Scope"));
                FObj *a = AttOf(Find("Item_Scope")), *m = New(&kMountC), *b = New(&kAttC); FLD(m, 0x28, FObj*) = a; FLD(m, 0x30, void*) = MkArray({New(&kObj)}); FLD(b, AT_ON, FObj*) = m;  // a piece mounted on the scope
                FLD(((FObj**)((char*)FLD(m, 0x30, void*) + 0x20))[0], 0x20, bool) = true;  // for good
                along = ComesOff((Il2CppObject*)b) == (Il2CppObject*)a && AttachUnder((Il2CppObject*)b) == (Il2CppObject*)a && HandAlong((Il2CppObject*)a) && !HandAlong((Il2CppObject*)b);
                Drop(0);
            }
            if (phase == 2 && t > 6.0) { phase = 3; offHost = !HasPart(VrbOf(gun)) && FLD(g_hand[1], O_HOLD, FObj*) == gun && !g_forceDrops && items() == 1; g_mountFull = true; }
            if (phase == 3 && t > 7.4) { phase = 4; g_mountFull = false; Drop(1); seen2 = g_attached == 1 && items() == 1; }
            if (phase == 4 && t > 10.1) { phase = 5; NetItem* n = NetByKey((Il2CppObject*)VrbOf(Find("Item_Pistol"))); lyingHost = n && !n->mine && HasPart(VrbOf(Find("Item_Pistol"))) && items() == 1 /* the next one, in their hand */; Grab(1, Find("Item_Pistol")); g_forceDrops = 0; }
        } else {
            if (phase == 0 && t > 1.0) { phase = 1; s1 = MakeItem("Item_Scope", {5, 1, 5}, 0); Grab(0, s1); }
            if (phase == 1 && t > 2.0) reach();
            if (phase == 1 && t > 2.5) { phase = 2; AttachDrop(0); put = s1->go->pos; joined1 = FLD(AttOf(s1), AT_ON, FObj*) != nullptr; }
            else if (phase == 2 && !held1) held1 = VrbOf(s1)->kin && Dist2(s1->go->pos, put) < 1e-4f;
            if (phase == 2 && t > 3.8) { phase = 3; FObj* p = Find("Item_Pistol"); NetItem* n = itemOf(p); theirs = n && !n->mine; one = Seen("Item_Scope") == 1 && items() == 0 && HasPart(VrbOf(p)); }
            FObj* on = phase == 3 ? Find("Item_Scope") : nullptr;  // ---- off: your hand on it, and pulled
            if (on && t > 4.3 && t < 4.7) g_hand[0]->pos = hp->pos = {on->go->pos.x, on->go->pos.y + 0.03f, on->go->pos.z}, grip = t > 4.5;
            if (on && t > 4.7 && !wasOn) wasOn = PartnerHolding(0) && !itemOf(Find("Item_Pistol"))->mine, g_hand[0]->pos.y += 0.1f, hp->pos.y += 0.1f;
            if (phase == 3 && t > 4.95 && t < 5.4 && !refused && button) refused = PartnerHolding(0) && HasPart(VrbOf(Find("Item_Pistol")));
            button = phase == 3 && ((t > 4.95 && t < 5.05) || (t > 5.45 && t < 5.55));  // pulled alone it stays on; the first press: their hand is on it
            if (phase == 3 && t > 5.8) {
                phase = 4; grip = false; s2 = FLD(g_hand[0], O_HOLD, FObj*); NetItem *n = itemOf(s2), *p = itemOf(Find("Item_Pistol"));
                pulled = wasOn && s2 && n && n->mine && Seen("Item_Scope") == 1 && p && !p->mine; g_handT[0]->pos = {5, 1, 5}; if (!s2) s2 = MakeItem("Item_Scope", {5, 1, 5}, 0), Grab(0, s2);
            }
            if (phase == 4 && t > 6.2) reach();
            if (phase == 4 && t > 6.6) { phase = 5; AttachDrop(0); }
            if (phase == 5 && t > 7.2) { phase = 6; NetItem* n = itemOf(s2); back2 = Live(s2) && n && n->mine && !VrbOf(s2)->kin && g_attachAsks.empty() && !FLD(AttOf(s2), AT_ON, FObj*); Grab(0, s2); }
            if (phase == 6 && t > 7.8) reach();
            if (phase == 6 && t > 8.4) { phase = 7; AttachDrop(0); }
            if (phase == 7 && t > 9.2) { phase = 8; NetItem* n = itemOf(Find("Item_Pistol")); lying = n && n->mine && items() == 0; g_handT[0]->pos = {5, 1, 5}; s3 = MakeItem("Item_Scope", {5, 1, 5}, 0); Grab(0, s3); }
            if (phase == 8 && t > 10.4) reach();
            if (phase == 8 && t > 10.9) { phase = 9; AttachDrop(0); }
            else if (phase == 9) { phase = 10; Grab(0, s3); }  // their game was asked a frame ago
            if (phase == 10 && t > 11.9) { phase = 11; NetItem* n = itemOf(s3); gave3 = !FLD(g_hand[0], O_HOLD, FObj*) && !(n && n->mine) && items() == 0; }
            double now = NowSec(); if (t < 4.0) { doubled = Seen("Item_Scope") > 1 ? doubled + now - last : 0; if (doubled > longest) longest = doubled; } last = now;
        }
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) if (Live(st)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        for (auto* st : g_world) if (Live(st) && AttOf(st)) {
            FObj *k = FLD(VrbOf(st), O_VRB_PARENT, FObj*), *r = k ? FLD(k, O_COMP_ROOT, FObj*) : nullptr;  // on a gun: it moves with it
            if (r && r != VrbOf(st)) { st->go->pos = {r->go->pos.x, r->go->pos.y + 0.05f, r->go->pos.z}; if (!FLD(AttOf(st), AT_ON, FObj*)) FLD(AttOf(st), AT_ON, FObj*) = CompOf(r->go, &kMountC); }
            AttachUpdate(st);
        }
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        PartnerFrame(NowSec()); AttachFrame(NowSec());
        MsgPump();
        usleep(11000);
    }
    int failures = 0; auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (attach): shared items %d, scopes %d, put on %d, longest doubled %.2f s\n", netHost ? "host" : "join", (int)g_net.size(), Seen("Item_Scope"), g_attached, longest);
    if (host) {
        check(hostOne, "the friend lets go of a scope at the pistol you hold: it's on it, once, and part of it (120)");
        printf("  (told as part of the pistol %.0f ms after it was on)\n", g_toldAfter * 1000); check(g_toldAfter >= 0 && g_toldAfter < 0.1, "3833: ...and told as part of it at once, so the friend has it to turn without a wait (120)");
        check(right, "...on the right mount, at the place on the rail and the way round they had it (120)");
        check(tip, "...on a thread it's at the tip, to be turned on by hand (120)");
        check(hostAlone, "...and the pistol never left your hand (120)");
        check(offHost, "the friend pulls it off again: it's off, the pistol never left your hand (120)");
        check(keptOn, "...not while your own hand is on it (120)");
        check(along, "...what's on it for good takes it along, and a hand on that counts too (120)");
        check(seen2, "...no room for another one: it isn't put on (120)");
        check(lyingHost, "your pistol lies there and they put one on: the pistol is theirs, one thing (120)");
        check(g_attached >= 2 && !g_forceDrops && FLD(g_hand[1], O_HOLD, FObj*), "one they grabbed again at once goes on all the same, the pistol stays in your hand (120)");
        check(g_collOff > 0, "their scope near your pistol doesn't push it away (120)");
    } else {
        check(!joined1, "your scope at the friend's pistol: this game doesn't join it to the copy (120)");
        check(held1, "...it stays at the mount until they answer (120)");
        check(theirs && one && longest < 0.3, "...then it's part of their pistol, seen once, and the pistol is still theirs (120)");
        check(refused, "pulling alone doesn't take it off, the button does, as in the game (120)");
        check(pulled, "you take it off their pistol: it's in your hand, yours, once, and the pistol is still theirs (120)");
        check(back2, "...they have no room: it's yours still, and falls (120)");
        check(lying, "onto their pistol that lies there: the pistol becomes yours, with it on (120)");
        check(gave3, "...grabbed again before the answer: your hand gives it, there's one of it (120)");
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
