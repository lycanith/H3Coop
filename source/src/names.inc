// names.inc: the players' names above their heads, in the game's own writing
// A copy of one of the pause menu's texts, with a canvas of its own, so it can stand anywhere
#ifdef MENU_TEST  // meet_test: what lobby.inc and hostset.inc answer, by hand
#include "../test/menu_lobby.inc"
#endif
static float VoiceTalks();                                                // voice.inc: g_who speaks
static void HealthBarHide(), HealthBarGone(), HealthBarFrame(Vec3 head, float alpha, double now);  // healthbar.inc
static void VoiceSignFrame(Il2CppObject* name, float alpha);              // voicewrist.inc: the sign above it
static Il2CppObject* NamesText();                                         // pausemenu.inc: the text that's copied; null: not there now
static std::string CoopPlain(const std::string& s, size_t most = 24);  // coopmenu.inc
static struct {
    bool tried = false, ok = false, read = false, shown = true, bad = false, told = false;
    Il2CppObject *canvasType = nullptr, *textType = nullptr;
    const MethodInfo *add = nullptr, *mode = nullptr, *channels = nullptr, *setText = nullptr, *align = nullptr, *most = nullptr, *size = nullptr, *paint = nullptr, *tint = nullptr;
} g_nm;
struct NameTag {  // one for each friend
    Pin from, go, tr, text, pen;  // the text it was copied from; ours: the object, its place, its text, what draws it
    std::string says;
    bool on = false, sees = false;
    float seen = 0, alpha = -1;   // seen: 1 nothing between you, 0 a wall
    double lookAt = 0, castAt = 0, was = 0;
    int casts = 0;                // tests
};
static PerFriend<NameTag> g_tagOf;
#define g_tag g_tagOf[g_who]
static bool NameTagsOff() {
    static const bool off = TEST_SWITCH("NAMES_OFF");
    return off;
}

// ==== the setting: one line of h3coop.cfg, the rest of the file stays as it is ====
static const char kNamesSays[] = "# names: 1 = the other player's name stands above their head and their health beside it, 0 = they don't (also in the pause menu, under Co-op)\n";
static bool SwitchFile(const char* key, std::string* text, size_t* at, size_t* end) {  // at, end: the line, without its line break; at npos: not in it
    *at = std::string::npos;
    FILE* f = g_dataDir[0] ? fopen((std::string(g_dataDir) + "/h3coop.cfg").c_str(), "rb") : nullptr;
    if (!f) return false;
    char b[1024];
    size_t n;
    while (text->size() <= 65536 && (n = fread(b, 1, sizeof(b), f)) > 0) text->append(b, n);
    fclose(f);
    if (text->size() > 65536) return false;
    for (size_t p = 0; p < text->size();) {
        size_t e = text->find('\n', p);
        if (e == std::string::npos) e = text->size();
        size_t q = text->find_first_not_of(" \t", p);
        if (q < e && !text->compare(q, strlen(key), key)) {
            size_t v = text->find_first_not_of(" \t", q + strlen(key));
            if (v < e && (*text)[v] == '=') *at = p, *end = e > p && (*text)[e - 1] == '\r' ? e - 1 : e;  // twice in it: the last one counts
        }
        p = e + 1;
    }
    return true;
}
static void SwitchRead(const char* key, bool* read, bool* on) {  // once
    if (*read || !g_dataDir[0]) return;
    *read = true;
    std::string t;
    size_t at, end;
    if (SwitchFile(key, &t, &at, &end) && at != std::string::npos) *on = atoi(t.c_str() + t.find('=', at) + 1) != 0;
}
static void NamesRead() { SwitchRead("names", &g_nm.read, &g_nm.shown); }
static bool NamesShown() {  // everybody for themselves, remembered in h3coop.cfg (names)
    NamesRead();
    return g_nm.shown && !NameTagsOff();
}
static int SwitchNumber(const char* key, int other) {  // other: if it isn't in there
    std::string t;
    size_t at, end;
    return SwitchFile(key, &t, &at, &end) && at != std::string::npos ? atoi(t.c_str() + t.find('=', at) + 1) : other;
}
static void SwitchWrite(const char* key, const char* says, const char* what, int value) {  // says: the comment above it. what: for the log
    std::string t, line = std::string(key) + "=" + std::to_string(value), path = std::string(g_dataDir) + "/h3coop.cfg";
    size_t at, end;
    bool ok = SwitchFile(key, &t, &at, &end);
    if (ok) {
        if (at != std::string::npos) t.replace(at, end - at, line);
        else t += (t.empty() || t.back() == '\n' ? "" : "\n") + std::string(says) + line + "\n";
        FILE* f = fopen((path + ".new").c_str(), "wb");  // beside it first: a crash can't leave half a file
        ok = f && fwrite(t.data(), 1, t.size(), f) == t.size();
        if (f) ok = fclose(f) == 0 && ok;
        ok = ok && !rename((path + ".new").c_str(), path.c_str());
        if (!ok) remove((path + ".new").c_str());
    }
    if (!ok) LOG("%s: h3coop.cfg couldn't be changed; it counts until the game is closed", what);
}
static void SwitchKeep(const char* key, const char* says, const char* what, bool on) {
    LOG("%s: switched %s", what, on ? "on" : "off");
    SwitchWrite(key, says, what, on);
}
static void NamesShow(bool on) {
    NamesRead();
    if (g_nm.shown == on) return;
    g_nm.shown = on;
    SwitchKeep("names", kNamesSays, "names and health", on);
}

