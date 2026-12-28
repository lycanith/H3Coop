// voicewrist.inc: what voice chat shows: the microphone and the radio on the wrist menu, and the sign above a friend's name
// Both buttons hang on the menu itself, left of the row Kit, Work, Game, so they're there whichever page is open
static const char kVwMic[] = "\xEF\x84\xB0", kVwMuted[] = "\xEF\x84\xB1", kVwRadio[] = "\xEF\xA3\xAF", kVwTalks[] = "\xEF\x80\xA8";
static struct {
    bool tried = false, bad = false, told = false;
    Il2CppObject* pressType = nullptr;
    size_t offDown = 0;
    const MethodInfo* size = nullptr;
    Pin menu, lock;           // lock: the text the signs are copied from
    WcPiece b[2];             // the microphone, the radio
    Pin sign[2], down;        // down: the radio's Button
    std::string says[2];
    int made = 0, kind[2] = {-1, -1};
    bool on = false;
    double pressedAt = 0;
} g_vw;
struct VoiceSign { Pin go, tr, pen, from; float alpha = -1, big = 0; double tryAt = 0; };
static PerFriend<VoiceSign> g_signOf;
static const char kVwWhat[] = "voice chat";
static void VoiceWristForget() {
    for (auto& p : g_vw.b) p = WcPiece();
    for (auto& s : g_vw.sign) s = nullptr;
    for (auto& s : g_vw.says) s.clear();
    g_vw.kind[0] = g_vw.kind[1] = -1;
    g_vw.menu = nullptr, g_vw.lock = nullptr, g_vw.down = nullptr, g_vw.made = 0, g_vw.on = false;
}
// A sign, on `parent`
static Il2CppObject* VoiceSignMake(Il2CppObject* parent, float size, bool stretch, float y, float w) {
    if (!UAlive(g_vw.lock) || !g_vw.size) return nullptr;
    Il2CppObject* go = CoopClone(g_vw.lock, CoopRect(g_nursery));
    Il2CppObject* text = UAlive(go) ? WcText(go) : nullptr;
    int middle = 514;
    bool off = false;
    WristColor white = {1, 1, 1, 1};
    if (!UAlive(text) || !WcHang(go, parent) || !CoopPut(CoopRect(go), stretch, 0, y, w, w) || !WcWrite(CM.align, text, &middle) || !WcWrite(g_vw.size, text, &size) ||
        !WcWrite(WRC.setColor, text, &white) || !WcWrite(g_wlo.hit, text, &off))
        return nullptr;
    SetActive(go, true);
    return text;
}
static bool VoiceButton(int i) {
    WcPiece& p = g_vw.b[i];
    if (!WcButton(p, g_wcp.canvas)) return false;
    CoopPut(CoopRect(p.go), false, -63.5f, i ? 74 : 58, 14, 14);
    WcSay(p.left, " "), WcSay(p.right, " ");
    if (UAlive(p.light)) SetActive(p.light, false);
    Il2CppObject* sign = VoiceSignMake(CoopRect(p.go), 8, true, 0, 0);
    if (sign) g_vw.sign[i] = sign;
    else {  // the word instead
        int middle = 514;
        WcWrite(CM.align, p.left, &middle);
        g_vw.sign[i] = nullptr;
    }
    if (i) {
        Il2CppObject* press = GetComponent(p.go, g_vw.pressType);
        if (!UAlive(press)) return false;
        g_vw.down = press;
    }
    return true;
}
static void VoiceButtonShow(int i, uint8_t kind, const char* sign, const char* word) {
    WcPiece& p = g_vw.b[i];
    if (g_vw.kind[i] != kind) g_vw.kind[i] = kind, WcColor(p, kind);
    const bool has = UAlive(g_vw.sign[i]);
    const std::string s = has ? sign : std::string("<size=3.4>") + word + "</size>";
    if (g_vw.says[i] != s) g_vw.says[i] = s, WcSay(has ? g_vw.sign[i] : p.left, s);
}
static void VoiceWristFrame(double now) {  // after WristCoopFrame, which knows the menu
    g_vo.radio = false;
    if (VoiceOff() || g_vw.bad || TEST_SWITCH("VOICEWRIST_OFF")) return;
    if (g_vw.menu && (!UAlive(g_vw.menu) || (Il2CppObject*)g_vw.menu != (Il2CppObject*)g_wcp.menu)) VoiceWristForget();
    const bool on = g_wcp.tabOn && UAlive(g_wcp.canvas) && UAlive(g_wcp.model);  // co-op is on, and its page is there
    if (!on) {
        if (g_vw.on) for (auto& p : g_vw.b) if (UAlive(p.go)) SetActive(p.go, false), WcNoFinger(p);
        g_vw.on = false;
        return;
    }
    if (!g_vw.tried) {
        g_vw.tried = true;
        Il2CppClass* S = FindClass("UnityEngine.UI", "Selectable");
        g_vw.pressType = TypeObj(S), g_vw.offDown = S ? FieldOff(S, "<isPointerDown>k__BackingField") : 0;
        g_vw.size = FindMethod(FindClass("TMPro", "TMP_Text"), "set_fontSize", 1);
        LOG("voice chat on your wrist: %s", g_vw.pressType && g_vw.offDown ? "available" : "missing");
        if (!g_vw.pressType || !g_vw.offDown) return void(g_vw.bad = true);
    }
    if (g_vw.made < 2) {  // one a frame
        if (!g_vw.menu) {
            g_vw.menu = (Il2CppObject*)g_wcp.menu;
            Il2CppObject* lock = WristPart(g_wcp.canvas, "WorldLockedMenu/Lock Icon");
            g_vw.lock = UAlive(lock) ? lock : nullptr;
            if (!g_vw.lock) LOG("voice chat on your wrist: no icon font here, words instead");
        }
        if (!VoiceButton(g_vw.made)) {
            LOG("voice chat on your wrist: button %d can't be made; the microphone is on the page Co-op", g_vw.made + 1);
            for (auto& p : g_vw.b) if (UAlive(p.go)) SetActive(p.go, false);
            VoiceWristForget();
            g_vw.bad = true;
            return;
        }
        if (++g_vw.made < 2) return;
        LOG("voice chat on your wrist: the microphone and the radio are there");
    }
    WcPiece &mic = g_vw.b[0], &radio = g_vw.b[1];
    if (!UAlive(mic.go) || !UAlive(radio.go) || !UAlive(g_vw.down)) return;
    if (!g_vw.on) {
        g_vw.on = true;
        for (auto& p : g_vw.b) {
            if (UAlive(p.press)) SetActive(p.press, false);
            p.on = true, SetActive(p.go, true);
        }
    }
    if (UAlive(mic.press) && GoActive(mic.press)) {
        SetActive(mic.press, false);
        if (now - g_vw.pressedAt > 0.3) g_vw.pressedAt = now, VoiceMic(!VoiceMicOn());
    }
    if (UAlive(radio.press) && GoActive(radio.press)) SetActive(radio.press, false);
    g_vo.radio = g_wrc.open && *(bool*)((char*)(Il2CppObject*)g_vw.down + g_vw.offDown);
    if (!g_wrc.open) return;
    const bool open = VoiceMicOn();
    VoiceButtonShow(0, !open ? WK_RED : g_vo.talks && !g_vo.out.radio ? WK_GO : WK_BUTTON, open ? kVwMic : kVwMuted, open ? TX("Mic") : TX("Muted"));
    VoiceButtonShow(1, g_vo.radio || g_vo.head ? WK_GO : WK_BUTTON, kVwRadio, TX("Radio"));
    if (WcHovers())
        for (auto& p : g_vw.b) WcLight(p, UAlive(p.react) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(g_wcp.over))(p.react, g_wcp.over));
}

