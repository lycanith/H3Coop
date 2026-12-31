// coopmenu.inc: "Co-op" in the game's main menu: host with a code, join with one, go back to the friend from before
// Everything on it is a copy of the game's own Quit button, put on the same canvas
struct Vec2 { float x, y; };
static struct {
    bool tried = false, ok = false;
    Il2CppObject *ctlType = nullptr, *btnType = nullptr, *textType = nullptr;
    Il2CppClass* Go = nullptr;
    size_t offQuit = 0, offSlots = 0, offOnClick = 0, offCalls = 0, offList = 0, offTarget = 0, offTargetType = 0, offMethod = 0, offMode = 0,
           offArgs = 0, offState = 0, offBool = 0, offScale = 0;
    const MethodInfo *getScale = nullptr, *aMin = nullptr, *aMax = nullptr, *pos = nullptr, *size = nullptr, *setText = nullptr, *fontMin = nullptr, *fontMax = nullptr, *align = nullptr,
                     *getSib = nullptr, *setSib = nullptr, *goCtor = nullptr, *dirty = nullptr, *setName = nullptr, *setLive = nullptr;
    bool enterOk = false;  // going on without picking a save (CoopEnter)
    size_t offOptions = 0, offQuitAsk = 0, offWipeAsk = 0, offNew = 0, offRun = 0;
    const MethodInfo *loadSlot = nullptr, *runThere = nullptr, *goOn = nullptr;
    Il2CppObject* optionsType = nullptr;
} CM;
static bool CoopMenuReady() {
    if (CM.tried) return CM.ok;
    CM.tried = true;
    if (TEST_SWITCH("COOPMENU_OFF") || MeetOffSwitch()) {
        LOG("co-op menu: off (COOPMENU_OFF or MEET_OFF)");
        return false;
    }
    Il2CppClass* K = FindClass("Footlong", "MainMenuController");
    Il2CppClass* Btn = FindClass("UnityEngine.UI", "Button");
    Il2CppClass* Tmp = FindClass("TMPro", "TMP_Text");
    Il2CppClass* Rect = FindClass("UnityEngine", "RectTransform");
    Il2CppClass* EvBase = FindClass("UnityEngine.Events", "UnityEventBase");
    Il2CppClass* Group = FindClass("UnityEngine.Events", "PersistentCallGroup");
    Il2CppClass* PCall = FindClass("UnityEngine.Events", "PersistentCall");
    Il2CppClass* Args = FindClass("UnityEngine.Events", "ArgumentCache");
    CM.Go = FindClass("UnityEngine", "GameObject");
    CM.ctlType = TypeObj(K), CM.btnType = TypeObj(Btn), CM.textType = TypeObj(Tmp);
    if (K) CM.offQuit = FieldOff(K, "_quitButtonObj"), CM.offSlots = FieldOff(K, "_buttons"), CM.offScale = FieldOff(K, "defaultScale");
    CM.getScale = FindMethod(U.Transform, "get_localScale", 0);
    if (Btn) CM.offOnClick = FieldOff(Btn, "m_OnClick");
    if (EvBase) CM.offCalls = FieldOff(EvBase, "m_PersistentCalls");
    if (Group) CM.offList = FieldOff(Group, "m_Calls");
    if (PCall)
        CM.offTarget = FieldOff(PCall, "m_Target"), CM.offTargetType = FieldOff(PCall, "m_TargetAssemblyTypeName"), CM.offMethod = FieldOff(PCall, "m_MethodName"),
        CM.offMode = FieldOff(PCall, "m_Mode"), CM.offArgs = FieldOff(PCall, "m_Arguments"), CM.offState = FieldOff(PCall, "m_CallState");
    if (Args) CM.offBool = FieldOff(Args, "m_BoolArgument");
    CM.aMin = FindMethod(Rect, "set_anchorMin", 1), CM.aMax = FindMethod(Rect, "set_anchorMax", 1);
    CM.pos = FindMethod(Rect, "set_anchoredPosition", 1), CM.size = FindMethod(Rect, "set_sizeDelta", 1);
    CM.setText = FindMethod(Tmp, "set_text", 1);
    CM.align = FindMethod(Tmp, "set_alignment", 1);
    CM.fontMin = FindMethod(Tmp, "set_fontSizeMin", 1), CM.fontMax = FindMethod(Tmp, "set_fontSizeMax", 1);
    CM.getSib = FindMethod(U.Transform, "GetSiblingIndex", 0), CM.setSib = FindMethod(U.Transform, "SetSiblingIndex", 1);
    CM.goCtor = FindMethod(CM.Go, ".ctor", 1);
    CM.setName = FindMethod(U.Object, "set_name", 1);
    CM.setLive = FindMethod(FindClass("UnityEngine.UI", "Selectable"), "set_interactable", 1);  // missing: a full lobby looks like the others, and still can't be pressed
    CM.dirty = FindMethod(EvBase, "DirtyPersistentCalls", 0);
    CM.ok = CM.ctlType && CM.btnType && CM.textType && CM.offQuit && CM.offSlots && CM.offOnClick && CM.offCalls && CM.offList && CM.offTarget &&
            CM.offTargetType && CM.offMethod && CM.offMode && CM.offArgs && CM.offState && CM.offBool && CM.aMin && CM.aMax && CM.pos && CM.size &&
            CM.setText && CM.align && CM.fontMin && CM.fontMax && CM.getSib && CM.setSib && CM.goCtor && CM.dirty && H.mFindByType && H.mGetParent &&
            H.mCompTransform && H.mCompGameObject && H.mGetComponentsInternal && H.mDestroyImmediate && H.mActiveSelf && NurseryReady();
    LOG("co-op menu: %s", CM.ok ? "available" : "missing (something of the main menu wasn't found)");
    if (TEST_SWITCH("COOPENTER_OFF")) LOG("co-op menu: joining goes back to the saves (COOPENTER_OFF)");
    else if (CM.ok) {
        Il2CppClass *Slot = FindClass("Footlong", "SaveSlotButtonNew"), *Fac = FindClass("Footlong", "Facility"), *Saves = FindClass("Footlong", "SaveManager"),
                    *Scope = FindClass("Footlong.Save", "SaveDataScope");
        CM.offOptions = FieldOff(K, "_startupOptionsObj"), CM.offQuitAsk = FieldOff(K, "_quitPromptObj"), CM.offWipeAsk = FieldOff(K, "_deleteEverythingConfirmPromptObj");
        CM.loadSlot = FindMethod(K, "LoadSlot", 1);
        if (Slot) CM.offNew = FieldOff(Slot, "_isNewGame");
        CM.runThere = FindMethod(Fac, "IsRunInProgress", 1);
        if (Il2CppClass* So = FindClass("Footlong", "StartupOptions")) CM.optionsType = TypeObj(So), CM.goOn = FindMethod(So, "Continue", 0);
        if (Saves && Scope) {  // the same as EcoResolve's, which runs first in a level
            EA.fIndex = il2cpp_class_get_field_from_name(Saves, "_currentProfileIndex"), EA.fScopes = il2cpp_class_get_field_from_name(Saves, "_profileScopes");
            EA.offRoot = FieldOff(Scope, "_rootFolder"), EA.offComps = FieldOff(Scope, "_loadedSaveComponents");
        }
        CM.enterOk = CM.offOptions && CM.offQuitAsk && CM.offWipeAsk && CM.loadSlot && CM.offNew && CM.runThere && EA.fIndex && EA.fScopes && EA.offRoot && EA.offComps;
        LOG("co-op menu: going on by itself after joining %s", CM.enterOk ? "available" : "missing (you pick a save yourself)");
    }
    return CM.ok;
}

// ==== what's on it ====
enum : uint8_t { CP_CLOSED = 1, CP_CHOOSE = 2, CP_TYPE = 4, CP_STATUS = 8, CP_KIND = 16, CP_LIST = 32, CP_FIND = 64, CP_PALS = 128 };  // pages; an element may be on several
enum : uint8_t { CB_MAIN, CB_HOST, CB_JOIN, CB_FRIEND, CB_KEY0, CB_KEYEND = CB_KEY0 + 32, CB_DELETE = CB_KEYEND, CB_GO,
                 CB_TYPED, CB_HINT, CB_SAY, CB_BIG, CB_WHY, CB_STOP, CB_AGAIN,
                 CB_LIST, CB_PRIVATE, CB_PUBLIC, CB_ROW0, CB_ROWEND = CB_ROW0 + 5, CB_HEAD = CB_ROWEND, CB_NONE, CB_PREV, CB_PAGE, CB_NEXT, CB_FIND, CB_FRESH,
                 CB_MORE0, CB_MOREEND = CB_MORE0 + 6, CB_SWITCH = CB_MOREEND, CB_CODE, CB_MOST, CB_PALS, CB_COUNT };
