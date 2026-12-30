// ==== the friend's hand as a real hand of the game ====
// Your friend's hand is on your gun
#define H3_PUPPET 1

enum { PO_HELLO = 1, PO_ON, PO_MOVED, PO_NO, PO_OFF, PO_GAVE, PO_BROKEN };
enum { PN_NONE, PN_GUN, PN_PLACE, PN_HAND, PN_SHUT, PN_GAME, PN_LEVEL, PN_FAIL, PN_FAR };  // why not, why off
static const char* const kPupWhy[] = {"let go", "the gun isn't in that hand any more", "the place wasn't found", "their own hand is there", "the game doesn't let a hand there now", "the game took it off", "not together any more", "the made hand didn't hold", "too far away"};
static const int kPupKeys[5] = {0, 1, 3, 4, 5};  // Input.XRKeyCode: Primary, Secondary, StickButton, Trigger, Grip
static const int kPupTouch[4] = {0, 1, 4, 11};   // ...and what a finger only lies on

static struct {
    bool tried = false, ok = false, hooks = false;
    Il2CppObject *handType = nullptr, *animType = nullptr, *speedType = nullptr, *gripType = nullptr;
    const MethodInfo *mAdd = nullptr, *mCtor = nullptr, *mDrop = nullptr, *mCheck = nullptr, *mBlend = nullptr, *mModifiers = nullptr, *mAimable = nullptr, *mAxis = nullptr, *mTouch = nullptr, *mBuzz = nullptr, *mEnable = nullptr;
    size_t speed = 0, other = 0, player = 0, walker = 0, anim = 0, audio = 0, ref = 0, tip = 0, heel = 0, side = 0, hover = 0, quiet = 0, ease = 0;  // InteractionHand
    size_t aSide = 0, aPalm = 0, aTip = 0, inHands = 0, gpHands = 0, gpSlow = 0, gripGp = 0, wrist = 0;  // HandAnimator, Interactable, GrabPoint, Grip, HandCollider
    Il2CppObject* aimType = nullptr;  // FirearmAiming (may be missing: any second hand on a grip for aiming counts as steering)
    size_t aimTwo = 0, aimUp = 0, aimHand[2] = {};
    const MethodInfo* mMain = nullptr;                   // Grip.IsMainGrip
    size_t slide = 0, samples[2] = {};                   // GrabPoint.shapeAllowSliding; VelocityEstimator's measured speeds
    uintptr_t dropAt = 0;                                // where InteractionHand.Drop's code is (may be missing: PupStores)
    size_t store = 0;                                    // InteractionHand.hoveringStorage (the same)
    size_t magRels = 0, wellRels = 0, relSide = 0, wellRelSide = 0, relGp = 0;
} PU;
static const uintptr_t kPupDropSize = 0x4a4;             // its size; it asks who else holds the thing at 0x2dc
static bool PuppetWanted() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("PUPPET_OFF");
    return !off;
}
static bool PuppetOn() { return PU.ok && PuppetWanted() && g_cfg.puppetHands && PartnerOn() && GG.ok; }

#pragma pack(push, 1)
struct PupPacket {  // friend to owner
    char magic[4];
    uint32_t session, level, clock, seq;
    uint8_t hand, flags, no, touch;     // flags: PF1_...
    uint32_t gun, item, hash;           // the grab point: on which item, its name, its place on it
    float at[3];
    uint8_t keys, press[5], trig, grip;  // held now (a bit each, kPupKeys); how often each went down in this hold
    float world[3], onGun[3], drawn[3];  // the hand: in the world, on the gun; the drawn one on the grab point
    int16_t worldQ[4], onGunQ[4], drawnQ[4];
};
#pragma pack(pop)
enum { PF1_WANT = 1, PF1_TRIGGER = 2, PF1_ANYWAY = 4, PF1_MAIN = 8 };
static const char kPupMagic[4] = {'H', '3', 'H', '1'};

// ==== owner: the two puppets ====

struct PupGrip { GcHandle gp; bool main; };
struct PupSide { GcHandle h; size_t off; int was; };
struct Pup {
    Pin go, ih, an;
    GcHandle forPlayer = 0;
    // heard
    PupPacket p = {};
    uint32_t session = 0;
    double heard = -1e9;
    HeldTrack world, onGun;
    bool fromMain = false;  // onGun is from the main grip: PF1_MAIN
    // the keys of this frame
    bool key[5] = {}, was[5] = {}, down[5] = {};
    uint8_t seen[5] = {};
    // the hold
    bool on = false, tried = false;
    uint8_t no = 0;
    uint32_t gun = 0;
    GcHandle gp = 0, room = 0;  // room: the grip two hands may be on meanwhile, BothMay
    bool grip = false, aim = false, steers = false;  // on a grip; on one for aiming; the gun is turned after it just now
    int led = -1;                                    // your hand on the main grip that leads it a little (kMainLead); where it was in that
    Pose ledRel = {};
    Vec3 gap[2] = {}, gapWas[2] = {};                // how far that led it off its true place just now (place, turn); the last lead's, fading (G5)
    double gapAt = -1e9;
    PullCarry carry;                                 // from where they saw the main grip to where it is (0.52)
    double carryAt = 0;
    Vec3 shakeAt[2] = {};                            // (for the log) how evenly your gun goes with their hand on it
    int shakeN = 0;
    double shake = 0, aimShake = 0;                  // aimShake: of where the game wants it, so without what bumps into it
    float shakeMost = 0, offMost = 0;                // offMost: m from where the game wants it
    Vec3 aimAt[2] = {};
    float carried = 0;                               // m, the most (for the log)
    PullWatch sure;                                  // does the game really turn the gun after it?
    Vec3 place = {};                                 // the grab point on the gun
    std::vector<GcHandle> aimers;                    // the gun's FirearmAiming
    std::vector<PupGrip> grips;                      // the grab points of the gun's grips
    void* own = nullptr;                             // the owner's hand that was on it in the last step (only compared), and where
    Vec3 ownAt = {};
    bool measured = false;                           // its places were read from an empty hand
    double since = 0;
    std::vector<PupSide> sides;
    Vec3 last = {};
    double alone = 0;                                // since when it's the only hand on it (PupAlone)
    // something came off in its hand
    uint32_t gift = 0;
    double offSince = 0, giftAt = 0, unwanted = 0;
    int offFrames = 0;
};
static PerFriend<Pup[2]> g_pupOf;
#define g_pup g_pupOf[g_who]
static int g_pupAs = 0;      // while the fingers of puppet n - 1 are worked out: its true side is asked for
static uint32_t g_pupFrame = 0;
static PerFriend<double> g_pupPlayOf(-1);
#define g_pupPlay g_pupPlayOf[g_who]
static PerFriend<double> g_pupPlayWasOf(-1);
#define g_pupPlayWas g_pupPlayWasOf[g_who]  // the moment of the friend's clock the puppets were put at: in this step, in the last
static bool g_pupBroken = false;                  // they don't work in this game: not made any more
static int g_pupFails = 0;
static PerFriend<uint32_t> g_pupDeafOf;
#define g_pupDeaf g_pupDeafOf[g_who]  // the gun the game doesn't turn after your friend's hand (PupSure)
static struct { int bits = 0; uint32_t frame = 0; uintptr_t from = 0; double sent[2 * kMaxPlayers] = {}; } g_pupBuzz;  // from: who asked which hands to shake

static int PupKeyIndex(int key) {
    for (int i = 0; i < 5; i++) if (kPupKeys[i] == key) return i;
    return -1;
}
// A made hand's side: 2 and 3 for the friend in slot 1, 4 and 5 for slot 2, 6 and 7 for slot 3
static int PupSideNo(int h) { return 2 * g_who + h; }
static int PupWhoOf(int side) { return side >= 2 && side < 2 * kMaxPlayers ? side >> 1 : 0; }  // 0: a real hand's
static int PupOfSide(int hand) {  // which puppet's buttons are asked for (-1: a real hand's)
    if (PupWhoOf(hand)) return hand & 1;
    return g_pupAs && hand == g_pupAs - 1 ? hand : -1;
}
static bool PupPressed(int h, int key, int how) {  // how: 0 held, 1 went down, 2 went up
    const int k = PupKeyIndex(key);
    const Pup& p = g_pup[h];
    if (k < 0 || !p.on) return false;
    return how == 0 ? p.key[k] : how == 1 ? p.down[k] : p.was[k] && !p.key[k];
}
static bool PupTouched(int h, int key) {
    for (int i = 0; i < 4; i++) if (kPupTouch[i] == key) return g_pup[h].on && (g_pup[h].p.touch >> i & 1);
    return PupPressed(h, key, 0);
}
static float PupAxis(int h, int key) { return !g_pup[h].on ? 0.f : key == 4 ? g_pup[h].p.trig / 255.f : key == 5 ? g_pup[h].p.grip / 255.f : 0.f; }

typedef bool (*PupBoolFn)(Il2CppObject*, int, int, const MethodInfo*);
typedef float (*PupAxisFn)(Il2CppObject*, int, int, const MethodInfo*);
typedef Il2CppObject* (*PupPoseFn)(Il2CppObject*, int, const MethodInfo*);
typedef Pose (*PupHoldFn)(Il2CppObject*, int, const MethodInfo*);
typedef int (*PupWhoFn)(Il2CppObject*, bool, bool, const MethodInfo*);
static PupBoolFn orig_PupButton = nullptr, orig_PupDown = nullptr, orig_PupUp = nullptr, orig_PupTouch = nullptr;
static PupAxisFn orig_PupAxis = nullptr;
static PupPoseFn orig_PupPose = nullptr;
static PupHoldFn orig_PupPalm = nullptr, orig_PupController = nullptr;
static PupWhoFn orig_PupWho = nullptr;
static bool hk_PupButton(Il2CppObject* self, int key, int hand, const MethodInfo* mi) {
    const int h = PupOfSide(hand);
    Who who(PupWhoOf(hand));
    return h < 0 ? orig_PupButton(self, key, hand, mi) : PupPressed(h, key, 0);
}
static bool hk_PupDown(Il2CppObject* self, int key, int hand, const MethodInfo* mi) {
    const int h = PupOfSide(hand);
    Who who(PupWhoOf(hand));
    return h < 0 ? orig_PupDown(self, key, hand, mi) : PupPressed(h, key, 1);
}
static bool hk_PupUp(Il2CppObject* self, int key, int hand, const MethodInfo* mi) {
    const int h = PupOfSide(hand);
    Who who(PupWhoOf(hand));
    return h < 0 ? orig_PupUp(self, key, hand, mi) : PupPressed(h, key, 2);
}
static bool hk_PupTouch(Il2CppObject* self, int key, int hand, const MethodInfo* mi) {
    const int h = PupOfSide(hand);
    Who who(PupWhoOf(hand));
    return h < 0 ? orig_PupTouch(self, key, hand, mi) : PupTouched(h, key);
}
static float hk_PupAxis(Il2CppObject* self, int key, int hand, const MethodInfo* mi) {
    const int h = PupOfSide(hand);
    Who who(PupWhoOf(hand));
    return h < 0 ? orig_PupAxis(self, key, hand, mi) : PupAxis(h, key);
}
static int PupTrueSide(int hand) { return PupWhoOf(hand) ? hand & 1 : hand; }
static Il2CppObject* hk_PupPose(Il2CppObject* self, int hand, const MethodInfo* mi) { return orig_PupPose(self, PupTrueSide(hand), mi); }
static Pose hk_PupPalm(Il2CppObject* self, int hand, const MethodInfo* mi) { return orig_PupPalm(self, PupTrueSide(hand), mi); }
static Pose hk_PupController(Il2CppObject* self, int hand, const MethodInfo* mi) { return orig_PupController(self, PupTrueSide(hand), mi); }
static int PupIndex(Il2CppObject* ih) {  // its side (PupSideNo), of whichever friend; -1: no made hand
    for (int s = 2; ih && s < 2 * kMaxPlayers; s++) if (ih == g_pupOf[s >> 1][s & 1].ih) return s;
    return -1;
}
static int PupWhose(Il2CppObject* ih) { const int s = PupIndex(ih); return s < 0 ? 0 : s >> 1; }
static bool PuppetsHold() {
    for (int s = 2; s < 2 * kMaxPlayers; s++) if (g_pupOf[s >> 1][s & 1].on) return true;
    return false;
}
static bool PuppetIs(Il2CppObject* hand) { return PupIndex(hand) >= 0; }
static bool PupIn(Il2CppObject* list, Il2CppObject* ih) {
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 8; i++) if (ListAt(list, i, &n) == ih) return true;
    return false;
}
static bool PuppetOnly(Il2CppObject* in) {
    if (!PuppetsHold() || !PU.inHands || !UAlive(in)) return false;
    Il2CppObject* list = RefAt(in, PU.inHands);
    int n = 0, i = 0;
    ListAt(list, 0, &n);
    while (i < n && i < 8 && PuppetIs(ListAt(list, i, &n))) i++;
    return n > 0 && i == n;
}
// Your gun into a holster or onto your back while your friend's hand is on it
static void PupReleased(int h, uint8_t why, bool tell);
static bool PupStores(Il2CppObject* self, uintptr_t from) {
    if (!PU.dropAt || !PU.store || from < PU.dropAt || from - PU.dropAt >= kPupDropSize || !PieceOn("PUPSTORE_OFF")) return false;
    Il2CppObject* v = InteractableVrb(self);
    bool any = false, place = false;
    for (int h = 0; h < 2; h++) {
        Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *in = UAlive(ih) && RefAt(ih, PU.store) ? RefAt(ih, IT.offHoldInteractable) : nullptr;
        if (UAlive(ih) && RefAt(ih, PU.store)) place |= !UAlive(in) || in == self || InteractableVrb(in) == v;  // the hand that holds something else isn't the one
    }
    if (!place) return false;
    for (int s = 2; s < 2 * kMaxPlayers; s++) {
        Who who(s >> 1);
        const int h = s & 1;
        NetItem* gun = g_pup[h].on ? NetById(g_pup[h].gun) : nullptr;
        if (!gun || !gun->mine || !UAlive(gun->key) || !UAlive(v) || KeyVrb(v) != KeyVrb(gun->key)) continue;
        any = true;
        NLOG("your hand let go of %s: your friend's goes first, so that it can be put away (120)", NN(*gun));
        PupReleased(h, PN_GUN, true);
    }
    return any;
}
// Which hands are to be shaken: a puppet would count as your right one (or make it "both")
static int hk_PupWho(Il2CppObject* self, bool group, bool joined, const MethodInfo* mi) {
    Il2CppObject* const asked = self;
    g_pupBuzz.bits = 0;
    if (!PuppetsHold() || !self || !PU.inHands) return orig_PupWho(self, group, joined, mi);
    if (group && GG.mRoot) {  // it's the whole group's hands then (a gun with its magazine is one)
        Il2CppObject* root = SafeInvoke(GG.mRoot, self, nullptr, "looking at what's held");
        if (UAlive(root)) self = root;
    }
    Il2CppObject* list = RefAt(self, PU.inHands);
    int n = 0, real = 0, pups = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 8; i++) {
        Il2CppObject* ih = ListAt(list, i, &n);
        const int k = PupIndex(ih);
        if (k >= 0) pups |= 1 << k;
        else if (UAlive(ih)) real |= *(int*)((char*)ih + PU.side) == 0 ? 1 : 2;
    }
    if (!pups) return orig_PupWho(asked, group, joined, mi);
    if (!real && PupStores(self, (uintptr_t)__builtin_return_address(0))) return orig_PupWho(asked, group, joined, mi);
    if (!real) return pups;
    g_pupBuzz.bits = pups, g_pupBuzz.frame = g_pupFrame, g_pupBuzz.from = (uintptr_t)__builtin_return_address(0);
    return real;
}
// (the vibration hooks ask, fx.inc) True: nothing is left for your own hands
static bool PupSameAsker(uintptr_t asked, uintptr_t from) { return !from || (from > asked && from - asked < 0x200); }
static bool PuppetBuzz(int& hands, float strength, float secs, void* from) {
    int bits = hands & ~3 & ((1 << 2 * kMaxPlayers) - 1);
    if (g_pupBuzz.bits && g_pupBuzz.frame == g_pupFrame && PupSameAsker(g_pupBuzz.from, (uintptr_t)from)) bits |= g_pupBuzz.bits;
    g_pupBuzz.bits = 0;
    if (!bits) return false;
    hands &= 3;
    const double now = NowSec();
    for (int h = 2; h < 2 * kMaxPlayers; h++) {
        if (!(bits >> h & 1)) continue;
        if (now - g_pupBuzz.sent[h] < 0.05) bits &= ~(1 << h);
        else g_pupBuzz.sent[h] = now;
    }
    for (int s = 1; s < kMaxPlayers; s++) {
        const int its = bits >> 2 * s & 3;
        Who who(s);
        if (!its || !PartnerTogether()) continue;
        Wr w;
        w.u8(58), w.u8((uint8_t)its), w.f(strength), w.f(secs);
        To to(s);
        MsgSend(w.s);
    }
    return !hands;
}

