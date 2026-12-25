// ==== shared items ====
// Real items shared between the two games, so you can hand things to each other
// Every item one of you touches or spawns becomes a "net item": both games have a real copy of it

#include <deque>
#include <map>
#include <unordered_map>
#include <unordered_set>

// ==== reliable message channel -- ====

#pragma pack(push, 1)
struct MsgPacketHdr {
    char magic[4];
    uint32_t session, epoch;      // sender's game session and message stream
    uint32_t ackSession, ackEpoch;
    uint32_t ack;                 // highest in-order fragment received from that stream
    uint8_t count;                // fragments that follow
    uint8_t pad[3];
};
struct MsgFragHdr {
    uint32_t fseq;
    uint16_t len;
    uint8_t flags;  // 1 = first piece of a message, 2 = last piece
    uint8_t pad;
};
#pragma pack(pop)
static const size_t kFragMax = 1000, kMsgPacketMax = kNetMaxPlain;

struct OutFrag {
    uint32_t fseq;
    uint8_t flags;
    std::string data;
    double lastSent;
    double first = 0;  // when it went out the first time
};
struct MsgChannel {
    uint32_t epoch = 1, nextFseq = 1;
    std::deque<OutFrag> out;
    uint32_t inSession = 0, inEpoch = 0, applied = 0;
    std::map<uint32_t, std::pair<uint8_t, std::string>> early;  // arrived ahead of a gap
    std::string assembling;
    bool needAck = false;
    double lastSend = 0;
    uint64_t bytesQueued = 0;
    double lastData = 0;
    double way = 0;  // s: how long until they confirm something; 0: not known
};
static PerFriend<MsgChannel> g_msgChanOf;  // one with each
#define M g_msgChanOf[g_who]
static uint32_t MsgEpochs() {  // changes when any of them starts over
    uint32_t n = 0;
    for (int s = 1; s < kMaxPlayers; s++) n += g_msgChanOf[s].epoch;
    return n;
}
// Big things that can wait
static PerFriend<std::deque<std::string>> g_msgBulkOf;
#define g_msgBulk g_msgBulkOf[g_who]

static void NetOnMessage(const std::string& msg);  // below

static void MsgRestart() {
    M.epoch++;
    M.nextFseq = 1;
    M.out.clear();
    g_msgBulk.clear();
}

static void MsgSendOne(const std::string& msg) {  // to g_who
    if (!E.peerSession) return;  // nobody yet: net items are announced on connect
    if (M.out.size() > 20000) {  // ~20 MB waiting: they can't be receiving; what matters is sent again if they return
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("your friend isn't confirming item messages; dropping some");
        return;
    }
    size_t off = 0;
    do {
        size_t n = msg.size() - off < kFragMax ? msg.size() - off : kFragMax;
        OutFrag f;
        f.fseq = M.nextFseq++;
        f.flags = (off == 0 ? 1 : 0) | (off + n >= msg.size() ? 2 : 0);
        f.data.assign(msg, off, n);
        f.lastSent = -1e9;
        M.out.push_back(std::move(f));
        off += n;
    } while (off < msg.size());
    M.bytesQueued += msg.size();
}

static void MsgSend(const std::string& msg) {
    EachTold([&] { return MsgSendOne(msg), true; });
}

static bool BudgetOn() {
    static const bool on = !TEST_SWITCH("NETBUDGET_OFF");
    return on;
}
static void MsgSendBulk(const std::string& msg) {
    EachTold([&] {
        if (!E.peerSession) return false;
        if (!BudgetOn() || (g_msgBulk.empty() && M.out.size() < 8) || g_msgBulk.size() > 20000) MsgSendOne(msg);
        else g_msgBulk.push_back(msg);
        return true;
    });
}
static void MsgFeedBulk() {
    while (!g_msgBulk.empty() && M.out.size() < 8) {
        MsgSendOne(g_msgBulk.front());
        g_msgBulk.pop_front();
    }
}
// The sure messages have a share of their own
static ByteBudget g_msgBudget;
static bool MsgMaySend(double now) { return !BudgetOn() || g_budget.left > 0 || g_msgBudget.left > 0 || now - M.lastData > 0.06; }

// How long to wait for the word that one arrived
static double MsgAgain(size_t size) {  // for g_who
    static const bool off = TEST_SWITCH("MSGAGAIN_OFF");
    const double w = M.way * 1.3 + 0.03;
    return off || size < 300 || w < 0.25 ? 0.25 : w < 1.0 ? w : 1.0;
}
static void MsgPumpOne(double now) {  // to g_who
    To to(g_who);
    MsgFeedBulk();
    char buf[kMsgPacketMax + 64];
    int packets = 0;
    size_t i = 0;
    const size_t window = 64;
    while (packets < 8) {
        MsgPacketHdr* h = (MsgPacketHdr*)buf;
        memset(h, 0, sizeof(*h));
        memcpy(h->magic, kMsgMagic, 4);
        h->session = g_mySession;
        h->epoch = M.epoch;
        h->ackSession = M.inSession;
        h->ackEpoch = M.inEpoch;
        h->ack = M.applied;
        size_t len = sizeof(MsgPacketHdr);
        bool may = MsgMaySend(now);
        for (; may && i < M.out.size() && i < window; i++) {
            OutFrag& f = M.out[i];
            if (now - f.lastSent < MsgAgain(f.data.size())) continue;  // sent recently: wait for the ack
            if (len + sizeof(MsgFragHdr) + f.data.size() > kMsgPacketMax) break;
            MsgFragHdr fh = {f.fseq, (uint16_t)f.data.size(), f.flags, 0};
            memcpy(buf + len, &fh, sizeof(fh));
            memcpy(buf + len + sizeof(fh), f.data.data(), f.data.size());
            len += sizeof(fh) + f.data.size();
            h->count++;
            f.lastSent = now;
            if (!f.first) f.first = now;
        }
        bool keepalive = M.needAck || now - M.lastSend > 1.0;
        if (!h->count && !keepalive) break;
        NetSend(buf, len);
        if (h->count) M.lastData = now, g_msgBudget.left -= (double)len;
        M.needAck = false;
        M.lastSend = now;
        packets++;
        if (!h->count) break;
    }
}

