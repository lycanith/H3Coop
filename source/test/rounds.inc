// Third scenario of net_test
// The fake game's bundle works like CompoundRigidbody

static FObj* BundleOf(FObj* vrb) { FObj* c = FLD(vrb, O_VRB_PARENT, FObj*); return c && c->bundle ? c : nullptr; }
static std::vector<FObj*> ListItems(char* l) {
    std::vector<FObj*> v; if (!l) return v;
    int n = *(int*)(l + 0x18); for (int i = 0; i < n; i++) v.push_back(((FObj**)(*(char**)(l + 0x10) + 0x20))[i]);
    return v;
}
static void Recompute(FObj* comp) {
    bool k = false;
    for (FObj* v : ListItems(FLD(comp, O_COMP_CHILDREN, char*))) if (v->go && v->go->active && v->kin) k = true;
    comp->kin = k;
}
// what Throwable.TryMultiGrab -> MultiGrabInstance.Create leaves behind
static FObj* JoinBundle(std::vector<FObj*> sts) {
    FObj* comp = New(&kCompound, "Affixment Root"); comp->bundle = true;
    std::vector<FObj*> vs; for (FObj* st : sts) vs.push_back(VrbOf(st));
    FLD(comp, O_COMP_ROOT, FObj*) = vs[0]; FLD(comp, O_COMP_CHILDREN, char*) = MkList(vs);
    for (FObj* v : vs) FLD(v, O_VRB_PARENT, FObj*) = comp;
    Recompute(comp);
    return comp;
}
// RoundLoadTrigger.TryLoad: marked as loaded, out of the bundle; destroyed a moment later
static void LoadOne(FObj* st) {
    FObj* v = VrbOf(st); FObj* comp = BundleOf(v);
    FLD(CompOf(st->go, &kRoundC), O_ROUND_LOADED, bool) = true;
    if (comp) {
        std::vector<FObj*> rest; for (FObj* o : ListItems(FLD(comp, O_COMP_CHILDREN, char*))) if (o != v) rest.push_back(o);
        FLD(v, O_VRB_PARENT, FObj*) = nullptr;
        if (rest.size() == 1) FLD(rest[0], O_VRB_PARENT, FObj*) = nullptr;
        else if (FLD(comp, O_COMP_ROOT, FObj*) == v) FLD(comp, O_COMP_ROOT, FObj*) = rest[0];
        FLD(comp, O_COMP_CHILDREN, char*) = MkList(rest);
        Recompute(comp);
    }
}