// The friend's counts as the side the owner doesn't use
typedef void (*PupRecoilFn)(Il2CppObject*, Il2CppObject*, Il2CppObject*, const MethodInfo*);
static PupRecoilFn orig_PupRecoil = nullptr;
static int PupRecoilSide(int k) {  // -1: the owner uses both, or another made hand steers it: it doesn't count (k: PupIndex)
    const Pup& me = g_pupOf[k >> 1][k & 1];
    Il2CppObject *in = UAlive(me.ih) ? RefAt(me.ih, IT.offHoldInteractable) : nullptr, *list = UAlive(in) ? RefAt(in, PU.inHands) : nullptr;
    int n = 0, real = 0;
    bool other = false;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 8; i++) {
        Il2CppObject* ih = ListAt(list, i, &n);
        const int j = PupIndex(ih);
        if (j >= 0 && j != k) {
            const bool its = g_pupOf[j >> 1][j & 1].steers;
            other |= its != me.steers ? its : j < k;  // one of them counts: one that steers, the first of those
        } else if (j < 0 && UAlive(ih)) real |= *(int*)((char*)ih + PU.side) == 0 ? 1 : 2;
    }
    if (!real) return k & 1;
    if (real == 3 || other) return -1;
    return real == 1 ? 1 : 0;
}
static void hk_PupRecoil(Il2CppObject* self, Il2CppObject* gp, Il2CppObject* grip, const MethodInfo* mi) {
    Il2CppObject* list = PuppetsHold() && gp && PU.gpHands ? RefAt(gp, PU.gpHands) : nullptr;
    int n = 0, k = -1;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 8 && k < 0; i++) k = PupIndex(ListAt(list, i, &n));
    if (k < 0) return orig_PupRecoil(self, gp, grip, mi);
    const int side = PupRecoilSide(k);
    if (side < 0 && n == 1) return;
    int& has = *(int*)((char*)(Il2CppObject*)g_pupOf[k >> 1][k & 1].ih + PU.side);
    has = side < 0 ? k : side;
    orig_PupRecoil(self, gp, grip, mi);
    has = k;  // PupFrame sets it too, should the game throw in there
}

static void ResolvePuppet() {
    PU.tried = true;
    Il2CppClass *IH = FindClass("Footlong", "InteractionHand"), *HA = FindClass("Footlong", "HandAnimator"), *VE = FindClass("Footlong", "VelocityEstimator"), *GP = FindClass("Footlong", "GrabPoint"), *IN = FindClass("Footlong", "Interactable");
    Il2CppClass *GR = FindClass("Footlong", "Grip"), *HC = FindClass("Footlong", "HandCollider"), *MA = FindClass("Footlong", "Magazine"), *WE = FindClass("Footlong", "MagazineWell"), *RE = FindClass("Footlong", "MagazineRelease"), *I = FindClass("Footlong", "Input");
    if (IH && HA && VE && GP && IN && GR && HC && I) {
        PU.handType = TypeObj(IH), PU.animType = TypeObj(HA), PU.speedType = TypeObj(VE), PU.gripType = TypeObj(GR);
        PU.mAdd = FindMethod(U.GameObject, "Internal_AddComponentWithType", 1), PU.mCtor = FindMethod(U.GameObject, ".ctor", 1);
        PU.mDrop = FindMethod(IH, "ForceDrop", 0), PU.mCheck = FindMethod(IH, "CheckIfShouldDrop", 0), PU.mBuzz = FindMethod(IH, "PlayHapticBuzz", 2);
        PU.mBlend = FindMethod(GP, "UpdateBlendedPose", 2), PU.mModifiers = FindMethod(GP, "CheckGrabEnabledModifiers", 0), PU.mAimable = FindMethod(GR, "get_IsAimable", 0), PU.mMain = FindMethod(GR, "get_IsMainGrip", 0);
        if (const MethodInfo* drop = FindMethod(IH, "Drop", 1)) PU.dropAt = (uintptr_t)MethodPtr(drop);
        PU.store = FieldOff(IH, "hoveringStorage");
        if (!PU.dropAt || !PU.store) LOG("putting a gun away with your friend's hand on it: missing (120)");
        PU.samples[0] = FieldOff(VE, "velocitySamples"), PU.samples[1] = FieldOff(VE, "angularVelocitySamples");
        PU.mAxis = FindMethod(I, "GetAxis1D", 2), PU.mTouch = FindMethod(I, "GetTouch", 2);
        PU.speed = FieldOff(IH, "velocityEstimator"), PU.other = FieldOff(IH, "otherHand"), PU.player = FieldOff(IH, "player"), PU.walker = FieldOff(IH, "characterController"), PU.anim = FieldOff(IH, "animator");
        PU.audio = FieldOff(IH, "defaultGripAudio"), PU.ref = FieldOff(IH, "controllerRefTransform"), PU.tip = FieldOff(IH, "controllerRefTransformTip"), PU.heel = FieldOff(IH, "controllerRefTransformHeel");
        PU.side = FieldOff(IH, "xrHand"), PU.hover = FieldOff(IH, "hoverPos"), PU.quiet = FieldOff(IH, "suppressHaptics");
        const size_t info = FieldOff(IH, "grabInfo"), ease = FieldOff(FieldClass(IH, "grabInfo"), "easeIn");
        PU.ease = info && ease ? info + ease - 0x10 : 0;  // a struct inside the hand: no object header
        PU.aSide = FieldOff(HA, "hand"), PU.aPalm = FieldOff(HA, "defaultPalmPose"), PU.aTip = FieldOff(HA, "defaultIndexTipPos");
        PU.inHands = FieldOff(IN, "holdingHands"), PU.gpHands = FieldOff(GP, "holdingHands"), PU.gpSlow = FieldOff(GP, "advancedEaseIn"), PU.slide = FieldOff(GP, "shapeAllowSliding"), PU.gripGp = FieldOff(GR, "grabPoint"), PU.wrist = FieldOff(HC, "isUsingWristMenu");
        if (Il2CppClass* FA = FindClass("Footlong", "FirearmAiming")) {
            PU.aimTwo = FieldOff(FA, "_twoHandAiming"), PU.aimUp = FieldOff(FA, "_parent"), PU.aimHand[0] = FieldOff(FA, "_heldHand0"), PU.aimHand[1] = FieldOff(FA, "_heldHand1");
            if (PU.aimTwo && PU.aimHand[0] && PU.aimHand[1]) PU.aimType = TypeObj(FA);
        }
        // may be missing: a left hand is then no left hand to a magazine's release
        if (MA && WE && RE) {
            PU.magRels = FieldOff(MA, "magReleaseInteractions"), PU.wellRels = FieldOff(WE, "_magazineReleaseInteractions"), PU.relGp = FieldOff(RE, "grabPoint");
            auto side = [](Il2CppClass* k, const char* f) { Il2CppClass* e = ElementClass(FieldClass(k, f)); return e ? FieldOff(e, "handedness") : (size_t)0; };
            if (PU.magRels) PU.relSide = side(MA, "magReleaseInteractions");
            if (PU.wellRels) PU.wellRelSide = side(WE, "_magazineReleaseInteractions");
        }
    }
    (void)NurseryReady();  // looks SetParent up
    if (Il2CppClass* B = FindClass("UnityEngine", "Behaviour")) PU.mEnable = FindMethod(B, "set_enabled", 1);
    PU.ok = PU.hooks && PU.mAdd && PU.mCtor && PU.mDrop && PU.mCheck && PU.mBlend && PU.mAxis && PU.speed && PU.other && PU.player && PU.walker && PU.anim && PU.audio && PU.ref && PU.tip && PU.heel && PU.side && PU.hover && PU.ease &&
            PU.aSide && PU.aPalm && PU.aTip && PU.inHands && PU.gpHands && PU.gripGp && g_mSetParent && PU.mEnable && U.mDontDestroyOnLoad && H.mSetLocalPos && H.mSetLocalRot && GG.ok && NA.offGrabPoint;
    LOG("puppet hands: %s (120)", !PuppetWanted() || !g_cfg.puppetHands ? "switched off" : PU.ok ? "available" : !PU.hooks ? "missing (the game's input wasn't hooked)" : "missing");
}