static void MsgPump() {
    if (g_sock < 0 || !g_havePeer) return;
    double now = NowSec();
    g_budget.Fill(now);
    g_msgBudget.Fill(now);
    EachFriend([&] { MsgPumpOne(now); });
}

static void MsgApplyFrag(uint8_t flags, const std::string& data) {
    if (flags & 1) M.assembling.clear();
    M.assembling += data;
    if (M.assembling.size() > (8u << 20)) M.assembling.clear();  // nonsense: drop
    if (flags & 2) {
        std::string msg;
        msg.swap(M.assembling);
        NetOnMessage(msg);
    }
}

static void OnMsgPacket(const char* buf, size_t n) {
    if (n < sizeof(MsgPacketHdr)) return;
    MsgPacketHdr h;
    memcpy(&h, buf, sizeof(h));
    if (!h.session) return;
    if (h.session != M.inSession || h.epoch != M.inEpoch) {  // a new stream from the friend
        if (!NewerStream(M.inSession, M.inEpoch, h.session, h.epoch)) return;  // a late packet of an earlier one
        M.inSession = h.session;
        M.inEpoch = h.epoch;
        M.applied = 0;
        M.early.clear();
        M.assembling.clear();
    }
    if (h.ackSession == g_mySession && h.ackEpoch == M.epoch)
        while (!M.out.empty() && M.out.front().fseq <= h.ack) {
            // a lost one, or one behind it, only makes it look longer: the shortest counts, and it goes up slowly
            if (const double w = NowSec() - M.out.front().first; M.out.front().first > 0) M.way = M.way > 0 && w > M.way ? M.way + fmin(w - M.way, 0.2) * 0.02 : w;
            M.out.pop_front();
        }
    size_t off = sizeof(MsgPacketHdr);
    for (int k = 0; k < h.count; k++) {
        if (off + sizeof(MsgFragHdr) > n) return;
        MsgFragHdr fh;
        memcpy(&fh, buf + off, sizeof(fh));
        off += sizeof(fh);
        if (off + fh.len > n) return;
        std::string data(buf + off, fh.len);
        off += fh.len;
        if (fh.fseq <= M.applied) continue;  // already have it
        if (fh.fseq == M.applied + 1) {
            M.applied = fh.fseq;
            MsgApplyFrag(fh.flags, data);
            while (!M.early.empty() && M.early.begin()->first == M.applied + 1) {
                auto it = M.early.begin();
                M.applied = it->first;
                std::pair<uint8_t, std::string> v;
                v.swap(it->second);
                M.early.erase(it);
                MsgApplyFrag(v.first, v.second);
            }
        } else if (fh.fseq <= M.applied + 512 && M.early.size() < 512) {
            M.early[fh.fseq] = {fh.flags, data};
        }
    }
    M.needAck = true;
}

// ==== game access -- ====

