// Part of "units": the friend's magazines are solid (0.52, src/magmeet.inc)
static FClass kMeetCol{"BoxCollider"}; static std::set<std::pair<void*, void*>> g_meetLets;
static void MagMeetTest(const std::function<void(bool, const char*)>& check) {
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke; auto mmWas = MM; auto colWas = U.colliderType; auto h0 = g_held[0], h1 = g_held[1]; const double skewWas = g_skew;
    MM.tried = true; MM.mIgnore = MI(2942); MM.mTrigger = MI(2943); U.colliderType = (Il2CppObject*)&kMeetCol; g_meetLets.clear(); g_magMeet.clear(); g_net.clear(); g_net.reserve(8);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {};
        if (m == MM.mTrigger) { *exc = nullptr; box.v = FLD((FObj*)self, 0x20, bool); return (Il2CppObject*)&box; }
        if (m == MM.mIgnore) { *exc = nullptr; std::pair<void*, void*> k(a[0], a[1]); if (*(bool*)a[2]) g_meetLets.insert(k); else g_meetLets.erase(k); return nullptr; }
        return was(m, self, a, exc); };
    auto col = [&](FObj* o, bool trig) { FObj* c = New(&kMeetCol); c->go = o->go; o->go->comps.push_back(c); FLD(c, 0x20, bool) = trig; return c; };
    FObj *mine = MakeItem("Item_Pistol", {600, 1, 0}, 0), *mag = MakeItem("Item_Mag", {600.1f, 1, 0}, 0), *theirs = MakeItem("Item_Pistol", {610, 1, 0}, 0), *seated = MakeItem("Item_Mag", {610, 0.9f, 0}, 0);
    FObj *mineC = col(mine, false), *latch = col(mine, true), *magC = col(mag, false), *theirsC = col(theirs, false), *seatedC = col(seated, false);
    auto add = [&](uint32_t id, FObj* o, bool my, uint8_t kind, uint32_t parent) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.mine = my; n.kind = n.curKind = kind; n.parent = parent; n.key = (Il2CppObject*)VrbOf(o); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
    add(1401, mine, true, NK_WORLD, 0); add(1402, mag, false, NK_LEFT, 0); add(1403, theirs, false, NK_RIGHT, 0); add(1404, seated, false, NK_ITEM, 1403);
    HeldIn inWas[2] = {g_heldIn[0], g_heldIn[1]}; for (auto& k : g_heldIn) k = HeldIn(); g_heldIn[0].id = 1402; g_heldIn[0].free = true; g_heldIn[1].id = 1403; g_heldIn[1].free = true;
    g_held[0].vrb = (Il2CppObject*)VrbOf(mine); g_held[1].vrb = nullptr;
    auto step = [&]() { g_skew += 0.02; for (auto& n : g_net) if (UAlive(n.key)) n.cur = GoPose(KeyGo(n.key)); NudgeKids(); };
    step(); NetItem &m = *NetById(1402), &s = *NetById(1404);
    check(!m.passBy && g_meetLets.count({magC, mineC}) && !g_meetLets.count({magC, latch}), "2930: a magazine in your friend's hand, at the gun in yours: it goes through that gun only, the rest meets it, the gun's latch too");
    check(!s.passBy && g_meetLets.count({seatedC, theirsC}) && !g_meetLets.count({seatedC, mineC}), "2931: ...one that sits in their gun: only that gun doesn't meet it");
    mag->go->pos = {600.4f, 1, 0}; for (int i = 0; i < 10; i++) step(); const bool still = g_meetLets.count({magC, mineC}); mag->go->pos = {601, 1, 0}; step(); const bool apart = !g_meetLets.count({magC, mineC});
    check(still && apart && !m.passBy, "2932: ...it's solid to your gun again only when they're apart, so nothing is shoved");
    mag->go->pos = {600.1f, 1, 0}; step(); const bool back = g_meetLets.count({magC, mineC}); FLD(CompOf(mag->go, &kMagazine), O_MAG_WELL, FObj*) = CompOf(mine->go, &kWell); m.mine = true; for (int i = 0; i < 150; i++) step(); const bool in = g_meetLets.count({magC, mineC});
    FLD(CompOf(mag->go, &kMagazine), O_MAG_WELL, FObj*) = nullptr; for (int i = 0; i < 150; i++) step(); check(back && in && !g_meetLets.count({magC, mineC}), "2933: ...in a well, on its way, it stays let through; after that no pair is left behind");
    {   // the old magazine drops out of your gun while theirs is let through it
        m.mine = false; mag->go->pos = {600.1f, 1, 0}; FObj* oldC = col(mine, false); step(); const bool let = g_meetLets.count({magC, oldC}) && g_meetLets.count({magC, mineC});
        mine->go->comps.pop_back(); for (int i = 0; i < 60; i++) step(); mag->go->pos = {602, 1, 0}; for (int i = 0; i < 10; i++) step();
        check(let && !g_meetLets.count({magC, oldC}) && !g_meetLets.count({magC, mineC}), "2940: ...the old magazine that has dropped out of your gun meanwhile is solid to theirs again too");
    }
    {   // 3826: MAGSOLID_OFF
        m.mine = false; m.kind = m.curKind = NK_LEFT; mag->go->pos = {600.1f, 1, 0}; step(); int solid = 0;
        for (int phase = 0; phase < 5; phase++) { for (int i = 0; i < 12 * phase + 5; i++) step(); MagMeetAgain(1402, 1401); step(); step(); g_meetLets.erase({magC, mineC}); for (int i = 0; i < 40; i++) step(), solid += !g_meetLets.count({magC, mineC}); }
        printf("  (after the game made them solid again: %d of 200 pictures)\n", solid); check(!solid, "3826: a magazine that has just gone into a friend's gun doesn't shove it, though the game makes both solid again a moment later (121)");
        mag->go->pos = {602, 1, 0}; for (int i = 0; i < 150; i++) step(); check(!g_meetLets.count({magC, mineC}), "3827: ...and away from the gun it's solid to it again");
    }
    {   // 5433: ATTACHMEET_OFF
        static FClass kAtt{"Attachment"}; auto aaWas = AA; AA.ok = true; AA.att = (Il2CppObject*)&kAtt; auto addAtt = [&](FObj* o) { FObj* a = New(&kAtt); a->go = o->go; o->go->comps.push_back(a); };
        for (auto& x : g_magMeet) FreeHandle(x.mag), FreeHandle(x.with); g_magMeet.clear(); g_meetLets.clear(); FObj *laser = MakeItem("Item_Knife", {600.1f, 1, 0}, 0), *sight = MakeItem("Item_Knife", {610.1f, 1, 0}, 0); addAtt(laser), addAtt(sight); FObj *laserC = col(laser, false), *zone = col(laser, true), *sightC = col(sight, false);
        g_net.clear(); add(1401, mine, true, NK_WORLD, 0); add(1403, theirs, false, NK_RIGHT, 0); add(1405, laser, false, NK_LEFT, 0); add(1406, sight, true, NK_WORLD, 0); NetById(1401)->heldLocal = NetById(1406)->heldLocal = true; g_heldIn[0].id = 1405; g_heldIn[0].free = true;
        step(); const bool a = g_meetLets.count({laserC, mineC}) && !g_meetLets.count({zone, mineC}), b = g_meetLets.count({sightC, theirsC}), guns = g_meetLets.count({theirsC, mineC}); laser->go->pos = {603, 1, 0}; sight->go->pos = {613, 1, 0}; for (int i = 0; i < 10; i++) step();
        check(a && b && !guns && g_meetLets.empty(), "5433: an attachment in one's hand goes through the gun in the other's on its way to the rail, feels the rail all the same, and is solid again further off (120, ATTACHMEET_OFF)"); AA = aaWas;
    }
    g_heldIn[0] = inWas[0], g_heldIn[1] = inWas[1]; g_net.clear(); for (auto& x : g_magMeet) FreeHandle(x.mag), FreeHandle(x.with); g_magMeet.clear();
    for (FObj* o : {mine, mag, theirs, seated}) Kill(o->go); il2cpp_runtime_invoke = was; MM = mmWas; U.colliderType = colWas; g_held[0] = h0; g_held[1] = h1; g_skew = skewWas; NudgeKids();
}
