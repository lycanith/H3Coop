// WRISTLOBBY_OFF: none
// It's made of the menu's own pieces
static const uint8_t kNmWhere = 76;
static bool WristLobbyOff() {
    static const bool off = TEST_SWITCH("WRISTLOBBY_OFF");
    return off;
}

// ==== where each of you is ====
static struct {
    std::string mine, theirs[kMaxPlayers], told[kMaxPlayers];
    uint32_t session[kMaxPlayers] = {}, toldTo[kMaxPlayers] = {};
    double look = 0;
} g_wh;
static void WhereFrame(double now) {
    if (WristLobbyOff() || (M_.role == MEET_NOBODY && !E.peerSession)) return;
    // Now it's where you're going, as soon as the loading begins
    if (now - g_wh.look >= (PieceOn("ALERTSOON_OFF") ? 0.2 : 1.0)) {
        g_wh.look = now;
        LobbyResolve();
        std::string p = DeadWaiting() ? "Hub - until the next level" : LobbyPlace(PieceOn("ALERTSOON_OFF"));
        if (!p.empty()) g_wh.mine = p;  // between two scenes there's none: the last one
    }
    EachFriend([] {
        if (!E.peerSession) {
            g_wh.toldTo[g_who] = 0;
            return;
        }
        const int k = TheirNumber();
        if (g_wh.session[k] != E.peerSession) g_wh.theirs[k].clear();
        if (g_wh.mine.empty() || (g_wh.toldTo[g_who] == E.peerSession && g_wh.told[g_who] == g_wh.mine)) return;
        g_wh.toldTo[g_who] = E.peerSession, g_wh.told[g_who] = g_wh.mine;
        To to(g_who);
        Wr w;
        w.u8(kNmWhere), w.str(g_wh.mine);
        MsgSend(w.s);
    });
}
static void OnWhereMsg(const std::string& msg) {  // shareditems.inc: ReadMessage
    if (WristLobbyOff()) return;
    Rd r(msg);
    r.u8();
    const std::string p = r.str();
    if (r.bad) return;
    const int from = TheirNumber();  // which seat they really have, not what they say, as with names: lobby.inc
    g_wh.session[from] = M.inSession;  // whose message it is: their game's events, which set E.peerSession, may come a moment later
    g_wh.theirs[from] = LobbyClean(p, 32);
}

// ==== what stands there ====
struct WristRow { std::string name, place; bool me; int seat = 0; };
static std::vector<WristRow> WristRows() {
    std::vector<WristRow> v;
    const int me = M_.role == MEET_HOST ? 0 : MySeat() ? MySeat() : 1;
    for (int k = 0; k < kMaxPlayers; k++) {
        // a joiner sees only the host's way; who else is in, the host says
        const bool in = k == me || (M_.role == MEET_HOST ? MeetLinkUp(M_.s[k].link) : M_.say == MS_CONNECTED && (!k || (!IsHost() && FriendIn(k))));
        if (in) v.push_back({CoopPlain(PlayerName(k)), k == me ? g_wh.mine : g_wh.theirs[k], k == me, k});
    }
    return v;
}
static float WristFit(size_t n) { return n > 6 ? 6.f / n : 1.f; }  // more than six: smaller, so all of them fit beside the squares
static float WristHigh(size_t n) { return 20.f + 12.8f * std::max<size_t>(n, 2) * WristFit(n); }
// So that it ends before the rim
static std::string WristCut(const std::string& s, float size, size_t also = 0) {  // also: letters that come after it
    float w = also * 0.46f * size;
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = s[i];
        if ((c & 0xc0) == 0x80) continue;  // inside a letter
        w += size * (c >= 0x80 ? 0.9f : (c >= 'A' && c <= 'Z') || c == 'm' || c == 'w' ? 0.64f : 0.46f);
        if (w > 56) return CoopPlain(s, i > 2 ? i - 2 : i) + "...";
    }
    return s;
}
static std::string WristSays(const std::vector<WristRow>& rows) {
    char b[160];
    snprintf(b, sizeof(b), "<size=5>Lobby</size>  <size=4><color=#B9C6F2>%zu/%d</color></size>\n", rows.size(), std::max(LobbyMost(), (int)rows.size()));
    std::string s = b;
    const float k = WristFit(rows.size());
    auto line = [&](float size, const char* color, const std::string& t) {
        snprintf(b, sizeof(b), "<size=%.1f><color=#%s>", size * k, color);
        s += b + t + "</color></size>\n";
    };
    for (auto& r : rows) {
        line(1.6f, "FFFFFF", " ");
        line(4.6f, "FFFFFF", r.me ? TF("{1} (you)", {WristCut(r.name, 4.6f, 6)}) : WristCut(r.name, 4.6f, 0));
        if (!r.place.empty() || !r.me) line(3.4f, "B9C6F2", r.place.empty() ? TX("On the way") : WristCut(TextPlace(r.place), 3.4f));
    }
    if (rows.size() < 2) line(1.6f, "FFFFFF", " "), line(3.4f, "B9C6F2", TX("Nobody else is here yet"));
    s.pop_back();
    return s;
}