struct NetApi {
    bool tried = false, ok = false;
    Il2CppClass *Vrb = nullptr, *CompoundState = nullptr;
    Il2CppObject *vrbType = nullptr, *saveRootType = nullptr, *compoundStateType = nullptr, *serRootType = nullptr,
                 *barrelType = nullptr, *firearmType = nullptr, *throwableType = nullptr;
    size_t offBunchKids = 0;                  // MultiGrabInstance.children
    Il2CppObject* bunchType = nullptr;
    const MethodInfo* mOutOfBunch = nullptr;  // Throwable.RemovedFromMultiGrab
    const MethodInfo *mAffix = nullptr, *mAffixUpdate = nullptr;  // VirtualRigidbody.Affix, UpdateAffixment
    size_t offBunchHand = 0;                  // MultiGrabInstance.hand (holders.inc)
    const MethodInfo *mBunchAlign = nullptr, *mBunchRows = nullptr;  // RealignChildren, SwitchToInventoryPose
    size_t offThrowGroup = 0;  // Throwable.parentMultiGrab
    size_t offThrowProfile = 0;  // Throwable.multiGrabProfile (99: what it may be bunched with)
    size_t offChamberSlide = 0, offSlideOn = 0, offSlideFrame = 0;  // Chamber.roundInsertAnimator, RoundInsertAnimator.playing, .animFrame
    size_t offAssetRef = 0;    // ReferencableAsset.RefId: what a save calls an item
    Il2CppClass* RoundData = nullptr;
    size_t offBarrelChamber = 0, offChamberHolder = 0, offHolderRounds = 0, offRoundDef = 0, offRoundFired = 0,
           offChamberDisplay = 0, offDisplayGos = 0,  // Chamber.roundDisplay, RoundDisplay.gameObjects
           offDisplayData = 0, offDisplayRenderers = 0, offMagDisplays = 0;
    Il2CppClass* RoundDisplay = nullptr;
    Il2CppObject *magazineType = nullptr, *coupledType = nullptr;  // CompoundMagazine: two clipped together
    const MethodInfo *mDisplayCtor = nullptr, *mDisplaySetData = nullptr, *mDisplayUpdate = nullptr, *mDisplayDispose = nullptr;
    bool mirrorOk = false;  // round models drawn where the friend's are (chamber, magazine)
    const MethodInfo* mSpawnItem = nullptr;  // Items.SpawnItem(def, position, rotation): a new item of a kind, at once
    const MethodInfo *mRoundCtor = nullptr, *mHolderLoad = nullptr, *mHolderRemove = nullptr, *mChamberVisuals = nullptr;
    bool chambersOk = false;
    bool saveTakesGo = false;
    size_t offStorableVrb = 0, offVrbParent = 0, offCompoundRoot = 0, offInteractableVrb = 0, offCompChildren = 0,
           offStorableInteractable = 0;
    const MethodInfo *mVrbGetRb = nullptr, *mVrbSetKin = nullptr, *mVrbGetKin = nullptr, *mForceDrop = nullptr, *mHandDrop = nullptr,
                     *mIsHeld = nullptr, *mSave = nullptr, *mRestore = nullptr, *mSerialize = nullptr,
                     *mLeaveGroup = nullptr, *mDeserialize = nullptr, *mJsonSettings = nullptr, *mDestroy = nullptr, *mRbGetKin = nullptr;
    Il2CppObject* jsonSettings = nullptr;
    // which part a hand holds, magazines and their wells, rounds on their way to the chamber
    size_t offGrabPoint = 0, offGpParents = 0, offCompStorable = 0, offMagHolder = 0, offMagWell = 0, offWellMag = 0,
           offWellLocked = 0;
    Il2CppObject* wellType = nullptr;
    const MethodInfo *mWellTriggers = nullptr, *mWellInsert = nullptr, *mWellLock = nullptr, *mWellUnlock = nullptr,
                     *mWellRemove = nullptr, *mSetRounds = nullptr;
    size_t offSlfBolts = 0, offSingleBolt = 0, offMultiBolts = 0, offCbBreeches = 0, offSingleBreech = 0,
           offMultiBreech = 0, offBreechDisplay = 0, offBafAction = 0, offBaBreeches = 0, offBaDisplay = 0,
           offRevCylinder = 0, offCylChambers = 0;
    Il2CppClass *SelfLoading = nullptr, *BoltGun = nullptr, *RevolverK = nullptr;
    // where a put-away item is seen
    size_t offMagRecent = 0, offInStorage = 0, offPocketProxy = 0, offPocketShow = 0, offPocketSource = 0,
           offPocketStorable = 0, offPocketOrigin = 0;
    Il2CppObject* pocketType = nullptr;
    const MethodInfo* mIsPlayerStorage = nullptr;
    // bodies joined together: recomputed after taking them over; a round on its way into a magazine
    const MethodInfo *mCompUpdate = nullptr, *mBehEnabled = nullptr;
    Il2CppObject* roundType = nullptr;
    size_t offRoundLoaded = 0;
    size_t offDefProps = 0;  // ItemDef._propertiesList: what kind of thing it is (a round: ItemRoundDef)
    // switches on items: lasers, parts you switch in a menu (lights, gas...), flags
    struct Switch { Il2CppObject* type; size_t off; uint8_t what; const MethodInfo* apply; const char* name; };
    Switch sw[20] = {};
    int swCount = 0;
    size_t offIsOn = 0;    // UnityEngine.UI.Toggle.m_IsOn
    bool swLocks = false;  // some of them can be pressed on an item that isn't in anybody's hand (SW_TOGGLE)
    // what the friend holds or wears can't be grabbed here
    Il2CppObject *interactableType = nullptr, *throwType = nullptr;
    size_t offGrabAllowed = 0, offDistantGrabbable = 0, offReachStill = 0;
} NA;

static Il2CppClass* FieldClass(Il2CppClass* k, const char* field) {  // the class a field holds (nested ones can't be looked up by name)
    FieldInfo* f = k ? il2cpp_class_get_field_from_name(k, field) : nullptr;
    const Il2CppType* t = f ? il2cpp_field_get_type(f) : nullptr;
    return t ? il2cpp_class_from_type(t) : nullptr;
}
static Il2CppClass* ElementClass(Il2CppClass* arr) { return arr ? il2cpp_class_get_element_class(arr) : nullptr; }