static const int kCoopRows = CB_ROWEND - CB_ROW0;
static const char kCodeLetters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // the meeting point's: none that looks like another
static const char kMoreLetters[] = "ILOU_ ";  // for a name
struct CoopItem {
    uint8_t pages;
    bool button;
    float x, y, w, h;  // middle and size, on the menu's canvas (0, 0: its middle)
    float font;        // the largest the writing may get
    float textY, textH, subY, subH, subFont;  // for two lines of writing; textH 0: all of it
    bool row;          // the two beside each other: a name on the left, the rest on the right
};
//  The keys as on a keyboard: the numbers in a row of their own, QWERTY below, each row a little further in. 20 between them all
static CoopItem CoopKeyOf(char c) {
    static const char* const rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    static const float in[] = {0, 0, 60, 120};
    for (int r = 0; r < 4; r++)
        if (const char* at = strchr(rows[r], c)) return {CP_TYPE | CP_FIND, true, -665.f + in[r] + (at - rows[r]) * 120.f, -80.f - r * 110.f, 100, 90, 50};
    return {CP_FIND, true, c == ' ' ? 355.f : -665.f, -410, c == ' ' ? 220.f : 100.f, 90, c == ' ' ? 40.f : 50.f};  // beside Z and M: below them is the game's own version text
}
static CoopItem CoopItemOf(int i) {
    if (i >= CB_KEY0 && i < CB_KEYEND) return CoopKeyOf(kCodeLetters[i - CB_KEY0]);
    if (i >= CB_ROW0 && i < CB_ROWEND) return {CP_LIST | CP_PALS, true, 0, 22.f - (i - CB_ROW0) * 88.f, 1440, 80, 40, 0, 1, 0, 0, 32, true};
    if (i >= CB_MORE0 && i < CB_MOREEND) return CoopKeyOf(kMoreLetters[i - CB_MORE0]);
    switch (i) {
        case CB_MAIN: return {CP_CLOSED | CP_CHOOSE | CP_TYPE | CP_STATUS | CP_KIND | CP_LIST | CP_FIND | CP_PALS, true, 452, 182, 323, 120, 51};  // one word in the middle, nothing under it
        case CB_HOST: return {CP_CHOOSE, true, -414, -190.5f, 398.9f, 585.8f, 68, 130, 120, -60, 260, 29};  // these three: CoopLayOut
        case CB_JOIN: return {CP_CHOOSE, true, 0, -190.5f, 398.9f, 585.8f, 68, 130, 120, -60, 260, 29};
        case CB_FRIEND: return {CP_CHOOSE, true, 414, -190.5f, 398.9f, 585.8f, 48, 130, 130, -60, 260, 29};  // the four titles stand at one height
        case CB_LIST: return {CP_CHOOSE, true, 414, -190.5f, 398.9f, 585.8f, 48, 130, 130, -60, 260, 29};
        case CB_PALS: return {CP_CHOOSE, true, 414, -190.5f, 398.9f, 585.8f, 68, 130, 120, -60, 260, 29};
        case CB_PRIVATE: return {CP_KIND, true, -215, -118, 398.9f, 440, 68, 120, 120, -65, 260, 29};
        case CB_PUBLIC: return {CP_KIND, true, 215, -118, 398.9f, 440, 68, 120, 120, -65, 260, 29};
        case CB_MOST: return {CP_KIND, true, 0, -418, 828.9f, 120, 51};
        case CB_HEAD: return {CP_LIST | CP_PALS, false, 0, 94, 1100, 52, 42};
        case CB_NONE: return {CP_LIST | CP_PALS, false, 0, -150, 1150, 200, 42};
        case CB_PREV: return {CP_LIST | CP_PALS, true, -640, -432, 160, 90, 50};
        case CB_PAGE: return {CP_LIST | CP_PALS, false, -480, -432, 140, 90, 34};
        case CB_NEXT: return {CP_LIST | CP_PALS, true, -320, -432, 160, 90, 50};
        case CB_FIND: return {CP_LIST, true, 0, -432, 380, 90, 42};
        case CB_FRESH: return {CP_LIST, true, 530, -432, 380, 90, 42};
        case CB_SWITCH: return {CP_STATUS, true, -215, -415, 398.9f, 120, 46};
        case CB_CODE: return {CP_STATUS, true, 0, -415, 398.9f, 120, 46};
        case CB_DELETE: return {CP_TYPE | CP_FIND, true, 605, -135, 220, 200, 46};
        case CB_GO: return {CP_TYPE | CP_FIND, true, 605, -355, 220, 200, 60};
        case CB_TYPED: return {CP_TYPE | CP_FIND, false, -300, 38, 620, 110, 84};
        case CB_HINT: return {CP_TYPE | CP_FIND, false, 312, 38, 580, 100, 29};
        case CB_SAY: return {CP_STATUS, false, 0, 52, 1200, 80, 46};
        case CB_BIG: return {CP_STATUS, false, 0, -88, 1200, 190, 144};
        case CB_WHY: return {CP_STATUS, false, 0, -262, 1150, 140, 32};
        case CB_AGAIN: return {CP_STATUS, true, -215, -415, 398.9f, 120, 46};
        case CB_STOP: return {CP_STATUS, true, 215, -415, 398.9f, 120, 46};
    }
    return {};
}
struct CoopThing {
    Pin go, title, sub, press;
    std::string text, subText;  // what it says now, so nothing is set twice
    bool made = false, on = false, dead = false;  // dead: can't be pressed
};
static struct {
    Pin ctl, canvas, slots, quit;  // the controller; the canvas's transform; the object with the three slots; the button copied
    CoopThing t[CB_COUNT];
    int made = 0;
    uint8_t page = CP_CLOSED;
    bool hid = false, bad = false;
    uint32_t stands = 0;   // which buttons stand side by side at the bottom of that page now, one bit each
    bool pagesMiddle = false;
    uint32_t choices = 0;  // ...and which on the first one
    uint8_t anim = 0, next = CP_CLOSED;  // CA_: getting small, very small, growing; the page that comes then
    double animAt = 0;
    float shown = 1;       // how large we made the menu last
    double lookAt = 0;
    std::string typed;
    std::string note;  // said under the choices, e.g. why the last try ended
    double upAt = 0;       // since when the page has said "Connected"
    uint32_t went = 0;     // the try (g_meetSerial) that went on by itself; it does so once
    double wentAt = 0;     // when; 0 once the next screen has come
    bool enterBad = false;
    Pin runOf, run;        // your own unfinished run, put aside while a friend's game is joined (CoopRun)
    bool runLooked = false;
    bool quick = false;    // you came out of a level to join a friend: the screen for standing or seated is passed by itself
    double quickAt = 0;
} g_cm;

// The list and what you chose in it
static struct {
    bool byList = false;       // the lobby you're in, or on your way to, is one from the list
    std::string host;          // ...and whose it is
    bool open = false;         // hosting: public was chosen
    bool showCode = false;     // the code of a public lobby is on this page
    std::string find;          // part of a name
    int page = 0, off = 0, no = 1;  // the page asked for, the first of it that's shown, and which page that is for the player
    bool last = false;         // going back: the end of that page
    bool waits = false, silent = false;  // asked, no answer yet; none came
    double askedAt = 0;
    std::vector<LobbyRow> rows;  // as they stand there: what's pressed is what was read
} g_lm;
static bool CoopLobbies() {
    static const bool off = TEST_SWITCH("LOBBYMENU_OFF") || TEST_SWITCH("LOBBY_OFF");
    return !off;
}
static bool CoopOpen() { return CoopLobbies() && M_.role == MEET_HOST && (LobbyIsPublic() || LobbyWantsPublic()); }  // the host: public, or about to be

// friends.inc, for the page of friends
static bool FriendsThere();
static void FriendsLook();
static bool FriendJoinGo();
static int FriendsCount();
static std::string FriendsHead();
static bool FriendRow(int k, std::string* name, std::string* says);  // the k-th of them. true: pressing does something
static void FriendRowGo(int k);
static int g_palsOff = 0;

