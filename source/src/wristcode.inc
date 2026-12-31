// wristcode.inc: the code for your friend, and how it stands, on your wrist: in front of the game's version, in the same text
// The game writes that text anew in every frame the menu is open: anything written into it is gone in the next frame
struct WristBounds { Vec3 middle, half; };
struct WristColor { float r, g, b, a; };
static struct {
    bool tried = false, ok = false;
    Il2CppObject *type = nullptr, *textType = nullptr;
    size_t offLabel = 0, offOpen = 0, offHand = 0, offChars = 0, offLines = 0;
    const MethodInfo *getText = nullptr, *setText = nullptr, *wrap = nullptr, *setWrap = nullptr, *over = nullptr, *setOver = nullptr, *autoSize = nullptr,
                     *setAuto = nullptr, *color = nullptr, *setColor = nullptr;
    const MethodInfo *info = nullptr, *bounds = nullptr, *font = nullptr, *inScene = nullptr, *renderer = nullptr, *cull = nullptr;  // for the log only
} WRC;
static bool WristCodeReady() {
    if (WRC.tried) return WRC.ok;
    WRC.tried = true;
    if (TEST_SWITCH("WRISTCODE_OFF")) {
        LOG("the code on your wrist: off (WRISTCODE_OFF)");
        return false;
    }
    Il2CppClass* K = FindClass("Footlong", "WristMenuManager");
    Il2CppClass* Tmp = FindClass("TMPro", "TMP_Text");
    Il2CppClass* Info = FindClass("TMPro", "TMP_TextInfo");
    WRC.type = TypeObj(K), WRC.textType = TypeObj(Tmp);
    if (K) WRC.offLabel = FieldOff(K, "_versionLabel"), WRC.offOpen = FieldOff(K, "open"), WRC.offHand = FieldOff(K, "menuHand");
    WRC.getText = FindMethod(Tmp, "get_text", 0), WRC.setText = FindMethod(Tmp, "set_text", 1);
    WRC.wrap = FindMethod(Tmp, "get_textWrappingMode", 0), WRC.setWrap = FindMethod(Tmp, "set_textWrappingMode", 1);
    WRC.over = FindMethod(Tmp, "get_overflowMode", 0), WRC.setOver = FindMethod(Tmp, "set_overflowMode", 1);
    WRC.autoSize = FindMethod(Tmp, "get_enableAutoSizing", 0), WRC.setAuto = FindMethod(Tmp, "set_enableAutoSizing", 1);
    WRC.color = FindMethod(Tmp, "get_color", 0), WRC.setColor = FindMethod(Tmp, "set_color", 1);
    WRC.info = FindMethod(Tmp, "get_textInfo", 0), WRC.bounds = FindMethod(Tmp, "get_textBounds", 0), WRC.font = FindMethod(Tmp, "get_fontSize", 0);
    if (Info) WRC.offChars = FieldOff(Info, "characterCount"), WRC.offLines = FieldOff(Info, "lineCount");
    WRC.inScene = FindMethod(FindClass("UnityEngine", "GameObject"), "get_activeInHierarchy", 0);
    WRC.renderer = FindMethod(FindClass("UnityEngine.UI", "Graphic"), "get_canvasRenderer", 0);
    WRC.cull = FindMethod(FindClass("UnityEngine", "CanvasRenderer"), "get_cull", 0);
    WRC.ok = WRC.type && WRC.textType && WRC.offLabel && WRC.offOpen && WRC.getText && WRC.setText && WRC.wrap && WRC.setWrap && WRC.over && WRC.setOver &&
             WRC.autoSize && WRC.setAuto && WRC.color && WRC.setColor && H.mFindByType && H.mCompGameObject && H.mGetComponentsInternal && NurseryReady();
    LOG("the code on your wrist: %s", WRC.ok ? "available, beside the game's version" : "missing (the wrist menu's version text wasn't found)");
    return WRC.ok;
}
static struct {
    Pin menu, label, spare;  // spare: the copy nobody sees, which the game writes to meanwhile
    std::string ours;        // what stands there now
    bool taken = false;      // the game writes to the copy, the text on the wrist is ours
    int wrap = 0, over = 0;  // the text's own settings, to put back
    bool autoSize = false, open = false, bad = false;
    WristColor color = {1, 1, 1, 1};
    double look = 0, search = 0, pause = 1, since = 0;
    uint32_t scene = 0;
    int checked = 0, troubles = 0;  // checked: 0 not looked at yet, 1 it's drawn, 2 it isn't
} g_wrc;