// Made once, kept over all levels; what belongs to the player is filled in anew for each new one
static Il2CppObject* PupNewObject(const char* name) {
    Il2CppObject* go = il2cpp_object_new(U.GameObject);
    void* a[1] = {il2cpp_string_new(name)};
    return go && SafeCall(PU.mCtor, go, a, "making a friend's hand") && UAlive(go) ? go : nullptr;
}
static Il2CppObject* PupChild(Il2CppObject* root, const char* name, const Pose& at) {
    Il2CppObject *go = PupNewObject(name), *t = go ? CallObj0(U.mGoGetTransform, go) : nullptr;
    if (!UAlive(t)) return nullptr;
    ((void (*)(Il2CppObject*, Il2CppObject*, bool, const MethodInfo*))MethodPtr(g_mSetParent))(t, root, false, g_mSetParent);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, PosOf(at), H.mSetLocalPos);
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, {at.qx, at.qy, at.qz, at.qw}, H.mSetLocalRot);
    return t;
}
static void PupAway(Il2CppObject* go) {
    if (UAlive(go) && H.mDestroyImmediate && MethodPtr(H.mDestroyImmediate)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(go, H.mDestroyImmediate);
}
static void PupStill(Pup& p) {  // its measured speed is nothing: what it lets go of isn't thrown
    Il2CppObject* v = PU.speed ? RefAt(p.ih, PU.speed) : nullptr;
    for (size_t o : PU.samples)
        if (void* a = o && UAlive(v) ? RefAt(v, o) : nullptr) memset((char*)a + 0x20, 0, il2cpp_array_length(a) * sizeof(Vec3));
}
static void PupDrop(Pup& p) {  // out of the hand; a hand the game can't empty any more (what it held went with its level) is thrown away
    if (!UAlive(p.ih)) return;
    PupStill(p);
    {
        Mirroring quiet;
        SafeInvoke(PU.mDrop, p.ih, nullptr, "a friend's hand letting go");
    }
    if (!RefAt(p.ih, IT.offHoldInteractable)) return;
    LOG("a friend's hand can't let go of what it had: a new one is made (120)");
    PupAway(p.go);
    p.go = p.ih = p.an = nullptr;
    FreeHandle(p.forPlayer), p.forPlayer = 0;
}
// It didn't do what it's made for
static void PupFailed(const char* what) {
    if (g_pupBroken || ++g_pupFails < 3) return;
    g_pupBroken = true;
    LOG("PUPPET HANDS ARE OFF for this session: %s. Your friend's hand on your gun goes on as in 0.45 (120)", what);
}
// InteractionHand.Grab asks its other hand: on a free grab point it takes "nobody" for that one when there is none, and throws
static void PupLink() {
    if (!UAlive(g_pup[0].ih) || !UAlive(g_pup[1].ih) || !PU.other) return;
    for (int h = 0; h < 2; h++) if (RefAt(g_pup[h].ih, PU.other) != g_pup[1 - h].ih) StoreRef(g_pup[h].ih, (char*)(Il2CppObject*)g_pup[h].ih + PU.other, g_pup[1 - h].ih);
}
static bool PupMade(int h) { return UAlive(g_pup[h].ih) && g_pup[h].forPlayer && il2cpp_gchandle_get_target(g_pup[h].forPlayer) == g_netPlayer; }
static void PupMeasure(int h) {  // where its parts are on the hand, as on your own one
    Pup& p = g_pup[h];
    Il2CppObject *real = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *ran = UAlive(real) ? RefAt(real, PU.anim) : nullptr;
    if (!UAlive(ran) || !UAlive(p.an) || !UAlive(p.ih)) return;
    const Pose root = ReadPose(CallObj0(H.mCompTransform, real));
    auto put = [&](Il2CppObject* from, Il2CppObject* to) {
        if (!UAlive(from) || !UAlive(to)) return;
        const Pose a = PoseRel(root, ReadPose(from));
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(to, PosOf(a), H.mSetLocalPos);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(to, {a.qx, a.qy, a.qz, a.qw}, H.mSetLocalRot);
    };
    put(CallObj0(H.mCompTransform, ran), CallObj0(H.mCompTransform, p.an));
    for (size_t o : {PU.ref, PU.tip, PU.heel, PU.hover}) put(RefAt(real, o), RefAt(p.ih, o));
    p.measured = true;
}
static bool PupEmpty(int h) {
    Il2CppObject* real = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    return UAlive(real) && !UAlive(RefAt(real, IT.offHoldInteractable));
}
static bool PupMake(int h) {
    Pup& p = g_pup[h];
    Il2CppObject* real = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    if (!UAlive(real)) return false;
    if (PupMade(h)) return PupLink(), true;
    if (!UAlive(p.ih)) {
        Il2CppObject *ran = RefAt(real, PU.anim), *rt = CallObj0(H.mCompTransform, real);
        if (!UAlive(ran) || !UAlive(rt)) return false;
        const Pose root = ReadPose(rt);
        auto on = [&](Il2CppObject* t) { return UAlive(t) ? PoseRel(root, ReadPose(t)) : Pose{0, 0, 0, 0, 0, 0, 1}; };
        Il2CppObject *go = PupNewObject(h ? "H3Coop friend's right hand" : "H3Coop friend's left hand"), *tr = go ? CallObj0(U.mGoGetTransform, go) : nullptr;
        if (!UAlive(tr)) return g_pupFails = 2, PupFailed("no object could be made for the hand"), false;
        SetActive(go, false);
        void *ta[1] = {PU.handType}, *tb[1] = {PU.animType}, *tc[1] = {PU.speedType};
        Il2CppObject* art = PupChild(tr, "fingers", on(CallObj0(H.mCompTransform, ran)));
        Il2CppObject *ih = SafeInvoke(PU.mAdd, go, ta, "making a friend's hand"), *sp = SafeInvoke(PU.mAdd, go, tc, "making a friend's hand");
        Il2CppObject* an = art ? SafeInvoke(PU.mAdd, CallObj0(H.mCompGameObject, art), tb, "making a friend's hand") : nullptr;
        if (!UAlive(ih) || !UAlive(sp) || !UAlive(an)) {
            g_pupFails = 2, PupFailed("the hand couldn't be made");
            PupAway(go);
            return false;
        }
        SetOn(PU.mEnable, ih, false), SetOn(PU.mEnable, an, false);
        p.go = go, p.ih = ih, p.an = an, p.measured = PupEmpty(h);
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mDontDestroyOnLoad))(go, U.mDontDestroyOnLoad);
        SetPosRot(tr, PosOf(root), {root.qx, root.qy, root.qz, root.qw});
        SetActive(go, true);  // their Awake runs, the speed starts to be measured
        StoreRef(ih, (char*)ih + PU.speed, sp), StoreRef(ih, (char*)ih + PU.anim, an);
        const struct { size_t off; const char* name; } kids[] = {{PU.ref, "controller"}, {PU.tip, "tip"}, {PU.heel, "heel"}, {PU.hover, "hover"}};
        bool whole = true;
        for (auto& k : kids) {
            Il2CppObject* t = PupChild(tr, k.name, on(RefAt(real, k.off)));
            whole &= t != nullptr;
            StoreRef(ih, (char*)ih + k.off, t);
        }
        if (!whole) return PupAway(go), p.go = p.ih = p.an = nullptr, g_pupFails = 2, PupFailed("a part of the hand couldn't be made"), false;
        *(int*)((char*)ih + PU.side) = PupSideNo(h);
        *(int*)((char*)an + PU.aSide) = h;
        LOG("your friend's %s hand is a hand of the game here, side %d (120)", h ? "right" : "left", PupSideNo(h));
    }
    Il2CppObject *ih = p.ih, *ran = RefAt(real, PU.anim);
    StoreRef(ih, (char*)ih + PU.player, RefAt(real, PU.player)), StoreRef(ih, (char*)ih + PU.walker, RefAt(real, PU.walker));
    for (size_t o = 0; o < 32; o += 8) {  // a struct with references in it, and plain numbers: those aren't objects, but the barrier only marks the page
        void* v = *(void**)((char*)real + PU.audio + o);
        StoreRef(ih, (char*)ih + PU.audio + o, (Il2CppObject*)v);
    }
    if (UAlive(ran)) memcpy((char*)(Il2CppObject*)p.an + PU.aPalm, (char*)ran + PU.aPalm, sizeof(Pose)), memcpy((char*)(Il2CppObject*)p.an + PU.aTip, (char*)ran + PU.aTip, sizeof(Vec3));
    PupLink();
    if (PT.mTimerSet && PU.quiet) {  // it shakes nobody: that hand is your friend's
        float t = 1e8f;
        void* a[1] = {&t};
        SafeCall(PT.mTimerSet, (char*)ih + PU.quiet, a, "keeping a friend's hand quiet");
    }
    FreeHandle(p.forPlayer);
    p.forPlayer = il2cpp_gchandle_new(g_netPlayer, false);
    return true;
}

// ==== a grab point, the same one in both games ====

struct GpId { uint32_t item = 0, hash = 0; Vec3 at = {}; };
static NetItem* GpItem(NetItem& gun, Il2CppObject* gp) {
    Il2CppObject* list = RefAt(gp, NA.offGpParents);
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 16; i++) {
        Il2CppObject *in = ListAt(list, i, &n), *v = UAlive(in) ? RefAt(in, NA.offInteractableVrb) : nullptr;
        NetItem* it = UAlive(v) ? NetByKey(v) : nullptr;
        if (it && (it == &gun || PartnerGun(*it) == &gun)) return it;
    }
    return &gun;
}
static GpId GpIdOf(NetItem& gun, Il2CppObject* gp) {
    GpId g;
    NetItem* it = GpItem(gun, gp);
    g.item = it->id, g.hash = ObjNameHash(CallObj0(H.mCompGameObject, gp)), g.at = GripPlace(*it, gp);
    return g;
}
static Il2CppObject* GpFind(const GpId& g, Il2CppObject** in, float reach = 0.1f) {  // only at a grab: looks through the item
    NetItem* it = NetById(g.item);
    if (!it || !UAlive(it->key)) return nullptr;
    Il2CppObject* best = nullptr;
    float bd = reach * reach;  // parts move, a bolt's grab point with it
    for (Il2CppObject* b : GripBodies(*it)) {
        Il2CppObject* go = KeyGo(b);
        void* arr = UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 96; i++) {
            Il2CppObject *gp = (Il2CppObject*)ArrayAt(arr, i), *of = nullptr;
            if (!UAlive(gp) || !GoActive(CallObj0(H.mCompGameObject, gp)) || ObjNameHash(CallObj0(H.mCompGameObject, gp)) != g.hash) continue;
            const float d = Dist2(GripPlace(*it, gp), g.at);
            if (d >= bd) continue;
            int n = 0;
            if (!GripOfBody(gp, b, &of)) of = ListAt(RefAt(gp, NA.offGpParents), 0, &n);
            if (!UAlive(of)) continue;
            bd = d, best = gp, *in = of;
        }
    }
    return best;
}

// ==== your hands on a copy that's made anew (ApplyPending, shareditems.inc) ====

static bool HandOnCopy(NetItem& n) {
    if (!PieceOn("HOLDCOPY_OFF")) return false;
    for (int h = 0; h < 2; h++) if (PartnerHolding(h) && (g_partHold[h].gun == n.id || PartnerGun(n) == NetById(g_partHold[h].gun))) return true;
    return false;
}
// The gun becomes yours by a hand on something IN it
static Il2CppObject* TakeWhole(NetItem& gun, Il2CppObject* gp, Il2CppObject** in) {
    const GpId was = GpIdOf(gun, gp);
    const uint32_t id = gun.id;
    MakeMine(id);
    NetItem* g = NetById(id);
    if (!g || !g->mine || !UAlive(g->key)) return nullptr;
    if (Il2CppObject* of = GunByPlace(*g, gp)) return *in = of, gp;
    if (Il2CppObject* now = GpFind(was, in, 0.3f)) return now;
    if (Il2CppObject *of = nullptr, *near = UAlive(gp) ? NearestOwn(*g, GetPos(CallObj0(H.mCompTransform, gp)), &of) : nullptr; near) return *in = of, near;
    return gp;  // as it was: the game says what it thinks of it
}
static GpId g_handNote[2];
static bool g_handNoted[2] = {};
static void HandsNote(NetItem& n) {
    for (int h = 0; h < 2; h++) {
        PartHold& p = g_partHold[h];
        g_handNoted[h] = false;
        NetItem* gun = PartnerHolding(h) && !p.byGame && p.gp && PieceOn("HOLDCOPY_OFF") ? NetById(p.gun) : nullptr;
        Il2CppObject* gp = gun ? il2cpp_gchandle_get_target(p.gp) : nullptr;
        if (!UAlive(gp) || !UAlive(gun->key) || (g_partnerParts[p.entry].kind != PH_FOREGRIP && p.entry != kSlidePart)) continue;  // another part: your hand is off it, as ever
        g_handNote[h] = GpIdOf(*gun, gp), g_handNoted[h] = g_handNote[h].item == n.id;
    }
}
static void HandsBack(NetItem& n) {
    for (int h = 0; h < 2; h++) {
        if (!g_handNoted[h]) continue;
        g_handNoted[h] = false, g_handSum.anew++;
        PartHold& p = g_partHold[h];
        Il2CppObject *in = nullptr, *gp = UAlive(n.key) ? GpFind(g_handNote[h], &in, 0.3f) : nullptr;  // a pump may stand open there and shut here
        static int logs = 0;
        if (LogMore(logs, 40)) NLOG("your copy of %s was made anew with your hand on it: %s (120)", NN(n), gp ? "your hand is on the same place of the new one" : "that place is NOT there any more");
        if (!gp) continue;
        FreeHandle(p.part), FreeHandle(p.at), FreeHandle(p.gp), FreeHandle(p.look);
        p.gp = il2cpp_gchandle_new(gp, false), p.at = il2cpp_gchandle_new(CallObj0(H.mCompTransform, gp), false);
        p.part = il2cpp_gchandle_new(p.entry == kSlidePart ? gp : in, false), p.user = 0;
    }
}

// ==== owner: what's told, what's done ====