static void ResolveNetParts() {
    if (Il2CppClass* IH = FindClass("Footlong", "InteractionHand")) {
        size_t info = FieldOff(IH, "grabInfo");
        size_t gp = FieldOff(FieldClass(IH, "grabInfo"), "grabPoint");
        if (info && gp) NA.offGrabPoint = info + gp - 0x10;  // a struct inside the hand: no object header
        if (Il2CppClass* GP = FindClass("Footlong", "GrabPoint")) NA.offGpParents = FieldOff(GP, "parentInteractables");
    }
    if (Il2CppClass* C = FindClass("Footlong", "CompoundRigidbody")) NA.offCompStorable = FieldOff(C, "<storable>k__BackingField");
    if (Il2CppClass* Mag = FindClass("Footlong", "Magazine")) {
        NA.offMagHolder = FieldOff(Mag, "_roundHolder");
        NA.offMagWell = FieldOff(Mag, "currentMagazineWell");
        NA.offMagRecent = FieldOff(Mag, "recentlyRemoved");
    }
    if (Il2CppClass* W = FindClass("Footlong", "MagazineWell")) {
        NA.wellType = TypeObj(W);
        NA.offWellMag = FieldOff(W, "_currentMagazine");
        NA.offWellLocked = FieldOff(W, "_magazineLocked");
        NA.mWellTriggers = FindMethod(W, "SetTriggers", 1);
        NA.mWellInsert = FindMethod(W, "TryInsertMagazine", 3);
        NA.mWellLock = FindMethod(W, "LockMagazine", 1);
        NA.mWellUnlock = FindMethod(W, "UnlockMagazine", 0);
        NA.mWellRemove = FindMethod(W, "RemoveMagazine", 3);
    }
    if (Il2CppClass* Holder = FindClass("Footlong", "RoundHolder")) NA.mSetRounds = FindMethod(Holder, "SetRounds", 2);
    if (Il2CppClass* P = FindClass("Footlong", "Pocket")) {
        NA.pocketType = TypeObj(P);
        NA.offPocketProxy = FieldOff(P, "proxyRenderer");
        NA.offPocketShow = FieldOff(P, "showContents");
        NA.offPocketSource = FieldOff(P, "virtualPocketSource");
        size_t st = FieldOff(P, "m_storage"), in = FieldOff(FieldClass(P, "m_storage"), "storable");
        if (st && in) NA.offPocketStorable = st + in - 0x10;
    }
    if (Il2CppClass* St = FindClass("Footlong", "Storable")) {
        NA.offInStorage = FieldOff(St, "inStorage");
        NA.offPocketOrigin = FieldOff(St, "PocketOrigin");
    }
    // the static one, with the storage as its parameter
    if (Il2CppClass* IS = FindClass("Footlong", "IStorage")) NA.mIsPlayerStorage = FindMethod(IS, "IsPlayerStorage", 1);
    // where a round is drawn between magazine and chamber
    NA.SelfLoading = FindClass("Footlong", "SelfLoadingFirearm");
    NA.BoltGun = FindClass("Footlong", "BoltActionFirearm");
    NA.RevolverK = FindClass("Footlong", "Revolver");
    if (NA.SelfLoading) {
        NA.offSlfBolts = FieldOff(NA.SelfLoading, "bolts");
        Il2CppClass* coll = FieldClass(NA.SelfLoading, "bolts");
        NA.offSingleBolt = FieldOff(coll, "singleBolt");
        NA.offMultiBolts = FieldOff(coll, "multiBolts");
        Il2CppClass* bolt = FieldClass(coll, "singleBolt");
        NA.offCbBreeches = FieldOff(bolt, "breeches");
        Il2CppClass* bc = FieldClass(bolt, "breeches");
        NA.offSingleBreech = FieldOff(bc, "singleBreech");
        NA.offMultiBreech = FieldOff(bc, "multiBreeches");
        NA.offBreechDisplay = FieldOff(FieldClass(bc, "singleBreech"), "roundDisplay");
    }
    if (NA.BoltGun) {
        NA.offBafAction = FieldOff(NA.BoltGun, "boltAction");
        Il2CppClass* ba = FieldClass(NA.BoltGun, "boltAction");
        NA.offBaBreeches = FieldOff(ba, "breeches");
        NA.offBaDisplay = FieldOff(ElementClass(FieldClass(ba, "breeches")), "roundDisplay");
    }
    if (NA.RevolverK) {
        NA.offRevCylinder = FieldOff(NA.RevolverK, "cylinder");
        NA.offCylChambers = FieldOff(FieldClass(NA.RevolverK, "cylinder"), "chambers");
    }
    LOG("item parts: hands know the part they hold: %s; magazine wells: %s; magazine contents: %s; rounds in the action: %s/%s/%s",
        NA.offGrabPoint && NA.offGpParents ? "yes" : "no", NA.wellType && NA.mWellInsert && NA.mWellRemove ? "yes" : "no",
        NA.mSetRounds && NA.offMagHolder ? "yes" : "no", NA.offBreechDisplay ? "yes" : "no", NA.offBaDisplay ? "yes" : "no",
        NA.offCylChambers ? "yes" : "no");
}

enum { SW_BOOL = 0, SW_INT = 1, SW_FLOAT = 2, SW_ANGLE = 3, SW_TOGGLE = 4 };
static const uint16_t kNoSwitch = 65535;
static void ResolveSwitches() {
    int wanted = 0;
    auto add = [&](const char* cls, const char* field, uint8_t what, const char* method, int argc, const char* arg, const char* name = nullptr, size_t more = 0) {
        Il2CppClass* k = FindClass("Footlong", cls);
        size_t off = k ? FieldOff(k, field) : 0;
        const MethodInfo* m = k && method ? FindMethod(k, method, argc, arg) : nullptr;
        if (what == SW_TOGGLE) {
            Il2CppClass* T = FindClass("UnityEngine.UI", "Toggle");
            NA.offIsOn = T ? FieldOff(T, "m_IsOn") : 0;
            m = NA.offIsOn ? FindMethod(T, "set_isOn", 1) : nullptr;
        }
        wanted++;
        if (off && m && NA.swCount < 20) NA.sw[NA.swCount++] = {TypeObj(k), off + more, what, m, name ? name : cls}, NA.swLocks |= what == SW_TOGGLE;
    };
    add("LaserAttachment", "laserEnabled", SW_BOOL, "UpdateLaserEnabledState", 0, nullptr);
    add("MenuToggleableVisuals", "_interpPosEnd", SW_FLOAT, "SetPosition", 1, "System.Int32");
    add("AdjustableGasSystem", "_interpPosEnd", SW_FLOAT, "SetPosition", 1, "System.Int32");
    add("Flagtachment", "_textureIndex", SW_INT, "SetTexture", 1, "System.Int32");
    // what you set on a sight
    if (!TEST_SWITCH("SIGHTSET_OFF"))
        for (const char* s : {"ReflexSight", "Scope"}) {
            const bool scope = s[0] == 'S';
            const char *at = scope ? "_manualWindageElevationDegrees" : "_windageElevationDegrees", *show = scope ? "UpdateZero" : "UpdateProjectionParams";
            add(s, "_reticleIndex", SW_INT, "SetReticle", 1, "System.Int32", "sight's reticle");
            add(s, "_reticleColorIndex", SW_INT, "SetReticleColor", 1, "System.Int32", "sight's colour");
            add(s, "_reticleIntensityIndex", SW_INT, "SetReticleIntensity", 1, "System.Int32", "sight's brightness");
            add(s, at, SW_ANGLE, show, 0, nullptr, "sight's zero, sideways");
            add(s, at, SW_ANGLE, show, 0, nullptr, "sight's zero, up and down", 4);
        }
    // the lock on a target stand or a spinner
    if (!TEST_SWITCH("PROPLOCK_OFF"))
        for (const char* s : {"PhysicsLockableProp", "PhysicsLockablePropHingeLock"}) add(s, "lockToggle", SW_TOGGLE, nullptr, 0, nullptr, "lock");
    LOG("switches on items: %d of %d kinds shared", NA.swCount, wanted);
}