static Il2CppObject* CoopRect(Il2CppObject* go) { return CallObj0(U.mGoGetTransform, go); }
static bool CoopPut(Il2CppObject* rect, bool stretch, float x, float y, float w, float h) {
    Vec2 lo = stretch ? Vec2{0, 0} : Vec2{0.5f, 0.5f}, hi = stretch ? Vec2{1, 1} : Vec2{0.5f, 0.5f}, p = {x, y}, s = {w, h};
    Vec3 one = {1, 1, 1};
    void *a[1] = {&lo}, *b[1] = {&hi}, *c[1] = {&p}, *d[1] = {&s}, *e[1] = {&one};
    return SafeCall(CM.aMin, rect, a, "placing a menu button") && SafeCall(CM.aMax, rect, b, "placing a menu button") &&
           SafeCall(CM.pos, rect, c, "placing a menu button") && SafeCall(CM.size, rect, d, "placing a menu button") &&
           SafeCall(U.mSetLocalScale, rect, e, "placing a menu button");
}
static Il2CppObject* CoopClone(Il2CppObject* go, Il2CppObject* parent) {  // switched off, so nothing in it starts yet
    bool stay = false;
    void* a[3] = {go, parent, &stay};
    return SafeInvoke(g_mInstantiateIn, nullptr, a, "copying a menu button");
}
static bool CoopFont(Il2CppObject* text, float most, int at = 514) {
    float least = 14;  // at: TextAlignmentOptions; Top 258, Center 514, Left 513, Right 516 (the Quit button's own sits at the bottom)
    void *a[1] = {&least}, *b[1] = {&most}, *c[1] = {&at};
    if (!SafeCall(CM.align, text, c, "a menu text's place")) return false;
    return SafeCall(CM.fontMin, text, a, "a menu text's size") && SafeCall(CM.fontMax, text, b, "a menu text's size");
}
static void CoopText(Pin& text, std::string& was, const std::string& now) {
    if (was == now || !UAlive(text)) return;
    was = now;
    void* a[1] = {il2cpp_string_new(now.c_str())};
    SafeCall(CM.setText, text, a, "writing on a menu button");
}
// What the event calls (one thing) becomes our marker's SetActive(true)
static bool CoopRewireEvent(Il2CppObject* click, Il2CppObject* marker) {
    if (!click) return false;
    Il2CppObject* list = RefAt(RefAt(click, CM.offCalls), CM.offList);
    if (!list) return false;
    static size_t offItems = FieldOff(il2cpp_object_get_class(list), "_items"), offSize = FieldOff(il2cpp_object_get_class(list), "_size");
    void* items = offItems && offSize ? (void*)RefAt(list, offItems) : nullptr;
    if (!items || *(int*)((char*)list + offSize) != 1 || il2cpp_array_length(items) < 1) return false;
    Il2CppObject* call = (Il2CppObject*)ArrayAt(items, 0);
    Il2CppObject* args = RefAt(call, CM.offArgs);
    if (!args) return false;
    StoreRef(call, (char*)call + CM.offTargetType, (Il2CppObject*)il2cpp_string_new("UnityEngine.GameObject, UnityEngine.CoreModule"));
    StoreRef(call, (char*)call + CM.offMethod, (Il2CppObject*)il2cpp_string_new("SetActive"));
    StoreRef(call, (char*)call + CM.offTarget, marker);
    *(int*)((char*)call + CM.offMode) = 6;   // PersistentListenerMode.Bool
    *(int*)((char*)call + CM.offState) = 2;  // UnityEventCallState.RuntimeOnly
    *(bool*)((char*)args + CM.offBool) = true;
    return SafeCall(CM.dirty, click, nullptr, "a menu button's click");
}
static bool CoopRewire(Il2CppObject* go, Il2CppObject* marker) {
    Il2CppObject* btn = GetComponent(go, CM.btnType);
    return UAlive(btn) && CoopRewireEvent(RefAt(btn, CM.offOnClick), marker);
}
static bool CoopMake(int i) {
    CoopItem it = CoopItemOf(i);
    CoopThing& t = g_cm.t[i];
    t = CoopThing();
    t.made = true;
    if (!UAlive(g_cm.quit) || !UAlive(g_cm.canvas) || !UAlive(g_cm.slots) || !NurseryReady()) return false;
    void* texts = GetComponentsDeep(g_cm.quit, CM.textType);
    Il2CppObject* src = texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
    if (!UAlive(src)) return false;
    Il2CppObject* go = CoopClone(it.button ? (Il2CppObject*)g_cm.quit : CallObj0(H.mCompGameObject, src), CoopRect(g_nursery));
    if (!UAlive(go)) return false;
    t.go = go;
    texts = GetComponentsDeep(go, CM.textType);
    Il2CppObject* title = texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
    if (!UAlive(title) || !CoopFont(title, it.font)) return false;
    t.title = title;
    bool ok = true;
    if (it.button) {
        Il2CppObject* marker = il2cpp_object_new(CM.Go);
        void* na[1] = {il2cpp_string_new("H3Coop pressed")};
        if (!marker || !SafeCall(CM.goCtor, marker, na, "a menu button's click")) return false;
        t.press = marker;
        SetActive(marker, false);
        bool stay = false;
        void* pa[2] = {CoopRect(go), &stay};
        ok = SafeCall(g_mSetParent, CoopRect(marker), pa, "a menu button's click") && CoopRewire(go, marker);
        Il2CppObject* tr = CallObj0(H.mCompTransform, title);
        if (it.textH > 0) {  // two lines: the second is a copy of the first
            Il2CppObject* sub = CoopClone(CallObj0(H.mCompGameObject, title), CoopRect(go));
            void* sc = UAlive(sub) ? GetComponentsDeep(sub, CM.textType) : nullptr;
            t.sub = sc && il2cpp_array_length(sc) ? (Il2CppObject*)ArrayAt(sc, 0) : nullptr;
            ok = ok && t.sub && CoopFont(t.sub, it.subFont, it.row ? 516 : 258);
            if (it.row) ok = ok && CoopFont(title, it.font, 513) && CoopPut(tr, false, -it.w / 2 + 330, 0, 600, it.h - 16) && CoopPut(CoopRect(sub), false, it.w / 2 - 405, 0, 750, it.h - 16);
            else ok = ok && CoopPut(tr, false, 0, it.textY, it.w - 90, it.textH) && CoopPut(CoopRect(sub), false, 0, it.subY, it.w - 50, it.subH);
        } else ok = ok && CoopPut(tr, true, 0, 0, -24, -16);
    }
    if (CM.setName) {
        char name[32];
        snprintf(name, sizeof(name), "H3Coop %d", i);
        void* na[1] = {il2cpp_string_new(name)};
        SafeCall(CM.setName, go, na, "naming a menu button");
    }
    SetActive(go, false);
    // just before the slots: under the game's own questions "Quit?" and "Delete everything?"
    bool stay = false;
    void* pa[2] = {(Il2CppObject*)g_cm.canvas, &stay};
    ok = ok && SafeCall(g_mSetParent, CoopRect(go), pa, "placing a menu button") && CoopPut(CoopRect(go), false, it.x, it.y, it.w, it.h);
    if (!ok) return false;
    Il2CppObject* at = SafeInvoke(CM.getSib, CoopRect(g_cm.slots), nullptr, "placing a menu button");
    if (at) {
        int n = *(int*)((char*)at + 0x10);
        void* sa[1] = {&n};
        SafeCall(CM.setSib, CoopRect(go), sa, "placing a menu button");
    }
    return ok;
}