// ==== the panel ====
static struct {
    bool tried = false, ok = false, bad = false;
    Il2CppObject* graphicType = nullptr;
    const MethodInfo *find = nullptr, *hit = nullptr;
    Pin label, go, text, kit, mail;  // label: the version's writing it was made from; kit: the page it belongs to; mail: the messages
    std::string says;
    bool on = false;
    double look = 0, tryAt = 0;
} g_wlo;
static const char kLobbyWhat[] = "the lobby on your wrist";
static bool WristLobbyReady() {
    if (g_wlo.tried) return g_wlo.ok;
    g_wlo.tried = true;
    Il2CppClass* Gr = FindClass("UnityEngine.UI", "Graphic");
    g_wlo.graphicType = TypeObj(Gr);
    g_wlo.find = FindMethod(U.Transform, "Find", 1), g_wlo.hit = FindMethod(Gr, "set_raycastTarget", 1);
    g_wlo.ok = g_wlo.graphicType && g_wlo.find && g_wlo.hit && CoopMenuReady() && H.mActiveSelf && H.mGetParent && H.mCompTransform;
    LOG("the lobby on your wrist: %s (139)", g_wlo.ok ? "available, on the page Kit" : "missing");
    return g_wlo.ok;
}
static Il2CppObject* WristPart(Il2CppObject* tr, const char* path) {  // by its name in the menu, also if it's switched off
    void* a[1] = {il2cpp_string_new(path)};
    Il2CppObject* t = SafeInvoke(g_wlo.find, tr, a, kLobbyWhat);
    return UAlive(t) ? CallObj0(H.mCompGameObject, t) : nullptr;
}
static bool WristIsOn(Il2CppObject* go) { return UAlive(go) && GoActive(go); }
static void WristLobbyForget(bool away) {
    if (away && UAlive(g_wlo.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(g_wlo.go, H.mDestroyImmediate);
    g_wlo.label = nullptr, g_wlo.go = nullptr, g_wlo.text = nullptr, g_wlo.kit = nullptr, g_wlo.mail = nullptr;
    g_wlo.says.clear();
    g_wlo.on = false;
}
static bool WristLobbyMake() {
    Il2CppObject* menu = CallObj0(H.mGetParent, CallObj0(H.mCompTransform, g_wrc.label));  // the canvas the version stands on
    if (!UAlive(menu)) return false;
    g_wlo.label = (Il2CppObject*)g_wrc.label;
    g_wlo.kit = WristPart(menu, "WearablesMenu"), g_wlo.mail = WristPart(menu, "Notifications/Canvas/NotificationPanel");
    Il2CppObject *rim = WristPart(menu, "WearablesMenu/Canvas/body/slot sling/ui/empty"), *dark = WristPart(menu, "SceneMenu/Canvas/Shadow");
    if (!UAlive(g_wlo.kit) || !UAlive(rim) || !UAlive(dark)) return false;
    Il2CppObject* box = CoopClone(dark, CoopRect(g_nursery));
    if (!UAlive(box)) return false;
    g_wlo.go = box;
    SetActive(box, false);
    Il2CppObject *edge = CoopClone(rim, CoopRect(g_nursery)), *words = CoopClone(CallObj0(H.mCompGameObject, g_wrc.label), CoopRect(g_nursery));
    if (!UAlive(edge) || !UAlive(words)) return false;
    if (Il2CppObject* rifle = WristPart(CoopRect(edge), "icon")) SetActive(rifle, false);
    void* t = GetComponentsDeep(words, WRC.textType);
    g_wlo.text = t && il2cpp_array_length(t) ? (Il2CppObject*)ArrayAt(t, 0) : nullptr;
    if (!UAlive(g_wlo.text)) return false;
    bool stay = false, off = false;
    int corner = 257, none = 0;  // TextAlignmentOptions.TopLeft; no wrapping
    WristColor white = {1, 1, 1, 1};
    void *in[2] = {CoopRect(box), &stay}, *on[2] = {menu, &stay}, *ca[1] = {&corner}, *na[1] = {&none}, *wa[1] = {&white}, *fa[1] = {&off};
    bool ok = SafeCall(g_mSetParent, CoopRect(edge), in, kLobbyWhat) && SafeCall(g_mSetParent, CoopRect(words), in, kLobbyWhat) && SafeCall(g_mSetParent, CoopRect(box), on, kLobbyWhat) &&
              CoopPut(CoopRect(edge), true, 0, 0, -6, -6) && CoopPut(CoopRect(words), true, 0, 0, -16, -14) && SafeCall(CM.align, g_wlo.text, ca, kLobbyWhat) &&
              SafeCall(WRC.setAuto, g_wlo.text, fa, kLobbyWhat) && SafeCall(WRC.setWrap, g_wlo.text, na, kLobbyWhat) && SafeCall(WRC.setOver, g_wlo.text, na, kLobbyWhat) &&
              SafeCall(WRC.setColor, g_wlo.text, wa, kLobbyWhat);
    void* all = GetComponentsDeep(box, g_wlo.graphicType);  // the pointer goes through it: there's nothing to press
    for (uint32_t i = 0, n = all ? il2cpp_array_length(all) : 0; i < n; i++) ok = SafeCall(g_wlo.hit, (Il2CppObject*)ArrayAt(all, i), fa, kLobbyWhat) && ok;
    SetActive(edge, true), SetActive(words, true);
    return ok;
}
static void WristLobbyWrite() {
    const std::vector<WristRow> rows = WristRows();
    const std::string s = WristSays(rows);
    if (s == g_wlo.says) return;
    const float high = WristHigh(rows.size()) + 6;
    // The squares end at 44.5 and begin at 40 above the middle; the menu's bar is 100 wide
    if (!CoopPut(CoopRect(g_wlo.go), false, 82, 43 - high / 2, 72, high)) return;
    CoopText(g_wlo.text, g_wlo.says, s);
}
static bool WristCoopHere();  // wristcoop.inc
static void WristLobbyFrame(double now) {  // after WristCodeFrame: it has found the menu
    if (WristCoopHere() && !g_wlo.go) return;
    if (WristLobbyOff() || g_wlo.bad) return;
    if (g_wlo.go && (!UAlive(g_wlo.go) || !UAlive(g_wlo.text) || !UAlive(g_wlo.kit) || !UAlive(g_wrc.label) || (Il2CppObject*)g_wlo.label != (Il2CppObject*)g_wrc.label)) WristLobbyForget(true);
    const bool open = M_.role != MEET_NOBODY && !WristCoopHere() && g_wrc.open && g_wrc.taken && UAlive(g_wrc.label);
    if (!open && !g_wlo.go) return;
    if (!g_wlo.go) {
        if (now < g_wlo.tryAt) return;
        g_wlo.tryAt = now + 2;
        if (!WristLobbyReady()) return void(g_wlo.bad = true);
        if (!WristLobbyMake()) {
            WristLobbyForget(true);
            g_wlo.bad = true;
            LOG("the lobby on your wrist: the menu isn't built as expected; there is none (139)");
            return;
        }
        LOG("the lobby on your wrist: made, to the right of hat, headphones and glasses (139)");
    }
    const bool on = open && WristIsOn(g_wlo.kit) && !WristIsOn(g_wlo.mail);
    if (on && (!g_wlo.on || now - g_wlo.look >= 0.5)) g_wlo.look = now, WristLobbyWrite();
    if (on != g_wlo.on) SetActive(g_wlo.go, on), g_wlo.on = on;
}