static void ResolveNet() {
    NA.tried = true;
    ResolveNetParts();
    ResolveSwitches();
    NA.Vrb = FindClass("Footlong", "VirtualRigidbody");
    Il2CppClass* Compound = FindClass("Footlong", "CompoundRigidbody");
    Il2CppClass* Storable = FindClass("Footlong", "Storable");
    Il2CppClass* Interactable = FindClass("Footlong", "Interactable");
    Il2CppClass* Ser = FindClass("Footlong.Serialization", "ObjectSerialization");
    NA.CompoundState = FindClass("Footlong.Serialization", "CompoundObjectState");
    Il2CppClass* Json = FindClass("Newtonsoft.Json", "JsonConvert");
    Il2CppClass* SaveMgr = FindClass("Footlong", "SaveManager");
    if (NA.Vrb) {
        NA.vrbType = TypeObj(NA.Vrb);
        NA.offVrbParent = FieldOff(NA.Vrb, "<parent>k__BackingField");
        NA.mVrbGetRb = FindMethod(NA.Vrb, "get_Rigidbody", 0);
        NA.mVrbSetKin = FindMethod(NA.Vrb, "set_IsKinematic", 1);
        NA.mVrbGetKin = FindMethod(NA.Vrb, "get_IsKinematic", 0);
    }
    if (Compound) {
        NA.offCompoundRoot = FieldOff(Compound, "root");
        NA.offCompChildren = FieldOff(Compound, "childBodies");  // List<VirtualRigidbody> (read directly: can't throw)
        NA.mCompUpdate = FindMethod(Compound, "UpdateCompoundProperties", 0);
    }
    if (Il2CppClass* Beh = FindClass("UnityEngine", "Behaviour")) NA.mBehEnabled = FindMethod(Beh, "get_enabled", 0);
    if (Il2CppClass* Round = FindClass("Footlong", "Round")) {
        NA.offRoundLoaded = FieldOff(Round, "hasBeenLoaded");
        if (NA.offRoundLoaded) NA.roundType = TypeObj(Round);
    }
    if (Storable) {
        NA.offStorableVrb = FieldOff(Storable, "<virtualRigidbody>k__BackingField");
        NA.offStorableInteractable = FieldOff(Storable, "<interactable>k__BackingField");
    }
    if (Interactable) {
        NA.offInteractableVrb = FieldOff(Interactable, "_virtualRigidbody");
        NA.mForceDrop = FindMethod(Interactable, "ForceDrop", 0);
        Il2CppClass* IH = FindClass("Footlong", "InteractionHand");
        NA.mHandDrop = IH ? FindMethod(IH, "ForceDrop", 0) : nullptr;  // ForceDropKey
        if (!NA.mHandDrop) LOG("letting go hand by hand: missing (120)");
        NA.mIsHeld = FindMethod(Interactable, "get_IsBeingHeld", 0);
        NA.offGrabAllowed = FieldOff(Interactable, "grabAllowed");
        if (NA.offGrabAllowed) NA.interactableType = TypeObj(Interactable);
    }
    if (Ser) {
        NA.mSave = FindMethod(Ser, "SaveObjectState", 2);
        NA.mRestore = FindMethod(Ser, "RestoreObjects", 3);
        if (NA.mSave) {
            Il2CppClass* rootK = il2cpp_class_from_type(il2cpp_method_get_param(NA.mSave, 0));
            NA.saveRootType = TypeObj(rootK);
            NA.saveTakesGo = rootK == U.GameObject;
            bool comp = false;
            for (Il2CppClass* c = rootK; c && !comp; c = il2cpp_class_get_parent(c))
                comp = !strcmp(il2cpp_class_get_name(c), "Component");
            if (!NA.saveTakesGo && !comp) NA.saveRootType = nullptr;  // unknown kind: don't guess
            LOG("item saving takes a %s", rootK ? il2cpp_class_get_name(rootK) : "?");
        }
    }
    if (NA.CompoundState) NA.compoundStateType = TypeObj(NA.CompoundState);
    if (Il2CppClass* SR = FindClass("Footlong.Serialization", "SerializableObjectRoot")) NA.serRootType = TypeObj(SR);
    // a gun's chambers (the round you see through the ejection port)
    Il2CppClass* Barrel = FindClass("Footlong.FirearmModules", "Barrel");
    Il2CppClass* Chamber = FindClass("Footlong.FirearmModules", "Chamber");
    Il2CppClass* Holder = FindClass("Footlong", "RoundHolder");
    NA.RoundData = FindClass("Footlong", "RoundData");
    if (Barrel && Chamber && Holder && NA.RoundData) {
        NA.barrelType = TypeObj(Barrel);
        // barrels aren't components: the gun's script lists them, FirearmBase.GetBarrels
        if (Il2CppClass* FB = FindClass("Footlong", "FirearmBase")) NA.firearmType = TypeObj(FB);
        NA.offBarrelChamber = FieldOff(Barrel, "chamber");
        NA.offChamberHolder = FieldOff(Chamber, "roundHolder");
        NA.offHolderRounds = FieldOff(Holder, "_rounds");
        NA.offRoundDef = FieldOff(NA.RoundData, "def");
        NA.offRoundFired = FieldOff(NA.RoundData, "fired");
        NA.mRoundCtor = FindMethod(NA.RoundData, ".ctor", 1);
        if (Il2CppClass* Def = FindClass("Footlong.Content", "ItemDef")) NA.offDefProps = FieldOff(Def, "_propertiesList");
        if (Il2CppClass* It = FindClass("Footlong", "Items")) NA.mSpawnItem = FindMethodP(It, "SpawnItem", 3, 1, "UnityEngine.Vector3");
        NA.mHolderLoad = FindMethod(Holder, "LoadRound", 1);
        NA.mHolderRemove = FindMethodP(Holder, "RemoveRound", 1, 0, "System.Boolean");
        NA.mChamberVisuals = FindMethod(Chamber, "UpdateVisuals", 0);
        NA.offChamberDisplay = FieldOff(Chamber, "roundDisplay");
        if (Il2CppClass* Ins = FindClass("Footlong", "RoundInsertAnimator")) {
            NA.offChamberSlide = FieldOff(Chamber, "roundInsertAnimator");
            NA.offSlideOn = FieldOff(Ins, "<playing>k__BackingField"), NA.offSlideFrame = FieldOff(Ins, "animFrame");
        }
        if (Il2CppClass* RD = FindClass("Footlong", "RoundDisplay")) {
            NA.RoundDisplay = RD;
            NA.offDisplayGos = FieldOff(RD, "gameObjects");
            NA.offDisplayData = FieldOff(RD, "_data");
            NA.offDisplayRenderers = FieldOff(RD, "renderers");
            NA.mDisplayCtor = FindMethod(RD, ".ctor", 1);
            NA.mDisplaySetData = FindMethod(RD, "set_Data", 1);
            NA.mDisplayUpdate = FindMethod(RD, "UpdateDisplay", 0);
            NA.mDisplayDispose = FindMethod(RD, "Dispose", 0);
        }
        if (Il2CppClass* Mag = FindClass("Footlong", "Magazine")) {
            NA.magazineType = TypeObj(Mag);
            if (Il2CppClass* C = TEST_SWITCH("COUPLED_OFF") ? nullptr : FindClass("Footlong", "CompoundMagazine")) NA.coupledType = TypeObj(C);
            NA.offMagDisplays = FieldOff(Mag, "_roundDisplays");
        }
        NA.chambersOk = NA.barrelType && NA.offBarrelChamber && NA.offChamberHolder && NA.offHolderRounds &&
                        NA.offRoundDef && NA.offRoundFired && NA.mRoundCtor && NA.mHolderLoad && NA.mHolderRemove;
    }
    NA.mirrorOk = NA.chambersOk && NA.RoundDisplay && NA.offDisplayGos && NA.offDisplayData && NA.offDisplayRenderers &&
                  NA.mDisplayCtor && NA.mDisplaySetData && NA.mDisplayUpdate && NA.offChamberDisplay && H.mForceOff;
    LOG("chamber sync: %s; round models: %s (magazine rounds: %s)", NA.chambersOk ? "available" : "unavailable",
        NA.mirrorOk ? "shown where the friend's are" : "unavailable", NA.magazineType && NA.offMagDisplays ? "yes" : "no");
    if (Il2CppClass* A = FindClass("Footlong.Content", "ReferencableAsset")) NA.offAssetRef = FieldOff(A, "RefId");
    if (Json) {
        NA.mSerialize = FindMethodP(Json, "SerializeObject", 3, 1, "System.Type");
        NA.mDeserialize = FindMethodP(Json, "DeserializeObject", 3, 1, "System.Type");
    }
    if (SaveMgr) NA.mJsonSettings = FindMethod(SaveMgr, "GetJsonSettings", 0);
    NA.mDestroy = FindMethod(U.Object, "Destroy", 1, "UnityEngine.Object");
    Il2CppClass *Thr = FindClass("Footlong", "Throwable"), *Grp = FindClass("Footlong", "MultiGrabInstance");
    if (Thr) {
        NA.offDistantGrabbable = FieldOff(Thr, "distantGrabbable");
        NA.offReachStill = FieldOff(Thr, "canDistantGrabWhileKinematic");
        if (NA.offDistantGrabbable) NA.throwType = TypeObj(Thr);
    }
    if (Thr && Grp) {
        NA.offThrowGroup = FieldOff(Thr, "parentMultiGrab");
        NA.offThrowProfile = FieldOff(Thr, "multiGrabProfile");
        NA.mLeaveGroup = FindMethod(Grp, "RemoveChild", 1);
        if (NA.offThrowGroup && NA.mLeaveGroup) NA.throwableType = TypeObj(Thr);
        NA.offBunchKids = FieldOff(Grp, "children");
        if (NA.Vrb) NA.mAffix = FindMethod(NA.Vrb, "Affix", 2), NA.mAffixUpdate = FindMethod(NA.Vrb, "UpdateAffixment", 0);
        LOG("bunches in your hand: %s", NA.offBunchKids && NA.mAffix && NA.mAffixUpdate ? "all of it is taken over (99)" : "something missing, only what's joined is taken over");
        NA.mOutOfBunch = FindMethod(Thr, "RemovedFromMultiGrab", 1);
        if (NA.offBunchKids && NA.mOutOfBunch) NA.bunchType = TypeObj(Grp);
        NA.offBunchHand = FieldOff(Grp, "hand");
        NA.mBunchAlign = FindMethod(Grp, "RealignChildren", 1), NA.mBunchRows = FindMethod(Grp, "SwitchToInventoryPose", 0);
        LOG("how a bunch lies in a hand and a pocket: %s", NA.offThrowGroup && NA.offBunchHand && NA.mBunchAlign && NA.mBunchRows ? "shown as the friend has it" : "missing");
    }
    if (H.Rigidbody) NA.mRbGetKin = FindMethod(H.Rigidbody, "get_isKinematic", 0);
    NA.ok = IT.ok && IT.storableType && NA.Vrb && NA.vrbType && NA.offVrbParent && NA.offCompoundRoot &&
            NA.mVrbGetRb && NA.mVrbSetKin && NA.offStorableVrb && NA.offInteractableVrb && NA.mSave && NA.mRestore &&
            NA.saveRootType && NA.compoundStateType && NA.mSerialize && NA.mDeserialize && NA.mDestroy &&
            H.mFindByType && H.mCompGameObject && H.mCompTransform;
    LOG("shared items: %s", NA.ok ? "available" : "unavailable (items are shown as look-alikes instead)");
    LOG("grabbing what your friend holds: %s", NA.interactableType ? (NA.throwType ? "not possible" : "not possible (distance grabbing still is)")
                                                                   : "possible (grabAllowed missing)");
}