static void PupTell(int h, uint8_t no, uint8_t op, uint8_t why, const GpId& g, const std::string& more = std::string()) {
    Wr w;
    w.u8(59), w.u8(op), w.u32(g_netLevel), w.u8((uint8_t)h), w.u8(no), w.u8(why), w.u32(g.item), w.u32(g.hash), w.f(g.at.x), w.f(g.at.y), w.f(g.at.z);
    w.s += more;
    To to(g_who);
    MsgSend(w.s);
}
static bool PuppetAims(int h, uint32_t gun) { return h >= 0 && h < 2 && g_pup[h].on && g_pup[h].steers && g_pup[h].gun == gun; }  // shareforce.inc: the game itself adds that hand's pull
static uint8_t PuppetSteers(uint32_t gun, uint32_t* seen) {  // heldforce.inc: told with where you want the gun
    if (!(g_pupPlayWas >= 0) || !gun) return 0;
    *seen = g_trackWas + (uint32_t)(int32_t)((g_pupPlayWas - g_trackBase) * 1e4);  // what's wanted was read from the last step's pull
    return (uint8_t)(PuppetAims(0, gun) | PuppetAims(1, gun) << 1);
}
// The game aims with the first two held grips in ITS order (FindHeldGrips: built in, then attached), whoever's hand is on them
static bool PupSteersNow(Pup& p) {
    if (!p.aim || (p.sure.deaf && PieceOn("PULLSURE_OFF"))) return false;
    bool any = false;
    for (GcHandle g : p.aimers) {
        Il2CppObject* a = il2cpp_gchandle_get_target(g);
        if (!UAlive(a)) continue;
        any = true;
        // It was looked at the gun alone
        for (int up = 0; up < 4 && PU.aimUp && PieceOn("AIMGROUP_OFF"); up++) {
            Il2CppObject* p2 = RefAt(a, PU.aimUp);
            if (!UAlive(p2)) break;
            a = p2;
        }
        if (*(bool*)((char*)a + PU.aimTwo) && (RefAt(a, PU.aimHand[0]) == p.ih || RefAt(a, PU.aimHand[1]) == p.ih)) return true;
    }
    return !any;
}
static bool PuppetFrom(uint32_t gun) {  // (heldforce.inc) that hand is laid onto the main grip of now
    for (int h = 0; h < 2; h++) if (PuppetAims(h, gun) && g_pup[h].carry.on > 0.5f) return true;
    return false;
}
// In every step: does the gun go after your friend's hand on its grip?
static void PupSure(int h, float step) {
    Pup& p = g_pup[h];
    if (!p.on || !p.grip || p.offFrames > 0 || !UAlive(p.go)) return;
    for (int k = 0; k < 2; k++) {
        const HeldOut& o = g_heldOut[k];
        if (o.id != p.gun || !HeldMainOk(o)) continue;
        const Pose& g = p.steers ? o.last.want : o.last.is;  // what the shared force adds isn't in the wish
        const Vec3 hand = HrAdd(GetPos(CallObj0(U.mGoGetTransform, p.go)), HeldPos(o.last.want), -1.f), on = HeldPos(o.handAt[k]);
        const bool was = p.sure.deaf;
        const Vec3 front = HrAdd(HeldPos(o.last.is), QRot({o.last.is.qx, o.last.is.qy, o.last.is.qz, o.last.is.qw}, {0, 0, 0.3f}), 1.f);
        const Vec3 aim = HrAdd(HeldPos(o.last.want), QRot({o.last.want.qx, o.last.want.qy, o.last.want.qz, o.last.want.qw}, {0, 0, 0.3f}), 1.f);
        p.offMost = fmaxf(p.offMost, HrLen(HrAdd(HeldPos(o.last.is), HeldPos(o.last.want), -1.f)));
        if (p.shakeN >= 2) {
            p.aimShake += HrLen({aim.x - 2 * p.aimAt[0].x + p.aimAt[1].x, aim.y - 2 * p.aimAt[0].y + p.aimAt[1].y, aim.z - 2 * p.aimAt[0].z + p.aimAt[1].z}) * 1000;
            const float s = HrLen({front.x - 2 * p.shakeAt[0].x + p.shakeAt[1].x, front.y - 2 * p.shakeAt[0].y + p.shakeAt[1].y, front.z - 2 * p.shakeAt[0].z + p.shakeAt[1].z}) * 1000;
            p.shake += s, p.shakeMost = fmaxf(p.shakeMost, s);
        }
        p.shakeAt[1] = p.shakeAt[0], p.shakeAt[0] = front, p.aimAt[1] = p.aimAt[0], p.aimAt[0] = aim, p.shakeN++;
        PullLook(p.sure, HrAdd(hand, QRot({o.last.want.qx, o.last.want.qy, o.last.want.qz, o.last.want.qw}, on), -1.f), QRot({g.qx, g.qy, g.qz, g.qw}, HrAdd(p.place, on, -1.f)), step);
        if (!p.steers) p.sure.deaf = was;  // nobody said the game would
        if (p.sure.deaf && !was) {
            g_pupDeaf = p.gun;
            NetItem* gun = NetById(p.gun);
            if (gun) NLOG("the game doesn't turn your %s after your friend's hand, though it says so: %s (3, 6)", NN(*gun), PieceOn("PULLSURE_OFF") ? "the mod does it from here on" : "left like that");
        }
        return;
    }
}
static Il2CppObject* PuppetHandOn(Il2CppObject* gp) {
    for (int s = 2; gp && s < 2 * kMaxPlayers; s++) if (Pup& p = g_pupOf[s >> 1][s & 1]; p.on && p.gp && il2cpp_gchandle_get_target(p.gp) == gp) return p.ih;
    return nullptr;
}
// The first hand leads: the game aims from it
static int PupRank(Il2CppObject* ih) {
    Il2CppObject* gp = UAlive(ih) ? RefAt(ih, NA.offGrabPoint) : nullptr;
    const bool pup = PupIndex(ih) >= 0;
    for (int s = 2; s < 2 * kMaxPlayers; s++)
        if (Pup& p = g_pupOf[s >> 1][s & 1]; p.on && gp) for (auto& g : p.grips) if (il2cpp_gchandle_get_target(g.gp) == gp) return g.main ? 0 : pup ? 2 : 1;
    return pup ? 4 : 3;
}
static void PupLast(Il2CppObject* list) {
    int n = 0;
    ListAt(list, 0, &n);
    if (n < 2 || n > 4) return;
    Il2CppObject *v[4], *was[4];
    int k = 0;
    int rank[4];
    for (int i = 0; i < n; i++) was[i] = ListAt(list, i, &n), rank[i] = PupRank(was[i]);
    for (int r = 0; r < 5; r++) for (int i = 0; i < n; i++) if (rank[i] == r) v[k++] = was[i];
    void* arr = *(void**)((char*)list + 0x10);
    for (int i = 0; i < n; i++) if (v[i] != was[i]) StoreRef(arr, (char*)arr + 0x20 + 8 * i, v[i]);
}
static void PupOrder(Pup& p) {
    Il2CppObject *in = RefAt(p.ih, IT.offHoldInteractable), *gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    if (UAlive(in)) PupLast(RefAt(in, PU.inHands));
    if (UAlive(gp)) PupLast(RefAt(gp, PU.gpHands));
}
// A left puppet is a right hand to HandednessIncludes (too small to hook): what only one side may push is open to both meanwhile
static void PupSidesBack(Pup& p) {
    for (auto& s : p.sides) {
        Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
        if (o) *(int*)((char*)o + s.off) = s.was;
        FreeHandle(s.h);
    }
    p.sides.clear();
}
static void PupSides(int h, NetItem& gun, Il2CppObject* gp) {
    Pup& p = g_pup[h];
    PupSidesBack(p);
    if (h != 0) return;
    auto open = [&](Il2CppObject* o, size_t off) {
        if (!o || !off || *(int*)((char*)o + off) == 3) return;
        p.sides.push_back({il2cpp_gchandle_new(o, false), off, *(int*)((char*)o + off)});
        *(int*)((char*)o + off) = 3;
    };
    auto all = [&](void* arr, size_t off) { for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 8; i++) open((Il2CppObject*)ArrayAt(arr, i), off); };
    NetItem* c = GpItem(gun, gp);
    if (c != &gun)
        for (Il2CppObject* m : MagScripts(c->key)) {
            if (PU.magRels) all(RefAt(m, PU.magRels), PU.relSide);
            Il2CppObject* well = NA.offMagWell ? RefAt(m, NA.offMagWell) : nullptr;
            if (UAlive(well) && PU.wellRels) all(RefAt(well, PU.wellRels), PU.wellRelSide);
        }
    void* rels = MG.relType && PU.relGp ? GetComponentsDeep(KeyGo(gun.key), MG.relType) : nullptr;
    for (uint32_t i = 0, n = rels ? il2cpp_array_length(rels) : 0; i < n && i < 8; i++) {
        Il2CppObject* r = (Il2CppObject*)ArrayAt(rels, i);
        if (UAlive(r) && RefAt(r, PU.relGp) == gp) open(r, MG.offRelSides);
    }
}
static void PupNoGrips(Pup& p) {
    for (GcHandle& g : p.aimers) FreeHandle(g);
    for (PupGrip& g : p.grips) FreeHandle(g.gp);
    p.aimers.clear(), p.grips.clear();
}
// Two players' hands on one grip
static struct { bool tried = false; size_t off = 0; } g_bothGp;
static bool GpOfHandle(NetItem& gun, Il2CppObject* gp) {
    void* all = HandlesOf(gun);
    for (int i = 0; i < 4; i++) if (Il2CppObject* x = HandleAt(all, i)) for (int k = 0; k < 8; k++) if (HandlePoint(x, k) == gp) return true;
    return false;
}
static bool BothMayNow(NetItem& gun, Il2CppObject* gp) {
    if (!g_bothGp.tried) {
        g_bothGp.tried = true;
        if (Il2CppClass* G = FindClass("Footlong", "GrabPoint")) g_bothGp.off = FieldOff(G, "twoHandGrabAllowed");
    }
    if (!g_bothGp.off || !UAlive(gp) || !PieceOn("BOTHHOLD_OFF")) return false;
    if (*(bool*)((char*)gp + g_bothGp.off)) return true;
    if (!PU.gripType || !PU.gripGp || gp == MainGrip(gun)) return false;
    bool grip = false;
    for (Il2CppObject* b : GripBodies(gun)) {
        void* arr = GetComponentsDeep(KeyGo(b), PU.gripType);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 32; i++)
            if (Il2CppObject* g = (Il2CppObject*)ArrayAt(arr, i); UAlive(g) && RefAt(g, PU.gripGp) == gp) grip = !(PU.mMain && BoxedBool(SafeInvoke(PU.mMain, g, nullptr, "looking at a grip")));
    }
    return grip && !GpOfHandle(gun, gp);
}
static bool BothMay(NetItem& gun, Il2CppObject* gp) {
    static struct { Il2CppObject* gp; uint32_t gun; double till; bool may; } kept[8] = {};  // asked in every picture, and it looks through the whole gun
    const double now = NowSec();
    for (auto& k : kept) if (k.gp == gp && k.gun == gun.id && now < k.till) return k.may;
    static int next = 0;
    auto& k = kept[next++ % 8];
    k = {gp, gun.id, now + 0.7, false};
    return k.may = BothMayNow(gun, gp);
}
static void PupRoom(Pup& p, Il2CppObject* gp) {  // room for both on this grip now (null: as it was)
    if (Il2CppObject* was = p.room ? il2cpp_gchandle_get_target(p.room) : nullptr; UAlive(was) && was != gp && g_bothGp.off) *(bool*)((char*)was + g_bothGp.off) = false;
    if (p.room) FreeHandle(p.room), p.room = 0;
    if (!gp || *(bool*)((char*)gp + g_bothGp.off)) return;
    *(bool*)((char*)gp + g_bothGp.off) = true, p.room = il2cpp_gchandle_new(gp, false);
}
static void PupSetGp(int h, NetItem& gun, Il2CppObject* gp) {
    Pup& p = g_pup[h];
    FreeHandle(p.gp);
    p.gp = il2cpp_gchandle_new(gp, false);
    p.grip = p.aim = false;
    p.place = GripPlace(gun, gp), p.sure = PullWatch(), p.sure.deaf = gun.id == g_pupDeaf;  // seen before: not tried out again
    PupNoGrips(p);
    for (Il2CppObject* b : GripBodies(gun)) {
        void* arr = PU.gripType ? GetComponentsDeep(KeyGo(b), PU.gripType) : nullptr;
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 32; i++) {
            Il2CppObject* g = (Il2CppObject*)ArrayAt(arr, i);
            Il2CppObject* at = UAlive(g) ? RefAt(g, PU.gripGp) : nullptr;
            if (!UAlive(at)) continue;
            p.grips.push_back({il2cpp_gchandle_new(at, false), PU.mMain && BoxedBool(SafeInvoke(PU.mMain, g, nullptr, "looking at a grip"))});
            if (at != gp) continue;
            p.grip = true, p.aim = p.aim || (PU.mAimable && BoxedBool(SafeInvoke(PU.mAimable, g, nullptr, "looking at a grip")));
        }
    }
    if (p.aim && PU.aimType) {
        void* arr = GetComponentsDeep(KeyGo(gun.key), PU.aimType);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 8; i++) p.aimers.push_back(il2cpp_gchandle_new((Il2CppObject*)ArrayAt(arr, i), false));
    }
    PupSides(h, gun, gp);
}
// MAINLEAD_OFF: the hand is where your friend's is
static bool MainLeadOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("MAINLEAD_OFF");
    return !off;
}
static uint8_t PuppetLed(uint32_t gun) {  // heldforce.inc
    uint8_t r = 0;
    for (int h = 0; h < 2; h++) if (g_pup[h].led >= 0 && PuppetAims(h, gun)) r |= 1 << h;
    return r;
}
// When the lead ends or begins anew all of its 30 % in one step would turn the gun by a jolt
static Pose PupLeadGap(Pup& p, const Pose& at, Pose r, bool ended) {
    if (!LeadFadeOn()) return r;
    const double now = NowSec();
    if (ended) p.gapWas[0] = p.gap[0], p.gapWas[1] = p.gap[1], p.gapAt = now;
    const float left = 1 - (float)((now - p.gapAt) / kShareFade);
    if (left > 0) r.px += p.gapWas[0].x * left, r.py += p.gapWas[0].y * left, r.pz += p.gapWas[0].z * left, HrTurnBy(r, HrAdd({0, 0, 0}, p.gapWas[1], left));
    p.gap[0] = {r.px - at.px, r.py - at.py, r.pz - at.pz}, p.gap[1] = HrTurn(at, r);
    return r;
}
static Pose PupLead(Pup& p, const Pose& at) {
    int own = -1;  // your hand, the only one of yours on it
    for (int h = 0; h < 2; h++) if (g_heldOut[h].id == p.gun && p.gun && g_heldOut[h].hands == 1 << h) own = h;
    bool main = false;
    Il2CppObject* gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    for (auto& g : p.grips) main |= g.main && gp && il2cpp_gchandle_get_target(g.gp) == gp;
    if (!MainLeadOn()) return p.led = -1, p.gap[0] = p.gap[1] = {}, p.gapAt = -1e9, at;
    const int was = p.led;
    if (!p.grip || !p.steers || main || own < 0) return p.led = -1, PupLeadGap(p, at, at, was >= 0);
    const Pose hand = PartnerHandPose(own);
    if (p.led != own) p.led = own, p.ledRel = PoseRel(hand, at);
    const Pose alone = PoseMul(hand, p.ledRel);
    if (HrLen({alone.px - at.px, alone.py - at.py, alone.pz - at.pz}) < 1.f) return PupLeadGap(p, at, HrBetween(at, alone, kMainLead), was >= 0 && was != own);
    if (LeadFadeOn()) p.led = -1;  // from here on it's led anew, from where it is
    return PupLeadGap(p, at, at, was >= 0);
}
// The owner lets go of the gun with their friend's hand on it
static const double kPupAlone = 0.7;
static bool PupAlone(Pup& p, NetItem* gun) {
    if (!PieceOn("PUPALONE_OFF") || !gun || !gun->mine || gun->lookalike || !UAlive(gun->key)) return false;
    Il2CppObject* st = NA.offInStorage ? KeyStorable(gun->key) : nullptr;
    if ((UAlive(st) && RefAt(st, NA.offInStorage)) || gun->stored) return false;
    if (p.alone <= 0) {
        p.alone = NowSec();
        static int logs = 0;
        if (LogMore(logs, 40)) NLOG("you let go of %s with your friend's hand on it: it stays in their hand here until their game has it (120)", NN(*gun));
    }
    if (NowSec() - p.alone < kPupAlone) return true;
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("...%s: their game did NOT take it in %.1f s: it falls (120)", NN(*gun), kPupAlone);
    return false;
}
static void PupMove(int h, double play) {  // where the friend's hand is at the moment that's shown
    Pup& p = g_pup[h];
    NetItem* gun = NetById(p.gun);
    if (!p.on || !UAlive(p.go)) return;
    // It was put on the gun as it is here, by where they had it on the gun a moment ago
    const bool pulls = p.grip || (p.fromMain && PieceOn("MAGPULL_OFF"));
    const bool world = pulls || p.alone > 0 || p.offFrames > 0 || !gun || !UAlive(gun->key);  // it moves the gun, or what it has is off the gun: in the world
    const HeldTrack& k = world ? p.world : p.onGun;
    if (k.n < 1) return;
    Pose at = k.n > 1 && play >= 0 ? HeldLook(k, play).want : k.at[k.n - 1].want;
    if (!world) at = PoseMul(GoPose(KeyGo(gun->key)), at);
    if (!SanePose(&at)) return;
    if (pulls && world) {
        Vec3 now, by = {0, 0, 0};
        const double t = NowSec();
        const bool can = p.alone <= 0 && (p.p.flags & PF1_MAIN) && p.p.no == p.no && p.onGun.n > 1 && play >= 0 && PullFromOn() && HeldMainNow(p.gun, &now);
        if (can) { const Pose rel = HeldLook(p.onGun, play).want; by = HrAdd({0, 0, 0}, HrAdd(HrAdd(HeldPos(rel), now, 1.f), HeldPos(at), -1.f), PullToldShare(rel)); }
        PullStep(p.carry, can, by, (float)fmin(0.1, fmax(0, t - p.carryAt)), p.carryAt < p.since);
        p.carryAt = t;
        at = PullOnto(at, HrAdd({0, 0, 0}, p.carry.by, p.carry.on)), p.carried = fmaxf(p.carried, HrLen(p.carry.by) * p.carry.on);
    }
    at = PupLead(p, at);
    SetPosRot(CallObj0(U.mGoGetTransform, p.go), PosOf(at), {at.qx, at.qy, at.qz, at.qw});
}
static void PupReleased(int h, uint8_t why, bool tell) {
    Pup& p = g_pup[h];
    if (!p.on) return;
    NetItem* gun = NetById(p.gun);
    NLOG("your friend's %s hand is off your %s: %s (the game's own hand) (120)", h ? "right" : "left", gun ? NN(*gun) : "gun", kPupWhy[why]);
    if (p.grip && gun && p.sure.age > 0.35f) {
        NLOG("...%.1f s on a grip: their hand pulled it round by up to %.0f degrees, your gun went along by %.0f (%s); you had moved it by up to %.0f mm before their word was here (3, 6)", NowSec() - p.since, p.sure.hand * 57.3f, p.sure.gun * 57.3f,
             p.sure.deaf ? "the game didn't, so the mod did" : p.steers ? "the game aims with both hands" : "by the shared pull", p.carried * 1000);
        NLOG("...and your gun's front went unevenly by %.2f mm a step on average, %.1f at most, in %d steps; where the game wanted it by %.2f, and it was up to %.0f mm from there (3, 6, 13)", p.shakeN > 2 ? p.shake / (p.shakeN - 2) : 0.0, p.shakeMost, p.shakeN,
             p.shakeN > 2 ? p.aimShake / (p.shakeN - 2) : 0.0, p.offMost * 1000);
    }
    if (why == PN_GAME && NowSec() - p.since < 0.05) {  // at once: that isn't the game's own reason, the hand doesn't work
        PupFailed("the game takes the made hand off again at once");
        why = PN_FAIL;
    }
    PupDrop(p);
    PupRoom(p, nullptr);
    PupSidesBack(p);
    FreeHandle(p.gp);
    PupNoGrips(p);
    p.led = -1, p.gap[0] = p.gap[1] = {}, p.gapAt = -1e9, p.carry = PullCarry(), p.carryAt = 0, p.carried = 0, p.sure = PullWatch();
    p.shakeN = 0, p.shake = p.aimShake = 0, p.shakeMost = p.offMost = 0;  // each hold by itself
    p.own = nullptr, p.alone = 0, p.gp = 0, p.on = p.grip = p.aim = p.steers = false, p.gift = 0, p.offFrames = 0, p.unwanted = 0;
    for (int k = 0; k < 5; k++) p.key[k] = p.was[k] = p.down[k] = false;
    if (g_theirPart[h].part) g_theirPart[h].at = -1e9;
    if (tell && PartnerTogether()) PupTell(h, p.no, PO_OFF, why, GpId());
}
static void PuppetsLeave(uint32_t gun) {  // LoseItem: it's your friend's now
    EachFriend([&] {
        for (int h = 0; h < 2; h++) {
            if (!g_pup[h].on || !gun || g_pup[h].gun != gun) continue;
            static int logs = 0;
            if (g_pup[h].alone > 0 && LogMore(logs, 40)) NLOG("...their game has it after %.0f ms: from your hand into theirs without falling (120)", (NowSec() - g_pup[h].alone) * 1000);
            PupReleased(h, PN_GUN, true);
        }
    });
}
// In every step: may it still be there?
static void PupKeeps(int h) {
    Pup& p = g_pup[h];
    NetItem* gun = NetById(p.gun);
    if (!p.on || p.offFrames > 0 || !gun || !UAlive(gun->key) || !UAlive(p.ih) || !UAlive(p.go)) return;
    Il2CppObject *in = RefAt(p.ih, IT.offHoldInteractable), *gp = RefAt(p.ih, NA.offGrabPoint), *body = UAlive(in) ? InteractableVrb(in) : nullptr, *list = body ? RefAt(in, PU.inHands) : nullptr, *own = nullptr;
    if (!UAlive(body) || !UAlive(gp) || KeyVrb(body) != KeyVrb(gun->key)) return;
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 8 && !own; i++) if (Il2CppObject* ih = ListAt(list, i, &n)) if (PupIndex(ih) < 0 && UAlive(ih)) own = ih;
    if (!own && !PupAlone(p, gun)) return PupReleased(h, PN_GUN, true);
    if (own) p.alone = 0;
    const Vec3 at = own ? GetPos(CallObj0(H.mCompTransform, own)) : p.ownAt;
    const bool hop = own && p.own == own && Dist2(at, p.ownAt) > 0.5f * 0.5f;  // the owner went somewhere else at once: a teleport
    p.own = own, p.ownAt = at;
    Vec3 hand = GetPos(CallObj0(U.mGoGetTransform, p.go)), spot = GetPos(CallObj0(H.mCompTransform, gp));
    if (!hop && Dist2(hand, spot) > kPuppetFar * kPuppetFar && GG.mNearest) {  // a long one: from its nearest place
        void* a[1] = {&hand};
        if (Il2CppObject* x = SafeInvoke(GG.mNearest, gp, a, "looking for a grip")) memcpy(&spot, (char*)x + 0x10, sizeof(float) * 3);
    }
    if (hop || Dist2(hand, spot) > kPuppetFar * kPuppetFar) PupReleased(h, PN_FAR, true);
}
static bool PupYours(NetItem* gun) { return gun && gun->mine && !gun->lookalike && gun->heldLocal && UAlive(gun->key); }
static void PupTake(int h, double play) {  // a new wish: the game's own grab
    Pup& p = g_pup[h];
    p.no = p.p.no, p.tried = true, p.alone = 0;
    NetItem* gun = NetById(p.p.gun);
    GpId id;
    id.item = p.p.item, id.hash = p.p.hash, id.at = {p.p.at[0], p.p.at[1], p.p.at[2]};
    uint8_t why = PN_NONE;
    Il2CppObject *in = nullptr, *gp = nullptr, *root = nullptr;
    NetItem* it = NetById(id.item);
    if (!PupYours(gun)) why = PN_GUN;
    else if (g_pupBroken || !PupMake(h) || !PupMake(!h)) why = PN_FAIL;
    else if (!it || PartnerGun(*it) != gun || !(gp = GpFind(id, &in))) why = PN_PLACE;
    else {
        Il2CppObject* list = RefAt(gp, PU.gpHands);
        int n = 0;
        ListAt(list, 0, &n);
        if (n > 0 && !BothMay(*gun, gp)) why = PN_HAND;
        else if (!(p.p.flags & PF1_ANYWAY) && PU.mModifiers && !BoxedBool(SafeInvoke(PU.mModifiers, gp, nullptr, "looking at a grab point"))) why = PN_SHUT;
        else if (!UAlive(root = SafeInvoke(GG.mRoot, in, nullptr, "looking at a gun"))) why = PN_PLACE;
    }
    if (!why) {
        p.gun = gun->id, p.on = true, p.since = NowSec(), p.gift = 0, p.offFrames = 0, p.unwanted = 0;
        for (int k = 0; k < 5; k++) p.key[k] = p.was[k] = p.down[k] = false, p.seen[k] = 0;
        PupSetGp(h, *gun, gp);
        PupRoom(p, BothMay(*gun, gp) ? gp : nullptr);
        PupMove(h, play);
        int input = 0;  // InteractionHand.GrabInput.Generic
        void* a[3] = {root, gp, &input};
        bool ok;
        {
            Mirroring quiet;  // counts for nobody, shakes nobody
            ok = SafeCall(GG.mGrab, p.ih, a, "your friend's hand taking hold");
        }
        // does it really hold?
        Il2CppObject *has = RefAt(p.ih, IT.offHoldInteractable), *at = RefAt(p.ih, NA.offGrabPoint);
        ok = ok && UAlive(has) && UAlive(at) && PupIn(RefAt(has, PU.inHands), p.ih) && PupIn(RefAt(at, PU.gpHands), p.ih);
        if (!ok) {
            PupDrop(p);
            p.on = false, p.grip = p.aim = false, PupRoom(p, nullptr), PupNoGrips(p), PupSidesBack(p), FreeHandle(p.gp), p.gp = 0, why = PN_FAIL;
            PupFailed("the made hand doesn't hold on to anything");
        }
    }
    char nm[96] = "place";
    if (gp) ObjNameHash(CallObj0(H.mCompGameObject, gp), nm, sizeof(nm));
    if (!why) {
        NLOG("your friend's %s hand has taken the %s of your %s (the game's own grab%s) (120)", h ? "right" : "left", nm, NN(*gun), p.aim ? ", it steers" : "");
        p.last = GetPos(CallObj0(U.mGoGetTransform, p.go));
    } else NLOG("your friend's %s hand can't be on the %s of your %s: %s (120)", h ? "right" : "left", nm, gun ? NN(*gun) : "gun", kPupWhy[why]);
    PupTell(h, p.no, why ? PO_NO : PO_ON, why, why ? id : GpIdOf(*gun, gp));
}
static void PupKeys(Pup& p, bool its) {  //  Once a frame: each press is "down" for exactly one, also when its packet was lost
    for (int k = 0; k < 5; k++) {
        p.was[k] = p.key[k];
        p.down[k] = its && p.seen[k] != p.p.press[k];
        if (p.down[k]) p.seen[k]++;
        p.key[k] = (its && (p.p.keys >> k & 1)) || p.down[k];
    }
    p.key[p.p.flags & PF1_TRIGGER ? 3 : 4] = true;  // what it holds on with: the game drops it without
}
// What it has came off the gun: the friend's
static bool PupGive(int h, Il2CppObject* body, double now) {
    Pup& p = g_pup[h];
    if (BarrelStaysOn() && OpenBarrelOf(p.gun) == body) return p.offFrames = 0, true;  // a break action's barrel that hangs open: it's still the gun's
    Il2CppObject *m = MagOf(body), *well = m && NA.offMagWell ? RefAt(m, NA.offMagWell) : nullptr;
    if (UAlive(well)) return p.offFrames = 1, true;  // still sliding out of its well: the puppet pulls it, as your own hand would
    if (++p.offFrames < 3) return true;               // let the game finish
    if (!p.gift) {
        NetItem* c = NetByKey(body);
        if (!c) c = NetRegister(body, nullptr, "off your gun, in your friend's hand");
        if (!c) return false;
        p.gift = c->id, p.giftAt = now;
        return true;  // it's told first; the claim comes after
    }
    NetItem* c = NetById(p.gift);
    if (!c || !c->mine || !UAlive(c->key)) return false;  // it's theirs
    c->heldLocal = false, c->lastKind = 255;              // KeptHere would keep it: it was in the gun in your hand
    if (p.offFrames == 5) {
        Il2CppObject* gp = *(Il2CppObject**)((char*)(Il2CppObject*)p.ih + NA.offGrabPoint);
        Wr w;
        w.u32(c->epoch);
        PutMagRounds(w, *c);
        PupTell(h, p.no, PO_GAVE, 0, UAlive(gp) ? GpIdOf(*c, gp) : GpId{c->id, 0, {}}, w.s);
        NLOG("%s came off in your friend's hand: it's given to them (120)", NN(*c));
    }
    return now - p.giftAt < 2.0;
}
static bool g_pupNoFingers = false;
static void PupFrame(int h, double now, float dt, double play) {
    Pup& p = g_pup[h];
    const bool fresh = PuppetOn() && PartnerTogether() && p.session == E.peerSession && p.p.level == g_netLevel && now - p.heard < 0.5;
    const bool want = fresh && (p.p.flags & PF1_WANT);
    if (p.on) {
        NetItem* gun = NetById(p.gun);
        Il2CppObject* in = UAlive(p.ih) ? RefAt(p.ih, IT.offHoldInteractable) : nullptr;
        if (!fresh) return PupReleased(h, PN_LEVEL, true);
        if (g_pupBroken) return PupReleased(h, PN_FAIL, true);
        if (!UAlive(in)) return PupReleased(h, PN_GAME, true);
        *(int*)((char*)(Il2CppObject*)p.ih + PU.side) = PupSideNo(h);
        const bool wanted = want && p.p.no == p.no;
        if (!wanted) p.unwanted = p.unwanted > 0 ? p.unwanted : now;
        if (!wanted && now - p.unwanted > (p.gift ? 0.3 : p.alone > 0 ? 0.15 : -1.0)) return PupReleased(h, PN_NONE, false);  // given, or left to them: their claim is on its way
        if (!p.offFrames && !PupYours(gun) && !PupAlone(p, gun)) return PupReleased(h, PN_GUN, true);
        PupKeys(p, p.p.no == p.no);
        PupMove(h, play);
        Il2CppObject* gp = *(Il2CppObject**)((char*)(Il2CppObject*)p.ih + NA.offGrabPoint);
        Il2CppObject* body = InteractableVrb(in);
        const Vec3 at = GetPos(CallObj0(U.mGoGetTransform, p.go));
        const float speed = dt > 1e-4f ? sqrtf(Dist2(at, p.last)) / dt : 0;
        p.last = at;
        float& ease = *(float*)((char*)(Il2CppObject*)p.ih + PU.ease);
        const bool slow = PU.gpSlow && UAlive(gp) && *(bool*)((char*)gp + PU.gpSlow);
        ease += (1 - ease) * fminf(1.f, fmaxf(0.f, dt * (slow ? 3 * speed : 8)));
        {
            Mirroring quiet;
            if (!SafeCall(PU.mCheck, p.ih, nullptr, "a friend's hand holding on")) {
                PupFailed("the made hand's own code fails");
                if (g_pupBroken) return PupReleased(h, PN_FAIL, true);
            }
        }
        if (!UAlive(RefAt(p.ih, IT.offHoldInteractable))) return PupReleased(h, PN_GAME, true);
        if (now - p.since > 0.5 && g_pupFails) g_pupFails = 0;  // it works
        p.steers = PupSteersNow(p);
        if (UAlive(gp) && !g_pupNoFingers) {
            int side = h;
            void* a[2] = {&side, &dt};
            // a place the hand may slide along is turned to the OWNER's hand of that side in there: to this one instead, before
            bool* slide = PU.slide && PT.mAlign ? (bool*)((char*)gp + PU.slide) : nullptr;
            const bool slides = slide && *slide;
            if (slides) AlignGrab(gp, p.an), *slide = false;
            g_pupAs = h + 1;
            if (!SafeCall(PU.mBlend, gp, a, "the fingers of a friend's hand")) g_pupNoFingers = true;  // only the fingers: it holds without
            g_pupAs = 0;
            if (slides) *slide = true;
        }
        if (UAlive(body) && gun && UAlive(gun->key) && KeyVrb(body) != KeyVrb(gun->key)) {
            if (!PupGive(h, body, now)) return PupReleased(h, PN_GAME, true);
        } else p.offFrames = 0;
        Il2CppObject* was = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
        if (UAlive(gp) && gp != was && PupYours(gun = NetById(p.gun))) {  // the game's own code put the hand somewhere else
            char nm[96];
            ObjNameHash(CallObj0(H.mCompGameObject, gp), nm, sizeof(nm));
            PupSetGp(h, *gun, gp);
            NLOG("the game moved your friend's %s hand to the %s of your %s (120)", h ? "right" : "left", nm, NN(*gun));
            PupTell(h, p.no, PO_MOVED, 0, GpIdOf(*gun, gp));
        }
        PupOrder(p);
        if (UAlive(gp)) {  // their drawn hand sits on it
            Il2CppObject* t = CallObj0(H.mCompTransform, gp);
            TheirPart& d = g_theirPart[h];
            if (!d.part || il2cpp_gchandle_get_target(d.part) != t) FreeHandle(d.part), d.part = il2cpp_gchandle_new(t, false);
            Pose rel = {p.p.drawn[0], p.p.drawn[1], p.p.drawn[2], FromQ16(p.p.drawnQ[0]), FromQ16(p.p.drawnQ[1]), FromQ16(p.p.drawnQ[2]), FromQ16(p.p.drawnQ[3])};
            if (SanePose(&rel)) d.rel = rel, d.at = now;
        }
        return;
    }
    if (want && (!p.tried || p.no != p.p.no)) PupTake(h, play);
}
static void OnPuppetPacket(const char* buf, size_t n) {
    PupPacket k;
    if (n != sizeof(k)) return;
    memcpy(&k, buf, n);
    if (!PuppetOn() || k.hand > 1 || !E.peerSession || k.session != E.peerSession || k.level != g_netLevel) return;
    for (int i = 0; i < 3; i++) if (!SaneF(k.at[i]) || !SaneF(k.world[i]) || !SaneF(k.onGun[i]) || !SaneF(k.drawn[i])) return;
    Pup& p = g_pup[k.hand];
    const bool newOne = p.session != k.session || p.p.level != k.level;
    if (!newOne && (int32_t)(k.seq - p.p.seq) <= 0) return;  // late
    auto pose = [](const float* a, const int16_t* q) { return Pose{a[0], a[1], a[2], FromQ16(q[0]), FromQ16(q[1]), FromQ16(q[2]), FromQ16(q[3])}; };
    Pose w = pose(k.world, k.worldQ), g = pose(k.onGun, k.onGunQ);
    if (!SanePose(&w) || !SanePose(&g)) return;
    if (newOne) p.tried = false;
    if (newOne || p.p.no != k.no) p.world = p.onGun = HeldTrack();
    p.p = k, p.session = k.session, p.heard = NowSec();
    const double t = g_trackBase + (int32_t)(k.clock - g_trackWas) * 1e-4, play = g_track.pace >= 0 ? g_track.play : -1;
    if ((k.flags & PF1_MAIN) && !p.fromMain) p.onGun = HeldTrack();
    p.fromMain = k.flags & PF1_MAIN;
    HeldAt a = {t, w, w, {0, 0, 0}, false}, b = {t, g, g, {0, 0, 0}, false};
    HeldHear(p.world, &a, 1, play), HeldHear(p.onGun, &b, 1, play);
}

