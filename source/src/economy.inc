// ==== the shared economy ====
// Both players work on the host's save
// The joiner's own save is never touched

#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>

#include <functional>

// ==== JSON trees ====

struct J {
    char t = 'v';   // 'o' object, 'a' array, 'v' anything else (its text, strings with their quotes)
    std::string v;
    std::vector<std::pair<std::string, J>> o;
    std::vector<J> a;
    const J* get(const std::string& k) const {
        for (auto& p : o)
            if (p.first == k) return &p.second;
        return nullptr;
    }
    J* get(const std::string& k) { return const_cast<J*>(((const J*)this)->get(k)); }
    void set(const std::string& k, const J& x) {
        if (J* p = get(k)) *p = x;
        else o.push_back({k, x});
    }
    void drop(const std::string& k) {
        for (size_t i = 0; i < o.size(); i++)
            if (o[i].first == k) {
                o.erase(o.begin() + i);
                return;
            }
    }
};

struct JParser {
    const char *p, *end;
    bool bad = false;
    int depth = 0;
    void ws() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    }
    std::string str() {  // with its quotes
        const char* s = p++;
        while (p < end && *p != '"') p += *p == '\\' ? 2 : 1;
        if (p >= end) {
            bad = true;
            p = end;
            return "";
        }
        return std::string(s, ++p - s);
    }
    J val() {
        J j;
        ws();
        if (p >= end || ++depth > 100) {
            bad = true;
            return j;
        }
        if (*p == '{' || *p == '[') {
            bool obj = *p == '{';
            char close = obj ? '}' : ']';
            j.t = obj ? 'o' : 'a';
            p++;
            ws();
            while (!bad && p < end && *p != close) {
                std::string key;
                if (obj) {
                    if (*p != '"') bad = true;
                    else key = str();
                    ws();
                    if (bad || p >= end || *p++ != ':') bad = true;
                }
                if (bad) break;
                J x = val();
                if (obj) j.o.emplace_back(key.substr(1, key.size() - 2), std::move(x));
                else j.a.push_back(std::move(x));
                ws();
                if (p < end && *p == ',') {
                    p++;
                    ws();
                } else if (p >= end || *p != close) {
                    bad = true;
                }
            }
            if (p >= end) bad = true;
            else p++;
        } else if (*p == '"') {
            j.v = str();
        } else {
            const char* s = p;
            while (p < end && !strchr(",]} \n\r\t", *p)) p++;
            j.v.assign(s, p - s);
            if (j.v.empty()) bad = true;
        }
        depth--;
        return j;
    }
};
static bool JParse(const std::string& s, J* out) {
    JParser p = {s.data(), s.data() + s.size()};
    *out = p.val();
    p.ws();
    return !p.bad && p.p == p.end;
}
static void JWrite(const J& j, std::string& s) {
    if (j.t == 'v') {
        s += j.v;
        return;
    }
    s += j.t == 'o' ? '{' : '[';
    bool first = true;
    for (auto& p : j.o) {
        if (!first) s += ',';
        first = false;
        s += '"';
        s += p.first;
        s += "\":";
        JWrite(p.second, s);
    }
    for (auto& x : j.a) {
        if (!first) s += ',';
        first = false;
        JWrite(x, s);
    }
    s += j.t == 'o' ? '}' : ']';
}
static std::string JText(const J& j) {
    std::string s;
    JWrite(j, s);
    return s;
}
static bool JEq(const J& a, const J& b) {  // the order of an object's entries means nothing
    if (a.t != b.t) return false;
    if (a.t == 'v') return a.v == b.v;
    if (a.t == 'a') {
        if (a.a.size() != b.a.size()) return false;
        for (size_t i = 0; i < a.a.size(); i++)
            if (!JEq(a.a[i], b.a[i])) return false;
        return true;
    }
    if (a.o.size() != b.o.size()) return false;
    for (size_t i = 0; i < a.o.size(); i++) {
        const J* y = i < b.o.size() && b.o[i].first == a.o[i].first ? &b.o[i].second : b.get(a.o[i].first);
        if (!y || !JEq(a.o[i].second, *y)) return false;
    }
    return true;
}
static bool JInt(const J& j, long long* n) {
    if (j.t != 'v' || j.v.empty() || j.v.size() > 12) return false;
    for (size_t i = j.v[0] == '-' ? 1 : 0; i < j.v.size(); i++)
        if (j.v[i] < '0' || j.v[i] > '9') return false;
    *n = atoll(j.v.c_str());
    return j.v != "-";
}
static J JNum(long long n) {
    J j;
    j.v = std::to_string(n);
    return j;
}

// The same but for the last digits of its numbers
static bool JNear(const J& a, const J& b) {
    if (a.t != b.t) return false;
    if (a.t == 'v') {
        if (a.v == b.v) return true;
        long long x, y;
        if (a.v.empty() || b.v.empty() || a.v[0] == '"' || b.v[0] == '"' || (JInt(a, &x) && JInt(b, &y))) return false;
        char *ea, *eb;
        double da = strtod(a.v.c_str(), &ea), db = strtod(b.v.c_str(), &eb);
        return !*ea && !*eb && fabs(da - db) <= 0.02;
    }
    if (a.a.size() != b.a.size() || a.o.size() != b.o.size()) return false;
    for (size_t i = 0; i < a.a.size(); i++)
        if (!JNear(a.a[i], b.a[i])) return false;
    for (auto& p : a.o) {
        const J* y = b.get(p.first);
        if (!y || !JNear(p.second, *y)) return false;
    }
    return true;
}

// Items in a storage page are told apart by the cell they lie in and what they are, not by their text
static std::string StoredKey(const J& item) {
    const J *at = item.get("rectMin"), *c = item.get("contents"), *ob = c ? c->get("Objects") : nullptr;
    const J* def = ob && !ob->a.empty() ? ob->a[0].get("ItemDef") : nullptr;
    return at ? JText(*at) + (def ? JText(*def) : "") : std::string();
}
// The tree writes every decoration's place down anew, a little different each time
static void SnapToKnown(J* now, const J& known) {
    const J* k = known.t == 'o' ? known.get("Ornaments") : nullptr;
    if (!k || k->t != 'a' || now->t != 'o') return;
    std::vector<bool> used(k->a.size());
    for (auto& p : now->o) {
        if (p.first != "Ornaments" || p.second.t != 'a') continue;
        for (J& x : p.second.a)
            for (size_t i = 0; i < k->a.size(); i++)
                if (!used[i] && JNear(x, k->a[i])) {
                    x = k->a[i];
                    used[i] = true;
                    break;
                }
    }
}
static bool StoredItems(const J& list) { return list.t == 'a' && !list.a.empty() && list.a[0].get("rectMin"); }
static J MergeStored(const J& base, const J& mine, const J& theirs) {
    std::unordered_map<std::string, const J*> b, m, t;
    for (auto& x : base.a) b[StoredKey(x)] = &x;
    for (auto& x : mine.a) m[StoredKey(x)] = &x;
    for (auto& x : theirs.a) t[StoredKey(x)] = &x;
    auto in = [](std::unordered_map<std::string, const J*>& w, const std::string& k) {
        auto i = w.find(k);
        return i == w.end() ? nullptr : i->second;
    };
    J out;
    out.t = 'a';
    for (auto& x : theirs.a) {
        std::string k = StoredKey(x);
        const J *was = in(b, k), *my = in(m, k);
        if (!my && was) continue;  // I took it
        bool mineCounts = my && was && JNear(x, *was) && !JNear(*my, *was);  // only I changed it
        out.a.push_back(mineCounts ? *my : x);
    }
    for (auto& x : mine.a) {
        std::string k = StoredKey(x);
        if (!in(t, k) && !in(b, k)) out.a.push_back(x);  // else they took it
    }
    return out;
}

// What both did to `base`, put together
static J JMerge(const J& base, const J& mine, const J& theirs, const std::string& key, bool adds = false) {
    if (JEq(mine, base)) return theirs;
    if (mine.t != 'o' && !adds && JEq(mine, theirs)) return theirs;  // two equal counts still add up
    if (JEq(theirs, base)) return mine;
    if (mine.t != theirs.t) return theirs;
    if (mine.t == 'o') {
        J out;
        out.t = 'o';
        static const J nothing;
        bool sum = key == "ObjectiveProgress";
        J zero = JNum(0), none;
        none.t = 'o';
        for (auto& p : theirs.o) {
            const J *b = base.t == 'o' ? base.get(p.first) : nullptr, *m = mine.get(p.first);
            if (!m) {
                if (!b || !JEq(*b, p.second)) out.o.push_back(p);  // taken out by me, unless they changed it
                continue;
            }
            out.o.push_back({p.first, JMerge(b ? *b : sum ? zero : p.second.t == 'o' ? none : nothing, *m, p.second, p.first, sum)});
        }
        for (auto& p : mine.o) {
            if (theirs.get(p.first)) continue;
            const J* b = base.t == 'o' ? base.get(p.first) : nullptr;
            if (!b || !JEq(*b, p.second)) out.o.push_back(p);  // mine is new or changed; else they took it out
        }
        return out;
    }
    if (mine.t == 'a') {
        J out;
        out.t = 'a';
        if (key == "InventoryPages") {  // pages have their places
            J blank;
            blank.t = 'o';
            for (size_t i = 0; i < mine.a.size() || i < theirs.a.size(); i++) {
                const J* was = base.t == 'a' && i < base.a.size() ? &base.a[i] : nullptr;
                if (i >= mine.a.size()) {  // an overflow page goes when it's empty
                    if (!was || !JNear(*was, theirs.a[i])) out.a.push_back(theirs.a[i]);
                } else if (i >= theirs.a.size()) {
                    if (!was || !JNear(*was, mine.a[i])) out.a.push_back(mine.a[i]);
                }
                else out.a.push_back(JMerge(base.t == 'a' && i < base.a.size() ? base.a[i] : blank, mine.a[i], theirs.a[i], "page"));
            }
            return out;
        }
        if (StoredItems(mine) || StoredItems(theirs) || StoredItems(base)) return MergeStored(base, mine, theirs);
        std::unordered_map<std::string, int> b, m, t;
        if (base.t == 'a')
            for (auto& x : base.a) b[JText(x)]++;
        for (auto& x : mine.a) m[JText(x)]++;
        for (auto& x : theirs.a) t[JText(x)]++;
        std::unordered_map<std::string, int> take;
        for (auto& p : b) {
            int mineGone = p.second - m[p.first], theirsGone = p.second - t[p.first];
            take[p.first] = mineGone - (theirsGone > 0 ? theirsGone : 0);
        }
        for (auto& x : theirs.a)
            if (take[JText(x)]-- <= 0) out.a.push_back(x);
        for (auto& x : mine.a) {
            std::string s = JText(x);
            int news = m[s] - b[s], theirNews = t[s] - b[s];
            if (news - (theirNews > 0 ? theirNews : 0) > 0) {
                out.a.push_back(x);
                m[s]--;
            }
        }
        return out;
    }
    long long nb = 0, nm, nt;
    if (JInt(mine, &nm) && JInt(theirs, &nt)) {
        bool hb = JInt(base, &nb);
        if (adds) return JNum(nt + nm - (hb ? nb : 0));
        return JNum(nm > nt ? nm : nt);
    }
    return theirs;
}

// 125: only the host's own game says that a shopkeeper died (the save's FoundMerchant_...: 2 rescued, 1 not, or no more)
static bool KeepersOn();  // sync.inc
static int KeepersStay(J* to, const J& was) {
    int n = 0;
    if (!KeepersOn() || to->t != 'o' || was.t != 'o') return 0;
    for (auto& p : to->o) {
        const J* w = was.get(p.first);
        if (!w) continue;
        long long a, b;
        if (p.first.find("FoundMerchant_") == std::string::npos) n += KeepersStay(&p.second, *w);
        else if (JInt(p.second, &a) && JInt(*w, &b) && a < b) p.second = *w, n++;
    }
    return n;
}

// ==== the game's side ====

struct EcoApi {
    bool tried = false, ok = false;
    Il2CppClass *SaveMgr = nullptr, *Scope = nullptr, *VendOS = nullptr, *WOM = nullptr, *InVentO = nullptr, *Store = nullptr,
                *StoreMgr = nullptr;
    const MethodInfo* mFade = nullptr;  // ViewFade.FadeToColor
    FieldInfo* fFadeTo = nullptr;       // ViewFade.targetColor
    FieldInfo *fIndex = nullptr, *fScopes = nullptr, *fWallet = nullptr, *fLastLevel = nullptr, *fInventos = nullptr;
    const MethodInfo *mSetActive = nullptr, *mScopeCtor = nullptr, *mScopeSave = nullptr, *mPack = nullptr, *mUnpack = nullptr,
                     *mDirtySave = nullptr;
    size_t offRoot = 0, offComps = 0, offSettings = 0, offDisposed = 0;
    const MethodInfo *mReload = nullptr, *mOrderUI = nullptr, *mObjLoad = nullptr;
    size_t offRunning = 0, offObjectives = 0, offInstance = 0;
    const MethodInfo *mSavePage = nullptr, *mChangePage = nullptr, *mPageCount = nullptr, *mInterface = nullptr;
    size_t offGrid = 0, offTarget = 0, offShowing = 0, offChanging = 0, offStored = 0, offPlacing = 0, offDeserializing = 0;
    const MethodInfo *mRestoreStore = nullptr, *mSavedStore = nullptr;
    size_t offStoreDef = 0;
    Il2CppObject* storeType = nullptr;
    Il2CppObject* treeType = nullptr;
    Il2CppObject* slotType = nullptr;  // the main menu's save slots
    const MethodInfo* mSlotDraw = nullptr;
    const MethodInfo* mLoadTree = nullptr;
    const MethodInfo* mPlayerState = nullptr;       // Player.SaveState, what it gives (hands, pockets, clothes), and where a scene's end leaves it
    FieldInfo* fBetween = nullptr;
    size_t offWorn = 0, offPockets = 0, offInHand[2] = {0, 0};
    const MethodInfo *mRndGet = nullptr, *mRndSet = nullptr, *mRndInit = nullptr;
} EA;

static uint32_t NewSession();

enum { DOC_FLAGS, DOC_ORDERS, DOC_VENDOS, DOC_SCANS, DOC_STORES, DOC_INVENTORY, DOC_TREE,
       DOC_LESSONS, DOC_CHALLENGES, DOC_ACTIVITY, DOC_HISTORY, DOC_CHEATS, DOC_STATS, DOC_GIFTS, DOC_COUNT };
// Both: either may change it
enum : uint8_t { DW_BOTH, DW_HOST, DW_SELDOM };
struct Doc {
    const char* cls;        // its save component
    const char* fields[11]; // the component's data (":4": a plain value of that many bytes, else an object)
    uint8_t way = DW_BOTH;
    // what the two of us have of it
    bool have = false;      // joiner: the host's version is here
    uint32_t rev = 0;
    J base;                 // joiner: the host's version `rev`; host: the current one
    J want;                 // joiner: what this game has, in the host's terms
    J local;                // ... and as this game writes it
    bool waiting = false;   // joiner: an edit is under way
    uint32_t editId = 0;
    J sent;
    std::map<uint32_t, J> history;  // host: recent versions by revision
    uint32_t told[kMaxPlayers] = {};  // ...the one each guest was told last
    uint32_t finger = 0;    // of the live object, to notice changes
    // where its fields are, looked up once
    Il2CppClass* klass = nullptr;
    size_t at[11] = {};
    int plain[11] = {};     // 0: an object, else a plain value's size
    // the last look (only for those Finger sees all of: PlainDoc)
    bool readOk = false;
    J read;                 // what the game wrote
    uint32_t part[11] = {}; // ...and the finger of each field then
    bool hides = false;     // it changed once without Finger noticing: looked at in full from then on
    bool dirty = false;
    double changed = 0, first = 0, looked = 0;  // changed: last; first: since the last look
};
static Doc g_docs[DOC_COUNT] = {
    {"FlagsSaveData", {"<Flags>k__BackingField"}},
    {"WorkOrderSaveData",
     {"<SeenWorkOrdersRefs>k__BackingField", "<CompletedWorkOrdersRefs>k__BackingField",
      "<UnlockedWorkOrdersRefs>k__BackingField", "<RunningWorkOrdersRefs>k__BackingField",
      "<TransientWorkOrdersProcTemplate>k__BackingField", "<CompletedObjectives>k__BackingField",
      "<UnlockedObjectives>k__BackingField", "<ObjectiveProgress>k__BackingField",
      "<ObjectiveProgressTarget>k__BackingField", "<UnlockedWorkOrderGroups>k__BackingField"}},
    {"VendOsSaveData", {"<UploadedItems>k__BackingField"}},
    {"ScanSaveData", {"<ScannedScannables>k__BackingField"}},
    {"StoreSaveData", {"storeStates"}},
    {"InventorySaveData", {"<InventoryPages>k__BackingField"}},
    {"SavedMeatmasTreeState", {"<Ornaments>k__BackingField"}},  // the Meatmas tree's decorations
    {"LessonSaveData", {"<CompletedLessons>k__BackingField"}},
    {"ChallengesSaveData", {"<Scores>k__BackingField", "<Medals>k__BackingField"}},
    {"ActivitySaveData", {"<Activities>k__BackingField"}, DW_HOST},
    {"RunHistorySaveData", {"<Runs>k__BackingField"}, DW_HOST},
    {"CheatSaveData", {"<IsAFilthyCheater>k__BackingField:1"}, DW_HOST},
    // which level a run brings, and its weather, depend on how often each was played
    {"PlayStatsSaveData",
     {"<Kills>k__BackingField", "<GameModes>k__BackingField", "<FacilityCampaignStats>k__BackingField",
      "<FacilityFreePlayStats>k__BackingField", "<PlaytimeSeconds>k__BackingField:8", "<ShotsFired>k__BackingField:4",
      "<Deaths>k__BackingField:4", "<DamageTaken>k__BackingField:8", "<TotalCurrencyCollected>k__BackingField:16"}, DW_SELDOM},
    {"SavedMeatmasGiftState", {"<OpenedGifts>k__BackingField"}},  // the presents opened in the Hub (gifts.inc)
};
static const char* const kDocNames[DOC_COUNT] = {"upgrades", "work orders", "uploads", "scans", "stores", "storage", "tree decorations",
                                                 "lessons", "challenge scores", "activities", "past runs", "cheats", "statistics", "opened presents"};