// A managed call that may throw: through il2cpp_runtime_invoke, which catches the exception
static Il2CppObject* SafeInvoke(const MethodInfo* m, void* self, void** args, const char* what) {
    Il2CppObject* exc = nullptr;
    Il2CppObject* r = il2cpp_runtime_invoke(m, self, args, &exc);
    if (exc) {
        static int logs = 0;
        if (LogMore(logs, 20)) {
            const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(exc));
            LOG("%s failed: %s", what, cn ? cn : "exception");
        }
        return nullptr;
    }
    return r;
}

// The same for methods that return nothing: whether it ran without an exception
static bool SafeCall(const MethodInfo* m, void* self, void** args, const char* what) {
    Il2CppObject* exc = nullptr;
    il2cpp_runtime_invoke(m, self, args, &exc);
    if (!exc) return true;
    static int logs = 0;
    if (LogMore(logs, 20)) {
        const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(exc));
        LOG("%s failed: %s", what, cn ? cn : "exception");
    }
    return false;
}

static std::string ManagedToUtf8(Il2CppString* s) {
    std::string out;
    if (!s) return out;
    out.reserve(s->length);
    for (int i = 0; i < s->length; i++) {
        uint32_t c = s->chars[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s->length) {
            uint32_t lo = s->chars[i + 1];
            if (lo >= 0xDC00 && lo < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                i++;
            }
        }
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += (char)(0xE0 | (c >> 12));
            out += (char)(0x80 | ((c >> 6) & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        } else {
            out += (char)(0xF0 | (c >> 18));
            out += (char)(0x80 | ((c >> 12) & 0x3F));
            out += (char)(0x80 | ((c >> 6) & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

static Il2CppObject* JsonSettings() {
    if (!NA.jsonSettings && NA.mJsonSettings) {
        NA.jsonSettings = SafeInvoke(NA.mJsonSettings, nullptr, nullptr, "reading the save settings");
        if (NA.jsonSettings) il2cpp_gchandle_new(NA.jsonSettings, false);
    }
    return NA.jsonSettings;  // null = Newtonsoft's defaults
}

// The item an object belongs to: its compound's root when it's attached to something, else itself
static Il2CppObject* KeyVrb(Il2CppObject* vrb) {
    if (!Alive(vrb)) return nullptr;
    if (!NA.offVrbParent || !NA.offCompoundRoot) return vrb;
    Il2CppObject* parent = *(Il2CppObject**)((char*)vrb + NA.offVrbParent);
    if (Alive(parent)) {
        Il2CppObject* root = *(Il2CppObject**)((char*)parent + NA.offCompoundRoot);
        if (Alive(root)) return root;
    }
    return vrb;
}

static Il2CppObject* StorableVrb(Il2CppObject* storable) {
    if (!UAlive(storable)) return nullptr;
    Il2CppObject* v = NA.offStorableVrb ? *(Il2CppObject**)((char*)storable + NA.offStorableVrb) : nullptr;
    if (UAlive(v)) return v;
    // not filled in (some shop items): the VirtualRigidbody on the same object or a parent
    if (!NA.vrbType) return nullptr;
    Il2CppObject* t = CallObj0(H.mCompTransform, storable);
    for (int up = 0; up < 4 && UAlive(t); up++) {
        Il2CppObject* go = CallObj0(H.mCompGameObject, t);
        v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        if (UAlive(v)) return v;
        t = H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
    }
    return nullptr;
}

static Il2CppObject* VrbBody(Il2CppObject* vrb) { return Alive(vrb) && NA.mVrbGetRb ? CallObj0(NA.mVrbGetRb, vrb) : nullptr; }

static void SetVrbKinematic(Il2CppObject* vrb, bool on) {
    if (!Alive(vrb)) return;
    void* a[1] = {&on};
    if (NA.mVrbSetKin) SafeInvoke(NA.mVrbSetKin, vrb, a, "holding an item still");
    Il2CppObject* rb = VrbBody(vrb);
    if (Alive(rb) && H.mRbKinematic)
        ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, on, H.mRbKinematic);
}

// Only the body's own flag
static void SetVrbFlagOnly(Il2CppObject* vrb, bool on) {
    void* a[1] = {&on};
    if (Alive(vrb) && NA.mVrbSetKin) SafeInvoke(NA.mVrbSetKin, vrb, a, "letting an item move");
}

// Whether the item's body is kinematic (read from the Unity Rigidbody: can't throw)
static bool GetVrbKinematic(Il2CppObject* vrb) {
    if (!Alive(vrb)) return false;
    Il2CppObject* rb = VrbBody(vrb);
    if (Alive(rb) && NA.mRbGetKin)
        return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mRbGetKin))(rb, NA.mRbGetKin);
    if (!NA.mVrbGetKin) return false;
    Il2CppObject* r = SafeInvoke(NA.mVrbGetKin, vrb, nullptr, "reading an item");
    return r && *(bool*)((char*)r + 0x10);  // boxed bool
}

// Rounds held as a bundle: one that's destroyed while in it makes the game stumble over the rest, so it leaves the bundle first
static void LeaveBundle(Il2CppObject* go) {
    if (!NA.throwableType || !U.GameObject || il2cpp_object_get_class(go) != U.GameObject) return;
    Il2CppObject* t = GetComponent(go, NA.throwableType);
    Il2CppObject* group = Alive(t) ? *(Il2CppObject**)((char*)t + NA.offThrowGroup) : nullptr;
    void* a[1] = {t};
    if (Alive(group)) SafeInvoke(NA.mLeaveGroup, group, a, "taking a round out of a bundle");
}
// A whole bunch goes
static Il2CppObject* ListAt(Il2CppObject* list, int i, int* size);  // shareditems.inc
static void WholeBunchGoes(Il2CppObject* go) {
    static const bool off = TEST_SWITCH("BUNCHGO_OFF");
    if (off || !NA.bunchType || !U.GameObject || !UAlive(go) || il2cpp_object_get_class(go) != U.GameObject) return;
    Il2CppObject* group = GetComponent(go, NA.bunchType);
    Il2CppObject* kids = UAlive(group) ? *(Il2CppObject**)((char*)group + NA.offBunchKids) : nullptr;
    int n = 0, told = 0;
    ListAt(kids, 0, &n);
    for (int i = 0; i < n; i++) {
        Il2CppObject* t = ListAt(kids, i, &n);
        void* a[1] = {group};
        if (UAlive(t) && SafeCall(NA.mOutOfBunch, t, a, "a whole bunch goes")) told++;
    }
    static int logs = 0;
    if (told && LogMore(logs, 20)) LOG("a whole bunch of %d goes here: each told first, so it doesn't fall apart on the way (99)", told);
}
static void DestroyLater(Il2CppObject* o) {
    if (Alive(o)) WholeBunchGoes(o);
    if (Alive(o)) LeaveBundle(o);
    if (Alive(o)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mDestroy))(o, NA.mDestroy);
}

// Snapshot of an item (rootOnly: just itself; else with everything attached to it), as the game's save JSON
static Il2CppObject* GiftBoxOf(Il2CppObject* go);  // gifts.inc: a present's box from the Hub, else null
static void GiftBoxAsTheGames(Il2CppObject* box, bool saves);
struct GiftSaves {  // the game lets nobody save one; for the friend it's written down all the same
    Il2CppObject* box;
    explicit GiftSaves(Il2CppObject* go) : box(GiftBoxOf(go)) {
        if (box) GiftBoxAsTheGames(box, true);
    }
    ~GiftSaves() {
        if (box) GiftBoxAsTheGames(box, false);
    }
};
static bool SaveItem(Il2CppObject* key, std::string* json, Pose* rootPose, bool rootOnly) {
    Il2CppObject* go = Alive(key) ? CallObj0(H.mCompGameObject, key) : nullptr;
    if (!Alive(go)) return false;
    GiftSaves present(go);
    // The game saves a held item by passing its GameObject; only objects with a SerializableObjectRoot can be saved
    Il2CppObject* sor = NA.serRootType ? GetComponent(go, NA.serRootType) : nullptr;
    if (NA.serRootType && (!Alive(sor) || (NA.mBehEnabled && !CallBool0(NA.mBehEnabled, sor)))) {
        static int logs = 0;
        if (LogMore(logs, 5)) {
            char nm[64];
            ObjName(go, nm, sizeof(nm));
            LOG("can't share %s: the game can't save it", nm);
        }
        return false;
    }
    Il2CppObject* root = NA.saveTakesGo ? go : GetComponent(go, NA.saveRootType);
    if (!Alive(root)) return false;
    void* a1[2] = {root, &rootOnly};
    Il2CppObject* state = SafeInvoke(NA.mSave, nullptr, a1, "saving an item");
    if (!state) return false;
    void* a2[3] = {state, NA.compoundStateType, JsonSettings()};
    Il2CppObject* str = SafeInvoke(NA.mSerialize, nullptr, a2, "writing an item");
    if (!str) return false;
    *json = ManagedToUtf8((Il2CppString*)str);
    *rootPose = ReadPose(CallObj0(U.mGoGetTransform, go));  // root may be the GameObject itself
    return !json->empty();
}

// Make an item from a snapshot
static void* RestoreItem(const std::string& json, const Pose& rootPose, Il2CppObject** key) {
    *key = nullptr;
    if (json.empty()) return nullptr;
    Il2CppString* s = il2cpp_string_new(json.c_str());
    void* a1[3] = {s, NA.compoundStateType, JsonSettings()};
    Il2CppObject* state = SafeInvoke(NA.mDeserialize, nullptr, a1, "reading an item");
    if (!state) return nullptr;
    Vec3 p = {rootPose.px, rootPose.py, rootPose.pz};
    Quat q = {rootPose.qx, rootPose.qy, rootPose.qz, rootPose.qw};
    void* a2[3] = {state, &p, &q};
    Il2CppObject* arr = SafeInvoke(NA.mRestore, nullptr, a2, "making an item");
    if (!arr) return nullptr;
    const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(arr));
    if (!cn || !strstr(cn, "[]")) {
        LOG("making an item returned a %s, not a list of objects", cn ? cn : "?");
        return nullptr;
    }
    uint32_t n = il2cpp_array_length(arr);
    for (uint32_t i = 0; i < n && !*key; i++) {
        Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
        if (!Alive(o)) continue;
        const char* oc = il2cpp_class_get_name(il2cpp_object_get_class(o));
        Il2CppObject* go = (oc && !strcmp(oc, "GameObject")) ? o : CallObj0(H.mCompGameObject, o);
        Il2CppObject* vrb = Alive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        if (vrb) *key = vrb;
    }
    return arr;
}
