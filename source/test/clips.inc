// 116: a stripper clip at the rifle the other one holds (src/clips.inc)
static bool g_clipFits = false;
static void ClipsTest(const std::function<void(bool, const char*)>& check) {
    static FClass kClip{"StripperClip"}, kSock{"StripperClipSocket"}, kSockTrig{"StripperClipSocketTrigger"};
    static int own = 0, removed = 0;
    static FObj *rifle = nullptr, *clip = nullptr, *sock = nullptr;
    auto wasHL = HL; auto wasCD = CD; auto wasDrop = NA.mForceDrop; Il2CppObject* hv[2] = {g_held[0].vrb, g_held[1].vrb}; auto wasHold = g_held[0].interactable;
    const size_t wasP = NA.offVrbParent, wasR = NA.offCompoundRoot; NA.offVrbParent = 0x88, NA.offCompoundRoot = 0x20;
    static auto join = [](bool on) { FObj* k = nullptr; if (on) k = New(&kObj), FLD(k, 0x20, FObj*) = VrbOf(rifle); FLD(VrbOf(clip), 0x88, FObj*) = FLD(VrbOf(rifle), 0x88, FObj*) = k; };
    auto wasInv = il2cpp_runtime_invoke; static decltype(il2cpp_runtime_invoke) inv; inv = wasInv;
    HL.tried = HL.clipOk = true; HL.loaderOk = false; HL.clipType = (Il2CppObject*)&kClip; HL.offClipHolder = 0x20; HL.offClipVrb = 0x28;
    CD.ok = true; CD.socketType = (Il2CppObject*)&kSock; CD.offSocket = 0x20; CD.offInserted = 0x30; CD.mRemove = MI(961);
    CD.mVrb = MI(+[](Il2CppObject* s, const MethodInfo*) { return (Il2CppObject*)VrbOf(rifle); });
    static std::vector<FObj*> dropped; NA.mForceDrop = MI(962);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        if (m == CD.mRemove) { *exc = nullptr; removed++; FLD(CompOf(clip->go, &kClip), 0x30, FObj*) = nullptr; join(false); return nullptr; }
        if (m == CD.mInsert && m) { static char yes[24]; *exc = nullptr; yes[16] = g_clipFits; if (g_clipFits) FLD((FObj*)a[0], 0x30, FObj*) = (FObj*)self; return (Il2CppObject*)yes; }
        if (m == NA.mForceDrop) { *exc = nullptr; dropped.push_back((FObj*)self); return nullptr; }
        return inv(m, self, a, exc);
    };
    orig_ClipTrigger = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { own++; };
    g_net.clear(); M.out.clear();
    rifle = MakeItem("Item_Pistol", {30, 1, 30}, 0); clip = MakeItem("Item_Knife", {30, 1.1f, 30}, 0);
    FObj *c = New(&kClip), *trig = New(&kSockTrig); sock = New(&kSock);
    c->go = clip->go; clip->go->comps.push_back(c); FLD(c, 0x28, FObj*) = VrbOf(clip);
    sock->go = trig->go = rifle->go; rifle->go->comps.push_back(sock); FLD(trig, 0x20, FObj*) = sock;
    auto put = [&](bool clipMine, bool rifleMine, uint8_t rifleKind) {
        g_net.clear(); g_net.reserve(4);
        g_net.emplace_back(); NetItem& a = g_net.back(); a.id = 1160; a.key = (Il2CppObject*)VrbOf(clip); a.mine = clipMine; a.heldLocal = clipMine; a.epoch = 4; a.kind = clipMine ? NK_WORLD : NK_RIGHT;
        g_net.emplace_back(); NetItem& b = g_net.back(); b.id = 1161; b.key = (Il2CppObject*)VrbOf(rifle); b.mine = rifleMine; b.heldLocal = rifleMine; b.epoch = 4; b.kind = rifleKind;
        FObj* mine = clipMine ? clip : rifle; g_held[0].vrb = (Il2CppObject*)VrbOf(mine); g_held[0].interactable = (Il2CppObject*)InterOf(mine); g_held[1].vrb = nullptr;
        clip->go->pos = {30, 1.1f, 30}; FLD(c, 0x30, FObj*) = nullptr; join(false); dropped.clear(); own = removed = 0; M.out.clear();
    };
    auto touch = [&]() { hk_ClipTrigger((Il2CppObject*)trig, (Il2CppObject*)InterOf(clip), nullptr); return own; };
    auto claim = [&](uint32_t id) { Wr w; w.u8(NM_CLAIM), w.u32(id), w.u32(5), w.u32(g_netLevel); ReadMessage(w.s); };
    put(true, false, NK_RIGHT);
    check(touch() == 0, "your clip at the rifle your friend holds: your game doesn't put it in, so it takes no rifle (116)");
    claim(1160);
    check(!g_net[0].mine && dropped.size() == 1 && dropped[0] == InterOf(clip), "...their game did and asks for it: your hand gives it (116)");
    put(true, false, NK_RIGHT); clip->go->pos = {30, 1.1f, 31}; claim(1160);
    check(g_net[0].mine && dropped.empty(), "...a metre away from it, it stays in your hand (116)");
    put(true, false, NK_WORLD); check(touch() == 1, "...a rifle nobody holds takes it as always (116)");
    put(true, true, NK_WORLD); check(touch() == 1, "...your own too (116)");
    // the rifle's side: theirs is in your rifle and they say no
    put(false, true, NK_WORLD); g_net[0].mine = true; g_net[0].heldLocal = false; FLD(c, 0x30, FObj*) = sock; join(true);
    LoseItem(g_net[0], 6, "your friend had %s already: it stays with them");
    check(removed == 1 && dropped.empty() && !g_net[0].mine && g_net[1].mine, "their clip in your rifle stays theirs: it comes out, the rifle stays in your hand (116)");
    // 0.45: it was taken for an attachment 0.3 s after it went in, and was gone as an item: nobody could push its rounds in
    put(false, true, NK_WORLD); g_net[0].mine = true; g_net[0].heldLocal = false; FLD(c, 0x30, FObj*) = sock; join(true);
    FoldAttachments(NowSec()); FoldAttachments(NowSec() + 0.5); FoldAttachments(NowSec() + 1);
    check(NetById(1160) && NetById(1160)->mine && HostOf(*NetById(1160)) == NetById(1161) && M.out.empty(), "a clip in your rifle stays an item of its own: your friend's hand can stay on it (1650)");
    if (NetById(1160)) { check(ComesAndGoes((Il2CppObject*)VrbOf(clip)) && !ComesAndGoes((Il2CppObject*)VrbOf(rifle)), "...only the clip does, not a rifle with one in it (1651)"); DetachBody((Il2CppObject*)VrbOf(clip)); check(removed == 1 && !UAlive(FLD(c, 0x30, Il2CppObject*)), "...and it comes out of it by itself, without the rifle (1652)"); }
    // CLIPSTAY_OFF: they've just pulled it out, and it's still at the socket here
    put(false, true, NK_WORLD); g_clipOuted.id = 1160; g_clipOuted.at = NowSec(); { auto trWas = H.mCompTransform; const int in = touch(); g_clipOuted.at = NowSec() - 1; const int later = touch(); H.mCompTransform = trWas;
    check(!in && later == 1, "3242: your friend pulls the clip out of your rifle: it doesn't slip straight back in, a second later it goes in again"); }
    { // 5432: CLIPIN_OFF
      auto insWas = CD.mInsert; CD.mInsert = MI(965); put(false, true, NK_WORLD); auto ask = [&](uint32_t id) { Wr w, o; w.u32(id); Rd r(w.s); uint8_t why = 0; return ClipInDo(g_net[1], r, 1, o, why); };
      g_clipFits = false; const bool shut = ask(1160), none = ask(77); g_clipFits = true; const bool in = ask(1160) && FLD(c, 0x30, FObj*) == sock, again = ask(1160); put(false, true, NK_WORLD); clip->go->pos = {33, 1, 30}; const bool far = ask(1160);
      check(!shut && !none && in && again && !far && WhatOf(kClipInWhat), "5432: your friend's clip touches the rifle in your hand: in at the first touch; not with the bolt shut, nor from three metres away (116, CLIPIN_OFF)"); CD.mInsert = insWas; }
    { // 6026: CLIPHOVER_OFF
      auto insWas = CD.mInsert; CD.mInsert = MI(965); put(false, true, NK_WORLD); const Vec3 cWas = clip->go->pos; auto ask = [&]() { Wr w, o; w.u32(1160); w.pose({0, 0.2f, 0, 0, 0, 0, 1}); Rd r(w.s); uint8_t why = 0; return ClipInDo(g_net[1], r, 1, o, why); };
      g_clipFits = false; const bool shut = ask(); const float y0 = clip->go->pos.y; g_clipFits = true; const bool in = ask(); const float y1 = clip->go->pos.y;
      check(!shut && fabsf(y0 - cWas.y) < 1e-4f && in && fabsf(y1 - rifle->go->pos.y - 0.2f) < 1e-3f, "6026: their clip goes into your rifle as their hand has it, not as it lies here (116, CLIPHOVER_OFF)"); CD.mInsert = insWas; clip->go->pos = cWas; FLD(c, 0x30, FObj*) = nullptr; }
    { // 6027: held at the friend's rifle it asks again, until it's in or taken away
      put(true, false, NK_RIGHT); auto trWas = H.mCompTransform; const auto hv0 = g_held[0]; const Vec3 cWas = clip->go->pos; g_held[0].vrb = (Il2CppObject*)VrbOf(clip); g_clipOuted.at = -1e9; g_clipHover = {}; g_clipHover.asked = -1e9; g_clipHover.at = -1e9;
      ClipInAsk(g_net[1], g_net[0]); auto due = [&]() { g_clipHover.asked = NowSec() - 0.4; const double was = g_clipHover.asked; ClipHovers(NowSec()); return g_clipHover.asked != was; };
      const bool again = due(); clip->go->pos.y += 0.2f; const bool away = !due() && !g_clipHover.clip; clip->go->pos = cWas; const bool rest = !due();
      check(again && away && rest, "6027: a clip held at your friend's rifle is asked for again until it goes in; taken away, no more (116, CLIPHOVER_OFF)"); g_held[0] = hv0; H.mCompTransform = trWas; }
    // CLIPPASS_OFF: theirs in their hand at your rifle: through each other, and solid again when it's gone
    { auto mmWas = MM; auto ctWas = U.colliderType; auto meetWas = g_magMeet; g_magMeet.clear(); MM.tried = true; MM.mIgnore = MI(963); MM.mTrigger = MI(964); U.colliderType = (Il2CppObject*)&kObj;
      put(false, true, NK_WORLD); g_net[1].heldLocal = true; ClipPasses(NowSec()); const size_t near = g_magMeet.size(); g_magMeet.clear(); clip->go->pos = {30, 1.1f, 32}; ClipPasses(NowSec()); const size_t far = g_magMeet.size(); g_magMeet = meetWas; MM = mmWas; U.colliderType = ctWas;
      check(near == 1 && !far, "3245: a clip in one's hand at the rifle in the other's goes through it instead of shoving it; two metres off it's solid"); }
    g_net.clear(); M.out.clear(); il2cpp_runtime_invoke = wasInv; HL = wasHL; CD = wasCD; NA.mForceDrop = wasDrop; NA.offVrbParent = wasP; NA.offCompoundRoot = wasR; g_held[0].vrb = hv[0]; g_held[1].vrb = hv[1]; g_held[0].interactable = wasHold;
}