// Looks up where a component's fields are (named as above)
static void DocFields(Doc& d, Il2CppObject* comp) {
    Il2CppClass* k = il2cpp_object_get_class(comp);
    if (d.klass == k) return;
    d.klass = k;
    for (size_t i = 0; i < 11 && d.fields[i]; i++) {
        const char *f = d.fields[i], *c = strchr(f, ':');
        FieldInfo* fi = il2cpp_class_get_field_from_name(k, c ? std::string(f, c - f).c_str() : f);
        d.at[i] = fi ? il2cpp_field_get_offset(fi) : 0;
        d.plain[i] = c ? atoi(c + 1) : 0;
    }
}
// Those made of nothing but sets, lists and dictionaries of texts and numbers: Finger sees everything in them
static bool PlainDoc(const Doc& d) {
    const int i = (int)(&d - g_docs);
    return !d.hides && (i == DOC_FLAGS || i == DOC_ORDERS || i == DOC_VENDOS || i == DOC_SCANS || i == DOC_LESSONS || i == DOC_CHALLENGES);
}

enum { EC_FILES = 54 };  // host: all of the save, as files
enum { EC_HELLO = 32, EC_WANT, EC_NO, EC_MONEY, EC_WALLET, EC_DOC, EC_EDIT, EC_SPEND, EC_GRID };  // EC_GRID: the storage, item by item (grids.inc)
static bool HostLetsStorage();  // hostset.inc
static bool GuestMayStore();
static bool HostDownHere();  // deadwait.inc
static bool FirstGuest();
static void GridMessage(const std::string& body);
static void StorageStarts();
static bool StorageIsGrid();

static struct Eco {
    // joiner: the stand-in for their save
    bool swapped = false, failed = false;
    GcHandle own = 0, ours = 0;
    int index = -1;
    // the session (host: with each guest, EcoGuest)
    uint32_t helloSession = 0;                  // joiner: who greeted us
    uint32_t wantEpoch = 0;                     // joiner: when we last asked for everything
    uint32_t nonce = 0;                         // makes "random" work orders the same in both games
    bool live = false;                          // host: somebody works on our save; joiner: values are in
    double peerGone = 0;
    // money etc.: 0-3 resources, 4 experience, 5-8 the facility vendos' wallet
    int seen[9] = {};                           // as of the last look
    bool seenOk = false;
    struct Spend { uint32_t id; bool wallet; uint32_t level; int d[4]; };
    std::deque<Spend> spends;                   // joiner: not confirmed yet
    uint32_t nextSpend = 1;
    uint32_t walletLevel = 0;
    Pin walletFor;
    int hostWallet[4] = {};                     // joiner: the host's, as last heard, and for which level
    uint32_t hostWalletLevel = 0;
    int hostMoney[4] = {};                      // ...and money and resources
    bool purseOn = false;                       // joiner: the host doesn't share: the numbers here are our own
    int purse[9] = {};                          // ...as of the last look
    double freeUntil = -1e9;                    // joiner: until then, paying costs nothing (the host pays the loadout)
    double sceneSince = 0;
    uint32_t scene = 0;
    bool storesSettled = false;
    // the host's save as a whole
    Pin hostScope;                              // host: the save it was said about
    uint32_t saveId = 0;                        // host: a number for it; another save, another number
    bool again = false;                         // host: another save was picked: all anew
    bool hostIn = false;                        // joiner: the copy is the host's now, not our own
    uint32_t hostSave = 0;                      // ... and which
    bool wantHub = false;                       // joiner: the Hub is to be loaded again
    double hubAgain = 0;                        // ... and since when it is
    bool bare = false;                          // joiner: just come from the menu: what they carry is from their own game
} EC;
struct EcoGuest {  // host: the session with one guest
    uint32_t helloSession = 0, helloEpoch = 0;  // whom you greeted
    double helloAt = -1e9, gone = 0;            // ...last; when they were last here
    bool refused = false, live = false;         // their game can't; they work on our save
    uint32_t lastSpend = 0;                     // the last of their spendings that's counted
};
static PerFriend<EcoGuest> g_ecoGuest;
#define EG g_ecoGuest[g_who]
static int EcoTo() { return IsHost() ? 0 : SlotOf(0); }  // whom the save is talked about with: a guest only with the host
static bool WholeSave() {
    static const bool off = TEST_SWITCH("WHOLESAVE_OFF");
    return !off;
}
static volatile bool g_ecoGuardFiles = false;  // while the joiner's own files are off limits
static bool EcoJoined() { return EC.swapped && EC.live; }

static void EcoResolve() {
    if (!NA.tried) return;  // too early: ask again later
    EA.tried = true;
    if (!NA.ok) return;
    EA.SaveMgr = FindClass("Footlong", "SaveManager");
    EA.Scope = FindClass("Footlong.Save", "SaveDataScope");
    Il2CppClass* Comp = FindClass("Footlong.Save", "VersionedJsonSaveComponent");
    Il2CppClass* Zip = FindClass("Footlong.Save", "CompressionUtils");
    if (!EA.SaveMgr || !EA.Scope || !Comp || !Zip) return;
    EA.fIndex = il2cpp_class_get_field_from_name(EA.SaveMgr, "_currentProfileIndex");
    if (Il2CppClass* VF = FindClass("", "ViewFade")) {
        EA.mFade = FindMethod(VF, "FadeToColor", 3), EA.fFadeTo = il2cpp_class_get_field_from_name(VF, "targetColor");
        if (!EA.fFadeTo) EA.mFade = nullptr;
    }
    LOG("the joiner sees the Hub load only once (125): %s", EA.mFade ? "available" : "missing");
    EA.fScopes = il2cpp_class_get_field_from_name(EA.SaveMgr, "_profileScopes");
    EA.mSetActive = FindMethod(EA.SaveMgr, "SetActiveProfile", 1);
    EA.mScopeCtor = FindMethod(EA.Scope, ".ctor", 2);
    EA.mScopeSave = FindMethod(EA.Scope, "Save", 1);
    EA.offRoot = FieldOff(EA.Scope, "_rootFolder");
    EA.offComps = FieldOff(EA.Scope, "_loadedSaveComponents");
    EA.offSettings = FieldOff(EA.Scope, "<JsonSerializerSettings>k__BackingField");
    EA.offDisposed = FieldOff(EA.Scope, "_disposed");
    EA.mPack = FindMethod(Zip, "WriteCompressedBytes", 1);
    EA.mUnpack = FindMethod(Zip, "ReadCompressedBytes", 1);
    EA.mDirtySave = FindMethod(Comp, "SetDirtyAndSave", 0);
    EA.VendOS = FindClass("Footlong.VendOS", "VendOS");
    if (EA.VendOS) {
        EA.fWallet = il2cpp_class_get_field_from_name(EA.VendOS, "_sharedInternalCurrency");
        EA.fLastLevel = il2cpp_class_get_field_from_name(EA.VendOS, "_lastLevel");
    }
    EA.WOM = FindClass("", "WorkOrderManager");
    if (EA.WOM) {
        EA.mReload = FindMethod(EA.WOM, "Reload", 0);
        EA.mOrderUI = FindMethod(EA.WOM, "UpdateWorkorderUIImmediate", 0);
        EA.offRunning = FieldOff(EA.WOM, "runningWorkOrders");
    }
    EA.InVentO = FindClass("Footlong", "InVentO");
    Il2CppClass* Grid = FindClass("Footlong", "GridStorage");
    if (EA.InVentO && Grid) {
        EA.fInventos = il2cpp_class_get_field_from_name(EA.InVentO, "all");
        EA.mSavePage = FindMethod(EA.InVentO, "SaveCurrentPage", 0);
        EA.mChangePage = FindMethod(EA.InVentO, "ChangePage", 2);
        EA.mPageCount = FindMethod(EA.InVentO, "UpdatePageCount", 0);
        EA.mInterface = FindMethod(EA.InVentO, "UpdateInterface", 0);
        EA.offGrid = FieldOff(EA.InVentO, "grid");
        EA.offTarget = FieldOff(EA.InVentO, "targetPage");
        EA.offShowing = FieldOff(EA.InVentO, "displayingPage");
        EA.offChanging = FieldOff(EA.InVentO, "pageChangeState");
        EA.offStored = FieldOff(Grid, "allStored");
        EA.offPlacing = FieldOff(Grid, "allPlacing");
        EA.offDeserializing = FieldOff(Grid, "deserializing");
    }
    if (Il2CppClass* Slot = FindClass("Footlong", "SaveSlotButtonNew")) EA.slotType = TypeObj(Slot), EA.mSlotDraw = FindMethod(Slot, "Redraw", 0);
    LOG("the main menu's save slots show your own save again (40): %s", EA.slotType && EA.mSlotDraw ? "available" : "missing");
    EA.Store = FindClass("Footlong", "Store");
    if (Il2CppClass* Tree = FindClass("Footlong", "MeatmasTree")) {
        EA.treeType = TypeObj(Tree);
        EA.mLoadTree = FindMethod(Tree, "LoadState", 0);
    }
    if (Il2CppClass *S = FindClass("Footlong.Serialization", "SavedPlayerState"), *P = FindClass("Footlong", "Player"), *Fl = FindClass("Footlong", "FLSceneManager"); S && P && Fl) {
        EA.offWorn = FieldOff(S, "Wearables"), EA.offPockets = FieldOff(S, "Pockets");
        EA.offInHand[0] = FieldOff(S, "HoldingInHandLeft"), EA.offInHand[1] = FieldOff(S, "HoldingInHandRight");
        EA.mPlayerState = FindMethod(P, "SaveState", 1), EA.fBetween = FieldOf(Fl, "PlayerStateBetweenScenes");
    }
    LOG("the joiner comes into the host's Hub without what they carried in their own game (125): %s",
        EA.offWorn && EA.offPockets && EA.offInHand[0] && EA.offInHand[1] && EA.mPlayerState && EA.fBetween ? "available" : "missing");
    EA.StoreMgr = FindClass("Footlong", "StoreManager");
    if (EA.Store && EA.StoreMgr) {
        EA.storeType = TypeObj(EA.Store);
        EA.mRestoreStore = FindMethod(EA.Store, "RestoreState", 1);
        EA.offStoreDef = FieldOff(EA.Store, "storeDef");
        EA.mSavedStore = FindMethod(EA.StoreMgr, "LoadSavedStore", 2);
    }
    if (Il2CppClass* Rnd = FindClass("UnityEngine", "Random")) {
        EA.mRndGet = FindMethod(Rnd, "get_state", 0);
        EA.mRndSet = FindMethod(Rnd, "set_state", 1);
        EA.mRndInit = FindMethod(Rnd, "InitState", 1);
    }
    EA.ok = EA.fIndex && EA.fScopes && EA.mSetActive && EA.mScopeCtor && EA.mScopeSave && EA.offRoot && EA.offComps &&
            EA.offSettings && EA.offDisposed && EA.mPack && EA.mUnpack && EA.mDirtySave;
    LOG("shared economy: %s", EA.ok ? "available" : "unavailable");
}

static int ProfileIndex() {
    int i = -1;
    il2cpp_field_static_get_value(EA.fIndex, &i);
    return i;
}
// The place in the game's list of save scopes where a profile's is kept
static Il2CppObject** ScopeSlot(int index, Il2CppObject** items) {
    Il2CppObject* list = nullptr;
    il2cpp_field_static_get_value(EA.fScopes, &list);
    if (!list || index < 0 || index >= *(int*)((char*)list + 0x18)) return nullptr;
    *items = *(Il2CppObject**)((char*)list + 0x10);
    if (!*items || (uint32_t)index >= il2cpp_array_length(*items)) return nullptr;
    return (Il2CppObject**)((char*)*items + 0x20) + index;
}
static Il2CppObject* CurrentScope() {
    Il2CppObject* items;
    Il2CppObject** s = ScopeSlot(ProfileIndex(), &items);
    return s ? *s : nullptr;
}
// Host's values may only ever be written into the stand-in (or, for the host, its own)
static bool EcoMayWrite() {
    if (g_cfg.mode == Config::HOST) return true;
    return EC.swapped && ProfileIndex() == EC.index && CurrentScope() == il2cpp_gchandle_get_target(EC.ours);
}

// A save component the game has loaded, by its class
static Il2CppObject* FindComp(const char* cls) {
    // each Meatmas tree has a component of its own: with several, which is which isn't known
    bool tree = !strcmp(cls, "SavedMeatmasTreeState");
    Il2CppObject* found = nullptr;
    Il2CppObject* scope = CurrentScope();
    Il2CppObject* dict = scope ? *(Il2CppObject**)((char*)scope + EA.offComps) : nullptr;
    char* entries = dict ? *(char**)((char*)dict + 0x18) : nullptr;  // Dictionary<string, ISaveComponent>
    int n = dict ? *(int*)((char*)dict + 0x20) : 0;
    for (int i = 0; entries && i < n && i < (int)il2cpp_array_length(entries); i++) {
        char* e = entries + 0x20 + i * 24;  // { int hash, int next, string key, component }
        Il2CppObject* c = *(int*)e >= 0 || *(Il2CppObject**)(e + 8) ? *(Il2CppObject**)(e + 16) : nullptr;
        if (!c || strcmp(il2cpp_class_get_name(il2cpp_object_get_class(c)), cls)) continue;
        if (!tree) return c;
        if (found) return nullptr;
        found = c;
    }
    return found;
}

static uint32_t HashBytes(uint32_t h, const void* p, size_t n) {
    const char* b = (const char*)p;
    uint64_t x = h, w;
    for (; n >= 8; n -= 8, b += 8) memcpy(&w, b, 8), x = (x ^ w) * 0x9E3779B97F4A7C15ull, x ^= x >> 32;
    if (n >= 4) {
        uint32_t half;
        memcpy(&half, b, 4);
        x = (x ^ half) * 0x9E3779B97F4A7C15ull, x ^= x >> 32;
    }
    return (uint32_t)x;
}
static const size_t kFingerMost = 1u << 20;  // bytes of one collection that are looked at
// Of one field: a list's, set's, dictionary's or array's head and contents, looked at raw
static uint32_t FieldFinger(uint32_t h, char* c, bool pages) {
    const char* cn = il2cpp_class_get_name(il2cpp_object_get_class((Il2CppObject*)c));
    const size_t len = strlen(cn);
    if (len > 2 && !strcmp(cn + len - 2, "[]")) {
        h = HashBytes(h, c + 0x18, 8);
        return HashBytes(h, c + 0x20, std::min<size_t>(il2cpp_array_get_byte_length(c), kFingerMost));
    }
    const bool list = !strncmp(cn, "List", 4);
    h = HashBytes(h, c + 0x10, list ? 16 : 24);
    char* arr = *(char**)(c + (list ? 0x10 : 0x18));
    if (!arr) return h;
    h = HashBytes(h, arr + 0x20, std::min<size_t>(il2cpp_array_get_byte_length(arr), kFingerMost));
    const int n = pages && list ? *(int*)(c + 0x18) : 0;
    for (int i = 0; i < n && i < (int)il2cpp_array_length(arr); i++) {
        char* e = (char*)ArrayAt(arr, i);  // a storage page: its size and the list of its items
        char* items = e ? *(char**)(e + 0x18) : nullptr;
        if (items) h = HashBytes(h, items + 0x10, 16);
    }
    return h;
}
// Changes when the component's collections do. parts: each field's own
static uint32_t Finger(Il2CppObject* comp, Doc& d, uint32_t* parts = nullptr) {
    const uint32_t start = HashBytes(2166136261u, &comp, 8);
    uint32_t h = start;
    if (d.way == DW_SELDOM) return h;
    DocFields(d, comp);
    const bool pages = &d == &g_docs[DOC_INVENTORY];
    for (int i = 0; i < 11 && d.fields[i]; i++) {
        uint32_t f = start;
        if (d.at[i] && d.plain[i]) f = (f ^ *((uint8_t*)comp + d.at[i])) * 16777619u;  // the only one there is is a yes or no
        else if (char* c = d.at[i] ? *(char**)((char*)comp + d.at[i]) : nullptr) f = FieldFinger(f, c, pages);
        if (parts) parts[i] = f;
        h = (h ^ f) * 16777619u;
    }
    return h;
}

