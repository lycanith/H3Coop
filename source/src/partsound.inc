// ==== the sounds and the buzz of a friend's slide or bolt under your hand, at once ====
// The bolt was drawn at your hand at once
static struct {
    bool tried = false, bolt = false, slide = false, grab = false;
    const MethodInfo *mPlay = nullptr, *mBuzz = nullptr, *mLoaded = nullptr, *mBack = nullptr, *mFore = nullptr;
    size_t bAudio = 0, bBuzz = 0, bCocks = 0, bRound = 0;          // BoltAction
    size_t sAudio = 0, sFore = 0, sBack = 0, sHit = 0, sExtr = 0, sCatch = 0;  // CyclicBolt
    size_t gAudio = 0, gBuzz = 0;                                  // GrabPoint
    size_t hGrab = 0, hRel = 0, hUp = 0, hUpL = 0, hUpC = 0, hBack = 0, hBackL = 0, hFore = 0, hForeL = 0, hDown = 0, hDownL = 0;  // AudioProfileGunHandle
    size_t zGrab = 0, zRel = 0, zFore = 0, zRear = 0, zUp = 0, zDown = 0;  // HapticProfileGunHandle
    size_t rBack[5] = {}, rFore[2] = {};                           // AudioProfileGunReceiver
    size_t pGrab[3] = {}, pRel[3] = {}, qGrab = 0, qRel = 0;       // AudioProfileGrip, HapticProfileGrip
} PS;
static bool PartSoundOn() { return PieceOn("PARTSOUND_OFF"); }
static void PartSoundResolve() {
    if (PS.tried || !il2cpp_class_from_name) return;
    PS.tried = true;
    auto snd = [](const char* n) { return FindClass("Footlong.Content", n); };
    Il2CppClass *Fm = FindClass("Footlong.FirearmModules", "FirearmModule"), *B = FindClass("Footlong.FirearmModules", "BoltAction"), *C = FindClass("Footlong.FirearmModules", "CyclicBolt"), *G = FindClass("Footlong", "GrabPoint");
    Il2CppClass *Ha = snd("AudioProfileGunHandle"), *Hz = snd("HapticProfileGunHandle"), *Rc = snd("AudioProfileGunReceiver"), *Ga = snd("AudioProfileGrip"), *Gz = snd("HapticProfileGrip");
    if (Fm) PS.mPlay = FindMethod(Fm, "PlaySound", 2), PS.mBuzz = FindMethod(Fm, "PlayHaptic", 2);
    if (B && Ha) {
        PS.bAudio = FieldOff(B, "audio"), PS.bBuzz = FieldOff(B, "haptic"), PS.bCocks = FieldOff(B, "upSoundIsCocking"), PS.bRound = FieldOff(B, "backSoundIsLoaded"), PS.mLoaded = FindMethod(B, "HasRoundInBreechOrChamber", 0);
        PS.hGrab = FieldOff(Ha, "_grab"), PS.hRel = FieldOff(Ha, "_release"), PS.hUp = FieldOff(Ha, "_upEmpty"), PS.hUpL = FieldOff(Ha, "_upLoaded"), PS.hUpC = FieldOff(Ha, "_upCocking"), PS.hBack = FieldOff(Ha, "_backEmpty");
        PS.hBackL = FieldOff(Ha, "_backLoaded"), PS.hFore = FieldOff(Ha, "_forwardEmpty"), PS.hForeL = FieldOff(Ha, "_forwardLoaded"), PS.hDown = FieldOff(Ha, "_downEmpty"), PS.hDownL = FieldOff(Ha, "_downLoaded");
        if (Hz) PS.zGrab = FieldOff(Hz, "Grab"), PS.zRel = FieldOff(Hz, "Release"), PS.zFore = FieldOff(Hz, "Forward"), PS.zRear = FieldOff(Hz, "Rear"), PS.zUp = FieldOff(Hz, "Up"), PS.zDown = FieldOff(Hz, "Down");
        PS.bolt = PS.mPlay && PS.bAudio && PS.mLoaded && PS.hUp && PS.hUpL && PS.hUpC && PS.hBack && PS.hBackL && PS.hFore && PS.hForeL && PS.hDown && PS.hDownL;
    }
    if (C && Rc) {
        PS.sAudio = FieldOff(C, "boltAudio"), PS.sFore = FieldOff(C, "canPlayForwardSound"), PS.sBack = FieldOff(C, "canPlayBackSound"), PS.sHit = FieldOff(C, "canPlayBackHitSound"), PS.sExtr = FieldOff(C, "backSoundIsExtract"), PS.sCatch = FieldOff(C, "canPlayBoltCatchSound");
        PS.mBack = FindMethod(C, "TryPlayBoltBackSound", 0), PS.mFore = FindMethod(C, "TryPlayBoltForwardSound", 0);
        const char *const back[5] = {"_boltSlideBackEmpty", "_boltSlideBackExtracting", "_boltSlideBackEmptyLoadedMagazine", "_boltSlideBackExtractingLoadedMagazine", "_boltSlideRearHit"}, *const fore[2] = {"_boltSlideForwardEmpty", "_boltSlideForwardChambering"};
        for (int i = 0; i < 5; i++) PS.rBack[i] = FieldOff(Rc, back[i]);
        for (int i = 0; i < 2; i++) PS.rFore[i] = FieldOff(Rc, fore[i]);
        PS.slide = PS.mBack && PS.mFore && PS.sAudio && PS.sFore && PS.sBack && PS.sHit && PS.sExtr && PS.sCatch;
    }
    if (G && Ga) {
        PS.gAudio = FieldOff(G, "audio"), PS.gBuzz = FieldOff(G, "haptic");
        const char *const on[3] = {"_grab", "_grabDouble", "_grabMultiple"}, *const off[3] = {"_release", "_releaseDouble", "_releaseMultiple"};
        for (int i = 0; i < 3; i++) PS.pGrab[i] = FieldOff(Ga, on[i]), PS.pRel[i] = FieldOff(Ga, off[i]);
        if (Gz) PS.qGrab = FieldOff(Gz, "Grab"), PS.qRel = FieldOff(Gz, "Release");
        PS.grab = PS.mPlay && PS.gAudio && PS.pGrab[0] && PS.pRel[0];
    }
    LOG("heard at once under your hand on a friend's gun: bolt %s, slide %s, taking hold %s; the buzz %s (120)", PS.bolt ? "yes" : "no", PS.slide ? "yes" : "no", PS.grab ? "yes" : "no", PS.mBuzz && PS.zUp ? "yes" : "no");
}
static Il2CppObject* ProfileOf(Il2CppObject* o, size_t ref) {
    Il2CppObject* a = nullptr;
    if (!o || !ref || !R.mRefGet || !((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))((char*)o + ref, &a, R.mRefGet)) return nullptr;
    return UAlive(a) ? a : nullptr;
}
static int g_partSounds = 0;  // the tests count them
// `play` may sound on the copy, and the first of theirs that's one of `kin` is left out
template <typename F> static void HeardHere(uint32_t gun, Il2CppObject* profile, std::initializer_list<size_t> kin, F play) {
    const size_t had = g_ownClicks.size();
    g_ownClickNow = gun;
    play();
    g_ownClickNow = 0, g_partSounds++;
    if (g_ownClicks.size() > had) g_handSum.clicks++;
    if (g_ownClicks.size() <= had || !profile) return;  // it had nothing to play
    OwnClick& c = g_ownClicks.back();
    for (size_t off : kin) if (off) {
        std::array<uint64_t, 2> g;
        memcpy(g.data(), (char*)profile + off, 16);
        if (g[0] || g[1]) c.kin.push_back(g);
    }
}
static double g_ownBuzz[2] = {-1e9, -1e9};  // your hand has had that buzz already: till when one of theirs is left out
static bool OwnBuzzHad(int hand, double now) {
    const bool had = now < g_ownBuzz[hand];
    g_ownBuzz[hand] = -1e9;
    return had;
}
static void BuzzHere(Il2CppObject* self, Il2CppObject* profile, size_t clip, int hand) {
    Il2CppObject* c = profile && clip ? RefAt(profile, clip) : nullptr;
    if (!PS.mBuzz || !UAlive(c)) return;
    int side = hand ? 2 : 1;
    void* a[2] = {c, &side};
    const double now = NowSec();
    g_handBusy[hand] = now;  // ForeignBuzz: it's for you
    if (SafeCall(PS.mBuzz, self, a, "a buzz under your hand")) g_ownBuzz[hand] = now + 0.3 + fmin(1.0, g_trip);
}
static void GrabHeard(NetItem& gun, Il2CppObject* gp, int hand, bool on) {
    PartSoundResolve();
    if (!PartSoundOn() || !PS.grab || !UAlive(gp)) return;
    const size_t* k = on ? PS.pGrab : PS.pRel;
    if (Il2CppObject* a = ProfileOf(gp, PS.gAudio))
        HeardHere(gun.id, a, {k[0], k[1], k[2]}, [&] {
            void* args[2] = {(char*)a + k[0], CallObj0(H.mCompTransform, gp)};
            SafeCall(PS.mPlay, gp, args, "taking hold of a friend's gun");  // it asks nothing of what it's called on
        });
    BuzzHere(gp, ProfileOf(gp, PS.gBuzz), on ? PS.qGrab : PS.qRel, hand);
}
static void BoltClicks(NetItem& gun, Il2CppObject* b, BoltHeard& s, float lift, float pull, int hand) {
    PartSoundResolve();
    if (!PartSoundOn() || !PS.bolt) return;
    const float open = BO.backAt ? FloatAt(b, BO.backAt) : 0.95f;
    if (!s.begun) s = {true, lift < 0.5f, lift >= 0.5f, pull <= open / 2, pull > open / 2};
    auto click = [&](size_t clip, size_t other, size_t third, size_t buzz) {
        if (Il2CppObject* a = ProfileOf(b, PS.bAudio))
            HeardHere(gun.id, a, {clip, other, third}, [&] {
                void* args[2] = {(char*)a + clip, CallObj0(BO.mLocal, b)};
                SafeCall(PS.mPlay, b, args, "a bolt's click");
            });
        BuzzHere(b, ProfileOf(b, PS.bBuzz), buzz, hand);
    };
    auto loaded = [&] { return BoxedBool(SafeInvoke(PS.mLoaded, b, nullptr, "is a round in it")); };
    if (s.up && lift > 0.98f) {
        s.up = false;
        const size_t c = PS.bCocks && BoolAt(b, PS.bCocks) ? PS.hUpC : loaded() ? PS.hUpL : PS.hUp;
        click(c, PS.hUp, c == PS.hUpC ? PS.hUpL : PS.hUpC, PS.zUp);
    }
    if (s.down && lift < 0.02f) s.down = false, loaded() ? click(PS.hDownL, PS.hDown, 0, PS.zDown) : click(PS.hDown, PS.hDownL, 0, PS.zDown);
    if (s.back && pull >= open) s.back = false, PS.bRound && BoolAt(b, PS.bRound) ? click(PS.hBackL, PS.hBack, 0, PS.zRear) : click(PS.hBack, PS.hBackL, 0, PS.zRear);
    if (s.fore && pull <= 0.01f) s.fore = false, loaded() ? click(PS.hForeL, PS.hFore, 0, PS.zFore) : click(PS.hFore, PS.hForeL, 0, PS.zFore);
    if (lift < 0.02f) s.up = true;
    if (lift > 0.98f) s.down = true;
    (pull > open / 2 ? s.fore : s.back) = true;
}
static void SlideClicks(NetItem& gun, Il2CppObject* b, SlideHeard& s, float pull) {
    PartSoundResolve();
    if (!PartSoundOn() || !PS.slide) return;
    if (!s.begun) s = {true, pull <= 0.5f, pull >= 0.5f};
    auto click = [&](const MethodInfo* m, size_t ready, std::initializer_list<size_t> kin) {
        const size_t all[5] = {PS.sFore, PS.sBack, PS.sHit, PS.sExtr, PS.sCatch};
        bool was[5];
        for (int i = 0; i < 5; i++) was[i] = BoolAt(b, all[i]);
        BoolAt(b, ready) = true;
        HeardHere(gun.id, ProfileOf(b, PS.sAudio), kin, [&] { SafeCall(m, b, nullptr, "a slide's click"); });
        for (int i = 0; i < 5; i++) BoolAt(b, all[i]) = was[i];  // the copy's own are as they were
    };
    if (s.back && pull >= 0.995f) s.back = false, click(PS.mBack, PS.sBack, {PS.rBack[0], PS.rBack[1], PS.rBack[2], PS.rBack[3], PS.rBack[4]});
    if (s.fore && pull <= 0.001f) s.fore = false, click(PS.mFore, PS.sFore, {PS.rFore[0], PS.rFore[1]});
    if (pull <= 0.5f) s.back = true;
    if (pull >= 0.5f) s.fore = true;
}
