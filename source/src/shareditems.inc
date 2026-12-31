// ==== shared items: the items themselves ====
// netitems.inc has the overview, the message channel and the calls into the game
// One shared item = one physical thing: a gun, a magazine

enum { NM_SPAWN = 1, NM_STATE = 2, NM_CLAIM = 3, NM_GONE = 4, NM_STATE_NOW = 5,  // NOW: an attachment came on or off
       NM_ROUNDS = 6,    // what's in its magazine(s)
       NM_WANT = 7,      // our copy of it is gone: send it again
       NM_USED = 8,      // your item was used up in our game (recycled)
       NM_SWITCH = 9,    // owner: its switches (a laser on or off...) as they are now
       NM_VENDO = 10, NM_VENDO_OPEN = 11,  // a vending machine's screen; its tray and chute (vendo.inc)
       NM_TUBE = 12,    // a loot tube: it came, it left, what the joiner has in it (tubes.inc)
       NM_GRID = 13,    // what's in it (grids.inc)
       NM_LIST = 14, NM_LACK = 15,  // a sandbox: what lies here that isn't shared; what the other hasn't got
       NM_SHOP = 17,    // the shopkeepers' boxes (stores.inc)
       NM_KEEP = 18,    // the answer to a claim: no, I have it in my hand or on me (it always counts)
       NM_FUZE = 19, NM_BOOM = 20,  // a grenade: what was done to it; it went off (grenades.inc)
       NM_BAG = 22,     // owner: the bag is open or closed (bags.inc)
       NM_YES = 23,     // the answer to a claim: it's yours (the others are NM_KEEP, and NM_GONE with kGoneForGood)
       NM_SETOFF = 24,  // you set off the owner's grenade here (a nanite one, shot): theirs goes off for real (grenades.inc)
       NM_VSCROLL = 25, // a list on a vendo's screen was scrolled: where it is now (vendo.inc)
       NM_SOSIG = 27,   // how a Sosig was made: its seed and the spawn gun's options (spawns.inc)
       NM_WOUND = 26,   // a wound drawn on an enemy: where on it, how big (wounds.inc)
       NM_LOOSE = 28,   // the level's loot nobody has taken: where it lies in my game (looseloot.inc)
       NM_SAME = 21,    // joiner: my item `id` is the same loot as your `epoch` (we both took it); host: yes, yours goes
       NM_PIN = 30,     // the pin you pulled out of a grenade is in this hand of yours, or no longer (grenades.inc)
       NM_PLEASE = 29, NM_ANSWER = 31,  // please do this to your gun; yes or no (partner.inc)
       NM_LOAD = 16 };  // a round of mine into your gun or magazine: will it go in? yes or no (loading.inc)
enum { NK_WORLD = 0, NK_LEFT = 1, NK_RIGHT = 2, NK_ITEM = 3, NK_BODY = 4, NK_HIDDEN = 5, NK_COUNT };
enum { NF_RIDES = 2 };   // lying in the world: on that thing in its owner's hand, its place is ON it: 122
enum { NF_LOCKED = 1 };  // (in an item) seated: the gun feeds from it
enum { NF_SLUNG = 8 };   // (with NF_TAKE) it hangs across their back or chest: only by its handle
enum { NF_TAKE = 4 };    // (in a pocket on its owner) the others may take it: belts.inc

#include <algorithm>
#include "nudge_rules.h"
#include "held_rules.h"
#include "kick_rules.h"
#include "hold_rules.h"
#include "loose_rules.h"
// A thing as the level made it, in both games: where it lay, or whose it was
struct Taken {
    bool loot = false;
    uint32_t def = 0, enemy = 0;
    uint8_t slot = 0;
    Vec3 at = {0, 0, 0};
    bool homed = false;      // where it appeared as the level was made is known: the same in both games
    Vec3 home = {0, 0, 0};   // wherever it was kicked or carried to since
};
struct NetItem {
    uint32_t id = 0, epoch = 1, defHash = 0;
    std::vector<std::pair<double, Pose>> path;  // 79: where it went since it appeared; replayed for the friend
    double pathDelay = 0, pathMoved = 0, pathAt = 0;
    bool mine = false;
    uint8_t who = 0;              // not mine: whose (their slot)
    Il2CppObject* key = nullptr;  // the item's own VirtualRigidbody (a magazine's stays its own inside a gun)
    HoldSteady steady;            // 120: in the friend's hand (hold_rules.h)
    LooseTrack loose;             // 0.48: lying or flying, moment by moment (loose_rules.h)
    Pose looseShown = {};         // ...as it was placed by that, in frame looseFrame
    uint32_t looseFrame = 0;
    GcHandle handle = 0;
    char name[48] = "";
    Pose origin = {};            // where it lay before anyone picked it up (finds the friend's twin)
    uint32_t fromSession = 0;    // the friend's game it came from
    bool lookalike = false;      // couldn't make a real copy: a look-alike stands in
    Il2CppObject* lookGo = nullptr;
    std::vector<GcHandle> restored;  // objects made from snapshots (destroyed when replaced)
    // owner side
    bool heldLocal = false, dirty = false;
    bool partsAway = false;      // a part isn't where it rests (a break action left open): sent also while it lies
    double partsAwayAt = -1e9;
    double partsBackAt = -1e9;   // its parts came back to rest, or it was let go: said a few more times
    int saveTries = 0;           // the game couldn't save it yet (a round just off a bundle): tried again
    int heldHand = -1;           // the hand it goes by (both hands on it: the one that had it first)
    double fed = -1e9;  // a tippy machine puts rounds into it just now (levers.inc)
    int roundsIn = -1;  // 66: yours, in your hands: how many rounds are in it (NoteGiven)
    double gaveAt = -1e9;  // ...and when one last came out; the friend's gun: out of a chamber
    double eatenAt = -1e9;  // follower: this round of theirs went into your gun just now: not seen in their hand any more
    double lastSnapshot = -1e9, lastPoseSent = -1e9, lastMoved = -1e9, lastRoundsLook = -1e9;
    Pose lastPose = {};
    uint8_t lastKind = 255, lastFlags = 0;
    uint32_t lastParent = 0, roundsHash = 0;
    uint32_t lastStuck = 0;  // which ones
    double nextPose = 0, nextParts = 0;  // 102: at most 30 a second each
    struct Thread { uint8_t kind; GcHandle h; uint32_t hash; float turns; double sent; float want; double got; double boutAt = -1e9;
        float theirs = 0; double theirsAt = -1e9, heldTill = -1e9; };  // your hand turns it: what they say of it, 120
    std::vector<Thread> threads;  // 81: what's screwed onto it
    int threadBodies = -1;  // which bodies that list was made from: ThreadsSeen
    double gapSince = 0;                     // follower: its rounds should be drawn and aren't, since
    int lastBodies = -1, lastAttached = -1;  // how many bodies are stuck to it; how many aren't magazines we share
    uint32_t lastJsonHash = 0;   // last snapshot sent; follower: the one the copy was made from
    std::vector<GcHandle> stuckNow;  // bodies stuck to it last frame (to notice one falling off)
    uint32_t fromEnemy = 0;      // it was an enemy's: the enemy's shared number...
    uint8_t enemySlot = 0;       // ...and where it had it (BL_)
    bool loot = false;           // picked up where the level put it (the friend has the same one)
    bool spent = false;          // a fired round (a hull): never made into a real, live one here (66/67)
    int32_t seed = 0;            // 105: the number the game gives each thing and saves with it: a copy has the same one
    const void* seedOf = nullptr;  // ...as read off this object (only compared)
    Taken was;                   // what it was before anybody shared it, and which of the friend's it can't be
    std::vector<std::pair<uint32_t, uint32_t>> knew;
    uint32_t sameAs = 0;         // the friend's: looks like the one of ours with this number (SameTaken)
    uint32_t cameIn = 0;         // a magazine that was in a gun when that was shared: the gun's number
    // follower side
    bool following = false, stored = false, init = false, guarded = false;
    uint8_t kind = NK_WORLD, flags = 0, curKind = 255;
    double hidAt = 0;     // since when it's hidden: in a pocket that shows nothing, or worn
    bool leftBy = false;  // taken over from somebody who left
    bool gliding = false;        // on its way into a gun or a holster: moves at a capped speed
    uint32_t parent = 0, curParent = 0, lastSeq = 0, lastPartsSeq = 0;
    Pose target = {};            // where they have it, relative to what `kind` says
    Pose rel = {};               // the same, smoothed
    Pose cur = {};               // where our copy is in the world
    uint32_t placedFrame = 0;
    bool idles = false;            // follower: one of many, lies still: not looked at in this picture (Crowded)
    double lastPoseRecv = 0, lastWant = -1e9;
    std::string pending;         // newer snapshot not applied yet
    std::vector<std::pair<uint32_t, uint32_t>> pendingKids;  // items of their own inside it: id, name
    Pose pendingRoot = {};
    double lastReplace = -1e9;
    bool pendingNow = false;
    // parts of our copy that are items of their own: kept, switched off; the separate copy is what you see
    struct Hidden { GcHandle go; uint32_t child; };
    std::vector<Hidden> hidden;
    std::vector<GcHandle> wells;  // its magazine wells, kept from doing anything by themselves
    typedef std::vector<std::pair<uint32_t, bool>> RoundList;  // round type, spent
    std::vector<RoundList> rounds;  // per magazine: what the friend's holds
    bool roundsDirty = false;
    // chambers (barrel order): owner: last read; follower: what the friend's gun has
    struct ChamberState { uint32_t defHash; bool has, fired; double at; bool slides = false; };  // slides: that round is still on its way in, 68
    // (68/99) follower, per chamber: filled by us; empty since, though theirs isn't; until when what they say doesn't count
    struct Take { bool full = false; double emptyAt = 0, until = 0; };
    std::vector<Take> takes;
    Il2CppObject* wholeShown = nullptr;  // 99: only compared: the pocketed bunch that was told of
    uint8_t bunchKind = 255, bunchShown = 255, bunchHand = 0;  // 99: FollowBunch, holders.inc
    double bunchKindAt = 0, bunchMade = -1;
    std::vector<ChamberState> chambers;
    GcHandle barrelsArr = 0, gun = 0, magsArr = 0;
    GcHandle carrierObj = 0;         // holders.inc: the clip or speedloader it is; 0: neither, -1: not looked yet
    int8_t carrier = -1;
    std::vector<RoundList> carried;  // ...and what the friend's has in it
    double barrelsTried = -1e9, lastVisuals = -1e9;
    double lastChamberRead = -1e9, lastChamberApply = -1e9, lastChamberSent = -1e9;
    // other objects that came out of the snapshot but aren't attached yet: carried along with the item until the game attaches them
    struct Companion { GcHandle h; Pose rel; bool origKin; };
    std::vector<Companion> companions;
    // moving parts (slide, hammer, bolt...): the item's child transforms
    GcHandle partsArr = 0;
    uint32_t partCount = 0;
    std::vector<uint32_t> partHash;
    struct PartState { Vec3 lp; Quat lq; double changed; bool have, on; Vec3 restLp; Quat restLq; bool restOn;
                       Vec3 curLp; Quat curLq; bool curInit; double sent;  // cur: follower, smoothed toward lp/lq
                       struct Then { double t; Vec3 lp; Quat lq; } then[6]; int thens; };  // follower: when it was there, by their clock
    float handClock = 0;           // follower: how far its parts are shown by the clock their hands are shown by (0..1)
    std::vector<PartState> parts;  // owner: last seen (and how it rests); follower: last received
    // round models: owner: last sent; follower: where the friend's are, drawn by our own RoundDisplays
    struct Mirror { uint32_t def; bool fired, on, onMag;  // onMag: rel is how it sits in the magazine, not in the gun
                    Pose rel, cur; bool curInit; double at, sent;
                    GcHandle disp; uint32_t shownDef; bool shownFired, shown; };
    std::vector<Mirror> mirror;
    Pose mirrorBase[2] = {};               // follower: where the item and its magazine were when they were drawn
    // a round leaves the top of the magazine: what was the second one is the first from then on
    uint8_t magShift = 0;                  // owner: counted so far; follower: as last received
    int magHad = -1;                       // owner: rounds at the last look
    uint32_t tookPrint = 0;
    bool printed = false;  // what was in it when you took it (LastRounds)
    double roundsAt = 0, roundsFirst = 0;  // follower: when the contents last changed; since when they wait
    bool ownHidden = false;
    // switches on it and on what's attached to it (NA.sw), in the same order in both games
    struct SwitchRef { uint8_t kind; GcHandle h; uint16_t was = 65535; };  // was: a copy's lock, as it was last seen here
    std::vector<SwitchRef> switches;
    int switchBodies = -1;            // how many bodies they were looked for on (-1: not yet)
    std::vector<uint16_t> switchVals;  // owner: last sent or known; follower: last received
    // follower: in the friend's hands or on their body, so not to be grabbed here
    struct GrabOff { GcHandle h; bool orig; size_t off; };
    std::vector<GrabOff> grabOff;
    struct BunchOff { GcHandle h, profile; };
    std::vector<BunchOff> bunchOff;  // ...nor scooped up into a bunch of yours (each Throwable's profile, 99)
    bool noGrab = false;
    Il2CppObject* reachKey = nullptr;   // the copy that can be fetched from a distance (below)
    Il2CppObject* noGrabKey = nullptr;  // the copy they were switched off on: a new one starts grabbable
    Pin grabGroup;                      // the group it led then: a new one starts grabbable too
    // follower: they've just got it and haven't said yet where they have it: since when (0: they have)
    double unplaced = 0;
    double joinedAt = 0;    // owner: an attachment shared on its own, on a gun of yours since then
    std::string madeFrom;   // follower: the snapshot our copy was just made from, and when
    double madeAt = -1e9;
    Vec3 madeWhere = {0, 0, 0};  // it's moved to the friend's a moment later
    // a grenade (grenades.inc): its script, and what was done to it: owner: now; follower: as told, and when
    GcHandle nade = 0;
    Il2CppObject* nadeKey = nullptr;  // the copy it was looked for on
    int8_t nadeKind = -1;             // -1: no grenade
    uint8_t crushed = 0;              // yours: a capsule you crushed just now, in the left hand 1, the right 2
    bool nadeShown = false;           // follower: the copy looks like it
    std::string nadeSrc;              // follower (nanite): its real damage source; the copy carries a harmless one
    bool setOffSent = false;          // follower: told the owner that ours was set off here
    struct Fuze { uint8_t bits = 0; float timer = 0, impact = 0, spoon = 0; double at = 0; } fuze;
    uint16_t fuzeSent = 0xFFFF;       // owner: the bits told last (0xFFFF: none yet)
    double litAt = 0;
    Pose nadePos = {};                // owner: where it was last
    // a bag (bags.inc): is it one; open or closed: what the owner told, what the friend's is like
    Il2CppObject* bagKey = nullptr;   // the copy it was looked for on
    bool isBag = false, bagHangs = false;
    int8_t bagTold = -1, bagWant = -1;
    uint32_t bagToldTo = 0;
    double bagTried = 0;
    bool gave = false;                // it was mine, and I let `who` have it: they need my yes
    bool claimed = false;             // owner: it was theirs, and they haven't said yes yet
    double claimedAt = 0, claimSaid = 0;  // since when; when it was last said
    // follower: let loose because you're about to push it (120, nudge.inc)
    uint32_t ride = 0, rideWas = 0;  // 122: what it lies on, in the friend's hand (heldforce.inc)
    Pose rideRel = {}, rideNow = {};
    Nudge nudge;
    bool bumped = false;              // something of yours bumped into it since the last look
    bool passBy = false;              // it's shown inside a loose one: its collisions are off meanwhile
    Pose nudgeSeen = {};              // where theirs lies, and since when
    uint8_t nudgeKind = 255;
    double nudgeStill = 0;
    double handAt = -1e9;             // follower: it was last anywhere but lying loose in their world
};
// Wait for their yes before it's put into anything
static struct { bool on = false; Pose at = {}; std::vector<uint32_t> wear; } g_leaver;  // whoever is just leaving, and drops what they carry (leavers.inc)
static void LeaverClothes(const std::vector<uint32_t>& had);
static bool Unanswered(const NetItem& n) { return n.mine && n.claimed && NowSec() - n.claimedAt < 10.0; }
static void NudgeFrame(double now);  // nudge.inc
static void NudgeKids();
static void SettleSoft(Il2CppObject* key, bool still);  // handbody.inc
static void SettleFrame(double now);
static void NudgeEnd(NetItem& n);
static bool NudgeLoose(NetItem& n);
static bool HeldLoose(NetItem& n);  // heldforce.inc
static bool HeldIsFree(const NetItem& n);
static void HeldGone(NetItem& n, const char* why);
static void HeldTouch(NetItem& n, int slot);
static void HeldFrame(double now, float dt);
static void CarryFrame(double now);
static void HandBodyFrame(double now);  // handbody.inc
static void RidePlace(NetItem& n, float dt);
static bool SosigHasIt(Il2CppObject* st);  // sosigguns.inc
static bool SaveShared(NetItem& n, std::string* json, Pose* root, bool alone);  // bags.inc
static void EmptyBag(NetItem& n);
static void BagHandles(NetItem& n, std::vector<Il2CppObject*>& keep);
static void BreechHandles(NetItem& n, std::vector<Il2CppObject*>& keep);  // actions.inc
static void PartnerGrabs(NetItem& n, bool on, std::vector<Il2CppObject*>& keep);  // partner.inc
static bool PartnerStale(const NetItem& n);
static bool PartnerHas(Il2CppObject* in);
static void BagGone(uint32_t id);
static std::vector<NetItem> g_net;
static bool Of(const NetItem& n) { return !n.who || n.who == g_who; }
static bool Theirs(const NetItem& n) { return !n.mine && Of(n); }  // this friend's
static uint32_t g_netLevel = 0, g_netNextId = 1, g_netSeq = 0, g_netFrameNo = 0;
static GcHandle g_netPlayerPin = 0;          // keeps it alive: sounds can come during a level change, before
                                             // the next frame, and a freed player's address may hold something else
#define NLOG(...)                       \
    do {                                \
        if (NlogOk()) {                 \
            LOG(__VA_ARGS__);           \
        }                               \
    } while (0)

static void ResolveNetOnce() {
    if (!NA.tried && IT.tried) ResolveNet();
}
static bool NetOn() { return NA.ok && g_cfg.shareItems && g_cfg.mode != Config::OFF; }
static const char* NN(const NetItem& n) { return n.name[0] ? n.name : "item"; }

// Looked up many times a frame, and a NetItem is large: walking the list each time is slow
static uint16_t g_idHint[1024], g_keyHint[1024];
static uint32_t HintSlot(uint64_t v) { return (uint32_t)((v * 0x9E3779B97F4A7C15ull) >> 54); }
static NetItem* NetById(uint32_t id) {
    if (!id) return nullptr;
    uint16_t& hint = g_idHint[HintSlot(id)];
    if (hint < g_net.size() && g_net[hint].id == id) return &g_net[hint];
    for (size_t i = 0; i < g_net.size(); i++)
        if (g_net[i].id == id) return hint = (uint16_t)i, &g_net[i];
    return nullptr;
}
// While one of these exists, asking about hundreds of things in a row uses sets instead of walking the lists for each
struct LookMany {
    std::unordered_set<const void*> keys, copies, dynamic, enemys;  // items' bodies; objects of the friend's copies; NetIsDynamic; EnemysThing
    LookMany();
    ~LookMany();
};
static const LookMany* g_many = nullptr;
static NetItem* NetByKey(Il2CppObject* key) {
    if (!key || (g_many && !g_many->keys.count(key))) return nullptr;
    uint16_t& hint = g_keyHint[HintSlot((uint64_t)(uintptr_t)key)];
    if (hint < g_net.size() && g_net[hint].key == key) return &g_net[hint];
    for (size_t i = 0; i < g_net.size(); i++)
        if (g_net[i].key == key) return hint = (uint16_t)i, &g_net[i];
    return nullptr;
}

static Il2CppObject* KeyTransform(Il2CppObject* key) {  // the transform that moves it (the whole group's)
    Il2CppObject* rb = VrbBody(key);
    return CallObj0(H.mCompTransform, Alive(rb) ? rb : key);
}
static Il2CppObject* KeyGo(Il2CppObject* key) { return UAlive(key) ? CallObj0(H.mCompGameObject, key) : nullptr; }
static Pose GoPose(Il2CppObject* go) { return ReadPose(CallObj0(U.mGoGetTransform, go)); }

static Il2CppObject* KeyStorable(Il2CppObject* key) {
    Il2CppObject* go = KeyGo(key);
    return Alive(go) ? GetComponent(go, IT.storableType) : nullptr;
}
// Two magazines clipped together are ONE item: a CompoundMagazine on it, and a Magazine script on each of the two below it
static void* CoupledMags(Il2CppObject* key) {  // Magazine[], in the same order in both games; null: it isn't such a pair
    Il2CppObject* go = NA.magazineType && NA.coupledType ? KeyGo(key) : nullptr;
    return UAlive(go) && UAlive(GetComponent(go, NA.coupledType)) ? GetComponentsDeep(go, NA.magazineType) : nullptr;
}
// 0.74[R] 738 shared things, 621 of them loose rounds
static bool PieceOn(const char* off);
static bool CrowdOn() { return PieceOn("CROWD_OFF"); }
static bool Crowded() { return g_net.size() > 150 && CrowdOn(); }
static const uint32_t kCrowdTurn = 6;
static bool IsRoundGo(Il2CppObject* go);  // actions.inc
static bool PlainRound(Il2CppObject* key) {  // known by the object and the engine's own one behind it: another thing at the same place in memory is asked anew
    static struct { Il2CppObject* key; void* native; bool is; } known[2048];
    if (!key || !U.cachedPtrOffset) return false;
    void* native = *(void**)((char*)key + U.cachedPtrOffset);
    if (!native) return false;
    auto& k = known[((uint64_t)(uintptr_t)key * 0x9E3779B97F4A7C15ull) >> 53];
    if (k.key != key || k.native != native) k = {key, native, IsRoundGo(KeyGo(key))};
    return k.is;
}
static Il2CppObject* MagOf(Il2CppObject* key) {  // its Magazine script, when it is one (of a pair: the one in a gun, else the first)
    if (Crowded() && PlainRound(key)) return nullptr;
    Il2CppObject* go = NA.magazineType ? KeyGo(key) : nullptr;
    Il2CppObject* m = UAlive(go) ? GetComponent(go, NA.magazineType) : nullptr;
    if (UAlive(m)) return m;
    void* two = CoupledMags(key);
    m = nullptr;
    for (uint32_t i = 0, c = two ? il2cpp_array_length(two) : 0; i < c; i++) {
        Il2CppObject* x = (Il2CppObject*)ArrayAt(two, i);
        if (!UAlive(x)) continue;
        if (!m) m = x;
        if (NA.offMagWell && UAlive(*(Il2CppObject**)((char*)x + NA.offMagWell))) return x;
    }
    return m;
}
static std::vector<Il2CppObject*> MagScripts(Il2CppObject* key) {  // all of them: one, or the two of a pair
    std::vector<Il2CppObject*> out;
    if (void* two = CoupledMags(key)) {
        for (uint32_t i = 0, c = il2cpp_array_length(two); i < c; i++) if (UAlive((Il2CppObject*)ArrayAt(two, i))) out.push_back((Il2CppObject*)ArrayAt(two, i));
    } else if (Il2CppObject* m = MagOf(key)) out.push_back(m);
    return out;
}
// A clip comes and goes like a magazine, so it stays an item of its own while it's in a rifle
static bool ClipNatHeld(NetItem& n);  // clipnat.inc
static bool IsClipItem(Il2CppObject* v);  // clips.inc (these three)
static bool PutClipIn(Il2CppObject* gun, Il2CppObject* clip);
static bool TakeClipOut(Il2CppObject* clip);
static bool ComesAndGoes(Il2CppObject* v) { return MagOf(v) || IsClipItem(v); }
// The shared item whose group this one is part of right now, null when it's on its own
static NetItem* HostOf(const NetItem& n) {
    if (!UAlive(n.key)) return nullptr;
    Il2CppObject* r = KeyVrb(n.key);
    return r && r != n.key ? NetByKey(r) : nullptr;
}

static Pose PoseMul(const Pose& a, const Pose& b) {  // a then b (b given in a's space)
    Quat qa = {a.qx, a.qy, a.qz, a.qw}, qb = {b.qx, b.qy, b.qz, b.qw};
    Vec3 o = QRot(qa, {b.px, b.py, b.pz});
    Quat q = QMul(qa, qb);
    return {a.px + o.x, a.py + o.y, a.pz + o.z, q.x, q.y, q.z, q.w};
}
static Vec3 LerpV(Vec3 a, Vec3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
static Pose PoseRel(const Pose& a, const Pose& b) {  // b in a's space
    Quat ia = QInv({a.qx, a.qy, a.qz, a.qw});
    Vec3 d = QRot(ia, {b.px - a.px, b.py - a.py, b.pz - a.pz});
    Quat q = QMul(ia, {b.qx, b.qy, b.qz, b.qw});
    return {d.x, d.y, d.z, q.x, q.y, q.z, q.w};
}
static const Pose kNoPose = {0, 0, 0, 0, 0, 0, 1};
static bool PoseDiffers(Vec3 a, Quat qa, Vec3 b, Quat qb) {
    float dp = (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z);
    float dq = fabsf(qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w);
    return dp > 1e-8f || dq < 0.999999f;
}
static bool PoseDiffers(const Pose& a, const Pose& b) {
    return PoseDiffers({a.px, a.py, a.pz}, {a.qx, a.qy, a.qz, a.qw}, {b.px, b.py, b.pz}, {b.qx, b.qy, b.qz, b.qw});
}
// Where your body is for things you wear: at the head, turned like it but upright
static Pose BodyFrame(const Pose& head) {
    Quat y = YawQuat(QYaw({head.qx, head.qy, head.qz, head.qw}));
    return {head.px, head.py, head.pz, y.x, y.y, y.z, y.w};
}

static bool GoActive(Il2CppObject* go) {
    return !H.mActiveSelf || ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(go, H.mActiveSelf);
}

// The group an item's body is part of (null: on its own)
static Il2CppObject* CompoundOf(Il2CppObject* key) {
    if (!UAlive(key) || !NA.offVrbParent) return nullptr;
    Il2CppObject* comp = *(Il2CppObject**)((char*)key + NA.offVrbParent);
    if (!UAlive(comp) && IT.compoundType) {  // the root body may not point at its compound: find it by its body
        Il2CppObject* rb = VrbBody(key);
        Il2CppObject* go = UAlive(rb) ? CallObj0(H.mCompGameObject, rb) : nullptr;
        comp = UAlive(go) ? GetComponent(go, IT.compoundType) : nullptr;
    }
    return UAlive(comp) ? comp : nullptr;
}
// The MeleeWeapons of a thing and of all it's joined to
static void* MeleeOf(Il2CppObject* key, Il2CppObject* type) {
    static const bool off = TEST_SWITCH("BAYONETGROUP_OFF");
    Il2CppObject* group = off ? nullptr : CompoundOf(key);
    return GetComponentsDeep(KeyGo(group ? group : key), type);
}

// How many bodies the item's group has (a gun with its magazine in: 2)
static int CompoundChildren(Il2CppObject* key, void** items) {
    *items = nullptr;
    if (!NA.offCompChildren || !UAlive(key)) return 0;
    Il2CppObject* comp = CompoundOf(key);
    if (!comp) return 0;
    Il2CppObject* list = *(Il2CppObject**)((char*)comp + NA.offCompChildren);
    if (!list) return 0;
    void* arr = *(void**)((char*)list + 0x10);
    int size = *(int*)((char*)list + 0x18);
    if (!arr || size <= 0) return 0;
    uint32_t cap = il2cpp_array_length(arr);
    if ((uint32_t)size > cap) size = (int)cap;
    *items = arr;
    return size;
}
// The other bodies stuck to an item, in the group's order
static int StuckBodies(Il2CppObject* key, Il2CppObject** out, int cap) {
    void* items;
    int n = CompoundChildren(key, &items), got = 0;
    for (int i = 0; i < n && got < cap; i++) {
        Il2CppObject* v = (Il2CppObject*)ArrayAt(items, (uint32_t)i);
        if (UAlive(v) && v != key) out[got++] = v;
    }
    return got;
}

// The friend's copy is joined to what one of your hands holds
static Il2CppObject* BunchOf(Il2CppObject* v) {
    Il2CppObject* go = NA.throwableType && UAlive(v) ? KeyGo(v) : nullptr;
    Il2CppObject* t = UAlive(go) ? GetComponent(go, NA.throwableType) : nullptr;
    Il2CppObject* b = UAlive(t) ? *(Il2CppObject**)((char*)t + NA.offThrowGroup) : nullptr;
    return UAlive(b) ? b : nullptr;
}
// 99: the friend's rounds on the list of a bunch in your hand (MultiGrabInstance.children), looked up each frame
static std::vector<uint32_t> g_handBunch;
static void NoteHandBunch() {
    static const bool off = TEST_SWITCH("BUNCHTAKE_OFF");
    g_handBunch.clear();
    if (off || !NA.offBunchKids) return;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* bunch = BunchOf(g_held[h].vrb);
        if (!bunch) continue;
        Il2CppObject* kids = *(Il2CppObject**)((char*)bunch + NA.offBunchKids);
        int n = 0;
        ListAt(kids, 0, &n);
        for (int i = 0; i < n && i < 64; i++) {
            Il2CppObject* t = ListAt(kids, i, &n);
            Il2CppObject* v = UAlive(t) ? StorableVrb(GetComponent(CallObj0(H.mCompGameObject, t), IT.storableType)) : nullptr;
            NetItem* it = UAlive(v) ? NetByKey(v) : nullptr;
            if (it && !it->mine) g_handBunch.push_back(it->id);
        }
    }
}
static bool JoinedToHeld(const NetItem& n) {
    if (n.mine || n.lookalike || !UAlive(n.key)) return false;
    for (uint32_t id : g_handBunch)
        if (id == n.id) return true;
    Il2CppObject* root = KeyVrb(n.key);
    for (int h = 0; h < 2; h++)
        if (UAlive(g_held[h].vrb) && KeyVrb(g_held[h].vrb) == root) return true;
    return false;
}

// After a group's members became yours: none of them is held still any more
static void UnfreezeGroup(Il2CppObject* root) {
    if (!UAlive(root)) return;
    Il2CppObject* stuck[16];
    int ns = StuckBodies(root, stuck, 16);
    SetVrbFlagOnly(root, false);
    for (int k = 0; k < ns; k++) SetVrbFlagOnly(stuck[k], false);
    Il2CppObject* comp = CompoundOf(root);
    if (comp && NA.mCompUpdate) SafeInvoke(NA.mCompUpdate, comp, nullptr, "letting a bundle move");
}

static void DestroyCopyObject(Il2CppObject* o) {
    if (!Alive(o)) return;
    const char* oc = il2cpp_class_get_name(il2cpp_object_get_class(o));
    DestroyLater((oc && !strcmp(oc, "GameObject")) ? o : CallObj0(H.mCompGameObject, o));
}

static std::unordered_set<Il2CppObject*> g_copyWells;

typedef void (*WellUpdateFn)(Il2CppObject*, const MethodInfo*);
typedef void (*WellTriggerFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static WellUpdateFn orig_WellUpdate = nullptr;
static WellTriggerFn orig_WellTrigger = nullptr;
static size_t g_offTriggerWell = 0;
static Il2CppObject* g_wellRuns = nullptr;  // the one copy's well that runs this moment, by partmag.inc (0.45)
static void hk_WellUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (!g_copyWells.empty() && self != g_wellRuns && g_copyWells.count(self)) return;
    orig_WellUpdate(self, mi);
}
static void hk_WellTrigger(Il2CppObject* self, Il2CppObject* other, const MethodInfo* mi) {
    if (!g_copyWells.empty() && self && g_offTriggerWell &&
        g_copyWells.count(*(Il2CppObject**)((char*)self + g_offTriggerWell)))
        return;
    orig_WellTrigger(self, other, mi);
}

static void WellTriggers(Il2CppObject* well, bool on) {
    void* a[1] = {&on};
    if (NA.mWellTriggers && UAlive(well)) SafeInvoke(NA.mWellTriggers, well, a, "switching a magazine well");
}
// A magazine no well may take in (Magazine.recentlyRemoved: the game's own "just came out" timer, set far ahead)
static void MagInsertable(Il2CppObject* key, bool on) {
    if (!NA.offMagRecent) return;
    for (Il2CppObject* m : MagScripts(key)) *(float*)((char*)m + NA.offMagRecent) = on ? -1e9f : 1e9f;
}
static void GuardCopy(NetItem& n) {
    if (n.guarded) return;
    n.guarded = true;
    MagInsertable(n.key, false);
    Il2CppObject* go = NA.wellType ? KeyGo(n.key) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, NA.wellType) : nullptr;
    uint32_t cnt = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < cnt; i++) {
        Il2CppObject* w = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(w)) continue;
        WellTriggers(w, false);
        g_copyWells.insert(w);
        n.wells.push_back(il2cpp_gchandle_new(w, false));
    }
}
static void MagNatLeave(const NetItem& gun);  // partmag.inc
static void SeatLeave(const NetItem& n);      // gamegrip.inc
static void UnguardCopy(NetItem& n, bool inUse) {  // inUse: it's yours now and works again
    MagNatLeave(n);  // your magazine in its well comes out first
    SeatLeave(n);
    for (GcHandle h : n.wells) {
        Il2CppObject* w = il2cpp_gchandle_get_target(h);
        g_copyWells.erase(w);
        if (inUse && UAlive(w) && NA.offWellMag && !UAlive(*(Il2CppObject**)((char*)w + NA.offWellMag))) WellTriggers(w, true);
        il2cpp_gchandle_free(h);
    }
    n.wells.clear();
    if (n.guarded && inUse) MagInsertable(n.key, true);
    n.guarded = false;
}

static bool BoxedTrue(Il2CppObject* r) { return r && *(bool*)((char*)r + 0x10); }

// Which of a pair sits (or would sit) in this well: the one that lies nearest to its seat (partmag.inc: MagPoseAt)
static bool MagPoseAt(Il2CppObject* well, float t, Pose* out);
static Il2CppObject* MagForWell(const std::vector<Il2CppObject*>& two, Il2CppObject* well) {
    Pose seat;
    if (two.size() < 2 || !MagPoseAt(well, 1, &seat)) return two.empty() ? nullptr : two[0];
    Il2CppObject* best = nullptr;
    float bd = 1e9f;
    for (Il2CppObject* m : two) {
        Pose p = GoPose(CallObj0(H.mCompGameObject, m));
        float x = p.px - seat.px, y = p.py - seat.py, z = p.pz - seat.pz, d = x * x + y * y + z * z;
        if (d < bd) bd = d, best = m;
    }
    return best;
}
// Put a magazine into a gun for real (the way the game does when it loads a save)
static bool InsertForReal(Il2CppObject* gunKey, Il2CppObject* magKey, bool lock) {
    if (IsClipItem(magKey)) return PutClipIn(gunKey, magKey);
    const std::vector<Il2CppObject*> scripts = MagScripts(magKey);
    Il2CppObject* go = KeyGo(gunKey);
    if (scripts.empty() || !UAlive(go) || !NA.wellType || !NA.mWellInsert || !NA.offWellMag) return false;
    MagInsertable(magKey, true);
    void* arr = GetComponentsDeep(go, NA.wellType);
    uint32_t cnt = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < cnt; i++) {
        Il2CppObject* w = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(w) || UAlive(*(Il2CppObject**)((char*)w + NA.offWellMag))) continue;
        float pos = 1.0f;
        bool skip = true;
        void* a[3] = {MagForWell(scripts, w), &pos, &skip};
        if (!BoxedTrue(SafeInvoke(NA.mWellInsert, w, a, "putting a magazine in"))) continue;
        void* a2[1] = {&skip};
        if (lock && NA.mWellLock) SafeInvoke(NA.mWellLock, w, a2, "seating a magazine");
        return true;
    }
    return false;
}

// Take a body out of the gun it's joined to here (the friend took it out, or the gun's copy is about to be rebuilt)
static bool InBundle(Il2CppObject* v);
static bool BunchFix() {
    static const bool on = !TEST_SWITCH("BUNCH_OFF");
    return on;
}
static bool DetachBody(Il2CppObject* key) {
    if (KeyVrb(key) == key) return true;
    if (BunchFix() && InBundle(key)) {  // 99: a round out of a bunch: it couldn't, so its copy was thrown away and asked for again and again
        LeaveBundle(KeyGo(key));
        return KeyVrb(key) == key;
    }
    if (IsClipItem(key)) return TakeClipOut(key);
    Il2CppObject* mag = MagOf(key);
    Il2CppObject* w = mag && NA.offMagWell ? *(Il2CppObject**)((char*)mag + NA.offMagWell) : nullptr;
    if (!UAlive(w) || !NA.mWellRemove) return false;
    if (NA.mWellUnlock) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a magazine");
    bool no = false;
    void* a[3] = {&no, &no, &no};
    SafeInvoke(NA.mWellRemove, w, a, "taking a magazine out");
    if (g_copyWells.count(w)) WellTriggers(w, false);  // taking one out switches them on again
    MagInsertable(key, false);
    return KeyVrb(key) == key;
}

// ==== letting go of what belongs to an item ====

static void FreeHandle(GcHandle& h) {
    if (h) il2cpp_gchandle_free(h);
    h = 0;
}
// COMPANIONFREE_OFF: as before (it hung in the air beside the copy, held still for good)
static bool CompanionFix() {
    static const bool off = TEST_SWITCH("COMPANIONFREE_OFF");
    return !off;
}
static bool InAHand(Il2CppObject* v);
static bool CompanionLeaves(NetItem& n, Il2CppObject* v, bool origKin) {
    if (!CompanionFix() || !UAlive(v) || KeyVrb(v) != v) return false;
    NetItem* own = NetByKey(v);
    bool hand = InAHand(v);
    if ((!own || own == &n) && !hand) return false;
    if (own && !own->mine && !hand) return true;  // a copy of its own: placed by itself
    Il2CppObject *go = KeyGo(v), *st = KeyStorable(v);
    SetVrbKinematic(v, st && NA.offInStorage && RefAt(st, NA.offInStorage) ? origKin : false);
    for (size_t i = 0; i < n.restored.size();) {
        Il2CppObject* o = il2cpp_gchandle_get_target(n.restored[i]);
        if (o != go && o != st && o != v) { i++; continue; }
        il2cpp_gchandle_free(n.restored[i]);
        n.restored.erase(n.restored.begin() + i);
    }
    NLOG("%s came with your friend's copy of %s and is yours by now: it moves freely again (109)", own ? NN(*own) : "what's in your hand", NN(n));
    return true;
}
static void FreeCompanions(NetItem& n, bool restoreKinematic) {
    for (auto& c : n.companions) {
        Il2CppObject* v = il2cpp_gchandle_get_target(c.h);
        if (!restoreKinematic && CompanionLeaves(n, v, c.origKin)) {
            il2cpp_gchandle_free(c.h);
            continue;
        }
        if (restoreKinematic && UAlive(v) && KeyVrb(v) == v) SetVrbKinematic(v, c.origKin);
        il2cpp_gchandle_free(c.h);
    }
    n.companions.clear();
}
static void FreeSwitches(NetItem& n) {
    for (auto& s : n.switches) il2cpp_gchandle_free(s.h);
    n.switches.clear();
    n.switchBodies = -1;
}
static void FreeThreads(NetItem& n);  // below
static void FreeCarrier(NetItem& n);  // holders.inc
static void FreeParts(NetItem& n) {
    FreeSwitches(n);
    FreeHandle(n.partsArr);
    n.partCount = 0;
    n.partHash.clear();
    n.parts.clear();
    FreeThreads(n);
    FreeHandle(n.barrelsArr);
    FreeHandle(n.gun);
    FreeHandle(n.magsArr);
    FreeCarrier(n);
    n.barrelsTried = -1e9;
    n.lastVisuals = -1e9;
}
static void FreeMirror(NetItem& n);

// Whether our copy may be grabbed here: never while the friend has it in a hand or on their body
static Il2CppObject* GroupLedBy(const NetItem& n) {
    Il2CppObject* c = !n.lookalike && UAlive(n.key) && KeyVrb(n.key) == n.key ? CompoundOf(n.key) : nullptr;
    return c;
}
static void SetGrabbable(NetItem& n, bool on, bool reach = false) {
    for (auto& g : n.grabOff) {
        Il2CppObject* o = il2cpp_gchandle_get_target(g.h);
        if (UAlive(o)) *(bool*)((char*)o + g.off) = g.orig;
        il2cpp_gchandle_free(g.h);
    }
    n.grabOff.clear();
    for (auto& b : n.bunchOff) {
        Il2CppObject *o = il2cpp_gchandle_get_target(b.h), *p = il2cpp_gchandle_get_target(b.profile);
        if (UAlive(o) && UAlive(p) && !RefAt(o, NA.offThrowProfile)) StoreRef(o, (char*)o + NA.offThrowProfile, p);
        il2cpp_gchandle_free(b.h), il2cpp_gchandle_free(b.profile);
    }
    n.bunchOff.clear();
    n.noGrab = !on;
    n.noGrabKey = n.key;
    n.reachKey = on && reach ? n.key : nullptr;
    n.grabGroup = nullptr;
    if ((on && !reach) || !NA.interactableType || n.lookalike || !UAlive(n.key)) return;
    std::vector<Il2CppObject*> gos;
    gos.push_back(KeyGo(n.key));
    for (auto& c : n.companions) gos.push_back(KeyGo(il2cpp_gchandle_get_target(c.h)));  // parts not attached yet
    Il2CppObject* group = GroupLedBy(n);
    n.grabGroup = group;
    std::vector<Il2CppObject*> keep;  // what's in their backpack can be taken out, also while they hold it
    if (!on) BagHandles(n, keep), BreechHandles(n, keep);  // ...and the shells out of an open break action: 68
    PartnerGrabs(n, on, keep);
    auto set = [&](Il2CppObject* o, size_t off) {
        if (!UAlive(o) || n.grabOff.size() >= 256) return;
        if (std::find(keep.begin(), keep.end(), o) != keep.end()) return;
        bool* f = (bool*)((char*)o + off);
        n.grabOff.push_back({il2cpp_gchandle_new(o, false), *f, off});
        *f = on;
        static bool told = false;
        if (on && !told) told = true, LOG("your friend's things can be fetched from a distance too");
    };
    // only the group's own two: other items in the group look after themselves
    Il2CppObject* groupGo = group ? CallObj0(H.mCompGameObject, group) : nullptr;
    // 99: rounds in the friend's hand or pocket aren't scooped up by the ones in yours
    static const bool scoop = TEST_SWITCH("NOSCOOP_OFF");
    auto alone = [&](Il2CppObject* t) {
        Il2CppObject* p = UAlive(t) ? RefAt(t, NA.offThrowProfile) : nullptr;
        if (!UAlive(p) || n.bunchOff.size() >= 64) return;
        n.bunchOff.push_back({il2cpp_gchandle_new(t, false), il2cpp_gchandle_new(p, false)});
        StoreRef(t, (char*)t + NA.offThrowProfile, nullptr);
        static bool told = false;
        if (!told) told = true, LOG("rounds in your friend's hands and pockets don't jump into a bunch of yours (99)");
    };
    if (!on && !scoop && NA.offThrowProfile && NA.throwType) {
        if (UAlive(groupGo)) alone(GetComponent(groupGo, NA.throwType));
        for (Il2CppObject* go : gos) alone(UAlive(go) ? GetComponent(go, NA.throwType) : nullptr);
    }
    if (UAlive(groupGo) && groupGo != gos[0]) {
        if (!on) set(GetComponent(groupGo, NA.interactableType), NA.offGrabAllowed);
        size_t off = on ? NA.offReachStill : NA.offDistantGrabbable;
        if (NA.throwType && off) set(GetComponent(groupGo, NA.throwType), off);
    }
    for (Il2CppObject* go : gos) {
        for (int k = 0; k < 2; k++) {
            Il2CppObject* type = k ? NA.throwType : NA.interactableType;
            size_t off = on ? (k ? NA.offReachStill : 0) : k ? NA.offDistantGrabbable : NA.offGrabAllowed;
            void* arr = type && off && UAlive(go) ? GetComponentsDeep(go, type) : nullptr;
            uint32_t cnt = arr ? il2cpp_array_length(arr) : 0;
            for (uint32_t i = 0; i < cnt; i++) set((Il2CppObject*)ArrayAt(arr, i), off);
        }
    }
}

// The copy itself (or just what we keep about it, when it isn't ours to destroy)
struct GoneCopy { GcHandle h; double at; };
static std::vector<GoneCopy> g_goneCopies;
static void ForgetGoneCopies(double olderThan) {
    double now = NowSec();
    for (size_t i = g_goneCopies.size(); i-- > 0;)
        if (now - g_goneCopies[i].at > olderThan) il2cpp_gchandle_free(g_goneCopies[i].h), g_goneCopies.erase(g_goneCopies.begin() + (long)i);
}
static bool RecentlyGoneCopy(Il2CppObject* o) {
    if (!o || g_goneCopies.empty()) return false;
    ForgetGoneCopies(3.0);
    for (auto& g : g_goneCopies)
        if (il2cpp_gchandle_get_target(g.h) == o) return true;
    return false;
}
// It was told as a put; the no gave it "back": twice
struct SeedAt { int32_t seed; double at; };
static std::vector<SeedAt> g_seedsLost, g_seedsIn;  // copies that went, own things that went into a grid: the last 10 s
static bool SeedsOff() {
    static const bool off = TEST_SWITCH("SWALLOWSEED_OFF");
    return off;
}
static void NoteSeed(std::vector<SeedAt>& l, int32_t seed) {
    if (!seed || SeedsOff()) return;
    const double now = NowSec();
    for (size_t i = l.size(); i-- > 0;)
        if (now - l[i].at > 10.0 || l[i].seed == seed) l.erase(l.begin() + (long)i);
    if (l.size() < 256) l.push_back({seed, now});
}
static bool SeedNoted(const std::vector<SeedAt>& l, int32_t seed) {
    for (auto& s : l)
        if (s.seed == seed && NowSec() - s.at <= 10.0) return true;
    return false;
}
// 63: what a copy was made of is meant to go with it
struct Leftover { GcHandle h; double at; };
static std::vector<Leftover> g_leftovers;
static void NoteLeftover(Il2CppObject* key) {
    if (UAlive(key) && g_leftovers.size() < 64 && !TEST_SWITCH("LEFTOVER_OFF")) g_leftovers.push_back({il2cpp_gchandle_new(key, false), NowSec()});
}
static bool IsLeftover(Il2CppObject* o) {
    for (auto& l : g_leftovers)
        if (il2cpp_gchandle_get_target(l.h) == o) return true;
    return false;
}
// Something that turned up by a spawner is new, unless it's what's left of a copy of the friend's, or a spent hull
static bool ReallyNew(Il2CppObject* storable) {
    if (TEST_SWITCH("BUNCH_OFF")) return true;
    Il2CppObject* v = StorableVrb(storable);
    if (!v || (!IsLeftover(v) && !RecentlyGoneCopy(v) && !IsSpentRound(storable))) return true;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("something by a spawner isn't new (%s): not shared again", IsSpentRound(storable) ? "a spent round" : "what's left of a copy of your friend's");
    return false;
}
static NetItem* NetByKey(Il2CppObject* key);
static bool InAHand(Il2CppObject* v);
static void ForceDropKey(Il2CppObject* key);
static void LeftoversFrame(double now) {
    for (size_t i = 0; i < g_leftovers.size();) {
        Leftover& l = g_leftovers[i];
        Il2CppObject* o = il2cpp_gchandle_get_target(l.h);
        bool done = !UAlive(o) || NetByKey(o) || NetByKey(KeyVrb(o));  // gone as meant, or shared again
        if (!done && now - l.at > 1.0) {
            bool held = InAHand(o);
            if (held && now - l.at < 6.0) {
                i++;
                continue;
            }
            static int logs = 0;
            char nm[64];
            ObjName(KeyGo(o), nm, sizeof(nm));
            if (LogMore(logs, 20)) LOG("a leftover of a copy of your friend's %s was still here%s: removed (it would be a ghost double)", nm, held ? ", in your hand" : "");
            if (held) ForceDropKey(o);
            DestroyLater(KeyGo(o));
            done = true;
        }
        if (!done) {
            i++;
            continue;
        }
        il2cpp_gchandle_free(l.h);
        g_leftovers[i] = g_leftovers.back();
        g_leftovers.pop_back();
    }
}

// What's there a second later all the same is removed and named in the log
static void DestroyWhole(Il2CppObject* v) {
    if (!UAlive(v)) return;
    static const bool off = TEST_SWITCH("WHOLETWIN_OFF");
    Il2CppObject* stuck[16];
    int ns = !off && KeyVrb(v) == v && !InBundle(v) ? StuckBodies(v, stuck, 16) : 0;
    Il2CppObject* rb = VrbBody(v);
    if (!off) NoteLeftover(v);
    DestroyLater(CallObj0(H.mCompGameObject, Alive(rb) ? rb : v));
    for (int k = 0; k < ns; k++) {
        if (!UAlive(stuck[k]) || NetByKey(stuck[k])) continue;
        NoteLeftover(stuck[k]);
        DestroyLater(KeyGo(stuck[k]));
    }
    if (!off && UAlive(v)) DestroyLater(KeyGo(v));
}

static void FreeCopy(NetItem& n, bool destroyCopy) {
    HeldGone(n, "it goes");
    NudgeEnd(n);
    if (!n.mine && !n.lookalike) NoteSeed(g_seedsLost, n.seed);
    n.seed = 0, n.seedOf = nullptr;
    if (destroyCopy && !n.mine && !n.lookalike && UAlive(n.key) && g_goneCopies.size() < 64) g_goneCopies.push_back({il2cpp_gchandle_new(n.key, false), NowSec()});
    FreeHandle(n.nade);
    n.nadeKey = nullptr;
    n.nadeKind = -1;
    FreeMirror(n);
    FreeCompanions(n, false);
    FreeParts(n);
    for (GcHandle h : n.stuckNow) il2cpp_gchandle_free(h);
    n.stuckNow.clear();
    for (auto& h : n.hidden) il2cpp_gchandle_free(h.go);
    n.hidden.clear();
    if (destroyCopy && !n.mine) {
        EmptyBag(n);
        if (n.lookalike) {
            if (Alive(n.lookGo)) DestroyObj(n.lookGo);
        } else if (UAlive(n.key)) {
            // 99: out of its bunch first, else the whole bunch went with it, yours too
            if (BunchFix() && InBundle(n.key)) LeaveBundle(KeyGo(n.key));
            // shared items joined to it here stay: they're copies of their own
            for (auto& o : g_net)
                if (&o != &n && UAlive(o.key) && KeyVrb(o.key) == n.key && !DetachBody(o.key) && !o.mine) NoteLeftover(o.key), o.key = nullptr;
            NoteLeftover(n.key);
            Il2CppObject* rb = HostOf(n) ? nullptr : VrbBody(n.key);
            // and whatever else is on it: a scope must not stay behind when the gun is made anew
            Il2CppObject* stuck[16];
            int ns = KeyVrb(n.key) == n.key ? StuckBodies(n.key, stuck, 16) : 0;
            Il2CppObject* whole = CallObj0(H.mCompGameObject, Alive(rb) ? rb : n.key);
            for (int k = 0; k < ns; k++)
                if (!NetByKey(stuck[k])) DestroyLater(KeyGo(stuck[k]));
            DestroyLater(whole);
        }
        for (GcHandle h : n.restored) {
            Il2CppObject* o = il2cpp_gchandle_get_target(h);
            bool another = false;  // came off it and is an item of its own since
            for (auto& q : g_net) another |= &q != &n && UAlive(q.key) && UAlive(o) && (o == q.key || KeyGo(q.key) == o);
            if (!another) DestroyCopyObject(o);
        }
    }
    UnguardCopy(n, false);
    SetGrabbable(n, true);
    for (GcHandle h : n.restored) il2cpp_gchandle_free(h);
    n.restored.clear();
    FreeHandle(n.handle);
    n.key = n.lookGo = n.bagKey = nullptr;
    n.lookalike = n.following = false;
}

static void RemoveNet(uint32_t id, bool destroyCopy) {
    for (size_t i = 0; i < g_net.size(); i++)
        if (g_net[i].id == id) {
            FreeCopy(g_net[i], destroyCopy);
            g_net.erase(g_net.begin() + i);
            return;
        }
}

// ==== messages: [type u8][id u32][epoch u32][level u32] + type-specific ====
struct Wr {
    std::string s;
    void u8(uint8_t v) { s += (char)v; }
    void u16(uint16_t v) { s.append((const char*)&v, 2); }
    void u32(uint32_t v) { s.append((const char*)&v, 4); }
    void f(float v) { s.append((const char*)&v, 4); }
    void pose(const Pose& p) {
        f(p.px), f(p.py), f(p.pz), f(p.qx), f(p.qy), f(p.qz), f(p.qw);
    }
    void str(const std::string& v) {
        u32((uint32_t)v.size());
        s += v;
    }
};
struct Rd {
    const std::string& s;
    size_t o = 0;
    bool bad = false;
    explicit Rd(const std::string& v) : s(v) {}
    bool need(size_t n) {
        if (bad || o > s.size() || n > s.size() - o) bad = true;
        return !bad;
    }
    uint8_t u8() { return need(1) ? (uint8_t)s[o++] : 0; }
    uint16_t u16() {
        uint16_t v = 0;
        if (need(2)) memcpy(&v, s.data() + o, 2), o += 2;
        return v;
    }
    uint32_t u32() {
        uint32_t v = 0;
        if (need(4)) memcpy(&v, s.data() + o, 4), o += 4;
        return v;
    }
    float f() {
        float v = 0;
        if (need(4)) memcpy(&v, s.data() + o, 4), o += 4;
        return v;
    }
    Pose pose() {
        Pose p;
        p.px = f(), p.py = f(), p.pz = f(), p.qx = f(), p.qy = f(), p.qz = f(), p.qw = f();
        if (!SanePose(&p)) bad = true;
        return p;
    }
    std::string str() {
        uint32_t n = u32();
        if (!need(n)) return std::string();
        std::string v = s.substr(o, n);
        o += n;
        return v;
    }
};

struct ItemPlace { uint8_t kind, flags; uint32_t parent; Pose rel; };
static ItemPlace PlaceOf(NetItem& n);

// A snapshot, and which parts of it are items of their own: it's only "the same as before" if both are
static uint32_t SnapshotHash(const std::string& json, const std::vector<std::pair<uint32_t, uint32_t>>& kids) {
    uint32_t h = Fnv(json.c_str());
    for (auto& k : kids) h = (h ^ k.first) * 16777619u;
    return h;
}

// 79: where a new item that's being replayed for the friend is to be shown now (false: not replayed)
static bool ReplayPose(NetItem& n, uint8_t kind, const Pose& live, double now, Pose* out) {
    if (n.path.empty()) return false;
    if (kind != NK_WORLD || now - n.pathAt > 6.0) {  // picked up, or taking too long: where it is
        n.path.clear();
        return false;
    }
    auto& pa = n.path;
    if (now - pa.back().first >= 0.03) {
        const Pose& l = pa.back().second;
        float dx = live.px - l.px, dy = live.py - l.py, dz = live.pz - l.pz;
        float dq = fabsf(live.qx * l.qx + live.qy * l.qy + live.qz * l.qz + live.qw * l.qw);
        if (dx * dx + dy * dy + dz * dz > 1e-6f || dq < 0.99999f) n.pathMoved = now;
        if (pa.size() < 400) pa.push_back({now, live});
    }
    double t = now - n.pathDelay;
    if (t >= n.pathMoved) {  // caught up with where it came to rest
        pa.clear();
        return false;
    }
    size_t i = 0;
    while (i + 2 < pa.size() && pa[i + 1].first <= t) i++;
    double a = pa[i].first, b = pa[i + 1].first;
    float f = b > a ? (float)((t - a) / (b - a)) : 1.f;
    *out = Lerp(pa[i].second, pa[i + 1].second, f < 0 ? 0 : f > 1 ? 1 : f);
    return true;
}

static bool BeingUsedUp(Il2CppObject* v);
static bool IsSpentRound(Il2CppObject* storable);
static uint16_t CasingNoOf(Il2CppObject* storable, int* thrower);  // fx.inc
// 99: does an item's snapshot hold just itself?
static bool BunchAlone() {
    static const bool on = !TEST_SWITCH("BUNCHALONE_OFF");
    return on;
}
static bool SavedAlone(NetItem& n, std::vector<std::pair<uint32_t, uint32_t>>* kids) {
    if (BunchAlone() && InBundle(n.key)) return true;
    Il2CppObject* stuck[16];
    int ns = KeyVrb(n.key) == n.key ? StuckBodies(n.key, stuck, 16) : 0, other = 0;
    for (int k = 0; k < ns; k++) {
        NetItem* c = NetByKey(stuck[k]);
        if (c) kids->push_back({c->id, ObjNameHash(KeyGo(stuck[k]))});
        if (!c || !ComesAndGoes(stuck[k])) other++;
    }
    if (!other) kids->clear();
    return other == 0;
}
static void SendSpawnOrState(NetItem& n, uint8_t type, const Pose* origin) {
    // 104: a coin the ATM is swallowing, a round going into a gun: the game won't save it any more and destroys it in a moment
    static const bool guard = !TEST_SWITCH("COINGUARD_OFF");
    if (guard && type != NM_SPAWN && !n.lookalike && BeingUsedUp(n.key) && !IsSpentRound(KeyStorable(n.key))) {
        n.dirty = true;
        n.lastSnapshot = NowSec();
        return;
    }
    // what's stuck to it: magazines that are items of their own aren't part of its snapshot, unless something else is stuck to it too
    std::vector<std::pair<uint32_t, uint32_t>> kids;
    bool alone = SavedAlone(n, &kids);
    std::string json;
    Pose root = {};
    bool ok = SaveShared(n, &json, &root, alone);
    // nothing changed since the last snapshot: don't make the friend rebuild their copy
    uint32_t jh = ok ? SnapshotHash(json, kids) : 0;
    n.lastSnapshot = NowSec();
    n.dirty = false;
    if (type != NM_SPAWN && ok && jh == n.lastJsonHash) return;
    if (type == NM_SPAWN) n.fuzeSent = 0xFFFF, n.bagTold = -1;  // new to them: what was done to it as well
    n.lastJsonHash = jh;
    if (!ok) {
        // 66: a round right off a bundle or out of a box can't be saved for a moment; its look-alike couldn't be loaded into a gun
        bool told = n.saveTries > 0;
        if (n.saveTries < 20) n.saveTries++, n.dirty = true;
        if (told && type != NM_SPAWN) return;  // they have the look-alike already
        json.clear();
        root = GoPose(KeyGo(n.key));
        NLOG("couldn't save %s; your friend sees a look-alike of it for now", NN(n));
    } else if (n.saveTries) {
        n.saveTries = 0;
        NLOG("%s can be saved now: your friend gets a real copy instead of the look-alike", NN(n));
    }
    ItemPlace at = PlaceOf(n);
    Pose shown;
    if (ReplayPose(n, at.kind, at.rel, NowSec(), &shown)) {  // 79: still being replayed: shown where the friend sees it now
        root = PoseMul(shown, PoseRel(at.rel, root));
        at.rel = shown;
    }
    Wr w;
    w.u8(type);
    w.u32(n.id);
    w.u32(n.epoch);
    w.u32(g_netLevel);
    w.u32(n.defHash);
    w.pose(origin ? *origin : n.origin);  // where it was before it was picked up (to find the friend's twin)
    w.pose(root);                         // where the saved object is
    w.u8(at.kind);                        // where it is now
    w.u8(at.flags);
    w.u32(at.parent);
    w.pose(at.rel);
    w.u8((n.loot ? 1 : 0) | (IsSpentRound(KeyStorable(n.key)) ? 2 : 0) | (n.was.homed ? 4 : 0));
    if (n.was.homed) w.f(n.was.home.x), w.f(n.was.home.y), w.f(n.was.home.z);
    w.u32(n.fromEnemy);
    w.u8(n.enemySlot);
    w.u8((uint8_t)kids.size());
    for (auto& k : kids) w.u32(k.first), w.u32(k.second);
    w.str(json);
    if (IsSpentRound(KeyStorable(n.key))) {  // 0.65: which one of the casings lying about it is
        int thrower = 0;
        const uint16_t no = CasingNoOf(KeyStorable(n.key), &thrower);
        w.u8((uint8_t)thrower), w.u16(no);
    }
    MsgSend(w.s);
}

// Yours, and in your hand or on your body (or in something that is)
static bool KeptHere(const NetItem& n);
static bool VendoKeeps(const NetItem& n);      // vendo.inc
static bool VendoKeepsMine(const NetItem& n);

static void WatchNade(NetItem& n, double now);  // grenades.inc
static void FollowNade(NetItem& n);
static void TakeNade(NetItem& n);
static void LoseNade(NetItem& n);
static bool NadeGoingOff(NetItem& n);
static void TellBoom(NetItem& n);
static void TellBurst(NetItem& n);  // boxes.inc
static void OnSetOff(NetItem& n);  // grenades.inc
static void OnFuze(Rd& r, NetItem& n);
static void OnBoom(Rd& r, NetItem& n);

// An item its owner has put away or used up, while a claim on it may still be on its way
static const uint32_t kGoneForGood = 0x7fffffff;
static std::unordered_set<uint32_t> g_goneIds;
static void SendSmall(uint8_t type, uint32_t id, uint32_t epoch, uint8_t how = 0) {
    if (type == NM_GONE) {
        if (g_goneIds.size() > 20000) g_goneIds.clear();
        g_goneIds.insert(id);
    }
    Wr w;
    w.u8(type);
    w.u32(id);
    w.u32(epoch);
    w.u32(g_netLevel);
    if (how) w.u8(how);
    MsgSend(w.s);
}
static void CapsuleGone(const NetItem& n, int hand);  // capsules.inc

static uint32_t DefHashOfKey(Il2CppObject* key, char* name, size_t cap) {
    Il2CppObject* st = KeyStorable(key);
    uint32_t d = 0, o = 0;
    if (Alive(st)) ItemIdentity(st, &d, &o, name, cap);
    return d;
}

// Storables that appeared after the level was loaded: never anyone's "same loot"
static std::vector<GcHandle> g_dynamic;
static double g_levelSince = 0;
static bool NetIsDynamic(Il2CppObject* st) {
    if (!st) return false;
    if (g_many) return g_many->dynamic.count(st) != 0;
    for (GcHandle h : g_dynamic)
        if (il2cpp_gchandle_get_target(h) == st) return true;
    return false;
}
// Every Storable there is, as it starts, with its type looked up bit by bit
struct StorableRef { GcHandle h; uint32_t def; bool known; Vec3 home; double since; };  // home: where it was as it started
static std::vector<StorableRef> g_storables;
static uint32_t g_storablesStarted = 0;  // counts up: the sandbox compares again only when something new turned up
static size_t g_storablesNext = 0;
static void LookUpStorable(StorableRef& r) {
    Il2CppObject* st = il2cpp_gchandle_get_target(r.h);
    uint32_t o = 0;
    if (UAlive(st)) ItemIdentity(st, &r.def, &o, nullptr, 0);
    r.known = true;
}
static void NoteStorable(Il2CppObject* st) {
    if (g_storables.size() < 20000) g_storables.push_back({il2cpp_gchandle_new(st, false), 0, false, GetPos(CallObj0(H.mCompTransform, st)), NowSec()});
    g_storablesStarted++;
}
static void StorablesFrame() {
    for (int i = 0; i < 20 && !g_storables.empty(); i++) {
        if (g_storablesNext >= g_storables.size()) g_storablesNext = 0;
        StorableRef& r = g_storables[g_storablesNext];
        if (!UAlive(il2cpp_gchandle_get_target(r.h))) {
            il2cpp_gchandle_free(r.h);
            r = g_storables.back();
            g_storables.pop_back();
            continue;
        }
        if (!r.known) LookUpStorable(r);
        g_storablesNext++;
    }
}
// Where a thing of the level appeared
static bool HomeOf(Il2CppObject* st, Vec3* home) {
    static const bool off = TEST_SWITCH("LOOTHOME_OFF");
    if (off || !st) return false;
    for (auto& r : g_storables)
        if (il2cpp_gchandle_get_target(r.h) == st) { *home = r.home; return true; }
    return false;
}
// What starts in a hand came out of a pocket
static bool GrabbedNow(Il2CppObject* st);  // looseloot.inc
static bool OwnGear(Il2CppObject* st) {
    static const bool off = TEST_SWITCH("OWNGEAR_OFF");
    return !off && GrabbedNow(st);
}
// So they counted as made during play, whoever took one didn't call it loot
struct BoxedLoot { GcHandle h; uint32_t def; Vec3 home; };
static std::vector<BoxedLoot> g_boxed;
static void ForgetBoxed() {
    for (auto& b : g_boxed) il2cpp_gchandle_free(b.h);
    g_boxed.clear();
}
static void LooseAdd(Il2CppObject* st, uint32_t def, const Vec3& home);  // looseloot.inc
static bool BoxedStarts(Il2CppObject* st) {
    for (size_t i = 0; i < g_boxed.size(); i++) {
        if (il2cpp_gchandle_get_target(g_boxed[i].h) != st) continue;
        if (!g_storables.empty() && il2cpp_gchandle_get_target(g_storables.back().h) == st) g_storables.back().home = g_boxed[i].home;
        LooseAdd(st, g_boxed[i].def, g_boxed[i].home);  // W1: from now on it's told where it lies, too
        il2cpp_gchandle_free(g_boxed[i].h);
        g_boxed.erase(g_boxed.begin() + i);
        return true;
    }
    return false;
}
static bool BoxSpawned(Il2CppObject* st);  // lids.inc: a container just opened made it
static bool KitThing(Il2CppObject* st);    // tubes.inc: a player's own starting kit
static void NoteDynamic(Il2CppObject* st) {
    if (NetIsDynamic(st)) return;
    for (size_t i = 0; i < g_dynamic.size();) {  // forget the ones that are gone
        Il2CppObject* o = il2cpp_gchandle_get_target(g_dynamic[i]);
        if (!UAlive(o)) {
            il2cpp_gchandle_free(g_dynamic[i]);
            g_dynamic.erase(g_dynamic.begin() + i);
        } else {
            i++;
        }
    }
    if (g_dynamic.size() < 2000) g_dynamic.push_back(il2cpp_gchandle_new(st, false));
}
static void NetNoteStorableStart(Il2CppObject* st) {
    if (UAlive(st)) NoteStorable(st);
    if (UAlive(st) && (BoxedStarts(st) || BoxSpawned(st))) return;
    if (!NA.ok || !UAlive(st) || g_levelSince <= 0 || (NowSec() - g_levelSince < 15.0 && !OwnGear(st) && !KitThing(st))) return;
    NoteDynamic(st);
}

// ==== what enemies carry ====
static float Dist2(const Vec3& a, const Vec3& b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}
static Il2CppObject* ListAt(Il2CppObject* list, int i, int* size);
enum { BL_HAND_L = 0, BL_HAND_R = 1, BL_STORED = 2, BL_WORN = 3 };
struct Belonging {
    GcHandle item;   // its Storable
    GcHandle enemy;  // EnemyInfo::handle (the number is the identity)
    uint8_t slot;
};
static std::vector<Belonging> g_belongings;
static std::vector<GcHandle> g_searched;  // enemies whose pockets were gone through (when they died)
static uint32_t g_belongLevel = 0;

static void NoteBelonging(const EnemyInfo& e, Il2CppObject* st, uint8_t slot) {
    if (!UAlive(st)) return;
    for (auto& b : g_belongings)
        if (il2cpp_gchandle_get_target(b.item) == st) return;
    if (g_belongings.size() < 2000) g_belongings.push_back({il2cpp_gchandle_new(st, false), e.handle, slot});
}
static void WatchBelongings() {
    if (!S.lootOk || !g_cfg.syncEnemies) return;
    if (g_belongLevel != g_enemyLevelKey) {
        g_belongLevel = g_enemyLevelKey;
        for (auto& b : g_belongings) il2cpp_gchandle_free(b.item);
        g_belongings.clear();
        g_searched.clear();
    }
    static double last = 0;
    double now = NowSec();
    if (now - last < 0.25) return;
    last = now;
    std::vector<std::pair<void*, const EnemyInfo*>> pockets;
    for (auto& e : g_enemies) {
        if (!e.handle || !Alive(e.sosig)) continue;
        bool dead = EnemyIsDead(e), searched = false;
        for (GcHandle h : g_searched) searched |= h == e.handle;
        if (searched) continue;
        Il2CppObject* hands = RefAt(e.sosig, S.offHands);
        if (Alive(hands))
            for (int h = 0; h < 2; h++) {
                Il2CppObject* hold = RefAt(RefAt(hands, h ? S.offHandR : S.offHandL), S.offHolding);
                if (Alive(hold)) NoteBelonging(e, RefAt(hold, S.offHoldableStorable), h ? BL_HAND_R : BL_HAND_L);
            }
        Il2CppObject* body = SosigBodyOf(e.sosig);
        Il2CppObject* list = Alive(body) ? RefAt(body, S.offWearing) : nullptr;
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n && i < 16; i++) {
            Il2CppObject* w = ListAt(list, i, &n);
            if (!Alive(w)) continue;
            if (Il2CppObject* go = CallObj0(H.mCompGameObject, w)) NoteBelonging(e, GetComponent(go, IT.storableType), BL_WORN);
            void* st = dead && S.offWearStorages ? RefAt(w, S.offWearStorages) : nullptr;
            for (uint32_t k = 0; st && k < il2cpp_array_length(st) && k < 64; k++)
                if (void* p = ArrayAt(st, k)) pockets.push_back({p, &e});
        }
        if (dead) g_searched.push_back(e.handle);
    }
    // a pocket knows what's in it; only for other kinds of storage the whole scene is searched
    for (size_t i = 0; i < pockets.size();) {
        Il2CppObject* p = (Il2CppObject*)pockets[i].first;
        Il2CppClass* k = il2cpp_object_get_class(p);
        const char* cn = il2cpp_class_get_name(k);
        bool known = false;
        if (cn && !strcmp(cn, "Pocket")) {
            static const MethodInfo* main = FindMethod(k, "GetMainStored", 0);
            if ((known = main != nullptr)) NoteBelonging(*pockets[i].second, SafeInvoke(main, p, nullptr, "looking into a pocket"), BL_STORED);
        } else if (cn && !strcmp(cn, "GridStorage")) {
            static size_t offAll = FieldOff(k, "allStored"), offSt = 0;
            Il2CppObject* list = RefAt(p, offAll);
            int n = 0;
            ListAt(list, 0, &n);
            known = offAll != 0;
            for (int q = 0; q < n && known; q++) {
                Il2CppObject* gs = ListAt(list, q, &n);
                if (gs && !offSt) offSt = FieldOff(il2cpp_object_get_class(gs), "storage");
                if (!offSt) known = !gs;
                else if (gs) NoteBelonging(*pockets[i].second, *(Il2CppObject**)((char*)gs + offSt + 8), BL_STORED);  // ObjectStorage.storable
            }
        }
        if (known) pockets.erase(pockets.begin() + i);
        else i++;
    }
    if (pockets.empty() || !NA.offInStorage) return;
    // what's in a pocket is switched off, so ask for those too
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(IT.storableType, 1, 0, H.mFindByType);
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* st = (Il2CppObject*)ArrayAt(arr, i);
        void* in = st ? RefAt(st, NA.offInStorage) : nullptr;
        if (!in) continue;
        for (auto& p : pockets)
            if (p.first == in) NoteBelonging(*p.second, st, BL_STORED);
    }
}

// Whose it was, for the friend's game
static void TagBelonging(NetItem& n, Il2CppObject* st) {
    for (auto& b : g_belongings) {
        if (!st || il2cpp_gchandle_get_target(b.item) != st) continue;
        for (auto& e : g_enemies)
            if (e.handle == b.enemy && e.netId) n.fromEnemy = e.netId, n.enemySlot = b.slot;
        return;
    }
}

struct LateTwin { uint32_t enemy, def; Vec3 at; double since; };
static std::vector<LateTwin> g_lateTwins;     // 110, sosigguns.inc
static bool SosigLetsGo(Il2CppObject* hold);  // sosigguns.inc
static Il2CppObject* HoldOf(Il2CppObject* st);
static Il2CppObject* EnemysTwin(uint32_t enemy, uint8_t slot, uint32_t defHash, const Vec3* at = nullptr) {
    EnemyInfo* e = nullptr;  // its body may be gone by now
    for (auto& x : g_enemies)
        if (x.netId == enemy) e = &x;
    Il2CppObject* best = nullptr;
    int bestScore = 0;
    float bestD = 0;
    for (auto& b : g_belongings) {
        if (!e || b.enemy != e->handle) continue;
        Il2CppObject* st = il2cpp_gchandle_get_target(b.item);
        Il2CppObject* vrb = UAlive(st) ? StorableVrb(st) : nullptr;
        if (!Alive(vrb) || NetByKey(vrb) || NetByKey(KeyVrb(vrb))) continue;
        uint32_t d = 0, o = 0;
        ItemIdentity(st, &d, &o, nullptr, 0);
        int score = (d == defHash ? 2 : 0) + (b.slot == slot && (d == defHash || slot <= BL_HAND_R) ? 1 : 0);
        float far = at ? Dist2(GetPos(KeyTransform(vrb)), *at) : 0;  // two alike: the one nearer to where theirs was, S1
        if (score > bestScore || (score && score == bestScore && far < bestD)) bestScore = score, best = st, bestD = far;
    }
    if (!best) return nullptr;
    // out of its hands, off its body
    Il2CppObject* go = CallObj0(H.mCompGameObject, best);
    Il2CppObject *holdT = S.holdType, *wearT = S.wearType;
    Il2CppObject* hold = HoldOf(best);
    if (!hold) hold = holdT ? GetComponent(go, holdT) : nullptr;
    Il2CppObject* hands = e && Alive(e->sosig) ? RefAt(e->sosig, S.offHands) : nullptr;
    if (!SosigLetsGo(hold))  // whoever has it by now: another one may have picked it up, S1
    for (int h = 0; Alive(hands) && UAlive(hold) && h < 2; h++)
        if (RefAt(RefAt(hands, h ? S.offHandR : S.offHandL), S.offHolding) == hold) {
            SafeInvoke(S.mSosigDrop, hold, nullptr, "disarming an enemy");
            break;
        }
    Il2CppObject* wear = wearT ? GetComponent(go, wearT) : nullptr;
    Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
    Il2CppObject* list = Alive(body) ? RefAt(body, S.offWearing) : nullptr;
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; UAlive(wear) && i < n && i < 16; i++)
        if (ListAt(list, i, &n) == wear) {
            SafeInvoke(S.mStopWearing, wear, nullptr, "undressing an enemy");
            break;
        }
    return StorableVrb(best);
}

// ==== both of you took the same thing ====
struct LootHeard { uint32_t session, id; Taken was; double alone; };  // alone: we had nothing for it then, at that time
static std::vector<LootHeard> g_lootHeard;                   // the friend's loot we know of, here
struct SamePair { uint32_t theirs, ours, session; };
static std::vector<SamePair> g_sameSaid, g_sameDone;         // host: what the joiner said; what was settled
static bool g_sameLoot = true;                               // off: only in the test, to see it fail
// A number says who shared the thing first: the host's have the top bit clear, a joiner's set and their number after it
static uint32_t IdBase(int player) { return player ? 0x80000000u | (uint32_t)(player - 1) << 29 : 0u; }
static int MakerOf(uint32_t id) { return id >> 31 ? 1 + (int)(id >> 29 & 3) : 0; }
static bool MadeHere(uint32_t id) { return MakerOf(id) == MyNumber(); }
static const float kSameHome = 0.4f;  // the two games put a thing down within a few centimetres
// Whether two could be the same thing, and how far apart the two games had it
static bool CouldBeSame(const Taken& a, const Taken& b, float* d2) {
    *d2 = 0;
    if (a.enemy || b.enemy)  // a hand holds one thing, even if the games gave it different ones
        return a.enemy == b.enemy && a.slot == b.slot && (a.def == b.def || a.slot <= BL_HAND_R);
    if (!a.loot || !b.loot || !a.def || a.def != b.def) return false;
    if (a.homed && b.homed) {  // 106: made in the same spot: the same one, wherever each game has it now
        *d2 = Dist2(a.home, b.home);
        if (*d2 < kSameHome * kSameHome) return true;
    }
    *d2 = Dist2(a.at, b.at);
    return *d2 < 0.75f * 0.75f;
}
// whoever tells of a thing need not be who made its number, 22: it may have been taken on already
static uint32_t MakerSession(uint32_t id) {
    const int slot = MadeHere(id) ? 0 : SlotOf(MakerOf(id));
    return slot > 0 && slot < kMaxPlayers ? g_msgChanOf[slot].inSession : 0;
}
// The one of ours, taken before we heard of theirs, that the friend's new item could be
static NetItem* SameTaken(uint32_t session, uint32_t id, const Taken& was, float* d2) {
    NetItem* best = nullptr;
    if (!g_sameLoot || !session) return nullptr;
    for (auto& o : g_net) {
        float d;
        if (!MadeHere(o.id) || !UAlive(o.key) || !CouldBeSame(o.was, was, &d) || (best && d >= *d2)) continue;
        bool knew = false;
        for (auto& k : o.knew) knew |= k.first == session && k.second == id;
        if (!knew) best = &o, *d2 = d;
    }
    return best;
}

// Out of a shared storage, tube or bag a moment ago: not the level's loot, whatever lies where it was
static std::unordered_map<void*, double> g_inGrids;  // only compared, never used; when last seen there
static void NoteInGrid(void* storable) {
    if (g_inGrids.size() > 4000) g_inGrids.clear();
    if (storable) g_inGrids[storable] = NowSec();
}
static bool CameOutOfGrid(void* storable) {
    auto it = g_inGrids.find(storable);
    return it != g_inGrids.end() && NowSec() - it->second < 1.0;
}

static bool SessionIn(uint32_t session) {  // is it one of the games we hear from?
    for (int s = 0; s < kMaxPlayers; s++) if (session && g_msgChanOf[s].inSession == session) return true;
    return false;
}
// Start sharing an item you have (picked up, spawned, or brought along), and the magazines in it, each as an item of its own
static uint32_t AddNet(Il2CppObject* key, const Pose* origin, const char* why) {
    NetItem n;
    n.loot = origin != nullptr && !NetIsDynamic(KeyStorable(key)) && !CameOutOfGrid(KeyStorable(key));
    n.id = IdBase(MyNumber()) | (g_netNextId++ & 0x1fffffff);
    n.mine = true;
    n.key = key;
    n.handle = il2cpp_gchandle_new(key, false);
    n.defHash = DefHashOfKey(key, n.name, sizeof(n.name));
    if (!n.name[0]) ObjName(KeyGo(key), n.name, sizeof(n.name));
    n.origin = origin ? *origin : GoPose(KeyGo(key));
    TagBelonging(n, KeyStorable(key));
    n.was.loot = n.loot, n.was.def = n.defHash, n.was.enemy = n.fromEnemy, n.was.slot = n.enemySlot;
    n.was.at = {n.origin.px, n.origin.py, n.origin.pz};
    n.was.homed = n.loot && HomeOf(KeyStorable(key), &n.was.home);
    for (auto& h : g_lootHeard) {  // heard of before we took this: it's another one
        float d;
        if (!CouldBeSame(n.was, h.was, &d)) continue;
        // unless your hand had closed on it already
        NetItem* t = g_sameLoot && NowSec() - h.alone < 0.5 && SessionIn(h.session) ? NetById(h.id) : nullptr;
        if (t && !t->sameAs) t->sameAs = n.id, h.alone = -1e9;
        else n.knew.push_back({h.session, h.id});
    }
    if (g_sharePath && g_sharePath->size() >= 2) {  // 79: a new one that moved: the friend sees it go the same way
        auto& pa = *g_sharePath;
        float far = 0;
        double moved = pa[0].first;
        for (size_t i = 1; i < pa.size(); i++) {
            float dx = pa[i].second.px - pa[i - 1].second.px, dy = pa[i].second.py - pa[i - 1].second.py, dz = pa[i].second.pz - pa[i - 1].second.pz;
            float d = dx * dx + dy * dy + dz * dz;
            if (d > 1e-6f) moved = pa[i].first;
            far += sqrtf(d);
        }
        if (far > 0.03f) {
            n.path = pa;
            n.pathAt = NowSec();
            n.pathDelay = n.pathAt - pa[0].first;
            n.pathMoved = moved;
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("%s moved %.2f m since it appeared: your friend sees it go the same way, %.1f s later", n.name, far, n.pathDelay);
        }
    }
    g_sharePath = nullptr;
    g_net.push_back(n);
    NLOG("sharing %s (%s)", NN(n), why);
    return n.id;
}
// The magazines joined to your item that aren't shared yet
static void AddMagazines(Il2CppObject* key, std::vector<uint32_t>* ids) {
    Il2CppObject* stuck[16];
    int ns = StuckBodies(key, stuck, 16);
    for (int k = 0; k < ns; k++)
        if (!NetByKey(stuck[k]) && ComesAndGoes(stuck[k]) && UAlive(KeyStorable(stuck[k]))) ids->push_back(AddNet(stuck[k], nullptr, "in an item of yours"));
}
static void AnnounceNew(const std::vector<uint32_t>& ids) {
    if (!GroupSession()) return;
    for (uint32_t id : ids)
        if (NetItem* n = NetById(id)) SendSpawnOrState(*n, NM_SPAWN, nullptr);
}
// Which of their things look like one of ours (`ours`: only that one; 0: all)
static void SaySame(uint32_t ours) {
    EachFriend([&] {
        if (MineCounts() || !E.peerSession) return;
        To to(g_who);
        for (auto& t : g_net)
            if (MakerOf(t.id) == TheirNumber() && t.sameAs && (!ours || t.sameAs == ours) && NetById(t.sameAs)) SendSmall(NM_SAME, t.sameAs, t.id);
    });
}
static NetItem* NetRegister(Il2CppObject* vrb, const Pose* origin, const char* why) {
    if (IsShopBox(KeyStorable(vrb))) return nullptr;  // both games have it: stores.inc
    if (!NetOn() || !UAlive(vrb)) return nullptr;
    if (NetItem* n = NetByKey(vrb)) return n;
    Il2CppObject* root = KeyVrb(vrb);
    uint32_t id;
    NetItem* have = NetByKey(root);
    std::vector<uint32_t> ids;
    if (have) {
        id = have->id;
        if (have->mine) AddMagazines(root, &ids);
    } else {
        ids.push_back(id = AddNet(root, origin, why));
        AddMagazines(root, &ids);
        for (size_t i = 1; i < ids.size(); i++)
            if (NetItem* m = NetById(ids[i])) m->cameIn = id;
    }
    AnnounceNew(ids);
    if (!have) SaySame(id);
    NetItem* n = NetByKey(vrb);
    return n ? n : NetById(id);
}

// ==== switches (a laser on or off, a light, a gas setting, a flag) ====

static std::vector<NetItem::SwitchRef>& SwitchesOf(NetItem& n) {
    Il2CppObject* stuck[16];
    int ns = KeyVrb(n.key) == n.key ? StuckBodies(n.key, stuck, 16) : 0;
    int bodies = ns + 100 * (int)n.companions.size();
    bool ok = n.switchBodies == bodies;
    for (auto& s : n.switches) ok = ok && UAlive(il2cpp_gchandle_get_target(s.h));
    if (ok) return n.switches;
    FreeSwitches(n);
    n.switchBodies = bodies;
    // the item, then what's attached (or about to be), by name: the two games may list them in another order
    std::vector<std::pair<uint32_t, Il2CppObject*>> gos;
    auto add = [&](Il2CppObject* v) {
        if (!UAlive(v) || v == n.key || NetByKey(v)) return;
        Il2CppObject* go = KeyGo(v);
        for (auto& h : n.hidden)
            if (il2cpp_gchandle_get_target(h.go) == go) return;
        for (auto& g : gos)
            if (g.second == go) return;
        gos.push_back({ObjNameHash(go), go});
    };
    for (int k = 0; k < ns; k++) add(stuck[k]);
    for (auto& c : n.companions) add(il2cpp_gchandle_get_target(c.h));
    std::stable_sort(gos.begin(), gos.end(), [](const std::pair<uint32_t, Il2CppObject*>& a, const std::pair<uint32_t, Il2CppObject*>& b) { return a.first < b.first; });
    gos.insert(gos.begin(), {0, KeyGo(n.key)});
    for (auto& g : gos) {
        void* arr = nullptr;
        for (int k = 0; k < NA.swCount; k++) {
            if (!k || NA.sw[k].type != NA.sw[k - 1].type) arr = UAlive(g.second) ? GetComponentsDeep(g.second, NA.sw[k].type) : nullptr;
            for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && n.switches.size() < 64; i++) {
                Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
                if (UAlive(o)) n.switches.push_back({(uint8_t)k, il2cpp_gchandle_new(o, false)});
            }
        }
    }
    return n.switches;
}
static uint16_t ReadSwitch(const NetItem::SwitchRef& s) {  // kNoSwitch: nothing that could be sent
    Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
    if (!UAlive(o)) return kNoSwitch;
    const auto& k = NA.sw[s.kind];
    const char* at = (const char*)o + k.off;
    if (k.what == SW_BOOL) return *(const bool*)at ? 1 : 0;
    if (k.what == SW_TOGGLE) {
        Il2CppObject* t = *(Il2CppObject* const*)at;
        return !UAlive(t) ? kNoSwitch : *(const bool*)((const char*)t + NA.offIsOn) ? 1 : 0;
    }
    if (k.what == SW_ANGLE) {  // degrees, in steps of 1/2000
        const float a = *(const float*)at;
        return a > -15 && a < 15 ? (uint16_t)((a + 15) * 2000 + 0.5f) : kNoSwitch;
    }
    float f = k.what == SW_INT ? (float)*(const int*)at : *(const float*)at;
    return f >= 0 && f < 255 ? (uint16_t)(f + 0.5f) : kNoSwitch;
}

static void TellSwitches(NetItem& n, const std::vector<uint16_t>& v) {
    Wr w;
    w.u8(NM_SWITCH);
    w.u32(n.id);
    w.u32(n.epoch);
    w.u32(g_netLevel);
    w.u8((uint8_t)v.size());
    for (uint16_t b : v) w.u16(b);
    MsgSend(w.s);
}
// Owner: send them when one changed
static void SendSwitches(NetItem& n) {
    if (!NA.swCount || !UAlive(n.key)) return;
    auto& sw = SwitchesOf(n);
    std::vector<uint16_t> v;
    for (auto& s : sw) v.push_back(ReadSwitch(s)), s.was = kNoSwitch;
    if (v == n.switchVals) return;
    bool first = v.size() != n.switchVals.size();  // shared, taken or taken apart just now: the snapshot has them
    n.switchVals = v;
    if (first || !GroupSession()) return;
    TellSwitches(n, v);
    NLOG("you switched something on %s", NN(n));
}

static bool ReadSwitches(Rd& r, std::vector<uint16_t>& v) {
    v.resize(r.u8());
    for (auto& b : v) b = r.u16();
    return !r.bad;
}
static void OnSwitches(Rd& r, NetItem& n) {
    std::vector<uint16_t> v;
    if (ReadSwitches(r, v)) n.switchVals = v;
}
static void SetSwitch(NetItem& n, const NetItem::SwitchRef& s, uint16_t want) {
    const auto& k = NA.sw[s.kind];
    Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
    int arg = want;
    bool on = want != 0;
    void* a[1] = {k.what == SW_TOGGLE ? (void*)&on : &arg};
    if (k.what == SW_BOOL) *(bool*)((char*)o + k.off) = on;
    if (k.what == SW_ANGLE) *(float*)((char*)o + k.off) = want / 2000.f - 15;
    SafeInvoke(k.apply, k.what == SW_TOGGLE ? RefAt(o, k.off) : o, k.what == SW_BOOL || k.what == SW_ANGLE ? nullptr : a, "switching something on an item");
    if (k.what == SW_TOGGLE && !n.mine) SetVrbKinematic(n.key, true);  // its script lets the body go when it's unlocked: a copy stays held still
}

// ==== a lock on something that stands around: whoever presses it, its owner's game does it ====

// Friend: you pressed one on the copy?
static void LocksPressed(NetItem& n, std::vector<NetItem::SwitchRef>& sw) {
    for (size_t i = 0; i < sw.size(); i++) {
        if (NA.sw[sw[i].kind].what != SW_TOGGLE) continue;
        const uint16_t is = ReadSwitch(sw[i]), was = sw[i].was;
        sw[i].was = is;
        if (is == kNoSwitch || was == kNoSwitch || is == was) continue;
        SetVrbKinematic(n.key, true);
        std::vector<uint16_t> v(sw.size(), kNoSwitch);
        if (n.switchVals.size() != sw.size()) n.switchVals = v;
        v[i] = n.switchVals[i] = is;
        TellSwitches(n, v);
        NLOG("you %s your friend's %s: asked them (151)", is ? "locked" : "unlocked", NN(n));
    }
}
// Owner: the friend pressed it
static void OnLockAsked(Rd& r, NetItem& n) {
    std::vector<uint16_t> v;
    if (!ReadSwitches(r, v) || !UAlive(n.key)) return;
    SendSwitches(n);  // what it was before counts as told
    auto& sw = SwitchesOf(n);
    if (sw.size() != v.size()) return;
    for (size_t i = 0; i < sw.size(); i++)
        if (NA.sw[sw[i].kind].what == SW_TOGGLE && v[i] <= 1 && ReadSwitch(sw[i]) != v[i]) {
            SetSwitch(n, sw[i], v[i]);
            NLOG("your friend %s your %s (151)", v[i] ? "locked" : "unlocked", NN(n));
        }
    SendSwitches(n);
}
// only things near you are looked at for a lock: you have to stand there to press it
static bool LockNear(NetItem& n) {
    if (!NA.swLocks || (g_netFrameNo + n.id) % 16 || !UAlive(n.key)) return false;
    const Vec3 d = VAdd(GetPos(CallObj0(H.mCompTransform, n.key)), g_myHeadPos, -1.f);
    return VDot(d, d) < 9;
}

// Follower: set ours like the friend's (also again after the copy was made anew)
static void ApplySwitches(NetItem& n) {
    if (n.switchVals.empty() && !LockNear(n)) return;
    auto& sw = SwitchesOf(n);
    LocksPressed(n, sw);
    if (sw.size() != n.switchVals.size()) return;  // something is being attached: the next snapshot has it
    for (size_t i = 0; i < sw.size(); i++) {
        uint16_t want = n.switchVals[i];
        if (want == kNoSwitch || ReadSwitch(sw[i]) == want) continue;
        const auto& k = NA.sw[sw[i].kind];
        SetSwitch(n, sw[i], want);
        if (k.what == SW_TOGGLE) sw[i].was = ReadSwitch(sw[i]);
        if (ReadSwitch(sw[i]) != want) n.switchVals[i] = kNoSwitch;  // it can't be here: don't try every frame
        else NLOG("your friend switched the %s on %s", k.name, NN(n));
    }
}

// ==== moving parts ====

// The item's own transforms, in hierarchy order
static void* PartsOf(NetItem& n) {
    if (n.partsArr) {
        void* arr = il2cpp_gchandle_get_target(n.partsArr);
        if (arr) return arr;
        FreeParts(n);
    }
    if (!H.transformType || !H.mGetLocalPos || !H.mGetLocalRot || !H.mSetLocalPos || !H.mSetLocalRot) return nullptr;
    Il2CppObject* go = KeyGo(n.key);
    void* arr = UAlive(go) ? GetComponentsDeep(go, H.transformType) : nullptr;
    if (!arr) return nullptr;
    n.partCount = il2cpp_array_length(arr);
    if (n.partCount > 512) n.partCount = 512;
    n.partsArr = il2cpp_gchandle_new((Il2CppObject*)arr, false);
    n.partHash.assign(n.partCount, 0);
    n.parts.assign(n.partCount, NetItem::PartState{{0, 0, 0}, {0, 0, 0, 1}, -1e9, false, true, {0, 0, 0}, {0, 0, 0, 1}, true,
                                                   {0, 0, 0}, {0, 0, 0, 1}, false, -1e9});
    std::unordered_map<Il2CppObject*, uint32_t> path;
    std::unordered_map<uint32_t, uint32_t> same;
    for (uint32_t i = 0; i < n.partCount; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        uint32_t h = i ? ObjNameHash(t) : 1;
        Il2CppObject* up = i && H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
        auto it = path.find(up);
        if (it != path.end()) h = h * 31u + it->second;
        uint32_t twin = same[h]++;  // siblings with the same name: by order
        n.partHash[i] = path[t] = h + twin * 0x9E3779B1u;
    }
    return arr;
}

#pragma pack(push, 1)
struct PartEntry {
    uint16_t idx;       // child transform index, or one of the PE_ ranges below + k
    uint8_t flags;      // PE_ON...
    uint32_t nameHash;  // a round: its type
    float lp[3];        // local pose (a round model: pose relative to the item)
    int16_t q[4];
};
struct PartsPacket {
    char magic[4];
    uint32_t session, level, seq, id, epoch;
    uint16_t partCount;
    uint8_t count;
    uint8_t magShift;  // how many rounds have left the top of its magazine so far (put on top: minus)
    PartEntry e[42];
};
#pragma pack(pop)
static const int kPartsMax = 42;
static_assert(sizeof(PartsPacket) <= kNetMaxPlain, "too big to send");
enum { PE_ON = 1, PE_HAS = 2, PE_FIRED = 4, PE_SLIDES = 8, PE_ONMAG = 16, PE_DISPLAY = 0xA000, PE_CHAMBER = 0xC000, PE_THREAD = 0xE000, PE_GRIP = 0xF000 };
static const int kMaxMirror = 128, kMaxChambers = 12;

// ==== chambers: whether each barrel's chamber holds a round (and which, spent or not) ====

// A method as the object's own class has it (an override), looked up quietly
static const MethodInfo* MethodOfObject(Il2CppObject* o, const char* name, int argc) {
    static Il2CppClass* ks[16];
    static const MethodInfo* ms[16];
    static int next = 0;
    Il2CppClass* k0 = il2cpp_object_get_class(o);
    for (int i = 0; i < 16; i++)
        if (ks[i] == k0) return ms[i];
    const MethodInfo* found = nullptr;
    for (Il2CppClass* k = k0; k && !found; k = il2cpp_class_get_parent(k)) {
        void* it = nullptr;
        while (const MethodInfo* m = il2cpp_class_get_methods(k, &it))
            if (!strcmp(il2cpp_method_get_name(m), name) && (int)il2cpp_method_get_param_count(m) == argc) {
                found = m;
                break;
            }
    }
    ks[next] = k0;
    ms[next] = found;
    next = (next + 1) & 15;
    return found;
}
static bool IsKind(Il2CppObject* o, Il2CppClass* k) {
    for (Il2CppClass* c = o && k ? il2cpp_object_get_class(o) : nullptr; c; c = il2cpp_class_get_parent(c))
        if (c == k) return true;
    return false;
}

// The gun's barrels (an array): its FirearmBase script lists them (GetBarrels, which each kind of gun overrides)
static void* BarrelsOf(NetItem& n) {
    if (n.barrelsArr) {
        void* a = il2cpp_gchandle_get_target(n.barrelsArr);
        if (a) return a;
        FreeHandle(n.barrelsArr);
    }
    double now = NowSec();
    if (now - n.barrelsTried < 3.0) return nullptr;
    n.barrelsTried = now;
    Il2CppObject* go = KeyGo(n.key);
    if (!UAlive(go) || !NA.firearmType) return nullptr;
    void* fas = GetComponentsDeep(go, NA.firearmType);
    Il2CppObject* fa = fas && il2cpp_array_length(fas) ? (Il2CppObject*)ArrayAt(fas, 0) : nullptr;
    if (!UAlive(fa)) return nullptr;
    FreeHandle(n.gun);
    n.gun = il2cpp_gchandle_new(fa, false);
    Il2CppObject* r = nullptr;
    if (NA.offRevCylinder && NA.offCylChambers && IsKind(fa, NA.RevolverK)) {
        Il2CppObject* cyl = *(Il2CppObject**)((char*)fa + NA.offRevCylinder);
        r = cyl ? *(Il2CppObject**)((char*)cyl + NA.offCylChambers) : nullptr;
    }
    if (!r) {
        const MethodInfo* m = MethodOfObject(fa, "GetBarrels", 0);
        r = m ? SafeInvoke(m, fa, nullptr, "listing a gun's barrels") : nullptr;
    }
    const char* rk = r ? il2cpp_class_get_name(il2cpp_object_get_class(r)) : nullptr;
    if (!rk || !strchr(rk, '[')) return nullptr;
    n.barrelsArr = il2cpp_gchandle_new(r, false);
    static int logs = 0;
    if (LogMore(logs, 12)) LOG("%s %s: %u %s", n.mine ? "your" : "copy of", NN(n), il2cpp_array_length(r), rk);
    return r;
}
static Il2CppObject* GunOf(NetItem& n) {
    BarrelsOf(n);
    Il2CppObject* g = n.gun ? il2cpp_gchandle_get_target(n.gun) : nullptr;
    return UAlive(g) ? g : nullptr;
}

static Il2CppObject* ChamberOf(void* barrels, uint32_t k) {
    if (!barrels || k >= il2cpp_array_length(barrels)) return nullptr;
    Il2CppObject* b = (Il2CppObject*)ArrayAt(barrels, k);  // plain objects, not Unity ones
    if (!b) return nullptr;
    const char* c = il2cpp_class_get_name(il2cpp_object_get_class(b));
    return c && !strcmp(c, "Chamber") ? b : *(Il2CppObject**)((char*)b + NA.offBarrelChamber);
}
static Il2CppObject* ChamberHolder(void* barrels, uint32_t k) {
    Il2CppObject* ch = ChamberOf(barrels, k);
    return ch ? *(Il2CppObject**)((char*)ch + NA.offChamberHolder) : nullptr;
}

static Il2CppObject* ListAt(Il2CppObject* list, int i, int* size) {  // a List<T>
    *size = 0;
    if (!list) return nullptr;
    void* arr = *(void**)((char*)list + 0x10);
    int n = *(int*)((char*)list + 0x18);
    if (!arr || n <= 0) return nullptr;
    uint32_t cap = il2cpp_array_length(arr);
    if ((uint32_t)n > cap) n = (int)cap;
    *size = n;
    return i < n ? (Il2CppObject*)ArrayAt(arr, (uint32_t)i) : nullptr;
}

static uint32_t DefHashCached(Il2CppObject* def) {
    static Il2CppObject* ks[32];
    static GcHandle pin[32];  // kept alive: a freed one's address could come back as another def
    static uint32_t vs[32];
    static int next = 0;
    if (!def) return 0;
    for (int i = 0; i < 32; i++)
        if (ks[i] == def) return vs[i];
    char nm[96] = "";
    ObjName(def, nm, sizeof(nm));
    uint32_t h = nm[0] ? Fnv(nm) : 0;
    if (pin[next]) il2cpp_gchandle_free(pin[next]);
    pin[next] = il2cpp_gchandle_new(def, false);
    ks[next] = def;
    vs[next] = h;
    next = (next + 1) & 31;
    return h;
}

// What a RoundHolder holds
static NetItem::RoundList ReadHolder(Il2CppObject* holder) {
    NetItem::RoundList out;
    Il2CppObject* list = holder ? *(Il2CppObject**)((char*)holder + NA.offHolderRounds) : nullptr;
    int size = 0;
    ListAt(list, 0, &size);
    for (int i = 0; i < size && i < 1000; i++) {
        Il2CppObject* r = ListAt(list, i, &size);
        if (!r) continue;
        out.push_back({DefHashCached(*(Il2CppObject**)((char*)r + NA.offRoundDef)), *(bool*)((char*)r + NA.offRoundFired)});
    }
    return out;
}
static Il2CppObject* MakeRound(uint32_t defHash, bool fired) {
    Il2CppObject* def = FindItemDefQuiet(defHash);
    if (!def) def = FindItemDef(defHash, 0);
    if (!def) return nullptr;
    Il2CppObject* rd = il2cpp_object_new(NA.RoundData);
    void* a[1] = {def};
    if (!rd || !SafeCall(NA.mRoundCtor, rd, a, "making a round")) return nullptr;
    *(bool*)((char*)rd + NA.offRoundFired) = fired;
    return rd;
}
static bool WriteHolder(Il2CppObject* holder, const NetItem::RoundList& want) {  // true: it was changed
    if (!holder || ReadHolder(holder) == want) return false;
    std::vector<Il2CppObject*> rds;
    for (auto& r : want) {
        Il2CppObject* rd = MakeRound(r.first, r.second);
        if (!rd) return false;  // a round type we don't have: leave it as it is
        rds.push_back(rd);
    }
    if (NA.mSetRounds && il2cpp_array_new) {
        void* arr = il2cpp_array_new(NA.RoundData, rds.size());
        for (size_t i = 0; arr && i < rds.size(); i++) StoreRef(arr, (char*)arr + 0x20 + i * 8, rds[i]);
        bool events = true;
        void* a[2] = {arr, &events};
        if (arr && SafeCall(NA.mSetRounds, holder, a, "setting a copy's rounds")) return true;
    }
    for (int i = 0; i < 1000 && !ReadHolder(holder).empty(); i++) {
        bool top = true;
        void* a[1] = {&top};
        if (!SafeInvoke(NA.mHolderRemove, holder, a, "emptying a copy's chamber")) break;
    }
    for (Il2CppObject* rd : rds) {
        void* a[1] = {rd};
        SafeCall(NA.mHolderLoad, holder, a, "loading a copy's chamber");
    }
    return true;
}

// 68: a round put in by hand counts as in the chamber at once, while the game still slides it there from the hand
static bool SlideInOn() {
    static const bool on = !TEST_SWITCH("SLIDEIN_OFF");
    return on;
}
enum { SLIDE_NO = 0, SLIDE_BEGINS, SLIDE_ON };
static int ChamberSlide(Il2CppObject* chamber) {
    if (!SlideInOn() || !chamber || !NA.offChamberSlide || !NA.offSlideOn || !NA.offSlideFrame) return SLIDE_NO;
    Il2CppObject* s = RefAt(chamber, NA.offChamberSlide);
    if (!s || !*(bool*)((char*)s + NA.offSlideOn)) return SLIDE_NO;
    return *(int*)((char*)s + NA.offSlideFrame) ? SLIDE_ON : SLIDE_BEGINS;
}
static NetItem::ChamberState ReadChamber(Il2CppObject* holder) {
    NetItem::RoundList l = ReadHolder(holder);
    return l.empty() ? NetItem::ChamberState{0, false, false, 0} : NetItem::ChamberState{l[0].first, true, l[0].second, 0};
}

// Follower: make the copy's chambers hold what the friend's do
static bool RoundTakenOut(NetItem& n, uint32_t k, double now, bool force);  // loading.inc (68/99)
static bool RoundComingToHand(Il2CppObject* vrb);                            // loading.inc
static bool RoundPutIn(NetItem& n, uint32_t k, Il2CppObject* holder, double now);  // speedload.inc
static void ApplyChambers(NetItem& n, double now, bool force = false) {
    if (!NA.chambersOk || n.chambers.empty() || (!force && now - n.lastChamberApply < 0.1)) return;
    n.lastChamberApply = now;
    void* barrels = BarrelsOf(n);
    if (n.takes.size() < n.chambers.size()) n.takes.resize(n.chambers.size());
    bool redraw = now - n.lastVisuals > 0.5;
    if (redraw) n.lastVisuals = now;
    for (uint32_t k = 0; k < n.chambers.size(); k++) {
        const NetItem::ChamberState& want = n.chambers[k];
        Il2CppObject* ch = want.at > 0 ? ChamberOf(barrels, k) : nullptr;
        Il2CppObject* holder = ch ? *(Il2CppObject**)((char*)ch + NA.offChamberHolder) : nullptr;
        if (!holder) continue;
        if (want.has && want.slides && !force && now - want.at < 1.5) continue;  // 68: still sliding in: filled when it's there
        if (n.takes[k].full && ReadHolder(holder).empty()) n.gaveAt = now;  // 66: the copy lost it by itself: ThrownOutByCopy
        if (want.has && n.takes[k].full && ReadHolder(holder).empty() && RoundTakenOut(n, k, now, force)) continue;
        if (!want.has && !n.takes[k].full && !ReadHolder(holder).empty() && RoundPutIn(n, k, holder, now)) continue;
        NetItem::RoundList l;
        if (want.has) l.push_back({want.defHash, want.fired});
        n.takes[k].full = want.has, n.takes[k].emptyAt = 0;
        bool changed = WriteHolder(holder, l);
        // a rebuilt copy may hold the round without showing it: redrawn now and then
        if ((changed || (redraw && want.has)) && NA.mChamberVisuals)
            SafeInvoke(NA.mChamberVisuals, ch, nullptr, "showing a copy's chamber");
    }
}

static Il2CppClass* NestedIn(const char* ns, const char* outer, const char* name);  // vendo.inc
#include "holders.inc"  // clips and speedloaders

// ==== what's in its magazines (itself one, or a gun's built-in ones) ====

static void* MagsOf(NetItem& n) {
    if (n.magsArr) {
        void* a = il2cpp_gchandle_get_target(n.magsArr);
        if (a) return a;
        FreeHandle(n.magsArr);
    }
    Il2CppObject* go = NA.magazineType ? KeyGo(n.key) : nullptr;
    void* a = UAlive(go) ? GetComponentsDeep(go, NA.magazineType) : nullptr;
    if (a) n.magsArr = il2cpp_gchandle_new((Il2CppObject*)a, false);
    return a;
}
static void WatchRounds(NetItem& n, double now) {  // owner
    if (!NA.offMagHolder || now - n.lastRoundsLook < 0.2) return;
    n.lastRoundsLook = n.lastRoundsLook < 0 ? now - (n.id % 16) * 0.0125 : now;  // things shared together aren't all looked at in one frame
    void* mags = MagsOf(n);
    uint32_t cnt = mags ? il2cpp_array_length(mags) : 0;
    std::vector<Il2CppObject*> carrier = CarrierHolders(n);
    if (!cnt && carrier.empty()) return;
    if (cnt > 16) cnt = 16;
    Wr w;
    w.u8(NM_ROUNDS);
    w.u32(n.id);
    w.u32(n.epoch);
    w.u32(g_netLevel);
    size_t head = w.s.size();
    w.u8((uint8_t)cnt);
    auto put = [&w](Il2CppObject* holder) {
        NetItem::RoundList l = ReadHolder(holder);
        std::vector<std::pair<std::pair<uint32_t, bool>, uint16_t>> runs;
        for (auto& r : l) {
            if (!runs.empty() && runs.back().first == r) runs.back().second++;
            else runs.push_back({r, 1});
        }
        w.u16((uint16_t)runs.size());
        for (auto& r : runs) w.u32(r.first.first), w.u8(r.first.second), w.u16(r.second);
    };
    for (uint32_t i = 0; i < cnt; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(mags, i);
        put(UAlive(m) ? *(Il2CppObject**)((char*)m + NA.offMagHolder) : nullptr);
    }
    w.u8((uint8_t)carrier.size());
    for (Il2CppObject* h : carrier) put(h);
    uint32_t h = 2166136261u;
    for (size_t i = head; i < w.s.size(); i++) h = (h ^ (uint8_t)w.s[i]) * 16777619u;
    if (h == n.roundsHash) return;
    n.roundsHash = h;
    MsgSend(w.s);
}
// 0.65: the last word on what's in it
static uint32_t RoundsPrint(NetItem& n) {
    uint32_t h = 2166136261u;
    void* mags = MagsOf(n);
    for (uint32_t i = 0, c = mags ? il2cpp_array_length(mags) : 0; i < c && i < 16; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(mags, i);
        h = (h ^ 0x51) * 16777619u;
        if (UAlive(m)) for (auto& r : ReadHolder(*(Il2CppObject**)((char*)m + NA.offMagHolder))) h = ((h ^ r.first) * 16777619u ^ (r.second ? 7 : 3)) * 16777619u;
    }
    return h;
}
static bool PieceOn(const char* off);
static bool LastRoundsOn() { return NA.offMagHolder && NA.chambersOk && PieceOn("LASTROUNDS_OFF"); }
static void LastRounds(NetItem& n, uint32_t epoch) {
    void* mags = LastRoundsOn() && UAlive(n.key) ? MagsOf(n) : nullptr;
    if (!mags || !il2cpp_array_length(mags)) return;
    const uint32_t was = n.epoch;
    n.epoch = epoch, n.lastRoundsLook = -1, n.roundsHash = 0;
    To to(g_who);
    WatchRounds(n, NowSec());
    n.epoch = was;
}
static void OnRounds(Rd& r, NetItem& n) {
    std::vector<NetItem::RoundList> lists[2];  // its magazines', then a clip's or speedloader's
    for (auto& all : lists) {
        all.resize(r.u8());
        for (auto& l : all) {
            uint16_t runs = r.u16();
            for (int i = 0; i < runs && !r.bad; i++) {
                uint32_t d = r.u32();
                bool fired = r.u8();
                int c = r.u16();
                if (l.size() + c > 1000) return;
                l.insert(l.end(), c, {d, fired});
            }
        }
    }
    if (r.bad) return;
    n.rounds.swap(lists[0]);
    n.carried.swap(lists[1]);
    n.roundsAt = NowSec();
    if (!n.roundsDirty) n.roundsFirst = n.roundsAt;
    n.roundsDirty = true;
}
static void ApplyRounds(NetItem& n) {
    n.roundsDirty = false;
    ApplyCarrier(n);
    void* mags = NA.offMagHolder && NA.chambersOk && !n.rounds.empty() ? MagsOf(n) : nullptr;
    uint32_t cnt = mags ? il2cpp_array_length(mags) : 0;
    for (uint32_t i = 0; i < cnt && i < n.rounds.size(); i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(mags, i);
        if (UAlive(m)) WriteHolder(*(Il2CppObject**)((char*)m + NA.offMagHolder), n.rounds[i]);
    }
}

static Il2CppObject* DisplayGo0(Il2CppObject* d) {
    int n;
    Il2CppObject* go = d ? ListAt(*(Il2CppObject**)((char*)d + NA.offDisplayGos), 0, &n) : nullptr;
    return UAlive(go) ? go : nullptr;
}

// An item's RoundDisplays, in a fixed order: its chambers', its action's, then its magazines'
static size_t g_magDisplaysFrom = 0;  // where the magazine's begin, as of the last call
static void RoundDisplaysOf(NetItem& n, std::vector<Il2CppObject*>& out) {
    g_magDisplaysFrom = 0;
    out.clear();
    if (!NA.mirrorOk || !UAlive(n.key)) return;
    auto ref = [](Il2CppObject* o, size_t off) { return o && off ? *(Il2CppObject**)((char*)o + off) : nullptr; };
    auto each = [&](Il2CppObject* arr, size_t off) {
        uint32_t c = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < c && i < 32; i++) out.push_back(ref((Il2CppObject*)ArrayAt(arr, i), off));
    };
    void* barrels = BarrelsOf(n);
    uint32_t nb = barrels ? il2cpp_array_length(barrels) : 0;
    for (uint32_t k = 0; k < nb && k < (uint32_t)kMaxChambers; k++) out.push_back(ref(ChamberOf(barrels, k), NA.offChamberDisplay));
    if (Il2CppObject* gun = nb ? GunOf(n) : nullptr) {
        if (NA.offBreechDisplay && IsKind(gun, NA.SelfLoading)) {
            Il2CppObject* coll = ref(gun, NA.offSlfBolts);
            auto bolt = [&](Il2CppObject* b) {
                Il2CppObject* bc = ref(b, NA.offCbBreeches);
                out.push_back(ref(ref(bc, NA.offSingleBreech), NA.offBreechDisplay));
                each(ref(bc, NA.offMultiBreech), NA.offBreechDisplay);
            };
            bolt(ref(coll, NA.offSingleBolt));
            Il2CppObject* multi = ref(coll, NA.offMultiBolts);
            uint32_t c = multi ? il2cpp_array_length(multi) : 0;
            for (uint32_t i = 0; i < c && i < 8; i++) bolt((Il2CppObject*)ArrayAt(multi, i));
        } else if (NA.offBaDisplay && IsKind(gun, NA.BoltGun)) {
            each(ref(ref(gun, NA.offBafAction), NA.offBaBreeches), NA.offBaDisplay);
        }
    }
    g_magDisplaysFrom = out.size();
    void* mags = NA.offMagDisplays ? MagsOf(n) : nullptr;
    uint32_t nm = mags ? il2cpp_array_length(mags) : 0;
    for (uint32_t g = 0; g < nm; g++) {
        Il2CppObject* mag = (Il2CppObject*)ArrayAt(mags, g);
        Il2CppObject* arr = UAlive(mag) ? ref(mag, NA.offMagDisplays) : nullptr;  // RoundDisplay[]
        uint32_t c = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < c; i++) out.push_back((Il2CppObject*)ArrayAt(arr, i));
    }
    if (out.size() > (size_t)kMaxMirror) out.resize(kMaxMirror);
}

static PartEntry MakeEntry(uint16_t idx, uint8_t flags, uint32_t hash, const Pose& p) {
    PartEntry e = {idx, flags, hash, {p.px, p.py, p.pz}, {Q16(p.qx), Q16(p.qy), Q16(p.qz), Q16(p.qw)}};
    return e;
}

// Owner: where each of them is now (relative to the item), which round, spent or not
static bool RoundsInMag() {
    static const bool off = TEST_SWITCH("ROUNDSINMAG_OFF");
    return !off;
}
static bool MirrorMag(NetItem& n, Pose* at) {
    if (!RoundsInMag()) return false;
    Il2CppObject* mag = nullptr;
    void* mags = MagsOf(n);
    if (mags && il2cpp_array_length(mags) > 1) return false;
    if (mags && il2cpp_array_length(mags) == 1) mag = (Il2CppObject*)ArrayAt(mags, 0);
    if (!n.mine) {  // a copy's magazine can be a body of its own, on its way in or out
        int found = 0;
        for (auto& c : g_net) if (c.id != n.id && c.kind == NK_ITEM && c.parent == n.id && !c.mine && !c.lookalike && UAlive(c.key))
            if (Il2CppObject* m = MagOf(c.key)) mag = m, found++;
        if (found > 1) return false;
    }
    if (!UAlive(mag)) return false;
    return *at = GoPose(CallObj0(H.mCompGameObject, mag)), true;
}
static void ReadMirror(NetItem& n, std::vector<PartEntry>& out, double now, double again) {
    static std::vector<Il2CppObject*> ds;
    RoundDisplaysOf(n, ds);
    if (n.mirror.size() != ds.size()) n.mirror.resize(ds.size(), NetItem::Mirror{});
    const Pose base = GoPose(KeyGo(n.key));
    const size_t mags = g_magDisplaysFrom;
    Pose inMag;
    const bool one = MirrorMag(n, &inMag);
    void* barrels = BarrelsOf(n);
    const size_t chambers = std::min<size_t>(barrels ? il2cpp_array_length(barrels) : 0, kMaxChambers);  // they come first
    for (size_t i = 0; i < ds.size(); i++) {
        NetItem::Mirror& m = n.mirror[i];
        if (i < chambers && ds[i] && ChamberSlide(ChamberOf(barrels, (uint32_t)i)) == SLIDE_BEGINS) continue;  // 68: not where it is yet
        Il2CppObject* rd = ds[i] ? *(Il2CppObject**)((char*)ds[i] + NA.offDisplayData) : nullptr;
        Il2CppObject* go = rd ? DisplayGo0(ds[i]) : nullptr;
        bool on = go && GoActive(go);
        uint32_t def = on ? DefHashCached(*(Il2CppObject**)((char*)rd + NA.offRoundDef)) : 0;
        bool fired = on && *(bool*)((char*)rd + NA.offRoundFired);
        const bool onMag = one && i >= mags;
        Pose rel = on ? PoseRel(onMag ? inMag : base, GoPose(go)) : kNoPose;
        bool changed = onMag != m.onMag || on != m.on || def != m.def || fired != m.fired || (on && PoseDiffers(rel, m.rel));
        if (changed) {
            m.on = on, m.def = def, m.fired = fired, m.rel = rel, m.onMag = onMag;
            m.at = now;
        } else if (now - m.sent < (on ? again : 0.15) || (!on && now - m.at > 0.6)) {
            continue;
        }
        m.sent = now;
        out.push_back(MakeEntry((uint16_t)(PE_DISPLAY + i), (on ? PE_ON : 0) | (fired ? PE_FIRED : 0) | (onMag ? PE_ONMAG : 0), def, rel));
    }
}

static void SetForceOff(Il2CppObject* r, bool off) {
    if (UAlive(r)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mForceOff))(r, off, H.mForceOff);
}

//  The rounds in a magazine were switched off as part of the GUN it was in
struct RoundOff { GcHandle h = 0; uint32_t item = 0; double at = 0; };
static std::unordered_map<Il2CppObject*, RoundOff> g_roundsOff;  // each held by its handle, so the address stays its own
static void RoundsBack(double now) {
    static double next = 0;
    if (now < next || g_roundsOff.empty()) return;
    next = now + 0.1;
    static std::unordered_map<uint32_t, std::vector<Il2CppObject*>> has;  // what each thing hides now
    has.clear();
    int back = 0;
    for (auto it = g_roundsOff.begin(); it != g_roundsOff.end();) {
        Il2CppObject* r = it->first;
        const RoundOff& x = it->second;
        if (UAlive(r) && now - x.at < 0.15) { it++; continue; }
        bool keep = false;
        if (NetItem* n = UAlive(r) ? NetById(x.item) : nullptr; n && !n->mine && n->ownHidden && UAlive(n->key)) {
            auto [e, fresh] = has.try_emplace(x.item);
            if (fresh) {
                std::vector<Il2CppObject*> ds;
                RoundDisplaysOf(*n, ds);
                for (Il2CppObject* d : ds) {
                    Il2CppObject* list = d ? *(Il2CppObject**)((char*)d + NA.offDisplayRenderers) : nullptr;
                    int size = 0;
                    ListAt(list, 0, &size);
                    for (int j = 0; j < size; j++) e->second.push_back(ListAt(list, j, &size));
                }
            }
            keep = std::find(e->second.begin(), e->second.end(), r) != e->second.end();
        }
        if (keep) { it++; continue; }
        if (UAlive(r)) SetForceOff(r, false), back++;
        il2cpp_gchandle_free(x.h);
        it = g_roundsOff.erase(it);
    }
    static int logs = 0;
    if (back && LogMore(logs, 30)) LOG("%d round picture(s) of a magazine that had been hidden with its gun are shown again (120)", back);
}
// Follower: the copy's own round models off (while the friend's are drawn) or back on
static void HideOwnDisplays(NetItem& n, bool hide) {
    const bool keep = PieceOn("ROUNDBACK_OFF");
    const double now = NowSec();
    std::vector<Il2CppObject*> ds;
    RoundDisplaysOf(n, ds);
    for (Il2CppObject* d : ds) {
        Il2CppObject* list = d ? *(Il2CppObject**)((char*)d + NA.offDisplayRenderers) : nullptr;
        int size = 0;
        ListAt(list, 0, &size);
        for (int j = 0; j < size; j++) {
            Il2CppObject* r = ListAt(list, j, &size);
            SetForceOff(r, hide);
            if (!keep || !UAlive(r)) continue;
            if (hide) {
                RoundOff& x = g_roundsOff[r];
                if (!x.h) x.h = il2cpp_gchandle_new(r, false);
                x.item = n.id, x.at = now;
            } else if (auto it = g_roundsOff.find(r); it != g_roundsOff.end()) il2cpp_gchandle_free(it->second.h), g_roundsOff.erase(it);
        }
    }
}

static void FreeMirror(NetItem& n) {
    if (n.ownHidden && !n.mine && UAlive(n.key)) HideOwnDisplays(n, false);
    n.ownHidden = false;
    for (auto& m : n.mirror) {
        Il2CppObject* d = m.disp ? il2cpp_gchandle_get_target(m.disp) : nullptr;
        if (d) {
            Il2CppObject* go = DisplayGo0(d);
            if (!(NA.mDisplayDispose && SafeCall(NA.mDisplayDispose, d, nullptr, "removing a round model")) && go) DestroyLater(go);
        }
        FreeHandle(m.disp);
    }
    n.mirror.clear();
}

// Follower: draw the friend's round models where they are, smoothed like the moving parts. 102: how often
static bool RateOn() {
    static const bool on = !TEST_SWITCH("SENDRATE_OFF");
    return on;
}
static const double kPartsHold = 3.5;
static bool RateDue(double* next, double now, double step) {
    if (!RateOn()) return true;
    if (now < *next) return false;
    *next = *next + step > now - step ? *next + step : now + step;
    return true;
}
static bool RoundLed(const NetItem& n, size_t i);  // rackrounds.inc: your hand has the slide, the rounds on it are drawn there
static void LeadsLate();
static bool LoadHandHides(const NetItem& n, size_t i);  // loadhand.inc: this one is on its way in with your hand
static void LoadHandLate();
static void LeadsFrame(double now, float dt);
static void MoveMirror(NetItem& n, double now, float dt) {
    if (!NA.mirrorOk || n.mirror.empty() || !UAlive(n.key)) return;
    Pose base = GoPose(KeyGo(n.key)), inMag = base;
    const bool mag = MirrorMag(n, &inMag);
    n.mirrorBase[0] = base, n.mirrorBase[1] = inMag;
    float a = 1.0f - expf(-(dt > 0 ? dt : 0.011f) * 40.0f);
    bool live = false;  // they're sending them: what they don't show isn't there
    for (auto& m : n.mirror) live |= now - m.at < (RateOn() ? kPartsHold : 0.6);
    live = live && !n.stored;
    const char* gap = nullptr;
    int drawn = 0;
    for (auto& m : n.mirror) {
        Il2CppObject* disp = m.disp ? il2cpp_gchandle_get_target(m.disp) : nullptr;
        Il2CppObject* go = disp ? DisplayGo0(disp) : nullptr;
        if (live && m.on && m.onMag && !mag) gap = "its magazine can't be told";
        if (!live || !m.on || !m.def || RoundLed(n, (size_t)(&m - n.mirror.data())) || LoadHandHides(n, (size_t)(&m - n.mirror.data())) || (m.onMag && !mag) || now - m.at > (RateOn() ? kPartsHold : 0.6)) {
            if (go && m.shown) SetActive(go, false);
            m.shown = m.curInit = false;
            continue;
        }
        if (!disp || m.shownDef != m.def || m.shownFired != m.fired) {
            Il2CppObject* rd = MakeRound(m.def, m.fired);
            if (!rd) { gap = "that kind of round isn't known here yet"; continue; }
            void* a2[1] = {rd};
            if (!disp) {
                disp = il2cpp_object_new(NA.RoundDisplay);
                if (!disp || !SafeCall(NA.mDisplayCtor, disp, a2, "making a round model")) continue;
                m.disp = il2cpp_gchandle_new(disp, false);
            } else if (!SafeCall(NA.mDisplaySetData, disp, a2, "changing a round model")) {
                continue;
            }
            SafeCall(NA.mDisplayUpdate, disp, nullptr, "drawing a round model");
            m.shownDef = m.def;
            m.shownFired = m.fired;
            go = DisplayGo0(disp);
            m.shown = go && GoActive(go);
        }
        if (!go) { gap = "it couldn't be drawn"; continue; }
        if (!m.shown) SetActive(go, true);
        m.shown = true, drawn++;
        m.cur = m.curInit ? Lerp(m.cur, m.rel, a) : m.rel;
        m.curInit = true;
        Pose w = PoseMul(m.onMag ? inMag : base, m.cur);
        SetPosRot(CallObj0(U.mGoGetTransform, go), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
    }
    // Then nobody drew any
    if (live && !drawn && !gap) for (auto& l : n.rounds) if (!l.empty()) gap = "none was told";
    if (live && !drawn && !gap && PieceOn("ROUNDBACK_OFF")) for (auto& l : n.carried) if (!l.empty()) gap = "none was told of a magazine by itself";
    if (!gap || !live) n.gapSince = 0;
    else if (!n.gapSince) n.gapSince = now;
    const bool own = gap && now - n.gapSince > 0.3 && PieceOn("ROUNDGAP_OFF");
    if (own) {
        for (auto& m : n.mirror) if (Il2CppObject *disp = m.shown && m.disp ? il2cpp_gchandle_get_target(m.disp) : nullptr, *go = disp ? DisplayGo0(disp) : nullptr; go) SetActive(go, false), m.shown = m.curInit = false;
        static int logs = 0;
        if (n.ownHidden && LogMore(logs, 30)) NLOG("the rounds in your friend's %s wouldn't have been seen (%s): its own are shown", NN(n), gap);
    }
    // the copy's own (not moving with the friend's slide): off meanwhile
    const bool off = live && !own;
    if (off || n.ownHidden) HideOwnDisplays(n, off);
    n.ownHidden = off;
}

static void MirrorLate() {  // at the end of a picture: the gun or its magazine was put somewhere else since (latehand.inc)
    RoundsBack(NowSec());
    if (!RoundsInMag()) return;
    for (auto& n : g_net) {
        if (n.mine || !n.ownHidden || n.mirror.empty() || !UAlive(n.key)) continue;
        Pose base = GoPose(KeyGo(n.key)), inMag = base;
        const bool mag = MirrorMag(n, &inMag), gone = PoseDiffers(base, n.mirrorBase[0]), slid = mag && PoseDiffers(inMag, n.mirrorBase[1]);
        if (!gone && !slid) continue;
        n.mirrorBase[0] = base, n.mirrorBase[1] = inMag;
        for (auto& m : n.mirror) {
            Il2CppObject *disp = m.shown && m.curInit && m.disp && (!m.onMag || mag) ? il2cpp_gchandle_get_target(m.disp) : nullptr, *go = disp ? DisplayGo0(disp) : nullptr;
            if (!go) continue;
            const Pose w = PoseMul(m.onMag ? inMag : base, m.cur);
            SetPosRot(CallObj0(U.mGoGetTransform, go), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
        }
    }
    LeadsLate();
    LoadHandLate();
}

// Owner: how many rounds came off the top of its magazine
static void CountShift(NetItem& n) {
    void* mags = NA.offMagHolder ? MagsOf(n) : nullptr;
    Il2CppObject* m = mags && il2cpp_array_length(mags) == 1 ? (Il2CppObject*)ArrayAt(mags, 0) : nullptr;
    Il2CppObject* holder = UAlive(m) ? *(Il2CppObject**)((char*)m + NA.offMagHolder) : nullptr;
    int has = -1;
    if (holder) has = 0, ListAt(*(Il2CppObject**)((char*)holder + NA.offHolderRounds), 0, &has);
    if (has >= 0 && n.magHad >= 0) n.magShift = (uint8_t)(n.magShift + n.magHad - has);
    n.magHad = has;
}
// Follower: the same models go on from where those rounds were, instead of each one gliding over to where its neighbour is
static void ShiftMirror(NetItem& n, int by) {
    if (!by || by > 8 || by < -8) return;
    std::vector<Il2CppObject*> ds;
    RoundDisplaysOf(n, ds);
    int from = (int)g_magDisplaysFrom, size = (int)n.mirror.size();
    std::vector<std::pair<bool, Pose>> was;
    for (int i = from; i < size; i++) was.push_back({n.mirror[i].curInit, n.mirror[i].cur});
    for (int i = from; i < size; i++) {
        int k = i - from + by;
        bool have = k >= 0 && k < (int)was.size() && was[k].first;
        n.mirror[i].curInit = have;
        if (have) n.mirror[i].cur = was[k].second;
    }
}

// ==== what's screwed on: a suppressor attaches when it's let go, half on its thread, and is then ====
static struct {
    bool tried, ok, qdOk;
    Il2CppObject *att, *qd;
    size_t offTurns, offIs, offQdHas, offQdPart, offQdTurns;
    const MethodInfo *mSet, *mQdSet;
} TH;
static void ResolveThreads() {
    TH.tried = true;
    if (TEST_SWITCH("THREAD_OFF")) return;
    Il2CppClass *A = FindClass("Footlong", "Attachment"), *Q = FindClass("Footlong", "QDMuzzleInteraction");
    if (!A) return;
    FieldInfo* ms = FieldOf(A, "_mountState");
    Il2CppClass* MS = ms ? il2cpp_class_from_type(il2cpp_field_get_type(ms)) : nullptr;
    size_t t = MS ? FieldOff(MS, "ThreadedTurns") : 0, is = MS ? FieldOff(MS, "MountAndSelfIsThreaded") : 0;
    TH.mSet = FindMethod(A, "SetThreaded", 1);
    if (t > 0x10 && is > 0x10) TH.offTurns = il2cpp_field_get_offset(ms) + t - 0x10, TH.offIs = il2cpp_field_get_offset(ms) + is - 0x10;
    TH.ok = TH.offTurns && TH.mSet;
    if (TH.ok) TH.att = TypeObj(A);
    FieldInfo* tc = Q ? FieldOf(Q, "threadedComponent") : nullptr;
    if (Il2CppClass* C = tc ? il2cpp_class_from_type(il2cpp_field_get_type(tc)) : nullptr) {
        TH.offQdPart = il2cpp_field_get_offset(tc), TH.offQdHas = FieldOff(Q, "hasThreadedComponent"), TH.offQdTurns = FieldOff(C, "turns");
        TH.mQdSet = FindMethod(C, "SetTurns", 1);
        TH.qdOk = TH.offQdPart && TH.offQdHas && TH.offQdTurns && TH.mQdSet;
        if (TH.qdOk) TH.qd = TypeObj(Q);
    }
    LOG("screwing things onto a barrel: %s%s", TH.ok ? "shown to both" : "each game's own (something wasn't found)", TH.qdOk ? ", quick-detach collars too" : "");
}
static void FreeThreads(NetItem& n) {
    for (auto& t : n.threads) FreeHandle(t.h);
    n.threads.clear();
    n.threadBodies = -1;
}
// Which bodies are stuck to it, and which of them are items of their own still
static int ThreadsSeen(Il2CppObject** stuck, int ns) {
    static const bool old = TEST_SWITCH("THREADLIST_OFF");
    if (old || !ns) return ns;
    uint32_t sum = 0;
    for (int k = 0; k < ns; k++) {  // in any order
        uint64_t v = ((uint64_t)(uintptr_t)stuck[k] * 2 + (NetByKey(stuck[k]) ? 1 : 0)) * 0x9E3779B97F4A7C15ull;
        sum += (uint32_t)(v >> 32);
    }
    return (int)((sum ^ (uint32_t)ns) & 0x3fffffff) + 1;
}
// One line for each time somebody turns something, on both sides
static void ThreadLog(NetItem& n, NetItem::Thread& t, float from, float to, double now, bool theirs) {
    bool fresh = now - t.boutAt > 2.0;
    t.boutAt = now;
    static int logs = 0;
    if (!fresh || logs++ >= 40) return;
    char nm[64] = "";
    Il2CppObject* comp = il2cpp_gchandle_get_target(t.h);
    if (UAlive(comp)) ObjName(CallObj0(H.mCompGameObject, comp), nm, sizeof(nm));
    LOG("%s %s on the thread of %s: %.2f turns left, going to %.2f%s", theirs ? "your friend turns" : "you turn", nm[0] ? nm : "something", NN(n), from, to,
        theirs ? "; it turns here too (81)" : "");
}
static std::vector<NetItem::Thread>& ThreadsOf(NetItem& n) {
    if (!TH.tried) ResolveThreads();
    Il2CppObject* stuck[16];
    int ns = KeyVrb(n.key) == n.key && !InBundle(n.key) ? StuckBodies(n.key, stuck, 16) : 0;
    const int seen = ThreadsSeen(stuck, ns);
    bool same = n.threadBodies == seen;
    for (auto& t : n.threads) same = same && UAlive(il2cpp_gchandle_get_target(t.h));
    if (same) return n.threads;
    FreeThreads(n);
    n.threadBodies = seen;
    std::vector<std::pair<uint32_t, Il2CppObject*>> gos;  // by name: the games may list them in another order
    for (int k = 0; k < ns; k++)
        if (!NetByKey(stuck[k]) && UAlive(KeyGo(stuck[k]))) gos.push_back({ObjNameHash(KeyGo(stuck[k])), KeyGo(stuck[k])});
    std::stable_sort(gos.begin(), gos.end(), [](const std::pair<uint32_t, Il2CppObject*>& a, const std::pair<uint32_t, Il2CppObject*>& b) { return a.first < b.first; });
    for (auto& g : gos)
        for (uint8_t kind = 0; kind < 2; kind++) {
            Il2CppObject* type = kind ? TH.qd : TH.att;
            void* arr = type ? GetComponentsDeep(g.second, type) : nullptr;
            for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && n.threads.size() < 16; i++) {
                Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
                if (UAlive(o)) n.threads.push_back({kind, il2cpp_gchandle_new(o, false), g.first + kind, -1, -1e9, 0, -1e9});
            }
        }
    return n.threads;
}
static float* TurnsOf(const NetItem::Thread& t, Il2CppObject** self) {  // null: not on a thread
    Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
    if (!UAlive(o)) return nullptr;
    *self = o;
    if (!t.kind) return *(bool*)((char*)o + TH.offIs) ? (float*)((char*)o + TH.offTurns) : nullptr;
    *self = *(bool*)((char*)o + TH.offQdHas) ? RefAt(o, TH.offQdPart) : nullptr;
    return *self ? (float*)((char*)*self + TH.offQdTurns) : nullptr;
}
static void SendThreads(NetItem& n, std::vector<PartEntry>& out, double now, double again) {
    auto& th = ThreadsOf(n);
    for (size_t k = 0; k < th.size(); k++) {
        Il2CppObject* self;
        float* p = TurnsOf(th[k], &self);
        if (!p || !SaneF(*p) || (fabsf(*p - th[k].turns) < 0.005f && now - th[k].sent < again)) continue;
        if (th[k].turns >= 0 && fabsf(*p - th[k].turns) >= 0.005f) ThreadLog(n, th[k], th[k].turns, *p, now, false);
        th[k].turns = *p, th[k].sent = now;
        out.push_back(MakeEntry((uint16_t)(PE_THREAD + k), 0, th[k].hash, {*p, 0, 0, 0, 0, 0, 1}));
    }
}
static void OnThread(NetItem& n, uint32_t hash, uint32_t k, float turns, double now) {
    auto& th = ThreadsOf(n);
    if (!SaneF(turns) || turns < 0 || turns > 100) return;
    if (k >= th.size() || th[k].hash != hash) {  // one has a part more: by its name
        for (k = 0; k < th.size() && th[k].hash != hash;) k++;
        if (k >= th.size()) return;
    }
    th[k].theirs = turns, th[k].theirsAt = now;
    if (now < th[k].heldTill) return;  // your hand is on it: partturn.inc
    th[k].want = turns, th[k].got = now;
}
static void ApplyThreads(NetItem& n, double now, float dt) {
    for (auto& t : n.threads) {
        if (now - t.got > kPartsHold) continue;
        Il2CppObject* self;
        float* p = TurnsOf(t, &self);
        if (!p || (fabsf(*p - t.want) < 0.002f && (t.want > 0 || *p == 0))) continue;  // all the way on is exactly that: then it's locked, partturn.inc
        const float was = *p;
        float v = *p + (t.want - *p) * (1.0f - expf(-(dt > 0 ? dt : 0.011f) * 25.0f));
        if (fabsf(v - t.want) < 0.004f) v = t.want;
        void* a[1] = {&v};
        SafeInvoke(t.kind ? TH.mQdSet : TH.mSet, self, a, "screwing something on");
        ThreadLog(n, t, was, t.want, now, true);
    }
}

static void SendThreads(NetItem& n, std::vector<PartEntry>& out, double now, double again);
static void SendGrips(NetItem& n, std::vector<PartEntry>& out, double now, double again);  // partgrip.inc
static void OnGrip(NetItem& n, uint32_t h, bool on, Vec3 at, double now);
static bool StateDraws(NetItem& n, Il2CppObject* t);  // partstate.inc
static void SendParts(NetItem& n, double now, double every = 0.3) {
    const double again = RateOn() ? every : 0.1, againRound = RateOn() ? every : 0.15;
    void* arr = PartsOf(n);
    if (!arr || g_sock < 0 || !g_havePeer) return;
    static std::vector<PartEntry> out;
    out.clear();
    bool anyAway = false;
    n.partsAwayAt = now;
    for (uint32_t i = 1; i < n.partCount; i++) {  // 0 is the item itself
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(t)) continue;
        Vec3 lp = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos);
        Quat lq = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(t, H.mGetLocalRot);
        bool on = GoActive(CallObj0(H.mCompGameObject, t));
        NetItem::PartState& ps = n.parts[i];
        bool off = false;
        // a grenade's pin, cap or lever that came off lies in the world by itself now: theirs is hidden
        if (n.nadeKind >= 0 && IT.mIsChildOf && !((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(
                                                    t, (Il2CppObject*)ArrayAt(arr, 0), IT.mIsChildOf)) {
            on = false, off = true;
            if (ps.have) lp = ps.lp, lq = ps.lq;
            else lp = {0, 0, 0}, lq = {0, 0, 0, 1};
        }
        if (!ps.have) {  // first look: how it rests
            ps = {lp, lq, -1e9, true, on, lp, lq, on || off, lp, lq, false, -1e9};  // came off before that: not how it rests
            continue;
        }
        bool changed = PoseDiffers(lp, lq, ps.lp, ps.lq) || on != ps.on;
        anyAway |= PoseDiffers(lp, lq, ps.restLp, ps.restLq) || on != ps.restOn;
        if (changed) {
            ps.lp = lp;
            ps.lq = lq;
            ps.on = on;
            ps.changed = now;
        } else {
            bool away = PoseDiffers(lp, lq, ps.restLp, ps.restLq) || on != ps.restOn;
            if ((!away && now - ps.changed > 1.0) || now - ps.sent < again) continue;
        }
        ps.sent = now;
        if (StateDraws(n, t)) continue;  // H3R1 tells it
        out.push_back(MakeEntry((uint16_t)i, on ? PE_ON : 0, n.partHash[i], {lp.x, lp.y, lp.z, lq.x, lq.y, lq.z, lq.w}));
    }
    if (!anyAway && n.partsAway) n.partsBackAt = now;
    if (anyAway != n.partsAway && n.nadeKind < 0) NLOG("%s: %s", NN(n), anyAway ? "a moving part isn't at rest (open, locked back): shown so to your friend also while it lies" : "its moving parts are at rest again");
    n.partsAway = anyAway && n.nadeKind < 0;  // a grenade's pin and cap: grenades.inc
    if (NA.chambersOk && now - n.lastChamberRead >= 0.03) {
        n.lastChamberRead = now;
        void* barrels = BarrelsOf(n);
        uint32_t nb = barrels ? il2cpp_array_length(barrels) : 0;
        if (nb > (uint32_t)kMaxChambers) nb = kMaxChambers;
        bool changed = n.chambers.size() != nb;
        if (changed) n.chambers.assign(nb, NetItem::ChamberState{0, false, false, 0});
        for (uint32_t k = 0; k < nb; k++) {
            NetItem::ChamberState c = ReadChamber(ChamberHolder(barrels, k)), &old = n.chambers[k];
            c.slides = c.has && ChamberSlide(ChamberOf(barrels, k)) != SLIDE_NO;
            changed |= c.has != old.has || c.defHash != old.defHash || c.fired != old.fired || c.slides != old.slides;
            old = c;
        }
        if (changed || now - n.lastChamberSent > againRound) {
            n.lastChamberSent = now;
            for (uint32_t k = 0; k < nb; k++) {
                const NetItem::ChamberState& c = n.chambers[k];
                out.push_back(MakeEntry((uint16_t)(PE_CHAMBER + k), (c.has ? PE_HAS : 0) | (c.fired ? PE_FIRED : 0) | (c.slides ? PE_SLIDES : 0), c.defHash, kNoPose));
            }
        }
    }
    if (NA.mirrorOk) CountShift(n), ReadMirror(n, out, now, againRound);
    SendThreads(n, out, now, againRound);
    SendGrips(n, out, now, againRound);
    PartsPacket p = {};
    memcpy(p.magic, kPartsMagic, 4);
    p.session = g_mySession;
    p.level = g_netLevel;
    p.seq = g_netSeq;
    p.id = n.id;
    p.epoch = n.epoch;
    p.partCount = (uint16_t)n.partCount;
    p.magShift = n.magShift;
    for (size_t i = 0; i < out.size();) {
        p.count = 0;
        while (i < out.size() && p.count < kPartsMax) p.e[p.count++] = out[i++];
        NetSend(&p, offsetof(PartsPacket, e) + p.count * sizeof(PartEntry));
    }
}

// ==== their own hand on a slide or bolt of theirs ====
static PerFriend<double> g_tripOf;
#define g_trip g_tripOf[g_who]
static void TripSeen(double secs) {
    if (secs > 0 && secs < 2) g_trip = g_trip > 0 ? g_trip + (secs - g_trip) * 0.3 : secs;
}
static bool HandClockOn() {
    static const bool off = TEST_SWITCH("HANDCLOCK_OFF");
    return !off;
}
static bool OwnerHandOn(NetItem& n);  // partbolt.inc
struct SeqClockT { uint32_t seq = 0, level = 0; double t = 0; float frame = 0.0125f; };
static PerFriend<SeqClockT> g_seqClockOf;
#define g_seqClock g_seqClockOf[g_who]
static void SeqClock(uint32_t seq, double t) {
    const int32_t by = (int32_t)(seq - g_seqClock.seq);
    if (g_seqClock.level == g_netLevel && by <= 0 && by > -1000) return;
    const double f = by > 0 && by < 20 ? (t - g_seqClock.t) / by : 0;
    if (g_seqClock.level == g_netLevel && f > 0.004 && f < 0.05) g_seqClock.frame += ((float)f - g_seqClock.frame) * 0.2f;
    g_seqClock.seq = seq, g_seqClock.t = t, g_seqClock.level = g_netLevel;
}
static double SeqWhen(uint32_t seq) {  // when it was so, by their clock
    const double newest = g_track.play + g_track.delay;  // what comes just now is about that old
    const int32_t by = (int32_t)(seq - g_seqClock.seq);
    const double t = g_seqClock.t + by * (double)g_seqClock.frame;
    return g_seqClock.level == g_netLevel && by > -30 && by < 30 && fabs(t - newest) < 0.3 ? t : newest;
}
static void PartWas(NetItem::PartState& ps, double t) {
    auto put = [&](double at, Vec3 lp, Quat lq) {
        if (ps.thens == 6) memmove(ps.then, ps.then + 1, sizeof(ps.then[0]) * (size_t)--ps.thens);
        ps.then[ps.thens++] = {at, lp, lq};
    };
    if (ps.thens && fabs(t - ps.then[ps.thens - 1].t) > 60) ps.thens = 0;
    if (ps.thens) {
        const auto l = ps.then[ps.thens - 1];
        if (t <= l.t) return;
        if (t - l.t > 0.12) put(t - 0.034, l.lp, l.lq);  // nothing is said while nothing moves
    }
    put(t, ps.lp, ps.lq);
}
static void PartThen(const NetItem::PartState& ps, double t, Vec3& lp, Quat& lq) {
    int i = ps.thens - 1;
    while (i > 0 && ps.then[i].t > t) i--;
    lp = ps.then[i].lp, lq = ps.then[i].lq;
    if (i + 1 >= ps.thens || t <= ps.then[i].t) return;
    const float f = (float)((t - ps.then[i].t) / (ps.then[i + 1].t - ps.then[i].t));
    lp = LerpV(lp, ps.then[i + 1].lp, f), lq = QNlerp(lq, ps.then[i + 1].lq, f);
}

static int g_partsGot = 0;
static void OnPartsPacket(const char* buf, size_t len) {
    if (!NA.ok || len < offsetof(PartsPacket, e)) return;
    PartsPacket p;
    memcpy(&p, buf, len < sizeof(p) ? len : sizeof(p));
    if (p.count > kPartsMax || offsetof(PartsPacket, e) + p.count * sizeof(PartEntry) > len) return;
    if (p.level != g_netLevel || (E.peerSession && p.session != E.peerSession)) return;
    NetItem* n = NetById(p.id);
    if (!n || !Theirs(*n) || n->lookalike || p.epoch < n->epoch || !PartsOf(*n)) return;
    if ((int32_t)(p.seq - n->lastPartsSeq) < 0) return;  // older than what we have (it was overtaken)
    bool first = !n->lastPartsSeq;
    n->lastPartsSeq = p.seq;
    const double when = SeqWhen(p.seq);
    double now = NowSec();
    if (!first) ShiftMirror(*n, (int8_t)(p.magShift - n->magShift));
    n->magShift = p.magShift;
    for (int i = 0; i < p.count; i++) {
        const PartEntry& e = p.e[i];
        Pose pose = {e.lp[0], e.lp[1], e.lp[2], FromQ16(e.q[0]), FromQ16(e.q[1]), FromQ16(e.q[2]), FromQ16(e.q[3])};
        if (!SanePose(&pose)) continue;
        uint32_t idx = e.idx;
        if (idx >= PE_GRIP) {  // which grip a hand of theirs is on
            OnGrip(*n, idx - PE_GRIP, e.flags & PE_ON, {e.lp[0], e.lp[1], e.lp[2]}, now);
            continue;
        }
        if (idx >= PE_THREAD) {  // how far something is screwed on
            OnThread(*n, e.nameHash, idx - PE_THREAD, e.lp[0], now);
            continue;
        }
        if (idx >= PE_CHAMBER) {
            uint32_t k = idx - PE_CHAMBER;
            if (k >= (uint32_t)kMaxChambers) continue;
            if (n->chambers.size() <= k) n->chambers.resize(k + 1, NetItem::ChamberState{0, false, false, 0});
            // 68/99: you took that round out by hand; what they said before they heard of it doesn't count
            if (k < n->takes.size() && now < n->takes[k].until) {
                if (e.flags & PE_HAS) continue;
                n->takes[k].until = 0;
            }
            const NetItem::ChamberState& old = n->chambers[k];
            if (old.has && old.at > 0 && (!(e.flags & PE_HAS) || old.defHash != e.nameHash || old.fired != ((e.flags & PE_FIRED) != 0))) n->gaveAt = now;
            n->chambers[k] = {e.nameHash, (e.flags & PE_HAS) != 0, (e.flags & PE_FIRED) != 0, now, (e.flags & PE_SLIDES) != 0};
            continue;
        }
        if (idx >= PE_DISPLAY) {  // a round model
            uint32_t k = idx - PE_DISPLAY;
            if (k >= (uint32_t)kMaxMirror) continue;
            if (n->mirror.size() <= k) n->mirror.resize(k + 1, NetItem::Mirror{});
            NetItem::Mirror& m = n->mirror[k];
            if (m.onMag != ((e.flags & PE_ONMAG) != 0)) m.onMag = !m.onMag, m.curInit = false;
            m.on = (e.flags & PE_ON) != 0;
            m.fired = (e.flags & PE_FIRED) != 0;
            m.def = e.nameHash;
            if (m.on) m.rel = pose;
            m.at = now;
            continue;
        }
        if (idx >= n->partCount || n->partHash[idx] != e.nameHash) {  // copies differ: find it by its path
            idx = 0;
            for (uint32_t k = 1; k < n->partCount && !idx; k++)
                if (n->partHash[k] == e.nameHash) idx = k;
            if (!idx) continue;
        }
        NetItem::PartState& ps = n->parts[idx];
        ps.lp = {pose.px, pose.py, pose.pz};
        ps.lq = {pose.qx, pose.qy, pose.qz, pose.qw};
        ps.on = e.flags & PE_ON;
        ps.changed = now;
        ps.have = true;
        PartWas(ps, when);
        g_partsGot++;
    }
}

// Follower: hold the parts where the friend has them while they hold it, and for a moment after
static bool ClipRoundPart(NetItem& n, Il2CppObject* go);  // clips.inc
static Vec3 PosOfHand(int k) { return {g_smooth[k].px, g_smooth[k].py, g_smooth[k].pz}; }  // g_who's: 1 left, 2 right
static void ApplyParts(NetItem& n, double now, float dt, bool held) {
    float a = 1.0f - expf(-(dt > 0 ? dt : 0.011f) * 40.0f);
    void* arr = n.partsArr ? il2cpp_gchandle_get_target(n.partsArr) : nullptr;
    if (!arr) return;
    // : the parts only went by the hands' clock once a hand of theirs was known to be on one, and took 80 ms to get there
    const bool close = held && (n.kind == NK_LEFT || n.kind == NK_RIGHT) && PieceOn("HANDNEARCLOCK_OFF") && Dist2(PosOfHand(n.kind == NK_LEFT ? 2 : 1), GetPos(KeyTransform(n.key))) < 0.5f * 0.5f;
    const bool byHand = held && HandClockOn() && g_track.pace >= 0 && (OwnerHandOn(n) || close);
    n.handClock = byHand ? fminf(1.f, n.handClock + dt / 0.08f) : fmaxf(0.f, n.handClock - dt / 0.08f);
    for (uint32_t i = 1; i < n.partCount; i++) {
        NetItem::PartState& ps = n.parts[i];
        // a part they stopped sending is back at rest: it got its rest pose in the last ones
        if (!ps.have || (!held && now - ps.changed > (RateOn() ? kPartsHold : 1.2)) || now - ps.changed > 30.0) {
            ps.curInit = false;
            continue;
        }
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(t)) continue;
        if (!ps.curInit) {  // start from where the copy's part is now
            ps.curLp = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos);
            ps.curLq = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(t, H.mGetLocalRot);
            ps.curInit = true;
        }
        if (n.handClock > 0 && ps.thens) {
            Vec3 lp;
            Quat lq;
            PartThen(ps, g_track.play, lp, lq);
            const float w = n.handClock, by = a + (1 - a) * w;
            ps.curLp = LerpV(ps.curLp, LerpV(ps.lp, lp, w), by);
            ps.curLq = QNlerp(ps.curLq, QNlerp(ps.lq, lq, w), by);
        } else {
            ps.curLp = LerpV(ps.curLp, ps.lp, a);
            ps.curLq = QNlerp(ps.curLq, ps.lq, a);
        }
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, ps.curLp, H.mSetLocalPos);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, ps.curLq, H.mSetLocalRot);
        Il2CppObject* go = CallObj0(H.mCompGameObject, t);
        if (UAlive(go) && GoActive(go) != ps.on && !ClipRoundPart(n, go)) SetActive(go, ps.on);
    }
}

// ==== copies ====

// Whether an object is part of our copy of one of the friend's items. 66/67, 99: not once it's yours
static bool OwnRoundFix() {
    static const bool on = !TEST_SWITCH("OWNROUND_OFF");
    return on;
}
LookMany::LookMany() {
    for (auto& n : g_net) {
        if (n.key) keys.insert(n.key);
        if (!(OwnRoundFix() && n.mine))
            for (GcHandle h : n.restored) copies.insert(il2cpp_gchandle_get_target(h));
    }
    for (GcHandle h : g_dynamic) dynamic.insert(il2cpp_gchandle_get_target(h));
    for (auto& b : g_belongings) enemys.insert(il2cpp_gchandle_get_target(b.item));
    g_many = this;
}
LookMany::~LookMany() { g_many = nullptr; }
static bool IsOurCopyObject(Il2CppObject* go) {
    const bool fix = OwnRoundFix();
    if (!go) return false;
    if (g_many) return g_many->copies.count(go) != 0;
    for (auto& n : g_net) {
        if (fix && n.mine) continue;
        for (GcHandle h : n.restored)
            if (il2cpp_gchandle_get_target(h) == go) return true;
    }
    return false;
}

// Follower: carry along restored objects that aren't attached to the item yet
static void MoveCompanions(NetItem& n) {
    for (size_t i = 0; i < n.companions.size();) {
        auto& c = n.companions[i];
        Il2CppObject* v = il2cpp_gchandle_get_target(c.h);
        if (!UAlive(v) || KeyVrb(v) != v || CompanionLeaves(n, v, c.origKin)) {  // gone, or attached now (moves with the item)
            il2cpp_gchandle_free(c.h);
            n.companions.erase(n.companions.begin() + i);
            continue;
        }
        i++;
        Il2CppObject* go = KeyGo(v);
        bool hidden = n.stored;
        for (auto& h : n.hidden) hidden |= il2cpp_gchandle_get_target(h.go) == go;
        if (GoActive(go) == hidden) SetActive(go, !hidden);
        Il2CppObject* tr = KeyTransform(v);
        if (UAlive(tr) && !hidden) {
            Pose w = PoseMul(n.cur, c.rel);
            SetPosRot(tr, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
        }
    }
}

static void MakeFollower(NetItem& n) {
    if (n.lookalike || !UAlive(n.key) || JoinedToHeld(n)) return;  // yours in a moment: TakeJoined
    GuardCopy(n);
    if (HostOf(n)) return;  // joined to a gun: its body is the gun's
    if (!GetVrbKinematic(n.key)) SetVrbKinematic(n.key, true);  // the game gives it a new body when it leaves a group
    n.following = true;
}

static void SetCopyShown(NetItem& n, bool shown) {
    n.stored = !shown;
    Il2CppObject* go = nullptr;
    if (n.lookalike) {
        go = n.lookGo;
    } else if (UAlive(n.key)) {
        Il2CppObject* rb = HostOf(n) ? nullptr : VrbBody(n.key);
        go = CallObj0(H.mCompGameObject, Alive(rb) ? rb : n.key);
        Il2CppObject* own = KeyGo(n.key);
        if (shown && own != go && UAlive(own) && !GoActive(own)) SetActive(own, true);
    }
    if (UAlive(go) && GoActive(go) != shown) SetActive(go, shown);
}

// An item of the friend's becomes yours: the copy turns into the real thing
static PerFriend<double> g_metAt(-1e9);  // when each came, or came back to this level
static void TellNewcomers(NetItem& n) {
    if (FriendsIn() < 2 || TEST_SWITCH("NEWCOMER_OFF")) return;
    EachFriend([&] {
        if (!FriendIn(g_who) || g_who == n.who || NowSec() - g_metAt[g_who] > 20.0) return;
        To to(g_who);
        SendSpawnOrState(n, NM_SPAWN, nullptr);
    });
}
static void TakeBlade(uint32_t item);   // 59, below
static void LeaveBlade(NetItem& n);
static bool BladeTakeOn();
static void MakeMine(uint32_t id) {
    NetItem* n = NetById(id);
    if (!n || n->mine || n->lookalike || !UAlive(n->key)) return;
    TakeBlade(id);  // 59: it's in an enemy: it stays stuck there
    double now = NowSec();
    HeldGone(*n, "it's yours");
    NudgeEnd(*n);
    NudgeOwner(n->nudge, now);
    SetCopyShown(*n, true);
    ApplyChambers(*n, now, true);
    ApplyRounds(*n);
    FreeMirror(*n);  // our drawings of the friend's round models: the item's own show again
    FreeCompanions(*n, true);
    FreeParts(*n);
    n->chambers.clear();
    // It's in your hand or joined to something there: it moves
    if (n->following) {
        if (CompoundOf(n->key)) SetVrbFlagOnly(n->key, false);  // the group: UnfreezeGroup
        else SetVrbKinematic(n->key, false);
    }
    n->following = false;
    UnguardCopy(*n, true);
    SetGrabbable(*n, true);
    n->mine = true;
    n->unplaced = 0;
    TakeNade(*n);
    n->epoch++;
    n->pending.clear();
    n->switchVals.clear();
    n->lastKind = 255;
    n->lastBodies = n->lastAttached = -1;
    n->roundsHash = 0;
    n->dirty = false;
    SendSmall(NM_CLAIM, n->id, n->epoch);
    n->claimed = true, n->claimedAt = n->claimSaid = NowSec();
    if ((n->printed = LastRoundsOn())) n->tookPrint = RoundsPrint(*n);
    TellNewcomers(*n);
    // the magazines and other items in it
    std::vector<uint32_t> kids, inIt;
    for (auto& c : g_net)
        if (!c.mine && !c.lookalike && UAlive(c.key) && c.kind == NK_ITEM && c.parent == id) kids.push_back(c.id);
    for (uint32_t cid : kids) {
        NetItem* c = NetById(cid);
        bool locked = c->flags & NF_LOCKED;
        Il2CppObject* own = nullptr;
        for (auto& h : n->hidden)
            if (h.child == cid) own = il2cpp_gchandle_get_target(h.go);
        Il2CppObject* v = UAlive(own) ? GetComponent(own, NA.vrbType) : nullptr;
        if (UAlive(v) && KeyVrb(v) == n->key) {  // our copy of the gun has one in it already: that's the one now
            std::vector<NetItem::RoundList> rounds = c->rounds;
            FreeCopy(*c, true);
            c->rounds = rounds;
            c->key = v;
            c->handle = il2cpp_gchandle_new(v, false);
            SetActive(own, true);
            inIt.push_back(cid);
            MakeMine(cid);
        } else {
            MakeMine(cid);
            if (UAlive(c->key) && KeyVrb(c->key) == c->key && !InsertForReal(n->key, c->key, locked))
                NLOG("%s stays outside %s (it couldn't be put in)", NN(*c), NN(*n));
        }
    }
    // what's switched off in it and isn't in theirs any more (they took it out meanwhile)
    for (auto& h : n->hidden) {
        Il2CppObject* go = il2cpp_gchandle_get_target(h.go);
        bool used = false;
        for (uint32_t k : inIt) used |= h.child == k;
        if (!used && UAlive(go)) {
            Il2CppObject* v = GetComponent(go, NA.vrbType);
            if (UAlive(v)) DetachBody(v);
            DestroyLater(go);
        }
        il2cpp_gchandle_free(h.go);
    }
    n->hidden.clear();
}

// The friend's copy of something you have lying in the same spot
static Il2CppObject* FindTwinIn(uint32_t defHash, const Pose& origin, bool search, const Vec3* home = nullptr, float* d2out = nullptr) {
    std::vector<Il2CppObject*> all;
    std::vector<Vec3> homes;  // 106: looked for by where it appeared, not by where it is
    if (!search) for (auto& r : g_storables) {
        if (!r.known) LookUpStorable(r);
        Il2CppObject* st = r.def == defHash ? il2cpp_gchandle_get_target(r.h) : nullptr;
        if (!UAlive(st) || (home && Dist2(r.home, *home) >= kSameHome * kSameHome)) continue;
        all.push_back(st);
        if (home) homes.push_back(r.home);
    }
    if (search) {
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(
            IT.storableType, 0, 0, H.mFindByType);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) all.push_back((Il2CppObject*)ArrayAt(arr, i));
    }
    LookMany many;
    Il2CppObject* best = nullptr;
    float bestD = 0.75f * 0.75f;
    for (size_t i = 0; i < all.size(); i++) {
        Il2CppObject* st = all[i];
        Il2CppObject* vrb = StorableVrb(st);
        if (!Alive(vrb) || KeyVrb(vrb) != vrb || NetByKey(vrb)) continue;
        if (IsOurCopyObject(KeyGo(vrb))) continue;
        if (IsSpentRound(st)) continue;               // a hull: TakeCasing
        if (NetIsDynamic(st)) continue;               // came out of something here: not level loot
        uint32_t d = 0, o = 0;
        ItemIdentity(st, &d, &o, nullptr, 0);
        if (d != defHash) continue;
        if (IT.mInStorage && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(IT.mInStorage))(st, IT.mInStorage))
            continue;
        Il2CppObject* in = NA.offStorableInteractable ? *(Il2CppObject**)((char*)st + NA.offStorableInteractable) : nullptr;
        if (Alive(in) && NA.mIsHeld && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mIsHeld))(in, NA.mIsHeld))
            continue;
        float d2 = home ? Dist2(homes[i], *home) : Dist2(GetPos(KeyTransform(vrb)), {origin.px, origin.py, origin.pz});
        if (d2 < bestD) {
            bestD = d2;
            best = vrb;
        }
    }
    if (best && d2out) *d2out = bestD;
    return best;
}
// The same one in a container still closed here
static Il2CppObject* BoxedTwin(uint32_t defHash, const Vec3& at, float under, float* d2) {
    Il2CppObject* best = nullptr;
    for (auto& b : g_boxed) {
        float d = b.def == defHash ? Dist2(b.home, at) : 1e9f;
        if (d >= under) continue;
        Il2CppObject* v = StorableVrb(il2cpp_gchandle_get_target(b.h));
        if (!UAlive(v) || NetByKey(v)) continue;
        best = v, under = *d2 = d;
    }
    if (best) LOG("loot: your friend took a thing that lies in a container still closed here: it's gone from yours too (106)");
    return best;
}
// d2: how far apart the two games had it (or had made it, when both know where it appeared)
static Il2CppObject* FindTwin(uint32_t defHash, const Taken& was, const Pose& origin, float* d2) {
    if (!defHash) return nullptr;
    Il2CppObject* t = was.homed && !TEST_SWITCH("LOOTHOME_OFF") ? FindTwinIn(defHash, origin, false, &was.home, d2) : nullptr;
    if (was.homed)
        if (Il2CppObject* b = BoxedTwin(defHash, was.home, t ? *d2 : kSameHome * kSameHome, d2)) return b;
    if (!t) t = FindTwinIn(defHash, origin, false, nullptr, d2);
    return t ? t : FindTwinIn(defHash, origin, true, nullptr, d2);  // one we didn't see start: the whole scene
}

// A round of the friend's that couldn't be saved: made here from its kind (ItemRoundDef), a real one
static bool IsRoundKind(Il2CppObject* def) {
    if (def && NA.offDefProps && !TEST_SWITCH("LOAD66_OFF")) {
        Il2CppObject* list = RefAt(def, NA.offDefProps);
        for (int i = 0, n = 1; list && i < n && i < 64; i++) {
            Il2CppObject* p = ListAt(list, i, &n);
            const char* nm = i < n && p ? il2cpp_class_get_name(il2cpp_object_get_class(p)) : nullptr;
            if (nm && !strcmp(nm, "ItemRoundDef")) return true;
        }
    }
    for (Il2CppClass* c = def ? il2cpp_object_get_class(def) : nullptr; c; c = il2cpp_class_get_parent(c)) {
        const char* nm = il2cpp_class_get_name(c);
        if (nm && !strcmp(nm, "ItemRoundDef")) return true;
    }
    return false;
}
static bool MakeRoundCopy(NetItem& n, const Pose& root) {
    if (n.spent || !NA.mSpawnItem || !NA.vrbType || TEST_SWITCH("SPAWNCOPY_OFF")) return false;
    Il2CppObject* def = FindItemDef(n.defHash, 0);
    if (!IsRoundKind(def)) return false;
    Vec3 p = {root.px, root.py, root.pz};
    Quat q = {root.qx, root.qy, root.qz, root.qw};
    void* a[3] = {def, &p, &q};
    Il2CppObject* go = SafeInvoke(NA.mSpawnItem, nullptr, a, "making a round of your friend's kind");
    Il2CppObject* vrb = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
    if (!UAlive(vrb)) {
        if (UAlive(go) && NA.mDestroy) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mDestroy))(go, NA.mDestroy);
        return false;
    }
    n.restored.push_back(il2cpp_gchandle_new(go, false));  // ours: never shared as new
    n.key = vrb;
    n.handle = il2cpp_gchandle_new(vrb, false);
    n.lookalike = false;
    n.following = false;
    MakeFollower(n);
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend's %s couldn't be saved: a real round of its kind is made here instead of a look-alike", NN(n));
    return true;
}

// Build our copy of the friend's item from a snapshot
static bool BuildCopy(NetItem& n, const std::string& json, const Pose& root,
                      const std::vector<std::pair<uint32_t, uint32_t>>& kids) {
    Il2CppObject* key = nullptr;
    void* arr = RestoreItem(json, root, &key);
    n.madeFrom = json;
    n.madeAt = NowSec();
    n.madeWhere = {root.px, root.py, root.pz};
    if (key) {
        n.key = key;
        n.handle = il2cpp_gchandle_new(key, false);
        n.lookalike = false;
        n.following = false;
        std::vector<Il2CppObject*> gos;
        uint32_t cnt = il2cpp_array_length(arr);
        for (uint32_t i = 0; i < cnt; i++) {
            Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(o)) continue;
            n.restored.push_back(il2cpp_gchandle_new(o, false));
            const char* oc = il2cpp_class_get_name(il2cpp_object_get_class(o));
            gos.push_back((oc && !strcmp(oc, "GameObject")) ? o : CallObj0(H.mCompGameObject, o));
        }
        // in it, but items of their own (their own copies are what you see)
        for (auto& k : kids)
            for (Il2CppObject* go : gos) {
                bool taken = go == KeyGo(key) || ObjNameHash(go) != k.second;
                for (auto& h : n.hidden) taken |= il2cpp_gchandle_get_target(h.go) == go;
                if (taken) continue;
                n.hidden.push_back({il2cpp_gchandle_new(go, false), k.first});
                SetActive(go, false);
                break;
            }
        MakeFollower(n);
        Pose keyPose = GoPose(KeyGo(key));
        for (Il2CppObject* go : gos) {  // everything else that came out of the snapshot
            Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
            if (!UAlive(v) || v == key || KeyVrb(v) != v) continue;
            NetItem::Companion c;
            c.h = il2cpp_gchandle_new(v, false);
            c.origKin = GetVrbKinematic(v);
            c.rel = PoseRel(keyPose, GoPose(go));
            SetVrbKinematic(v, true);
            n.companions.push_back(c);
        }
        n.roundsDirty = !n.rounds.empty() || !n.carried.empty();
        return true;
    }
    // 66/67: some rounds can never be saved; their look-alike could never be loaded into a gun
    if (MakeRoundCopy(n, root)) return true;
    // no real copy: a look-alike, so they at least see it
    n.lookalike = true;
    if (Il2CppObject* def = FindItemDef(n.defHash, 0)) {
        n.lookGo = MakeVisualCopy(def);
        if (n.lookGo) {
            n.handle = il2cpp_gchandle_new(n.lookGo, false);
            SetActive(n.lookGo, true);
        }
    }
    return false;
}

// Four of four such moments failed
static bool HandOnCopy(NetItem& n);    // puppet.inc
static void HandsNote(NetItem& n);     // ...where they are, before
static void HandsBack(NetItem& n);     // ...and there again, after
static void ApplyPending(NetItem& n, double now) {
    n.lastReplace = now;
    n.pendingNow = false;
    std::string js;
    js.swap(n.pending);
    uint32_t jh = SnapshotHash(js, n.pendingKids);
    bool have = !n.lookalike && UAlive(n.key);
    if (have && jh == n.lastJsonHash) return;  // same as the copy we have: keep it
    n.lastJsonHash = jh;
    std::vector<NetItem::Mirror> mirror;
    mirror.swap(n.mirror);  // our round models stay: the new copy's own get switched off
    n.ownHidden = false;
    HandsNote(n);
    FreeCopy(n, true);
    BuildCopy(n, js, n.pendingRoot, n.pendingKids);
    n.mirror.swap(mirror);
    HandsBack(n);
    if (n.init) SetCopyShown(n, !n.stored);  // put away: the new copy isn't seen either
}

static void SettleSame();
static void TakeCasing(uint32_t def, Vec3 at, int thrower = -1, uint16_t no = 0);  // fx.inc
static void NoTwin(const NetItem& n, const Taken& was);  // looseloot.inc
static bool ChipAdopt(NetItem& n, Il2CppObject* twin);    // chipr.inc
static const uint32_t kEpochMost = 1u << 30;  // 134: it goes up by one or two each time a thing changes hands
static const size_t kNetMost = 6000;           // 134: shared things at once
// 22: its owner says it's gone, then an older word about it comes from another friend: it stays gone
struct GoneLately { uint32_t epoch; double at; };
static std::unordered_map<uint32_t, GoneLately> g_goneLately;
static void NoteGone(uint32_t id, uint32_t epoch) {
    if (g_goneLately.size() > 2000) g_goneLately.clear();
    g_goneLately[id] = {epoch, NowSec()};
}
static bool WentLately(uint32_t id, uint32_t epoch) {
    auto it = g_goneLately.find(id);
    return it != g_goneLately.end() && epoch <= it->second.epoch && NowSec() - it->second.at < 10.0;
}
static void OnNetSpawn(Rd& r, uint8_t type, uint32_t id, uint32_t epoch) {
    uint32_t defHash = r.u32();
    Pose origin = r.pose(), root = r.pose();
    ItemPlace at;
    at.kind = r.u8();
    at.flags = r.u8();
    at.parent = r.u32();
    at.rel = r.pose();
    uint8_t what = r.u8();
    bool loot = what & 1;
    Vec3 home = {0, 0, 0};
    if (what & 4) home.x = r.f(), home.y = r.f(), home.z = r.f();
    uint32_t enemy = r.u32();
    uint8_t slot = r.u8();
    std::vector<std::pair<uint32_t, uint32_t>> kids(r.u8());
    for (auto& k : kids) k.first = r.u32(), k.second = r.u32();
    std::string json = r.str();
    const bool numbered = (what & 2) && r.o < r.s.size();
    const int thrower = numbered ? r.u8() : -1;
    const uint16_t casing = numbered ? r.u16() : 0;
    if (r.bad || at.kind >= NK_COUNT) return;
    NetItem* n = NetById(id);
    if (n && n->mine && n->leftBy && epoch < n->epoch && defHash == n->defHash) {  // 143: they weren't gone after all, and have it too
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("%s was left here by a friend who is back with it: it stays with whoever holds it (143)", NN(*n));
        To to(g_who);
        SendSmall(NM_CLAIM, n->id, n->epoch);
    }
    if (n && (n->mine || epoch < n->epoch || (epoch == n->epoch && !Of(*n) && TheirNumber() > NumberOf(n->who)))) return;
    if (!n) {
        if (type != NM_SPAWN) return;  // a snapshot for something we don't know (yet): ignore
        if (g_goneIds.count(id)) {  // they grabbed it, and we had put it away already: it stays gone
            To to(g_who);
            SendSmall(NM_GONE, id, kGoneForGood);
            return;
        }
        if (WentLately(id, epoch)) return;
        if (g_net.size() >= kNetMost && !WireOff()) return;
        if (!FairOk(FAIR_SPAWN)) return;
        if (g_net.size() >= kNetMost / 2 && !FromHost() && !FairOff()) {  // nobody takes all the places: half are for the others
            size_t theirs = 0;
            for (auto& o : g_net) theirs += !o.mine && o.who == g_who;
            if (theirs >= kNetMost / 2) return;
        }
        NetItem fresh;
        fresh.id = id;
        fresh.defHash = defHash;
        g_net.push_back(fresh);
        n = &g_net.back();
        if (Il2CppObject* def = FindItemDefQuiet(defHash)) DefName(def, n->name, sizeof(n->name));
        Taken was;
        was.loot = loot, was.def = defHash, was.enemy = enemy, was.slot = slot, was.at = {origin.px, origin.py, origin.pz};
        was.homed = what & 4, was.home = home;
        float sameD = 0;
        NetItem* same = SameTaken(MakerSession(id), id, was, &sameD);  // we've taken it ourselves already?
        // our own copy of the same loot goes away: theirs is the shared one now
        Il2CppObject* twin = nullptr;
        if (enemy && (!same || slot == BL_STORED)) twin = EnemysTwin(enemy, slot, defHash, &was.at);
        float twinD = 0;
        const bool hull = (what & 2) && !TEST_SWITCH("HULLTWIN_OFF");  // 68: theirs lies here already, thrown out by their shot
        if (hull) TakeCasing(defHash, was.at, thrower, casing);
        if (!twin && loot && !hull && !(same && enemy)) twin = FindTwin(defHash, was, origin, &twinD);
        if (loot && !twin && !same && !hull) NoTwin(*n, was);
        // two alike side by side, one of them taken: the nearer one is it
        if (twin && same && !enemy && sameD <= twinD) twin = nullptr;
        if (twin) same = nullptr;
        if (enemy && slot == BL_WORN && !twin && !same && g_lateTwins.size() < 100) g_lateTwins.push_back({enemy, defHash, was.at, NowSec()});
        n->was = was;
        n->loot = loot, n->origin = origin, n->fromEnemy = enemy, n->enemySlot = slot;  // 22: yours one day, and told by you to somebody who comes later: it's their level's too
        n->sameAs = same ? same->id : 0;
        if ((loot || enemy) && g_lootHeard.size() < 4000) g_lootHeard.push_back({MakerSession(id), id, was, twin || same ? -1e9 : NowSec()});
        if (same && MakerOf(id) < MyNumber()) {
            To to(SlotOf(MakerOf(id)));
            SendSmall(NM_SAME, same->id, id);
        }
        if (twin && !ChipAdopt(*n, twin)) {  // 108: a chip in a vending machine's slot stays in it, theirs now
            DestroyWhole(twin);
            NLOG("your friend took %s; your copy of it is now theirs", NN(*n));
        }
        n->kind = at.kind, n->flags = at.flags, n->parent = at.parent, n->target = at.rel;
        n->lastPoseRecv = NowSec();
    }
    n->spent = what & 2;
    n->epoch = epoch;
    n->fromSession = M.inSession, n->who = (uint8_t)g_who;
    n->pending = json;
    n->switchVals.clear();  // it has them all as they are now
    n->pendingKids = kids;
    n->pendingRoot = root;
    n->pendingNow = type == NM_STATE_NOW;
    if (n->lookalike ? !UAlive(n->lookGo) : !UAlive(n->key)) {  // the first one, or ours is gone
        bool first = n->lastReplace < 0;
        ApplyPending(*n, NowSec());
        if (first) NLOG("your friend's %s is here (%s)", NN(*n), n->lookalike ? "look-alike" : "real");
    }
    SettleSame();
}

// An item of yours leaves your hands because the friend took it. 0.49, G1: hand by hand
static bool HandDropOn() { return NA.mHandDrop && !TEST_SWITCH("HANDDROP_OFF"); }
static void PuppetsLeave(uint32_t gun);  // puppet.inc
static Il2CppObject* InteractableVrb(Il2CppObject* in);
static void ForceDropKey(Il2CppObject* key) {
    if (!NA.mForceDrop) return;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* v = g_held[h].vrb;
        if (!UAlive(v) || (v != key && KeyVrb(v) != key)) continue;
        Il2CppObject* ih = HandDropOn() && g_netPlayer && IT.offHoldInteractable ? HandOf(g_netPlayer, h) : nullptr;
        if (UAlive(ih)) {
            Il2CppObject *in = RefAt(ih, IT.offHoldInteractable), *on = !UAlive(in) ? nullptr : in == g_held[h].interactable ? v : InteractableVrb(in);
            if (UAlive(on) && (on == key || KeyVrb(on) == key)) SafeInvoke(NA.mHandDrop, ih, nullptr, "letting go of an item");
            continue;
        }
        if (UAlive(g_held[h].interactable)) SafeInvoke(NA.mForceDrop, g_held[h].interactable, nullptr, "letting go of an item");
    }
}

// Going into a run with what you carry: what a hand holds that is the friend's stays with them: else both would take it along
static void DropFriendsThings() {
    for (int h = 0; h < 2; h++) {
        NetItem* n = UAlive(g_held[h].vrb) ? NetByKey(KeyVrb(g_held[h].vrb)) : nullptr;
        if (n && !n->mine) ForceDropKey(n->key);
    }
}

// An item is the friend's from now on (they took it, or it was theirs all along): it leaves your hand and follows theirs
static bool OutOfGrid(Il2CppObject* v);  // grids.inc
static bool ClipForTheirGun(NetItem& n);  // clips.inc
static bool MagGiven(NetItem& n);         // partmag.inc
static uint32_t MagSeatedIn(uint32_t mag);
static void PalmTakes(NetItem& n, int h);  // magpalm.inc
static void PalmLost(NetItem& n);
static bool PalmTheirs(NetItem& n);
static bool PalmSeated(NetItem& n, int h);
static bool PalmSeatHas(uint32_t id);
static NetItem* PalmMateItem(NetItem& n);
static int PalmKeepHand(uint32_t id);  // ...the hand of yours it waits beside, or -1
static bool AttachGiven(NetItem& n);  // partattach.inc
static bool GripGiven(NetItem& n);  // partgrip.inc
static bool BeltGiven(NetItem& n);  // belts.inc
static void ClipOut(NetItem& n);
static void LoseItem(NetItem& n, uint32_t epoch, const char* why) {
    n.epoch = epoch;
    n.fromSession = M.inSession;
    n.gave = (n.mine && !(n.claimed && FriendsIn() > 1)) || (n.gave && n.who == g_who), n.who = (uint8_t)g_who;
    n.lastSeq = n.lastPartsSeq = 0;
    n.claimed = false;
    if (!n.mine) return;
    NudgeOwner(n.nudge, NowSec());
    ClipOut(n);
    LeaveBlade(n);  // 59: it's in an enemy: from now on it's in there as the friend's
    PalmLost(n);
    bool inHand = n.heldLocal || (UAlive(n.key) && InAHand(KeyVrb(n.key)));
    // 121: a magazine of theirs in a gun that is YOURS and stays yours: only the magazine leaves it, the gun stays in your hand
    NetItem* gunOfYours = TEST_SWITCH("COUPLED_OFF") ? nullptr : HostOf(n);
    if (gunOfYours && gunOfYours->mine && MagOf(n.key) && DetachBody(n.key)) {
        NLOG(why, NN(n));
        NLOG("...it was in your %s: out of it, your hand keeps the gun (121)", NN(*gunOfYours));
        ForceDropKey(n.key);
        if (CompoundOf(gunOfYours->key)) UnfreezeGroup(KeyVrb(gunOfYours->key));
    } else if (inHand && !PalmSeatHas(n.id)) {  // else: in their gun, and still palmed with yours
        NLOG(why, NN(n));
        if (!HostOf(n) || !TEST_SWITCH("GROUPDROP_OFF")) ForceDropKey(HostOf(n) ? KeyVrb(n.key) : n.key);
    }
    if (HandDropOn()) PuppetsLeave(n.id);  // your friend's made hand on it too: before it's held still as their copy
    FreeMirror(n);
    LoseNade(n);
    n.mine = false;
    n.heldLocal = false;
    n.heldHand = -1;
    FreeParts(n);
    n.chambers.clear();
    n.switchVals.clear();
    n.kind = NK_WORLD;  // where it is now, until they say
    n.curKind = NK_WORLD;
    n.parent = n.curParent = 0;
    n.target = n.rel = n.cur = GoPose(KeyGo(n.key));
    // 0.49 (W1): where THEY had it before it was yours doesn't count any more
    static const bool trackOff = TEST_SWITCH("TRACKNEW_OFF");
    if (!trackOff) {
        static int logs = 0;
        if (n.loose.n && LogMore(logs, 20)) NLOG("%s is theirs again: it goes on from here, not from where they last had it, %.2f m away (W1)", NN(n), LooseFar(n.loose.at[n.loose.n - 1], n.cur));
        n.loose = LooseTrack(), n.ride = n.rideWas = 0;
    }
    n.init = true;
    n.stored = false;
    n.pending.clear();
    n.rounds.clear();
    // CARRIEDNEW_OFF: as before
    static const bool carriedOff = TEST_SWITCH("CARRIEDNEW_OFF");
    if (!carriedOff && !n.carried.empty()) {
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("%s is theirs again: what was in it when they last had it is forgotten (W10)", NN(n));
        n.carried.clear();
    }
    n.lastPoseRecv = n.lastReplace = NowSec();
    n.unplaced = NowSec();  // it's in their hand, so it can't be grabbed: KeptByPeer
    if (NetItem* host = HostOf(n)) {  // in a gun: it stays there meanwhile
        n.kind = NK_ITEM;
        n.parent = host->id;
        n.curKind = 255;
        n.target = PoseRel(GoPose(KeyGo(host->key)), n.cur);
    } else if (NetItem* gun = NetById(MagSeatedIn(n.id))) {  // 121: it's in their gun, and moves with it before they say so
        if (!gun->mine && UAlive(gun->key)) n.kind = n.curKind = NK_ITEM, n.parent = n.curParent = gun->id, n.target = n.rel = PoseRel(GoPose(KeyGo(gun->key)), n.cur);
    }
    MakeFollower(n);
    SetGrabbable(n, false);  // at once, not later this frame: your grip may still be closed
    // Put into a storage or a bag before they had answered: out of it, now
    OutOfGrid(n.key);
    if (BladeTakeOn()) FriendBladesFrame(NowSec());  // 59: let through the enemy it's in at once, not after the next physics step
}

// The joiner's one of two that are the same goes, whoever has it by now, with the magazines that were in it when it was taken
static void DropSame(uint32_t id) {
    if (FriendsIn() > 1) g_goneIds.insert(id);  // 22: a third one's older word about it may still come
    std::vector<uint32_t> ids = {id};
    for (auto& c : g_net)
        if (c.cameIn == id) ids.push_back(c.id);
    for (uint32_t i : ids) {
        NetItem* n = NetById(i);
        if (!n) continue;
        if (n->mine) {
            ForceDropKey(n->key);
            SendSmall(NM_GONE, i, n->epoch);
            n->mine = false;  // so that the object goes too
        }
        RemoveNet(i, true);
    }
}
static void SettleSame() {  // what they said is the same (theirs has the higher number), as far as their item is here
    for (size_t i = 0; i < g_sameSaid.size();) {
        const SamePair p = g_sameSaid[i];
        Who who(SlotOf(MakerOf(p.theirs)));
        const uint32_t theirs = p.theirs, ours = p.ours;
        NetItem *t = NetById(theirs), *o = NetById(ours);
        if (!t && p.session == M.inSession) {
            i++;
            continue;
        }
        g_sameSaid.erase(g_sameSaid.begin() + i);
        if (p.session != M.inSession) continue;  // another game of theirs: its numbers mean other things
        if (!o || t->sameAs != ours) {
            NLOG("your friend's game takes %s for one of yours; it's another one here", NN(*t));
            continue;
        }
        NLOG("you both took %s: yours counts", NN(*o));
        SendSmall(NM_SAME, theirs, ours);  // to everybody: a third one may have it by now
        g_sameDone.push_back(p);
        DropSame(theirs);
    }
}
static void OnSame(uint32_t theirs, uint32_t ours) {  // the one that goes, the one that counts
    if (MadeHere(ours)) {
        if (g_sameSaid.size() < 256) g_sameSaid.push_back({theirs, ours, M.inSession});
        SettleSame();
    } else if (NetItem* n = NetById(theirs)) {
        if (MadeHere(theirs)) NLOG("you both took %s: your friend's counts, yours is gone", NN(*n));
        DropSame(theirs);
    }
}

// Messages about a place we aren't in (yet): the friend is a little ahead of us
static PerFriend<std::vector<std::string>> g_earlyOf;
#define g_early g_earlyOf[g_who]
static PerFriend<uint32_t> g_earlyLevelOf;
#define g_earlyLevel g_earlyLevelOf[g_who]
static PerFriend<size_t> g_earlyBytesOf;
#define g_earlyBytes g_earlyBytesOf[g_who]

static void ClearEarly() {
    g_early.clear();
    g_earlyBytes = 0;
}

static void EconomyMessage(const std::string& msg);  // economy.inc
static void OnVendoMsg(Rd& r, uint8_t type, uint32_t rev);  // vendo.inc
static void OnVendoScroll(Rd& r);                           // vendo.inc
static void OnWoundMsg(Rd& r);                              // wounds.inc
static void OnSosigSetupMsg(Rd& r);  // spawns.inc
static void OnPodGrid(Rd& r, const std::string& msg, uint32_t bag);  // grids.inc
static void OnBagOpen(Rd& r, NetItem& n);                    // bags.inc
static void OnSandboxList(Rd& r, uint32_t seq, uint32_t first);                            // below
static void OnSandboxLack(Rd& r, uint32_t seq);
static void OnTubeMsg(Rd& r);                                // tubes.inc
static void OnLoadMsg(Rd& r, NetItem* n, uint32_t id);       // loading.inc
static void OnPartnerAsk(Rd& r, NetItem* n, uint32_t id, uint32_t epoch);  // partner.inc
static void OnPartnerAnswer(Rd& r);
static void LoadingFrame(double now);
static void PinsFrame(double now);  // grenades.inc
static void OnPin(Rd& r, NetItem* n, uint32_t id);
static void OnShopMsg(Rd& r);                                // stores.inc

static void VoidItem(uint32_t id);                           // grids.inc
static void OnRelayMsg(Rd& r);  // relays.inc
static void OnMaprMsg(Rd& r);  // mapr.inc
static void OnMenuMsg(Rd& r);   // menus.inc
static void OnChiprMsg(Rd& r);  // chipr.inc
static bool ChipInSlot(uint32_t id);  // chipr.inc
static void OnLooseLoot(Rd& r, uint32_t flags);  // looseloot.inc
static void OnSosigArms(const std::string& msg);
static void OnSosigActs(const std::string& msg);  // sosigacts.inc
static void OnPlayerWounds(const std::string& msg);  // playerwounds.inc
static void OnWoundPack(const std::string& msg);  // wounds.inc
static void OnPlaceMsg(const std::string& msg);  // vendo.inc
static void OnPuppetMsg(const std::string& msg);  // puppet.inc
static void OnGripBits(const std::string& msg);   // gamegrip.inc
static void OnBubbles(const std::string& msg);    // bubbles.inc
static void OnCorpseMsg(const std::string& msg);  // corpse.inc
static void OnSlotMsg(const std::string& msg);  // slots.inc
static void OnLeaksMsg(const std::string& msg);  // leaks.inc
static void OnHostSetMsg(const std::string& msg);  // hostset.inc
static void OnNameMsg(const std::string& msg);  // lobby.inc
static void OnWhereMsg(const std::string& msg);  // wristlobby.inc
static void OnPvpMsg(const std::string& msg);  // pvp.inc
static void OnGiftMsg(const std::string& msg);  // gifts.inc
static void OnBuildMsg(const std::string& msg);  // lobby.inc
static void OnFriendMsg(const std::string& msg);  // friends.inc
static void ReadMessage(const std::string& msg) {
    if (!msg.empty() && (uint8_t)msg[0] == 70) return OnNameMsg(msg);  // 128: what the other player is called
    if (!msg.empty() && (uint8_t)msg[0] == 64) return OnFriendMsg(msg);  // 170: becoming friends
    if (!msg.empty() && (uint8_t)msg[0] == 65) return OnCorpseMsg(msg);  // 167: the body of who died
    if (!msg.empty() && (uint8_t)msg[0] == 67) return OnLeaksMsg(msg);  // 176: nanites on machines, the gate at the end
    if (!msg.empty() && (uint8_t)msg[0] == 66) return OnSlotMsg(msg);  // 134: a thing into a pocket of yours
    if (!msg.empty() && (uint8_t)msg[0] == 63) return OnBubbles(msg);  // 168: the bubbles of what they wear
    if (!msg.empty() && (uint8_t)msg[0] == 62) return OnGripBits(msg);  // which grips of their gun can be taken now
    if (!msg.empty() && ((uint8_t)msg[0] == 58 || (uint8_t)msg[0] == 59)) return OnPuppetMsg(msg);  // the friend's hand as a real one, puppet.inc
    if (!msg.empty() && (uint8_t)msg[0] == 61) return OnBuildMsg(msg);  // which version of the game they have, lobby.inc
    if (!msg.empty() && (uint8_t)msg[0] == 60) return OnGiftMsg(msg);  // which present a box is, gifts.inc
    if (!msg.empty() && (uint8_t)msg[0] == 78) return OnPvpMsg(msg);  // 17: players hurting each other
    if (!msg.empty() && (uint8_t)msg[0] == 76) return OnWhereMsg(msg);  // 139: where the other player is, in words
    if (!msg.empty() && (uint8_t)msg[0] == 72) return OnHostSetMsg(msg);  // 134: may guests use the host's storage and money, hostset.inc
    if (!msg.empty() && (uint8_t)msg[0] == 45) return OnSosigArms(msg);  // S1: weapons out of enemies' hands, sosigguns.inc
    if (!msg.empty() && (uint8_t)msg[0] == 56) return OnPlaceMsg(msg);  // who was here first; a vending machine's whole screen: vendo.inc
    if (!msg.empty() && (uint8_t)msg[0] == 57) return OnWoundPack(msg);  // wounds.inc
    if (!msg.empty() && (uint8_t)msg[0] == 74) return OnPlayerWounds(msg);  // what hurt your friend: playerwounds.inc
    if (!msg.empty() && (uint8_t)msg[0] == 46) return OnSosigActs(msg);  // S2: what enemies feel, say and reload
    if (!msg.empty() && (uint8_t)msg[0] == 43) { Rd r(msg); r.u8(); if (msg.size() >= 13) OnMaprMsg(r); return; }  // 15: the map's catch-up
    if (!msg.empty() && (uint8_t)msg[0] == 44) { Rd r(msg); r.u8(), r.u32(), r.u32(), r.u32(); if (!r.bad) OnChiprMsg(r); return; }  // 93: chip slots, chipr.inc
    if (!msg.empty() && (uint8_t)msg[0] == 41) { Rd r(msg); r.u8(), r.u32(), r.u32(), r.u32(); if (!r.bad) OnMenuMsg(r); return; }  // 94-96: the Hub's menus, menus.inc
    if (!msg.empty() && (uint8_t)msg[0] == 42) {  // 44: relay boxes; carries its own level
        Rd r(msg);
        r.u8(), r.u32(), r.u32(), r.u32();
        if (!r.bad) OnRelayMsg(r);
        return;
    }
    if (!msg.empty() && (uint8_t)msg[0] >= 32) {  // the shared economy: about the save, not a place
        EconomyMessage(msg);
        return;
    }
    Rd r(msg);
    uint8_t type = r.u8();
    uint32_t id = r.u32(), epoch = r.u32(), level = r.u32();
    if (r.bad) return;
    if (type == NM_SOSIG) {
        OnSosigSetupMsg(r);
        return;
    }
    if (type == NM_WOUND) {  // about an enemy: carries its own level, and needs no shared items
        OnWoundMsg(r);
        return;
    }
    if (!NA.ok || level != g_netLevel) {
        if (NA.tried && !NA.ok) return;
        if (level != g_earlyLevel) ClearEarly();
        g_earlyLevel = level;
        if (g_early.size() < 5000 && g_earlyBytes < (16u << 20)) {
            g_early.push_back(msg);
            g_earlyBytes += msg.size();
        }
        return;
    }
    if (epoch > kEpochMost && (type <= NM_CLAIM || type == NM_STATE_NOW || type == NM_KEEP) && !WireOff()) return;  // 134: nobody could ever take it again
    NetItem* n = NetById(id);
    switch (type) {
        case NM_SPAWN:
        case NM_STATE:
        case NM_STATE_NOW:
            OnNetSpawn(r, type, id, epoch);
            break;
        case NM_CLAIM: {
            if (!n && g_goneIds.count(id)) {
                To to(g_who);
                SendSmall(NM_GONE, id, kGoneForGood);
            }
            if (n && n->mine && epoch < n->epoch) {  // said again: the no was lost
                To to(g_who);
                SendSmall(NM_KEEP, n->id, n->epoch), n->bagTold = -1;
            }
            if (!n || epoch < n->epoch) return;
            // The lower player number's grab counts
            if (n->mine && n->claimed && epoch == n->epoch && FriendsIn() > 1) {
                if (MineCounts()) return;
                LoseItem(*n, epoch, "you and another friend took %s at once: theirs counts");
                return;
            }
            // Nobody takes what the other holds or wears
            if (n->mine && ((KeptHere(*n) && !ClipForTheirGun(*n) && !MagGiven(*n) && !AttachGiven(*n) && !GripGiven(*n) && !(epoch > n->epoch && BeltGiven(*n))) || NadeGoingOff(*n) || VendoKeepsMine(*n))) {
                n->epoch = epoch + 1;
                SendSmall(NM_KEEP, n->id, n->epoch);
                n->bagTold = -1;  // they may have opened or shut theirs
                n->lastJsonHash = n->roundsHash = 0;  // their copy may have changed meanwhile: all of it again
                SendSpawnOrState(*n, NM_STATE_NOW, nullptr);
                NLOG("your friend reached for %s while you had it: you keep it", NN(*n));
                return;
            }
            // The higher claim wins, of two alike the lower player number's: the same in every game
            if (epoch == n->epoch && (n->mine ? MineCounts() : !Of(*n) && NumberOf(n->who) < TheirNumber())) return;
            if (n->mine) LastRounds(*n, epoch);
            LoseItem(*n, epoch, "your friend took %s from you");
            if (n->gave || FriendsIn() < 2) {  // only whoever had it says yes
                To to(g_who);
                SendSmall(NM_YES, id, epoch);
            }
            break;
        }
        case NM_YES:
            if (n && epoch == n->epoch) {
                static int logs = 0;
                if (n->claimed) TripSeen(NowSec() - n->claimedAt);
                if (n->claimed && LogMore(logs, 30)) LOG("your friend's game agreed that %s is yours after %.0f ms (120)", NN(*n), (NowSec() - n->claimedAt) * 1000);
                n->claimed = false;
            }
            break;
        case NM_KEEP:
            if (!n || epoch < n->epoch) break;
            if (epoch == n->epoch && (n->mine ? MineCounts() : !TheirsBefore(n->who))) break;  // 22: two who both kept it: the lower number
            LoseItem(*n, epoch, "your friend had %s already: it stays with them"), n->gave = false;
            break;
        case NM_SAME:
            OnSame(id, epoch);
            break;
        case NM_FUZE:
            if (n && (n->mine || epoch >= n->epoch)) OnFuze(r, *n);
            break;
        case NM_PIN:
            OnPin(r, n, id);
            break;
        case NM_SETOFF:
            if (n && n->mine) OnSetOff(*n);
            break;
        case NM_BOOM:  // even if you've just taken it: it went off before they heard
            if (n) OnBoom(r, *n);
            break;
        case NM_GONE:
            if (FriendsIn() > 1 && epoch != kGoneForGood) NoteGone(id, epoch);
            if (n && !n->mine && epoch >= n->epoch) CapsuleGone(*n, r.u8()), BagGone(id), RemoveNet(id, true);
            else if (n && n->claimed && epoch == kGoneForGood) VoidItem(id);
            break;
        case NM_BAG:
            if (n && Theirs(*n) && epoch >= n->epoch) OnBagOpen(r, *n);
            break;
        case NM_USED:
            if (n && n->mine && !n->heldLocal && UAlive(n->key)) {
                NLOG("your friend recycled %s", NN(*n));
                DestroyWhole(n->key);
            }
            break;
        case NM_ROUNDS:
            if (n && Theirs(*n) && epoch >= n->epoch) OnRounds(r, *n);
            else if (n && n->mine && epoch == n->epoch && n->printed && NowSec() - n->claimSaid < 2 && LastRoundsOn()) {  // LastRounds
                const uint32_t had = RoundsPrint(*n);
                if (had != n->tookPrint) break;
                n->printed = false;
                OnRounds(r, *n), ApplyRounds(*n);
                static int logs = 0;
                if (RoundsPrint(*n) != had && LogMore(logs, 20)) NLOG("%s changed in the moment you took it: what your friend had in it last counts (120)", NN(*n));
            }
            break;
        case NM_VENDO:
        case NM_VENDO_OPEN:
            OnVendoMsg(r, type, epoch);
            break;
        case NM_VSCROLL:
            OnVendoScroll(r);
            break;
        case NM_TUBE:
            OnTubeMsg(r);
            break;
        case NM_GRID:
            OnPodGrid(r, msg, id);
            break;
        case NM_LIST:
            OnSandboxList(r, epoch, id);
            break;
        case NM_LOOSE:
            OnLooseLoot(r, epoch);
            break;
        case NM_LACK:
            OnSandboxLack(r, epoch);
            break;
        case NM_SWITCH:
            if (n && Theirs(*n) && epoch >= n->epoch) OnSwitches(r, *n);
            else if (n && n->mine && epoch == n->epoch) OnLockAsked(r, *n);
            break;
        case NM_SHOP:
            OnShopMsg(r);
            break;
        case NM_LOAD:
            OnLoadMsg(r, n, id);
            break;
        case NM_PLEASE:
            OnPartnerAsk(r, n, id, epoch);
            break;
        case NM_ANSWER:
            OnPartnerAnswer(r);
            break;
        case NM_WANT: {
            To to(g_who);
            if (!n) {
                bool ours = g_goneIds.count(id) != 0;
                SendSmall(NM_GONE, id, kGoneForGood);
                if (!ours) g_goneIds.erase(id);  // only what we put away ourselves is remembered
            }
            else if (n->mine && UAlive(n->key) && NowSec() - n->lastSnapshot > 0.5) {
                n->roundsHash = 0;
                SendSpawnOrState(*n, NM_SPAWN, nullptr);
            }
            break;
        }
    }
}

// ==== hands ====

static Il2CppObject* HandOf(Il2CppObject* player, int h) {
    Il2CppObject* ih = player ? ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(G.mGetInteractionHand))(
                                    player, h, G.mGetInteractionHand)
                              : nullptr;
    return Alive(ih) ? ih : nullptr;
}
static Il2CppObject* InteractableVrb(Il2CppObject* in) {  // the body an interactable is on (a group's: its root)
    if (!UAlive(in)) return nullptr;
    Il2CppObject* v = *(Il2CppObject**)((char*)in + NA.offInteractableVrb);
    if (UAlive(v)) return v;
    Il2CppObject* go = IT.compoundType ? CallObj0(H.mCompGameObject, in) : nullptr;
    Il2CppObject* c = UAlive(go) ? GetComponent(go, IT.compoundType) : nullptr;
    v = UAlive(c) ? *(Il2CppObject**)((char*)c + NA.offCompoundRoot) : nullptr;
    return UAlive(v) ? v : nullptr;
}
// What a hand is on: the body itself
static Il2CppObject* HandPart(Il2CppObject* ih, int h, Il2CppObject** interactable) {
    *interactable = nullptr;
    if (!NA.ok || !UAlive(ih) || !IT.offHoldInteractable) return nullptr;
    Il2CppObject* in = *(Il2CppObject**)((char*)ih + IT.offHoldInteractable);
    if (!UAlive(in)) return nullptr;
    *interactable = in;
    if (PartnerHas(in)) return nullptr;  // 120: a part of the gun the friend holds: nothing is taken by that
    Il2CppObject* gp = NA.offGrabPoint && NA.offGpParents ? *(Il2CppObject**)((char*)ih + NA.offGrabPoint) : nullptr;
    struct Last { Pin in, gp, v; };
    static Last last[2];
    Last& l = last[h];
    if (l.in == in && l.gp == gp && UAlive(l.v)) return l.v;
    Il2CppObject *v = nullptr, *whole = InteractableVrb(in);
    if (UAlive(gp)) {
        Il2CppObject* list = *(Il2CppObject**)((char*)gp + NA.offGpParents);
        int size = 0;
        ListAt(list, 0, &size);
        for (int i = 0; i < size && !v; i++) {
            Il2CppObject* p = ListAt(list, i, &size);
            Il2CppObject* go = UAlive(p) ? CallObj0(H.mCompGameObject, p) : nullptr;
            if (!UAlive(go) || (IT.compoundType && UAlive(GetComponent(go, IT.compoundType)))) continue;
            Il2CppObject* pv = *(Il2CppObject**)((char*)p + NA.offInteractableVrb);
            if (UAlive(pv) && (!whole || KeyVrb(pv) == KeyVrb(whole))) v = pv;
        }
    }
    if (!v) v = whole;
    l.in = in, l.gp = gp, l.v = v;
    return v;
}

static bool StoredIn(Il2CppObject* key, Il2CppObject** storage, Il2CppObject** by);

// Everything of the friend's that's joined to what you hold becomes yours, not only the one your hand is on
static void JoinToBunch(Il2CppObject* v) {
    Il2CppObject* bunch = BunchOf(v);
    for (int h = 0; h < 2 && bunch && NA.mAffix && NA.mAffixUpdate; h++) {
        Il2CppObject* mine = g_held[h].vrb;
        if (!UAlive(mine) || mine == v || BunchOf(mine) != bunch || KeyVrb(mine) == KeyVrb(v)) continue;
        bool now = false, ease = true;
        void* a[2] = {mine, &now};
        SafeInvoke(NA.mAffix, v, a, "joining a round to the bunch in your hand");
        SafeInvoke(NA.mAffixUpdate, v, nullptr, "joining a round to the bunch in your hand");
        void* b[1] = {&ease};
        if (NA.mBunchAlign) SafeInvoke(NA.mBunchAlign, bunch, b, "laying a bunch in your hand");
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("a round of the bunch in your hand had come loose from it: %s (99)", KeyVrb(mine) == KeyVrb(v) ? "joined again" : "it can't be joined");
        return;
    }
}
static bool KeptByPeer(const NetItem& n);
static void TakeJoined() {
    NoteHandBunch();
    std::vector<uint32_t> ids;
    for (auto& n : g_net)
        if (JoinedToHeld(n)) ids.push_back(n.id);
    if (ids.empty()) return;
    std::vector<Il2CppObject*> roots;
    for (uint32_t id : ids) {
        NetItem* n = NetById(id);
        if (!n || n->mine) continue;
        // 121: a magazine in the friend's hand that your gun took in by itself: theirs
        NetItem* gun = !TEST_SWITCH("COUPLED_OFF") && KeptByPeer(*n) && MagOf(n->key) ? HostOf(*n) : nullptr;
        if (gun && gun->mine && !(MagOf(gun->key) && PalmMateItem(*n)) && DetachBody(n->key)) {  // [R] palmed with a magazine of yours: that's no gun, and it stays in theirs, below
            NLOG("your %s took in the magazine in your friend's hand: out again, it's theirs (121)", NN(*gun));
            UnfreezeGroup(KeyVrb(gun->key));
            continue;
        }
        if (PalmSeated(*n, -1) || PalmTheirs(*n)) continue;
        NLOG("you took %s (it's joined to what you hold)", NN(*n));
        PalmTakes(*n, -1);
        MakeMine(id);
        n = NetById(id);
        if (n && UAlive(n->key)) JoinToBunch(n->key);
        Il2CppObject* r = n && UAlive(n->key) ? KeyVrb(n->key) : nullptr;
        bool have = !r;
        for (Il2CppObject* o : roots) have |= o == r;
        if (!have) roots.push_back(r);
    }
    for (Il2CppObject* r : roots) UnfreezeGroup(r);
}

// What your hands took since the last frame: if it's your friend's, it becomes yours; if it isn't shared yet, it is now
static double g_playerSince = 0;
static bool JustArrived(double within) { return NowSec() - g_playerSince < within && !TEST_SWITCH("BROUGHT_OFF"); }
static void WatchArrival(Il2CppObject* player) {
    static Pin who;
    Il2CppObject* go = CallObj0(H.mCompGameObject, player);
    if (who == player && (!UAlive(go) || GoActive(go))) return;
    who = player, g_playerSince = NowSec();
}
// 0.65 In the game a gun and what is seated in it are one group
static NetItem* SeatedInLying(const NetItem& n) {  // the friend's gun this one is seated in, if no hand has that; or null
    if (!PieceOn("SEATEDGRAB_OFF") || n.mine || n.kind != NK_ITEM || !ComesAndGoes(n.key) || (MagOf(n.key) && !(n.flags & NF_LOCKED)) || KeptByPeer(n)) return nullptr;
    NetItem* g = NetById(n.parent);
    for (int i = 0; i < 4 && g && !g->mine && g->kind == NK_ITEM; i++) g = NetById(g->parent);
    return g && !g->mine && !g->lookalike && g->kind == NK_WORLD && UAlive(g->key) ? g : nullptr;
}
static bool GunInstead(int hand, NetItem& mag, NetItem& gun);  // partgrip.inc
static NetItem* PalmMateItem(NetItem& n);  // magpalm.inc
static bool GunInTheirHand(const NetItem& gun);
static void MagMeetAgain(uint32_t id, uint32_t gun);
// That looked like any other grab, so it was claimed without asking the gun it sits in, and their game said no every time
static bool PalmPolled(NetItem& n, int h) {
    if (!PieceOn("PALMPOLL_OFF") || !PalmMateItem(n)) return false;
    if (PalmSeated(n, h) || PalmTheirs(n)) return true;
    const uint32_t id = n.id, gun = n.kind == NK_ITEM ? n.parent : 0;
    NetItem* g = gun ? NetById(gun) : nullptr;
    const bool theirs = g && GunInTheirHand(*g);
    PalmTakes(n, h);
    MakeMine(id);
    if (theirs) MagMeetAgain(id, gun);
    return false;
}
static void PollGrabs(Il2CppObject* player) {
    if (!NetOn() || !player || !IT.offHoldInteractable) return;
    WatchArrival(player);
    struct Hover { Pin v; Pose at; bool put; };
    static Hover hover[2];
    static Pin held[2];
    for (int h = 0; h < 2; h++) {
        Il2CppObject* ih = HandOf(player, h);
        Il2CppObject* in = nullptr;
        Il2CppObject* v = HandPart(ih, h, &in);
        if (v != held[h]) {
            held[h] = v;
            if (UAlive(v)) {
                const Hover* before = nullptr;
                for (int k = 0; k < 2 && !before; k++)
                    if (hover[k].v && hover[k].v == KeyVrb(v)) before = &hover[k];
                NetItem* n = NetByKey(v);
                if (!n) n = NetByKey(KeyVrb(v));
                NetItem* gun = n && !n->lookalike && MagOf(n->key) ? SeatedInLying(*n) : nullptr;
                if (gun && GunInstead(h, *n, *gun)) {
                    Il2CppObject* now = nullptr;
                    held[h] = HandPart(ih, h, &now), in = now;
                } else if (n && !n->mine && !n->lookalike) {
                    const uint32_t id = n->id;
                    if (PalmPolled(*n, h)) {
                        Il2CppObject* now = nullptr;
                        held[h] = HandPart(ih, h, &now), in = now;
                    } else {
                        n = NetById(id);
                        if (n) NLOG("you took %s", NN(*n));
                        if (n && !n->mine) MakeMine(id);
                        if (UAlive(v) && CompoundOf(v)) UnfreezeGroup(KeyVrb(v));
                    }
                } else if (!n && UAlive(KeyStorable(KeyVrb(v)))) {  // else: a lever, a door handle...
                    Pose now = ReadPose(KeyTransform(v));
                    NetRegister(v, (before && before->put) || (!before && JustArrived(3.0)) ? nullptr : before ? &before->at : &now, "picked up");
                }
            }
        }
        Il2CppObject* over = IT.offHover && UAlive(ih) ? *(Il2CppObject**)((char*)ih + IT.offHover) : nullptr;
        Il2CppObject* ov = over && over != in ? KeyVrb(InteractableVrb(over)) : nullptr;
        Il2CppObject* t = UAlive(ov) ? KeyTransform(ov) : nullptr;
        Il2CppObject *storage, *by;
        if (UAlive(t)) hover[h].v = ov, hover[h].at = ReadPose(t), hover[h].put = StoredIn(ov, &storage, &by);
        else if (over != in) hover[h].v = nullptr;
    }
}

// ==== where things are ====

// Pockets whose contents are drawn on another one: which pocket shows what that one holds
static std::unordered_map<Il2CppObject*, Il2CppObject*> g_pocketView;
static std::vector<GcHandle> g_pocketPins;
static void ForgetPockets() {
    for (GcHandle h : g_pocketPins) il2cpp_gchandle_free(h);
    g_pocketPins.clear();
    g_pocketView.clear();
}

// The storage an item (or the group it leads) is put away in, and the Storable that says so
static bool StoredIn(Il2CppObject* key, Il2CppObject** storage, Il2CppObject** by) {
    *storage = *by = nullptr;
    auto look = [&](Il2CppObject* st) {
        if (!UAlive(st) || !IT.mInStorage || !((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(IT.mInStorage))(st, IT.mInStorage))
            return false;
        *by = st;
        *storage = NA.offInStorage ? *(Il2CppObject**)((char*)st + NA.offInStorage) : nullptr;
        return true;
    };
    if (look(KeyStorable(key))) return true;
    Il2CppObject* c = *(Il2CppObject**)((char*)key + NA.offVrbParent);  // a gun with its magazine: the group's
    return UAlive(c) && NA.offCompStorable && look(*(Il2CppObject**)((char*)c + NA.offCompStorable));
}

// Where a pocketed item is seen (the game switches the item off and draws a stand-in there)
static bool PocketPose(Il2CppObject* storage, Il2CppObject* st, Pose* out) {
    const char* c = storage ? il2cpp_class_get_name(il2cpp_object_get_class(storage)) : nullptr;
    if (!c || strcmp(c, "Pocket") || !NA.offPocketProxy || !UAlive(storage)) return false;
    auto it = g_pocketView.find(storage);
    Il2CppObject* p = it != g_pocketView.end() && UAlive(it->second) ? it->second : storage;
    if (NA.offPocketShow && !*(bool*)((char*)p + NA.offPocketShow)) return false;
    Il2CppObject* proxy = *(Il2CppObject**)((char*)p + NA.offPocketProxy);
    if (!UAlive(proxy)) return false;
    Pose pp = GoPose(proxy);
    Il2CppObject* lp = NA.offPocketOrigin ? *(Il2CppObject**)((char*)st + NA.offPocketOrigin) : nullptr;
    if (lp) {  // a LocalPoint: position at 0x10, rotation at 0x1c
        Pose o;
        memcpy(&o.px, (char*)lp + 0x10, 12);
        memcpy(&o.qx, (char*)lp + 0x1c, 16);
        if (SanePose(&o)) pp = PoseMul(pp, PoseRel(o, kNoPose));
    }
    *out = pp;
    return true;
}
static bool OnThePlayer(Il2CppObject* storage) {
    if (!NA.mIsPlayerStorage) return true;
    // asked for each thing you wear 50 times a second
    struct Known { Pin storage; double at; bool on; };
    static Known known[64];
    Known& k = known[HintSlot((uint64_t)(uintptr_t)storage) & 63];
    const double now = NowSec();
    if (k.storage == storage && now - k.at < 0.1) return k.on;
    void* a[1] = {storage};
    k.storage = storage, k.at = now;
    return k.on = BoxedTrue(SafeInvoke(NA.mIsPlayerStorage, nullptr, a, "looking at a pocket"));
}

static int StuckInWho(uint32_t id);  // pvp.inc
static bool BeltPocket(Il2CppObject* storage, bool fresh);  // belts.inc
static bool BeltOpen(const NetItem& n);
static const uint32_t kBodyOf = 0x51AB0000u;  // KeptByPeer
static bool StuckOn(uint8_t kind, uint32_t parent);
// 0.72 What's on a belt or a rig hung from the friend's head, turned only as they face
static const uint32_t kGearOn = 0x51AC0000u;
static const float kGearRound = 1.3f, kGearHips = -0.55f;
static bool GearOnBody() { return PieceOn("GEARBODY_OFF"); }
static float GearRest(int part) { return -0.4f * (3 - part); }
static Pose GearRound(Pose p) { p.pz *= kGearRound; return p; }
static int PocketPart(Il2CppObject* storage);  // bubbles.inc
static uint32_t GearPart(float y) { return kGearOn | (y < kGearHips ? 1u : 2u); }
static bool GearOf(uint32_t parent, int* part) { *part = (int)(parent & 0xff); return (parent & 0xffffff00u) == kGearOn && *part >= 1 && *part <= 2; }
static ItemPlace GearPlace(uint8_t flags, Pose rel, int part = 0) {  // rel: seen from your head. part: what its rig hangs on, if that's known
    if (!GearOnBody()) return {NK_BODY, flags, 0, rel};
    const uint32_t on = part ? kGearOn | (uint32_t)part : GearPart(rel.py);
    rel = GearRound(rel), rel.py -= GearRest((int)(on & 0xff));
    return {NK_BODY, flags, on, rel};
}
static Pose GearBase(int part) {  // g_who's, as drawn just now
    const Pose head = BodyFrame(g_smooth[0]);
    Il2CppObject* b = Alive(g_dog.go) && g_dog.visible ? g_dog.skelBones[part] : nullptr;
    if (!Alive(b)) return PoseMul(head, {0, GearRest(part), 0, 0, 0, 0, 1});
    const Vec3 at = GetPos(b), up = QRot(GetRot(b), {0, 1, 0});
    // : in a new place the drawn body can still be falling, or lie where the last floor was, for some pictures
    if (const Pose there = PoseMul(head, {0, GearRest(part), 0, 0, 0, 0, 1}); Dist2(at, {there.px, there.py, there.pz}) > 0.9f * 0.9f && PieceOn("GEARFAR_OFF")) return there;
    const Quat q = QMul(QFromTo({0, 1, 0}, up), {head.qx, head.qy, head.qz, head.qw});
    return {at.x, at.y, at.z, q.x, q.y, q.z, q.w};
}
static bool SlingPose(Il2CppObject* storage, Il2CppObject* st, Pose* out);  // bubbles.inc
static bool LargePose(Il2CppObject* storage, Il2CppObject* st, Pose* out);
static ItemPlace PlaceOf(NetItem& n) {
    Pose w = GoPose(KeyGo(n.key));
    if (NetItem* host = HostOf(n)) {
        uint8_t fl = 0;
        Il2CppObject* mag = MagOf(n.key);
        Il2CppObject* well = mag && NA.offMagWell ? *(Il2CppObject**)((char*)mag + NA.offMagWell) : nullptr;
        if (!NA.offWellLocked || (UAlive(well) && *(bool*)((char*)well + NA.offWellLocked))) fl = NF_LOCKED;
        return {NK_ITEM, fl, host->id, PoseRel(GoPose(KeyGo(host->key)), w)};
    }
    if (n.heldLocal && n.heldHand >= 0 && g_netPlayer) {
        int h = n.heldHand;
        return {(uint8_t)(h ? NK_RIGHT : NK_LEFT), 0, 0, DrawnInHand(h, GoTr(KeyGo(n.key)))};
    }
    if (const int h = PalmKeepHand(n.id); h >= 0 && g_netPlayer) return {(uint8_t)(h ? NK_RIGHT : NK_LEFT), 0, 0, DrawnInHand(h, GoTr(KeyGo(n.key)))};
    Il2CppObject *storage, *by;
    if (StoredIn(n.key, &storage, &by)) {
        Pose seen;
        const bool slung = SlingPose(storage, by, &seen);  // 168: on the back, which the game shows nobody
        if (!slung && !PocketPose(storage, by, &seen)) return {NK_HIDDEN, 0, 0, kNoPose};
        // 99: a bunch is put away as one thing, and lines up neatly around the middle of it
        static const bool poseOff = TEST_SWITCH("BUNCHPOSE_OFF");
        Il2CppObject* whole = CallObj0(H.mCompGameObject, by);
        if (!poseOff && UAlive(whole) && whole != KeyGo(n.key)) {
            Pose in = PoseRel(GoPose(whole), w);
            if (SanePose(&in)) seen = PoseMul(seen, in);
            if (n.wholeShown != by && InBundle(n.key))
                LOG("your bunch with %s is in a pocket: your friend sees it lined up as you do, its first round %.0f mm from the middle (99)", NN(n), 1000.0 * sqrt(in.px * in.px + in.py * in.py + in.pz * in.pz));
            n.wholeShown = by;
        }
        if (!g_netPlayer || !U.mPlayerHead || !OnThePlayer(storage)) return {NK_WORLD, 0, 0, seen};  // a rack, a shelf
        const bool across = !slung && LargePose(storage, by, &seen);  // a gun in a rig's large pocket: across the body
        const uint8_t may = (!slung || PieceOn("SLOTSHARE_OFF")) && BeltPocket(storage, false) ? NF_TAKE | (slung || across ? NF_SLUNG : 0) : 0;
        return GearPlace(may, PoseRel(BodyFrame(ReadPose(CallObj0(U.mPlayerHead, g_netPlayer))), seen), slung || across ? 0 : PocketPart(storage));
    }
    if (const int in = StuckInWho(n.id); in > 0) {
        Who who(in);
        return {NK_BODY, 0, kBodyOf | (uint32_t)TheirNumber(), PoseRel(BodyFrame(g_smooth[0]), w)};
    }
    return {NK_WORLD, 0, 0, w};
}

#pragma pack(push, 1)
struct NetPoseEntry {
    uint32_t id, epoch, parent;
    uint8_t kind, flags, pad[2];
    float p[3];
    int16_t q[4];
};
struct NetPosePacket {
    char magic[4];
    uint32_t session, level, seq;
    uint8_t count;
    uint8_t pad[3];
    uint32_t at;         // when it was so: 1e-4 s, as StatePacket.at
    NetPoseEntry e[31];  // with encryption it fits 1200 bytes: kNetMaxPlain
};
#pragma pack(pop)
static const int kNetPoseMax = 31;
static_assert(sizeof(NetPosePacket) <= kNetMaxPlain, "too big to send");

static bool CopyAlive(const NetItem& n);
static Pose CopyPose(const NetItem& n);
static bool BaseOf(uint8_t kind, uint32_t parent, Pose* base, bool* shown);
static bool BaseOf(const NetItem& n, Pose* base, bool* shown) {
    Who who(n.who);
    return BaseOf(n.kind, n.parent, base, shown);
}
// 0.49 (W6): they say it lies on something that isn't here yet: it waits where it's seen now
static void RideWait(NetItem& n) {
    static const bool off = TEST_SWITCH("RIDEWAIT_OFF");
    Pose base;
    bool shown;
    if (off || n.kind == NK_WORLD) return;
    if (n.init && !n.stored && CopyAlive(n)) n.target = CopyPose(n);
    else if (BaseOf(n, &base, &shown)) n.target = PoseMul(base, n.target);
    else return;
    n.unplaced = 0;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend's %s lies on something that isn't here yet: it waits where it is (W6)", NN(n));
}
// With more than two: one took it from another before we heard of either
static bool NewOwner(NetItem& n, uint32_t epoch) {
    if (epoch <= n.epoch) return false;
    n.who = (uint8_t)g_who, n.epoch = epoch, n.fromSession = E.peerSession, n.gave = false;
    n.lastSeq = n.lastPartsSeq = 0, n.loose = LooseTrack();
    return true;
}
// ...or it isn't known here at all (it changed hands while we came): asked for, once it's been like that for a while
static void WantUnknown(uint32_t id, double now) {
    struct Ask { double since, at, seen; };
    static std::unordered_map<uint32_t, Ask> ask;
    if (FriendsIn() < 2 || g_goneIds.count(id) || !E.peerSession) return;
    if (ask.size() > 2000) ask.clear();
    Ask& a = ask[id];
    if (now - a.seen > 5.0) a = {now, 0, now};
    a.seen = now;
    if (now - a.since < 1.5 || now - a.at < 2.0) return;
    a.at = now;
    To to(g_who);
    SendSmall(NM_WANT, id, 0);
}
static void OnNetPosePacket(const char* buf, size_t n) {
    if (!NA.ok || n < offsetof(NetPosePacket, e)) return;
    NetPosePacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.count > kNetPoseMax || offsetof(NetPosePacket, e) + p.count * sizeof(NetPoseEntry) > n) return;
    if (p.level != g_netLevel || (E.peerSession && p.session != E.peerSession)) return;
    double now = NowSec();
    SeqClock(p.seq, g_trackBase + (int32_t)(p.at - g_trackWas) * 1e-4);
    for (int i = 0; i < p.count; i++) {
        const NetPoseEntry& e = p.e[i];
        NetItem* ni = NetById(e.id);
        if (!ni) WantUnknown(e.id, now);
        if (!ni || ni->mine || e.epoch < ni->epoch || e.kind >= NK_COUNT) continue;
        if (!Of(*ni) && !NewOwner(*ni, e.epoch)) continue;
        if ((int32_t)(p.seq - ni->lastSeq) < 0) continue;  // an older one that took a detour
        Pose t = {e.p[0], e.p[1], e.p[2], FromQ16(e.q[0]), FromQ16(e.q[1]), FromQ16(e.q[2]), FromQ16(e.q[3])};
        if (!SanePose(&t)) continue;
        ni->lastSeq = p.seq;
        if (ni->kind != NK_WORLD || ni->ride) ni->loose.n = 0;  // it wasn't loose: what it did before that doesn't count
        NetItem* on = e.kind == NK_WORLD && (e.flags & NF_RIDES) ? NetById(e.parent) : nullptr;
        if (e.kind == NK_WORLD && (e.flags & NF_RIDES) && (!on || !CopyAlive(*on))) RideWait(*ni);
        if (e.kind == NK_HIDDEN && ni->kind != NK_HIDDEN) ni->hidAt = now;
        ni->kind = e.kind;
        ni->flags = e.flags;
        ni->parent = e.parent;
        ni->ride = 0;
        if (e.kind == NK_WORLD && (e.flags & NF_RIDES)) {  // 122: t is its place on that
            ni->ride = e.parent, ni->rideRel = t, ni->flags = 0, ni->parent = 0;
            if (!on || !CopyAlive(*on)) { ni->ride = 0, ni->lastPoseRecv = now; continue; }
            t = PoseMul(CopyPose(*on), t);
        }
        if (e.parent == e.id && (e.kind == NK_ITEM || ni->ride) && !WireOff()) { ni->ride = 0, ni->kind = NK_WORLD, ni->parent = 0; continue; }  // 134: in itself
        ni->target = t;
        ni->lastPoseRecv = now;
        ni->unplaced = 0;
        if (e.kind == NK_WORLD && !ni->ride) LooseHear(ni->loose, g_trackBase + (int32_t)(p.at - g_trackWas) * 1e-4, t, g_track.pace >= 0 ? g_track.play : -1);
    }
}

// Every frame: where each of your items is, when it changed (or needs a repeat)
static bool PoseMoved(uint8_t kind, float dp, float dq) {
    if (RateOn() && kind == NK_BODY) return dp > 0.003f * 0.003f || dq < 0.99985f;  // 3 mm, 2 degrees
    return dp > (kind == NK_WORLD ? 1e-6f : 1e-8f) || dq < 0.99999f;
}
static void RideSay(const NetItem& n, ItemPlace& at);  // heldforce.inc
// LOOSEEVEN_OFF: run after as soon as a word of it comes, as before 0.48
static bool LooseEven() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("LOOSEEVEN_OFF");
    return !off && TrackOn();
}
// 0.71 1,100 loose rounds in play: 20,000 places a second, 750 KB, and the mod's 8 ms a picture in both games
static struct { int going = 0, lying = 0, nGoing = 0, nLying = 0, most = 0; } g_looseMany;
static bool LooseCapOn() { return RateOn() && PieceOn("LOOSECAP_OFF"); }
static double LooseStep(const Vec3& at) {
    const int n = g_looseMany.going;
    if (n <= 100) return 1 / 30.0;
    const bool near = AnyFriend([&] { return g_haveRemote && Dist2({g_remote.head.px, g_remote.head.py, g_remote.head.pz}, at) < 2.5f * 2.5f; });
    return fmin(n / 3000.0, near ? 0.14 : 0.25);
}
static void SendNetPoses() {
    double now = NowSec();
    if (g_sock < 0 || !g_havePeer) return;
    static double last = 0;  // the friend's game smooths them: no need for one every frame
    if (now - last < 0.018) return;
    last = now;
    NetPosePacket p = {};
    memcpy(p.magic, kNetPoseMagic, 4);
    p.session = g_mySession;
    p.level = g_netLevel;
    p.seq = g_netSeq;
    p.at = (uint32_t)(int64_t)(g_time.frames * 1e4);
    const bool cap = LooseCapOn();
    g_looseMany.going = g_looseMany.nGoing, g_looseMany.lying = g_looseMany.nLying, g_looseMany.nGoing = g_looseMany.nLying = 0;
    static uint32_t turn = 0;
    turn++;
    if (cap && g_looseMany.going > 200 && g_looseMany.going > g_looseMany.most * 3 / 2) {
        g_looseMany.most = g_looseMany.going;
        LOG("%d loose things of yours move at once: each is told less often (every %.2f s, near your friend at most %.2f) (163)", g_looseMany.going, fmin(g_looseMany.going / 3000.0, 0.25), 0.14);
    }
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key)) continue;
        const bool rests = cap && !n.heldLocal && n.lastKind == NK_WORLD && now - n.lastMoved > 1.0;
        g_looseMany.nLying += rests;
        if (rests && g_looseMany.lying > 200 && (turn + n.id) % 4) continue;
        ItemPlace at = PlaceOf(n);
        ReplayPose(n, at.kind, at.rel, now, &at.rel);
        RideSay(n, at);
        const Pose &c = at.rel, &l = n.lastPose;
        float dp = (c.px - l.px) * (c.px - l.px) + (c.py - l.py) * (c.py - l.py) + (c.pz - l.pz) * (c.pz - l.pz);
        float dq = fabsf(c.qx * l.qx + c.qy * l.qy + c.qz * l.qz + c.qw * l.qw);
        bool jump = at.kind != n.lastKind || at.flags != n.lastFlags || at.parent != n.lastParent, moved = jump || PoseMoved(at.kind, dp, dq);
        if (moved) n.lastMoved = now;
        if (jump) n.nextPose = 0;
        const bool loose = cap && at.kind == NK_WORLD && !n.heldLocal;
        g_looseMany.nGoing += loose && moved;
        if (moved && !RateDue(&n.nextPose, now, at.kind == NK_BODY && !StuckOn(at.kind, at.parent) ? 0.1 : loose ? LooseStep({c.px, c.py, c.pz}) : 1 / 30.0)) continue;
        double every = now - n.lastMoved < 0.1 && LooseEven() ? 1 / 30.0 : now - n.lastMoved < 1.5 ? (loose && g_looseMany.lying > 200 ? 0.5 : 0.1) : loose ? fmax(1.0, g_looseMany.lying / 300.0) : 1.0;
        if (!moved && now - n.lastPoseSent < every) continue;
        NetPoseEntry& e = p.e[p.count++];
        e.id = n.id;
        e.epoch = n.epoch;
        e.parent = at.parent;
        e.kind = at.kind;
        e.flags = at.flags;
        e.p[0] = c.px, e.p[1] = c.py, e.p[2] = c.pz;
        e.q[0] = Q16(c.qx), e.q[1] = Q16(c.qy), e.q[2] = Q16(c.qz), e.q[3] = Q16(c.qw);
        n.lastPose = c;
        n.lastPoseSent = now;
        n.lastKind = at.kind;
        n.lastFlags = at.flags;
        n.lastParent = at.parent;
        if (p.count == kNetPoseMax) {
            NetSend(&p, sizeof(p));
            p.count = 0;
        }
    }
    if (p.count)
        NetSend(&p, offsetof(NetPosePacket, e) + p.count * sizeof(NetPoseEntry));
}

// ==== following ====

static bool CopyAlive(const NetItem& n) { return n.lookalike ? UAlive(n.lookGo) : UAlive(n.key); }
static Pose CopyPose(const NetItem& n) {
    Il2CppObject* go = n.lookalike ? n.lookGo : KeyGo(n.key);
    return UAlive(go) ? GoPose(go) : n.cur;
}

// The space an item's pose is given in
static bool BaseOf(uint8_t kind, uint32_t parent, Pose* base, bool* shown) {  // g_who's hands: Who(n.who) around it
    *base = kNoPose;
    *shown = (!AtScoreboard() && !g_friendHidden) || kind == NK_WORLD || kind == NK_ITEM;  // what's on the friend goes with them
    switch (kind) {
        case NK_WORLD: return true;
        case NK_LEFT: *base = g_smooth[1]; return true;
        case NK_RIGHT: *base = g_smooth[2]; return true;
        case NK_BODY:
            if (StuckOn(kind, parent)) {
                const int number = (int)(parent & 0xff), slot = number == MyNumber() ? -1 : SlotOf(number);
                Il2CppObject* head = slot < 0 && U.mPlayerHead && UAlive(g_netPlayer) ? CallObj0(U.mPlayerHead, g_netPlayer) : nullptr;
                if (slot < 0 && !UAlive(head)) return false;
                *shown = true;
                if (slot < 0) return *base = BodyFrame(ReadPose(head)), true;
                if (!SlotHere(slot)) return false;
                Who who(slot);
                return *base = BodyFrame(g_smooth[0]), true;
            }
            if (int part; GearOf(parent, &part)) return *base = GearBase(part), true;
            *base = BodyFrame(g_smooth[0]);
            return true;
        case NK_ITEM: {
            NetItem* p = NetById(parent);
            if (!p || !CopyAlive(*p)) return false;
            *base = CopyPose(*p);
            *shown = p->mine || !p->stored;
            return true;
        }
    }
    *shown = false;
    return false;
}

// 59: the friend's blade, held by nobody, in an enemy's part: where that part has it here
static bool RidePose(uint32_t item, Pose* at) {
    BladeRide* r = g_rides.empty() ? nullptr : RideOf(item);
    EnemyInfo* e = r ? EnemyByNet(r->enemy) : nullptr;
    Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
    Il2CppObject* l = Alive(body) ? BodyLink(body, r->link) : nullptr;
    Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(tr)) return false;
    *at = PoseMul(ReadPose(tr), PoseRel(r->rel, kNoPose));
    return true;
}
static void PlaceCopy(NetItem& n, float dt, int depth) {
    if (n.placedFrame == g_netFrameNo) return;
    n.placedFrame = g_netFrameNo;
    Who who(n.who);
    if (n.kind == NK_ITEM && depth < 4)
        if (NetItem* p = NetById(n.parent))
            if (!p->mine && CopyAlive(*p)) PlaceCopy(*p, dt, depth + 1);  // what it's in first
    if (!CopyAlive(n) || (JoinedToHeld(n) && !PalmSeatHas(n.id))) return;  // your hand moves it now; not a palmed one that's locked in their gun
    if (NowSec() - n.eatenAt < 1.0) {  // 68: it's in your gun already; their hand lets go of it when it hears so
        Il2CppObject* go = n.lookalike ? n.lookGo : KeyGo(n.key);  // itself only, not the bunch it's in
        if (UAlive(go) && GoActive(go)) SetActive(go, false);
        n.stored = true;
        return;
    }
    if (!n.lookalike && ChipInSlot(n.id)) {  // 93: in a vending machine's chip slot here: the slot places it
        MakeFollower(n);
        n.cur = CopyPose(n), n.curKind = 255, n.init = true, n.stored = false;
        return;
    }
    if (HeldLoose(n)) return;   // 120: their hand pulls it, step by step
    if (NudgeLoose(n)) return;  // 120: it lies loose here, ready to be pushed
    Pose base;
    bool shown;
    if (!BaseOf(n.kind, n.parent, &base, &shown)) {  // put away; or in something we don't have yet: it waits where it is
        if (n.kind == NK_HIDDEN && (!n.init || !n.stored)) {
            SetCopyShown(n, false);
            n.init = true;
        }
        // 109: what came with it and isn't on it is put away too; it stayed in the air where it was
        if (n.kind == NK_HIDDEN && CompanionFix()) MoveCompanions(n);
        if (!n.lookalike) MakeFollower(n);
        return;
    }
    if (n.kind == NK_WORLD) RidePlace(n, dt);
    bool was = n.init && !n.stored;
    if (n.curKind != n.kind || n.curParent != n.parent || !was) {
        // from the hand into the gun, out of the holster...: go on from where it is
        n.rel = was ? PoseRel(base, n.cur) : n.target;
        // into a gun or onto the body
        n.gliding = was && (n.kind == NK_ITEM || n.kind == NK_BODY);
        n.curKind = n.kind;
        n.curParent = n.parent;
        n.steady.err[0] = 1;  // taken into the hand: there at once; it wears off in half a second
    }
    // 0.48: loose: at the moment that's shown of the friend (their clock runs on only while they're to be seen: else as before)
    const bool even = n.kind == NK_WORLD && !n.ride && n.loose.n && LooseEven() && g_track.pace >= 0 && g_time.frames - g_track.pace < 0.05;
    if (even) {
        if (!was) n.loose.offAt = -1;
        else if (n.looseFrame + 1 != g_netFrameNo || PoseDiffers(n.rel, n.looseShown)) LooseFrom(n.loose, n.rel, g_track.play);  // it was somewhere else: on from there
        n.rel = n.looseShown = LooseLook(n.loose, g_track.play);
        n.looseFrame = g_netFrameNo;
        n.gliding = false;
    }
    float dx = n.target.px - n.rel.px, dy = n.target.py - n.rel.py, dz = n.target.pz - n.rel.pz;
    float d2 = dx * dx + dy * dy + dz * dz;
    static const float rate[NK_COUNT] = {30, 40, 40, 45, 25, 1};
    static const float kGlideSpeed = 6.0f;
    float per = rate[n.kind];
    static const bool steadyOff = TEST_SWITCH("HOLDSTEADY_OFF");
    if (!steadyOff && (n.kind == NK_LEFT || n.kind == NK_RIGHT)) {
        Quat q = QMul({n.target.qx, n.target.qy, n.target.qz, n.target.qw}, QInv({n.rel.qx, n.rel.qy, n.rel.qz, n.rel.qw}));
        const float s = q.w < 0 ? -2.f : 2.f, off[6] = {dx, dy, dz, q.x * s, q.y * s, q.z * s};
        per = HoldRate(n.steady, off, dt);
    }
    float a = 1.0f - expf(-dt * per);
    if (even) {
    } else if (d2 > 4.f) {
        n.rel = n.target;
        n.gliding = false;
    } else {
        if (n.gliding) {
            float d = sqrtf(d2), step = kGlideSpeed * (dt > 0 ? dt : 0.011f);
            if (d * a > step) a = step / d;
            if (d < 0.002f) n.gliding = false;
        }
        n.rel = Lerp(n.rel, n.target, a);
    }
    n.cur = PoseMul(base, n.rel);
    if (n.kind == NK_WORLD && RidePose(n.id, &n.cur)) n.rel = n.cur;  // 59: a blade left in an enemy goes with it; out of it: on from there
    n.init = true;
    if (!n.lookalike) {
        // palmed with yours: one body with that, and still in their gun
        NetItem* host = PalmSeatHas(n.id) ? nullptr : HostOf(n);
        if (host && host->mine && n.kind == NK_ITEM && MagOf(n.key) && PalmMateItem(n) == host) return;
        if (host && !(n.kind == NK_ITEM && n.parent == host->id) && !DetachBody(n.key)) {
            // theirs isn't in that gun any more, and ours can't be taken out: a new one is asked for
            SetActive(KeyGo(n.key), false);
            FreeHandle(n.handle);
            n.key = nullptr;
            return;
        }
        MakeFollower(n);
    }
    if (n.stored != !shown || !was) SetCopyShown(n, shown);
    if (!shown) {
        if (!n.lookalike && CompanionFix()) MoveCompanions(n);
        return;
    }
    FollowBunch(n, NowSec());  // 99: holders.inc
    if (!n.lookalike && ClipNatHeld(n)) return void(n.cur = GoPose(KeyGo(n.key)));  // 116: your hand slides it in their rifle
    Pose w = n.cur;
    Il2CppObject* tr;
    if (n.lookalike) {
        tr = CallObj0(U.mGoGetTransform, n.lookGo);
    } else {
        tr = CallObj0(U.mGoGetTransform, KeyGo(n.key));
        Il2CppObject* body = HostOf(n) && !PalmSeatHas(n.id) ? tr : KeyTransform(n.key);
        if (body != tr && UAlive(body)) {  // leads a group: the group's object moves, so that this one is right
            w = PoseMul(w, PoseRel(ReadPose(tr), ReadPose(body)));
            tr = body;
        }
    }
    if (UAlive(tr)) SetPosRot(tr, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
    if (!n.lookalike) MoveCompanions(n);
}

// In the friend's hands, or in something that is
static bool HeldByPeer(const NetItem& n) {
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p; i++) {
        if (p->kind == NK_LEFT || p->kind == NK_RIGHT) return true;
        p = p->kind == NK_ITEM ? NetById(p->parent) : nullptr;
    }
    return false;
}

// In the friend's hands or on their body, or in something that is: not to be grabbed here
static bool StuckOn(uint8_t kind, uint32_t parent) { return kind == NK_BODY && (parent & 0xffffff00u) == kBodyOf; }
static bool KeptByPeer(const NetItem& n) {
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p && !p->mine; i++) {
        if (p->kind == NK_LEFT || p->kind == NK_RIGHT || (p->kind == NK_BODY && !StuckOn(p->kind, p->parent))) return true;
        if (p->unplaced > 0 && NowSec() - p->unplaced < 2.0) return true;
        p = p->kind == NK_ITEM ? NetById(p->parent) : nullptr;
    }
    return false;
}
static bool KeptHere(const NetItem& n) {
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p && p->mine; i++) {
        if (p->heldLocal || PalmKeepHand(p->id) >= 0 || p->lastKind == NK_LEFT || p->lastKind == NK_RIGHT || (p->lastKind == NK_BODY && !StuckOn(p->lastKind, p->lastParent))) return true;
        p = p->lastKind == NK_ITEM ? NetById(p->lastParent) : nullptr;
    }
    return false;
}

// ==== per frame ====

static void GridsOnPeerInstance();  // grids.inc
static void NetOnPeerInstance(bool first) {
    To to(g_who);
    g_metAt[g_who] = NowSec();
    GridsOnPeerInstance();
    // The friend's game is new to us: items from an earlier game of theirs are gone; ours are announced again
    MsgRestart();
    for (size_t i = 0; i < g_net.size();) {
        // another of their games: what they own now, they send again
        if (Theirs(g_net[i]) && g_net[i].fromSession != E.peerSession) {
            FreeCopy(g_net[i], true);
            g_net.erase(g_net.begin() + i);
        } else {
            i++;
        }
    }
    PER_FRIEND(uint32_t, lastPeer, 0);
    if (lastPeer && lastPeer != E.peerSession)  // another game of theirs: it counts its things from 1 again
        for (auto it = g_goneIds.begin(); it != g_goneIds.end();) it = MakerOf(*it) != TheirNumber() ? std::next(it) : g_goneIds.erase(it);
    lastPeer = E.peerSession;
    for (auto& it : g_net)  // a grab they may never have heard of: said again, before what it looks like now
        if (Unanswered(it)) SendSmall(NM_CLAIM, it.id, it.epoch), it.claimedAt = it.claimSaid = NowSec();
    if (!NA.ok) return;
    int n = 0;
    for (auto& it : g_net)
        if (it.mine && UAlive(it.key)) {
            SendSpawnOrState(it, NM_SPAWN, nullptr);
            it.roundsHash = 0;
            n++;
        }
    if (n) NLOG("sent your %d shared items to your friend%s", n, first ? "" : " (their game restarted)");
    // what was on its way about things you both took went with the old stream: said again
    SaySame(0);
    for (size_t i = 0; i < g_sameDone.size();) {
        if (MakerOf(g_sameDone[i].theirs) != TheirNumber()) {
            i++;
            continue;
        }
        if (g_sameDone[i].session != E.peerSession) {
            g_sameDone.erase(g_sameDone.begin() + i);
            continue;
        }
        SendSmall(NM_SAME, g_sameDone[i].theirs, g_sameDone[i].ours);
        i++;
    }
}

// The friend is gone for good (for now): their copies go, ours are told again if they return. g_who has left
static bool LeaverCarried(const NetItem& n) {
    return g_leaver.on && (n.kind == NK_LEFT || n.kind == NK_RIGHT || n.kind == NK_BODY || (n.kind == NK_HIDDEN && NowSec() - n.hidAt > 3.0));
}
static void LeaverPuts(NetItem& n) {  // where it's seen just now; what's hidden: where their chest was
    Pose at = n.kind == NK_HIDDEN ? g_leaver.at : GoPose(KeyGo(n.key));
    if (n.kind == NK_HIDDEN) at.py -= 0.4f, SetPosRot(KeyTransform(n.key), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    n.kind = n.curKind = NK_WORLD, n.parent = n.curParent = 0, n.ride = 0, n.flags = 0;
    n.target = n.rel = n.cur = at;
}
static bool StaysHere(const NetItem& n, int with) {
    const NetItem* root = &n;
    for (int i = 0; i < 4 && root && !root->mine && root->kind == NK_ITEM; i++) root = NetById(root->parent);
    return with >= 0 && (!root || root->mine || !Of(*root) || root->kind == NK_WORLD || LeaverCarried(*root)) && !n.lookalike && UAlive(n.key);
}
// What another friend looks after now: asked for a little later, so that nothing stays that they've never heard of
struct KeptAsk { uint32_t id; double at; };
static std::vector<KeptAsk> g_keptAsk;
static void KeptAskFrame(double now) {
    for (size_t i = 0; i < g_keptAsk.size();) {
        if (now < g_keptAsk[i].at) { i++; continue; }
        NetItem* n = NetById(g_keptAsk[i].id);
        g_keptAsk.erase(g_keptAsk.begin() + (long)i);
        if (!n || n->mine || !FriendIn(n->who)) continue;
        Who who(n->who);
        To to(n->who);
        SendSmall(NM_WANT, n->id, 0);
    }
}
static void MsgQueueForget();
// 105: what the host brought is the host's: it isn't deleted because the friend had it last and is gone
static bool HostKeeps(const NetItem& n) {
    static const bool off = TEST_SWITCH("HOSTKEEPS_OFF");
    return !off && IsHost() && MadeHere(n.id) && !n.mine && !n.lookalike && UAlive(n.key);
}
static void NetFriendGone(bool all) {
    MsgQueueForget();
    std::string kept;
    int with = -1;  // their slot; 0: you
    if (!all && g_remote.sceneHash == g_myScene) with = LeadsHere() ? 0 : LeadSlot();
    if (all && g_leaver.on) with = 0;  // 143: nobody else is here
    std::vector<uint32_t> carried, kinds;
    std::vector<uint32_t> yours;
    std::vector<size_t> go;
    for (size_t i = 0; i < g_net.size(); i++) {
        NetItem& n = g_net[i];
        if (Of(n)) n.claimed = false;
        if (!Theirs(n)) continue;
        if (LeaverCarried(n) && StaysHere(n, with)) carried.push_back(n.id), kinds.push_back(n.defHash);
        if (all && HostKeeps(n)) yours.push_back(n.id), kept += std::string(kept.empty() ? "" : ", ") + NN(n);
        else if (!StaysHere(n, with)) go.push_back(i);
        else if (with) n.who = (uint8_t)with, n.lastSeq = n.lastPartsSeq = 0, g_keptAsk.push_back({n.id, NowSec() + 3.0});
        else yours.push_back(n.id);
    }
    if (!yours.empty()) LOG("a friend left: %d thing(s) they had put down are yours to look after now", (int)yours.size());
    if (!kept.empty()) LOG("105: ...of them brought by you, so they stay: %s", kept.c_str());
    for (size_t k = go.size(); k-- > 0;) {
        const size_t i = go[k];
        FreeCopy(g_net[i], true);
        g_net.erase(g_net.begin() + i);
    }
    for (uint32_t id : carried)
        if (NetItem* n = NetById(id)) LeaverPuts(*n);
    // what they carried first: a gun, then the magazine in it
    for (uint32_t id : carried)
        if (!with) MakeMine(id);
    for (uint32_t id : yours) MakeMine(id);
    for (uint32_t id : with ? std::vector<uint32_t>() : carried)
        if (NetItem* n = NetById(id))
            if (n->mine) SettleSoft(n->key, true);
    for (uint32_t id : with ? std::vector<uint32_t>() : yours)
        if (NetItem* n = NetById(id)) n->leftBy = n->mine;
    if (!carried.empty()) LOG("...%d thing(s) out of their hands and pockets %s (143)", (int)carried.size(), with ? "are a friend's to look after now" : "are yours to look after now");
    if (g_leaver.on && !with) LeaverClothes(kinds);
    MsgRestart();
    M.inSession = M.inEpoch = M.applied = 0;
    M.early.clear();
    M.assembling.clear();
    ClearEarly();
}

static void WornObjects(Il2CppObject* player, std::vector<Il2CppObject*>& out);  // avatar.inc

// Things in your pockets, holsters and on your belt: shared without being touched, so the friend sees them on you
struct PocketsOn { GcHandle go, pockets; double at; };
static std::vector<PocketsOn> g_pocketsOn;  // in the order of the objects they're on
static bool FindPocketsOn(const std::vector<Il2CppObject*>& from, double now) {  // false: not done yet, go on next frame
    bool same = g_pocketsOn.size() == from.size();
    for (size_t i = 0; i < from.size() && same; i++) same = from[i] && g_pocketsOn[i].go && il2cpp_gchandle_get_target(g_pocketsOn[i].go) == from[i];
    if (!same) {
        for (auto& p : g_pocketsOn) FreeHandle(p.go), FreeHandle(p.pockets);
        g_pocketsOn.clear();
        for (Il2CppObject* go : from) g_pocketsOn.push_back({go ? il2cpp_gchandle_new(go, false) : 0, 0, -1e9});
    }
    bool searched = false;
    for (size_t i = 0; i < from.size(); i++) {
        PocketsOn& p = g_pocketsOn[i];
        if (now - p.at < 10.0) continue;
        if (searched) return false;
        TIMED_D("items: your pockets");
        void* arr = UAlive(from[i]) ? GetComponentsDeep(from[i], NA.pocketType) : nullptr;
        FreeHandle(p.pockets);
        if (arr) p.pockets = il2cpp_gchandle_new((Il2CppObject*)arr, false);
        p.at = now;
        searched = true;
    }
    return true;
}
static void ShareWorn(Il2CppObject* player, double now) {
    static double last = -1e9;
    if (!NA.pocketType || !NA.offPocketStorable || now - last < 2.0 || now - g_levelSince < 2.0 || !PeerLive()) return;
    std::vector<Il2CppObject*> from;
    from.push_back(CallObj0(H.mCompGameObject, player));
    WornObjects(player, from);
    if (!FindPocketsOn(from, now)) return;
    last = now;
    ForgetPockets();
    std::vector<Il2CppObject*> full;
    for (auto& on : g_pocketsOn) {
        void* arr = on.pockets ? (void*)il2cpp_gchandle_get_target(on.pockets) : nullptr;
        uint32_t cnt = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < cnt; i++) {
            Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(p)) continue;
            Il2CppObject* src = NA.offPocketSource ? *(Il2CppObject**)((char*)p + NA.offPocketSource) : nullptr;
            if (UAlive(src)) {
                g_pocketView[src] = p;
                g_pocketPins.push_back(il2cpp_gchandle_new(src, false));
                g_pocketPins.push_back(il2cpp_gchandle_new(p, false));
            }
            Il2CppObject* st = *(Il2CppObject**)((char*)(UAlive(src) ? src : p) + NA.offPocketStorable);
            if (UAlive(st)) full.push_back(st);
        }
    }
    for (Il2CppObject* st : full) {
        Il2CppObject* v = StorableVrb(ItemStorable(st));
        if (UAlive(v) && !NetByKey(v) && !NetByKey(KeyVrb(v))) NetRegister(v, nullptr, "on you");
    }
}

static void NetMarkActive(Il2CppObject* storable) {  // something happened to an item you hold
    if (!NetOn() || !storable) return;
    if (NetItem* n = NetByKey(KeyVrb(StorableVrb(storable))))
        if (n->mine) n->dirty = true;
}

// A round being loaded, or something the game won't save right now: not to be shared yet
struct OffLater { GcHandle h; double at; uint32_t from; };  // from: the item it came off
static std::vector<OffLater> g_offLater;
static bool BeingUsedUp(Il2CppObject* v) {
    Il2CppObject* go = KeyGo(v);
    if (!UAlive(go)) return true;
    if (NA.roundType && NA.offRoundLoaded) {
        Il2CppObject* r = GetComponent(go, NA.roundType);
        if (UAlive(r) && *(bool*)((char*)r + NA.offRoundLoaded)) return true;
    }
    if (NA.serRootType && NA.mBehEnabled) {
        Il2CppObject* sr = GetComponent(go, NA.serRootType);
        if (UAlive(sr) && !CallBool0(NA.mBehEnabled, sr) && !GiftBoxOf(go)) return true;
    }
    return false;
}

// Held together in one hand with others (rounds, magazines), not fixed to anything
static bool InBundle(Il2CppObject* v) {
    Il2CppObject* go = NA.throwableType ? KeyGo(v) : nullptr;
    Il2CppObject* t = UAlive(go) ? GetComponent(go, NA.throwableType) : nullptr;
    return UAlive(t) && UAlive(*(Il2CppObject**)((char*)t + NA.offThrowGroup));
}
// A scope, a suppressor, a stock: a part of the gun it's on
static bool IsAttachment(Il2CppObject* v) {
    if (!UAlive(v) || ComesAndGoes(v) || InBundle(v)) return false;
    Il2CppObject* go = KeyGo(v);
    return UAlive(go) && !(NA.roundType && UAlive(GetComponent(go, NA.roundType)));
}
// Their game throws out the real one and shares it; ours would be a double
static bool CopyRoundFix() {
    static const bool on = !TEST_SWITCH("COPYROUND_OFF");
    return on;
}
static int CountRounds(NetItem& n) {  // in its magazines, chambers, or slots
    int all = 0, k = 0;
    auto add = [&](Il2CppObject* holder) {
        if (holder) ListAt(RefAt(holder, NA.offHolderRounds), 0, &k), all += k;
    };
    void* mags = NA.offMagHolder ? MagsOf(n) : nullptr;
    for (uint32_t i = 0, c = mags ? il2cpp_array_length(mags) : 0; i < c && i < 16; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(mags, i);
        if (UAlive(m)) add(RefAt(m, NA.offMagHolder));
    }
    void* barrels = BarrelsOf(n);
    for (uint32_t i = 0, c = barrels ? il2cpp_array_length(barrels) : 0; i < c && i < (uint32_t)kMaxChambers; i++) add(ChamberHolder(barrels, i));
    for (Il2CppObject* h : CarrierHolders(n)) add(h);
    return all;
}
static bool InYourHands(const NetItem& n) {  // or in something that is
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p && p->mine; i++) {
        if (p->heldLocal) return true;
        p = p->lastKind == NK_ITEM ? NetById(p->lastParent) : nullptr;
    }
    return false;
}
static void NoteGiven(double now) {
    if (!CopyRoundFix() || !NA.chambersOk) return;
    for (auto& n : g_net) {
        if (!n.mine) continue;
        if (n.lookalike || !UAlive(n.key) || !InYourHands(n)) {
            n.roundsIn = -1;
            continue;
        }
        const int has = CountRounds(n);
        if (n.roundsIn > has) n.gaveAt = now;
        n.roundsIn = has;
    }
}
static const double kGave = 2.0;  // s: how long a round may take from its chamber out of the gun (a slow hand on the slide)
static bool GaveOne(NetItem& n, double now) {
    if (now - n.gaveAt < kGave) return true;
    if (n.mine) return n.roundsIn >= 0 && CountRounds(n) < n.roundsIn;
    void* barrels = BarrelsOf(n);
    for (uint32_t k = 0; k < n.takes.size(); k++) {
        Il2CppObject* holder = n.takes[k].full ? ChamberHolder(barrels, k) : nullptr;
        if (holder && ReadHolder(holder).empty()) return true;
    }
    return false;
}
static bool InAHand(Il2CppObject* v);
static bool ThrownOutByCopy(Il2CppObject* storable) {
    if (!NetOn() || !NA.roundType || TEST_SWITCH("COPYEJECT_OFF")) return false;
    Il2CppObject* v = StorableVrb(storable);
    if (!UAlive(v) || KeyVrb(v) != v || NetByKey(v)) return false;
    if (JustArrived(1.0) || InStorage(storable) || InAHand(v) || RoundComingToHand(v)) return false;  // one you brought: in a pocket, a hand
    Il2CppObject* go = KeyGo(v);
    if (!UAlive(go) || !UAlive(GetComponent(go, NA.roundType)) || IsOurCopyObject(go)) return false;
    static const bool roundsToo = TEST_SWITCH("HANDSHELL_OFF");
    Vec3 p = GetPos(KeyTransform(v));
    for (auto& n : g_net) {
        if (n.mine || n.lookalike || n.stored || !UAlive(n.key) || !HeldByPeer(n)) continue;
        // 68/99: only a gun or a magazine can throw one out
        if (!roundsToo && UAlive(GetComponent(KeyGo(n.key), NA.roundType))) continue;
        Vec3 k = GetPos(KeyTransform(n.key));
        float dx = p.x - k.x, dy = p.y - k.y, dz = p.z - k.z;
        if (dx * dx + dy * dy + dz * dz < 0.5f * 0.5f) {
            static int logs = 0, kept = 0;
            if (CopyRoundFix()) {
                const double now = NowSec();
                if (!BarrelsOf(n)) continue;  // a knife, a magazine
                const char* why = GaveOne(n, now) ? nullptr : "their gun gave none just now";
                for (auto& y : g_net) {
                    if (why || !y.mine || y.lookalike || !UAlive(y.key) || !InYourHands(y)) continue;
                    Vec3 d = VAdd(p, GetPos(KeyTransform(y.key)), -1.f);
                    if (VDot(d, d) < 0.6f * 0.6f && GaveOne(y, now)) why = "yours just gave one";
                }
                if (why) {
                    if (LogMore(kept, 20)) LOG("a round turned up at your friend's %s: it stays, %s (66)", NN(n), why);
                    continue;
                }
            }
            if (LogMore(logs, 10)) LOG("a round came out of our copy of your friend's %s: it goes (they share the real one)", NN(n));
            return true;
        }
    }
    return false;
}

static const double kSettle = 0.3;  // s: the game takes a gun apart and puts it together again when it's dropped or handled
static bool InAHand(Il2CppObject* v) {
    for (int h = 0; h < 2; h++)
        if (UAlive(g_held[h].vrb) && (g_held[h].vrb == v || KeyVrb(g_held[h].vrb) == v)) return true;
    return false;
}
// An attachment of yours that was an item of its own is on a gun of yours now: from here on it's part of the gun, for both
static void FoldAttachments(double now) {
    for (size_t i = 0; i < g_net.size(); i++) {
        NetItem& n = g_net[i];
        NetItem* host = n.mine && KeyVrb(n.key) != n.key ? HostOf(n) : nullptr;
        if (!host || !host->mine || InAHand(n.key) || !IsAttachment(n.key)) {
            n.joinedAt = 0;
            continue;
        }
        if (n.joinedAt <= 0) n.joinedAt = now;
        if (now - n.joinedAt < kSettle) continue;
        uint32_t hid = host->id;
        NLOG("%s is part of %s now", NN(n), NN(*host));
        SendSmall(NM_GONE, n.id, n.epoch);
        FreeCopy(n, false);
        g_net.erase(g_net.begin() + i--);
        host = NetById(hid);
        if (host && GroupSession()) SendSpawnOrState(*host, NM_STATE_NOW, nullptr);
        if (host) host->lastAttached = -1;
    }
}

// Making an item takes the game several milliseconds
static std::deque<FromFriend> g_msgQueue;
static double g_msgWork = 0;
static const double kMsgWork = 0.003;
static size_t g_msgQueued = 0;  // at most what's in it, in bytes
static void NetOnMessage(const std::string& msg) {
    if (!FairOk(FAIR_MSG)) return;
    if (!g_msgQueue.empty() || g_msgWork > kMsgWork) {
        if (g_msgQueue.empty()) g_msgQueued = 0;
        if (!WireOff() && (g_msgQueue.size() >= 50000 || g_msgQueued + msg.size() > (128u << 20))) {  // 134: not without end
            static int logs = 0;
            if (LogMore(logs, 5)) LOG("far too much from your friend's game at once: the rest is left out (134)");
            return;
        }
        g_msgQueued += msg.size();
        g_msgQueue.push_back(msg);
        return;
    }
    double t0 = NowSec();
    ReadMessage(msg);
    g_msgWork += NowSec() - t0;
}
static void MsgQueueForget() {  // what g_who said and nobody has read yet: they've left
    for (size_t i = g_msgQueue.size(); i-- > 0;)
        if (g_msgQueue[i].who == g_who) g_msgQueue.erase(g_msgQueue.begin() + (long)i);
}
static void MessagesFrame() {  // before anything new is read
    g_msgWork = 0;
    while (!g_msgQueue.empty() && g_msgWork < kMsgWork) {
        FromFriend m(std::move(g_msgQueue.front()));
        g_msgQueue.pop_front();
        double t0 = NowSec();
        Who who(m.who);
        ReadMessage(m.s);
        g_msgWork += NowSec() - t0;
    }
}

// What's stuck to an item and goes with its snapshot: how many, and which (in any order)
static bool IsBarrelOf(uint32_t id, Il2CppObject* vrb);  // actions.inc
static int AttachedTo(Il2CppObject* key, uint32_t* which, uint32_t id = 0) {
    Il2CppObject* stuck[16];
    int ns = StuckBodies(key, stuck, 16), attached = 0;
    *which = 0;
    for (int k = 0; k < ns; k++) {
        // 68: a break action's barrel leaves the gun's body while it's open: nothing came off
        if (id && IsBarrelOf(id, stuck[k])) continue;
        NetItem* own = NetByKey(stuck[k]);
        if (own && (ComesAndGoes(stuck[k]) || own->joinedAt > 0)) continue;  // joinedAt: told once it's part of the gun
        attached++;
        *which += (uint32_t)((uintptr_t)stuck[k] >> 3) * 2654435761u;
    }
    return attached;
}
// 99: rounds in a bunch of yours that aren't items of their own yet (SavedAlone)
static void BunchRounds() {
    if (!BunchAlone()) return;
    std::vector<Il2CppObject*> fresh;
    for (auto& n : g_net) {
        if (!n.mine || n.lookalike || !UAlive(n.key) || KeyVrb(n.key) != n.key || (!n.heldLocal && (g_netFrameNo + n.id) % 4) || !InBundle(n.key)) continue;
        Il2CppObject* stuck[16];
        int ns = StuckBodies(n.key, stuck, 16);
        for (int k = 0; k < ns; k++)
            if (!NetByKey(stuck[k]) && UAlive(KeyStorable(stuck[k]))) fresh.push_back(stuck[k]);
    }
    std::vector<uint32_t> ids;
    for (Il2CppObject* v : fresh)
        if (!NetByKey(v)) ids.push_back(AddNet(v, nullptr, "in a bunch of yours"));
    AnnounceNew(ids);
}
static const double kSpread = 0.001;  // s: once a frame has spent this on making or writing down items, the next frame goes on
static void OwnItems(double now) {
    { TIMED_D("items: yours, bunches"); BunchRounds(); }
    for (size_t i = 0; i < g_net.size();) {
        NetItem& n = g_net[i];
        if (!n.mine || UAlive(n.key)) {
            i++;
            continue;
        }
        TellBoom(n);
        TellBurst(n);
        SendSmall(NM_GONE, n.id, n.epoch, n.crushed);  // used up, destroyed
        FreeCopy(n, false);
        g_net.erase(g_net.begin() + i);
    }
    // what came off an item of yours, and isn't an item of its own yet: it is now; and magazines that went into one by themselves
    std::vector<std::pair<Il2CppObject*, uint32_t>> off;
    std::vector<Il2CppObject*> withNew;
    for (auto& n : g_net) {
        if (!n.mine || (!n.heldLocal && (g_netFrameNo + n.id) % 4)) continue;  // what just lies there: now and then
        if (KeyVrb(n.key) != n.key) continue;
        Il2CppObject* stuck[16];
        int ns = StuckBodies(n.key, stuck, 16);
        for (GcHandle h : n.stuckNow) {
            Il2CppObject* v = il2cpp_gchandle_get_target(h);
            if (UAlive(v) && KeyVrb(v) == v && !NetByKey(v) && UAlive(KeyStorable(v)) && !IsBarrelOf(n.id, v)) off.push_back({v, n.id});
            il2cpp_gchandle_free(h);
        }
        n.stuckNow.clear();
        for (int k = 0; k < ns; k++) n.stuckNow.push_back(il2cpp_gchandle_new(stuck[k], false));
        if (ns != n.lastBodies) withNew.push_back(n.key);
        n.lastBodies = ns;
    }
    // a round on its way into a magazine comes off its bundle and is gone a frame later
    for (auto& o : off) {
        Il2CppObject* v = o.first;
        if (!BeingUsedUp(v) && (InAHand(v) || !IsAttachment(v))) {
            NetRegister(v, nullptr, "came off an item of yours");
            continue;
        }
        bool known = false;
        for (auto& w : g_offLater) known |= il2cpp_gchandle_get_target(w.h) == v;
        if (!known && g_offLater.size() < 64) g_offLater.push_back({il2cpp_gchandle_new(v, false), now, o.second});
    }
    for (size_t i = 0; i < g_offLater.size();) {
        Il2CppObject* v = il2cpp_gchandle_get_target(g_offLater[i].h);
        bool alive = UAlive(v) && KeyVrb(v) == v && !NetByKey(v);
        bool used = alive && BeingUsedUp(v), settling = alive && !used && now - g_offLater[i].at < kSettle && IsAttachment(v) && !InAHand(v);
        if (alive && !used && !settling) NetRegister(v, nullptr, "came off an item of yours");
        if (settling || (used && now - g_offLater[i].at < 1.0)) {
            i++;
            continue;
        }
        il2cpp_gchandle_free(g_offLater[i].h);
        g_offLater.erase(g_offLater.begin() + i);
    }
    std::vector<uint32_t> ids;
    for (Il2CppObject* v : withNew) AddMagazines(v, &ids);
    AnnounceNew(ids);
    FoldAttachments(now);
    double saving = 0;  // s: writing one down takes the game 1 to 3 ms
    const bool crowd = Crowded();
    for (auto& n : g_net) {
        if (!n.mine) continue;
        if (crowd && (g_netFrameNo + n.id) % kCrowdTurn && !n.heldLocal && !n.dirty && !n.partsAway && n.nadeKind < 0 && n.lastKind == NK_WORLD && now - n.lastMoved > 1 && now - n.partsBackAt > 1.5 && now - n.fed > 1.5 &&
            g_held[0].vrb != n.key && g_held[1].vrb != n.key) continue;
        Il2CppObject* root = KeyVrb(n.key);
        bool settling = false;  // something may only be off it for a moment: it's told when that's clear
        for (auto& w : g_offLater) settling |= w.from == n.id && IsAttachment(il2cpp_gchandle_get_target(w.h));
        if (!settling && root == n.key && (n.heldLocal || (g_netFrameNo + n.id) % 4 == 0)) {  // a scope, a stock... on or off: the friend's copy is rebuilt with it
            uint32_t which;
            int attached = AttachedTo(n.key, &which, n.id);
            bool swapped = BunchFix() && which != n.lastStuck;  // 99: one left and another came in between two looks
            n.lastStuck = which;
            if (n.lastAttached >= 0 && (attached != n.lastAttached || swapped) && GroupSession()) SendSpawnOrState(n, NM_STATE_NOW, nullptr);
            n.lastAttached = attached;
        }
        bool own[2], any[2];  // a hand on it itself; on anything in its group
        for (int h = 0; h < 2; h++) {
            Il2CppObject* v = g_held[h].vrb;
            own[h] = UAlive(v) && v == n.key;
            any[h] = UAlive(v) && KeyVrb(v) == root;
        }
        bool held = any[0] || any[1];
        const bool* by = own[0] || own[1] ? own : any;
        if (!held) n.heldHand = -1;
        else if (n.heldHand < 0 || !by[n.heldHand]) n.heldHand = by[0] ? 0 : 1;
        if (n.heldLocal && !held) n.dirty = true, n.partsBackAt = now;  // let go: send what it's like now
        n.heldLocal = held;
        if (!GroupSession()) continue;
        WatchNade(n, now);
        // A gun shut while it lay, or let go right after, said so once: a lost packet left it open
        bool again = now - n.partsBackAt < 1.5 && now - n.partsAwayAt > 0.1 && !TEST_SWITCH("PARTSBACK_OFF");
        bool fed = now - n.fed < 1.5;  // 70: the rounds going in are drawn for the friend as they are here
        if ((held || fed || again || (n.partsAway && now - n.partsAwayAt > 0.25)) && RateDue(&n.nextParts, now, 1 / 30.0)) SendParts(n, now, held || fed ? 0.3 : again ? 0.1 : 1.0);  // what changed at once, the rest repeated; left open: 4 times a second
        if (held || (g_netFrameNo + n.id) % 16 == 0) SendSwitches(n);
        WatchRounds(n, now);
        if (n.dirty && !settling && now - n.lastSnapshot > (held && !n.saveTries ? 5.0 : 0.3) && saving < kSpread) {
            TIMED_D("items: writing yours down");
            const double t0 = NowSec();
            SendSpawnOrState(n, n.saveTries ? NM_STATE_NOW : NM_STATE, nullptr);
            saving += NowSec() - t0;
        }
    }
}

// 59: what the blades in your hands are stuck in (MeleeBlade.cutting: Cut.cuttingBody), for GripFrame
static Il2CppClass* NestedIn(const char* ns, const char* outer, const char* name);  // vendo.inc
static struct {
    bool tried, ok;
    Il2CppObject *type, *colType;
    size_t offCutting, offBody, offColliders, offLength, offWidth;
    const MethodInfo* mIgnore;  // Physics.IgnoreCollision(a, b, ignore)
    // a blade the friend left in an enemy, taken over by you (TakenFrame)
    bool takeOk;
    size_t offCutType, offLinkCol, offLinkSurf;
    const MethodInfo *mStart, *mEnd, *mDef;  // MeleeBlade.StartCut, EndCut; SurfaceMaterial.get_Def
    const MethodInfo* mClosest;  // Collider.ClosestPoint (may be missing)
    // only for the log: how hard a stab is pulled sideways (SidewaysPull)
    size_t offCutJoint, offJoint, offSharp, offWeapon, offCutMat, offSlice, offEdges;
    const MethodInfo *mForce, *mEffect;
    // a blade fixed to a gun, pushed into a friend (BladeHelp, pvp.inc)
    size_t offPoint;
    const MethodInfo* mTry;  // MeleeBlade.TryStartCut
} BL;
static void ResolveBlades() {
    BL.tried = true;
    Il2CppClass *B = FindClass("Footlong", "MeleeBlade"), *C = B ? NestedIn("Footlong", "MeleeBlade", "Cut") : nullptr;
    BL.offCutting = B ? FieldOff(B, "cutting") : 0;
    BL.offLength = B ? FieldOff(B, "length") : 0, BL.offWidth = B ? FieldOff(B, "width") : 0;
    BL.offBody = C ? FieldOff(C, "cuttingBody") : 0;
    BL.offColliders = B ? FieldOff(B, "colliders") : 0;
    Il2CppClass* P = FindClass("UnityEngine", "Physics");
    BL.mIgnore = P ? FindMethod(P, "IgnoreCollision", 3) : nullptr;
    BL.ok = BL.offCutting && BL.offBody && H.mGetComponentsInternal;
    if (BL.ok) BL.type = TypeObj(B);
    if (U.Collider) BL.colType = TypeObj(U.Collider);
    Il2CppClass* Mat = FindClass("Footlong", "SurfaceMaterial");
    BL.offCutType = C ? FieldOff(C, "type") : 0;
    BL.offLinkCol = S.SosigLink ? FieldOff(S.SosigLink, "collider") : 0;
    BL.offLinkSurf = S.SosigLink ? FieldOff(S.SosigLink, "surfaceMaterial") : 0;
    BL.mStart = B ? FindMethod(B, "StartCut", 6) : nullptr;
    BL.mEnd = B ? FindMethod(B, "EndCut", 1) : nullptr;
    BL.mTry = B ? FindMethod(B, "TryStartCut", 5) : nullptr, BL.offPoint = B ? FieldOff(B, "hasPoint") : 0;
    BL.mDef = Mat ? FindMethod(Mat, "get_Def", 0) : nullptr;
    BL.mClosest = U.Collider ? FindMethod(U.Collider, "ClosestPoint", 1) : nullptr;
    Il2CppClass *J = FindClass("Footlong", "VirtualJoint"), *UJ = FindClass("UnityEngine", "Joint"), *W = FindClass("Footlong", "MeleeWeapon"), *D = FindClass("Footlong.Content", "SurfaceMaterialDef");
    if (C && J && UJ && W && D) {
        BL.offCutJoint = FieldOff(C, "virtualJoint"), BL.offJoint = FieldOff(J, "<Joint>k__BackingField"), BL.offCutMat = FieldOff(C, "material");
        BL.offEdges = FieldOff(B, "edges"), BL.offSharp = FieldOff(B, "sharpness"), BL.offWeapon = FieldOff(B, "weapon"), BL.offSlice = FieldOff(D, "_cutResistanceSlice");
        BL.mForce = FindMethod(UJ, "get_currentForce", 0), BL.mEffect = FindMethod(W, "GetCutEffectivenessMultiplier", 0);
    }
    BL.takeOk = BL.ok && BL.offCutType && BL.offLinkCol && BL.offLinkSurf && BL.mStart && BL.mEnd && BL.mDef && S.offLinkVrb && H.mRbGetLin;
    LOG("blades stuck in enemies: %s; the friend's blade goes in here too: %s", BL.ok ? "shared (they stay on your blade for both)" : "not shared (something wasn't found)",
        BL.ok && BL.offColliders && BL.mIgnore && BL.colType ? "yes" : "no (something wasn't found)");
}
// 59: blades that left your hand a moment ago, or are still in something: looked at until they're out
struct LooseBlade { uint32_t item; double at; };
static std::vector<LooseBlade> g_looseBlades;
static void NoteBladeOut(uint32_t item, double now) {
    for (auto& b : g_looseBlades)
        if (b.item == item) { b.at = now; return; }
    if (g_looseBlades.size() < 32) g_looseBlades.push_back({item, now});
}
static void RidesFrame(double now) {
    static const bool off = TEST_SWITCH("BLADERIDE_OFF");
    g_rideBodies.clear();
    for (size_t i = 0; i < g_looseBlades.size() && !off;) {
        NetItem* n = NetById(g_looseBlades[i].item);
        bool gone = !n || !n->mine || !UAlive(n->key);
        if (!gone && !n->heldLocal) {
            Il2CppObject* go = KeyGo(n->key);
            void* arr = MeleeOf(n->key, BL.type);  // 59: a bayonet on a gun is beside it, not below
            for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c && k < 8; k++) {
                Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, k);
                Il2CppObject* list = UAlive(b) ? RefAt(b, BL.offCutting) : nullptr;
                int many = 0;
                ListAt(list, 0, &many);
                for (int j = 0; j < many && j < 8; j++)
                    if (Il2CppObject* cut = ListAt(list, j, &many))
                        if (Il2CppObject* body = RefAt(cut, BL.offBody)) {
                            g_rideBodies.push_back({body, {n->id, GoPose(go), (uint8_t)(BL.offCutType ? *(int32_t*)((char*)cut + BL.offCutType) + 1 : 0)}});
                            g_looseBlades[i].at = now;
                        }
            }
        }
        if (gone || now - g_looseBlades[i].at > 5.0) g_looseBlades.erase(g_looseBlades.begin() + i);  // thrown: 5 s to land in one
        else i++;
    }
}
// The blades on what a hand holds
static void* BladesHeld(int h, Il2CppObject* go, double now) {
    static struct { Il2CppObject* go; GcHandle blades; double at; } was[2] = {};  // go: only compared
    auto& w = was[h];
    if (w.blades && w.go == go && now - w.at < 0.2) return il2cpp_gchandle_get_target(w.blades);
    FreeHandle(w.blades);
    void* arr = MeleeOf(KeyVrb(g_held[h].vrb), BL.type);
    w.go = go, w.at = now, w.blades = arr ? il2cpp_gchandle_new((Il2CppObject*)arr, false) : 0;
    return arr;
}
static void CutFrame(double now) {
    if (!BL.tried) ResolveBlades();
    if (!BL.ok) return;
    g_cutBodies.clear();
    g_cutItems.clear();
    for (int h = 0; h < 2; h++) {
        Il2CppObject* go = UAlive(g_held[h].vrb) ? KeyGo(KeyVrb(g_held[h].vrb)) : nullptr;
        // 59: the shared item it is, and its pose: the friend's game holds the part on its copy
        NetItem* ni = UAlive(go) ? NetByKey(KeyVrb(g_held[h].vrb)) : nullptr;
        CutItem ci = {ni && ni->mine ? ni->id : 0u, {}};
        if (ci.item) ci.pose = GoPose(go);
        void* arr = UAlive(go) ? BladesHeld(h, go, now) : nullptr;
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < n && i < 8; i++) {
            Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, i);
            int c = 0;
            Il2CppObject* list = UAlive(b) ? RefAt(b, BL.offCutting) : nullptr;
            ListAt(list, 0, &c);
            for (int k = 0; k < c && k < 8; k++)
                if (Il2CppObject* cut = ListAt(list, k, &c))
                    if (Il2CppObject* body = RefAt(cut, BL.offBody)) {
                        ci.type = (uint8_t)(BL.offCutType ? *(int32_t*)((char*)cut + BL.offCutType) + 1 : 0);
                        g_cutBodies.push_back(body), g_cutItems.push_back(ci);
                    }
        }
        if (ci.item && n) NoteBladeOut(ci.item, now);
    }
    RidesFrame(now);
}

// 59: the friend's blade is in an enemy's part (their grip packet says so)
static int g_bladeOutLogs = 0;
struct BladeIgnore {
    GcHandle blade = 0, col = 0, comp = 0;  // comp: the copy's MeleeBlade, to see when it's out
    uint32_t enemy, item = 0;
    uint8_t link;
    double seen;
};
// 59: where the part with the friend's blade in it belongs here: on their knife's copy, where it sits on the knife in their game
static bool BladeHold(uint32_t item, const Pose& rel, Pose* want) {
    NetItem* n = NetById(item);
    if (!n || n->mine || n->stored || !n->init || !CopyAlive(*n) || !HeldByPeer(*n)) return false;
    *want = PoseMul(CopyPose(*n), rel);
    return true;
}
// Is the copy's blade out of that part?
static bool BladeOut(const BladeIgnore& b, double now) {
    if (TEST_SWITCH("BLADEFOLLOW_OFF")) return true;
    NetItem* n = b.item ? NetById(b.item) : nullptr;
    // whatever happened: the friend's game has long let go
    if (now - b.seen > (n && n->mine && n->heldLocal ? 15.0 : 3.0)) return true;
    if (b.item) {
        // left in there, or pulled out by you: still inside until it's clear
        if (!n || (n->mine ? !n->heldLocal : !CopyAlive(*n) || (!HeldByPeer(*n) && !RideOf(b.item)))) return true;
    }
    Il2CppObject* bl = b.comp ? il2cpp_gchandle_get_target(b.comp) : nullptr;
    Il2CppObject* btr = UAlive(bl) ? CallObj0(H.mCompTransform, bl) : nullptr;
    EnemyInfo* e = EnemyByNet(b.enemy);
    Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
    if (!UAlive(btr) || !Alive(body)) return true;
    Vec3 p = GetPos(btr);
    float d2 = 1e9f;  // clear of every part: it's let through all of them
    for (int i = 0; i < kBodyLinks; i++) {
        Il2CppObject* l = BodyLink(body, i);
        Il2CppObject* ltr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (UAlive(ltr)) d2 = std::min(d2, Dist2(p, GetPos(ltr)));
    }
    if (d2 <= 0.3f * 0.3f) return false;
    // asked for each pair of colliders, 16 of them for a knife: said once
    static uint32_t saidItem = 0, saidEnemy = 0;
    static double saidAt = -1e9;
    if ((saidItem != b.item || saidEnemy != b.enemy || now - saidAt > 0.2) && LogMore(g_bladeOutLogs, 20))
        LOG("your friend's blade came out of an enemy (part %d): it touches it again (%.2f m clear)", b.link, sqrtf(d2));
    saidItem = b.item, saidEnemy = b.enemy, saidAt = now;
    return true;
}
static std::vector<BladeIgnore> g_bladeIgnores;
static int g_bladeIgnoreLogs = 0;
static void IgnorePair(const BladeIgnore& b, bool on) {
    Il2CppObject *x = il2cpp_gchandle_get_target(b.blade), *y = il2cpp_gchandle_get_target(b.col);
    if (!UAlive(x) || !UAlive(y)) return;
    void* a[3] = {x, y, &on};
    SafeInvoke(BL.mIgnore, nullptr, a, "letting a blade into an enemy");
}
// "your friend left a blade in an enemy", "you took Bayonet_M1917"
struct TakenBlade {
    uint32_t item, enemy;
    uint8_t link, type;
    bool in;              // the cut is made
    double until, tryAt;  // not made by then: as before; once it's in: when to look again whether it still is
    // for the log: since when it's in, whether it became a slice, the hardest pull sideways and what a slice takes
    double inAt = 0;
    bool stab = false, sliced = false;
    float pull = 0, need = 0;
};
static std::vector<TakenBlade> g_takenBlades;
static double g_bladeLook = 0;
static bool BladeTakeOn() {
    static const bool off = TEST_SWITCH("BLADETAKE_OFF");
    return !off && BL.takeOk;
}
static void TakeBlade(uint32_t item) {
    if (!BladeTakeOn()) return;
    BladeRide *r = g_rides.empty() ? nullptr : RideOf(item), theirs = {};
    // 29: "still can't really slice"
    static const bool hand = !TEST_SWITCH("HANDBLADE_OFF");
    for (size_t k = 0; k < g_enemies.size() && !r && hand; k++) {
        const EnemyInfo& e = g_enemies[k];
        if (!e.netId || !e.cutLinks || NowSec() - e.gripAt > 0.5) continue;
        for (int i = 0; i < kBodyLinks && !r; i++)
            if ((e.cutLinks >> i & 1) && e.cutItem[i] == item) theirs = {item, e.netId, (uint8_t)i, e.cutRel[i], e.gripAt, e.cutType[i]}, r = &theirs;
    }
    if (!r) return;
    static int logs = 0;
    if (r == &theirs && LogMore(logs, 20)) LOG("you take a blade out of your friend's hand while it's in an enemy (part %d): it's to stay in there (29)", r->link);
    for (auto& t : g_takenBlades)
        if (t.item == item) return;
    if (g_takenBlades.size() < 16) g_takenBlades.push_back({item, r->enemy, r->link, r->type, false, NowSec() + 1.0, 0});
}
static int CutsOf(Il2CppObject* blade) {
    int c = 0;
    if (UAlive(blade)) ListAt(RefAt(blade, BL.offCutting), 0, &c);
    return c;
}
// Where a blade from there goes into that part: its skin nearest to the handle
static Vec3 SkinPoint(Il2CppObject* link, Vec3 from, Vec3 none) {
    Il2CppObject* col = BL.mClosest && BL.offLinkCol ? RefAt(link, BL.offLinkCol) : nullptr;
    if (!UAlive(col)) return none;
    void* a[1] = {&from};
    Il2CppObject* r = SafeInvoke(BL.mClosest, col, a, "finding where a blade goes in");
    return r ? *(Vec3*)((char*)r + 0x10) : none;
}
static bool StickBlade(NetItem& n, Il2CppObject* link, uint8_t type) {
    Il2CppObject *col = RefAt(link, BL.offLinkCol), *vrb = RefAt(link, S.offLinkVrb), *surf = RefAt(link, BL.offLinkSurf);
    Il2CppObject *def = UAlive(surf) ? CallObj0(BL.mDef, surf) : nullptr, *rb = VrbBody(KeyVrb(n.key));
    if (!UAlive(col) || !UAlive(vrb) || !UAlive(def) || !UAlive(rb)) return false;
    void* arr = MeleeOf(n.key, BL.type);
    for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c && k < 8; k++) {
        Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, k);
        Il2CppObject* tr = UAlive(b) ? CallObj0(H.mCompTransform, b) : nullptr;
        if (!UAlive(tr)) continue;
        int had = CutsOf(b);
        if (had) return true;  // it cut in by itself
        Vec3 at = SkinPoint(link, GetPos(tr), GetPos(tr)), v = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin);
        int32_t how = type ? type - 1 : 0;
        void* a[6] = {col, vrb, &how, def, &at, &v};
        SafeInvoke(BL.mStart, b, a, "sticking a blade in an enemy");  // it looks along the blade: not through that part, no cut
        if (CutsOf(b) > had) return true;
    }
    return false;
}
// 59, "you can only pull it in and out, not slice"
static void SidewaysPull(TakenBlade& t, Il2CppObject* blade, Il2CppObject* cut) {
    static const bool off = TEST_SWITCH("SLICELOG_OFF");
    if (off || !cut) return;
    const bool stab = *(int32_t*)((char*)cut + BL.offCutType) == 0;
    if (!stab && t.stab && !t.sliced) {
        t.sliced = true;
        LOG("the blade you took over in an enemy slices now: it was a stab for %.1f s (59)", NowSec() - t.inAt);
    }
    t.stab |= stab;
    if (!stab || !BL.offCutJoint || !BL.offJoint || !BL.offSharp || !BL.offWeapon || !BL.offCutMat || !BL.offSlice || !BL.mForce || !BL.mEffect) return;
    Il2CppObject *vj = RefAt(cut, BL.offCutJoint), *w = RefAt(blade, BL.offWeapon), *mat = RefAt(cut, BL.offCutMat);
    Il2CppObject *j = UAlive(vj) ? RefAt(vj, BL.offJoint) : nullptr, *tr = CallObj0(H.mCompTransform, blade);
    if (!UAlive(j) || !UAlive(w) || !UAlive(mat) || !UAlive(tr)) return;
    Il2CppObject *f = SafeInvoke(BL.mForce, j, nullptr, "measuring a stuck blade"), *m = SafeInvoke(BL.mEffect, w, nullptr, "measuring a stuck blade");
    if (!f || !m) return;
    const Vec3 v = *(Vec3*)((char*)f + 0x10);
    const Quat q = GetRot(tr);
    const float rx = 1 - 2 * (q.y * q.y + q.z * q.z), ry = 2 * (q.x * q.y + q.w * q.z), rz = 2 * (q.x * q.z - q.w * q.y);  // its right: across the edge
    // one edge: only the pull towards it counts, its left; two: both ways; none: it never slices
    const int edges = BL.offEdges ? *(int32_t*)((char*)blade + BL.offEdges) : 2;
    const float across = v.x * rx + v.y * ry + v.z * rz, side = edges == 2 ? fabsf(across) : edges ? -across : 0, eff = *(float*)((char*)blade + BL.offSharp) * *(float*)((char*)m + 0x10);
    if (isfinite(side) && side > t.pull) t.pull = side;
    if (eff > 0) t.need = 500.0f / eff * *(float*)((char*)mat + BL.offSlice);
}
// What stops a stab in the game is the handle touching the Sosig: StartCut only lets the blade's own colliders through
static void SolidHandle(NetItem& n) {
    static const bool off = TEST_SWITCH("BLADEDEPTH_OFF");
    void* arr = off ? nullptr : MeleeOf(n.key, BL.type);
    std::vector<Il2CppObject*> steel;
    for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c && k < 8; k++) {
        Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, k);
        Il2CppObject* cols = UAlive(b) ? RefAt(b, BL.offColliders) : nullptr;
        for (uint32_t d = 0; cols && d < il2cpp_array_length(cols) && d < 8; d++) steel.push_back((Il2CppObject*)ArrayAt(cols, d));
    }
    if (steel.empty()) return;  // which is the blade isn't known: as before
    int pairs = 0;
    for (size_t j = g_bladeIgnores.size(); j-- > 0;) {
        BladeIgnore& b = g_bladeIgnores[j];
        if (b.item != n.id || std::find(steel.begin(), steel.end(), il2cpp_gchandle_get_target(b.blade)) != steel.end()) continue;
        IgnorePair(b, false);
        FreeHandle(b.blade), FreeHandle(b.col), FreeHandle(b.comp);
        g_bladeIgnores.erase(g_bladeIgnores.begin() + (long)j);
        pairs++;
    }
    static int logs = 0;
    if (pairs && LogMore(logs, 20)) LOG("its handle stops at the enemy again, only the blade goes in (%d colliders, 59)", pairs);
}
static void TakenFrame(double now) {
    for (size_t i = 0; i < g_takenBlades.size();) {
        TakenBlade& t = g_takenBlades[i];
        NetItem* n = NetById(t.item);
        bool done = !n || !n->mine || !UAlive(n->key);
        if (!done && t.in) {
            if (now < t.tryAt) { i++; continue; }  // looking a knife's parts up costs: 20 times a second is enough
            t.tryAt = now + 0.05;
            void* arr = MeleeOf(n->key, BL.type);
            int cuts = 0;
            for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c && k < 8; k++) {
                Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, k);
                const int had = CutsOf(b);
                cuts += had;
                int left = 0;
                if (had) SidewaysPull(t, b, ListAt(RefAt(b, BL.offCutting), 0, &left));
            }
            if (!cuts) {
                static int outs = 0;
                if (t.stab && LogMore(outs, 20)) LOG("the blade you took over is out of the enemy after %.1f s, %s; hardest pull sideways %.0f, it slices from about %.0f (59)", now - t.inAt, t.sliced ? "it sliced" : "only ever a stab", t.pull, t.need);  // out: it touches every part again, at once
                for (size_t j = g_bladeIgnores.size(); j-- > 0;) {
                    BladeIgnore& b = g_bladeIgnores[j];
                    if (b.item != t.item) continue;
                    IgnorePair(b, false);
                    FreeHandle(b.blade), FreeHandle(b.col), FreeHandle(b.comp);
                    g_bladeIgnores.erase(g_bladeIgnores.begin() + (long)j);
                }
                done = true;
            }
        } else if (!done && now >= t.tryAt) {
            t.tryAt = now + 0.03;
            EnemyInfo* e = EnemyByNet(t.enemy);
            Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
            Il2CppObject* l = Alive(body) ? BodyLink(body, t.link) : nullptr;
            static int logs = 0;
            if (UAlive(l) && StickBlade(*n, l, t.type)) {
                t.in = true, t.inAt = now;
                if (LogMore(logs, 20)) LOG("you took your friend's %s that was in an enemy (part %d): it's stuck in there in your game now too", NN(*n), t.link);
                SolidHandle(*n);
            } else if (!UAlive(l) || now > t.until) {
                if (LogMore(logs, 20)) LOG("you took your friend's %s that was in an enemy (part %d): the game didn't stick it in there again", NN(*n), t.link);
                SolidHandle(*n);
                done = true;
            }
        }
        if (done) g_takenBlades.erase(g_takenBlades.begin() + (long)i);
        else i++;
    }
}
// The other way: the friend took it
static void LeaveBlade(NetItem& n) {
    Il2CppObject* go = BladeTakeOn() && UAlive(n.key) ? KeyGo(n.key) : nullptr;
    void* arr = UAlive(go) ? MeleeOf(n.key, BL.type) : nullptr;
    for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c && k < 8; k++) {
        Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, k);
        for (int left = CutsOf(b), guard = 0; left > 0 && guard < 8; guard++) {
            Il2CppObject* cut = ListAt(RefAt(b, BL.offCutting), 0, &left);
            Il2CppObject* in = cut ? RefAt(cut, BL.offBody) : nullptr;
            if (!cut) break;
            Il2CppObject* whose = nullptr;
            for (auto& e : g_enemies) {
                Il2CppObject* body = in && e.netId && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
                for (int i = 0; i < kBodyLinks && Alive(body); i++) {
                    Il2CppObject* l = BodyLink(body, i);
                    Il2CppObject* tr = UAlive(l) && RefAt(l, S.offLinkVrb) == in ? CallObj0(H.mCompTransform, l) : nullptr;
                    if (UAlive(tr)) whose = body, NoteRide(n.id, e.netId, (uint8_t)i, PoseRel(GoPose(go), ReadPose(tr)), (uint8_t)(*(int32_t*)((char*)cut + BL.offCutType) + 1));
                }
            }
            // EndCut makes the wound bleed (SosigBody.AddBleeding), as pulling it out does
            static const bool once = !TEST_SWITCH("TAKEBLEED_OFF");
            float* bleeds = once && S.offBleedRate && Alive(whose) ? (float*)((char*)whose + S.offBleedRate) : nullptr;
            float was0 = bleeds ? *bleeds : 0;
            void* a[1] = {cut};
            SafeInvoke(BL.mEnd, b, a, "ending a cut the friend took over");
            if (bleeds) *bleeds = was0;
            int was = left;
            left = CutsOf(b);
            if (left >= was) break;
        }
    }
    g_bladeLook = 0;
}
static void FriendBladesFrame(double now) {
    if (!BL.tried) ResolveBlades();
    if (BladeTakeOn() && !g_takenBlades.empty()) TakenFrame(now);
    if (!BL.ok || !BL.offColliders || !BL.mIgnore || !BL.colType || TEST_SWITCH("BLADEIN_OFF")) return;
    // still in?
    for (size_t i = 0; i < g_bladeIgnores.size();) {
        BladeIgnore& b = g_bladeIgnores[i];
        EnemyInfo* e = EnemyByNet(b.enemy);
        if (e && (e->cutLinks >> b.link & 1) && now - e->gripAt < 0.25) b.seen = now;
        if (BladeRide* r = b.item ? RideOf(b.item) : nullptr) if (r->enemy == b.enemy) b.seen = now;
        for (auto& t : g_takenBlades) if (t.in && t.item == b.item) b.seen = now;  // yours now and stuck in it: TakenFrame says when it's out
        if (!UAlive(il2cpp_gchandle_get_target(b.blade)) || !UAlive(il2cpp_gchandle_get_target(b.col))) b.seen = -1e9;  // that copy is gone
        // 59: and only once the copy's blade is out of it: touching inside pushed the part away
        if (now - b.seen < 0.3 || !BladeOut(b, now)) {
            i++;
            continue;
        }
        IgnorePair(b, false);
        FreeHandle(b.blade);
        FreeHandle(b.col);
        FreeHandle(b.comp);
        g_bladeIgnores.erase(g_bladeIgnores.begin() + i);
    }
    static double again = 0;
    if (now - g_bladeLook < 0.05) return;
    g_bladeLook = now;
    // Unity forgets it when a collider is switched off and on: said again now and then
    if (now - again > 0.5) {
        again = now;
        for (auto& b : g_bladeIgnores) IgnorePair(b, true);
    }
    for (auto& e : g_enemies) {
        uint8_t cut = now - e.gripAt > 0.25 ? 0 : e.cutLinks, ride = 0;
        for (auto& r : g_rides)
            if (r.enemy == e.netId && now - r.at < kRideHold) ride |= (uint8_t)(1 << r.link);
        if (!(cut | ride) || !Alive(e.sosig)) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body)) continue;
        // Only the blade and the stabbed part were let through: the handle and the parts beside it still pushed
        static const bool all = !TEST_SWITCH("BLADEALL_OFF");
        std::vector<Il2CppObject*> flesh;
        Vec3 at[kBodyLinks];
        uint8_t there = 0;
        for (int i = 0; i < kBodyLinks; i++) {
            Il2CppObject* l = BodyLink(body, i);
            Il2CppObject* ltr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
            if (!UAlive(ltr)) continue;
            at[i] = GetPos(ltr), there |= 1 << i;
            if (!all && !((cut | ride) >> i & 1)) continue;
            Il2CppObject* lgo = CallObj0(H.mCompGameObject, l);
            void* cols = UAlive(lgo) ? GetComponentsDeep(lgo, BL.colType) : nullptr;
            for (uint32_t d = 0, nc = cols ? il2cpp_array_length(cols) : 0; d < nc && d < 16; d++) {
                Il2CppObject* y = (Il2CppObject*)ArrayAt(cols, d);
                if (UAlive(y) && std::find(flesh.begin(), flesh.end(), y) == flesh.end()) flesh.push_back(y);
            }
        }
        for (auto& n : g_net) {
            if (n.mine || n.lookalike || !UAlive(n.key)) continue;
            BladeRide* r = RideOf(n.id);
            bool rides = r && r->enemy == e.netId, held = cut && HeldByPeer(n);
            if (!rides && !held) continue;
            Il2CppObject* go = KeyGo(n.key);
            void* blades = UAlive(go) ? MeleeOf(n.key, BL.type) : nullptr;
            Il2CppObject* bl = nullptr;
            std::vector<Il2CppObject*> steel;
            auto add = [&](Il2CppObject* x) { if (UAlive(x) && std::find(steel.begin(), steel.end(), x) == steel.end()) steel.push_back(x); };
            for (uint32_t k = 0; blades && k < il2cpp_array_length(blades) && k < 4; k++) {
                Il2CppObject* one = (Il2CppObject*)ArrayAt(blades, k);
                Il2CppObject* btr = UAlive(one) ? CallObj0(H.mCompTransform, one) : nullptr;
                if (!UAlive(btr)) continue;
                bool near = rides;  // a held one: only near a part their blade is in
                for (int i = 0; i < kBodyLinks && !near; i++) near = (cut & there) >> i & 1 && Dist2(GetPos(btr), at[i]) <= 1.0f;
                if (!near) continue;
                bl = bl ? bl : one;
                Il2CppObject* bc = RefAt(one, BL.offColliders);
                for (uint32_t c = 0; bc && c < il2cpp_array_length(bc) && c < 8; c++) add((Il2CppObject*)ArrayAt(bc, c));
            }
            if (!bl) continue;
            void* cs = all ? MeleeOf(n.key, BL.colType) : nullptr;  // all of a gun with its bayonet
            for (uint32_t c = 0; cs && c < il2cpp_array_length(cs) && c < 40; c++) add((Il2CppObject*)ArrayAt(cs, c));
            int link = rides ? r->link : __builtin_ctz(cut), pairs = 0;
            for (Il2CppObject* x : steel)
                for (Il2CppObject* y : flesh) {
                    bool known = false;
                    for (auto& b : g_bladeIgnores)
                        if (il2cpp_gchandle_get_target(b.blade) == x && il2cpp_gchandle_get_target(b.col) == y) { b.seen = now, known = true; break; }
                    if (known || g_bladeIgnores.size() >= 1024) continue;
                    BladeIgnore b;
                    b.blade = il2cpp_gchandle_new(x, false);
                    b.col = il2cpp_gchandle_new(y, false);
                    b.enemy = e.netId, b.link = (uint8_t)link, b.seen = now;
                    b.comp = il2cpp_gchandle_new(bl, false), b.item = n.id;
                    IgnorePair(b, true);
                    g_bladeIgnores.push_back(b);
                    pairs++;
                }
            if (pairs && LogMore(g_bladeIgnoreLogs, 20)) LOG("your friend's blade is in an enemy (part %d): it goes in here too (%d colliders let through)", link, pairs);
        }
    }
}

static std::unordered_map<uint32_t, double> g_usedHere;  // the friend's items in a recycler here, and when last seen (world.inc)

static bool RestsTheirs(const NetItem& n, double now) {  // lies where it lay, and nothing new was heard of it
    return n.kind == NK_WORLD && n.curKind == NK_WORLD && n.init && !n.stored && !n.lookalike && !n.nudge.free && !n.noGrab && !n.ride && n.nadeKind < 0 && n.pending.empty() && !n.roundsDirty && n.mirror.empty() && n.chambers.empty() &&
           !(n.unplaced > 0) && now - n.nudgeStill > 1 && now - n.madeAt > 3 && now - n.eatenAt > 3 && UAlive(n.key);
}
static void FriendItems(double now, float dt) {
    if (Crowded()) for (auto& n : g_net) n.idles = !n.mine && (g_netFrameNo + n.id) % kCrowdTurn && RestsTheirs(n, now);
    else for (auto& n : g_net) n.idles = false;
    double making = 0;  // s, this frame
    for (auto& n : g_net) {
        if (n.mine || n.idles) continue;
        Who who(n.who);
        // a new snapshot: at once when an attachment came on or off, else when it's out of their hands
        static const bool chipWaits = !TEST_SWITCH("CHIPKEEP_OFF");
        if (!n.pending.empty() && now - n.lastReplace > 0.2 && (n.pendingNow || !HeldByPeer(n)) && !(chipWaits && UAlive(n.key) && ChipInSlot(n.id)) && (n.pendingNow || !HandOnCopy(n)) && making < kSpread) {
            TIMED_D("items: making theirs");
            const double t0 = NowSec();
            ApplyPending(n, now);
            making += NowSec() - t0;
        }
        if (!n.lookalike && !n.setOffSent && !UAlive(n.key) && now - n.lastReplace > 0.5 && now - n.lastWant > 2.0) {  // our copy got lost
            n.lastWant = now;
            auto used = g_usedHere.find(n.id);
            To to(n.who);
            SendSmall(used != g_usedHere.end() && now - used->second < 5.0 ? NM_USED : NM_WANT, n.id, n.epoch);
        }
    }
    for (auto& n : g_net)
        if (!n.mine && !n.idles) {
            Who who(n.who);
            FollowNade(n), PlaceCopy(n, dt, 0);
        }
    { TIMED_D("items: theirs, what's in them"); NudgeKids(); }
    { TIMED_D("items: theirs, settling"); SettleFrame(NowSec()); }
    for (auto& n : g_net) {  // what's in their hands or on them can't be grabbed (only changed when that changes)
        if (n.mine || n.lookalike || n.idles) continue;
        Who who(n.who);
        bool off = UAlive(n.key) && ((KeptByPeer(n) && !BeltOpen(n)) || VendoKeeps(n));
        // a scope joined to it a moment after it was made: there's a group now that can be grabbed
        bool regrouped = (off || (g_netFrameNo + n.id) % 16 == 0) && GroupLedBy(n) != n.grabGroup;
        if (regrouped || PartnerStale(n) || off != n.noGrab || (off && n.noGrabKey != n.key) || (!off && UAlive(n.key) && n.reachKey != n.key)) SetGrabbable(n, !off, true);
    }
    for (auto& n : g_net) {
        if (n.mine || n.idles || n.lookalike || !UAlive(n.key)) continue;
        Who who(n.who);
        // while they press rounds out, ours are only models that follow theirs
        if (n.roundsDirty && (!n.ownHidden || now - n.roundsAt > 0.5 || now - n.roundsFirst > 3.0)) ApplyRounds(n);
        if (!n.stored) {
            ApplyParts(n, now, dt, HeldByPeer(n));
            ApplyThreads(n, now, dt);
            ApplySwitches(n);
            ApplyChambers(n, now);
        }
        MoveMirror(n, now, dt);
    }
    { TIMED_D("items: theirs, led"); LeadsFrame(now, dt); }
}

// Something lying around by itself: not in a pocket or a gun, not an enemy's, not shared yet
static bool IsLeftover(Il2CppObject* o);
static bool NetFreeStanding(Il2CppObject* st) {
    if (IsLeftover(StorableVrb(st))) return false;  // on its way out: 63
    if (!NA.ok || !NA.offInStorage || !S.lootOk || !UAlive(st) || ItemStorable(st) != st || RefAt(st, NA.offInStorage) || IsSpentRound(st) || IsWeenieThing(st)) return false;
    Il2CppObject* vrb = StorableVrb(st);
    return UAlive(vrb) && KeyVrb(vrb) == vrb && !NetByKey(vrb) && !EnemysThing(st);
}

// An enemy's: carried, worn or dropped by one (shared with that enemy, not by itself)
static bool EnemysThing(Il2CppObject* st) {
    if (g_many) return g_many->enemys.count(st) != 0;
    for (auto& b : g_belongings)
        if (il2cpp_gchandle_get_target(b.item) == st) return true;
    return false;
}

// Shared already, by itself or as part of something shared
static bool NetSharedAlready(Il2CppObject* st) {
    Il2CppObject* vrb = UAlive(st) ? StorableVrb(st) : nullptr;
    return UAlive(vrb) && (NetByKey(vrb) || NetByKey(KeyVrb(vrb)));
}

// The friend left this place: their game unloaded it, and with it everything of theirs that lay here
static void DropCarriedAway(bool hub) {
    static const bool off = TEST_SWITCH("CARRIEDLEFT_OFF");
    if (off) return;
    std::vector<uint32_t> ids, loose, kept;
    for (auto& n : g_net) {
        if (!Theirs(n) || NowSec() - n.lastPoseRecv < 1.0) continue;  // just told: they're coming back
        const NetItem *root = &n, *up = nullptr;
        for (int i = 0; i < 4 && root && !root->mine && root->kind == NK_ITEM; i++) up = root, root = NetById(root->parent);
        bool carried = root && !root->mine && (root->kind == NK_LEFT || root->kind == NK_RIGHT || root->kind == NK_BODY || root->kind == NK_HIDDEN);
        // 105: yours, only touched last by them, and they may not store: their game leaves it to you
        if (!carried && hub && root && root->kind == NK_WORLD && HostKeeps(n) && !HostLetsStorage()) kept.push_back(n.id);
        else if (carried || (hub && root && !root->mine && root->kind == NK_WORLD)) ids.push_back(n.id);
        else if (up == &n && (!root || root->mine) && !n.lookalike && UAlive(n.key)) loose.push_back(n.id);  // in something of yours, or in nothing
    }
    for (uint32_t id : ids) RemoveNet(id, true);
    for (uint32_t id : loose) MakeMine(id);
    for (uint32_t id : kept) {
        if (NetItem* n = NetById(id)) LOG("105: your friend left the Hub; %s is yours and stays here", NN(*n));
        MakeMine(id);
    }
    if (ids.size() + loose.size()) LOG("your friend left: %d thing(s) they carried went with them, %d left in things of yours are yours now (109)", (int)ids.size(), (int)loose.size());
}
static void TakeOverLeftBehind(bool first, bool hub) {
    DropCarriedAway(hub);
    if (hub && !TEST_SWITCH("HUBLEFT_OFF")) {
        std::vector<uint32_t> ids;
        for (auto& n : g_net)
            if (Theirs(n) && n.kind == NK_WORLD && (HostLetsStorage() || !HostKeeps(n))) ids.push_back(n.id);  // 105: the rest is made yours in a moment
        for (uint32_t id : ids) RemoveNet(id, true);
        if (!ids.empty()) LOG("your friend left the Hub: %d thing(s) of theirs left lying here went into the storage with them", (int)ids.size());
        return;
    }
    if (FriendsIn() > 1 && !LeadsHere()) return;  // somebody with a lower number is here too: they look after them
    int many = 0, total = 0;
    for (auto& n : g_net) {
        if (!Theirs(n) || n.lookalike || n.kind != NK_WORLD || !UAlive(n.key)) continue;
        total++;
        if (many >= 4) continue;  // a few a frame
        many++;
        MakeMine(n.id);
        if (n.mine) SettleSoft(n.key, true);  // L1: a dead friend's things lie in a heap
    }
    if (total && first) LOG("your friend left this place: %d thing(s) of theirs lying here are yours to look after now", total);
}

// The friend was here, left and came back: their game forgot what's ours
static void TellReturned(uint32_t scene) {  // g_who
    To to(g_who);
    static PerFriend<std::vector<uint32_t>> todoOf;
    std::vector<uint32_t>& todo = todoOf[g_who];
    PER_FRIEND(uint32_t, level, 0);
    PER_FRIEND(int, seen, 0);  // 0: not been here with us, 1: here, 2: gone again
    PER_FRIEND(double, goneAt, 0);
    PER_FRIEND(bool, tookOver, false);
    if (level != g_netLevel) level = g_netLevel, seen = 0, todo.clear();
    if (!PeerLive() || !E.peerSession) return;
    bool here = g_remote.sceneHash == scene;
    // 1.5 s: going on to the next level together, we follow them within a moment ourselves
    if (!here && seen == 2 && NowSec() - goneAt > 1.5 && g_netFrameNo % 4 == 0 && !TEST_SWITCH("LEFT_OFF")) TakeOverLeftBehind(!tookOver, R.Hub && InHub()), tookOver = true;
    if (here && seen == 2) {
        g_metAt[g_who] = NowSec();
        todo.clear();
        for (auto& n : g_net)
            if (n.mine) todo.push_back(n.id);
        if (!todo.empty()) LOG("your friend is back: telling them about %d shared items", (int)todo.size());
    }
    if (here) seen = 1;
    else if (seen == 1) seen = 2, goneAt = NowSec(), tookOver = false;
    if (!here || todo.empty() || g_netFrameNo % 2) return;
    NetItem* n = NetById(todo.back());
    todo.pop_back();
    if (n && n->mine && UAlive(n->key)) SendSpawnOrState(*n, NM_SPAWN, nullptr), n->roundsHash = 0;
}

// ==== a sandbox: what was there before the two of you could see each other's things ====
struct SandboxThing { GcHandle h; uint32_t def; Vec3 pos; };
typedef std::vector<std::pair<uint32_t, Vec3>> SandboxList;
static std::vector<Il2CppObject*> AllOf(Il2CppObject* type, bool inactive);  // world.inc
static PerFriend<std::vector<SandboxThing>> g_sandListOf;
#define g_sandList g_sandListOf[g_who]  // as told
static PerFriend<std::vector<GcHandle>> g_sandShareOf;
#define g_sandShare g_sandShareOf[g_who]     // what they lack: one a frame
static PerFriend<SandboxList> g_sandTheirsOf;
#define g_sandTheirs g_sandTheirsOf[g_who]
static PerFriend<bool> g_sandWaitingOf;
#define g_sandWaiting g_sandWaitingOf[g_who]
static double g_sandAfter = 8.0;  // s; until everything that belongs here has turned up
static double g_sandEvery = 15.0;  // s; compared again: what one of you put down unshared since
static PerFriend<uint32_t> g_sandToldOf;
#define g_sandTold g_sandToldOf[g_who]
static PerFriend<uint32_t> g_sandLevelOf;
#define g_sandLevel g_sandLevelOf[g_who]
// Lists are numbered: an answer counts only for the list it answers (the indices are into it)
static PerFriend<uint32_t> g_sandSeqOf;
#define g_sandSeq g_sandSeqOf[g_who]
static PerFriend<uint32_t> g_sandTheirSeqOf;
#define g_sandTheirSeq g_sandTheirSeqOf[g_who]
static PerFriend<double> g_sandToldAtOf(-1e9);
#define g_sandToldAt g_sandToldAtOf[g_who]
static PerFriend<bool> g_sandAnsweredOf(true);
#define g_sandAnswered g_sandAnsweredOf[g_who]  // the next list waits for the answer to the last, or 5 s
static PerFriend<bool> g_sandFirstOf(true);
#define g_sandFirst g_sandFirstOf[g_who]     // the list right after meeting: what's lacking is shared at once
// Later lists: only what's lacking twice in a row is shared
static PerFriend<std::vector<GcHandle>> g_sandLackedBeforeOf;
#define g_sandLackedBefore g_sandLackedBeforeOf[g_who]
static PerFriend<uint32_t> g_sandStartedAtOf;
#define g_sandStartedAt g_sandStartedAtOf[g_who]

// fromScene: searches the scene (slow, ~3 ms; once per meeting)
static std::vector<SandboxThing> SandboxThings(bool pin, bool fromScene) {
    std::vector<SandboxThing> out;
    TIMED_D("items: sandbox list");
    std::vector<std::pair<Il2CppObject*, uint32_t>> all;  // the second: its type, 0: not looked up yet
    if (fromScene) for (Il2CppObject* o : AllOf(IT.storableType, false)) all.push_back({o, 0});
    else
        for (auto& r : g_storables)
            if (Il2CppObject* o = il2cpp_gchandle_get_target(r.h)) all.push_back({o, r.known ? r.def : 0});
    LookMany many;
    for (auto& a : all) {
        Il2CppObject* st = a.first;
        if (out.size() >= 1500 || !NetFreeStanding(st) || NetIsOurCopy(st)) continue;
        uint32_t d = a.second, o = 0;
        if (!d) ItemIdentity(st, &d, &o, nullptr, 0);
        if (d) out.push_back({pin ? il2cpp_gchandle_new(st, false) : 0, d, GetPos(CallObj0(H.mCompTransform, st))});
    }
    return out;
}
// Which of theirs we have nothing for: as many of each type as they have more than we do, those farthest from any of ours
static std::vector<uint16_t> SandboxLack(const SandboxList& theirs, const std::vector<SandboxThing>& ours) {
    std::unordered_map<uint32_t, int> more;
    for (auto& t : theirs) more[t.first]++;
    for (auto& o : ours) more[o.def]--;
    std::unordered_map<uint32_t, std::vector<Vec3>> oursOf;  // by type: no 1500 x 1500
    for (auto& o : ours)
        if (more.count(o.def) && more[o.def] > 0) oursOf[o.def].push_back(o.pos);
    std::vector<std::pair<float, uint16_t>> far;
    for (size_t i = 0; i < theirs.size(); i++) {
        if (more[theirs[i].first] <= 0) continue;
        float best = 1e18f;
        for (const Vec3& o : oursOf[theirs[i].first]) {
            float x = o.x - theirs[i].second.x, y = o.y - theirs[i].second.y, z = o.z - theirs[i].second.z, d = x * x + y * y + z * z;
            if (d < best) best = d;
        }
        far.push_back({-best, (uint16_t)i});
    }
    std::sort(far.begin(), far.end());
    std::vector<uint16_t> out;
    for (auto& f : far)
        if (more[theirs[f.second].first]-- > 0) out.push_back(f.second);
    return out;
}
static PerFriend<bool> g_sandTheirFirstOf;
#define g_sandTheirFirst g_sandTheirFirstOf[g_who]  // their list was the one right after meeting: answered from a scene search
static void OnSandboxList(Rd& r, uint32_t seq, uint32_t first) {
    SandboxList l;
    for (int n = r.u16(); n > 0 && !r.bad; n--) {
        uint32_t d = r.u32();
        Vec3 p;
        p.x = r.f(), p.y = r.f(), p.z = r.f();
        l.push_back({d, p});
    }
    if (r.bad) return;
    g_sandTheirs.swap(l);
    g_sandTheirSeq = seq;
    g_sandTheirFirst = first == 1;
    g_sandWaiting = true;
}
static void OnSandboxLack(Rd& r, uint32_t seq) {
    if (seq != g_sandSeq) return;  // answers an older list of ours
    g_sandAnswered = true;
    std::vector<GcHandle> lacked;
    for (int n = r.u16(); n > 0; n--) {
        uint16_t i = r.u16();
        if (r.bad) break;
        if (i >= g_sandList.size() || !g_sandList[i].h) continue;
        Il2CppObject* o = il2cpp_gchandle_get_target(g_sandList[i].h);
        bool before = false;
        for (GcHandle h : g_sandLackedBefore)
            if (il2cpp_gchandle_get_target(h) == o) before = true;
        if (g_sandFirst || before) g_sandShare.push_back(g_sandList[i].h), g_sandList[i].h = 0;
        else lacked.push_back(il2cpp_gchandle_new(o, false));
    }
    for (GcHandle h : g_sandLackedBefore) il2cpp_gchandle_free(h);
    g_sandLackedBefore.swap(lacked);
    g_sandFirst = false;
}
static Wr SandboxMsg(uint8_t type, size_t n, uint32_t seq, uint32_t first = 0) {
    Wr w;
    w.u8(type);
    w.u32(first), w.u32(seq), w.u32(g_netLevel);  // in the id's and the epoch's place
    w.u16((uint16_t)n);
    return w;
}
static void SandboxFrame(uint32_t scene, double now) {  // with g_who (one of the two has the lowest number here: else it would be shared twice)
    To to(g_who);
    if (g_sandLevel != g_netLevel) {
        g_sandLevel = g_netLevel;
        for (auto& t : g_sandList) FreeHandle(t.h);
        for (GcHandle h : g_sandShare) il2cpp_gchandle_free(h);
        g_sandList.clear(), g_sandShare.clear();
        g_sandTold = 0;
        g_sandWaiting = false;
        g_sandAnswered = true;
        g_sandFirst = true;
        for (GcHandle h : g_sandLackedBefore) il2cpp_gchandle_free(h);
        g_sandLackedBefore.clear();
    }
    bool together = PeerLive() && E.peerSession && g_remote.sceneHash == scene && (LeadsHere() || LeadIsHere());
    if (!together) g_sandTold = 0;
    if (!g_sandShare.empty()) {
        Il2CppObject* st = il2cpp_gchandle_get_target(g_sandShare.back());
        il2cpp_gchandle_free(g_sandShare.back());
        g_sandShare.pop_back();
        if (NetFreeStanding(st)) ShareItem(st, "your friend hasn't got it");
    }
    if (!together || now - g_itemSceneSince < g_sandAfter || !InSandbox(scene) || !g_newItems.empty()) return;
    bool meeting = g_sandTold != E.peerSession;
    bool again = now - g_sandToldAt > g_sandEvery && (g_sandAnswered || now - g_sandToldAt > g_sandEvery + 5.0) &&
                 (g_storablesStarted != g_sandStartedAt || !g_sandLackedBefore.empty());  // nothing new: nothing to compare
    if (meeting || again) {
        if (meeting) g_sandFirst = true;
        g_sandTold = E.peerSession;
        g_sandToldAt = now;
        g_sandAnswered = false;
        g_sandStartedAt = g_storablesStarted;
        for (auto& t : g_sandList) FreeHandle(t.h);
        g_sandList = SandboxThings(true, meeting);
        Wr w = SandboxMsg(NM_LIST, g_sandList.size(), ++g_sandSeq, meeting ? 1 : 0);
        for (auto& t : g_sandList) w.u32(t.def), w.f(t.pos.x), w.f(t.pos.y), w.f(t.pos.z);
        MsgSend(w.s);
    } else if (g_sandWaiting) {
        g_sandWaiting = false;
        std::vector<SandboxThing> ours = SandboxThings(false, g_sandTheirFirst);
        std::vector<uint16_t> lack = SandboxLack(g_sandTheirs, ours);
        PER_FRIEND(int, lastLack, -1);
        if (!lack.empty() || lastLack != 0)  // said once when all is well, then only when something's missing
            NLOG("sandbox: your friend has %d unshared things lying around, you have %d; %d of theirs aren't here", (int)g_sandTheirs.size(), (int)ours.size(), (int)lack.size());
        lastLack = (int)lack.size();
        Wr w = SandboxMsg(NM_LACK, lack.size(), g_sandTheirSeq);
        for (uint16_t i : lack) w.u16(i);
        MsgSend(w.s);
    }
}

static void DriftLog(double now);
static void LooseLootFrame(uint32_t scene, double now);  // looseloot.inc
static void NetFrame(Il2CppObject* player, uint32_t scene, float dt) {
    if (!NetOn()) return;
    StorablesFrame();
    if (player != g_netPlayer) {
        FreeHandle(g_netPlayerPin);
        g_netPlayer = player;
        if (player) g_netPlayerPin = il2cpp_gchandle_new(player, false);
    }
    g_netSeq++;
    g_netFrameNo++;
    // Shared items belong to a place: this scene, and in a run this level of it
    uint32_t level = scene * 31u + (uint32_t)g_levelSeedNow;  // 0 outside a level
    if (level != g_netLevel) {  // a new place: everything shared before stays behind
        for (auto& n : g_net) FreeCopy(n, !n.mine);
        g_net.clear();
        ForgetGoneCopies(-1);  // all of them
        g_lootHeard.clear();
        g_sameSaid.clear();
        g_sameDone.clear();
        g_copyWells.clear();
        ForgetPockets();
        g_netLevel = level;
        g_levelSince = NowSec();
        NlogLevel();
        for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h);
        g_dynamic.clear();
        ForgetBoxed();
        for (auto& w : g_offLater) il2cpp_gchandle_free(w.h);
        g_offLater.clear();
    }
    EachFriend([] {
    if (!g_early.empty() && g_earlyLevel == g_netLevel) {  // the friend was here first
        NLOG("reading %d item messages your friend sent while you were on the way", (int)g_early.size());
        std::vector<std::string> msgs;
        msgs.swap(g_early);
        g_earlyBytes = 0;
        for (auto& m : msgs) NetOnMessage(m);
    }
    });
    if (!g_goneCopies.empty()) ForgetGoneCopies(3.0);
    if (!g_keptAsk.empty()) KeptAskFrame(NowSec());
    { TIMED_D("items: belongings"); WatchBelongings(); }
    for (int h = 0; h < 2; h++)  // what you brought along in your hands
        if (UAlive(g_held[h].vrb) && !NetByKey(g_held[h].vrb) && !NetByKey(KeyVrb(g_held[h].vrb)) && UAlive(g_held[h].storable))
            NetRegister(g_held[h].vrb, nullptr, "in your hand");
    double now = NowSec();
    { TIMED_D("items: returned"); EachFriend([&] { TellReturned(scene); }); }
    EachFriend([&] { SandboxFrame(scene, now); });
    if (!Staged(3)) return;  // 170: only in the first frames with somebody
    LooseLootFrame(scene, now);
    { TIMED_D("items: what you wear"); if (player) ShareWorn(player, now); }
    { TIMED_D("items: joined"); TakeJoined(); }
    { TIMED_D("items: loading"); LoadingFrame(now); }
    { TIMED_D("items: given"); NoteGiven(now); }
    for (auto& n : g_net)  // a grab nobody has answered: it or the answer was lost when a game connected anew
        if (Unanswered(n) && now - n.claimSaid > 1.0) n.claimSaid = now, SendSmall(NM_CLAIM, n.id, n.epoch);
    { TIMED_D("items: yours"); OwnItems(now); }
    if (!Staged(4)) return;
    LeftoversFrame(now);
    { TIMED_D("items: carrying"); CarryFrame(now); }
    { TIMED_D("items: places sent"); SendNetPoses(); }
    { TIMED_D("items: pushing"); NudgeFrame(now); }
    { TIMED_D("items: held"); HeldFrame(now, dt); }
    if (!Staged(5)) return;
    { TIMED_D("items: hands"); HandBodyFrame(now); }
    { TIMED_D("items: theirs"); FriendItems(now, dt); }
    PinsFrame(now);
    DriftLog(now);
}

// Every 10 s: how far the friend's things lying in the world are from where their game has them (what was last sent)
static void DriftLog(double now) {
    static double last = 0;
    static int lastOff = -1, lines = 0;
    static uint32_t level = 0;
    static std::unordered_map<uint32_t, Vec3> prev;
    if (level != g_netLevel) level = g_netLevel, prev.clear();
    if (now - last < 10.0 || lines >= 60) return;
    last = now;
    int copies = 0, off = 0;
    float worst = 0;
    const char* worstName = "";
    for (auto& n : g_net) {
        if (n.mine || n.lookalike || n.stored || n.kind != NK_WORLD || !n.init || !UAlive(n.key)) continue;
        Vec3& was = prev[n.id];  // where they had it 10 s ago: if that changed, it's on its way, not at rest
        bool moved = fabsf(was.x - n.target.px) + fabsf(was.y - n.target.py) + fabsf(was.z - n.target.pz) > 0.001f;
        was = {n.target.px, n.target.py, n.target.pz};
        if (moved) continue;
        copies++;
        Vec3 c = GetPos(CallObj0(H.mCompTransform, n.key));
        float dx = c.x - n.target.px, dy = c.y - n.target.py, dz = c.z - n.target.pz, d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d > 0.05f) off++;
        if (d > worst) worst = d, worstName = n.name;
    }
    if (off == lastOff) return;  // said when it changes
    lastOff = off;
    lines++;
    if (copies) LOG("your friend's things lying here: %d, %d more than 5 cm from where they have them (worst %s, %.2f m)", copies, off, worstName[0] ? worstName : "?", worst);
}

static void KeepItemsInSight() {
    for (auto& n : g_net) {
        if (n.mine || n.stored || n.lookalike || !UAlive(n.key)) continue;
        Il2CppObject* go = KeyGo(n.key);
        if (UAlive(go)) KeepInSight(GetComponent(go, SI.type));
    }
}

// A copy of the friend's gun was just made here
static bool PartOfNewCopy(Il2CppObject* storable, Il2CppObject* v, Il2CppObject* go) {
    static const bool off = TEST_SWITCH("OWNPART_OFF");
    if (!IsAttachment(v) || (!off && GrabbedNow(storable))) return false;
    double now = NowSec();
    std::string ref;
    for (auto& n : g_net) {
        if (n.mine || n.lookalike || now - n.madeAt > 1.0 || !UAlive(n.key) || n.madeFrom.empty()) continue;
        Vec3 a = GetPos(KeyTransform(v)), b = VAdd(a, GetPos(KeyTransform(n.key)), -1.f), d = VAdd(a, n.madeWhere, -1.f);
        if (VDot(b, b) > 1.5f * 1.5f && VDot(d, d) > 1.5f * 1.5f) continue;
        if (ref.empty()) {
            Il2CppObject* def = StorableItemDef(storable);
            Il2CppString* s = NA.offAssetRef && def ? *(Il2CppString**)((char*)def + NA.offAssetRef) : nullptr;
            if (s) ref = ManagedToUtf8(s);
            if (ref.empty()) return false;
        }
        size_t named = n.madeFrom.find(ref);
        if (named != std::string::npos && !off && DefHashOfKey(v, nullptr, 0) == n.defHash) named = n.madeFrom.find(ref, named + ref.size());
        if (named == std::string::npos) continue;
        char nm[64] = "";
        ObjName(go, nm, sizeof(nm));
        NLOG("%s belongs to the copy of your friend's %s (not yours)", nm, NN(n));
        n.restored.push_back(il2cpp_gchandle_new(go, false));
        NetItem::Companion c;  // carried along until the game attaches it
        c.h = il2cpp_gchandle_new(v, false);
        c.origKin = GetVrbKinematic(v);
        c.rel = PoseRel(GoPose(KeyGo(n.key)), GoPose(go));
        SetVrbKinematic(v, true);
        n.companions.push_back(c);
        return true;
    }
    return false;
}

// Something that just appeared right at an item you hold (a round thrown out when you rack a gun): share it too
static bool NetCameOutOfHeldItem(Il2CppObject* storable) {
    if (!NetOn() || !UAlive(storable)) return false;
    Il2CppObject* v = StorableVrb(storable);
    if (!UAlive(v) || KeyVrb(v) != v || NetByKey(v)) return false;
    Il2CppObject* go = CallObj0(H.mCompGameObject, storable);
    if (IsOurCopyObject(go) || InStorage(storable) || BeingUsedUp(v) || PartOfNewCopy(storable, v, go)) return false;
    for (int h = 0; h < 2; h++)  // the item in your hand itself, starting up: it's shared as held
        if (g_held[h].storable == storable) return false;
    for (auto& n : g_net)
        if (UAlive(n.key) && (KeyGo(n.key) == go || KeyStorable(n.key) == storable)) return false;
    Vec3 p = GetPos(CallObj0(H.mCompTransform, storable));
    for (auto& n : g_net) {
        if (!n.mine || !n.heldLocal || !UAlive(n.key)) continue;
        Vec3 k = GetPos(KeyTransform(n.key));
        float dx = p.x - k.x, dy = p.y - k.y, dz = p.z - k.z;
        if (dx * dx + dy * dy + dz * dz < 0.5f * 0.5f) return true;
    }
    return false;
}

// The shared item a transform belongs to (a sound's, a muzzle's)
static NetItem* NetItemAt(Il2CppObject* t) {
    if (!NetOn() || !UAlive(t) || !IT.mIsChildOf) return nullptr;
    auto under = [&](Il2CppObject* root) {
        return UAlive(root) && (t == root || ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(
                                                  IT.mIsChildOf))(t, root, IT.mIsChildOf));
    };
    for (auto& n : g_net) {  // its own object first (a magazine in a gun is under the gun's group too)
        Il2CppObject* go = n.lookalike ? nullptr : KeyGo(n.key);
        if (UAlive(go) && under(CallObj0(U.mGoGetTransform, go))) return &n;
    }
    for (auto& n : g_net)
        if (!n.lookalike && UAlive(n.key) && KeyVrb(n.key) == n.key && under(KeyTransform(n.key))) return &n;
    return nullptr;
}

// A copy of the friend's let go of just now that this transform is part of
static bool GoneCopyAt(Il2CppObject* t) {
    if (g_goneCopies.empty() || !UAlive(t) || !IT.mIsChildOf) return false;
    ForgetGoneCopies(3.0);
    for (auto& g : g_goneCopies) {
        Il2CppObject* k = il2cpp_gchandle_get_target(g.h);
        Il2CppObject* go = UAlive(k) ? KeyGo(k) : nullptr;
        Il2CppObject* root = UAlive(go) ? CallObj0(U.mGoGetTransform, go) : nullptr;
        if (UAlive(root) && (t == root || ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(t, root, IT.mIsChildOf))) return true;
    }
    return false;
}

static uint32_t NetIdOfStorable(Il2CppObject* storable) {
    if (!NetOn() || !storable) return 0;
    Il2CppObject* v = StorableVrb(storable);
    NetItem* n = NetByKey(v);
    if (!n) n = NetByKey(KeyVrb(v));
    return n ? n->id : 0;
}

static bool NetHasRealCopy(uint32_t id) {
    NetItem* n = id ? NetById(id) : nullptr;
    return n && !n->mine && CopyAlive(*n);
}

// Whether a storable is (part of) one of our copies of the friend's items
static bool InStorage(Il2CppObject* st) { return NA.offInStorage && RefAt(st, NA.offInStorage); }
static bool NetIsOurCopy(Il2CppObject* storable) {
    if (!NA.ok || !UAlive(storable)) return false;
    if (IsOurCopyObject(CallObj0(H.mCompGameObject, storable))) return true;
    NetItem* n = NetByKey(KeyVrb(StorableVrb(storable)));
    return n && !n->mine;
}

#include "nudge.inc"  // 120: pushing what the friend put down
#include "heldforce.inc"  // 120, 122: what a hand holds, as a force in both games
// Where a shape is nearest to p
static const MethodInfo* g_shapeOnTest = nullptr;
static bool ShapeNear(Il2CppObject* s, Vec3 p, Vec3* at, const char* what) {
    void* a[1] = {&p};
    Il2CppObject* r = BL.mClosest ? SafeInvoke(BL.mClosest, s, a, what) : nullptr;
    if (!r) return false;
    *at = *(Vec3*)((char*)r + 0x10);
    if (Dist2(*at, p) > 1e-8f) return true;
    static const bool off = TEST_SWITCH("SHAPEOFF_OFF");
    static const MethodInfo* on = U.Collider ? FindMethod(U.Collider, "get_enabled", 0) : nullptr;
    static const MethodInfo* inTree = U.GameObject ? FindMethod(U.GameObject, "get_activeInHierarchy", 0) : nullptr;
    const MethodInfo* isOn = g_shapeOnTest ? g_shapeOnTest : on;
    if (off || !isOn) return true;
    Il2CppObject* go = inTree ? CallObj0(H.mCompGameObject, s) : nullptr;
    if (((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(isOn))(s, isOn) && (!UAlive(go) || ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(inTree))(go, inTree))) return true;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("120: a hand isn't on a shape that's switched off (%s)", what);
    return false;
}
#include "handbody.inc"   // the friend's empty hands, solid

static void InstallLoadHook();  // loading.inc
static void InstallSpeedload();  // speedload.inc
static void InstallNades();     // grenades.inc
static void InstallClips();     // clips.inc
static void InstallCatchSlap();  // partmore.inc
// The game's magazine wells leave our copies alone (both are Unity messages: a swap sees them)
static void InstallNetHooks() {
    Il2CppClass* W = FindClass("Footlong", "MagazineWell");
    Il2CppClass* T = FindClass("Footlong", "MagazineWellTrigger");
    const MethodInfo* u = W ? FindMethod(W, "Update", 0) : nullptr;
    const MethodInfo* t = T ? FindMethod(T, "OnTriggerEnter", 1) : nullptr;
    if (T) g_offTriggerWell = FieldOff(T, "magazineWell");
    if (u && MethodPtr(u)) SwapMethodPtr(u, (void*)hk_WellUpdate, (void**)&orig_WellUpdate);
    if (t && MethodPtr(t) && g_offTriggerWell) SwapMethodPtr(t, (void*)hk_WellTrigger, (void**)&orig_WellTrigger);
    InstallLoadHook();
    InstallSpeedload();
    InstallNades();
    InstallClips();
    InstallCatchSlap();
    LOG("magazine wells of copies: %s", orig_WellUpdate && orig_WellTrigger ? "left alone" : "not all hooks found");
}