// What took longer than a frame has, by document and step: the log says so
struct SlowStep {
    const char *what, *cls;
    double t0 = NowSec();
    SlowStep(const char* w, const char* c) : what(w), cls(c) {}
    ~SlowStep() {
        static int lines = 0;
        double ms = (NowSec() - t0) * 1000;
        if (ms > 8 && lines < 80) lines++, LOG("shared save: %s took %.0f ms (%s)", what, ms, cls);
    }
};

// Reading a document through the game's JSON writer takes 4 to 10 ms, and every kill changes one number in the work orders
static bool PlainText(Il2CppObject* s, std::string* out) {
    if (strcmp(il2cpp_class_get_name(il2cpp_object_get_class(s)), "String")) return false;
    *out = ManagedToUtf8((Il2CppString*)s);
    for (char c : *out)
        if (c < 0x20 || c > 0x7e || c == '"' || c == '\\') return false;  // written with an escape
    return true;
}
static bool ReadField(char* c, J* j) {
    const char* cn = c ? il2cpp_class_get_name(il2cpp_object_get_class((Il2CppObject*)c)) : "";
    const bool set = !strcmp(cn, "HashSet`1");
    char* arr = set || !strcmp(cn, "Dictionary`2") ? *(char**)(c + 0x18) : nullptr;
    const size_t each = set ? 16 : 24, n = arr ? il2cpp_array_length(arr) : 0;
    if (j->t != (set ? 'a' : 'o') || !n || il2cpp_array_get_byte_length(arr) != n * each) return false;
    J now;
    now.t = j->t;
    std::string s;
    for (size_t i = 0; i < n; i++) {
        char* e = arr + 0x20 + i * each;
        Il2CppObject* text = *(Il2CppObject**)(e + 8);
        if (!text) continue;  // a free one
        if (!PlainText(text, &s)) return false;
        if (set) now.a.emplace_back(), now.a.back().v = '"' + s + '"';
        else now.o.emplace_back(s, JNum(*(int*)(e + 16)));
    }
    const int count = *(int*)(c + 0x20) - (set ? 0 : *(int*)(c + 0x28));
    if (count != (int)(now.a.size() + now.o.size())) return false;
    *j = std::move(now);
    return true;
}
static std::string FieldKey(const char* f) {  // "<Name>k__BackingField" is written as Name
    const char* end = strchr(f, '>');
    return *f == '<' && end ? std::string(f + 1, end - f - 1) : std::string(f);
}
static bool ReadChanged(Il2CppObject* comp, Doc& d, const uint32_t* parts) {
    if (!d.readOk || !PlainDoc(d)) return false;
    std::vector<std::pair<J*, J>> news;
    for (int i = 0; i < 11 && d.fields[i]; i++) {
        if (parts[i] == d.part[i]) continue;
        J* had = d.at[i] ? d.read.get(FieldKey(d.fields[i])) : nullptr;
        if (!had) return false;
        J now;
        now.t = had->t;
        if (!ReadField(*(char**)((char*)comp + d.at[i]), &now)) return false;
        news.emplace_back(had, std::move(now));
    }
    for (auto& n : news) *n.first = std::move(n.second);
    return true;
}
// What this game has of it. inFull: nothing seems to have changed; look whether that's true
static bool ReadDoc(Doc& d, J* out, bool inFull = false) {
    TIMED_D("save: reading a document");
    Il2CppObject* c = FindComp(d.cls);
    if (!c) return false;
    uint32_t parts[11] = {};
    d.finger = Finger(c, d, parts);
    if (!inFull && ReadChanged(c, d, parts)) {
        memcpy(d.part, parts, sizeof(parts));
        *out = d.read;
        return true;
    }
    void* a[3] = {c, il2cpp_type_get_object(il2cpp_class_get_type(il2cpp_object_get_class(c))), JsonSettings()};
    Il2CppObject* s;
    {
        SlowStep slow("the game writing it out", d.cls);
        s = SafeInvoke(NA.mSerialize, nullptr, a, "reading the save");
    }
    SlowStep slow("reading that", d.cls);
    if (!s || !JParse(ManagedToUtf8((Il2CppString*)s), out) || out->t != 'o') return d.readOk = false;
    out->drop("DumpQueue");  // what's waiting to be put into the storage is for the host's game to do
    if (PlainDoc(d)) {
        if (d.readOk && !memcmp(d.part, parts, sizeof(parts)) && !JEq(*out, d.read)) {
            d.hides = true;
            LOG("shared save: something in %s changed unnoticed: it's read in full from now on", d.cls);
        }
        d.read = *out;
        memcpy(d.part, parts, sizeof(parts));
        d.readOk = !d.hides;
    }
    if (&d == &g_docs[DOC_TREE]) SnapToKnown(out, d.base);
    return true;
}

static GcHandle g_ecoUnsaved = 0;
static double g_ecoUnsavedAt = 0;
static void SaveWhenQuiet(bool now) {
    if (!g_ecoUnsaved || (!now && NowSec() - g_ecoUnsavedAt < 3.0)) return;
    Il2CppObject* c = il2cpp_gchandle_get_target(g_ecoUnsaved);
    if (c) SafeCall(EA.mDirtySave, c, nullptr, "saving");
    FreeHandle(g_ecoUnsaved);
}

// Puts a document into the game's live component, so everything that holds on to it sees it
static bool WriteDoc(Doc& d, const J& j) {
    TIMED_D("save: writing a document");
    Il2CppObject* c = EcoMayWrite() ? FindComp(d.cls) : nullptr;
    if (!c) return false;
    SlowStep slow("the game taking it over", d.cls);
    Il2CppClass* k = il2cpp_object_get_class(c);
    DocFields(d, c);
    // what's the same already stays as it is: the game reads less, and reading it back is quick
    bool same[11] = {}, some = false, all = true;
    J less;
    if (d.readOk && PlainDoc(d)) {
        uint32_t parts[11] = {};
        Finger(c, d, parts);
        less = j;
        for (int i = 0; i < 11 && d.fields[i]; i++) {
            const std::string key = FieldKey(d.fields[i]);
            const J *has = d.read.get(key), *to = j.get(key);
            same[i] = parts[i] == d.part[i] && has && to && JEq(*has, *to);
            some |= same[i], all &= same[i];
            if (same[i]) less.drop(key);
        }
    }
    const bool part = some && !all;
    if (!part) memset(same, 0, sizeof(same));
    void* a[3] = {il2cpp_string_new(JText(part ? less : j).c_str()), il2cpp_type_get_object(il2cpp_class_get_type(k)), JsonSettings()};
    Il2CppObject* n = SafeInvoke(NA.mDeserialize, nullptr, a, "applying the shared save");
    if (!n || il2cpp_object_get_class(n) != k) return false;
    for (int i = 0; i < 11 && d.fields[i]; i++) {
        const size_t off = d.at[i];
        if (!off || same[i]) continue;
        if (d.plain[i]) {
            memcpy((char*)c + off, (char*)n + off, (size_t)d.plain[i]);
            continue;
        }
        if (Il2CppObject* x = *(Il2CppObject**)((char*)n + off)) StoreRef(c, (char*)c + off, x);
    }
    d.finger = Finger(c, d);
    if (g_cfg.mode == Config::HOST) {  // the host's save keeps it: written once, when it's quiet
        FreeHandle(g_ecoUnsaved);
        g_ecoUnsaved = il2cpp_gchandle_new(c, false);
        g_ecoUnsavedAt = NowSec();
    }
    return true;
}

// ==== making the game show a changed document ====

static void EachInVentO(const std::function<void(Il2CppObject*)>& f) {
    Il2CppObject* list = nullptr;
    if (EA.fInventos && EA.mSavePage && EA.mChangePage && EA.offGrid && EA.offShowing && EA.offChanging && EA.offTarget)
        il2cpp_field_static_get_value(EA.fInventos, &list);
    void* items = list ? *(void**)((char*)list + 0x10) : nullptr;
    int n = list ? *(int*)((char*)list + 0x18) : 0;
    for (int i = 0; items && i < n && i < (int)il2cpp_array_length(items); i++) {
        Il2CppObject* v = (Il2CppObject*)ArrayAt(items, i);
        if (UAlive(v)) f(v);
    }
}

// An open storage holds its items itself and writes them to the save when it's closed
static bool PageDiffers(int page, void* stored, int n) {
    Il2CppObject* c = FindComp("InventorySaveData");
    Doc& d = g_docs[DOC_INVENTORY];
    if (c) DocFields(d, c);
    char* pages = c && d.at[0] ? *(char**)((char*)c + d.at[0]) : nullptr;
    void* arr = pages ? *(void**)(pages + 0x10) : nullptr;
    if (!arr || page >= *(int*)(pages + 0x18) || page >= (int)il2cpp_array_length(arr)) return false;
    char* p = (char*)ArrayAt(arr, (uint32_t)page);
    char* items = p ? *(char**)(p + 0x18) : nullptr;
    void* ia = items ? *(void**)(items + 0x10) : nullptr;
    int m = items ? *(int*)(items + 0x18) : 0;
    if (m != n) return true;
    static size_t offMin = 0, offRect = 0;
    static std::vector<uint64_t> a, b;
    a.clear(), b.clear();
    for (int i = 0; i < n && ia && stored && i < (int)il2cpp_array_length(ia) && i < (int)il2cpp_array_length(stored); i++) {
        Il2CppObject *g = (Il2CppObject*)ArrayAt(stored, i), *s = (Il2CppObject*)ArrayAt(ia, i);
        if (!g || !s) return false;
        if (!offMin) offMin = FieldOff(il2cpp_object_get_class(g), "min");
        if (!offRect) offRect = FieldOff(il2cpp_object_get_class(s), "rectMin");
        if (!offMin || !offRect) return false;
        uint64_t v;
        memcpy(&v, (char*)g + offMin, 8), a.push_back(v);
        memcpy(&v, (char*)s + offRect, 8), b.push_back(v);
    }
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a != b;
}
static void FlushGrids() {
    EachInVentO([&](Il2CppObject* v) {
        int page = *(int*)((char*)v + EA.offShowing);
        Il2CppObject* g = *(Il2CppObject**)((char*)v + EA.offGrid);
        if (page < 0 || *((bool*)v + EA.offChanging) || !UAlive(g) || !EA.offStored) return;
        if (EA.offDeserializing && *((bool*)g + EA.offDeserializing)) return;
        char* list = *(char**)((char*)g + EA.offStored);
        void* items = list ? *(void**)(list + 0x10) : nullptr;
        int n = list ? *(int*)(list + 0x18) : 0;
        if (PageDiffers(page, items, n)) SafeCall(EA.mSavePage, v, nullptr, "saving the open storage page");
    });
}
static bool PlacingSomething() {  // an item is being held over an open storage
    bool yes = false;
    EachInVentO([&](Il2CppObject* v) {
        Il2CppObject* g = *(Il2CppObject**)((char*)v + EA.offGrid);
        char* list = UAlive(g) && EA.offPlacing ? *(char**)((char*)g + EA.offPlacing) : nullptr;
        yes |= list && *(int*)(list + 0x18) > 0;
    });
    return yes;
}

// While a page is being changed the game ignores a call to show another, and would later save what it shows over what we wrote
static bool PageChanging() {
    bool yes = false;
    EachInVentO([&](Il2CppObject* v) { yes |= *((bool*)v + EA.offChanging); });
    return yes;
}

static CachedSingleton g_womSingle;  // the one WorkOrderManager
static Il2CppObject* WorkOrderMgr() { return EA.WOM ? Single(g_womSingle, EA.WOM) : nullptr; }
static void EachRunningOrder(const std::function<void(Il2CppObject*)>& f) {
    Il2CppObject* m = EA.offRunning ? WorkOrderMgr() : nullptr;
    char* list = m ? *(char**)((char*)m + EA.offRunning) : nullptr;
    void* items = list ? *(void**)(list + 0x10) : nullptr;
    for (int i = 0; items && i < *(int*)(list + 0x18) && i < (int)il2cpp_array_length(items); i++)
        if (Il2CppObject* o = (Il2CppObject*)ArrayAt(items, i)) f(o);
}
// Loading the orders again makes their scripts again; the ones there are go first
static void DropOrderScripts() {
    EachRunningOrder([](Il2CppObject* o) {
        if (!EA.offInstance) EA.offInstance = FieldOff(il2cpp_object_get_class(o), "workOrderPrefabInstance");
        Il2CppObject* inst = EA.offInstance ? *(Il2CppObject**)((char*)o + EA.offInstance) : nullptr;
        if (UAlive(inst)) DestroyLater(inst);
    });
}

// Only orders taken or given up: start or stop just those
static struct {
    bool looked = false;
    const MethodInfo *mStartDef = nullptr, *mAbandon = nullptr, *mDefLoad = nullptr;
    size_t offDefs = 0, offDefRef = 0, offDefData = 0, offWoRef = 0, offUnlocked = 0, offCompleted = 0;
} WOF;
static void LookUpFastOrders() {
    if (WOF.looked || !EA.WOM) return;  // Marked as done then, it stayed off
    WOF.looked = true;
    if (!WOF.offDefs) WOF.offDefs = FieldOff(EA.WOM, "workOrderDefs");
    if (!WOF.mStartDef) WOF.mStartDef = FindMethod(EA.WOM, "StartWorkOrder", 1, "Footlong.WorkOrderDefinition");
    if (!WOF.mAbandon) WOF.mAbandon = FindMethod(EA.WOM, "Abandon", 1);
    Il2CppClass* def = FindClass("Footlong", "WorkOrderDefinition");
    if (def) {
        if (!WOF.offDefRef) WOF.offDefRef = FieldOff(def, "RefId");          // its string _refId comes first
        if (!WOF.offDefData) WOF.offDefData = FieldOff(def, "workOrderData");
        if (!WOF.mDefLoad) WOF.mDefLoad = FindMethod(def, "Load", 0);
    }
    LOG("work orders, starting and stopping only the changed ones (38): %s",
        WOF.offDefs && WOF.mStartDef && WOF.mAbandon && WOF.offDefRef && WOF.offDefData && WOF.mDefLoad ? "available" : "missing");
}
static std::string RefOf(Il2CppObject* o, size_t off) {  // an ExternalReference's _refId (its first field)
    Il2CppString* s = o && off ? *(Il2CppString**)((char*)o + off) : nullptr;
    return s ? ManagedToUtf8(s) : std::string();
}
static bool RefSet(const J* j, std::map<std::string, bool>* out) {  // ["ref", ...]
    if (!j) return true;  // none
    if (j->t != 'a') return false;
    for (auto& x : j->a) {
        if (x.t != 'v' || x.v.size() < 3 || x.v.front() != '"' || x.v.back() != '"' || x.v.find('\\') != std::string::npos) return false;
        (*out)[x.v.substr(1, x.v.size() - 2)] = true;
    }
    return true;
}
static std::vector<Il2CppObject*> OrderListItems(char* list) {
    std::vector<Il2CppObject*> v;
    void* items = list ? *(void**)(list + 0x10) : nullptr;
    for (int i = 0; items && i < *(int*)(list + 0x18) && i < (int)il2cpp_array_length(items); i++)
        if (Il2CppObject* o = (Il2CppObject*)ArrayAt(items, i)) v.push_back(o);
    return v;
}
static Il2CppObject* RunningOrder(Il2CppObject* m, const std::string& ref) {
    for (Il2CppObject* o : OrderListItems(*(char**)((char*)m + EA.offRunning))) {
        if (!WOF.offWoRef) WOF.offWoRef = FieldOff(il2cpp_object_get_class(o), "woRef");
        if (WOF.offWoRef && RefOf(o, WOF.offWoRef) == ref) return o;
    }
    return nullptr;
}
// true: done here; false: the full Reload has to do it
static bool FastOrders(Il2CppObject* m, const J& was, const J& is) {
    if (TEST_SWITCH("WOFAST_OFF")) return false;
    static const char* kMay[] = {"RunningWorkOrdersRefs", "SeenWorkOrdersRefs", "ObjectiveProgress", "ObjectiveProgressTarget",
                                 "CompletedObjectives"};
    for (auto& p : is.o) {
        const J* w = was.get(p.first);
        if (w && JEq(*w, p.second)) continue;
        bool may = false;
        for (const char* k : kMay) may |= p.first == k;
        if (!may) return false;  // unlocked, completed, a made-up order...: the game's own way
    }
    for (auto& p : was.o)
        if (!is.get(p.first)) return false;
    std::map<std::string, bool> a, b;
    if (!RefSet(was.get("RunningWorkOrdersRefs"), &a) || !RefSet(is.get("RunningWorkOrdersRefs"), &b)) return false;
    LookUpFastOrders();
    if (!EA.offRunning || !WOF.offDefs || !WOF.mStartDef || !WOF.mAbandon || !WOF.offDefRef || !WOF.offDefData || !WOF.mDefLoad)
        return false;
    std::map<std::string, Il2CppObject*> defs;
    for (Il2CppObject* d : OrderListItems(*(char**)((char*)m + WOF.offDefs))) defs[RefOf(d, WOF.offDefRef)] = d;
    std::vector<Il2CppObject*> start, stop;
    for (auto& rb : b) {
        const std::string& r = rb.first;
        if (a.count(r) || RunningOrder(m, r)) continue;  // already running here: the echo of this game's own
        auto d = defs.find(r);
        Il2CppObject* data = d != defs.end() ? *(Il2CppObject**)((char*)d->second + WOF.offDefData) : nullptr;
        if (!data) return false;
        if (!WOF.offUnlocked) WOF.offUnlocked = FieldOff(il2cpp_object_get_class(data), "isUnlocked");
        if (!WOF.offCompleted) WOF.offCompleted = FieldOff(il2cpp_object_get_class(data), "isCompleted");
        if (!WOF.offUnlocked || !WOF.offCompleted || *((bool*)data + WOF.offCompleted)) return false;
        start.push_back(d->second);
    }
    for (auto& ra : a) {
        const std::string& r = ra.first;
        if (b.count(r)) continue;
        if (Il2CppObject* o = RunningOrder(m, r)) stop.push_back(o);
        else if (!defs.count(r)) return false;  // not known here: the game's own way
    }
    for (Il2CppObject* o : stop) {
        void* x[1] = {o};
        std::string r = RefOf(o, WOF.offWoRef);
        if (!SafeCall(WOF.mAbandon, m, x, "stopping a work order") || RunningOrder(m, r)) return false;
    }
    for (Il2CppObject* d : start) {
        Il2CppObject* data = *(Il2CppObject**)((char*)d + WOF.offDefData);
        if (!*((bool*)data + WOF.offUnlocked)) SafeCall(WOF.mDefLoad, d, nullptr, "reading a work order");
        void* x[1] = {d};
        if (!SafeCall(WOF.mStartDef, m, x, "starting a work order") || !RunningOrder(m, RefOf(d, WOF.offDefRef))) return false;
    }
    LOG("work orders: %d started and %d stopped as your friend did, without loading them all again (38)", (int)start.size(),
        (int)stop.size());
    return true;
}