// ==== going on without picking a save (the joiner) ====
static const double kCoopReadSecs = 1.0;  // long enough to see "Connected"
static bool CoopCanEnter() { return CM.enterOk && !g_cm.enterBad && M_.role == MEET_JOIN && !M_.stopped && M_.say == MS_CONNECTED; }
static bool CoopWent() { return g_cm.went == g_meetSerial; }
static double CoopNewest(const std::string& dir, int depth = 0) {  // when something was last written in there
    double best = 0;
    DIR* d = depth > 3 ? nullptr : opendir(dir.c_str());
    if (!d) return 0;
    while (dirent* e = readdir(d)) {
        if (e->d_name[0] == '.') continue;
        std::string f = dir + "/" + e->d_name;
        struct stat st;
        if (stat(f.c_str(), &st)) continue;
        best = fmax(best, S_ISDIR(st.st_mode) ? CoopNewest(f, depth + 1) : (double)st.st_mtime);
    }
    closedir(d);
    return best;
}
// The save played last
static int CoopSlot(bool* fresh) {
    Il2CppObject* list = RefAt(g_cm.ctl, CM.offSlots);
    static size_t offItems = list ? FieldOff(il2cpp_object_get_class(list), "_items") : 0, offSize = list ? FieldOff(il2cpp_object_get_class(list), "_size") : 0;
    void* items = list && offItems && offSize ? (void*)RefAt(list, offItems) : nullptr;
    int n = items ? *(int*)((char*)list + offSize) : 0, best = -1, now = ProfileIndex();
    double when = -1;
    for (int i = 0; i < n && i < (int)il2cpp_array_length(items); i++) {
        Il2CppObject *b = (Il2CppObject*)ArrayAt(items, i), *at = nullptr;
        if (!UAlive(b) || *(bool*)((char*)b + CM.offNew)) continue;
        Il2CppObject** scope = ScopeSlot(i, &at);
        double t = scope && *scope ? CoopNewest(ManagedToUtf8(*(Il2CppString**)((char*)*scope + EA.offRoot))) : 0;
        if (t > when || (t == when && i == now)) best = i, when = t;
    }
    *fresh = best < 0;
    return best >= 0 ? best : now >= 0 && now < n ? now : 0;
}
static bool CoopEnter(double now) {
    bool fresh = false;
    int slot = CoopSlot(&fresh);
    void* a[1] = {&slot};
    g_cm.went = g_meetSerial;
    g_cm.wentAt = now;
    LOG("co-op menu: connected, so on to standing or seated, without a save to pick (slot %d lies underneath, %s)", slot + 1, fresh ? "a new one: there's no save yet" : "the one played last");
    if (SafeCall(CM.loadSlot, g_cm.ctl, a, "going on after joining")) return true;
    g_cm.enterBad = true;
    LOG("co-op menu: going on by itself didn't work: you pick a save yourself");
    return false;
}
// A run you left with "save and quit" is taken up by StartupOptions.Continue, before any friend, and struck off your save at once
static void CoopRunBack() {
    if (g_cm.run && g_cm.runOf && !RefAt(g_cm.runOf, CM.offRun)) {
        StoreRef(g_cm.runOf, (char*)(Il2CppObject*)g_cm.runOf + CM.offRun, g_cm.run);
        LOG("co-op menu: your own unfinished run is back in your save");
    }
    g_cm.run = nullptr, g_cm.runOf = nullptr;
    g_cm.runLooked = false;
}
// Whoever comes out of a level to a friend has said long ago whether they stand or sit
static void CoopQuick(Il2CppObject* options, bool there, double now) {
    if (!g_cm.quick || M_.role != MEET_JOIN || M_.stopped) return void(g_cm.quick = g_cm.quick && M_.role == MEET_JOIN && !M_.stopped);
    if (!there) return void(g_cm.quickAt = 0);
    if (!g_cm.quickAt) return void(g_cm.quickAt = now);
    if (now - g_cm.quickAt < 0.6 || M_.say != MS_CONNECTED) return;
    g_cm.quick = false, g_cm.quickAt = 0;
    void* l = CM.optionsType && CM.goOn && !TEST_SWITCH("QUICKGO_OFF") ? GetComponentsDeep(options, CM.optionsType) : nullptr;
    Il2CppObject* o = l && il2cpp_array_length(l) ? (Il2CppObject*)ArrayAt(l, 0) : nullptr;
    LOG("co-op menu: standing or seated as before, and on: %s", UAlive(o) && SafeCall(CM.goOn, o, nullptr, "going on to a friend") ? "yes" : "you press it yourself");
}
static void CoopRun(double now) {
    if (!CM.enterOk) return;
    Il2CppObject* options = RefAt(g_cm.ctl, CM.offOptions);
    bool there = UAlive(options) && GoActive(options);
    if (g_cm.wentAt && there) g_cm.wentAt = 0;
    if (g_cm.wentAt && now - g_cm.wentAt > 3) {
        g_cm.wentAt = 0, g_cm.enterBad = true;
        LOG("co-op menu: the screen for standing or seated didn't come: you pick a save yourself");
    }
    if (!there || M_.role != MEET_JOIN || M_.stopped) return CoopQuick(options, there, now), CoopRunBack();
    if (g_cm.runLooked) return CoopQuick(options, there, now);
    g_cm.runLooked = true;
    Il2CppObject* run = nullptr;
    void* a[1] = {&run};
    if (!BoxedTrue(SafeInvoke(CM.runThere, nullptr, a, "looking for an unfinished run")) || !run) return;
    Il2CppObject* comp = FindComp("InProgressRunSaveData");
    if (comp && !CM.offRun) CM.offRun = FieldOff(il2cpp_object_get_class(comp), "run");
    if (!comp || !CM.offRun || RefAt(comp, CM.offRun) != run) {
        LOG("co-op menu: your own unfinished run couldn't be put aside: the game will take it up first");
        return;
    }
    g_cm.runOf = comp, g_cm.run = run;
    StoreRef(comp, (char*)comp + CM.offRun, nullptr);
    LOG("co-op menu: your own unfinished run waits in your save while you play with your friend");
}