static FClass kThrowR{"Throwable"};
static bool BunchLeave(void** a) {  // MultiGrabInstance.RemoveChild
    FObj* v = VrbOf(CompOf(((FObj*)a[0])->go, &kStorable)); FObj* st = CompOf(((FObj*)a[0])->go, &kStorable); bool was = FLD(CompOf(st->go, &kRoundC), O_ROUND_LOADED, bool);
    LoadOne(st); FLD(CompOf(st->go, &kRoundC), O_ROUND_LOADED, bool) = was; FLD((FObj*)a[0], 0x20, FObj*) = nullptr; (void)v; return true;
}
static int Rounds(bool host, double secs) {
    NA.roundType = (Il2CppObject*)&kRoundC; NA.offRoundLoaded = O_ROUND_LOADED; NA.mCompUpdate = MI(42);
    auto near = [](Vec3 a, Vec3 b, float d = 0.03f) { return fabsf(a.x - b.x) < d && fabsf(a.y - b.y) < d && fabsf(a.z - b.z) < d; };
    std::vector<FObj*> mine4, copies, own;
    FObj* bundle = nullptr;
    if (host) for (int i = 0; i < 4; i++) mine4.push_back(MakeItem("Item_Round", {1, 0, 1 + 0.02f * i}, 0));
    // 66: one the game can't save yet when it's picked up (just off a bundle), a moment later it can
    FObj* late = host ? MakeItem("Item_Late", {3, 0, 3}, 0) : nullptr; std::vector<FObj*> lateComps;
    if (late) { lateComps = late->go->comps; std::vector<FObj*> v; for (FObj* c : lateComps) if (c->k != &kSerRoot) v.push_back(c); late->go->comps = v; }
    // 66: a hull (fired): can't be saved either, but must not become a live round for the friend
    FX.casingOk = true; FX.roundType = (Il2CppObject*)&kRoundC; FX.offRoundData = O_ROUND_DATA;
    FObj* hull = host ? MakeItem("Item_Hull", {3.4f, 0, 3}, 0) : nullptr; FLD(Def("Item_Hull"), 0x70, char*) = MkList({New(&kRoundKind)});
    if (hull) { FObj* r = New(&kRoundC); r->go = hull->go; FLD(r, O_ROUND_DATA, FObj*) = MkRound(true); std::vector<FObj*> v; for (FObj* c : hull->go->comps) if (c->k != &kSerRoot) v.push_back(c); v.push_back(r); hull->go->comps = v; }
    // 66: one that can never be saved (a .22 shotshell), a round's kind: a real round is made of it
    FObj* never = host ? MakeItem("Item_Never", {3.2f, 0, 3}, 0) : nullptr;
    FLD(Def("Item_Never"), 0x70, char*) = MkList({New(&kRoundKind)}); NA.offDefProps = 0x70; g_lastDefScan = -1e9;  // known to both games, as every kind is
    if (never) { std::vector<FObj*> v; for (FObj* c : never->go->comps) if (c->k != &kSerRoot) v.push_back(c); never->go->comps = v; }
    uint32_t lateId = 0;
    double start = NowSec(); int phase = 0;
    std::vector<FObj*> killNext;
    bool allMine = false, noneKin = false, groupMoves = false, allThere = false, follow = false, magMade = false;
    int hostLeft = -1;
    uint32_t idBefore = 0, idMid = 0, idGrab = 0, idEnd = 0;  // new shared items take the next number
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        for (FObj* go : killNext) Kill(go);  // Destroy happens at the end of the frame
        killNext.clear();
        if (host) {
            if (phase == 0 && t > 0.5) { phase = 1; for (FObj* st : mine4) NetRegister((Il2CppObject*)VrbOf(st), nullptr, "picked up"); }
            for (size_t i = 0; i < mine4.size(); i++)  // ours lie still
                if (Live(mine4[i])) if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(mine4[i]))) if (n->mine) mine4[i]->go->pos = {1, 0, 1 + 0.02f * i};
        } else {
            if (phase == 0 && t > 1.5) {  // our copies of their four rounds
                copies.clear();
                for (FObj* st : g_world) if (Live(st) && FLD(st, O_ST_DEF, FObj*)->name == "Item_Round")
                    if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(st))) if (!n->mine) copies.push_back(st);
                if (copies.size() == 4) { phase = 1; Hover(1, copies[2]); }
            }
            if (phase == 1 && t > 1.7) { phase = 2; Grab(1, copies[2]); }
            if (phase == 2 && t > 1.75) { phase = 3; bundle = JoinBundle({copies[0], copies[1], copies[2], copies[3]}); }  // scooped up a frame later
            if (phase >= 3 && phase < 5)  // the bundle moves with the hand
                for (size_t i = 0; i < copies.size(); i++) if (Live(copies[i])) copies[i]->go->pos = {0.3f, 1.2f, 0.5f + 0.02f * i};
            if (phase == 3 && t > 2.4) {
                phase = 4;
                allMine = true, noneKin = !bundle->kin, allThere = true, follow = true;
                for (size_t i = 0; i < copies.size(); i++) {
                    NetItem* n = NetByKey((Il2CppObject*)VrbOf(copies[i]));
                    allMine &= n && n->mine;
                    noneKin &= !VrbOf(copies[i])->kin;
                    allThere &= Live(copies[i]) && copies[i]->go->active;
                    follow &= near(copies[i]->go->pos, {0.3f, 1.2f, 0.5f + 0.02f * i});
                }
                groupMoves = !bundle->kin;
            }
            if (phase == 4 && t > 2.6) { phase = 5; Drop(1); idBefore = g_netNextId; }
            if (phase >= 5 && phase < 9 && t > 2.6 + 0.1 * (phase - 4)) {  // into the magazine, one per frame: the root last
                FObj* st = copies[8 - phase];
                LoadOne(st); killNext.push_back(st->go); phase++;
            }
            if (phase == 9 && t > 3.4) {  // a bundle of our own: only the one in the hand is shared
                phase = 10; idMid = g_netNextId;
                for (int i = 0; i < 3; i++) own.push_back(MakeItem("Item_Round", {0.3f, 1.2f, 0.5f + 0.02f * i}, 0));
                JoinBundle(own);
                Hover(0, own[1]); Grab(0, own[1]);
            }
            if (phase == 10 && t > 3.8) { phase = 11; Drop(0); idGrab = g_netNextId; }
            if (phase >= 11 && phase < 14 && t > 3.8 + 0.1 * (phase - 10)) { FObj* st = own[phase == 11 ? 2 : phase == 12 ? 1 : 0]; LoadOne(st); killNext.push_back(st->go); phase++; }
            if (phase == 14 && t > 4.6) { phase = 15; idEnd = g_netNextId; }
        }
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) if (!BundleOf(VrbOf(st))) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        if (host && t > secs - 0.4 && hostLeft < 0) { hostLeft = Count("Item_Round"); magMade = Count("Item_Mag") > 0; }
        if (late && t > 0.6 && t < 0.62 && !NetByKey((Il2CppObject*)VrbOf(late))) NetRegister((Il2CppObject*)VrbOf(late), nullptr, "picked up");
        if (hull && t > 0.6 && t < 0.62 && !NetByKey((Il2CppObject*)VrbOf(hull))) NetRegister((Il2CppObject*)VrbOf(hull), nullptr, "picked up");
        if (never && t > 0.6 && t < 0.62 && !NetByKey((Il2CppObject*)VrbOf(never))) NetRegister((Il2CppObject*)VrbOf(never), nullptr, "picked up");
        if (late && t > 1.5 && !getenv("RETRY_OFF")) late->go->comps = lateComps;
        if (!host && t > 1.0 && t < 1.3) for (auto& n : g_net) if (!n.mine && n.lookalike && !lateId) lateId = n.id;
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    {  // 99: a copy leaves the bunch it's in, the others stay
        auto *tt = NA.throwableType, *go0 = (Il2CppObject*)U.GameObject; size_t tg = NA.offThrowGroup; auto* lg = NA.mLeaveGroup;
        NA.throwableType = (Il2CppObject*)&kThrowR; NA.offThrowGroup = 0x20; NA.mLeaveGroup = MI(143); U.GameObject = (Il2CppClass*)&kGO; g_bunchLeave = BunchLeave;
        std::vector<FObj*> it; for (int i = 0; i < 5; i++) it.push_back(MakeItem("Item_Round", {9, 1, 9 + 0.02f * i}, 0));
        auto bunch = [&](std::vector<FObj*> v) { FObj* comp = JoinBundle(v); for (FObj* st : v) { FObj* th = New(&kThrowR); th->go = st->go; st->go->comps.push_back(th); FLD(th, 0x20, FObj*) = comp; } return comp; };
        bunch({it[0], it[1], it[2], it[3]});
        Il2CppObject* k1 = (Il2CppObject*)VrbOf(it[1]); uint32_t w0, w1;
        int n0 = AttachedTo((Il2CppObject*)VrbOf(it[0]), &w0);
        check(DetachBody(k1) && KeyVrb(k1) == k1, "a round comes out of a bunch when the friend took it out (99)");
        FObj* comp = BundleOf(VrbOf(it[0]));  // another one in its place
        FLD(comp, O_COMP_CHILDREN, char*) = MkList(std::vector<FObj*>{VrbOf(it[0]), VrbOf(it[2]), VrbOf(it[3]), VrbOf(it[4])}); FLD(VrbOf(it[4]), O_VRB_PARENT, FObj*) = comp;
        int n1 = AttachedTo((Il2CppObject*)VrbOf(it[0]), &w1);
        check(n0 == 3 && n1 == 3 && w0 != w1, "...one that left and another that came at once are noticed (99)");
        NetItem c = {}; c.id = 0x7fff0001; c.key = (Il2CppObject*)VrbOf(it[0]); c.mine = false;
        FreeCopy(c, true);
        check(!Live(it[0]) && Live(it[2]) && Live(it[3]) && Live(it[4]), "the first of a bunch goes: the others stay, they don't go with it (99)");
        {   // 99: scooping up shells: the first is shared, the next two aren't yet (BUNCHALONE_OFF)
            std::vector<FObj*> s; for (int i = 0; i < 3; i++) s.push_back(MakeItem("Item_Round", {13, 1, 9 + 0.02f * i}, 0));
            bunch(s); uint32_t id = AddNet((Il2CppObject*)VrbOf(s[0]), nullptr, "picked up"); std::vector<std::pair<uint32_t, uint32_t>> kids;
            check(SavedAlone(*NetById(id), &kids) && kids.empty(), "the first shell of a bunch is told alone, no other packed in with it (99)");
            NetById(id)->heldLocal = true; BunchRounds();
            NetItem *b1 = NetByKey((Il2CppObject*)VrbOf(s[1])), *b2 = NetByKey((Il2CppObject*)VrbOf(s[2])); size_t had = g_net.size(); BunchRounds();
            check(b1 && b2 && g_net.size() == had, "...the others are shared by themselves, once (99)");
            for (size_t i = g_net.size(); i-- > 0;) for (FObj* x : s) if (i < g_net.size() && g_net[i].key == (Il2CppObject*)VrbOf(x)) { FreeCopy(g_net[i], false); g_net.erase(g_net.begin() + (long)i); }
            for (FObj* x : s) Kill(x->go);
        }
        {   // a whole bunch goes; and one in a pocket
            static FClass kMgi{"MultiGrabInstance"}, kPocket{"Pocket"}; NA.bunchType = (Il2CppObject*)&kMgi; NA.offBunchKids = 0x30; NA.mOutOfBunch = MI(146);
            std::vector<FObj*> b3; for (int i = 0; i < 3; i++) b3.push_back(MakeItem("Item_Round", {19, 1, 9 + 0.02f * i}, 0));
            FObj* c3 = bunch(b3); FObj* gg = New(&kGO, "MultiGrab"); c3->go = gg; gg->pos = {19, 1.1f, 9}; gg->comps = {c3};
            FObj* mgi = New(&kMgi); mgi->go = gg; gg->comps.push_back(mgi); FObj* gst = New(&kStorable); gst->go = gg;
            std::vector<FObj*> ths; for (FObj* st : b3) ths.push_back(CompOf(st->go, &kThrowR)); FLD(mgi, 0x30, char*) = MkList(ths);
            FObj *pocket = New(&kPocket), *proxy = New(&kGO, "Proxy"); proxy->pos = {30, 1, 30}; FLD(pocket, 0x20, FObj*) = proxy;
            size_t cs = NA.offCompStorable, is = NA.offInStorage, pp = NA.offPocketProxy; NA.offCompStorable = 0x68; NA.offInStorage = 0x60; NA.offPocketProxy = 0x20;
            FLD(c3, 0x68, FObj*) = gst; gst->inStorage = true; FLD(gst, 0x60, FObj*) = pocket;
            NetItem lead = {}; lead.id = 0x7fff0002; lead.key = (Il2CppObject*)VrbOf(b3[0]); lead.mine = true;
            auto* np = g_netPlayer; g_netPlayer = nullptr; ItemPlace pl = PlaceOf(lead); g_netPlayer = np;
            check(pl.kind == NK_WORLD && near({pl.rel.px, pl.rel.py, pl.rel.pz}, {30, 0.9f, 30}, 0.005f), "a bunch in a pocket: its first round is told where it is in the bunch, not in its middle (99)");
            NA.offCompStorable = cs; NA.offInStorage = is; NA.offPocketProxy = pp;
            {   // the friend's copy of it: a fan in the hand that has it, rows in a pocket and on a rack (BUNCHLINE_OFF)
                NA.offBunchHand = 0x48; NA.mBunchAlign = MI(147); NA.mBunchRows = MI(148); FLD(ths[0], 0x20, FObj*) = mgi; double t = NowSec();
                NetItem f = {}; f.id = 0x7fff0003; f.key = lead.key; f.mine = false; f.madeAt = 1; g_bunchLay.clear();
                auto as = [&](uint8_t kind, double at) { g_bunchLay.clear(); f.kind = kind; FollowBunch(f, at); FollowBunch(f, at + 0.01); return g_bunchLay; };
                std::string right = as(NK_RIGHT, t), body = as(NK_BODY, t + 1), left = as(NK_LEFT, t + 2); as(NK_BODY, t + 3); f.madeAt = 2; std::string anew = as(NK_BODY, t + 4);
                std::string thrown = as(NK_WORLD, t + 5);
                check(right == "R" && left == "L", "the friend's bunch in your game: a right hand's fan in their right hand, a left one's in the left (99)");
                check(body == "R2" && anew == "L1" && thrown == "", "...in their pocket it's lined up in rows, once, also when the copy is made anew (99)");
                f.kind = NK_RIGHT; FollowBunch(f, t + 7); g_bunchLay.clear(); f.kind = f.bunchKind = NK_WORLD; f.bunchKindAt = t - 5; f.target = {19, 1.5f, 9, 0, 0, 0, 1}; PlaceCopy(f, 0.011f, 0);
                check(g_bunchLay == "R2", "...and on a rack, where a bunch stays one (99)");
                NA.offBunchHand = 0; NA.mBunchAlign = NA.mBunchRows = nullptr;
            }
            for (FObj* th : ths) FLD(th, 0x20, FObj*) = mgi;
            StoredBunchGoes((Il2CppObject*)b3[0]); bool out3 = true; for (FObj* th : ths) out3 &= !FLD(th, 0x20, FObj*);
            check(out3, "a stack goes out of a storage that names one of its rounds: all are out of the bunch first (N2)");
            for (FObj* th : ths) FLD(th, 0x20, FObj*) = mgi;
            DestroyLater((Il2CppObject*)gg); bool told = true; for (FObj* th : ths) told &= !FLD(th, 0x20, FObj*);
            check(told && !Live(gg), "a whole bunch goes: every round is out of it first, so it can't fall apart on the way (99)");
            NA.bunchType = nullptr; NA.mOutOfBunch = nullptr;
        }
        {   // 99: the friend let go of their bunch as your hand closed on it: one is joined to your hand, the others are only on its list
            static FClass kMgi2{"MultiGrabInstance"}; size_t bk = NA.offBunchKids; NA.offBunchKids = 0x30; NA.mAffix = MI(149); NA.mAffixUpdate = MI(150);
            g_bunchJoin = [](FObj* v, FObj* to) { std::vector<FObj*> all; FObj* c = BundleOf(to); if (c) all = ListItems(FLD(c, O_COMP_CHILDREN, char*)); else all = {to}; all.push_back(v); std::vector<FObj*> sts; for (FObj* x : all) sts.push_back(CompOf(x->go, &kStorable)); JoinBundle(sts); };
            std::vector<FObj*> s, th; for (int i = 0; i < 8; i++) s.push_back(MakeItem("Item_Round", {23, 1, 9 + 0.02f * i}, 0));
            FObj* mgi = New(&kMgi2); mgi->go = New(&kGO, "MultiGrab"); std::vector<uint32_t> ids;
            for (FObj* st : s) { FObj* t = New(&kThrowR); t->go = st->go; st->go->comps.push_back(t); FLD(t, 0x20, FObj*) = mgi; th.push_back(t);
                g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 0x7ffe0000 + (uint32_t)ids.size(); x.key = (Il2CppObject*)VrbOf(st); x.mine = false; x.kind = NK_WORLD; x.following = true; VrbOf(st)->kin = true; ids.push_back(x.id); }
            FLD(mgi, 0x30, char*) = MkList(th); auto* hv = g_held[1].vrb; g_held[1].vrb = (Il2CppObject*)VrbOf(s[0]); MakeMine(ids[0]);
            TakeJoined(); int own = 0, joined = 0, loose = 0; for (int i = 0; i < 8; i++) { NetItem* x = NetById(ids[(size_t)i]); own += x && x->mine; joined += KeyVrb((Il2CppObject*)VrbOf(s[(size_t)i])) == KeyVrb((Il2CppObject*)VrbOf(s[0])); loose += !VrbOf(s[(size_t)i])->kin; }
            printf("  (of 8 shells: %d yours, %d in the hand, %d free to move)\n", own, joined, loose);
            check(own == 8 && joined == 8 && loose == 8, "a bunch let go of as your hand closes on it: all of it is yours and in your hand (99)");
            NetById(ids[3])->mine = false; FLD(th[3], 0x20, FObj*) = nullptr; th.erase(th.begin() + 3); FLD(mgi, 0x30, char*) = MkList(th); FLD(VrbOf(s[3]), O_VRB_PARENT, FObj*) = nullptr; TakeJoined();
            check(!NetById(ids[3])->mine, "...one that isn't in it any more stays the friend's (99)");
            g_held[1].vrb = hv; for (uint32_t id : ids) for (size_t i = g_net.size(); i-- > 0;) if (g_net[i].id == id) g_net.erase(g_net.begin() + (long)i);
            for (FObj* x : s) Kill(x->go); g_handBunch.clear(); g_bunchJoin = nullptr; NA.offBunchKids = bk; NA.mAffix = NA.mAffixUpdate = nullptr;
        }
        NoteLeftover((Il2CppObject*)VrbOf(it[2]));
        check(!ReallyNew((Il2CppObject*)it[2]) && ReallyNew((Il2CppObject*)it[3]), "what's left of a copy isn't shared as a new thing (99)");
        NA.throwableType = tt; U.GameObject = (Il2CppClass*)go0; NA.offThrowGroup = tg; NA.mLeaveGroup = lg; g_bunchLeave = nullptr;
    }
    {  // 69: what's in your hand as you arrive is what you brought, not the level's loot
        double was = g_playerSince; auto pick = [&](double since, Vec3 at) { g_playerSince = since; FObj* st = MakeItem("Item_Round", at, 0); static double t0; t0 = NowSec();
            Hover(0, nullptr); Grab(0, st); PollGrabs((Il2CppObject*)g_player); NetItem* n = NetByKey((Il2CppObject*)VrbOf(st)); int loot = n ? n->loot : -1; Drop(0); PollGrabs((Il2CppObject*)g_player); return loot; };
        int brought = pick(NowSec() - 0.5, {12, 1, 12}), found = pick(NowSec() - 30, {14, 1, 14}); g_playerSince = was;
        check(brought == 0 && found == 1, "the same gun brought by both isn't taken for one piece of loot (69)");
    }
    {  // 69: what the friend left lying in the Hub: their game stored it, ours mustn't as well
        FObj* st = MakeItem("Item_Round", {16, 1, 16}, 0); NetItem n = {}; n.id = 0x7ffffff0; n.key = (Il2CppObject*)VrbOf(st); n.kind = NK_WORLD; n.mine = false;
        auto was = g_net; g_net.clear(); g_net.push_back(n); TakeOverLeftBehind(true, true);
        check(g_net.empty() && !Live(st), "what the friend left lying in the Hub isn't stored by both (69)"); g_net = was;
    }
    check(memcmp(kActMagic, kBundleMagic, 4) && memcmp(kActMagic, kPartsMagic, 4), "a break action's packet can't be taken for a bundle of packets (68)");
    {  // 102: the budget, the queue for what can wait, the rates
        ByteBudget b; b.at = 100; double sent = 0, worst = 0, sec = 0; int k = 0;
        for (double t = 100; t < 110; t += 0.011) { b.Fill(t); while (b.left > 0) b.left -= 1100, sent += 1100, sec += 1100; if (++k % 91 == 0) worst = fmax(worst, sec), sec = 0; }
        check(sent > 340000 && worst < 45000, "100 KB in a second at joining: spread, never over 45 KB (102)");
        MsgChannel was = M; auto bulk = g_msgBulk; uint32_t ps = E.peerSession; M.out.clear(); g_msgBulk.clear(); if (!E.peerSession) E.peerSession = 1;
        for (int i = 0; i < 60; i++) MsgSendBulk(std::string(1000, (char)('a' + i % 26)));
        MsgSend("claim"); size_t pos = 0; while (pos < M.out.size() && M.out[pos].data != "claim") pos++;
        size_t waiting = g_msgBulk.size(); std::string first = waiting ? g_msgBulk.front() : ""; M.out.clear(); MsgFeedBulk();
        check(pos <= 8 && waiting > 50 && M.out.size() == 8 && M.out[0].data == first, "a grab doesn't wait behind the storage's pages; they keep their order (102)");
        double lb = g_budget.left, mb = g_msgBudget.left; g_budget.left = -100; g_msgBudget.left = 500; M.lastData = 50; bool own = MsgMaySend(50.01); g_msgBudget.left = -100; bool stop = !MsgMaySend(50.03), go = MsgMaySend(50.07); g_budget.left = lb; g_msgBudget.left = mb; M = was; g_msgBulk = bulk; E.peerSession = ps;
        check(own, "...and the positions can't use up the sure messages' share (102)");
        check(stop && go, "...with nothing left it waits, but never stands still (102)");
        int held = 0, worn = 0; double n1 = 0, n2 = 0; for (double t = 100; t < 101; t += 1 / 90.0) held += RateDue(&n1, t, 1 / 30.0), worn += RateDue(&n2, t, 0.1);
        check(held >= 28 && held <= 32 && worn >= 9 && worn <= 11 && !PoseMoved(NK_BODY, 1e-6f, 1) && PoseMoved(NK_BODY, 4e-5f, 1), "a held thing is told 30 times a second, a worn one 10 times and only when it moved (102)");
    }
    {  // 81: a suppressor turned on its thread
        FObj* st = MakeItem("Item_Round", {8, 1, 8}, 0); static FClass kAtt{"Attachment"}; FObj *a1 = New(&kAtt), *a2 = New(&kAtt); auto keep = TH;
        TH.tried = true; TH.ok = !getenv("THREAD_OFF"); TH.offTurns = 0x40; TH.offIs = 0x3d; TH.mSet = MI(144); g_threadSet = TH.mSet;
        NetItem o = {}, f = {}; o.key = f.key = (Il2CppObject*)VrbOf(st); o.threadBodies = f.threadBodies = 0;
        for (FObj* x : {a1, a2}) FLD(x, 0x3d, bool) = true, FLD(x, 0x40, float) = 5;
        if (TH.ok) o.threads.push_back({0, il2cpp_gchandle_new((Il2CppObject*)a1, false), 77, -1, -1e9, 0, -1e9}), f.threads.push_back({0, il2cpp_gchandle_new((Il2CppObject*)a2, false), 77, -1, -1e9, 0, -1e9});
        std::vector<PartEntry> out; bool smooth = true; int told = 0; float before = 5;
        for (int i = 0; i < 270; i++) {  // 5 turns in 2 s, then a second still
            double t = 100 + i / 90.0; FLD(a1, 0x40, float) = fmaxf(0, 5 - 2.5f * i / 90.0f); out.clear();
            if (i % 3 == 0) SendThreads(o, out, t, 0.3);
            for (auto& e : out) if (++told % 4) OnThread(f, e.nameHash, e.idx - PE_THREAD, e.lp[0], t);  // one in four lost
            ApplyThreads(f, t, 1 / 90.0f); float v = FLD(a2, 0x40, float); smooth &= v <= before + 1e-4f && before - v < 0.2f; before = v;
        }
        check(told > 40 && told < 75 && smooth && fabsf(before) < 0.01f, "a suppressor screwed on turns for the other too, smoothly, to the end (81)");
        OnThread(f, 77, 0, NAN, 103); OnThread(f, 77, 0, 1e6f, 103); OnThread(f, 5, 9, 1, 103);
        check(f.threads.empty() || f.threads[0].want == 0, "...nonsense about it is dropped (81)");
        {  //  just put on it's still an item of its own; then part of the gun, with as many bodies as before
            FObj *gun = MakeItem("Item_Mag", {8, 1, 9}, 0), *sup = MakeItem("Item_Round", {8, 1, 9.1f}, 0); TH.att = (Il2CppObject*)&kAtt;
            a1->go = sup->go; sup->go->comps.push_back(a1); FLD(a1, 0x40, float) = 5; JoinBundle({gun, sup})->bundle = false;
            NetItem own = {}; own.id = 0x7fff0002; own.key = (Il2CppObject*)VrbOf(sup); own.mine = true; auto was = g_net; g_net.push_back(own);
            NetItem g = {}; g.key = (Il2CppObject*)VrbOf(gun); out.clear(); SendThreads(g, out, 200, 0.3); size_t apart = out.size();
            g_net = was; SendThreads(g, out, 200.1, 0.3); size_t part = out.size(); FLD(a1, 0x40, float) = 4; SendThreads(g, out, 200.2, 0.3);
            check(!TH.ok || (apart == 0 && part == 1 && out.size() == 2 && out[1].lp[0] == 4), "...also one that was an item of its own when it was put on (81)");
            FreeThreads(g); Kill(gun->go); Kill(sup->go);
        }
        FreeThreads(o); FreeThreads(f); TH = keep; g_threadSet = nullptr;
    }
    {  // 66/67: what's in a clip and in a speedloader goes over at once
        static FClass kClip{"StripperClip"}, kLoader{"RevolverSpeedloader"}, kSlot{"RoundSlot"}; auto keep = HL; auto was = M;
        HL.tried = true; HL.clipOk = HL.loaderOk = !getenv("HOLDERS_OFF"); HL.clipType = (Il2CppObject*)&kClip; HL.loaderType = (Il2CppObject*)&kLoader;
        HL.offClipHolder = HL.offSlots = 0x20; HL.offClipVrb = HL.offLoaderVrb = 0x28; HL.offLock = 0x30; HL.offLockTo = 0x34; HL.offSlotHolder = 0x20;
        auto holder = [](int n) { FObj* h = New(&kHolder); std::vector<FObj*> v; for (int i = 0; i < n; i++) v.push_back(MkRound(i == 0)); FLD(h, O_HOLDER_ROUNDS, char*) = MkList(v); return h; };
        auto holds = [](FObj* h) { return *(int*)(FLD(h, O_HOLDER_ROUNDS, char*) + 0x18); };
        auto clip = [&](FObj* h) { FObj *st = MakeItem("Item_Knife", {20, 1, 20}, 0), *c = New(&kClip); c->go = st->go; FLD(c, 0x20, FObj*) = h; FLD(c, 0x28, FObj*) = VrbOf(st); st->go->comps.push_back(c); return st; };
        auto loader = [&](std::vector<FObj*> hs) { FObj *st = MakeItem("Item_Knife", {20, 1, 21}, 0), *c = New(&kLoader); c->go = st->go; std::vector<FObj*> ss;
            for (FObj* h : hs) { FObj* s = New(&kSlot); FLD(s, 0x20, FObj*) = h; ss.push_back(s); } FLD(c, 0x20, void*) = MkArray(ss); FLD(c, 0x28, FObj*) = VrbOf(st); st->go->comps.push_back(c); return st; };
        auto over = [&](FObj* a, FObj* b) { NetItem x = {}, y = {}; x.key = (Il2CppObject*)VrbOf(a); y.key = (Il2CppObject*)VrbOf(b); x.mine = true; M.out.clear(); WatchRounds(x, NowSec());
            size_t sent = M.out.size(); x.lastRoundsLook = -1e9; WatchRounds(x, NowSec()); bool once = M.out.size() == sent; if (sent) { std::string s = M.out.back().data.substr(13); Rd r(s); OnRounds(r, y); once &= !r.bad && r.o == s.size(); ApplyRounds(y); }
            FreeParts(x); FreeParts(y); Kill(a->go); Kill(b->go); return sent == 1 && once; };
        FObj *c1 = holder(5), *c2 = holder(2), *s1 = holder(1), *s2 = holder(0), *t1 = holder(0), *t2 = holder(1), *copy = loader({t1, t2}); FObj* lc = CompOf(copy->go, &kLoader);
        bool a = over(clip(c1), clip(c2)), b = over(loader({s1, s2}), copy);
        check(a && holds(c1) == 5 && holds(c2) == 5, "a clip loaded by one has the same rounds in it for the other at once (66)");
        {   // 66: a clip that never was in a gun doesn't know its own body yet (CLIPSHOW_OFF)
            FObj *n1 = holder(4), *n2 = holder(0), *x1 = clip(n1), *x2 = clip(n2); FLD(CompOf(x1->go, &kClip), 0x28, FObj*) = nullptr; FLD(CompOf(x2->go, &kClip), 0x28, FObj*) = nullptr;
            auto* vt = NA.vrbType; NA.vrbType = (Il2CppObject*)&kVrb; bool o = over(x1, x2); NA.vrbType = vt;
            check(o && holds(n2) == 4, "...also one that never was in a gun (66)");
        }
        check(b && holds(t1) == 1 && holds(t2) == 0 && FLD(lc, 0x30, float) == 1 && FLD(lc, 0x34, float) == 1, "...and a speedloader slot by slot; a copy's rounds don't fall out of it (66)");
        HL = keep; M = was;
    }
    printf("%s (rounds): restores %d, shared items %d\n", host ? "host" : "join", g_restores, (int)g_net.size());
    if (host) {
        check(hostLeft == 0, "the friend loaded all four: none of ours is left lying about");
        check(!magMade, "nothing else appeared meanwhile");
    } else {
        check(allMine, "grabbing one of four bundled copies: all four are yours");
        check(noneKin && groupMoves, "...none held still, and the bundle moves (the hand isn't stuck)");
        check(allThere && follow, "...all four still there, in your hand (not moved to where the friend had them)");
        check(idBefore && idMid == idBefore, "loading the four into a magazine: no new items announced");
        check(idMid && idGrab == idMid + 1, "your own bundle: shared once, as one item");
        check(idEnd && idEnd == idGrab, "...loading it into a magazine: no new items announced");
        NetItem* ln = NetById(lateId); bool lateReal = ln && !ln->lookalike && UAlive(ln->key);
        check(lateId && lateReal, "one the game couldn't save at first: a look-alike, then a real copy (66)");
        int looks = 0, nevers = 0; for (auto& n : g_net) if (!n.mine) { looks += n.lookalike; if (!n.lookalike && UAlive(n.key) && ((FObj*)n.key)->go && ((FObj*)n.key)->go->name == "Item_Never") nevers++; }
        check(looks == 1 && Count("Item_Hull") == 0, "the friend's spent hull stays a look-alike, never a live round (66)");
        check(nevers == 1 && Count("Item_Never") == 1, "one that can never be saved: a real round of its kind, once (66)");
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