static void ShowOrders(const J& was, const J& is) {
    Il2CppObject* m = WorkOrderMgr();
    if (!m || !EA.mReload) return;
    bool only = true;  // only progress?
    for (auto& p : is.o) {
        const J* w = was.get(p.first);
        if (w && JEq(*w, p.second)) continue;
        only &= p.first == "ObjectiveProgress" || p.first == "ObjectiveProgressTarget" || p.first == "CompletedObjectives" ||
                p.first == "SeenWorkOrdersRefs";
    }
    if (!only && !FastOrders(m, was, is)) {
        DropOrderScripts();
        SafeCall(EA.mReload, m, nullptr, "loading the work orders");
        return;
    }
    EachRunningOrder([](Il2CppObject* o) {
        if (!EA.offObjectives) EA.offObjectives = FieldOff(il2cpp_object_get_class(o), "objectives");
        char* list = EA.offObjectives ? *(char**)((char*)o + EA.offObjectives) : nullptr;
        void* items = list ? *(void**)(list + 0x10) : nullptr;
        for (int i = 0; items && i < *(int*)(list + 0x18) && i < (int)il2cpp_array_length(items); i++) {
            Il2CppObject* ob = (Il2CppObject*)ArrayAt(items, i);
            if (!ob) continue;
            if (!EA.mObjLoad) EA.mObjLoad = FindMethod(il2cpp_object_get_class(ob), "Load", 1);
            void* a[1] = {o};
            if (EA.mObjLoad) SafeCall(EA.mObjLoad, ob, a, "updating a work order");
        }
    });
    if (EA.mOrderUI) SafeCall(EA.mOrderUI, m, nullptr, "showing the work orders");
}

static int LiveStores(std::vector<Il2CppObject*>* out) {
    void* arr = EA.storeType && H.mFindByType
                    ? ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(EA.storeType, 0, 0, H.mFindByType)
                    : nullptr;
    int n = 0;
    for (uint32_t i = 0; arr && i < il2cpp_array_length(arr); i++)
        if (UAlive((Il2CppObject*)ArrayAt(arr, i))) {
            n++;
            if (out) out->push_back((Il2CppObject*)ArrayAt(arr, i));
        }
    return n;
}
static void ShowStores() {
    static CachedSingleton mgr;
    Il2CppObject* m = EA.mRestoreStore && EA.mSavedStore && EA.offStoreDef ? Single(mgr, EA.StoreMgr) : nullptr;
    if (!m) return;
    std::vector<Il2CppObject*> stores;
    LiveStores(&stores);
    for (Il2CppObject* s : stores) {
        Il2CppObject* state = nullptr;
        void* a[2] = {(char*)s + EA.offStoreDef, &state};
        Il2CppObject* got = SafeInvoke(EA.mSavedStore, m, a, "reading a store's stock");
        if (!got || !*((bool*)got + 0x10) || !state) continue;
        void* b[1] = {state};
        SafeCall(EA.mRestoreStore, s, b, "filling a store");
    }
}

static bool StoresAreBoxes();  // stores.inc: box by box; then the saved stock is only written, never shown
static void ChiprUploaded();  // chipr.inc
static void ShowGifts(const J& is);  // gifts.inc
static void ShowDoc(int i, const J& was, const J& is) {
    SlowStep slow("the game showing it", g_docs[i].cls);
    if (i == DOC_ORDERS) ShowOrders(was, is);
    if (i == DOC_VENDOS) ChiprUploaded();  // 93: ChipR says what's left to upload
    if (i == DOC_STORES && !StoresAreBoxes()) ShowStores();
    if (i == DOC_GIFTS) ShowGifts(is);
    if (i == DOC_TREE && EA.mLoadTree)
        for (Il2CppObject* tree : AllOf(EA.treeType)) SafeCall(EA.mLoadTree, tree, nullptr, "decorating the tree");
    if (i == DOC_FLAGS)
        EachInVentO([](Il2CppObject* v) {
            if (EA.mPageCount) SafeCall(EA.mPageCount, v, nullptr, "updating the storage");
            if (EA.mInterface) SafeCall(EA.mInterface, v, nullptr, "updating the storage");
        });
    if (i == DOC_INVENTORY) {
        const J *a = was.get("InventoryPages"), *b = is.get("InventoryPages");
        EachInVentO([&](Il2CppObject* v) {
            int page = *((bool*)v + EA.offChanging) ? *(int*)((char*)v + EA.offTarget) : *(int*)((char*)v + EA.offShowing);
            if (page < 0 || !b || page >= (int)b->a.size()) return;
            if (a && page < (int)a->a.size() && JNear(a->a[page], b->a[page])) return;
            bool save = false;  // what it shows is out of date
            void* args[2] = {&page, &save};
            SafeCall(EA.mChangePage, v, args, "showing the changed storage page");
        });
    }
}

// ==== the stand-in for the joiner's save ====

static bool CopyFile(const std::string& from, const std::string& to) {
    FILE* r = fopen(from.c_str(), "rb");
    if (!r) return false;
    FILE* w = fopen(to.c_str(), "wb");
    bool ok = w != nullptr;
    char buf[8192];
    size_t n, total = 0;
    while (ok && (n = fread(buf, 1, sizeof(buf), r)) > 0) {
        ok = fwrite(buf, 1, n, w) == n;
        total += n;
    }
    ok = ok && !ferror(r);
    fclose(r);
    if (w) ok = fclose(w) == 0 && ok;
    struct stat a, b;
    return ok && !stat(from.c_str(), &a) && !stat(to.c_str(), &b) && a.st_size == b.st_size && (size_t)b.st_size == total;
}
static bool MakeDir(const std::string& d) { return mkdir(d.c_str(), 0775) == 0 || errno == EEXIST; }
// Copies a folder; what the target has and the source hasn't goes (targets are this mod's own folders)
static int CopyFolder(const std::string& from, const std::string& to, int depth = 0) {
    if (depth > 4 || !MakeDir(to)) return -1;
    std::unordered_set<std::string> names;
    DIR* d = opendir(from.c_str());
    if (!d) return -1;
    int n = 0;
    while (dirent* e = readdir(d)) {
        std::string nm = e->d_name;
        if (nm == "." || nm == "..") continue;
        struct stat st;
        if (stat((from + "/" + nm).c_str(), &st)) continue;
        int got = S_ISDIR(st.st_mode) ? CopyFolder(from + "/" + nm, to + "/" + nm, depth + 1)
                                      : CopyFile(from + "/" + nm, to + "/" + nm) ? 1 : -1;
        if (got < 0) {
            closedir(d);
            return -1;
        }
        n += got;
        names.insert(nm);
    }
    closedir(d);
    if ((d = opendir(to.c_str()))) {
        std::vector<std::string> gone;
        while (dirent* e = readdir(d)) {
            std::string nm = e->d_name;
            if (nm != "." && nm != ".." && !names.count(nm)) gone.push_back(to + "/" + nm);
        }
        closedir(d);
        for (auto& g : gone) unlink(g.c_str());
    }
    return n;
}

typedef void (*WriteFileFn)(Il2CppString*, Il2CppString*, const MethodInfo*);
static WriteFileFn orig_WriteFile = nullptr;
static void hk_WriteFile(Il2CppString* path, Il2CppString* text, const MethodInfo* mi) {
    if (g_ecoGuardFiles && path) {
        std::string p = ManagedToUtf8(path);
        if (p.find("SaveData") != std::string::npos && p.find("Profile") != std::string::npos &&
            p.find("h3coop-session") == std::string::npos) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("kept the game from writing into your own save: %s", p.c_str());
            return;
        }
    }
    orig_WriteFile(path, text, mi);
}

static void EcoSayNo() {
    Wr w;
    w.u8(EC_NO);
    MsgSend(w.s);
}
static bool EcoFail(const char* why) {
    EC.failed = true;
    LOG("shared economy stays off: %s (your own save is untouched; you keep your own economy)", why);
    EcoSayNo();
    return false;
}

// ==== the save's parts and files ====

static std::string ScopeRoot(Il2CppObject* scope) {
    std::string s = scope ? ManagedToUtf8(*(Il2CppString**)((char*)scope + EA.offRoot)) : std::string();
    for (char& c : s)
        if (c == '\\') c = '/';
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}
// A save of its own in that folder, which the game reads but never writes: it's marked as closed
static Il2CppObject* ClosedScope(const std::string& dir, Il2CppObject* like) {
    Il2CppObject* scope = il2cpp_object_new(EA.Scope);
    void* ca[2] = {il2cpp_string_new(dir.c_str()), *(Il2CppObject**)((char*)like + EA.offSettings)};
    if (!scope || !SafeCall(EA.mScopeCtor, scope, ca, "making the co-op save")) return nullptr;
    *((volatile bool*)scope + EA.offDisposed) = true;
    return *((volatile bool*)scope + EA.offDisposed) ? scope : nullptr;
}
static void EachComp(Il2CppObject* scope, const std::function<void(Il2CppObject* key, Il2CppObject* comp)>& f) {
    Il2CppObject* dict = scope ? *(Il2CppObject**)((char*)scope + EA.offComps) : nullptr;
    char* entries = dict ? *(char**)((char*)dict + 0x18) : nullptr;  // as in FindComp
    int n = dict ? *(int*)((char*)dict + 0x20) : 0;
    for (int i = 0; entries && i < n && i < (int)il2cpp_array_length(entries); i++) {
        char* e = entries + 0x20 + i * 24;
        if (*(Il2CppObject**)(e + 8) && *(Il2CppObject**)(e + 16)) f(*(Il2CppObject**)(e + 8), *(Il2CppObject**)(e + 16));
    }
}
static struct {
    bool looked = false;
    size_t offPath = 0;
    const MethodInfo *mInit = nullptr, *mLoad = nullptr, *mSave = nullptr;
} SFL;
static void LookUpSaveFiles() {
    if (SFL.looked) return;
    SFL.looked = true;
    Il2CppClass* Comp = FindClass("Footlong.Save", "VersionedJsonSaveComponent");
    if (!SFL.offPath) SFL.offPath = FieldOff(Comp, "_filePath");
    if (!SFL.mInit) SFL.mInit = FindMethod(Comp, "Footlong.Save.ISaveComponent.Initialize", 2);
    if (!SFL.mLoad) SFL.mLoad = FindMethod(Comp, "Footlong.Save.ISaveComponent.LoadFromFile", 0);
    if (!SFL.mSave) SFL.mSave = FindMethod(Comp, "Footlong.Save.ISaveComponent.SaveToFile", 0);
    LOG("the whole save is the host's (125): %s", !WholeSave() ? "off (WHOLESAVE_OFF)" : SFL.offPath && SFL.mInit && SFL.mLoad && SFL.mSave ? "available" : "partly (a method wasn't found)");
}
// A part read from its file (or an empty one) and put into a save, as the game's GetOrCreateComponent does
static Il2CppObject* MakePart(Il2CppClass* k, Il2CppObject* key, const std::string& path, Il2CppObject* to) {
    if (!SFL.mInit || !SFL.mLoad) return nullptr;
    Il2CppObject* dict = *(Il2CppObject**)((char*)to + EA.offComps);
    const MethodInfo *ctor = FindMethod(k, ".ctor", 0), *put = dict ? FindMethod(il2cpp_object_get_class(dict), "set_Item", 2) : nullptr;
    Il2CppObject* n = ctor && put ? il2cpp_object_new(k) : nullptr;
    void* ia[2] = {to, il2cpp_string_new(path.c_str())};
    struct stat st;
    if (!n || !SafeCall(ctor, n, nullptr, "making a part of the save") || !SafeCall(SFL.mInit, n, ia, "making a part of the save")) return nullptr;
    if (!stat(path.c_str(), &st) && !SafeCall(SFL.mLoad, n, nullptr, "reading a part of the save")) return nullptr;
    void* pa[2] = {key, n};
    return SafeCall(put, dict, pa, "putting in a part of the save") ? n : nullptr;
}
// Host: the lessons and challenge scores are only looked up where they're shown
static void NeedParts() {
    LookUpSaveFiles();
    Il2CppObject* scope = CurrentScope();
    const MethodInfo *key = FindMethod(EA.Scope, "GetDictKey", 2), *file = FindMethod(EA.Scope, "GetFilePathInternal", 2);
    if (!scope || !key || !file) return;
    Il2CppString* names[2][2] = {{il2cpp_string_new("footlong.base"), il2cpp_string_new("Lessons")}, {}};
    Il2CppClass* Ch = FindClass("", "Challenge_Manager");
    if (FieldInfo* f = Ch ? il2cpp_class_get_field_from_name(Ch, "SaveComponentName") : nullptr) il2cpp_field_static_get_value(f, names[1]);
    Il2CppClass* k[2] = {NestedIn("", "SL_Manager", "LessonSaveData"), FindClass("Footlong.Challenge", "ChallengesSaveData")};
    for (int i = 0; i < 2; i++) {
        if (!k[i] || !names[i][0] || !names[i][1] || FindComp(g_docs[i ? DOC_CHALLENGES : DOC_LESSONS].cls)) continue;
        void* a[2] = {names[i][0], names[i][1]};
        Il2CppObject *ks = SafeInvoke(key, scope, a, "naming a part of the save"), *ps = SafeInvoke(file, scope, a, "naming a part of the save");
        bool ok = ks && ps && MakePart(k[i], ks, ManagedToUtf8((Il2CppString*)ps), scope);
        LOG("the save's %s: %s", kDocNames[i ? DOC_CHALLENGES : DOC_LESSONS], ok ? "ready for what your friend does" : "not readable now");
    }
}
// The same part of the save in another scope
static Il2CppObject* SamePart(Il2CppObject* comp, Il2CppObject* from, Il2CppObject* to) {
    LookUpSaveFiles();
    Il2CppObject *key = nullptr, *got = nullptr;
    EachComp(from, [&](Il2CppObject* k, Il2CppObject* c) { if (c == comp) key = k; });
    if (!key) return nullptr;
    const std::string name = ManagedToUtf8((Il2CppString*)key);
    EachComp(to, [&](Il2CppObject* k, Il2CppObject* c) { if (ManagedToUtf8((Il2CppString*)k) == name) got = c; });
    if (got || !SFL.offPath || !SFL.mInit || !SFL.mLoad) return got;
    Il2CppString* ps = *(Il2CppString**)((char*)comp + SFL.offPath);
    std::string path = ps ? ManagedToUtf8(ps) : std::string(), root = ScopeRoot(from);
    for (char& c : path)
        if (c == '\\') c = '/';
    if (root.empty() || path.compare(0, root.size(), root)) return nullptr;
    return MakePart(il2cpp_object_get_class(comp), key, ScopeRoot(to) + path.substr(root.size()), to);
}
// Some things take their part of the save once, as they start, and keep it: the vending machines, the class panel, the lessons
static void MoveHolders(Il2CppObject* from, Il2CppObject* to) {
    if (!WholeSave() || !H.mFindByType) return;
    static struct { const char *ns, *cls, *field; bool looked; Il2CppObject* type; size_t off; } kHolders[] = {
        {"Footlong.VendOS", "VendOS", "<SaveData>k__BackingField"}, {"Footlong", "FacilityPanel", "<SaveData>k__BackingField"}, {"", "SL_Manager", "SaveData"}};
    int moved = 0, left = 0;
    for (auto& h : kHolders) {
        if (!h.looked) {
            h.looked = true;
            if (Il2CppClass* k = FindClass(h.ns, h.cls)) h.type = TypeObj(k), h.off = FieldOff(k, h.field);
        }
        if (!h.type || !h.off) continue;
        for (Il2CppObject* o : AllOf(h.type)) {
            Il2CppObject* c = RefAt(o, h.off);
            if (!c) continue;
            Il2CppObject* n = SamePart(c, from, to);
            if (n) StoreRef(o, (char*)o + h.off, n), moved++;
            else left++;
        }
    }
    if (moved || left) LOG("vending machines and panels here: %d use the save played on now%s (125)", moved, left ? ", some don't" : "");
}