// ==== what it says ====
static std::string CoopCode(const std::string& c) { return c.size() == 6 ? c.substr(0, 3) + " " + c.substr(3) : c; }
struct CoopWords { std::string say, big, why, brief; };
// Names come from other people: nothing that TextMeshPro takes for an order, and not endlessly long
static std::string CoopPlain(const std::string& s, size_t most) {
    std::string r;
    for (unsigned char c : s)
        if (c >= 32 && c != 127 && c != '<' && c != '>') r += (char)c;
    if (r.size() > most) {
        while (most && ((unsigned char)r[most] & 0xc0) == 0x80) most--;  // not through the middle of a letter
        r.resize(most);
    }
    return r;
}
static std::string CoopInstead(std::string s, const char* what, const std::string& with) {
    for (size_t p = 0, n = strlen(what); (p = s.find(what, p)) != s.npos; p += with.size()) s.replace(p, n, with);
    return s;
}
// Why there's no list, or why this lobby isn't in it
static const char* CoopLobbyWhy(uint8_t say) {
    switch (say) {
        case LS_NOTYET: return TX("Public lobbies aren't open yet. Codes still work.");
        case LS_NONET: return TX("Can't reach the internet. Is your connection on?");
        case LS_WAIT: return TX("Too many tries. Please wait a minute.");
        case LS_FULLUP: return TX("Public lobbies are closed for now. Codes still work.");
    }
    return "";
}
static CoopWords CoopCodeWords();
static CoopWords CoopWordsNow() {
    if (g_out.why) {
        const std::string who = g_out.who.empty() ? TX("The host") : g_out.who;
        if (g_out.why == OUT_LOST) return {TF("The connection to {1} is lost.", {g_out.who.empty() ? TX("the host") : g_out.who}), TX("Connection Lost"), TX("You're back in singleplayer, with your own save. \"Back to Last Lobby\" takes you to them again."), TX("connection lost")};
        if (g_out.why == OUT_CLOSED) return {TF("{1} has closed the lobby.", {who}), TX("Lobby Closed"), TX("You're back in singleplayer, with your own save."), TX("lobby closed")};
        if (g_out.why == OUT_BANNED) return {TF("{1} has banned you.", {who}), TX("Banned"), TX("You're back in singleplayer, with your own save. You can't join this host any more."), TX("banned")};
        return {TF("{1} has kicked you.", {who}), TX("Kicked"), TX("You're back in singleplayer, with your own save."), TX("kicked")};
    }
    if (CoopOpen()) {
        const bool in = LobbyIsPublic();
        const std::string code = g_lm.showCode && M_.code.size() == 6 && !M_.token.empty() ? CoopCode(M_.code) : TX("Public Lobby");
        const char* wait = TX("Go back and load your save. Lobby settings are on your wrist, under Linked.");
        switch (M_.say) {
            case MS_WAITING: return {in ? TX("Your lobby is public. Anybody can join.") : TX("Making your lobby public..."), code, wait, TX("public lobby")};
            case MS_CONNECTING: return {TX("Somebody is joining."), code, wait, TX("connecting...")};
            case MS_HARD: return {TX("Somebody is joining. No connection yet."), code, wait, TX("still trying...")};
            case MS_CONNECTED: return {TX("Somebody is in your lobby."), g_lm.showCode ? code : TX("Connected"), TX("Go back and pick your save."), TX("connected")};
            case MS_LOST: return {TX("The connection was lost."), code, TX("They can rejoin."), TX("trying again...")};
        }
    }
    if (g_lm.byList && M_.role != MEET_HOST) {
        const std::string who = g_lm.host.empty() ? TX("the host") : g_lm.host;
        switch (M_.say) {
            case MS_NONE: case MS_ASKING: case MS_CONNECTING: return {g_lm.host.empty() ? TX("Joining this lobby.") : TF("Joining {1}'s lobby.", {g_lm.host}), TX("Connecting..."), TX("This can take a few seconds."), TX("connecting...")};
            case MS_HARD: return {g_lm.host.empty() ? TX("Can't reach this lobby yet.") : TF("Can't reach {1}'s lobby yet.", {g_lm.host}), TX("Still trying..."), TX("Taking too long? Press Stop and pick another one."), TX("still trying...")};
            case MS_BADCODE: return {TX("This lobby isn't open any more."), TX("Closed"), TX("Pick another one from the list."), TX("lobby closed")};
            case MS_FULL: return {TX("This lobby is full, or you were kicked."), TX("Full"), TX("Pick another one from the list."), TX("full")};
            case MS_GONE:
                if (!M_.stopped) return {TF("{1} isn't there right now.", {who}), TX("Waiting..."), TX("You'll rejoin if they come back. Or press Stop and pick another one."), TX("host is gone")};
                return {TX("This lobby isn't there any more."), TX("Closed"), TX("Pick another one from the list."), TX("host is gone")};
        }
        CoopWords w = CoopCodeWords();
        if (!g_lm.host.empty())
            for (std::string* s : {&w.say, &w.why}) *s = CoopInstead(CoopInstead(*s, "The host", who), "the host", who);  // by name: a stranger, maybe
        return w;
    }
    CoopWords w = CoopCodeWords();
    if (g_lm.open && M_.role == MEET_HOST && !M_.stopped && *CoopLobbyWhy(g_lobbySay)) w.why = TF("{1} Your lobby is private for now.", {CoopLobbyWhy(g_lobbySay)});
    return w;
}
static CoopWords CoopCodeWords() {
    const bool host = M_.role == MEET_HOST;
    const std::string code = CoopCode(M_.code);
    switch (M_.say) {
        case MS_ASKING: return {TX("Getting a code..."), "", "", TX("getting a code")};
        case MS_WAITING: return {TX("Share this code:"), code, M_.open > 3600 ? TX("Go back and load your save. The code stays on your wrist menu too.")
                                                                                    : TX("Go back and load your save. The code is good for 10 minutes, then there's a new one, here and on your wrist menu."), "code " + code};
        case MS_CONNECTING:
            if (host) {  // somebody took the seat and went away again
                bool trying = false;
                double last = M_.apart;
                for (auto& s : M_.s)
                    if (!s.secret.empty()) trying |= s.link != nullptr, last = fmax(last, s.again);
                if (!trying && NowSec() - last > 60)
                    return {TX("They aren't there right now."), code, TX("Anybody with this code can still join."), TX("waiting for them")};
            }
            return host ? CoopWords{TX("Somebody is joining."), TX("Connecting..."), TX("This can take a few seconds."), TX("connecting...")}
                        : CoopWords{TX("Looking for the lobby."), TX("Connecting..."), TX("This can take a few seconds."), TX("connecting...")};
        case MS_HARD:
            return {TX("No direct connection yet."), TX("Still trying..."),
                    TX("If it keeps failing, try another Wi-Fi or a phone's hotspot."), TX("still trying...")};
        case MS_CONNECTED:
            if (CoopCanEnter())
                return CoopWent() ? CoopWords{TX("You're in the lobby."), TX("Connected"), TX("You play in the host's save. Yours isn't changed."), TX("connected")}
                                  : CoopWords{TX("You're in the lobby."), TX("Connected"), TX("You play in the host's save. Yours isn't changed. If they aren't in yet, you'll meet in the Hub."), TX("connected")};
            return host ? CoopWords{TX("You're host."), TX("Connected"), TX("Go back and pick your save."), TX("connected")}
                        : CoopWords{TX("You're in the lobby."), TX("Connected"), TX("Once the host is in their save, go back and pick any of yours. You'll play in theirs."), TX("connected")};
        case MS_LOST: return {host ? TX("The connection was lost.") : TX("The connection to the host was lost."), TX("Trying again..."), TX("This can take a moment."), TX("trying again...")};
        case MS_BADCODE: return {TX("There's no lobby with this code."), TX("Wrong code"), TX("Check it with the host. It's on their wrist menu."), TX("wrong code")};
        case MS_FULL: return {TX("This lobby is full."), TX("Full"), TX("Ask the host to make room, then try again."), TX("full")};
        case MS_VERSION:
            return {TX("Your versions don't match."), TX("Other version"), TF("The host has H3-Linked {1}, you have {2}. Everybody needs the newest.", {M_.theirs.empty() ? "?" : M_.theirs, H3COOP_VERSION}), TX("other version")};
        case MS_TRIES: {
            int m = (int)ceil(fmax(0, M_.waitUntil - NowSec()) / 60);
            return {TX("Too many tries."), TX("A short break"), m > 1 ? TF("Try again in {1} minutes.", {std::to_string(m)}) : TX("Try again in 1 minute."), TX("a short break")};
        }
        case MS_GONE:
            if (!M_.stopped && !M_.everUp && !M_.back)
                return {TX("The lobby isn't answering right now."), TX("Waiting..."), TX("You'll join when the host is back. New code? Press Stop, then Join."), TX("waiting for them")};
            if (!M_.stopped) return {TX("The host's lobby isn't there right now."), TX("Waiting..."), TX("You'll rejoin when they're back."), TX("host is gone")};
            return {TX("This lobby isn't there any more."), TX("Lobby closed"), TX("Ask the host for a new code."), TX("host is gone")};
        case MS_OLDCODE: return {TX("Nobody came for a long time."), TX("Code too old"), TX("Try again for a new code."), TX("code too old")};
        case MS_NOTHERE: return {TX("This doesn't work in your game."), TX("Not possible"), TX("Please send us your log."), TX("not possible")};
        case MS_NONET: return {TX("Can't reach the internet."), TX("Still trying..."), TX("Is your connection on?"), TX("no internet")};
        case MS_SERVER: return {TX("The meeting point has a problem."), M_.stopped ? TX("Not now") : TX("Still trying..."), TX("It's not you. Try again a little later."), TX("not now")};
        case MS_AWAY:
            if (M_.banned) return {TX("The host has banned you."), TX("Banned"), TX("You can't join this host any more."), TX("banned")};
            return {TX("The host has kicked you."), TX("Kicked"), PieceOn("KICKBACK_OFF") ? TX("You're back in singleplayer, with your own save.") : TX("You can't come back into this one."), TX("kicked")};
        case MS_NODETOUR: return {TX("Public lobbies aren't possible right now."), TX("Not now"), TX("Codes still work."), TX("not now")};
    }
    return {"", "", "", ""};
}
// Buttons side by side: two in the middle, three where the save slots are, four a little narrower
static float CoopAside(int n, int k) { return n == 2 ? -215.f + 430 * k : n == 3 ? -414.f + 414 * k : n == 4 ? -547.5f + 365 * k : n == 5 ? -584.f + 292 * k : 0; }
static void CoopLayOut() {
    int on[5], n = 0;
    on[n++] = CB_HOST, on[n++] = CB_JOIN;
    if (FriendsThere()) on[n++] = CB_PALS;
    if (CoopLobbies()) on[n++] = CB_LIST;
    if (MeetCanReturn() != MEET_NOBODY) on[n++] = CB_FRIEND;
    uint32_t now = 1;
    for (int k = 0; k < n; k++) now |= 2u << (on[k] == CB_LIST ? 0 : on[k] == CB_FRIEND ? 1 : on[k] == CB_PALS ? 3 : 2);
    if (now == g_cm.choices) return;
    g_cm.choices = now;
    for (int k = 0; k < n; k++) {
        CoopItem it = CoopItemOf(on[k]);
        CoopThing& t = g_cm.t[on[k]];
        if (!UAlive(t.go) || !UAlive(t.title) || !UAlive(t.sub)) continue;
        const float w = n == 5 ? 276 : n == 4 ? 345 : it.w;
        CoopPut(CoopRect(t.go), false, CoopAside(n, k), it.y, w, it.h);
        CoopPut(CallObj0(H.mCompTransform, t.title), false, 0, it.textY, w - (n == 5 ? 40 : 90), it.textH);
        CoopPut(CallObj0(H.mCompTransform, t.sub), false, 0, it.subY - (n > 3 ? 14 : 0), w - 50, it.subH);  // narrow: some titles take two lines
    }
}
static bool CoopWant(int i, bool friends);
static void CoopStatusLayOut() {
    int on[4], n = 0;
    uint32_t now = 1;
    for (int i : {CB_AGAIN, CB_SWITCH, CB_CODE, CB_STOP})
        if (CoopWant(i, false)) now |= 2u << (i == CB_AGAIN ? 0 : i == CB_SWITCH ? 1 : i == CB_CODE ? 2 : 3), on[n++] = i;
    if (now == g_cm.stands) return;
    g_cm.stands = now;
    for (int k = 0; k < n; k++) {
        CoopItem it = CoopItemOf(on[k]);
        if (UAlive(g_cm.t[on[k]].go)) CoopPut(CoopRect(g_cm.t[on[k]].go), false, n == 3 ? -430.f + 430 * k : CoopAside(n, k), it.y, n == 4 ? 345 : it.w, it.h);
    }
}