// ==== friend: your hand, wanted as a puppet there ====

struct PupWas { double first; Pose second; Vec3 main; bool from; float goes; };  // main: the main grip as seen then, if known
struct MyPup {
    int who = 1;  // whose gun it's on
    bool want = false, on = false, moved = false;
    bool grip = false;  // it's on a grip: your pull there is for the whole gun (else only for that part)
    uint8_t no = 0, press[5] = {};
    bool was[5] = {};
    uint32_t gun = 0, seq = 0;
    GpId id;
    PupPacket last = {};
    int ends = 0, tries = 0;
    double since = 0, sentAt = -1e9, offAt = -1e9;
    Vec3 place = {};      // the grab point's place on the gun when the hand closed (a pump's goes with the hand)
    bool pulls = false;   // it pulls at the gun from here (G7)
    double again = -1e9;  // until then the hand counts as still closed, though it looks around once more (PupOldWay)
    std::vector<PupWas> track;  // where the hand was, as told (the last 0.7 s)
    // given to this hand
    uint32_t gift = 0, epoch = 0;
    GpId giftGp;
    bool known = false;
    std::vector<NetItem::RoundList> rounds;
    double giftTill = 0;
    int waitNo = -1;      // the hold that waited for it: said once
};
static MyPup g_myPup[2];
static PerFriend<uint32_t> g_peerPuppetsOf;
#define g_peerPuppets g_peerPuppetsOf[g_who]  // the friend's game (its session) that has said it has them
struct PupRefused { GcHandle gp = 0; double until = 0; };
static PupRefused g_pupRefused[4];
static bool PuppetRefuses(Il2CppObject* gp) {  // their game said no to this place a moment ago
    for (auto& r : g_pupRefused) if (r.gp && NowSec() < r.until && il2cpp_gchandle_get_target(r.gp) == gp) return true;
    return false;
}
static int g_pupSilent = 0;  // so many holds in a row their game said nothing to
static bool PuppetsThere() { return PuppetOn() && E.peerSession && g_peerPuppets == E.peerSession; }
// Would this hand be a real one there, on one of these places?
static bool PuppetTakes(int hand, Il2CppObject* gp1, Il2CppObject* gp2) {
    return PuppetsThere() && GripsOn() && g_myPup[hand].tries < 3 && !PuppetRefuses(gp1) && !PuppetRefuses(gp2);
}
static bool PuppetWas(int hand, double t, Vec3 main, Pose* was, Pose* is, bool from) {  // shareforce.inc) your hand at a moment of your clock, and now (let go: where it was last, so it runs out by itself
    const auto& w = g_myPup[hand].track;
    if (w.empty()) return false;
    auto laid = [&](const PupWas& a) { return from && a.from ? PullLay(a.second, a.main, a.goes, main) : a.second; };  // as the owner's game lays it on: `main`, their main grip
    size_t i = w.size() - 1;
    while (i > 0 && w[i].first > t) i--;
    const PupWas& b = i + 1 < w.size() && t > w[i].first ? w[i + 1] : w[i];
    if (!w.back().from || !w[i].from || !b.from) from = false;
    *is = laid(w.back()), *was = laid(w[i]);
    if (&b != &w[i]) *was = HrBetween(*was, laid(b), (float)((t - w[i].first) / (b.first - w[i].first)));
    return true;
}
static bool PupOfGrip(NetItem& gun, Il2CppObject* gp) {  // only at a grab
    if (!PU.gripType || !PU.gripGp) return true;
    for (Il2CppObject* b : GripBodies(gun)) {
        void* arr = GetComponentsDeep(KeyGo(b), PU.gripType);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 32; i++) {
            Il2CppObject* g = (Il2CppObject*)ArrayAt(arr, i);
            if (UAlive(g) && RefAt(g, PU.gripGp) == gp) return true;
        }
    }
    return false;
}
static bool PuppetPulls(int hand) { return g_myPup[hand].grip; }  // partgrip.inc
static bool MyPuppet(int hand, uint32_t* gun) {
    if (hand < 0 || hand > 1 || !g_myPup[hand].want) return false;
    if (gun) *gun = g_myPup[hand].gun;
    return true;
}
static bool PuppetOnGun(uint32_t gun) {
    if (!gun) return false;
    for (int s = 2; s < 2 * kMaxPlayers; s++) if (const Pup& p = g_pupOf[s >> 1][s & 1]; p.on && p.gun == gun) return true;
    for (auto& m : g_myPup) if (m.want && m.gun == gun) return true;
    return false;
}
// The old requests for that gun: not said, the puppet does it
static bool PuppetMutes(uint32_t gun) {
    if (g_pupHeld >= 0) return g_pupHeld == 1;
    bool any = false;
    for (int h = 0; h < 2; h++) {
        const PartHold& p = g_partHold[h];
        if (p.entry >= 0 && p.gun == gun && !p.puppet && !p.byGame) return false;
        const MyPup& m = g_myPup[h];
        any |= m.gun == gun && gun && (m.want || NowSec() - m.offAt < 0.5);
    }
    return any;
}
static bool PuppetMutesWhat(uint8_t what, uint32_t gun) {  // magazine out, break action, attachment off, cylinder, safety, trapdoor (17 only follows a request of the old way)
    if (what == 3 && g_pupHeld < 0) for (auto& p : g_palm) if (p.gun == gun && gun) return false;  // your other hand, open, pushes the barrel
    return (what == 1 || what == 3 || what == 5 || what == 7 || what == 11 || what == 12) && PuppetMutes(gun);
}
static bool PupMutesHand(int h, uint32_t gun) {  // the old packets say whose hand it is
    const PartHold& p = g_partHold[h];
    const MyPup& m = g_myPup[h];
    if (!gun || g_workHand[h].id == gun || (p.entry >= 0 && p.gun == gun && !p.puppet)) return false;
    return m.gun == gun && (m.want || NowSec() - m.offAt < 0.5);
}
static bool PuppetMutesPart(const HandEntry& e) { return (e.kind == PK_LEVER || e.kind == PK_SLIDE || e.kind == PK_BOLT || e.kind == PK_TURN || e.kind == PK_GRIP) && (e.hand == 1 || e.hand == 2 ? PupMutesHand(e.hand - 1, e.id) : PuppetMutes(e.id)); }