static const char kWristWhat[] = "the version on your wrist";
static int WristInt(const MethodInfo* m) {
    Il2CppObject* r = SafeInvoke(m, g_wrc.label, nullptr, kWristWhat);
    return r ? *(int*)((char*)r + 0x10) : 0;
}
static void WristSet(const MethodInfo* m, void* v) {
    void* a[1] = {v};
    SafeCall(m, g_wrc.label, a, kWristWhat);
}
static std::string WristText(Il2CppObject* text) { return ManagedToUtf8((Il2CppString*)SafeInvoke(WRC.getText, text, nullptr, kWristWhat)); }
static void WristPoint(Il2CppObject* text) { StoreRef(g_wrc.menu, (char*)(Il2CppObject*)g_wrc.menu + WRC.offLabel, text); }
// How many are in, and how many there's room for
static int LobbyHere() {
    int n = 1;
    for (int k = 1; k < kMaxPlayers; k++) n += M_.role == MEET_HOST && MeetLinkUp(M_.s[k].link);
    if (M_.role == MEET_JOIN && M_.say == MS_CONNECTED && !IsHost()) n = 1 + FriendsIn();
    return std::max(n, M_.say == MS_CONNECTED ? 2 : 1);
}
// Is the code to be read on the wrist?
static int g_codeShow = -1;  // chosen on the page Co-op; -1: nothing chosen
static bool CodeShown() { return g_codeShow >= 0 ? g_codeShow != 0 : !CoopOpen(); }
static int LobbyMost() { return std::max(MostPlayers(), LobbyHere()); }  // made smaller while more were in
// What's added: "Lobby Code: K7M 4QP (1/2)"
static std::string WristWords() {
    if (M_.role == MEET_NOBODY) return "";
    const std::string here = std::to_string(LobbyHere()), most = std::to_string(LobbyMost());
    if (CoopOpen() && !M_.stopped) return TF("Public Lobby ({1}/{2})", {here, most});  // 129: its code isn't for everybody who's watching
    if (!M_.stopped && M_.code.size() == 6 && !CodeShown()) return TF("Lobby ({1}/{2})", {here, most});
    if (!M_.stopped && M_.code.size() == 6 && (M_.role == MEET_JOIN || !M_.token.empty()))
        return TF("Lobby Code: {1} ({2}/{3})", {CoopCode(M_.code), here, most});
    std::string state = CoopWordsNow().brief;
    if (state.rfind("code ", 0) == 0) state = TX("no code yet");  // that one's room is gone, or isn't there yet
    return state.empty() ? TX("Linked") : TF("Linked: {1}", {state});
}
static bool WristTake() {  // the text on the wrist becomes ours
    if (!UAlive(g_wrc.spare)) {
        Il2CppObject* go = CoopClone(CallObj0(H.mCompGameObject, g_wrc.label), CoopRect(g_nursery));  // switched off for good: never drawn
        void* t = UAlive(go) ? GetComponentsDeep(go, WRC.textType) : nullptr;
        g_wrc.spare = t && il2cpp_array_length(t) ? (Il2CppObject*)ArrayAt(t, 0) : nullptr;
        if (!UAlive(g_wrc.spare)) {
            g_wrc.bad = true;
            LOG("the code on your wrist: can't be shown (the version's text couldn't be copied)");
            return false;
        }
    } else {  // another level's menu: what the game wrote there
        void* a[1] = {il2cpp_string_new(WristText(g_wrc.label).c_str())};
        SafeCall(WRC.setText, g_wrc.spare, a, kWristWhat);
    }
    g_wrc.wrap = WristInt(WRC.wrap), g_wrc.over = WristInt(WRC.over);
    g_wrc.autoSize = BoxedTrue(SafeInvoke(WRC.autoSize, g_wrc.label, nullptr, kWristWhat));
    if (Il2CppObject* c = SafeInvoke(WRC.color, g_wrc.label, nullptr, kWristWhat)) g_wrc.color = *(WristColor*)((char*)c + 0x10);
    int none = 0;  // wrapping: none; what's too long: goes on, isn't cut
    bool off = false;
    WristColor white = {1, 1, 1, 1};  // the game's own is a faint grey: too little for something to read out
    WristSet(WRC.setWrap, &none), WristSet(WRC.setOver, &none), WristSet(WRC.setColor, &white);
    if (g_wrc.autoSize) WristSet(WRC.setAuto, &off);  // or the longer text would make all of it tiny
    WristPoint(g_wrc.spare);
    return g_wrc.taken = true;
}
static void WristPutBack() {  // as the game made it
    if (g_wrc.taken && UAlive(g_wrc.menu) && UAlive(g_wrc.label)) {
        std::string game = UAlive(g_wrc.spare) ? WristText(g_wrc.spare) : "";
        WristPoint(g_wrc.label);
        WristSet(WRC.setText, il2cpp_string_new(game.c_str()));
        WristSet(WRC.setWrap, &g_wrc.wrap), WristSet(WRC.setOver, &g_wrc.over), WristSet(WRC.setColor, &g_wrc.color);
        if (g_wrc.autoSize) WristSet(WRC.setAuto, &g_wrc.autoSize);
    }
    g_wrc.taken = false;
    g_wrc.ours.clear();
}
// Half a second later: what's really drawn there, as TextMeshPro has worked it out
static void WristCheck() {
    if (!WRC.info || !WRC.bounds || !WRC.offChars || !WRC.offLines || !WRC.inScene) return;
    Il2CppObject* info = SafeInvoke(WRC.info, g_wrc.label, nullptr, kWristWhat);
    Il2CppObject* box = SafeInvoke(WRC.bounds, g_wrc.label, nullptr, kWristWhat);
    if (!info || !box) return;
    int chars = *(int*)((char*)info + WRC.offChars), lines = *(int*)((char*)info + WRC.offLines), want = (int)g_wrc.ours.size();
    WristBounds b = *(WristBounds*)((char*)box + 0x10);
    Il2CppObject* paint = WRC.renderer && WRC.cull ? SafeInvoke(WRC.renderer, g_wrc.label, nullptr, kWristWhat) : nullptr;
    bool same = WristText(g_wrc.label) == g_wrc.ours, on = BoxedTrue(SafeInvoke(WRC.inScene, CallObj0(H.mCompGameObject, g_wrc.label), nullptr, kWristWhat)),
         cut = UAlive(paint) && BoxedTrue(SafeInvoke(WRC.cull, paint, nullptr, kWristWhat));
    bool good = same && on && !cut && chars >= want && lines == 1 && b.half.x > 0.01f && b.half.x < 1e6f;
    if (g_wrc.checked == (good ? 1 : 2) || g_wrc.troubles > 5) return;
    g_wrc.checked = good ? 1 : 2;
    g_wrc.troubles += !good;
    std::string path;
    Il2CppObject* t = H.mCompTransform ? CallObj0(H.mCompTransform, g_wrc.label) : nullptr;
    for (int i = 0; i < 3 && UAlive(t); i++) {
        char n[64];
        ObjName(t, n, sizeof(n));
        path = path.empty() ? n : std::string(n) + "/" + path;
        t = H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
    }
    Il2CppObject* f = WRC.font ? SafeInvoke(WRC.font, g_wrc.label, nullptr, kWristWhat) : nullptr;
    LOG("the code on your wrist: %s: %d of %d letters drawn on %d line(s), %.1f x %.1f large, from %.1f to %.1f, letters %.1f (%s)%s%s%s", good ? "it's there, beside the game's version" : "CAN'T BE SEEN",
        chars, want, lines, b.half.x * 2, b.half.y * 2, b.middle.x - b.half.x, b.middle.x + b.half.x, f ? *(float*)((char*)f + 0x10) : 0, path.c_str(),
        same ? "" : "; something else wrote over it", on ? "" : "; its object is switched off", cut ? "; it's cut away" : "");
}
static void WristShow(double now) {
    if (!g_wrc.taken && !WristTake()) return;
    std::string game = UAlive(g_wrc.spare) ? WristText(g_wrc.spare) : "", say = WristWords() + "   " + game;
    if (say != g_wrc.ours) {
        WristSet(WRC.setText, il2cpp_string_new(say.c_str()));
        g_wrc.ours = say;
        g_wrc.since = now;
        return;
    }
    if (now - g_wrc.since < 0.5) return;
    WristCheck();
    if (g_wrc.checked == 2) WristSet(WRC.setText, il2cpp_string_new(say.c_str()));  // somebody else's writing: ours again
    g_wrc.since = now;
}
static bool FriendsThere();  // friends.inc
static void WristCodeFrame(bool menu, uint32_t scene, double now) {
    const bool alone = M_.role == MEET_NOBODY, always = FriendsThere();  // 170: Linked is on the wrist while you play alone too
    if (g_wrc.bad || (alone && !always && !g_wrc.taken)) return;
    if (!WristCodeReady()) return;
    if (g_wrc.menu && (!UAlive(g_wrc.menu) || !UAlive(g_wrc.label))) {
        g_wrc.menu = nullptr, g_wrc.label = nullptr;
        g_wrc.ours.clear();
        g_wrc.taken = g_wrc.open = false;
        g_wrc.pause = 1, g_wrc.search = now + 1;  // the next level brings another one soon, also when it has the same number
    }
    if (!g_wrc.menu) {
        if (scene != g_wrc.scene) g_wrc.scene = scene, g_wrc.pause = 1, g_wrc.search = now + 1;  // not in the frame a level appears
        if (menu || (alone && !always) || now < g_wrc.search) return;
        g_wrc.pause = fmin(60, g_wrc.pause * 2);  // a search costs milliseconds: less and less often where there is none
        g_wrc.search = now + g_wrc.pause;
        for (Il2CppObject* m : AllOf(WRC.type)) {
            Il2CppObject* label = RefAt(m, WRC.offLabel);
            if (!UAlive(m) || !UAlive(label)) continue;
            g_wrc.menu = m, g_wrc.label = label;
            break;
        }
        if (!g_wrc.menu) return;
    }
    if (alone && !always) return WristPutBack();
    bool open = *(bool*)((char*)(Il2CppObject*)g_wrc.menu + WRC.offOpen), opened = open && !g_wrc.open;
    g_wrc.open = open;
    static int hand = -1, handLogs = 0;  // only that palm gets the game's own word about pushing things: 120
    if (const int is = WRC.offHand ? *(int*)((char*)(Il2CppObject*)g_wrc.menu + WRC.offHand) : hand; is != hand && LogMore(handLogs, 10)) hand = is, LOG("your wrist menu is on your %s hand (120)", is ? "right" : "left");
    if (alone) return g_wrc.taken ? WristPutBack() : (void)0;  // the game's own version text
    if (opened) g_wrc.since = now;
    if (!open || (!opened && now - g_wrc.look < 0.3)) return;
    g_wrc.look = now;
    WristShow(now);
}