// ==== the name itself ====
static int NamesSeat() {  // whose body is drawn here
    if (FriendsIn() > 1) return TheirNumber();
    if (M_.role != MEET_HOST) return M_.role == MEET_NOBODY && IsHost() ? 1 : 0;
    for (int k = 1; k < kMaxPlayers; k++)
        if (MeetLinkUp(M_.s[k].link)) return k;
    for (int k = 1; k < kMaxPlayers; k++)
        if (!M_.s[k].secret.empty()) return k;
    return 1;
}
static bool NamesReady() {
    if (g_nm.tried) return g_nm.ok;
    g_nm.tried = true;
    Il2CppClass *C = FindClass("UnityEngine", "Canvas"), *T = FindClass("TMPro", "TMP_Text"), *R = FindClass("UnityEngine", "RectTransform"), *P = FindClass("UnityEngine", "CanvasRenderer");
    g_nm.canvasType = TypeObj(C), g_nm.textType = TypeObj(T);
    g_nm.add = FindMethod(U.GameObject, "Internal_AddComponentWithType", 1);
    g_nm.mode = FindMethod(C, "set_renderMode", 1), g_nm.channels = FindMethod(C, "set_additionalShaderChannels", 1);
    g_nm.setText = FindMethod(T, "set_text", 1), g_nm.align = FindMethod(T, "set_alignment", 1), g_nm.most = FindMethod(T, "set_fontSizeMax", 1);
    g_nm.size = FindMethod(R, "set_sizeDelta", 1);
    g_nm.paint = FindMethod(FindClass("UnityEngine.UI", "Graphic"), "get_canvasRenderer", 0), g_nm.tint = FindMethod(P, "SetColor", 1);
    g_nm.ok = g_nm.canvasType && g_nm.textType && g_nm.add && g_nm.mode && g_nm.setText && g_nm.align && g_nm.most && g_nm.size && g_nm.paint && g_nm.tint && H.mCompGameObject &&
              H.mDestroyImmediate && H.mGetComponentsInternal && U.mSetLocalScale && NurseryReady();
    LOG("names above heads: %s", g_nm.ok ? "available" : "missing");
    return g_nm.ok;
}
static void NamesGone() {
    HealthBarGone();
    if (UAlive(g_tag.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(g_tag.go, H.mDestroyImmediate);
    g_tag.from = nullptr, g_tag.go = nullptr, g_tag.tr = nullptr, g_tag.text = nullptr, g_tag.pen = nullptr;
    g_tag.says.clear();
    g_tag.on = false, g_tag.alpha = -1;
}
// A canvas of its own, so that writing can stand anywhere in the world (notice.inc too)
static bool WorldCanvas(Il2CppObject* go, const char* what) {
    void* ta[1] = {g_nm.canvasType};
    Il2CppObject* canvas = SafeInvoke(g_nm.add, go, ta, what);
    if (!UAlive(canvas)) return false;
    int world = 2, all = 31;  // RenderMode.WorldSpace; TexCoord1-3, Normal, Tangent (TextMeshPro's writing needs them)
    void *ma[1] = {&world}, *la[1] = {&all};
    if (!SafeCall(g_nm.mode, canvas, ma, what)) return false;
    if (g_nm.channels) SafeCall(g_nm.channels, canvas, la, what);
    return true;
}
static void WorldTint(Il2CppObject* pen, float alpha, const char* what) {
    struct { float r, g, b, a; } c = {1, 1, 1, alpha};
    void* a[1] = {&c};
    SafeCall(g_nm.tint, pen, a, what);
}
static bool NamesMake(Il2CppObject* src) {
    static const char what[] = "a name above a head";
    bool stay = false;
    void* ca[3] = {CallObj0(H.mCompGameObject, src), CallObj0(U.mGoGetTransform, g_nursery), &stay};
    Il2CppObject* go = SafeInvoke(g_mInstantiateIn, nullptr, ca, what);
    if (!UAlive(go)) return false;
    g_tag.from = src, g_tag.go = go, g_tag.tr = CallObj0(U.mGoGetTransform, go);
    SetActive(go, false);
    void* texts = GetComponentsDeep(go, g_nm.textType);
    g_tag.text = texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
    if (!UAlive(g_tag.text) || !WorldCanvas(go, what)) return false;
    int middle = 514;  // Center
    float most = 80;
    struct { float x, y; } size = {600, 100};
    void *aa[1] = {&middle}, *fa[1] = {&most}, *sa[1] = {&size}, *pa[2] = {nullptr, &stay};
    if (!SafeCall(g_nm.align, g_tag.text, aa, what) || !SafeCall(g_nm.most, g_tag.text, fa, what) ||
        !SafeCall(g_mSetParent, g_tag.tr, pa, what) || !SafeCall(g_nm.size, g_tag.tr, sa, what))
        return false;
    g_tag.pen = SafeInvoke(g_nm.paint, g_tag.text, nullptr, what);
    return UAlive(g_tag.pen);
}
static void NamesOn(bool on) {
    if (!on) HealthBarHide();
    if (g_tag.on == on) return;
    g_tag.on = on;
    if (!on) g_tag.alpha = -1;  // said anew when it's back
    if (UAlive(g_tag.go)) SetActive(g_tag.go, on);
}
// How strong it is at this distance: nothing up to 0.7 m, all of it from 1.3 to 25 m, nothing from 35 m on
static float NamesFade(float d) {
    float close = (d - 0.7f) / 0.6f, far = (35.f - d) / 10.f, a = close < far ? close : far;
    return a < 0 ? 0 : a > 1 ? 1 : a;
}
static void NamesFrame(double now) {
    if (NameTagsOff() || g_nm.bad) return;
    const bool body = ((g_dog.visible && Alive(g_dog.go)) || g_ghostVisible) && !PressHidesName(NowSec());  // hidden: dead, loading, elsewhere
    const float dt = g_tag.was && now - g_tag.was < 0.25 ? (float)(now - g_tag.was) : 0.25f;
    g_tag.was = now;
    const bool named = NamesShown();
    if (!body || (!named && VoiceTalks() <= 0)) {  // no names: only the sign, while they speak
        g_tag.seen = 0, g_tag.sees = false, g_tag.castAt = 0;
        VoiceSignFrame(nullptr, 0);
        return NamesOn(false);
    }
    if (!NamesReady()) return void(g_nm.bad = true);
    if (g_tag.go && (!UAlive(g_tag.go) || !UAlive(g_tag.text) || !UAlive(g_tag.pen) || !UAlive(g_tag.from))) NamesGone();
    if (!g_tag.go) {
        if (now - g_tag.lookAt < 1) return;
        g_tag.lookAt = now;
        Il2CppObject* src = NamesText();
        if (!UAlive(src)) return;
        if (!NamesMake(src)) {
            NamesGone();
            g_nm.bad = true;
            LOG("names above heads: couldn't be made; there are none");
            return;
        }
        LOG("names above heads: made, from the pause menu's own writing");
    }
    const Vec3 me = g_myHeadPos, head = {g_smooth[0].px, g_smooth[0].py + GhostLift(), g_smooth[0].pz}, to = VAdd(head, me, -1.f);
    // Clear of the head and a hat on it; larger writing further away stands higher, so its lower edge stays where it is
    const float far = sqrtf(VDot(to, to)), k = 0.0008f * (!(far >= 3) ? 1.f : far > 12 ? 4.f : far / 3);  // letters about 4.5 cm high, and larger further away, or nobody could read them
    const Vec3 at = {head.x, head.y + 0.42f + 56 * k, head.z}, way = VAdd(at, me, -1.f);
    const float d = sqrtf(VDot(way, way)), len = sqrtf(VDot(to, to));
    if (!isfinite(d) || !isfinite(len)) return NamesOn(false);
    const float fade = NamesFade(d);
    if (fade > 0 && now - g_tag.castAt >= 0.2) {
        g_tag.castAt = now;
        g_tag.sees = false;
        if (g_mSphereCast && g_bodyMask && len > 0.3f) {
            alignas(8) char hit[96] = {};  // RaycastHit
            g_tag.casts++;
            g_tag.sees = !((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(me, 0.03f, VNorm(to), hit, len - 0.2f, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast);
        }
    }
    const float step = dt / 0.2f;
    g_tag.seen = g_tag.sees ? fminf(1, g_tag.seen + step) : fmaxf(0, g_tag.seen - step);
    const float alpha = roundf(fade * g_tag.seen * 32) / 32;  // only a new step is told to the game
    if (alpha <= 0) return NamesOn(false);
    std::string name = named ? CoopPlain(PlayerName(NamesSeat())) : " ";
    if (name != g_tag.says) {
        g_tag.says = name;
        void* a[1] = {il2cpp_string_new(name.c_str())};
        SafeCall(g_nm.setText, g_tag.text, a, "a name above a head");
    }
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(g_tag.tr, {k, k, k}, U.mSetLocalScale);
    SetPosRot(g_tag.tr, at, QMul(YawQuat(atan2f(way.x, way.z)), QPitch(-asinf(fmaxf(-1, fminf(1, way.y / d))))));  // its back to you is its front: as with every writing of the game's
    NamesOn(true);
    if (alpha != g_tag.alpha) {
        g_tag.alpha = alpha;
        WorldTint(g_tag.pen, alpha, "a name above a head");
    }
    VoiceSignFrame(g_tag.tr, alpha);
    HealthBarFrame(head, alpha, now);
    if (!g_nm.told) g_nm.told = true, LOG("names above heads: one is shown, %.1f m away", d);
}
