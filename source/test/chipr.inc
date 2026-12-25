// 93: a vending machine's chip slots and ChipR's upload panel, part of the "level" scenario
static FClass kVendoCh{"Vendo"}, kChSock{"CHIPSocket"}, kChLight{"CHIPSocketLight"}, kChipRA{"ChipR"}, kChPanel{"UploadPanel"}, kChText{"TMP_Text"}, kChBtn{"Button"};
static FObj *g_chVendo, *g_chSock[3], *g_chApp, *g_chPanel, *g_chBar[3];
static int g_chIns = 0, g_chOuts = 0, g_chAlarms = 0, g_chReloads = 0, g_chLooks = 0;
static FObj* ChChip(int i) { FObj* c = FLD(g_chSock[i], 0x20, FObj*); return c && c->cached ? c : nullptr; }
static FObj* ChIn(int i) { FObj* c = ChChip(i); return c ? CompOf(c->go, &kStorable) : nullptr; }  // the Storable in slot i
static bool ChIs(int i, const char* def) { FObj* s = ChIn(i); return s && FLD(s, O_ST_DEF, FObj*)->name == def; }
static bool ChHeldStill(int i) { FObj* s = ChIn(i); return s && VrbOf(s)->kin && s->forceOff; }  // forceOff: the Storable is switched off
static bool ChInsert(FObj* so, FObj* chip, bool has, float at) {  // CHIPSocket.InsertChip
    FObj *was = FLD(so, 0x20, FObj*), *st = CompOf(chip->go, &kStorable);
    if ((was && was->cached) || FLD(so, 0x2d, bool)) return false;
    if (!has && !InterOf(st)->held) return false;
    FLD(so, 0x20, FObj*) = chip; VrbOf(st)->kin = true; st->forceOff = true;
    FLD(so, 0x28, float) = has ? at : 1.f; FLD(so, 0x2c, bool) = FLD(so, 0x28, float) < 0.1f; g_chIns++;
    FLD(so, 0x40, float) = has ? 1 : 0; if (has) chip->go->pos = so->go->pos;  // with a place given: there at once
    return true;
}
static void ChUpdate(bool removed) {  // Vendo.UpdateChips
    g_chLooks++;
    if (!removed) return;
    g_chAlarms++; FLD(g_chVendo, 0x28, bool) = true; for (auto* s : g_chSock) FLD(s, 0x2d, bool) = true;
}
static FObj* ChRemove(FObj* so) {  // CHIPSocket.RemoveChip
    FObj* c = FLD(so, 0x20, FObj*); if (!c || !c->cached || FLD(so, 0x2d, bool)) return nullptr;
    FLD(so, 0x20, FObj*) = nullptr; FLD(so, 0x2c, bool) = false; FObj* st = CompOf(c->go, &kStorable); VrbOf(st)->kin = false; st->forceOff = false;
    g_chOuts++; if (g_chAlarmed) ChUpdate(true); else ChUpdate(false);
    return c;
}
static void ChRun() {  // CHIPSocket.Update: a chip nobody holds stays where the slot has it
    for (auto* s : g_chSock) if (FObj* c = FLD(s, 0x20, FObj*)) if (c->cached) { FObj* st = CompOf(c->go, &kStorable);
        if (!InterOf(st)->held) c->go->pos = {s->go->pos.x, s->go->pos.y, s->go->pos.z + 0.1f * FLD(s, 0x28, float)}; }
}
static bool ChiprInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    if (!CPR.ok) return false;
    if (m == CPR.mInsert) { struct N { bool has; float v; }* n = (N*)a[1]; ChInsert((FObj*)self, (FObj*)a[0], n->has, n->v); return true; }
    if (m == CPR.mRemove) { *out = (Il2CppObject*)ChRemove((FObj*)self); return true; }
    if (m == CPR.mUpdateChips) { ChUpdate(*(bool*)a[0]); return true; }
    if (m == CPR.mLock) { FLD((FObj*)self, 0x2d, bool) = *(bool*)a[0]; return true; }
    if (m == CPR.mEnable) { ((FObj*)self)->forceOff = !*(bool*)a[0]; return true; }
    if (m == CPR.mLight) return true;
    if (m == CPR.mReload) { g_chReloads++; FLD(FLD(g_chApp, 0x28, FObj*), 0x28, bool) = true; return true; }
    if (m == CPR.mSetText) { FLD((FObj*)self, 0x20, void*) = a[0]; return true; }
    if (m == CPR.mInteractable) { FLD((FObj*)self, 0x28, bool) = *(bool*)a[0]; return true; }
    return false;
}
static FObj* ChLevelChip(int slot, const char* def) {  // Vendo.SpawnChip
    FObj* st = MakeItem(def, g_chSock[slot]->go->pos, 1);
    ChInsert(g_chSock[slot], CompOf(st->go, &kChipC), true, 0);
    return st;
}
static void ChiprSetup(bool host) {
    auto o = [](int off) { return (size_t)(off - 0x18 + offsetof(FObj, f)); };
    g_chVendo = New(&kVendoCh); g_chVendo->go = New(&kGO); g_chVendo->go->pos = {200, 1, 50}; std::vector<FObj*> ss;
    for (int i = 0; i < 3; i++) { FObj* s = g_chSock[i] = New(&kChSock); s->go = New(&kGO); s->go->pos = {200.f + i, 1, 50}; s->go->comps = {s}; FLD(s, 0x30, Vec3) = {0, 0, 1}; FLD(s, 0x3c, float) = 0.1f; ss.push_back(s); }
    FLD(g_chVendo, 0x20, void*) = MkArray(ss);
    g_chApp = New(&kChipRA); g_chApp->go = New(&kGO); g_chPanel = New(&kChPanel); g_chPanel->go = New(&kGO); g_chPanel->go->active = false;
    FLD(g_chApp, 0x20, FObj*) = g_chPanel; FLD(g_chApp, 0x28, FObj*) = New(&kChBtn); FLD(FLD(g_chApp, 0x28, FObj*), 0x28, bool) = true;
    FObj* tx = New(&kChText); FLD(tx, 0x20, void*) = MkStr(""); FLD(g_chPanel, 0x20, FObj*) = tx;
    std::vector<FObj*> bars; for (auto*& b : g_chBar) { b = New(&kGO); b->active = false; bars.push_back(b); }
    FLD(g_chPanel, 0x28, char*) = MkList(bars);
    g_chVendo->go->comps = {g_chVendo, g_chApp};
    ChLevelChip(0, "Item_VChipL");             // the level's, in both games
    if (host) ChLevelChip(1, "Item_VChipH");   // ...and one that only the host's level has
    CPR.tried = true; if (getenv("CHIPR_OFF")) return;
    CPR.ok = CPR.upOk = true; g_chipSettle = 1.0;
    CPR.offSockets = o(0x20); CPR.offVendoLocked = o(0x28); CPR.offChip = o(0x20); CPR.offPos = o(0x28); CPR.offLockedIn = o(0x2c); CPR.offSockLocked = o(0x2d); CPR.offAxis = o(0x30); CPR.offDist = o(0x3c);
    CPR.offVrb = o(0x20); CPR.offStorable = o(0x28); CPR.chipType = (Il2CppObject*)&kChipC; CPR.lightType = (Il2CppObject*)&kChLight; CPR.appType = (Il2CppObject*)&kChipRA;
    CPR.mUpdateChips = MI(170); CPR.mInsert = MI(171); CPR.mRemove = MI(172); CPR.mLock = MI(173); CPR.mEnable = MI(174); CPR.mLight = MI(175); CPR.mReload = MI(176); CPR.mSetText = MI(177); CPR.mInteractable = MI(178);
    CPR.mGetText = MI(+[](Il2CppObject* t, const MethodInfo*) { return FLD((FObj*)t, 0x20, Il2CppObject*); });
    CPR.offPanel = o(0x20); CPR.offButton = o(0x28); CPR.offText = o(0x20); CPR.offBars = o(0x28); CPR.offRun = o(0x30);
    VendoHere v = {}; v.h = (GcHandle)g_chVendo; v.pos = {200, 1, 50}; g_vendos.push_back(v);
}
template <class At, class Check> static void ChiprScene(bool host, double t, At at, Check check) {
    bool on = !getenv("CHIPR_OFF");
    static FObj *mineChip = nullptr, *second = nullptr;
    ChRun();
    if (at(200, 0.6)) { mineChip = MakeItem(host ? "Item_VChipA" : "Item_VChipB", {210.f + host, 1, 50}, 1); NetRegister((Il2CppObject*)VrbOf(mineChip), nullptr, "picked up");
        if (host) { second = MakeItem("Item_VChipC", {213, 1, 50}, 1); NetRegister((Il2CppObject*)VrbOf(second), nullptr, "picked up"); } }
    auto put = [&](FObj* st, int slot) { Grab(1, st); ChInsert(g_chSock[slot], CompOf(st->go, &kChipC), false, 0); FLD(g_chSock[slot], 0x28, float) = 0; Drop(1); };
    if (host && at(201, 1.5)) put(mineChip, 2);
    if (!host && at(202, 2.4)) check(!on || (ChIs(2, "Item_VChipA") && ChHeldStill(2) && Count("Item_VChipA") == 1 && fabsf(ChChip(2)->go->pos.x - 202) < 0.01f),
        "the host put a chip into a vending machine's slot: it's in the same slot here, once (93)");
    // the friend lets go of it: its owner says again what it's like
    static FObj* firstIn = nullptr; static int insWas = 0;
    if (!host && at(225, 2.45)) firstIn = ChChip(2), insWas = g_chIns;
    if (host && at(226, 2.5)) { VrbOf(mineChip)->ammo += 3; if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(mineChip))) n->dirty = true; }
    if (!host && at(227, 3.08)) check(!on || (firstIn && ChChip(2) == firstIn && g_chIns - insWas <= 1 && Count("Item_VChipA") == 1),
        "the friend's chip in a slot is told again: it stays in, it isn't taken out and put in a second time (93)");
    if (!host && at(203, 3.0)) check(!on || (ChIs(1, "Item_VChipH") && Count("Item_VChipH") == 1), "...a chip only the host's level had in a slot is here too");
    if (!host && at(204, 3.05)) check(ChIs(0, "Item_VChipL") && ChIn(0) && Count("Item_VChipL") == 1, "...and one the level gave both of you is left alone");
    if (!on) { if (host && at(205, 3.6)) check(true, "(CHIPR_OFF: chip slots as before)"); return; }
    static FObj* pulled = nullptr;
    if (!host && at(206, 3.1)) { pulled = ChIn(2); if (pulled) Grab(1, pulled); }     // the joiner takes the host's chip out...
    if (!host && at(207, 3.3)) { ChRemove(g_chSock[2]); if (pulled) pulled->go->pos = {215, 1, 50}; }
    if (!host && at(208, 3.5)) { Drop(1); if (pulled) pulled->go->pos = {215, 1, 50}; }
    if (host && at(209, 4.1)) check(!ChIn(2) && g_chOuts == 1 && Count("Item_VChipA") == 1 && Live(mineChip) && !mineChip->forceOff && fabsf(mineChip->go->pos.x - 215) < 0.05f,
        "the friend took your chip out of the slot: out here too, the same chip, where they put it (93)");
    // both into one slot at once: neither has heard of the other's
    static bool puts = false;
    if (t > 4.12 && !puts) for (auto& m : g_ch.m) if (Dist(m.pos, {200, 1, 50}) < 0.5f) m.triedAt[2] = NowSec() + 100;
    if (at(210, 4.3 + (host && getenv("CHIP_LATE") ? 0.3 : 0))) { puts = true; for (auto& m : g_ch.m) m.triedAt[2] = 0; put(host ? second : mineChip, 2); }
    if (at(211, 5.4)) { check(ChIs(2, "Item_VChipC") && ChHeldStill(2) && Count("Item_VChipC") == 1, "both put a chip into one slot at once: the host's is in it, for both");
        FObj* b = Find("Item_VChipB"); check(b && Count("Item_VChipB") == 1 && !b->forceOff && fabsf(b->go->pos.z - 50) > 0.05f, "...and the other's isn't lost or doubled: it lies in front"); }
    if (at(212, 5.5)) g_chAlarmed = true;                                             // from here on: a level with an alarm
    static FObj *level = nullptr, *ownL = nullptr; static int insL = 0;
    if (host && at(228, 5.45)) ownL = ChIn(0), insL = g_chIns;
    if (host && at(229, 5.87)) check(ownL && ChIn(0) == ownL && g_chIns == insL && Count("Item_VChipL") == 1, "the friend takes hold of the level's chip in a slot: here it stays the same one, not made anew and put in again (108)");
    if (!host && at(223, 5.5)) Hover(1, ChIn(0));
    if (!host && at(213, 5.6)) { level = ChIn(0); if (level) Grab(1, level); }
    if (!host && at(214, 5.9)) { ChRemove(g_chSock[0]); if (level) level->go->pos = {217, 1, 50}; }
    if (!host && at(215, 6.1)) { Drop(1); if (level) level->go->pos = {217, 1, 50}; }
    if (at(216, 7.0)) { FObj* l = Find("Item_VChipL"); check(!ChIn(0) && Count("Item_VChipL") == 1 && l && fabsf(l->go->pos.x - 217) < 0.05f, "the level's own chip taken out by one: gone from the slot for both, and there once");
        check(FLD(g_chSock[1], 0x2d, bool) && FLD(g_chSock[2], 0x2d, bool) && FLD(g_chVendo, 0x28, bool) && ChIs(2, "Item_VChipC"), "...the other slots are locked for both, with what's in them"); }
    if (host && at(217, 7.2)) { FLD(g_chPanel, 0x30, FObj*) = New(&kObj); g_chPanel->go->active = true; g_chBar[0]->active = g_chBar[1]->active = true; FLD(FLD(g_chPanel, 0x20, FObj*), 0x20, void*) = MkStr("Glock 17"); }
    if (!host && at(218, 7.9)) check(g_chPanel->go->active && g_chBar[0]->active && g_chBar[1]->active && !g_chBar[2]->active && !FLD(FLD(g_chApp, 0x28, FObj*), 0x28, bool) &&
        ManagedToUtf8(FLD(FLD(g_chPanel, 0x20, FObj*), 0x20, Il2CppString*)) == "Glock 17", "the friend uploads on ChipR: the same panel here, and the button is off meanwhile");
    if (host && at(219, 8.1)) g_chPanel->go->active = false;
    if (!host && at(220, 8.9)) check(!g_chPanel->go->active && g_chReloads >= 1 && FLD(FLD(g_chApp, 0x28, FObj*), 0x28, bool), "...it ends with theirs, and ChipR reads its chips again");
    if (host && at(221, 9.0)) check(g_chPanel->go->active == false && g_chReloads == 0, "...and nothing of it comes back to the one who pressed it");
    if (at(222, 10.6)) check(ChIs(2, "Item_VChipC") && ChIs(1, "Item_VChipH") && !ChIn(0) && Count("Item_VChipA") + Count("Item_VChipB") + Count("Item_VChipC") + Count("Item_VChipH") + Count("Item_VChipL") == 5,
        "so far: the same chips in the same slots, five in all, none lost, none twice (93)");
    if (at(224, 13.45)) check(ChIs(2, "Item_VChipC") && ChHeldStill(2) && Count("Item_VChipC") == 1 && !ChIn(0),
        "the host went away and came back: the chip still sits in its slot, once, and the empty slot stays empty (93)");
}