struct SaveFile { std::string name, bytes; };
enum { SK_HOST, SK_OWN, SK_NOBODY };  // whose a file is while two play
static int SaveFileKind(const std::string& name) {
    const std::string f = name.substr(name.rfind('/') == std::string::npos ? 0 : name.rfind('/') + 1);
    if (f == "Settings.json.gz" || f == "Cosmetics.json.gz" || f == "PlayerHubState.json.gz") return SK_OWN;
    // a run the host left, and what lay around in their Hub: their game takes those up
    if (f == "FacilityRunInProgress.json.gz" || f == "HubItemsAutosave.json.gz") return SK_NOBODY;
    return SK_HOST;
}
static bool SaveFileNameOk(const std::string& s) {  // it comes from the net and becomes a path
    int depth = 0;
    for (size_t i = 0; i < s.size(); i++) {
        const char c = s[i];
        if (c == '/') depth++;
        else if (!isalnum((unsigned char)c) && c != '.' && c != '_' && c != '-' && c != ' ') return false;
        if (c == '.' && (i == 0 || s[i - 1] == '/' || s[i - 1] == '.')) return false;
        if (c == '/' && (i == 0 || i + 1 == s.size() || s[i - 1] == '/')) return false;
    }
    return !s.empty() && s.size() < 200 && depth <= 3 && s.size() > 8 && !s.compare(s.size() - 8, 8, ".json.gz");
}
static void SaveFilesIn(const std::string& dir, const std::string& pre, std::vector<std::string>* out, int depth = 0) {
    DIR* d = depth > 3 ? nullptr : opendir(dir.c_str());
    if (!d) return;
    while (dirent* e = readdir(d)) {
        const std::string nm = e->d_name;
        struct stat st;
        if (nm[0] == '.' || stat((dir + "/" + nm).c_str(), &st)) continue;
        if (S_ISDIR(st.st_mode)) SaveFilesIn(dir + "/" + nm, pre + nm + "/", out, depth + 1);
        else out->push_back(pre + nm);
    }
    closedir(d);
}
static bool PackSaveFiles(Wr& w, int* count, size_t* sum) {  // host
    if (!WholeSave()) return false;
    Il2CppObject* scope = CurrentScope();
    bool now = true;
    void* sa[1] = {&now};
    if (!scope || !SafeCall(EA.mScopeSave, scope, sa, "saving, for your friend's copy")) return false;
    NeedParts();
    const std::string root = ScopeRoot(scope);
    std::vector<std::string> names;
    SaveFilesIn(root, "", &names);
    w.u32(EC.saveId);
    std::vector<SaveFile> files;
    size_t bytes = 0;
    for (auto& n : names) {
        if (SaveFileKind(n) != SK_HOST || !SaveFileNameOk(n) || files.size() >= 200) continue;
        SaveFile f{n, ""};
        FILE* r = fopen((root + "/" + n).c_str(), "rb");
        char buf[8192];
        size_t got;
        while (r && (got = fread(buf, 1, sizeof(buf), r)) > 0) f.bytes.append(buf, got);
        if (r) fclose(r);
        if (!r || f.bytes.empty() || (bytes += f.bytes.size()) > (8u << 20)) continue;
        files.push_back(f);
    }
    w.u32((uint32_t)files.size());
    for (auto& f : files) w.str(f.name), w.str(f.bytes);
    *count = (int)files.size(), *sum = bytes;
    return true;
}
static void SendSaveFiles() {  // host
    Wr w;
    w.u8(EC_FILES);
    int files = 0;
    size_t bytes = 0;
    if (!PackSaveFiles(w, &files, &bytes)) return;
    MsgSend(w.s);
    LOG("shared economy: your whole save goes to your friend's copy (%d files, %d KB) (125)", files, (int)(bytes >> 10));
}

static bool SwapSave() {
    int index = ProfileIndex();
    Il2CppObject* items;
    Il2CppObject** slot = ScopeSlot(index, &items);
    Il2CppObject* own = slot ? *slot : nullptr;
    if (!own) return EcoFail("the game's save wasn't found");
    if (!orig_WriteFile) return EcoFail("the game's save files can't be guarded");
    std::string root = ManagedToUtf8(*(Il2CppString**)((char*)own + EA.offRoot));
    for (char& c : root)
        if (c == '\\') c = '/';
    while (!root.empty() && root.back() == '/') root.pop_back();
    size_t cut = root.rfind("/SaveData/");
    if (cut == std::string::npos || root.find("h3coop-session") != std::string::npos) return EcoFail("the save folder isn't where it's expected");
    std::string base = root.substr(0, cut), name = root.substr(cut + 10);
    for (char& c : name)
        if (c == '/') c = '_';
    bool now = true;
    void* sa[1] = {&now};
    if (!SafeCall(EA.mScopeSave, own, sa, "saving your own game")) return EcoFail("your own game couldn't be saved first");
    // a backup for good measure (one per slot for each of the last seven days of the week), and the copy to play on
    time_t t = time(nullptr);
    std::string backup = base + "/h3coop-backup", session = base + "/h3coop-session";
    if (!MakeDir(backup) || !MakeDir(session)) return EcoFail("no folder for the copy of your save");
    int n1 = CopyFolder(root, backup + "/" + name + "-day" + std::to_string(localtime(&t)->tm_wday));
    int n2 = CopyFolder(root, session + "/" + name);
    if (n1 < 0 || n2 != n1) return EcoFail("your save couldn't be copied");
    Il2CppObject* scope = ClosedScope(session + "/" + name, own);
    if (!scope) return EcoFail("the co-op save couldn't be made or closed");
    EC.hostIn = false;
    EC.own = il2cpp_gchandle_new(own, false);
    EC.ours = il2cpp_gchandle_new(scope, false);
    EC.index = index;
    g_ecoGuardFiles = true;
    DropOrderScripts();
    StoreRef(items, slot, scope);
    EC.swapped = true;
    EC.bare = !TEST_SWITCH("OWNLOOT_OFF");
    if (CurrentScope() != scope) LOG("shared economy: the co-op save didn't take");
    void* ia[1] = {&index};
    SafeCall(EA.mSetActive, nullptr, ia, "switching to the co-op save");
    MoveHolders(own, scope);
    LOG("you now play on a copy of your save (slot %d, %d files); your own save is closed and safe until the session ends",
        index, n2);
    return true;
}

static void RestoreSave(const char* why) {
    if (!EC.swapped) return;
    EC.live = false;
    Il2CppObject *own = il2cpp_gchandle_get_target(EC.own), *ours = il2cpp_gchandle_get_target(EC.ours), *items;
    Il2CppObject** slot = ScopeSlot(EC.index, &items);
    if (slot && *slot == ours) {
        StoreRef(items, slot, own);
        MoveHolders(ours, own);
        int cur = ProfileIndex();
        if (cur == EC.index) {
            DropOrderScripts();
            void* a[1] = {&cur};
            SafeCall(EA.mSetActive, nullptr, a, "switching back to your own save");
        }
        LOG("your own save is back (%s)", why);
    } else {
        LOG("your save slot was changed meanwhile; left as it is now (%s)", why);
    }
    FreeHandle(EC.own);
    FreeHandle(EC.ours);
    EC.swapped = EC.hostIn = EC.wantHub = EC.bare = false;
    EC.hubAgain = 0;
    g_sceneShift = 0;
    g_ecoGuardFiles = false;  // last
    EC.spends.clear();
    EC.seenOk = false;
    EC.wantEpoch = 0;
    for (Doc& d : g_docs) {
        d.have = d.waiting = d.dirty = d.readOk = false;
        d.history.clear();
    }
}

// ==== money, resources, experience ====

static const char* const kMoneyFields[4] = {"<Money>k__BackingField", "<Meat>k__BackingField", "<Metal>k__BackingField",
                                            "<Mustard>k__BackingField"};
static int* MoneyAt(Il2CppObject* eco, int i) {
    static size_t off[4];
    if (!off[i]) off[i] = FieldOff(il2cpp_object_get_class(eco), kMoneyFields[i]);
    return off[i] ? (int*)((char*)eco + off[i]) : nullptr;
}
static int* XpAt(Il2CppObject* xp) {
    static size_t off = 0;
    if (!off) off = FieldOff(il2cpp_object_get_class(xp), "<Experience>k__BackingField");
    return off ? (int*)((char*)xp + off) : nullptr;
}
static bool ReadNumbers(int out[9]) {
    memset(out, 0, 9 * sizeof(int));
    if (EA.fWallet) il2cpp_field_static_get_value(EA.fWallet, out + 5);
    if (!CurrentScope()) return false;
    Il2CppObject *eco = FindComp("EconomySaveData"), *xp = FindComp("ExperienceSaveData");
    if (!eco) return false;
    for (int i = 0; i < 4; i++)
        if (int* p = MoneyAt(eco, i)) out[i] = *p;
    if (xp && XpAt(xp)) out[4] = *XpAt(xp);
    return true;
}
static void WriteNumbers(const int v[9], bool money, bool wallet) {
    if (!EcoMayWrite()) return;
    if (wallet && EA.fWallet) il2cpp_field_static_set_value(EA.fWallet, (void*)(v + 5));
    Il2CppObject *eco = money ? FindComp("EconomySaveData") : nullptr, *xp = money ? FindComp("ExperienceSaveData") : nullptr;
    for (int i = 0; eco && i < 4; i++)
        if (int* p = MoneyAt(eco, i)) *p = v[i];
    if (xp && XpAt(xp)) *XpAt(xp) = v[4];
    if (eco && g_cfg.mode == Config::HOST) SafeCall(EA.mDirtySave, eco, nullptr, "saving");
}

// To each guest, with the last of their own spendings that's in it
template <class F> static void EachGuest(F f) {
    const int only = g_to;
    EachFriend([&] {
        if (!EG.live || (only && only != g_who)) return;
        To to(g_who);
        f();
    });
}
static void SendMoney(const int v[9]) {
    EachGuest([&] {
        Wr w;
        w.u8(EC_MONEY);
        w.u32(EG.lastSpend);
        for (int i = 0; i < 5; i++) w.u32((uint32_t)v[i]);
        MsgSend(w.s);
    });
}
static void SendWallet(const int v[9]) {
    EachGuest([&] {
        Wr w;
        w.u8(EC_WALLET);
        w.u32(EG.lastSpend);
        w.u32(g_netLevel);
        for (int i = 5; i < 9; i++) w.u32((uint32_t)v[i]);
        MsgSend(w.s);
    });
}
static void SendSpend(const Eco::Spend& s) {
    To to(EcoTo());
    Wr w;
    w.u8(EC_SPEND);
    w.u32(s.id);
    w.u8(s.wallet);
    w.u32(s.level);
    for (int d : s.d) w.u32((uint32_t)d);
    MsgSend(w.s);
}

// 134: the host doesn't let others use their money
static bool OwnWallet() {
    static const bool off = TEST_SWITCH("WALLETSHARE_OFF");
    return off;
}
static void PurseWrite() {
    int v[9], w[4];
    memcpy(v, EC.purse, sizeof(v)), memcpy(w, EC.seen + 5, sizeof(w));
    v[4] = EC.seen[4];
    WriteNumbers(v, true, OwnWallet());
    ReadNumbers(EC.seen);
    if (!OwnWallet()) memcpy(EC.seen + 5, w, sizeof(w));  // what changed in it since the last look is still to be told
    EC.seenOk = true;
}
static void PurseFrame(const int now[9], bool newWallet) {
    bool put = now[4] != EC.seen[4];
    const int n = OwnWallet() ? 9 : 5;
    for (int i = 0; i < n; i++) {
        if (i == 4) continue;
        if (i > 4 && newWallet) {  // emptied by the game for each level: that's how it is
            EC.purse[i] = now[i];
            continue;
        }
        if (i < 4 && now[i] < EC.seen[i] && NowSec() < EC.freeUntil) put = true;  // a run's loadout: free for followers, as ever
        else EC.purse[i] = now[i];
    }
    if (put) PurseWrite();
    else memcpy(EC.seen, now, n * sizeof(int));
}
static void NumbersFrame();
static void DocsAsHost();
// Joiner: the host switched it
static void EcoPurse(bool on) {
    if (EC.purseOn == on) return;
    if (EC.live && EC.swapped) NumbersFrame();  // what was paid until now: by the old rule
    EC.purseOn = on;
    if (on) memset(EC.purse, 0, sizeof(EC.purse));
    if (!EC.live || !EC.swapped || !EcoMayWrite()) return;
    if (on) {
        PurseWrite();
        return;
    }
    int v[9] = {};
    for (int i = 0; i < 4; i++) v[i] = EC.hostMoney[i], v[5 + i] = EC.hostWalletLevel == g_netLevel ? EC.hostWallet[i] : 0;
    v[4] = EC.seen[4];
    WriteNumbers(v, true, OwnWallet());
    ReadNumbers(EC.seen);
    bool any = false;
    for (int i = 0; i < (OwnWallet() ? 9 : 4); i++)
        if (i != 4) v[i] = (int)std::min(2000000000ll, (long long)v[i] + EC.purse[i]), any |= EC.purse[i] != 0;
    if (any) WriteNumbers(v, true, OwnWallet()), NumbersFrame();
    DocsAsHost();
}