static void PuppetEnd(int h, double now) {
    MyPup& m = g_myPup[h];
    if (!m.want) return;
    m.want = m.on = false, m.ends = 4, m.offAt = now, m.gift = 0;
    if (m.moved || m.pulls) ShareLeave(h);  // its piece may know nothing of that pull
    m.pulls = false;
}
// A hand on the AK's lever was a real one in the owner's game
static bool StateOn();    // partstate.inc
static bool LeverHand();
static bool SafetyTold(int kind) { return kind == PH_TURN + 2 && StateOn() && LeverHand() && PieceOn("SAFETYTELL_OFF"); }
static bool PuppetBegin(int h, NetItem& gun, int kind, const PartSpot& s, double now) {  // BeginHold
    MyPup& m = g_myPup[h];
    if (m.want) PuppetEnd(h, now);
    if (SafetyTold(kind)) return false;
    if (!PuppetsThere() || kind == PH_CLIP || (kind > PH_TURN + 3 && kind != PH_ROLL) || !UAlive(s.gp) || m.tries >= 3 || PuppetRefuses(s.gp)) return false;
    const int tries = m.tries;
    const uint8_t no = (uint8_t)(m.no + 1);
    const uint32_t seq = m.seq;
    std::vector<PupWas> track;
    if (ShareKeepOn()) track.swap(m.track);  // the pull of the hold before still fades, and goes by where the hand was
    m = MyPup();
    m.track.swap(track);
    m.who = g_who, m.no = no, m.seq = seq, m.tries = tries, m.want = true, m.gun = gun.id, m.since = now, m.id = GpIdOf(gun, s.gp), m.grip = PupOfGrip(gun, s.gp), m.place = GripPlace(gun, s.gp);
    for (int k = 0; k < 5; k++) m.was[k] = HandButton(h, kPupKeys[k], now);
    return true;
}
// This hold goes on the old way, with the hand still closed
static void PupOldWay(int h, double now, bool next) {
    MyPup& m = g_myPup[h];
    PartHold& p = g_partHold[h];
    PuppetEnd(h, now);
    if (!next) {
        m.tries = 3, m.offAt = -1e9;
        for (auto& r : g_pupRefused) r.until = 0;  // refused as a real hand's place only: the old way may
    }
    if (p.entry < 0) return;
    p.puppet = false, p.user = 0;
    if (g_partnerParts[p.entry].kind != PH_FOREGRIP || p.beam) return;
    const bool trigger = p.trigger;
    EndHold(h, PE_PIECE, now);
    m.again = now + 0.3;
    (trigger ? g_partPress[h].trig : g_partPress[h].grip) = false;
    (trigger ? g_workHand[h].trig : g_workHand[h].grip) = false;
}
static void PuppetSend(int h, double now) {
    MyPup& m = g_myPup[h];
    m.sentAt = now, m.last.seq = ++m.seq;
    To to(m.who);
    if (g_mySession) NetSend(&m.last, sizeof(m.last));
}
static void PartLookHeld(NetItem& gun, PartHold& p, int h, double now);  // partlook.inc
static void KnobHeld(NetItem& gun, Il2CppObject* gp, int hand, double now);  // insides.inc
// The same as with those
static bool OffAwaits(const PartHold& p, int h, bool gone) {
    static struct { uint32_t no = 0; double at = 0; } since[2];
    MyPup& m = g_myPup[h];
    auto& s = since[h];
    if (!gone || !p.puppet || !m.want || !m.on || (g_partnerParts[p.entry].kind != PH_ATTACH && p.entry != kTurnPart) || !PieceOn("ATTACHGIVE_OFF")) return false;
    const double now = NowSec();
    if (s.no != m.no) {
        s.no = m.no, s.at = now;
        NLOG("what your hand took off their gun is gone from its copy: your hand waits for it (120)");
    }
    return now - s.at < 0.8;
}
static void PuppetHeld(NetItem& gun, PartHold& p, int h, double now) {  // every frame of such a hold
    MyPup& m = g_myPup[h];
    Il2CppObject *gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr, *in = MG.input ? il2cpp_gchandle_get_target(MG.input) : nullptr;
    // The magazine is out in your hand, its copy is made anew
    if (!UAlive(gp) && m.want && (MagAwaits(p, h) || MagComing(p)) && PieceOn("MAGGIVE_OFF")) {
        static int logs = 0;
        if (m.waitNo != m.no && LogMore(logs, 30)) NLOG("the magazine from %s is out in your hand and its copy is made anew: your hand waits for it (121)", NN(gun));
        m.waitNo = m.no;
        const Pose w = PartnerHandPose(h), g = PoseRel(HeldSeat(gun), w);  // their game's hand goes on with yours meanwhile
        PupPacket& k = m.last;
        k.clock = (uint32_t)(int64_t)(g_time.frames * 1e4), k.flags &= (uint8_t)~PF1_MAIN;
        k.world[0] = w.px, k.world[1] = w.py, k.world[2] = w.pz, k.onGun[0] = g.px, k.onGun[1] = g.py, k.onGun[2] = g.pz;
        k.worldQ[0] = Q16(w.qx), k.worldQ[1] = Q16(w.qy), k.worldQ[2] = Q16(w.qz), k.worldQ[3] = Q16(w.qw);
        k.onGunQ[0] = Q16(g.qx), k.onGunQ[1] = Q16(g.qy), k.onGunQ[2] = Q16(g.qz), k.onGunQ[3] = Q16(g.qw);
        if (m.on && now - m.sentAt > 0.0085) PuppetSend(h, now);
        return;
    }
    if (!UAlive(gp) && m.want && OffAwaits(p, h, true)) return;  // their game's hand has it, and gives it to yours in a moment
    if (!UAlive(gp) || !m.want) return PartnerLetGo(h);
    if (!m.on && now - m.since > 0.7) {  // they said they can
        NLOG("no answer from their game about your hand on %s: the old way (120)", NN(gun));
        if (++g_pupSilent >= 2 && g_peerPuppets) {
            g_peerPuppets = 0;
            LOG("their game doesn't answer about your hands on their gun: the old way from here on (120)");
        }
        return PupOldWay(h, now, false);
    }
    PupPacket& k = m.last;
    memcpy(k.magic, kPupMagic, 4);
    k.session = g_mySession, k.level = g_netLevel, k.clock = (uint32_t)(int64_t)(g_time.frames * 1e4);
    k.hand = (uint8_t)h, k.no = m.no;
    const int kind = g_partnerParts[p.entry].kind;
    k.flags = PF1_WANT | (p.trigger ? PF1_TRIGGER : 0) | (p.beam || kind == PH_ATTACH ? PF1_ANYWAY : 0);
    k.gun = m.gun, k.item = m.id.item, k.hash = m.id.hash, k.at[0] = m.id.at.x, k.at[1] = m.id.at.y, k.at[2] = m.id.at.z;
    bool changed = false;
    k.keys = 0, k.touch = 0;
    for (int i = 0; i < 5; i++) {
        const bool d = HandButton(h, kPupKeys[i], now);
        if (d && !m.was[i]) m.press[i]++;
        changed |= d != m.was[i];
        m.was[i] = d, k.press[i] = m.press[i];
        if (d) k.keys |= (uint8_t)(1 << i);
    }
    auto axis = [&](int key) {
        void* a[2] = {&key, &h};
        Il2CppObject* v = PU.mAxis && UAlive(in) ? SafeInvoke(PU.mAxis, in, a, "reading a trigger") : nullptr;
        const float f = v ? *(float*)((char*)v + 0x10) : 0;
        return (uint8_t)(!SaneF(f) || f < 0 ? 0 : f > 1 ? 255 : f * 255);
    };
    k.trig = axis(4), k.grip = axis(5);
    for (int i = 0; i < 4 && PU.mTouch && UAlive(in); i++) {
        int key = kPupTouch[i];
        void* a[2] = {&key, &h};
        if (BoxedBool(SafeInvoke(PU.mTouch, in, a, "reading a finger"))) k.touch |= (uint8_t)(1 << i);
    }
    Vec3 main = {};
    const Pose w = PartnerHandPose(h);
    const bool from = PullFromOn() && (m.grip || (kind == PH_MAG && PieceOn("MAGPULL_OFF"))) && HeldMainSeen(gun.id, &main);
    if (from) k.flags |= PF1_MAIN;
    const float goes = from ? ShareGoes(h, gun.id, HeldPos(w), main) : 0;
    const Pose g = from ? PullTold(w, main, goes) : PoseRel(HeldSeat(gun), w), d = DrawnOnGun(gun.id, CallObj0(H.mCompTransform, gp), h);
    auto put = [](const Pose& a, float* at, int16_t* q) { at[0] = a.px, at[1] = a.py, at[2] = a.pz, q[0] = Q16(a.qx), q[1] = Q16(a.qy), q[2] = Q16(a.qz), q[3] = Q16(a.qw); };
    put(w, k.world, k.worldQ), put(g, k.onGun, k.onGunQ), put(d, k.drawn, k.drawnQ);
    m.track.push_back({g_time.frames, w, main, from, goes});
    while (g_time.frames - m.track.front().first > 0.7) m.track.erase(m.track.begin());
    if (changed || now - m.sentAt > 0.0085) PuppetSend(h, now);  // every frame at 90 a second; every other one at 144
    // what's shown at once here, before their game's answer: slide, bolt, thread, safety lever, trapdoor, and the pull on a grip
    if (m.moved && m.grip) ShareTake(h, gun, PartnerHandPose(h), GripPlace(gun, gp));
    else if (m.grip && kind != PH_FOREGRIP && PieceOn("PUMPPULL_OFF")) {  // a pump is taken by the slide's piece, which knows nothing of the pull
        ShareTake(h, gun, PartnerHandPose(h), m.place);
        if (ShareOut& s = g_shareOut[h]; s.closed && s.id == gun.id) {
            if (!m.pulls) NLOG("your hand on the %s of your friend's %s turns the gun at once here too (120)", g_partnerParts[p.entry].name, NN(gun));
            m.pulls = true, s.slides = kind == PH_SLIDE;
        }
    }
    PartLookHeld(gun, p, h, now);
    if (kind == PH_FOREGRIP) KnobHeld(gun, gp, h, now);
    if (!m.moved && (kind == PH_FOREGRIP || kind == PH_SLIDE || kind == PH_BOLT || kind == PH_TURN || kind == PH_TURN + 2 || kind == PH_TURN + 3 || kind == PH_ROLL) && g_partnerParts[p.entry].held) {
        g_pupHeld = 1;
        g_partnerParts[p.entry].held(gun, p, h, now);
        g_pupHeld = -1;
    }
}
static void PupOntoGp(int h, NetItem& gun, const GpId& id) {  // their game put the hand somewhere else
    PartHold& p = g_partHold[h];
    Il2CppObject *in = nullptr, *gp = GpFind(id, &in), *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *at = gp ? CallObj0(H.mCompTransform, gp) : nullptr;
    if (!UAlive(at) || !UAlive(ih)) return;
    FreeHandle(p.gp), FreeHandle(p.part), FreeHandle(p.at);
    p.gp = il2cpp_gchandle_new(gp, false), p.part = il2cpp_gchandle_new(in, false), p.at = il2cpp_gchandle_new(at, false);
    const Vec3 v = GetPos(at);
    p.inHand = PosOf(PoseRel(PartnerHandPose(h), {v.x, v.y, v.z, 0, 0, 0, 1})), p.onPart = {0, 0, 0};
    PartnerPose(ih, gp, nullptr);
    MyPup& m = g_myPup[h];
    m.moved = true, m.grip = PupOfGrip(gun, gp);
    if (!m.grip) ShareLeave(h);  // the pull was at the old place
    char nm[96];
    ObjNameHash(CallObj0(H.mCompGameObject, gp), nm, sizeof(nm));
    NLOG("their game moved your hand to the %s of %s (120)", nm, NN(gun));
}
static void PupRefuse(Il2CppObject* gp, double now) {
    PupRefused* r = &g_pupRefused[0];
    for (auto& x : g_pupRefused) if (x.until < r->until) r = &x;
    FreeHandle(r->gp);
    r->gp = gp ? il2cpp_gchandle_new(gp, false) : 0, r->until = now + 1.5;
}
static void OnPuppetMsg(const std::string& msg) {
    Rd r(msg);
    const uint8_t type = r.u8();
    const double now = NowSec();
    if (type == 58) {
        const int bits = r.u8();
        float strength = r.f(), secs = r.f();
        if (r.bad || !PuppetOn() || !SaneF(strength) || !SaneF(secs)) return;
        strength = fminf(1.f, fmaxf(0.f, strength)), secs = fminf(1.f, fmaxf(0.f, secs));
        for (int h = 0; h < 2; h++) {
            Il2CppObject* ih = (bits >> h & 1) && MyPuppet(h, nullptr) && g_myPup[h].who == g_who && g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
            if (!UAlive(ih) || !PU.mBuzz || OwnBuzzHad(h, now)) continue;  // you've felt it: partsound.inc
            g_handBusy[h] = now;  // ForeignBuzz: this one is for you
            void* a[2] = {&strength, &secs};
            SafeCall(PU.mBuzz, ih, a, "vibration from your friend's gun");
        }
        return;
    }
    const uint8_t op = r.u8();
    const uint32_t level = r.u32();
    const int h = r.u8();
    const uint8_t no = r.u8(), why = r.u8();
    GpId id;
    id.item = r.u32(), id.hash = r.u32(), id.at.x = r.f(), id.at.y = r.f(), id.at.z = r.f();
    if (r.bad || !PuppetOn()) return;
    if (op == PO_HELLO) {
        if (g_peerPuppets != E.peerSession) LOG("your friend's game can take your hands as real ones (120)");
        g_peerPuppets = E.peerSession;
        return;
    }
    if (op == PO_BROKEN) {
        g_peerPuppets = 0;
        LOG("your friend's game can't use your hands as real ones after all: the old way from here on (120)");
        for (int i = 0; i < 2; i++) if (g_myPup[i].want && g_myPup[i].who == g_who && g_partHold[i].puppet) PupOldWay(i, now, false);
        return;
    }
    if (h > 1 || level != g_netLevel || !SaneF(id.at.x) || !SaneF(id.at.y) || !SaneF(id.at.z)) return;
    MyPup& m = g_myPup[h];
    PartHold& p = g_partHold[h];
    NetItem* gun = NetById(m.gun);
    if (!m.want || m.who != g_who || m.no != no || p.entry < 0 || !p.puppet || !gun) return;  // that hold is over
    Il2CppObject* gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    const char* reason = why < sizeof(kPupWhy) / sizeof(kPupWhy[0]) ? kPupWhy[why] : "?";
    if (op == PO_ON) {
        m.on = true, m.tries = 0, g_pupSilent = 0;
        TripSeen(now - m.since);
        NLOG("your hand is on %s in their game after %.0f ms (120)", NN(*gun), (now - m.since) * 1000);
    } else if (op == PO_MOVED) PupOntoGp(h, *gun, id);
    else if (op == PO_NO) {
        NLOG("their game says no to your hand on %s: %s (120)", NN(*gun), reason);
        g_pupSilent = 0;
        const bool grip = g_partnerParts[p.entry].kind == PH_FOREGRIP && !p.beam;
        if (why == PN_GUN) return PuppetEnd(h, now), void(p.puppet = false);  // it left their hand: GripLetGo decides
        PupRefuse(gp, now);
        if (why == PN_HAND && !grip) return EndHold(h, PE_HAND, now);
        const int tries = ++m.tries;
        PupOldWay(h, now, grip && tries < 3 && why != PN_FAIL);  // a grip: the next best place first, with the hand still closed
    } else if (op == PO_OFF) {
        if (why == PN_GAME) return EndHold(h, PE_PIECE, now);
        if (why == PN_FAIL) return PupOldWay(h, now, false);
        if (why == PN_FAR) return EndHold(h, PE_FAR, now);
        PuppetEnd(h, now), p.puppet = false;  // the gun left their hand: GripLetGo decides
        if (why != PN_GUN) p.user = 0;        // nothing heard for a moment: the old way begins
    } else if (op == PO_GAVE) {
        m.epoch = r.u32(), m.known = GetMagRounds(r, &m.rounds);
        if (r.bad) m.known = false;
        m.gift = id.item, m.giftGp = id, m.giftTill = now + 1.0;
    }
}
static void PupGifts(int h, double now) {  // what came off in your hand there: into your hand here
    MyPup& m = g_myPup[h];
    if (!m.gift) return;
    NetItem* c = NetById(m.gift);
    if (!m.want || now > m.giftTill || (c && c->mine)) return void(m.gift = 0);
    Il2CppObject* in = nullptr;
    if (!c || c->lookalike || !UAlive(c->key)) return;  // it's on its way
    Il2CppObject *gp = GpFind(m.giftGp, &in), *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    if (!gp || !UAlive(ih) || UAlive(RefAt(ih, IT.offHoldInteractable))) return;
    const uint32_t id = m.gift;
    m.gift = 0;
    if (HostOf(*c) && !DetachBody(c->key)) {
        NLOG("%s came off your friend's gun in your hand, but not off your copy of it: it falls (120)", NN(*c));
        return;
    }
    if (m.epoch > c->epoch) c->epoch = m.epoch;
    if (m.known) c->rounds = m.rounds;
    PartnerLetGo(h);
    MagCame(id);
    GripTake(id, h, in, gp, "%s came off your friend's gun in your hand: it's yours now (120)");
}