// ==== the list ====
static void CoopAskList(int page, bool last = false) {
    g_lm.page = page < 0 ? 0 : page, g_lm.off = 0, g_lm.last = last;
    g_lm.rows.clear();
    g_lm.waits = true, g_lm.silent = false;
    g_lm.askedAt = NowSec();
    LobbyAsk(g_lm.find, g_lm.page);
}
static void CoopListFrame(double now) {  // the answer is taken over once: what's pressed is what stood there
    if (!g_lm.waits || now - g_lm.askedAt < 0.1) return;
    if (g_lobbySay == LS_ASKING) {
        if (now - g_lm.askedAt > 20) g_lm.waits = false, g_lm.silent = true;
        return;
    }
    g_lm.waits = false;
    if (g_lobbySay != LS_HERE) return;
    g_lm.rows = g_lobbyRows;
    if (g_lm.last && !g_lm.rows.empty()) g_lm.off = ((int)g_lm.rows.size() - 1) / kCoopRows * kCoopRows;
}
static bool CoopFits(const LobbyRow& r) { return r.fits && r.in < r.most && !r.id.empty(); }
static const LobbyRow* CoopRowAt(int k) { return !g_lm.waits && k + g_lm.off < (int)g_lm.rows.size() ? &g_lm.rows[k + g_lm.off] : nullptr; }
static bool CoopMore(int by) {
    if (g_lm.waits) return false;
    return by < 0 ? g_lm.off > 0 || g_lm.page > 0 : g_lm.off + kCoopRows < (int)g_lm.rows.size() || (g_lobbyMore && g_lobbySay == LS_HERE);
}
static void CoopTurn(int by) {
    if (!CoopMore(by)) return;
    g_lm.no = std::max(1, g_lm.no + by);
    if (by > 0 && g_lm.off + kCoopRows < (int)g_lm.rows.size()) g_lm.off += kCoopRows;
    else if (by < 0 && g_lm.off > 0) g_lm.off = std::max(0, g_lm.off - kCoopRows);
    else CoopAskList(g_lm.page + by, by < 0);
}
static std::string CoopListNote() {
    if (g_lm.waits) return TX("Looking for lobbies...");
    if (g_lm.silent) return CoopLobbyWhy(LS_NONET);
    if (g_lobbySay == LS_HERE) return g_lm.find.empty() ? g_lm.page ? TX("There are no more lobbies.") : TX("No public lobbies right now. Be the first: Back, then Host.") : TX("No public lobby with this name.");
    return *CoopLobbyWhy(g_lobbySay) ? CoopLobbyWhy(g_lobbySay) : TX("Public lobbies are switched off here.");
}
static void CoopRowWords(const LobbyRow& r, std::string* left, std::string* right) {
    const std::string name = CoopPlain(r.name), place = TextPlace(CoopPlain(r.place, 40));
    *left = TF("{1}'s lobby", {name.empty() ? TX("Somebody") : name});
    *right = place.empty() ? "" : place + "     ";
    if (!r.fits) *right += r.version.empty() ? TX("Other version") : TF("Other version: {1}", {CoopPlain(r.version, 12)});
    else if (r.in >= r.most) *right += TF("{1} of {2}     Full", {std::to_string(r.in), std::to_string(r.most)});
    else *right += TF(r.storage ? "{1} of {2}     Open resources" : "{1} of {2}     Resources kept", {std::to_string(r.in), std::to_string(r.most)});
}
static void CoopLive(int i, bool on) {  // greyed out as the game does it
    CoopThing& t = g_cm.t[i];
    if (t.dead == !on) return;
    t.dead = !on;
    Il2CppObject* b = CM.setLive && UAlive(t.go) ? GetComponent(t.go, CM.btnType) : nullptr;
    void* a[1] = {&on};
    if (UAlive(b)) SafeCall(CM.setLive, b, a, "greying out a menu button");
}
static void CoopPagesAt(bool middle) {  // < Page 1 >: left of Search and Refresh, or in the middle where there's nothing beside them
    if (g_cm.pagesMiddle == middle) return;
    g_cm.pagesMiddle = middle;
    for (int i : {CB_PREV, CB_PAGE, CB_NEXT}) {
        const CoopItem it = CoopItemOf(i);
        if (UAlive(g_cm.t[i].go)) CoopPut(CoopRect(g_cm.t[i].go), false, it.x + (middle ? 480 : 0), it.y, it.w, it.h);
    }
}
static void CoopWrite() {
    auto put = [](int i, const std::string& a, const std::string& b = "") {
        CoopThing& t = g_cm.t[i];
        if (!t.made || !t.go) return;
        CoopText(t.title, t.text, a);
        if (t.sub) CoopText(t.sub, t.subText, b.empty() ? " " : b);
    };
    CoopWords w = CoopWordsNow();
    put(CB_MAIN, g_cm.page != CP_CLOSED ? TX("Back") : TX("Linked"));
    if (g_cm.page == CP_CHOOSE) {
        put(CB_HOST, TX("Host"), TX("Up to three others can join you.\n\nYou all play in your save."));
        put(CB_JOIN, TX("Join"), TX("Type in a lobby's code.\n\nYou play in the host's save. Yours isn't changed."));
        put(CB_FRIEND, TX("Back to Last Lobby"), MeetCanReturn() == MEET_HOST ? TX("Host it again, with the same code.") : TX("Rejoin without typing the code."));
        put(CB_LIST, TX("Public Lobbies"), TX("Lobbies anybody can join.\n\nThey see your account's name."));
        put(CB_PALS, TX("Friends"), TX("Ask for an invite, or join who invites you.\n\nNo code needed."));
        CoopLayOut();
    } else if (g_cm.page == CP_PALS) {
        FriendsLook();
        CoopPagesAt(true);
        if (g_palsOff >= FriendsCount()) g_palsOff = 0;
        put(CB_HEAD, FriendsHead());
        for (int k = 0; k < kCoopRows && k + g_palsOff < FriendsCount(); k++) {
            std::string a, b;
            const bool live = FriendRow(k + g_palsOff, &a, &b);
            put(CB_ROW0 + k, a, b);
            CoopLive(CB_ROW0 + k, live);
        }
        put(CB_NONE, TX("No friends yet. Play with somebody, press their name on your wrist, under Linked, then Add Friend."));
        put(CB_PREV, "<"), put(CB_NEXT, ">");
        put(CB_PAGE, TF("Page {1}", {std::to_string(g_palsOff / kCoopRows + 1)}));
    } else if (g_cm.page == CP_KIND) {
        put(CB_PRIVATE, TX("Private"), TX("Only players with your code can join."));
        put(CB_PUBLIC, TX("Public"), TX("Anybody can join. The list shows your account's name.\n\nYou can change this on your wrist."));
        put(CB_MOST, TF("Max Players: {1}", {std::to_string(MostMine())}));
    } else if (g_cm.page == CP_LIST) {
        CoopPagesAt(false);
        put(CB_HEAD, g_lm.find.empty() ? TX("Public Lobbies") : TF("Public Lobbies with \"{1}\"", {g_lm.find}));
        for (int k = 0; k < kCoopRows; k++)
            if (const LobbyRow* r = CoopRowAt(k)) {
                std::string a, b;
                CoopRowWords(*r, &a, &b);
                put(CB_ROW0 + k, a, b);
                CoopLive(CB_ROW0 + k, CoopFits(*r));
            }
        put(CB_NONE, CoopListNote());
        put(CB_PREV, "<"), put(CB_NEXT, ">");
        put(CB_PAGE, TF("Page {1}", {std::to_string(g_lm.no)}));
        put(CB_FIND, g_lm.find.empty() ? TX("Search") : TX("Show All"));
        put(CB_FRESH, TX("Refresh"));
    } else if (g_cm.page == CP_FIND) {
        put(CB_TYPED, g_lm.find + "_");
        put(CB_HINT, TX("Whose lobby? Part of the name is enough."));
        for (int k = 0; k < 32; k++) put(CB_KEY0 + k, std::string(1, kCodeLetters[k]));
        for (int k = 0; k < 6; k++) put(CB_MORE0 + k, kMoreLetters[k] == ' ' ? TX("Space") : std::string(1, kMoreLetters[k]));
        for (int k = 0; k < 4; k++) CoopLive(CB_MORE0 + k, true);
        put(CB_DELETE, TX("Delete"));
        put(CB_GO, TX("Search"));
    } else if (g_cm.page == CP_TYPE) {
        std::string s;
        for (size_t i = 0; i < 6; i++) s += std::string(i == 3 ? "  " : i ? " " : "") + (i < g_cm.typed.size() ? g_cm.typed[i] : '_');
        put(CB_TYPED, s);
        put(CB_HINT, g_cm.typed.size() == 6 ? TX("Now press Join.") : TX("The lobby's code. 0 and 1 are always numbers."));
        for (int k = 0; k < 32; k++) put(CB_KEY0 + k, std::string(1, kCodeLetters[k]));
        for (int k = 0; k < 4; k++) put(CB_MORE0 + k, std::string(1, kMoreLetters[k])), CoopLive(CB_MORE0 + k, false);  // no code has them
        put(CB_DELETE, TX("Delete"));
        put(CB_GO, TX("Join"));
    } else if (g_cm.page == CP_STATUS) {
        put(CB_SAY, w.say);
        put(CB_BIG, w.big.empty() ? " " : w.big);
        put(CB_WHY, w.why.empty() ? " " : w.why);
        put(CB_AGAIN, M_.stopped ? TX("Try Again") : TX("Go On"));
        put(CB_STOP, M_.stopped || g_out.why ? TX("OK") : TX("Stop"));
        put(CB_SWITCH, LobbyIsPublic() ? TX("Make It Private") : LobbyWantsPublic() ? TX("Keep It Private") : TX("Make It Public"));
        put(CB_CODE, g_lm.showCode ? TX("Hide the Code") : TX("Show the Code"));
        CoopStatusLayOut();
    }
}