static void NumbersFrame() {
    int v[9];
    if (!ReadNumbers(v)) return;
    // the vendos' wallet is emptied for each level by the game itself: that's no spending
    Il2CppObject* lv = nullptr;
    if (EA.fLastLevel) il2cpp_field_static_get_value(EA.fLastLevel, &lv);
    bool newWallet = EC.walletLevel != g_netLevel || lv != EC.walletFor;
    EC.walletLevel = g_netLevel;
    EC.walletFor = lv;
    if (!EC.seenOk) {
        memcpy(EC.seen, v, sizeof(v));
        EC.seenOk = true;
        return;
    }
    if (g_cfg.mode == Config::HOST) {
        if (memcmp(v, EC.seen, 5 * sizeof(int))) SendMoney(v);
        if (memcmp(v + 5, EC.seen + 5, 4 * sizeof(int)) || newWallet) {
            SendWallet(v);
            NLOG("this level's vendos have %d, %d, %d, %d now (it was %d, %d, %d, %d)%s (134)", v[5], v[6], v[7], v[8], EC.seen[5], EC.seen[6], EC.seen[7], EC.seen[8], newWallet ? ": a new level" : ", from your game");
        }
        memcpy(EC.seen, v, sizeof(v));
        return;
    }
    if (!EC.live) return;
    if (EC.purseOn) {
        PurseFrame(v, newWallet);
        if (OwnWallet()) return;
        memcpy(v, EC.seen, 5 * sizeof(int));
    }
    bool put = v[4] != EC.seen[4];  // experience is the host's to give
    v[4] = EC.seen[4];
    for (int part = EC.purseOn; part < 2; part++) {
        int at = part ? 5 : 0;
        Eco::Spend s = {0, part == 1, g_netLevel, {}};
        bool any = false;
        for (int i = 0; i < 4; i++) {
            s.d[i] = v[at + i] - EC.seen[at + i];
            if (!part && s.d[i] < 0 && NowSec() < EC.freeUntil) {
                v[i] = EC.seen[i];
                s.d[i] = 0;
                put = true;
            }
            any |= s.d[i] != 0;
        }
        if (!any || (part && newWallet)) continue;
        s.id = EC.nextSpend++;
        if (part) NLOG("you changed what this level's vendos have by %d, %d, %d, %d: the host is told (134)", s.d[0], s.d[1], s.d[2], s.d[3]);
        EC.spends.push_back(s);
        SendSpend(s);
    }
    bool refill = newWallet && EC.hostWalletLevel == g_netLevel;  // emptied after the host's value came
    for (int i = 0; refill && i < 4; i++) {
        v[5 + i] = EC.hostWallet[i];
        for (auto& s : EC.spends)
            if (s.wallet && s.level == g_netLevel) v[5 + i] += s.d[i];
        if (v[5 + i] < 0) v[5 + i] = 0;
    }
    memcpy(EC.seen, v, sizeof(v));
    if (put || refill) WriteNumbers(v, put, refill);
}

static void OnNumbers(Rd& r, bool wallet) {
    uint32_t upTo = r.u32(), level = wallet ? r.u32() : 0;
    int v[9], host[5] = {};
    for (int i = 0; i < (wallet ? 4 : 5); i++) host[i] = (int)r.u32();
    if (r.bad || g_cfg.mode != Config::JOIN || !EC.swapped || !EcoMayWrite()) return;
    if (EC.live) NumbersFrame();  // what you did since the last look counts
    if (!ReadNumbers(v)) return;
    while (!EC.spends.empty() && EC.spends.front().id <= upTo) EC.spends.pop_front();
    if (wallet) memcpy(EC.hostWallet, host, sizeof(EC.hostWallet)), EC.hostWalletLevel = level;
    else memcpy(EC.hostMoney, host, sizeof(EC.hostMoney));
    if (EC.purseOn && wallet && OwnWallet()) return;
    if (EC.purseOn && !wallet) {  // 134: only their experience shows here
        const bool first = !EC.live;
        EC.live = true;
        EC.seen[4] = host[4];
        PurseWrite();
        if (first) LOG("shared economy: you're on the host's save, with a purse of your own (experience %d) (134)", host[4]);
        return;
    }
    if (wallet && level != g_netLevel) return;
    int at = wallet ? 5 : 0;
    for (int i = 0; i < 4; i++) {
        long long x = host[i];
        for (auto& s : EC.spends)
            if (s.wallet == wallet && (!wallet || s.level == g_netLevel)) x += s.d[i];
        v[at + i] = x < 0 ? 0 : (int)x;
    }
    if (!wallet) v[4] = host[4];
    WriteNumbers(v, !wallet, wallet);
    ReadNumbers(EC.seen);
    EC.seenOk = true;
    if (!wallet && !EC.live) {
        EC.live = true;
        LOG("shared economy: you now share the host's (money %d, meat %d, metal %d, mustard %d, experience %d)", v[0], v[1],
            v[2], v[3], v[4]);
    }
}

static void OnSpend(Rd& r) {
    Eco::Spend s;
    s.id = r.u32();
    s.wallet = r.u8() != 0;
    s.level = r.u32();
    for (int& d : s.d) d = (int)r.u32();
    int v[9];
    if (r.bad || g_cfg.mode != Config::HOST || !EG.live || s.id <= EG.lastSpend || !ReadNumbers(v)) return;
    EG.lastSpend = s.id;
    if (!GuestMayStore() && (!s.wallet || OwnWallet())) {
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("shared economy: your friend's game wanted to change your money; you don't let others: it stays (134)");
    } else if (!s.wallet || s.level == g_netLevel)
        for (int i = 0; i < 4; i++) {
            long long x = (long long)v[(s.wallet ? 5 : 0) + i] + FairMoney(s.d[i]);
            v[(s.wallet ? 5 : 0) + i] = x < 0 ? 0 : x > 2000000000 ? 2000000000 : (int)x;
        }
    WriteNumbers(v, !s.wallet, s.wallet);
    ReadNumbers(EC.seen);
    if (s.wallet) NLOG("your friend changed what this level's vendos have by %d, %d, %d, %d: %d, %d, %d, %d now%s (134)", s.d[0], s.d[1], s.d[2], s.d[3], EC.seen[5], EC.seen[6], EC.seen[7], EC.seen[8], s.level == g_netLevel ? "" : " (that was another level: not counted)");
    if (s.wallet) SendWallet(EC.seen);
    else SendMoney(EC.seen);
}

// ==== documents ====