// ==== both ====

// Your palm and the copy let each other through while your hand is on it
static uint32_t PupPassGun(int h) {
    if (const uint32_t g = PartnerHolding(h) ? 0 : ClipPalmGun(h)) return g;  // your palm on a clip in it
    // 0.64 The hand that has just put a magazine in opened beside the gun and pushed it 44 mm out of their hand
    if (!PartnerHolding(h) && g_magNatWas[h].gun && NowSec() - g_magNatWas[h].at < 1.0 && PieceOn("MAGNEAR_OFF")) return g_magNatWas[h].gun;
    return PuppetOn() && !PartnerHolding(h) && PartnerHolding(1 - h) && PieceOn("FREEPALM_OFF") ? g_partHold[1 - h].gun : 0;
}
static uint32_t PuppetGunOf(int h) { return g_pup[h].on ? g_pup[h].gun : 0; }
static bool PupPalmOff(int h) {
    if (!PuppetOn() || !PU.wrist || !NU.offHandCol) return false;
    if (PartnerHolding(h)) return !g_partHold[h].byGame;
    NetItem* gun = HandPassOn() ? nullptr : NetById(PupPassGun(h));
    return gun && UAlive(gun->key) && UAlive(g_netPlayer) && UAlive(HandOf(g_netPlayer, h)) && Dist2(PosOf(PartnerHandPose(h)), GetPos(KeyTransform(gun->key))) < 0.45f * 0.45f;
}
static std::string PalmsSay(const NetItem& gun) {  // heldforce.inc, for the log: what of you could have turned it
    char s[160];
    auto one = [&](int h) { return PartnerHolding(h) && g_partHold[h].gun == gun.id ? g_partnerParts[g_partHold[h].entry].name : g_held[h].vrb ? "something in it" : g_handPass[h].id == gun.id ? "empty, passes" : "empty"; };
    snprintf(s, sizeof(s), "your left hand: %s%s, right: %s%s", one(0), PupPalmOff(0) ? ", passes" : "", one(1), PupPalmOff(1) ? ", passes" : "");
    return s;
}
static void PupPalms() {
    static bool set[2];
    for (int h = 0; h < 2; h++) {
        const bool on = PupPalmOff(h);
        if (!on && !set[h]) continue;
        Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hc = UAlive(ih) && NU.offHandCol ? RefAt(ih, NU.offHandCol) : nullptr;
        if (UAlive(hc)) *(bool*)((char*)hc + PU.wrist) = on;  // the wrist menu writes it every frame, for the same
        set[h] = on;
    }
}
static void PuppetStep(double at, float step) {  // every step of the physics, before the game's pulls (ShareOutStep)
    if (!PuppetOn()) return;
    EachFriend([&] {
        const double play = g_track.pace >= 0 ? g_track.play + (FrameClock(at) - g_time.frames) + step : -1;
        g_pupPlayWas = g_pupPlay, g_pupPlay = play;
        for (int h = 0; h < 2; h++) {
            PupMove(h, play);
            PupSure(h, step);
            PupKeeps(h);
            if (g_pup[h].on && UAlive(g_pup[h].ih)) PupOrder(g_pup[h]);
        }
    });
    PupPalms();
}
static void PuppetFriend(double now, float dt, bool& making) {  // g_who's hands
    PER_FRIEND(uint32_t, toldTo, 0);
    PER_FRIEND(uint32_t, toldLevel, 0);
    if (PuppetOn() && PartnerTogether() && (toldTo != E.peerSession || toldLevel != g_netLevel)) {
        toldTo = E.peerSession, toldLevel = g_netLevel;
        if (!g_pupBroken) PupTell(0, 0, PO_HELLO, 0, GpId());
    }
    PER_FRIEND(bool, saidBroken, false);
    if (g_pupBroken != saidBroken && (!g_pupBroken || PartnerTogether())) {
        saidBroken = g_pupBroken;
        if (g_pupBroken) PupTell(0, 0, PO_BROKEN, PN_FAIL, GpId());
    }
    if (PuppetOn() && !g_pupBroken && PartnerTogether() && g_netPlayer && !making) {  // made beforehand, one a frame: not in the middle of a grab
        for (int h = 0; h < 2; h++) if (!g_pup[h].on && PupMade(h) && !g_pup[h].measured && PupEmpty(h)) PupMeasure(h);  // made while your own hand held something
        else if (!g_pup[h].on && !PupMade(h)) {
            PupMake(h), making = true;
            break;
        }
    }
    const double play = g_track.pace >= 0 ? g_track.play : -1;
    for (int h = 0; h < 2; h++) PupFrame(h, now, dt, play);
}
static void PuppetFrame(double now) {  // after PartGripFrame
    static double last = 0;
    if (!PuppetWanted() || !g_cfg.puppetHands || !PartnerOn() || !NetOn()) {  // co-op was ended in the main menu: nobody's hand is left on anything
        EachFriend([] { for (int h = 0; h < 2; h++) PupReleased(h, PN_LEVEL, false); });
        for (int h = 0; h < 2; h++) PuppetEnd(h, now);
        return;
    }
    if (!PU.tried && PT.tried && MG.tried) ResolvePuppet();
    g_pupFrame++;
    const float dt = last > 0 ? fminf(0.1f, (float)(now - last)) : 0.011f;
    last = now;
    bool making = false;
    EachFriend([&] { PuppetFriend(now, dt, making); });
    for (int h = 0; h < 2; h++) {
        MyPup& m = g_myPup[h];
        Who who(m.who);
        if (m.want && (g_partHold[h].entry < 0 || !g_partHold[h].puppet)) PuppetEnd(h, now);
        PupGifts(h, now);
        if (now < m.again && !HandButton(h, 4, now) && !HandButton(h, 5, now)) m.again = -1e9;  // really open
        if (!m.want && now > m.again && g_partHold[h].entry < 0 && !g_partPress[h].grip && !g_partPress[h].trig) m.tries = 0;
        if (!m.want && m.ends > 0 && now - m.sentAt > 0.02) m.ends--, m.last.flags = 0, PuppetSend(h, now);
    }
    PupPalms();
}