// ==== above a friend's name while they speak (names.inc): it grows a little with their voice ====
static void VoiceSignFrame(Il2CppObject* name, float alpha) {  // name: the name's own transform; null or 0: none
    VoiceSign& s = g_signOf[g_who];
    if (s.go && (!UAlive(s.go) || !UAlive(s.pen) || !UAlive(s.from) || (name && (Il2CppObject*)s.from != name))) s.go = nullptr, s.tr = nullptr, s.pen = nullptr, s.from = nullptr;
    const float loud = name && alpha > 0 ? VoiceTalks() : 0;
    if (loud <= 0) {
        if (s.go && s.alpha != 0) SetActive(s.go, false), s.alpha = 0;
        return;
    }
    if (!s.go) {
        const double now = NowSec();
        static const bool off = TEST_SWITCH("VOICEICON_OFF");
        if (off || now - s.tryAt < 1) return;
        s.tryAt = now;
        Il2CppObject* text = VoiceSignMake(name, 70, false, 85, 100);
        if (!text) return;
        Il2CppObject *go = CallObj0(H.mCompGameObject, text), *pen = SafeInvoke(g_nm.paint, text, nullptr, kVwWhat);
        if (!UAlive(pen)) return SetActive(go, false);
        s.go = go, s.tr = CoopRect(go), s.pen = pen, s.from = name, s.alpha = 1, s.big = 0;
        WcSay(text, kVwTalks);
        if (!g_vw.told) g_vw.told = true, LOG("voice chat: the sign above a speaking friend's name is shown");
    }
    if (s.alpha == 0) SetActive(s.go, true);
    if (s.alpha != alpha) s.alpha = alpha, WorldTint(s.pen, alpha, kVwWhat);
    const float big = roundf((0.8f + 0.4f * loud) * 20) / 20;
    if (big != s.big) {
        s.big = big;
        Vec3 k = {big, big, big};
        void* a[1] = {&k};
        SafeCall(U.mSetLocalScale, s.tr, a, kVwWhat);
    }
}