// ==== another page: the menu gets very small, and comes back with the new one on it ====
enum : uint8_t { CA_NONE, CA_SMALLER, CA_SMALL, CA_LARGER };
static const double kCoopAnimSecs = 0.2;
static const float kCoopSmall = 0.01f;
static bool CoopFull(Vec3* full) {  // the menu's right size, as the game remembers it
    if (!CM.offScale || !CM.getScale || !UAlive(g_cm.ctl)) return false;
    *full = *(Vec3*)((char*)(Il2CppObject*)g_cm.ctl + CM.offScale);
    return isfinite(full->x + full->y + full->z) && fabsf(full->x) > 1e-7f && fabsf(full->y) > 1e-7f && fabsf(full->z) > 1e-7f;
}
static bool CoopAtSize(float k, const Vec3& full) {
    if (!UAlive(g_cm.canvas)) return false;
    Vec3 is = ((Vec3 (*)(Il2CppObject*, const MethodInfo*))MethodPtr(CM.getScale))(g_cm.canvas, CM.getScale);
    return fabsf(is.x - full.x * k) <= fabsf(full.x) * 0.002f;
}
static void CoopSize(float k, const Vec3& full) {
    Vec3 v = k == 1 ? full : Vec3{full.x * k, full.y * k, full.z * k};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(g_cm.canvas, v, U.mSetLocalScale);
    g_cm.shown = k;
}
static void CoopAnimEnd() {  // whatever happened: never leave the menu small, unless the game itself is at it
    Vec3 full;
    if (g_cm.anim && CoopFull(&full) && CoopAtSize(g_cm.shown, full)) CoopSize(1, full);
    if (g_cm.anim == CA_SMALLER) g_cm.page = g_cm.next;
    g_cm.anim = CA_NONE;
}
static void CoopPage(uint8_t p) {
    static const bool off = TEST_SWITCH("COOPANIM_OFF");
    Vec3 full;
    if (p == g_cm.page) return;
    float k = g_cm.anim ? g_cm.shown : 1;
    if (off || !CoopFull(&full) || !CoopAtSize(k, full)) {
        g_cm.anim = CA_NONE;
        g_cm.page = p;
        return;
    }
    g_cm.next = p;
    g_cm.anim = CA_SMALLER;
    g_cm.animAt = NowSec() - (1 - sqrt(k)) * kCoopAnimSecs;  // still growing: from where it is
}
// ready: everything of the new page is there
static void CoopAnim(double now, bool ready) {
    if (!g_cm.anim) return;
    Vec3 full;
    if (!CoopFull(&full) || !CoopAtSize(g_cm.shown, full)) {  // the game is at it, or the menu is gone
        if (g_cm.anim == CA_SMALLER) g_cm.page = g_cm.next;
        g_cm.anim = CA_NONE;
        return;
    }
    double left = fmax(0, 1 - fmax(0, now - g_cm.animAt) / kCoopAnimSecs);
    if (g_cm.anim == CA_SMALLER) {
        CoopSize(fmaxf(kCoopSmall, (float)(left * left)), full);
        if (left <= 0) g_cm.page = g_cm.next, g_cm.anim = CA_SMALL;
    } else if (g_cm.anim == CA_SMALL) {
        if (ready) g_cm.anim = CA_LARGER, g_cm.animAt = now;
    } else {
        CoopSize(left <= 0 ? 1 : fmaxf(kCoopSmall, (float)(1 - left * left)), full);
        if (left <= 0) g_cm.anim = CA_NONE;
    }
}