static void PackDoc(Wr& w, const J& j) {
    TIMED_D("save: packing a document");
    SlowStep slow("packing it", "to be sent");
    void* a[1] = {il2cpp_string_new(JText(j).c_str())};
    void* z = SafeInvoke(EA.mPack, nullptr, a, "packing the save");
    w.str(z ? std::string((char*)z + 0x20, il2cpp_array_length(z)) : std::string());
}
// 134: how long a gzip gets unpacked, without unpacking it: 4 MB of it can hold 4 GB, and the length it says of itself can be a lie
static bool GunzipLen(const std::string& z, size_t most) {
    if (WireOff()) return true;
    const uint8_t *p = (const uint8_t*)z.data(), *end = p + z.size();
    if (z.size() < 18 || p[0] != 0x1f || p[1] != 0x8b || p[2] != 8) return false;
    const int flags = p[3];
    p += 10;
    if (flags & 4) { if (end - p < 2) return false; size_t n = p[0] | p[1] << 8; p += 2; if ((size_t)(end - p) < n) return false; p += n; }
    for (int k = 8; k <= 16; k += k)  // a name, a comment
        if (flags & k) { while (p < end && *p) p++; if (p++ >= end) return false; }
    if (flags & 2) p += 2;
    uint32_t bits = 0;
    int have = 0;
    size_t out = 0;
    bool bad = false;
    auto get = [&](int n) -> uint32_t {
        while (have < n) {
            if (p >= end) return bad = true, 0;
            bits |= (uint32_t)*p++ << have, have += 8;
        }
        const uint32_t v = bits & ((1u << n) - 1);
        bits >>= n, have -= n;
        return v;
    };
    struct Huff { uint16_t count[16], sym[288]; };
    auto build = [](Huff& h, const uint8_t* len, int n) {
        uint16_t at[16] = {};
        memset(h.count, 0, sizeof(h.count));
        for (int i = 0; i < n; i++) h.count[len[i]]++;
        h.count[0] = 0;
        int left = 1;
        for (int i = 1; i < 16; i++) if (left = left * 2 - h.count[i], left < 0) return false;
        for (int i = 1; i < 15; i++) at[i + 1] = at[i] + h.count[i];
        for (int i = 0; i < n; i++) if (len[i]) h.sym[at[len[i]]++] = (uint16_t)i;
        return true;
    };
    auto next = [&](const Huff& h) -> int {
        int code = 0, first = 0, index = 0;
        for (int i = 1; i < 16; i++) {
            code |= (int)get(1);
            if (bad) return -1;
            const int n = h.count[i];
            if (code - n < first) return h.sym[index + code - first];
            index += n, first = (first + n) << 1, code <<= 1;
        }
        return -1;
    };
    static const uint16_t kLen[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t kLenMore[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Huff lit, dist;
    for (bool last = false; !last;) {
        last = get(1);
        const uint32_t kind = get(2);
        if (bad || kind == 3) return false;
        if (!kind) {
            bits = 0, have = 0;  // never more than 7 bits are left over: whole bytes aren't read ahead
            if (end - p < 4) return false;
            const size_t n = p[0] | p[1] << 8;
            p += 4;
            if ((size_t)(end - p) < n || (out += n) > most) return false;
            p += n;
            continue;
        }
        uint8_t len[320] = {};
        int nl = 288, nd = 30;
        if (kind == 1) {
            for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            for (int i = 0; i < 30; i++) len[288 + i] = 5;
        } else {
            nl = (int)get(5) + 257, nd = (int)get(5) + 1;
            const int nc = (int)get(4) + 4;
            if (bad || nl > 286 || nd > 30) return false;
            for (int i = 0; i < nc; i++) len[kOrder[i]] = (uint8_t)get(3);
            if (bad || !build(lit, len, 19)) return false;
            memset(len, 0, sizeof(len));
            for (int i = 0; i < nl + nd;) {
                const int s = next(lit);
                if (s < 0) return false;
                if (s < 16) { len[i++] = (uint8_t)s; continue; }
                if (s == 16 && !i) return false;
                const uint8_t v = s == 16 ? len[i - 1] : 0;
                int n = s == 16 ? 3 + (int)get(2) : s == 17 ? 3 + (int)get(3) : 11 + (int)get(7);
                if (bad || i + n > nl + nd) return false;
                while (n--) len[i++] = v;
            }
        }
        if (!build(lit, len, nl) || !build(dist, len + nl, nd)) return false;
        for (;;) {
            const int s = next(lit);
            if (s < 0) return false;
            if (s == 256) break;
            if (s < 256) out++;
            else {
                if (s > 285) return false;
                out += kLen[s - 257] + get(kLenMore[s - 257]);
                const int d = next(dist);
                if (d < 0 || d > 29) return false;
                if (d > 3) get(d / 2 - 1);
            }
            if (bad || out > most) return false;
        }
    }
    return true;
}
static bool UnpackDoc(const std::string& z, J* j) {
    SlowStep slow("unpacking it", "your friend's");
    static Il2CppClass* Byte = nullptr;
    if (!Byte) Byte = FindClass("System", "Byte");
    if (z.empty() || z.size() > (4u << 20) || !Byte) return false;
    if (z.size() > (32u << 10) && !GunzipLen(z, 48u << 20)) {  // 134: a smaller one can't be over 34 MB
        LOG("shared economy: what your friend's game sent is broken or far too long once unpacked: left out (134)");
        return false;
    }
    void* arr = il2cpp_array_new(Byte, z.size());
    memcpy((char*)arr + 0x20, z.data(), z.size());
    void* a[1] = {arr};
    Il2CppObject* s = SafeInvoke(EA.mUnpack, nullptr, a, "unpacking the host's save");
    return s && JParse(ManagedToUtf8((Il2CppString*)s), j) && j->t == 'o';
}

// Host: to every guest who doesn't have this version; the one whose change it answers (ack) hears it in any case
static void SendDoc(int i, uint32_t ack, int who) {
    Doc& d = g_docs[i];
    Wr packed;
    EachGuest([&] {
        const uint32_t theirs = ack && who == g_who ? ack : 0;
        if (!theirs && d.told[g_who] == d.rev) return;
        d.told[g_who] = d.rev;
        if (packed.s.empty()) PackDoc(packed, d.base);
        Wr w;
        w.u8(EC_DOC);
        w.u8((uint8_t)i);
        w.u32(d.rev);
        w.u32(theirs);
        w.s += packed.s;
        MsgSend(w.s);
    });
}
static void NewVersion(Doc& d, J j) {  // host
    d.history[++d.rev] = j;
    d.base = std::move(j);
    d.have = true;
    while (d.history.size() > 12) d.history.erase(d.history.begin());
}

// Both reached their share of an objective, or only their sum did: it's done
static void FinishObjectives(J& j) {
    J *pr = j.get("ObjectiveProgress"), *to = j.get("ObjectiveProgressTarget"), *done = j.get("CompletedObjectives");
    if (!pr || !to || !done || done->t != 'a') return;
    for (auto& p : pr->o) {
        long long have, want;
        const J* t = to->get(p.first);
        if (!t || !JInt(p.second, &have) || !JInt(*t, &want) || want <= 0 || have < want) continue;
        J k;
        k.v = "\"" + p.first + "\"";
        bool is = false;
        for (auto& x : done->a) is |= x.v == k.v;
        if (!is) done->a.push_back(k);
    }
}

// The joiner may take stock out of a store; filling it is up to the host
static J OnlyTaken(const J& base, const J& want) {
    J out = base;
    const J* w = want.get("storeStates");
    J* o = out.get("storeStates");
    for (size_t i = 0; o && w && i < o->o.size(); i++) {
        const J* ws = w->get(o->o[i].first);
        J* ob = o->o[i].second.get("boxes");
        const J* wb = ws ? ws->get("boxes") : nullptr;
        if (!ob || !wb) continue;
        std::unordered_map<std::string, int> left;
        for (auto& x : wb->a) left[JText(x)]++;
        std::vector<J> keep;
        for (auto& x : ob->a)
            if (left[JText(x)]-- > 0) keep.push_back(x);
        ob->a.swap(keep);
    }
    return out;
}

static void TrySendEdit(int i) {
    Doc& d = g_docs[i];
    if (EC.purseOn) return;  // 134: it stays in our copy
    if (i == DOC_STORES) d.want = OnlyTaken(d.base, d.want);
    if (d.waiting || JEq(d.want, d.base)) return;
    d.waiting = true;
    d.sent = d.want;
    To to(EcoTo());
    Wr w;
    w.u8(EC_EDIT);
    w.u8((uint8_t)i);
    w.u32(d.rev);
    w.u32(++d.editId);
    PackDoc(w, d.want);
    MsgSend(w.s);
}

// Joiner: what changed in this game since the last look
static bool TakeLocal(int i) {
    Doc& d = g_docs[i];
    J cur;
    const bool inFull = !d.dirty;
    d.dirty = false;
    d.looked = NowSec();
    if (!ReadDoc(d, &cur, inFull)) return false;
    if (d.way != DW_BOTH || (i == DOC_STORES && StoresAreBoxes())) {  // the host's game writes it
        d.local = cur;
        return true;
    }
    if (!JEq(cur, d.local)) {
        d.want = JMerge(d.local, cur, d.want, "");
        d.local = cur;
    }
    return true;
}
// ==== one step of work per frame ====
enum { DS_UNPACK, DS_LOOK, DS_WRITE, DS_BACK, DS_SHOW, DS_SEND };
struct DocJob {
    int i, step;
    int who = 0;         // host: whose change it is
    uint32_t rev = 0, id = 0;
    std::string z;       // as it came
    J text, was, to;     // what it says; what was here before; host: what's to be written
    bool blind = false;  // written over whatever is here
    int tries = 0;
};
static std::deque<DocJob> g_docJobs;
static void AddDocJob(int i, int step, uint32_t rev = 0, uint32_t id = 0, J text = J()) {
    g_docJobs.emplace_back();
    DocJob& q = g_docJobs.back();
    q.i = i, q.step = step, q.who = g_who, q.rev = rev, q.id = id, q.text = std::move(text);
}
static void DocsAsHost() {
    for (int i = 0; i < DOC_COUNT; i++) {  // what was changed in our copy meanwhile was never the host's
        Doc& d = g_docs[i];
        if (d.have) d.want = d.base, d.waiting = false;
        if (!d.have || d.way != DW_BOTH || i == DOC_INVENTORY || (i == DOC_STORES && StoresAreBoxes())) continue;
        AddDocJob(i, DS_WRITE);
        g_docJobs.back().blind = true;
    }
}
// What was read last still holds
static bool DocUnchanged(int i, Il2CppObject* comp) {
    Doc& d = g_docs[i];
    return i != DOC_STORES && i != DOC_INVENTORY && i != DOC_TREE && comp && d.have && !d.dirty && Finger(comp, d) == d.finger;
}
static bool DocMayShow(int i) { return i != DOC_STORES || EC.storesSettled; }

static bool DocStep(DocJob& q) {  // true: done with it
    const int i = q.i;
    Doc& d = g_docs[i];
    const bool host = g_cfg.mode == Config::HOST;
    if (host ? !EC.live : !EC.swapped || !EcoMayWrite()) return true;
    Il2CppObject* comp = FindComp(d.cls);
    switch (q.step) {
        case DS_UNPACK:
            if (!UnpackDoc(q.z, &q.text)) {
                LOG("your friend's %s couldn't be read", kDocNames[i]);
                return true;
            }
            q.z.clear();
            q.step = DS_LOOK;
            return false;
        case DS_LOOK: {
            if (i == DOC_INVENTORY) FlushGrids();
            if (host) {
                J cur;
                if (!DocUnchanged(i, comp)) {
                    d.dirty = false;
                    if (ReadDoc(d, &cur) && !JEq(cur, d.base)) NewVersion(d, std::move(cur));
                }
                auto h = d.history.find(q.rev);
                q.step = DS_SEND;
                if (h == d.history.end() || !d.have) {
                    LOG("your friend's change to the %s came too late; they get the current state", kDocNames[i]);
                    return false;
                }
                q.to = JMerge(h->second, q.text, d.base, "");
                if (i == DOC_ORDERS) FinishObjectives(q.to);
                if (int n = i == DOC_FLAGS ? KeepersStay(&q.to, d.base) : 0) LOG("125: %d shopkeeper(s) died in your friend's game only: they stay in your save", n);
                if (!JEq(q.to, d.base)) q.step = DS_WRITE;
                return false;
            }
            const bool acked = d.waiting && q.id == d.editId;
            if (!d.have || !comp) {  // the first one; or this game has no use for it yet (see EconomyFrame)
                d.base = q.text;
                d.rev = q.rev;
                d.want = q.text;
                d.waiting = d.dirty = false;
                d.have = comp && ReadDoc(d, &d.local);
                if (!comp) d.history[0] = q.text;
                LOG("shared economy: the host's %s are here%s", kDocNames[i], comp ? "" : " (for later)");
                q.step = DS_WRITE;
                return !d.have || !DocMayShow(i);
            }
            if (DocMayShow(i) && !DocUnchanged(i, comp)) TakeLocal(i);
            J want = JMerge(acked ? d.sent : d.base, d.want, q.text, "");
            if (d.waiting && !acked) d.sent = JMerge(d.base, d.sent, q.text, "");
            if (acked) d.waiting = false;
            d.base = q.text;
            d.rev = q.rev;
            const bool differs = !JEq(want, d.want);
            d.want = want;
            // or what's wanted never got written: something changed before that, and this is the second try
            q.step = (differs || q.tries) && DocMayShow(i) ? DS_WRITE : DS_SEND;
            return false;
        }
        case DS_WRITE:
            if (!q.blind && (!comp || d.dirty || Finger(comp, d) != d.finger) && q.tries < 6) {
                q.tries++;  // changed here since we looked
                q.step = DS_LOOK;
                return false;
            }
            q.was = host ? d.base : d.local;
            if (!WriteDoc(d, host ? q.to : d.want)) {
                q.step = DS_SEND;
                if (host) return false;
                d.have = false;
                LOG("the host's %s couldn't be taken over", kDocNames[i]);
                return true;
            }
            d.dirty = false;
            q.step = DS_BACK;
            return false;
        case DS_BACK: {  // as this game writes it: that's what later looks are compared with
            J cur;
            const bool calm = comp && !d.dirty && Finger(comp, d) == d.finger;
            if (!calm || !ReadDoc(d, &cur)) {  // changed already: that's the next look's business
                cur = host ? q.to : d.want;
                d.dirty = true;
                d.changed = d.first = NowSec();
            }
            if (host) NewVersion(d, std::move(cur));
            else d.local = std::move(cur);
            q.step = DS_SHOW;
            return false;
        }
        case DS_SHOW:
            ShowDoc(i, q.was, host ? d.base : d.local);
            q.step = DS_SEND;
            return false;
        default:
            if (host) SendDoc(i, q.id, q.who);
            else if (d.have) TrySendEdit(i);
            return true;
    }
}
static bool DocJobsFrame() {  // true: this frame has done its share
    const double t0 = NowSec();
    while (!g_docJobs.empty()) {
        // the storage as a whole: in one go, a page must not start changing in between
        bool whole = g_docJobs.front().i == DOC_INVENTORY || g_docJobs.front().tries >= 3, done;
        do done = DocStep(g_docJobs.front());
        while (!done && whole);
        if (done) g_docJobs.pop_front();
        if (NowSec() - t0 > 0.002) return true;
    }
    return false;
}

static void DocsFrame(bool worked) {  // worked: this frame has done its share
    static double last = 0;
    static int turn = 0;
    double now = NowSec();
    if (now - last < 0.1) return;
    last = now;
    FlushGrids();
    bool host = g_cfg.mode == Config::HOST;
    worked |= !g_docJobs.empty();
    turn = (turn + 1) % DOC_COUNT;
    static int tick = 0;
    tick++;
    // those Finger can't see all of are read again now and then: seldom, it takes long enough to miss a frame
    const double again = g_here.fac ? 60.0 : 20.0;
    for (int q = 0; q < DOC_COUNT; q++) {
        int i = (q + turn) % DOC_COUNT;
        Doc& d = g_docs[i];
        if (i == DOC_INVENTORY && StorageIsGrid()) continue;
        if (!host && !d.have && !d.history.count(0)) continue;
        Il2CppObject* c = FindComp(d.cls);
        if (!c) continue;
        if (!host && !d.have && i == DOC_INVENTORY && PageChanging()) continue;
        if (!host && !d.have) {  // it was kept for when this game would need it
            J text = d.history[0];
            d.history.erase(0);
            AddDocJob(i, DS_LOOK, d.rev, 0, std::move(text));
            worked = true;
            continue;
        }
        if (!host && (d.way != DW_BOTH || (i == DOC_STORES && !EC.storesSettled))) continue;
        if (i != DOC_INVENTORY && !d.dirty && (tick + i) % 3 && !(i == DOC_TREE && PieceOn("TREEFAST_OFF"))) continue;  // these can wait a moment
        uint32_t f = Finger(c, d);
        if (f != d.finger) {
            d.finger = f;
            if (!d.dirty) d.first = now;
            d.changed = now;
            d.dirty = true;
        }
        // Read once it's been quiet for a moment, so that everything that belongs to it is done, or once it has gone on for 1.5 s
        const double calm = i == DOC_TREE && PieceOn("TREEFAST_OFF") ? 0.02 : 0.3;
        bool due = d.dirty ? now - d.changed > calm || now - d.first > 1.5 : i != DOC_INVENTORY && i <= DOC_TREE && now - d.looked > again;
        const bool once = d.way == DW_SELDOM || (i <= DOC_TREE && (PlainDoc(d) || i == DOC_TREE || (i == DOC_STORES && StoresAreBoxes())));
        if (once && !d.dirty) due = d.looked < EC.sceneSince && now - EC.sceneSince > 3.0;
        if (!due || worked) continue;
        worked = true;  // one a time
        if (host) {
            J cur;
            const bool inFull = !d.dirty;
            d.dirty = false;
            d.looked = now;
            if (ReadDoc(d, &cur, inFull) && (!d.have || !JEq(cur, d.base))) {
                NewVersion(d, std::move(cur));
                AddDocJob(i, DS_SEND);
            }
        } else if (TakeLocal(i)) {
            AddDocJob(i, DS_SEND);
        }
    }
}

// ==== the session ====

// Joiner: the copy we play on becomes the host's save
static bool TakeSaveFiles(const std::vector<SaveFile>& files) {
    Il2CppObject *items, *ours = il2cpp_gchandle_get_target(EC.ours);
    Il2CppObject** slot = ScopeSlot(EC.index, &items);
    const std::string dir = ScopeRoot(ours);
    if (!slot || *slot != ours || dir.find("/h3coop-session/") == std::string::npos) return false;
    LookUpSaveFiles();
    // what's our own and was changed since goes along (a closed save is never written by the game)
    EachComp(ours, [&](Il2CppObject*, Il2CppObject* c) {
        const char* cls = il2cpp_class_get_name(il2cpp_object_get_class(c));
        if (SFL.mSave && (!strcmp(cls, "SettingsSaveData") || !strcmp(cls, "PlayerCosmeticsSaveData") || (!strcmp(cls, "SavedPlayerHubState") && !EC.bare)))
            SafeCall(SFL.mSave, c, nullptr, "keeping your settings and clothes");
    });
    std::vector<std::string> had;
    SaveFilesIn(dir, "", &had);
    for (auto& n : had)
        if (SaveFileKind(n) != SK_OWN || (EC.bare && n.find("PlayerHubState.json") != std::string::npos)) unlink((dir + "/" + n).c_str());
    for (auto& f : files) {
        for (size_t i = f.name.find('/'); i != std::string::npos; i = f.name.find('/', i + 1)) MakeDir(dir + "/" + f.name.substr(0, i));
        FILE* w = fopen((dir + "/" + f.name).c_str(), "wb");
        bool ok = w && fwrite(f.bytes.data(), 1, f.bytes.size(), w) == f.bytes.size();
        if (w) ok = fclose(w) == 0 && ok;
        if (!ok) LOG("the host's %s couldn't be written into your copy", f.name.c_str());
    }
    Il2CppObject* scope = ClosedScope(dir, ours);
    if (!scope) return false;
    GcHandle was = EC.ours;
    EC.ours = il2cpp_gchandle_new(scope, false);
    DropOrderScripts();
    StoreRef(items, slot, scope);
    EC.live = EC.seenOk = false;  // the numbers follow
    EC.spends.clear();            // what was paid from the save before
    g_docJobs.clear();
    for (Doc& d : g_docs) d.have = d.waiting = d.dirty = d.readOk = false, d.history.clear();
    void* ia[1] = {&EC.index};
    SafeCall(EA.mSetActive, nullptr, ia, "switching to the host's save");
    MoveHolders(ours, scope);
    il2cpp_gchandle_free(was);
    LOG("shared economy: your copy is the host's save now, all of it (%d files); settings, clothes and hands stay yours (125)", (int)files.size());
    return true;
}
static void OnSaveFiles(Rd& r) {
    const uint32_t id = r.u32(), n = r.u32();
    std::vector<SaveFile> files;
    size_t bytes = 0;
    for (uint32_t i = 0; i < n && i < 200 && !r.bad; i++) {
        SaveFile f;
        f.name = r.str(), f.bytes = r.str();
        if (r.bad || !SaveFileNameOk(f.name) || SaveFileKind(f.name) != SK_HOST || (bytes += f.bytes.size()) > (8u << 20)) continue;
        files.push_back(std::move(f));
    }
    if (r.bad || !EC.swapped || !WholeSave() || (EC.hostIn && EC.hostSave == id)) return;
    if (files.empty() || !TakeSaveFiles(files)) {
        LOG("the host's save as a whole couldn't be taken over: only what's told part by part is the host's");
        return;
    }
    EC.hostIn = EC.wantHub = true;
    EC.hostSave = id;
}

// "Had my own loot when going into his game, like the gear I last got off with"
static bool ComeBare() {
    Il2CppObject* p = g_netPlayer;
    if (!UAlive(p) || !EA.offWorn || !EA.offPockets || !EA.offInHand[0] || !EA.offInHand[1] || !EA.mPlayerState || !EA.fBetween) return false;
    bool health = true;
    void* a[1] = {&health};
    Il2CppObject* s = SafeInvoke(EA.mPlayerState, p, a, "seeing what you carry");
    if (!s) return false;
    struct Keep { GcHandle h; ~Keep() { il2cpp_gchandle_free(h); } } keep{il2cpp_gchandle_new(s, true)};
    int had = 0;
    for (size_t off : {EA.offWorn, EA.offPockets}) {
        Il2CppObject* arr = RefAt(s, off);
        if (!arr) return false;
        had += (int)il2cpp_array_length(arr);
        *(uint64_t*)((char*)arr + 0x18) = 0;  // a list made just now, only for this: nothing in it
    }
    for (size_t off : EA.offInHand) had += RefAt(s, off) != nullptr, StoreRef(s, (char*)s + off, nullptr);
    il2cpp_field_static_set_value(EA.fBetween, s);
    Il2CppObject* now = nullptr;
    il2cpp_field_static_get_value(EA.fBetween, &now);
    if (now != s) return false;
    LOG("125: what you carried in your own game (%d pockets, clothes and hands) stays there: you come into the host's Hub without it; your own save keeps it", had);
    return true;
}

// The Hub once more, now that the save is the host's
static void HubAgainFrame(double now) {
    if (EC.hubAgain && (!g_sceneShift || now - EC.hubAgain > 25.0)) {
        LOG(g_sceneShift ? "the Hub didn't load again: it stays as it is" : "the Hub is loaded again, with the host's save (125)");
        g_sceneShift = 0;
        EC.hubAgain = 0;
    }
    if (!EC.wantHub || EC.hubAgain || g_here.loading || now - EC.sceneSince < 2.0) return;  // not into the middle of its start
    EC.wantHub = false;
    struct Once { ~Once() { EC.bare = false; } } once;  // only as you come in: another save of the host's later takes nothing from you
    if (TEST_SWITCH("HUBAGAIN_OFF") || !R.startOk || g_here.fac || Alive(g_here.board) || !R.Hub || !InHub()) {
        for (Il2CppObject* tree : EA.mLoadTree ? AllOf(EA.treeType) : std::vector<Il2CppObject*>()) SafeCall(EA.mLoadTree, tree, nullptr, "decorating the tree");
        LOG("the host's save came while you weren't in the Hub: it's built from it when you get there (125)");
        return;
    }
    const std::string id = SceneText(R.fCurrent);
    const bool bare = !id.empty() && EC.bare && ComeBare();
    if (id.empty() || !LoadScene(id, bare ? 2 : 1, true)) {
        LOG("the Hub can't be loaded again: who stands there may differ until you come back to it");
        return;
    }
    EC.hubAgain = now;
    g_sceneShift = 0x5a5a5a5au;
    LOG("loading the Hub once more: it was built from your own save, now it's the host's (125)");
}
// The joiner should see the Hub load once, not twice
enum { HD_NOTHING, HD_KEEP, HD_CLEAR, HD_LEAVE };  // leave: the game is loading and does it itself
struct HubDark {
    double since = 0;      // dark since then (0: isn't)
    double place = -1;     // the place that was looked at already
    int Step(double now, double placeSince, bool may, bool connected, bool hostHere, bool saveIn, bool toLoad, bool loading) {
        if (since) {
            if (placeSince != place || loading) { since = 0; return HD_LEAVE; }
            if (connected && (hostHere || now - since < 1.5) && (!saveIn || toLoad) && now - since < 12.0) return HD_KEEP;
            since = 0;
            return HD_CLEAR;
        }
        if (placeSince == place) return HD_NOTHING;
        const bool late = now - placeSince > 1.0;
        if (!late && !connected) return HD_NOTHING;  // looked at again in the next frame: the connection may be a moment behind
        place = placeSince;
        if (!may || saveIn || late) return HD_NOTHING;
        since = now;
        return HD_KEEP;
    }
};
static HubDark g_hubDark;
static void HubDarkFrame(bool connected, bool hostHere, double now) {
    static const bool off = TEST_SWITCH("HUBDARK_OFF") || TEST_SWITCH("HUBAGAIN_OFF");
    if (off || !EA.mFade || !WholeSave()) return;
    const bool was = g_hubDark.since != 0;
    const bool may = !was && connected && EC.sceneSince != g_hubDark.place && R.startOk && R.Hub && InHub();
    const int what = g_hubDark.Step(now, EC.sceneSince, may, connected && !EC.failed, hostHere, EC.hostIn, EC.wantHub, EC.hubAgain != 0);
    if (!was && what == HD_KEEP) LOG("the Hub stays dark until it's the host's (125)");
    if (what != HD_KEEP && what != HD_CLEAR) return;
    Color to = {0, 0, 0, 0};
    il2cpp_field_static_get_value(EA.fFadeTo, &to);
    if (what == HD_KEEP && to.a > 0.99f) return;
    Color c = {0, 0, 0, what == HD_KEEP ? 1.f : 0.f};
    float secs = what == HD_KEEP ? 0.f : 0.5f;
    bool real = true;
    void* a[3] = {&c, &secs, &real};
    SafeInvoke(EA.mFade, nullptr, a, "keeping the view dark");
    if (what == HD_CLEAR) LOG("the Hub isn't dark any more: the host's save isn't coming now (125)");
}
static bool EcoHubAgain() { return EC.hubAgain != 0; }  // grids.inc: what lies around now isn't for the storage

static std::deque<FromFriend> g_ecoParked;
static double g_ecoParkedSince = 0;

static bool OtherGuests() {  // ...who work on your save, besides g_who
    const int me = g_who;
    bool any = false;
    EachFriend([&] { any |= g_who != me && EG.live && PeerLive(); });
    return any;
}
static void EcoHandle(const std::string& msg) {
    Rd r(msg);
    uint8_t type = r.u8();
    bool host = g_cfg.mode == Config::HOST;
    if (!host && !FromHost()) return;  // 22: the save is the host's; another guest has nothing to say about it
    To to(EcoTo());
    switch (type) {
        case EC_HELLO:
            if (host || !g_cfg.shareEconomy) return;
            EC.nonce = r.u32();
            if (EC.hostIn && r.u32() != EC.hostSave) {  // another of the host's saves: what we did last isn't for that one
                EC.live = false;
                EC.spends.clear();
            }
            // whose greeting it is says the message stream itself: the event stream may not have heard of this session of theirs yet
            if (EC.helloSession != M.inSession) EC.failed = false;
            else if (EC.failed) EcoSayNo();
            EC.wantEpoch = 0;  // ask for everything
            EC.helloSession = M.inSession;
            break;
        case EC_WANT: {
            if (!host || !EA.ok || !g_cfg.shareEconomy || !FairOk(FAIR_ASK)) return;  // the whole save goes out
            int v[9];
            EC.live = EG.live = true;
            To them(g_who);
            SendSaveFiles();  // first: the numbers and documents go on top of it
            if (ReadNumbers(v)) {
                memcpy(EC.seen, v, sizeof(v));
                EC.seenOk = true;
                SendMoney(v);
                SendWallet(v);
            }
            FlushGrids();
            for (size_t i = g_docJobs.size(); i-- > 0;)
                if (g_docJobs[i].who == g_who) g_docJobs.erase(g_docJobs.begin() + i);
            const bool others = OtherGuests();
            for (int i = 0; i < DOC_COUNT; i++) {
                Doc& d = g_docs[i];
                d.told[g_who] = 0;
                if (others && d.have) AddDocJob(i, DS_SEND);  // 22: the others have it already
                else d.have = d.readOk = false, d.dirty = true, d.changed = d.first = 0;  // one after the other: DocsFrame
            }
            StorageStarts();
            LOG("shared economy: your friend now works on your save");
            break;
        }
        case EC_NO:
            EG.live = false;
            if (EG.refused) break;
            EG.refused = true;
            LOG("your friend's game can't share your economy; they keep their own");
            break;
        case EC_FILES: if (!host) OnSaveFiles(r); break;
        case EC_MONEY: OnNumbers(r, false); break;
        case EC_WALLET: OnNumbers(r, true); break;
        case EC_SPEND: OnSpend(r); break;
        case EC_GRID: GridMessage(msg.substr(1)); break;
        case EC_DOC:
        case EC_EDIT: {
            int i = r.u8();
            uint32_t rev = r.u32(), id = r.u32();
            std::string z = r.str();
            if (r.bad || i >= DOC_COUNT || host != (type == EC_EDIT) || (host ? !EG.live : !EC.swapped)) return;
            if (host && !GuestMayStore()) {  // 134: they get it as it is
                static int logs = 0;
                if (LogMore(logs, 20)) LOG("shared economy: your friend's game wanted to change your %s; you don't let others: they stay (134)", kDocNames[i]);
                if (g_docs[i].have && g_docJobs.size() < 64) AddDocJob(i, DS_SEND, 0, id);
                return;
            }
            if (!WireOff()) {  // 134: they come one by one, never this many
                size_t waits = z.size();
                for (auto& q : g_docJobs) waits += q.z.size();
                if (g_docJobs.size() >= 200 || waits > (32u << 20)) return;
            }
            AddDocJob(i, DS_UNPACK, rev, id);
            g_docJobs.back().z.swap(z);
            if (i == DOC_INVENTORY) DocJobsFrame();  // checked just now that no page is changing
            break;
        }
    }
}

static void EconomyMessage(const std::string& msg) {
    if (!EA.tried) EcoResolve();
    if (!EA.ok) return;
    // an item held over the open storage would be lost if the page were changed now, and a page that's being changed can't be changed
    bool about = msg.size() > 1 && ((uint8_t)msg[0] == EC_DOC || (uint8_t)msg[0] == EC_EDIT) && msg[1] == DOC_INVENTORY;
    if (!about || (g_ecoParked.empty() && !PlacingSomething() && !PageChanging())) {
        EcoHandle(msg);
        return;
    }
    if (g_ecoParked.empty()) g_ecoParkedSince = NowSec();
    g_ecoParked.push_back(msg);
    if (g_ecoParked.size() > 64 && !WireOff()) {  // 134: not without end; in their order
        FromFriend m = g_ecoParked.front();
        g_ecoParked.pop_front();
        Who w(m.who);
        EcoHandle(m.s);
    }
}

static bool OutLost(bool closed);  // pausemenu.inc
static double g_hostBye = 0;       // joiner: since when the host said goodbye (meet.inc): you go home at once, not after a minute
static void EconomyFrame(Il2CppObject* player) {
    TIMED_D("save: money and documents");
    if (!g_cfg.shareEconomy || !NA.ok) return;
    if (!EA.tried) EcoResolve();
    if (!EA.ok) return;
    double now = NowSec();
    uint32_t scene = ActiveSceneHash();
    SaveWhenQuiet(scene != EC.scene || g_here.loading);
    if (scene != EC.scene) {
        EC.scene = scene;
        EC.sceneSince = now;
        EC.storesSettled = false;
    }
    while (!g_ecoParked.empty() && ((!PlacingSomething() && !PageChanging()) || now - g_ecoParkedSince > 5.0)) {
        FromFriend m = g_ecoParked.front();  // one by one: each may change the page
        g_ecoParked.pop_front();
        g_ecoParkedSince = now;
        Who w(m.who);
        EcoHandle(m.s);
    }
    if (g_cfg.mode == Config::HOST) {
        bool any = false;
        EC.live = false;
        EachFriend([&] {
            const bool here = PeerLive() && E.peerSession;
            if (here) EG.gone = now, any = true;
            else if (now - EG.gone > 60.0) EG.live = false;
            EC.live |= EG.live;
        });
        if (!any) return;
        Il2CppObject* scope = CurrentScope();
        if (scope != EC.hostScope) {  // the first look, or you went to the menu and picked another save
            EC.again = (Il2CppObject*)EC.hostScope != nullptr;
            EC.hostScope = scope;
            EC.saveId = NewSession();
            if (EC.again) LOG("shared economy: this is another save of yours: your friend gets all of it");
        }
        const bool again = EC.again;
        EC.again = EC.live = false;
        EachFriend([&] {
            if (PeerLive() && E.peerSession) {
                const bool fresh = EG.helloSession != E.peerSession || EG.helloEpoch != M.epoch || again;
                if (fresh || (!EG.live && !EG.refused && now - EG.helloAt > 5.0)) {
                    if (fresh) EG.refused = false, LOG("shared economy: offered to your friend");
                    EG.helloAt = now;
                    if (EG.helloSession != E.peerSession) EG.lastSpend = 0;
                    EG.helloSession = E.peerSession;
                    EG.helloEpoch = M.epoch;
                    EG.live = false;
                    if (!EC.nonce) EC.nonce = NewSession();
                    To to(g_who);
                    Wr w;
                    w.u8(EC_HELLO);
                    w.u32(EC.nonce);
                    w.u32(EC.saveId);
                    MsgSend(w.s);
                }
            }
            EC.live |= EG.live;
        });
        if (EC.live) {
            NumbersFrame();
            DocsFrame(DocJobsFrame());
        }
        return;
    }
    // the joiner
    Who host(SlotOf(0));
    To to(g_who);
    const bool here = PeerLive() && E.peerSession;
    if (here) EC.peerGone = now;
    const bool near = here || (WholeSave() && NetSilent(g_link, now) < 10);
    if (near) EC.peerGone = now;
    if (here) g_hostBye = 0;
    // 0.70 Their goodbye was here at once, and the minute was the one for a host who is only silent
    if (g_hostBye && now - g_hostBye > 0.5 && EC.swapped && PieceOn("HOSTBYE_OFF")) {
        g_hostBye = 0;
        if (OutLost(true)) return;
    }
    HubDarkFrame(near, here, now);
    if (EC.swapped) {
        Il2CppObject* items;
        Il2CppObject** slot = ScopeSlot(EC.index, &items);
        if (ProfileIndex() != EC.index || !slot || *slot != il2cpp_gchandle_get_target(EC.ours)) {
            RestoreSave("another save was chosen");
            return;
        }
        if (now - EC.peerGone > 60.0) {
            if (OutLost(false)) return;  // 0.65: in a level the save changes hands on the way to the main menu, never in the middle of it
            RestoreSave("your friend is gone");
            EC.helloSession = 0;
            return;
        }
    }
    HubAgainFrame(now);
    if (EC.failed || now - EC.sceneSince < (WholeSave() ? 0.3 : 3.0)) return;
    if (WholeSave() && near && !EC.swapped && !SwapSave()) return;
    if (!here || EC.helloSession != E.peerSession) return;
    if (!EC.swapped && !SwapSave()) return;
    if (EC.wantEpoch != M.epoch) {
        EC.wantEpoch = M.epoch;
        g_docJobs.clear();
        for (Doc& d : g_docs) d.have = d.waiting = false;
        Wr w;
        w.u8(EC_WANT);
        MsgSend(w.s);
        for (auto& s : EC.spends) SendSpend(s);
    }
    if (!EC.storesSettled && now - EC.sceneSince > 6.0) {  // this game's own restocking is over: the host's stock counts
        EC.storesSettled = true;
        Doc& d = g_docs[DOC_STORES];
        if (d.have) {
            d.want = d.base;
            d.waiting = false;
            AddDocJob(DOC_STORES, DS_WRITE);
            g_docJobs.back().blind = true;
        }
    }
    bool worked = DocJobsFrame();
    if (!EC.live) return;
    NumbersFrame();
    DocsFrame(worked);
}

// After a session the main menu showed the host's save in the joiner's slot, though the save itself was well
static double g_slotsUntil = 0, g_slotsLook = 0;
static void SlotsAnew(double now) {
    if (now > g_slotsUntil || now - g_slotsLook < 0.1) return;
    g_slotsLook = now;
    int n = 0;
    for (Il2CppObject* b : AllOf(EA.slotType, true)) n += SafeCall(EA.mSlotDraw, b, nullptr, "writing on a save slot");
    if (!n) return;  // the menu isn't built yet: again in a moment
    g_slotsUntil = 0;
    LOG("the main menu's %d save slots are written anew: they showed the host's save in place of yours (40)", n);
}
// In the main menu nothing else runs: the own save must be back before a slot is picked
static bool EarlyKeeps(double now);  // earlysave.inc
static void EconomyMenu() {
    static const bool off = TEST_SWITCH("SLOTREDRAW_OFF");
    if (EC.swapped && !EarlyKeeps(NowSec())) {
        RestoreSave("main menu");
        if (!off && EA.slotType && EA.mSlotDraw) g_slotsUntil = NowSec() + 8, g_slotsLook = 0;
    }
    if (g_slotsUntil) SlotsAnew(NowSec());
}
// Another role was chosen in the main menu: what this game last saw as host says nothing about the save it joins next
static void EconomyNewRole() {
    EconomyMenu();
    EC.live = EC.seenOk = EC.failed = EC.purseOn = false;
    EC.spends.clear();
    EC.helloSession = EC.wantEpoch = 0;
    for (int i = 0; i < kMaxPlayers; i++) g_ecoGuest[i] = EcoGuest();
    g_docJobs.clear();
    g_ecoParked.clear();
    for (Doc& d : g_docs) {
        d.have = d.waiting = d.dirty = d.readOk = false;
        d.history.clear();
    }
}

// The joiner doesn't pay for a run's loadout: the host does, and both get theirs
static void EcoRunStarting() { EC.freeUntil = NowSec() + 4.0; }

//  Our own number moves with it, so NumbersFrame doesn't count it again or take it for the free start of a followed run
static void EcoChargeClass(int cost, const char* what) {
    int v[9];
    if (cost <= 0 || !EA.ok || !ReadNumbers(v)) return;  // EA.ok: the save isn't looked up when it isn't shared
    if (g_cfg.mode != Config::HOST && EC.purseOn && EC.live && EC.swapped) {
        EC.purse[0] = v[0] > cost ? v[0] - cost : 0;
        for (int i = 1; i < (OwnWallet() ? 9 : 4); i++) EC.purse[i] = v[i];
        PurseWrite();
        LOG("shared economy: your class %s cost %d: paid from what you earned here (134)", what, cost);
        return;
    }
    if (g_cfg.mode == Config::HOST) {
        v[0] = v[0] > cost ? v[0] - cost : 0;
        WriteNumbers(v, true, false);
        ReadNumbers(EC.seen);
        EC.seenOk = true;
        if (EC.live) SendMoney(EC.seen);
        LOG("shared economy: your class %s cost %d (money now %d)", what, cost, EC.seen[0]);
        return;
    }
    if (!EC.live || !EC.swapped) {
        LOG("shared economy: your class %s (%d) isn't charged: the host's save isn't shared yet", what, cost);
        return;
    }
    Eco::Spend sp = {EC.nextSpend++, false, g_netLevel, {-cost, 0, 0, 0}};
    EC.spends.push_back(sp);
    SendSpend(sp);
    int left = v[0] > cost ? v[0] - cost : 0;
    if (EC.seenOk) EC.seen[0] -= v[0] - left;  // this and nothing else: what else changed is still to be told
    v[0] = left;
    WriteNumbers(v, true, false);
    LOG("shared economy: your class %s cost %d: paid from the host's money", what, cost);
}

// ==== one reward ====

typedef void (*TrackFn)(Il2CppObject*, int, Il2CppObject*, Il2CppObject*, const MethodInfo*);
static TrackFn orig_Track = nullptr;

// Things happen in both games
static void hk_Track(Il2CppObject* self, int type, Il2CppObject* source, Il2CppObject* more, const MethodInfo* mi) {
    if (EC.live) {
        if (g_ecoMirror) return;
        if (type == 0 && source && !KillIsMine(source)) return;
        const bool alone = HostDownHere() && FirstGuest() && (type == 5 || type == 32 || type == 33 || type == 43 || type == 48);  // L1: the host waits: nobody else counts them
        if (EC.swapped && !alone && (type == 1 || type == 5 || type == 32 || type == 33 || type == 38 || type == 43 || type == 48 ||
                           type == 49 || type == 50 || type == 52 || type == 1000 || type == 1001))
            return;
    }
    orig_Track(self, type, source, more, mi);
}

static bool DeadXp(int xp);  // all of these: deadwait.inc (L1)
static int HostXp(int xp);
static void DeadOrder(Il2CppObject* order);
typedef void (*OrderFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static OrderFn orig_CompleteOrder = nullptr, orig_FailOrder = nullptr;
static void hk_CompleteOrder(Il2CppObject* self, Il2CppObject* order, const MethodInfo* mi) {
    if (!EcoJoined()) orig_CompleteOrder(self, order, mi);
    else DeadOrder(order);
}
static void hk_FailOrder(Il2CppObject* self, Il2CppObject* order, const MethodInfo* mi) {
    if (!EcoJoined()) orig_FailOrder(self, order, mi);
}
typedef void (*XpFn)(int, const MethodInfo*);
static XpFn orig_AwardXp = nullptr;
static void hk_AwardXp(int xp, const MethodInfo* mi) {
    if (!EcoJoined()) orig_AwardXp(HostXp(xp), mi);
    else DeadXp(xp);
}
typedef void (*ManagerUpdateFn)(Il2CppObject*, const MethodInfo*);
static ManagerUpdateFn orig_StorageUpdate = nullptr;
static void hk_StorageUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (!EcoJoined()) orig_StorageUpdate(self, mi);  // puts what a run brought in into the storage
}

// "Random" work orders are rolled anew in each game whenever they're loaded: roll the same
typedef Il2CppObject* (*RollOrderFn)(Il2CppObject*, Il2CppObject*, int, bool, Il2CppObject*, const MethodInfo*);
static RollOrderFn orig_RollOrder = nullptr;
static Il2CppObject* hk_RollOrder(Il2CppObject* self, Il2CppObject* npc, int level, bool start, Il2CppObject* tmpl,
                                  const MethodInfo* mi) {
    if (!EC.live || !EC.nonce || !EA.mRndGet || !EA.mRndSet || !EA.mRndInit || !UAlive(tmpl))
        return orig_RollOrder(self, npc, level, start, tmpl, mi);
    Il2CppObject* was = SafeInvoke(EA.mRndGet, nullptr, nullptr, "rolling a work order");
    uint32_t seed = (ObjNameHash(tmpl) * 31u ^ (UAlive(npc) ? ObjNameHash(npc) : 0)) * 31u ^ EC.nonce;
    void* a[1] = {&seed};
    if (was) SafeCall(EA.mRndInit, nullptr, a, "rolling a work order");
    Il2CppObject* r = orig_RollOrder(self, npc, level, start, tmpl, mi);
    void* b[1] = {was ? (char*)was + 0x10 : nullptr};
    if (was) SafeCall(EA.mRndSet, nullptr, b, "rolling a work order");
    return r;
}

static void InstallEconomyHooks() {
    Il2CppClass* IM = FindClass("Footlong", "InventoryManager");
    const MethodInfo* u = IM ? FindMethod(IM, "Update", 0) : nullptr;
    if (u && MethodPtr(u)) SwapMethodPtr(u, (void*)hk_StorageUpdate, (void**)&orig_StorageUpdate);
}
