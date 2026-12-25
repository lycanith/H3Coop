// 54: the jelly gloves (GlovesFloppyFingers) on the friend's hands
static FClass kJelly{"GlovesFloppyFingers"}, kSwitch{"GloveSwitcher"};
static FObj* g_jellyDog = nullptr;
static std::vector<FObj*> g_jellyBones[2];
static std::map<FObj*, int> g_jellyHand;

static void PutJelly(int h) {  // SetGlovePerHand: the old one goes, new ones with their bones at rest
    for (auto& j : g_jellyHand) if (j.second == h) j.first->cached = nullptr;
    FObj* c = New(&kJelly); c->go = g_jellyDog; g_jellyDog->comps.push_back(c); g_jellyHand[c] = h;
    g_jellyBones[h].clear();
    for (int i = 0; i < 26; i++) { FObj* b = New(&kTr); b->pos = {i == 1 ? 0 : 0.003f, 0, i == 1 ? 0 : 0.096f}; g_jellyBones[h].push_back(b); }
    g_dog.bones[h] = MkArray(g_jellyBones[h]); g_dog.boneCount[h] = 26;
}
static void JellyLate() {  // GlovesFloppyFingers.LateUpdate
    for (auto& j : g_jellyHand) if (Live(j.first) && j.first->active) for (FObj* b : g_jellyBones[j.second]) b->pos = {0, 0, 0};
}
static float JellyLength(int h) { return g_jellyBones[h][12]->pos.z; }
static int JellyRuns() { int n = 0; for (auto& j : g_jellyHand) n += Live(j.first) && j.first->active; return n; }

template <class C> static void JellyGloves(C check) {
    const bool off = TEST_SWITCH("JELLYHAND_OFF");
    g_who = 1;
    static char type[16];
    H.gloveSwitcherType = (Il2CppObject*)&kSwitch; H.handAnimType = (Il2CppObject*)type; H.mChildCount = nullptr;
    H.mBehaviourEnabled = MI(+[](Il2CppObject* c, bool on, const MethodInfo*) { ((FObj*)c)->active = on; });
    IT.gloveOk = true; IT.springGloveType = (Il2CppObject*)&kJelly; IT.gloveDefType = (Il2CppObject*)type; IT.mSetGlovePerHand = MI(190); IT.mGetProperty = MI(191);
    auto newDog = [] {
        g_jellyDog = New(&kGO, "Sosig(Clone)"); FObj* sw = New(&kSwitch); sw->go = g_jellyDog; g_jellyDog->comps.push_back(sw);
        g_dog.go = (Il2CppObject*)g_jellyDog; g_dog.visible = true;
    };
    FObj* slime = New(&kDef, "Slime Gloves"), *other = New(&kDef, "Other Slime");
    g_defs.push_back({0x511, 0, (Il2CppObject*)slime}); g_defs.push_back({0x512, 0, (Il2CppObject*)other});
    auto frames = [](int n) { for (int i = 0; i < n; i++) UpdateGhostGloves(), JellyLate(); };

    // the ghost is a copy of you in jelly gloves, and nothing has come from the friend yet
    newDog(); PutJelly(0); PutJelly(1);
    const bool had = g_haveRemoteItems; g_haveRemoteItems = false;
    frames(3);
    check((JellyRuns() == 0) == !off, "3130: a ghost copied from you in jelly gloves: their springs stop before its first picture (54)");
    check((JellyLength(0) > 0.09f && JellyLength(1) > 0.09f) == !off, "3131: ...so its hands keep their shape");
    // the friend wears them
    g_haveRemoteItems = true; g_remoteItems.wear[6] = g_remoteItems.wear[7] = 0x511;
    frames(3);
    check((JellyLength(0) > 0.09f && JellyLength(1) > 0.09f) == !off, "3132: the friend's jelly gloves aren't crumpled into the wrist");
    check((g_springGlovesOf[1] == 2), "3133: ...both were found");
    // another pair on one hand, then a new ghost
    g_remoteItems.wear[7] = 0x512;
    frames(3);
    check((JellyRuns() == 0 && JellyLength(1) > 0.09f) == !off, "3134: another glove on one hand: the same");
    newDog(); frames(3);
    check((JellyRuns() == 0 && JellyLength(0) > 0.09f && JellyLength(1) > 0.09f) == !off, "3135: ...and when the ghost is built again");
    check(g_handLookOf[1] > 0, "3136: their shape is looked at a second later");
    g_handLookOf[1] = NowSec() - 1; frames(1);
    check(g_handLookOf[1] == 0, "3137: ...once");
    g_haveRemoteItems = had;
}