// ==== pressing ====
static void CoopHost() {
    g_lm.byList = g_lm.showCode = false;
    MeetGo(MEET_HOST, "", false);
    if (CoopLobbies()) LobbyPublic(g_lm.open);
    CoopPage(CP_STATUS);
}
static void CoopList() { g_lm.no = 1, CoopAskList(0), CoopPage(CP_LIST); }
static void CoopPressed(int i) {
    const char key = i >= CB_KEY0 && i < CB_KEYEND ? kCodeLetters[i - CB_KEY0] : i >= CB_MORE0 && i < CB_MOREEND ? kMoreLetters[i - CB_MORE0] : 0;
    if (key && g_cm.page == CP_FIND) {
        if (g_lm.find.size() < 20) g_lm.find += key;
        return;
    }
    if (g_cm.page == CP_PALS && i >= CB_ROW0 && i < CB_ROWEND) return FriendRowGo(i - CB_ROW0 + g_palsOff);
    if (g_cm.page == CP_PALS && (i == CB_PREV || i == CB_NEXT)) return void(g_palsOff = std::max(0, g_palsOff + (i == CB_NEXT ? kCoopRows : -kCoopRows)));
    if (i >= CB_ROW0 && i < CB_ROWEND) {
        const LobbyRow* r = CoopRowAt(i - CB_ROW0);
        if (!r || !CoopFits(*r)) return;
        g_lm.byList = true, g_lm.host = CoopPlain(r->name);
        LOG("co-op menu: joining a public lobby from the list");
        LobbyJoin(std::string(r->id));
        return CoopPage(CP_STATUS);
    }
    if (key) {
        if (g_cm.typed.size() < 6 && strchr(kCodeLetters, key)) g_cm.typed += key;
        return;
    }
    if (g_out.why && g_cm.page == CP_STATUS && (i == CB_STOP || i == CB_MAIN)) {  // read: on with your own save
        g_out = {}, g_lm.byList = g_lm.open = g_lm.showCode = false;
        if (M_.role != MEET_NOBODY) MeetDismiss();
        return CoopPage(CP_CLOSED);
    }
    switch (i) {
        case CB_MAIN:
            if (g_cm.page == CP_CLOSED) CoopPage(M_.role ? CP_STATUS : CP_CHOOSE);
            else CoopPage(g_cm.page == CP_FIND ? CP_LIST : g_cm.page & (CP_TYPE | CP_KIND | CP_LIST | CP_PALS) ? CP_CHOOSE : CP_CLOSED);
            break;
        case CB_HOST: g_lm.open = false, CoopLobbies() ? CoopPage(CP_KIND) : CoopHost(); break;
        case CB_PRIVATE: g_lm.open = false, CoopHost(); break;
        case CB_PUBLIC: g_lm.open = true, CoopHost(); break;
        case CB_MOST: MostNext(); break;
        case CB_PALS: g_palsOff = 0, CoopPage(CP_PALS); break;
        case CB_LIST: g_lm.find.clear(), CoopList(); break;
        case CB_PREV: CoopTurn(-1); break;
        case CB_NEXT: CoopTurn(1); break;
        case CB_FRESH: g_lm.no = 1, CoopAskList(0); break;
        case CB_FIND:
            if (g_lm.find.empty()) CoopPage(CP_FIND);
            else g_lm.find.clear(), g_lm.no = 1, CoopAskList(0);
            break;
        case CB_SWITCH: g_lm.open = !CoopOpen(), g_lm.showCode = false, LobbyPublic(g_lm.open); break;
        case CB_CODE: g_lm.showCode = !g_lm.showCode; break;
        case CB_JOIN: g_cm.typed.clear(), CoopPage(CP_TYPE); break;
        case CB_FRIEND:
            if (uint8_t r = MeetCanReturn()) {
                g_lm.byList = g_lm.open = g_lm.showCode = false;
                MeetGo(r, "", true);
                if (r == MEET_HOST && CoopLobbies()) LobbyPublic(false);  // private is what every lobby starts with, one from before too
                CoopPage(CP_STATUS);
            }
            break;
        case CB_DELETE:
            if (std::string& s = g_cm.page == CP_FIND ? g_lm.find : g_cm.typed; !s.empty()) s.pop_back();
            break;
        case CB_GO:
            if (g_cm.page == CP_FIND) CoopList();
            else if (g_cm.typed.size() == 6) g_lm.byList = false, MeetGo(MEET_JOIN, g_cm.typed, false), CoopPage(CP_STATUS);
            break;
        case CB_AGAIN:
            if (!M_.stopped) {  // they came back from the next screen, and want to go there again
                if (CoopCanEnter()) CoopEnter(NowSec());
            } else if (M_.role == MEET_HOST) CoopHost();
            else if (g_lm.byList) MeetDismiss(), g_lm.byList = false, CoopList();  // another one: this one's id may be old
            else if (M_.say == MS_BADCODE || M_.say == MS_FULL || M_.say == MS_GONE) MeetDismiss(), g_cm.typed.clear(), CoopPage(CP_TYPE);  // another code
            else MeetGo(MEET_JOIN, std::string(M_.code), false);
            break;
        case CB_STOP: {
            const bool list = g_lm.byList;
            g_lm.byList = g_lm.open = g_lm.showCode = false;
            M_.stopped ? MeetDismiss() : MeetLeave();
            list ? CoopList() : CoopPage(CP_CHOOSE);
            break;
        }
    }
}
static bool CoopWant(int i, bool friends) {
    if (!(CoopItemOf(i).pages & g_cm.page)) return false;
    if (i == CB_FRIEND) return friends;
    if (i == CB_LIST) return CoopLobbies();
    if (i == CB_PALS) return FriendsThere();
    if (g_cm.page == CP_PALS) {
        const int n = FriendsCount();
        if (i >= CB_ROW0 && i < CB_ROWEND) return i - CB_ROW0 + g_palsOff < n;
        if (i == CB_NONE) return !n;
        if (i == CB_PREV) return g_palsOff > 0;
        if (i == CB_NEXT) return g_palsOff + kCoopRows < n;
        if (i == CB_PAGE) return n > kCoopRows;
        return true;
    }
    if (i == CB_MOST) return MostThere();
    if (i >= CB_ROW0 && i < CB_ROWEND) return CoopRowAt(i - CB_ROW0) != nullptr;
    if (i == CB_NONE) return !CoopRowAt(0);
    if (i == CB_PREV) return CoopMore(-1);
    if (i == CB_NEXT) return CoopMore(1);
    if (i == CB_PAGE) return CoopMore(-1) || CoopMore(1);
    if (i == CB_SWITCH) return CoopLobbies() && M_.role == MEET_HOST && !M_.stopped;
    if (i == CB_CODE) return CoopOpen() && !M_.stopped;
    if (i == CB_AGAIN && g_out.why) return false;
    if (i == CB_AGAIN) return M_.stopped || (CoopCanEnter() && CoopWent());
    return true;
}
static void CoopMenuGone() {
    CoopAnimEnd();
    CoopRunBack();
    g_cm.upAt = g_cm.wentAt = 0;
    for (auto& t : g_cm.t) {
        t.go = nullptr, t.title = nullptr, t.sub = nullptr, t.press = nullptr;  // first: a Pin copied over would keep its handle
        t = CoopThing();
    }
    g_cm.ctl = nullptr, g_cm.canvas = nullptr, g_cm.slots = nullptr, g_cm.quit = nullptr;
    g_cm.made = 0;
    g_cm.page = CP_CLOSED;
    g_cm.hid = g_lm.showCode = g_lm.waits = false;
    g_cm.stands = g_cm.choices = 0, g_cm.pagesMiddle = false;
}
static void CoopMenuFrame(bool menu, double now) {
    if (!menu || g_cm.bad) {
        if (g_cm.ctl) CoopMenuGone();
        return;
    }
    if (!CoopMenuReady()) return;
    if (g_cm.ctl && (!UAlive(g_cm.ctl) || !UAlive(g_cm.canvas) || !UAlive(g_cm.slots) || !UAlive(g_cm.quit))) CoopMenuGone();
    if (!g_cm.ctl) {
        if (now - g_cm.lookAt < 0.3) return;
        g_cm.lookAt = now;
        auto all = AllOf(CM.ctlType);
        if (all.empty() || !UAlive(all[0])) return;
        Il2CppObject* list = RefAt(all[0], CM.offSlots);
        static size_t offItems = list ? FieldOff(il2cpp_object_get_class(list), "_items") : 0;
        void* items = list && offItems ? (void*)RefAt(list, offItems) : nullptr;
        Il2CppObject* slot = items && il2cpp_array_length(items) ? (Il2CppObject*)ArrayAt(items, 0) : nullptr;
        Il2CppObject* row = UAlive(slot) ? CallObj0(H.mGetParent, CallObj0(H.mCompTransform, slot)) : nullptr;
        Il2CppObject* canvas = CallObj0(H.mCompTransform, all[0]);
        if (!UAlive(row) || !UAlive(canvas) || row == canvas || !UAlive(RefAt(all[0], CM.offQuit))) {
            g_cm.bad = true;
            LOG("co-op menu: the main menu isn't built as expected; left as it is");
            return;
        }
        g_cm.ctl = all[0];
        g_cm.canvas = canvas;
        g_cm.slots = CallObj0(H.mCompGameObject, row);
        g_cm.quit = RefAt(all[0], CM.offQuit);
    }
    for (int n = 0; n < 2 && g_cm.made < CB_COUNT; n++) {  // two a frame: no long one
        int i = g_cm.made++;
        if (CoopMake(i)) {
            if (g_cm.made == CB_COUNT) LOG("co-op menu: there, %d parts", CB_COUNT);
            continue;
        }
        LOG("co-op menu: part %d couldn't be made; the menu stays as the game made it", i);
        for (auto& t : g_cm.t)
            if (UAlive(t.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(t.go, H.mDestroyImmediate);
        if (g_cm.hid && UAlive(g_cm.slots)) SetActive(g_cm.slots, true);
        CoopMenuGone();
        g_cm.bad = true;
        return;
    }
    for (int i = 0; i < CB_COUNT; i++) {  // one press a frame
        CoopThing& t = g_cm.t[i];
        if (!t.on || !t.press || !UAlive(t.press) || !GoActive(t.press)) continue;
        SetActive(t.press, false);
        if (t.dead) continue;
        if (g_cm.anim == CA_SMALLER || g_cm.anim == CA_SMALL) continue;  // that page is on its way out
        CoopPressed(i);
        break;
    }
    if (g_cm.anim == CA_SMALLER) CoopAnim(now, false);
    if (g_cm.anim == CA_SMALLER) return;  // it leaves as it was: nothing on it changes any more
    if (g_out.why && g_cm.page != CP_STATUS) CoopPage(CP_STATUS);  // you were kicked: said here until you press OK
    if (g_cm.made == CB_COUNT && !g_cm.anim && FriendJoinGo()) CoopPage(CP_STATUS);  // 170: on your way to a friend
    CoopRun(now);
    if (g_cm.page != CP_STATUS || !CoopOpen()) g_lm.showCode = false;  // never still there when you come back to it
    CoopListFrame(now);
    bool friends = MeetCanReturn() != MEET_NOBODY;
    CoopWrite();
    bool ready = true;
    for (int i = 0, shown = 0; i < CB_COUNT; i++) {
        CoopThing& t = g_cm.t[i];
        if (!t.go || !UAlive(t.go)) continue;
        bool want = CoopWant(i, friends);
        if (want == t.on) continue;
        if (want && ++shown > 8) {  // eight a frame: the keypad in five frames, not one long one
            ready = false;
            continue;
        }
        t.on = want;
        if (t.press && UAlive(t.press)) SetActive(t.press, false);
        SetActive(t.go, want);
    }
    bool hide = g_cm.page != CP_CLOSED;
    if (hide != g_cm.hid) {
        g_cm.hid = hide;
        SetActive(g_cm.slots, !hide);
    }
    CoopAnim(now, ready);
    // Connected, and it's on the page: on by itself, once
    Il2CppObject *ask = RefAt(g_cm.ctl, CM.offQuitAsk), *wipe = RefAt(g_cm.ctl, CM.offWipeAsk);
    Vec3 full;
    if (g_cm.page != CP_STATUS || !CoopCanEnter() || CoopWent() || g_cm.anim || (UAlive(ask) && GoActive(ask)) || (UAlive(wipe) && GoActive(wipe)) ||
        !GoActive(CallObj0(H.mCompGameObject, g_cm.canvas)) || (CoopFull(&full) && !CoopAtSize(1, full)))
        g_cm.upAt = 0;
    else if (!g_cm.upAt) g_cm.upAt = now;
    else if (now - g_cm.upAt >= kCoopReadSecs) CoopEnter(now);
}
