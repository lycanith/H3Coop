// WRISTCOOP_OFF: none; then Co-op is in the pause menu (pausemenu.inc) and the list of players on the page Kit (wristlobby.inc)
// The tab is a copy of the game's tab "Game" with a page number of its own (kWristPage)
static const int kWristPage = 40;  // the game's own are 0 to 3
enum : uint8_t { WP_MAIN, WP_PLAYER, WP_SET, WP_BANNED, WP_LEAVE, WP_FRIENDS, WP_PAL };
enum : uint8_t { WK_TEXT, WK_ROW, WK_BUTTON, WK_GO, WK_RED };  // a row looks like a button without a frame, and can't be pressed
enum { WB_NONE, WB_GO, WB_CODE, WB_SET, WB_LEAVE, WB_YES, WB_BACK, WB_NAMES, WB_PVP, WB_PUBLIC, WB_STORE, WB_BANNED, WB_KICK, WB_BAN,
       WB_MORE, WB_MIC, WB_MUTE, WB_BELT, WB_VOICES, WB_MOST, WB_HOST, WB_WANT, WB_FRIENDS, WB_ADD, WB_JOIN, WB_STAY, WB_UNFRIEND, WB_INVITE, WB_SEAT0 = 100, WB_ITEM0 = 200, WB_PAL0 = 400 };
struct WcLine {
    uint8_t kind = WK_TEXT;
    int id = WB_NONE;
    std::string l, r;  // r: at the right end; without it l stands in the middle (WK_TEXT, buttons)
    float x = 0, y = 0, w = 90, h = 9;
    bool operator==(const WcLine& o) const { return kind == o.kind && id == o.id && l == o.l && r == o.r && x == o.x && y == o.y && w == o.w && h == o.h; }
};
static const int kWcButtons = 11, kWcTexts = 5, kWcPerPage = 6;
struct WcPiece {
    Pin go, left, right, press, frame, light, react;
    WcLine is;
    bool on = false, lit = false;  // lit: a finger points at it, so it has its border
};
static struct {
    bool tried = false, ok = false, bad = false;
    Il2CppObject *handlerType = nullptr, *tabType = nullptr, *reactType = nullptr;
    size_t offState = 0, offTabState = 0, offClick = 0, offPointers = 0;
    const MethodInfo *update = nullptr, *setColor = nullptr, *over = nullptr;
    Pin menu, canvas, handler, tab, line, box, model, heading;
    WcPiece p[kWcButtons + kWcTexts];
    int made = 0;             // tab, box, then the pieces, one a frame
    bool on = false, tabOn = false, stuck = false;
    bool wasOpen = false, left = false;  // the wrist menu, a frame ago; the page was left standing as the menu shut
    uint8_t page = WP_MAIN;
    int seat = 0;             // WP_PLAYER: whose
    std::string who;
    size_t from = 0;          // the lists: the first one shown
    size_t page_ = 1;         // ...and how many of the friends stand on one page
    std::string pal;          // WP_PAL: which friend (their id)
    int sure = 0;             // pressed once: WB_KICK or WB_BAN...
    double sureTill = 0;      // ...and until when the second press counts
    double pagedAt = 0, openAt = 0, look = 0, sceneAt = 0;
    uint8_t anim = 0;         // WA_: unfolding, folding shut
    double animAt = 0;
    Vec3 shut = {1.125f, 0, 0}, from0 = {0, 0, 20}, at = {0, 0, 0};  // the game's pages when they're shut: how large, how far off; where ours is
    size_t offShut = 0, offFrom = 0;
    Il2CppObject* pageType = nullptr;
    uint32_t scene = 0;
    std::string note;
    double noteTill = 0;
} g_wcp;
static const char kWcWhat[] = "co-op on your wrist";
static bool WcWrite(const MethodInfo* m, Il2CppObject* text, void* v) {
    void* a[1] = {v};
    return SafeCall(m, text, a, kWcWhat);
}
static bool WristCoopOff() {
    static const bool off = TEST_SWITCH("WRISTCOOP_OFF");
    return off;
}
static bool WristCoopReady() {
    if (g_wcp.tried) return g_wcp.ok;
    g_wcp.tried = true;
    Il2CppClass *Ha = FindClass("Footlong", "WristMenuStateHandler"), *Tab = FindClass("Footlong", "WristMenuStateButton"), *Re = FindClass("Footlong.SharedUI", "ReactiveButton");
    g_wcp.handlerType = TypeObj(Ha), g_wcp.tabType = TypeObj(Tab), g_wcp.reactType = TypeObj(Re);
    if (Ha) g_wcp.offState = FieldOff(Ha, "_currentState"), g_wcp.update = FindMethod(Ha, "UpdateActivePage", 1);
    if (Tab) g_wcp.offTabState = FieldOff(Tab, "_wristMenuState");
    if (Re) g_wcp.offClick = FieldOff(Re, "OnClick");
    if (Re) g_wcp.over = FindMethod(Re, "get_IsHovered", 0), g_wcp.offPointers = FieldOff(Re, "_currentPointers");
    g_wcp.setColor = FindMethod(FindClass("UnityEngine.UI", "Graphic"), "set_color", 1);
    if (Il2CppClass* Pg = FindClass("Footlong", "WristMenuPage")) g_wcp.pageType = TypeObj(Pg), g_wcp.offShut = FieldOff(Pg, "_closedSize"), g_wcp.offFrom = FieldOff(Pg, "_closedPosition");
    g_wcp.ok = g_wcp.handlerType && g_wcp.tabType && g_wcp.reactType && g_wcp.offState && g_wcp.update && g_wcp.offTabState && g_wcp.offClick && g_wcp.setColor && WristLobbyReady();
    LOG("co-op on your wrist: %s", g_wcp.ok ? "available, a page of its own" : "missing");
    return g_wcp.ok;
}
// Is Co-op on the wrist here, or on its way?
static bool WristCoopHere() {
    if (WristCoopOff() || g_wcp.bad || g_wrc.bad || (g_wcp.tried && !g_wcp.ok) || (WRC.tried && !WRC.ok) || TEST_SWITCH("WRISTCODE_OFF")) return false;
    return g_wrc.menu || NowSec() - g_wcp.sceneAt < 20;  // a scene without a wrist menu
}

// ==== a border where the finger points, as on the tabs above (WristMenuButton.DoHover) ====
static bool WcHovers() {
    static const bool off = TEST_SWITCH("WRISTHOVER_OFF");
    return !off && g_wcp.over && g_wcp.offPointers;
}
static void WcLight(WcPiece& p, bool on) {
    if (p.lit == on) return;
    p.lit = on;
    if (UAlive(p.frame)) SetActive(p.frame, on);
}
static void WcHover() {
    if (!WcHovers()) return;
    for (int i = 0; i < kWcButtons; i++) {
        WcPiece& p = g_wcp.p[i];
        WcLight(p, p.on && p.is.kind != WK_ROW && UAlive(p.react) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(g_wcp.over))(p.react, g_wcp.over));
    }
}
// A button that's switched off under a finger is never told that the finger left (ReactiveButton keeps its _currentPointers)
static void WcNoFinger(WcPiece& p) {
    if (!WcHovers() || !p.react) return;
    WcLight(p, false);
    Il2CppObject* set = UAlive(p.react) ? RefAt(p.react, g_wcp.offPointers) : nullptr;
    static const MethodInfo* clear = nullptr;
    if (set && !clear) clear = FindMethod(il2cpp_object_get_class(set), "Clear", 0);
    if (set && MethodPtr(clear)) SafeCall(clear, set, nullptr, kWcWhat);
}
static void WcBoxOff() {
    if (UAlive(g_wcp.box)) SetActive(g_wcp.box, false);
    for (auto& p : g_wcp.p) WcNoFinger(p);
    g_wcp.left = false;
}

// ==== room for four tabs ====
static const float kWcWider = 15, kWcShare[4] = {19, 30.5f, 24.5f, 27};  // Kit, Work, Game, Linked
static struct {
    bool tried = false;
    const MethodInfo *size = nullptr, *pos = nullptr, *share = nullptr, *setShare = nullptr, *setAsk = nullptr;
    Il2CppObject* elemType = nullptr;
    Pin bar, bell, tab[4];
    Vec2 barWas = {0, 0}, bellWas = {0, 0};
    float shareWas[4] = {1, 1, 1, 1};
    bool had = false;
} g_wcr;
static bool WcVec2(const MethodInfo* m, Il2CppObject* rect, Vec2* v) {
    Il2CppObject* r = SafeInvoke(m, rect, nullptr, kWcWhat);
    if (r) *v = *(Vec2*)((char*)r + 0x10);
    return r != nullptr;
}
static void WcRoom(bool on) {
    if (TEST_SWITCH("WRISTROOM_OFF")) return;
    if (!g_wcr.tried) {
        g_wcr.tried = true;
        Il2CppClass *Rect = FindClass("UnityEngine", "RectTransform"), *Elem = FindClass("UnityEngine.UI", "LayoutElement");
        g_wcr.elemType = TypeObj(Elem);
        g_wcr.size = FindMethod(Rect, "get_sizeDelta", 0), g_wcr.pos = FindMethod(Rect, "get_anchoredPosition", 0);
        g_wcr.share = FindMethod(Elem, "get_flexibleWidth", 0), g_wcr.setShare = FindMethod(Elem, "set_flexibleWidth", 1), g_wcr.setAsk = FindMethod(Elem, "set_preferredWidth", 1);
    }
    if (!g_wcr.elemType || !g_wcr.size || !g_wcr.pos || !g_wcr.share || !g_wcr.setShare) return;
    if (on && !g_wcr.had) {
        g_wcr.bar = WristPart(g_wcp.canvas, "TopMenuBar"), g_wcr.bell = WristPart(g_wcp.canvas, "Notifications");
        const char* const names[] = {"Wearables", "Work Orders", "Scene"};
        bool ok = UAlive(g_wcr.bar) && UAlive(g_wcr.bell) && WcVec2(g_wcr.size, CoopRect(g_wcr.bar), &g_wcr.barWas) && WcVec2(g_wcr.pos, CoopRect(g_wcr.bell), &g_wcr.bellWas);
        for (int i = 0; i < 4 && ok; i++) {
            Il2CppObject* tab = i < 3 ? WristPart(g_wcp.canvas, (std::string("TopMenuBar/Background/") + names[i]).c_str()) : (Il2CppObject*)g_wcp.tab;
            g_wcr.tab[i] = UAlive(tab) ? GetComponent(tab, g_wcr.elemType) : nullptr;
            Il2CppObject* was = UAlive(g_wcr.tab[i]) ? SafeInvoke(g_wcr.share, g_wcr.tab[i], nullptr, kWcWhat) : nullptr;
            ok = was != nullptr;
            if (ok) g_wcr.shareWas[i] = BoxedFloat(was);
        }
        LOG("co-op on your wrist: %s", ok ? "room for four at the top" : "the tabs' widths aren't as expected: left as they are");
        g_wcr.had = ok;
        if (!ok) return;
    }
    if (!g_wcr.had || !UAlive(g_wcr.bar) || !UAlive(g_wcr.bell)) return;
    Vec2 w = g_wcr.barWas, x = g_wcr.bellWas;
    if (on) w.x += kWcWider, x.x += kWcWider / 2;
    WcWrite(CM.size, CoopRect(g_wcr.bar), &w), WcWrite(CM.pos, CoopRect(g_wcr.bell), &x);
    for (int i = 0; i < 4; i++) {
        float f = on ? kWcShare[i] : g_wcr.shareWas[i], ask = on ? kWcShare[i] : -1.f;  // [R] -1, nothing: as the game has it
        if (!UAlive(g_wcr.tab[i])) continue;
        WcWrite(g_wcr.setShare, g_wcr.tab[i], &f);
        if (g_wcr.setAsk) WcWrite(g_wcr.setAsk, g_wcr.tab[i], &ask);
    }
}

// ==== making it ====
static void WcForget() {
    for (auto& p : g_wcp.p) p.go = nullptr, p.left = nullptr, p.right = nullptr, p.press = nullptr, p.frame = nullptr, p.light = nullptr, p.react = nullptr, p.is = WcLine(), p.on = p.lit = false;
    g_wcp.menu = nullptr, g_wcp.canvas = nullptr, g_wcp.handler = nullptr, g_wcp.tab = nullptr, g_wcp.line = nullptr, g_wcp.box = nullptr, g_wcp.model = nullptr, g_wcp.heading = nullptr;
    g_wcp.made = 0;
    g_wcp.on = g_wcp.tabOn = g_wcp.left = false, g_wcp.anim = 0;
    g_wcr.bar = nullptr, g_wcr.bell = nullptr, g_wcr.had = false;
    for (auto& t : g_wcr.tab) t = nullptr;
    g_wcp.page = WP_MAIN, g_wcp.sure = 0, g_wcp.noteTill = 0;
}
static Il2CppObject* WcText(Il2CppObject* go) {
    void* t = GetComponentsDeep(go, WRC.textType);
    return t && il2cpp_array_length(t) ? (Il2CppObject*)ArrayAt(t, 0) : nullptr;
}
static bool WcHang(Il2CppObject* go, Il2CppObject* on) {
    bool stay = false;
    void* a[2] = {on, &stay};
    return SafeCall(g_mSetParent, CoopRect(go), a, kWcWhat);
}
static bool WcTab() {  // the tab, after the last one, with a line before it
    Il2CppObject *bar = WristPart(g_wcp.canvas, "TopMenuBar/Background"), *last = WristPart(g_wcp.canvas, "TopMenuBar/Background/Scene"), *div = WristPart(g_wcp.canvas, "TopMenuBar/Background/Divider");
    Il2CppObject* canvasGo = CallObj0(H.mCompGameObject, g_wcp.canvas);
    if (!UAlive(bar) || !UAlive(last) || !UAlive(div) || !UAlive(canvasGo)) return false;
    g_wcp.handler = GetComponent(canvasGo, g_wcp.handlerType);
    g_wcp.model = WristPart(g_wcp.canvas, "SceneMenu/Canvas/Layout/Sandbox Stuff/Sandbox Cleanup Buttons/Sandbox Button Clear Empty Mags");
    g_wcp.heading = WristPart(g_wcp.canvas, "SceneMenu/Canvas/Layout/Sandbox Stuff/Sandbox Cleanup Header");
    if (!UAlive(g_wcp.handler) || !UAlive(g_wcp.model) || !UAlive(g_wcp.heading)) return false;
    Il2CppObject* line = CoopClone(div, CoopRect(g_nursery));
    if (!UAlive(line)) return false;
    g_wcp.line = line;
    SetActive(line, false);
    Il2CppObject* tab = CoopClone(last, CoopRect(g_nursery));
    if (!UAlive(tab)) return false;
    g_wcp.tab = tab;
    SetActive(tab, false);
    Il2CppObject *button = GetComponent(tab, g_wcp.tabType), *text = WcText(tab);
    if (!UAlive(button) || !UAlive(text)) return false;
    *(int*)((char*)button + g_wcp.offTabState) = kWristPage;
    void* sa[1] = {il2cpp_string_new(TX("Linked"))};
    return SafeCall(CM.setText, text, sa, kWcWhat) && WcHang(line, CoopRect(bar)) && WcHang(tab, CoopRect(bar));
}
static bool WcBox() {
    Il2CppObject* dark = WristPart(g_wcp.canvas, "SceneMenu/Canvas/Shadow");
    Il2CppObject* box = UAlive(dark) ? CoopClone(dark, CoopRect(g_nursery)) : nullptr;
    if (!UAlive(box)) return false;
    g_wcp.box = box;
    SetActive(box, false);
    if (!WcHang(box, g_wcp.canvas) || !CoopPut(CoopRect(box), false, 0, 0, 99, 99)) return false;
    if (H.mGetLocalPos) g_wcp.at = ((Vec3 (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(CoopRect(box), H.mGetLocalPos);
    Il2CppObject *theirs = WristPart(g_wcp.canvas, "SceneMenu"), *page = UAlive(theirs) && g_wcp.pageType ? GetComponent(theirs, g_wcp.pageType) : nullptr;
    if (UAlive(page) && g_wcp.offShut && g_wcp.offFrom) g_wcp.shut = At<Vec3>(page, g_wcp.offShut), g_wcp.from0 = At<Vec3>(page, g_wcp.offFrom);
    return true;
}
static bool WcButton(WcPiece& p, Il2CppObject* on) {  // voicewrist.inc too
    Il2CppObject* go = CoopClone(g_wcp.model, CoopRect(g_nursery));
    if (!UAlive(go)) return false;
    p.go = go;
    SetActive(go, false);
    p.left = WcText(go);
    if (!UAlive(p.left)) return false;
    int none = 0;
    Il2CppObject* right = CoopClone(CallObj0(H.mCompGameObject, p.left), CoopRect(go));
    p.right = UAlive(right) ? WcText(right) : nullptr;
    Il2CppObject *react = GetComponent(go, g_wcp.reactType), *marker = il2cpp_object_new(CM.Go);
    void* na[1] = {il2cpp_string_new("H3Coop pressed")};
    if (!UAlive(p.right) || !UAlive(react) || !marker || !SafeCall(CM.goCtor, marker, na, kWcWhat)) return false;
    p.press = marker, p.react = react;
    SetActive(marker, false);
    p.frame = WristPart(CoopRect(go), "Border"), p.light = WristPart(CoopRect(go), "Highlight");
    if (WcHovers() && UAlive(p.frame)) SetActive(p.frame, false);
    SetActive(right, true);
    return WcHang(marker, CoopRect(go)) && CoopRewireEvent(RefAt(react, g_wcp.offClick), marker) && WcHang(go, on) &&
           CoopPut(CoopRect(right), true, 0, 0, -6, 0) && CoopPut(CallObj0(H.mCompTransform, p.left), true, 0, 0, -6, 0) &&
           WcWrite(WRC.setWrap, p.left, &none) && WcWrite(WRC.setWrap, p.right, &none);
}
static bool WcMake(int i) {
    WcPiece& p = g_wcp.p[i];
    if (i < kWcButtons) return WcButton(p, CoopRect(g_wcp.box));
    Il2CppObject* go = CoopClone(g_wcp.heading, CoopRect(g_nursery));
    if (!UAlive(go)) return false;
    p.go = go;
    SetActive(go, false);
    p.left = WcText(go);
    Il2CppObject* gr = GetComponent(go, g_wlo.graphicType);
    bool off = false;
    return UAlive(p.left) && WcHang(go, CoopRect(g_wcp.box)) && (!UAlive(gr) || WcWrite(g_wlo.hit, gr, &off));
}

// ==== what stands on it ====
static bool WcHost() { return M_.role == MEET_HOST && !M_.stopped; }
static bool WcSeatIn(int k) { return WcHost() && k > 0 && k < kMaxPlayers && MeetLinkUp(M_.s[k].link); }
static bool WcSeatThere(int k) {  // somebody else's, whoever hosts
    if (WcHost()) return WcSeatIn(k);
    for (auto& r : WristRows())
        if (r.seat == k && !r.me) return true;
    return false;
}
static std::string WcCut(const std::string& s, float wide) {  // the letters are 4 high, 0.46 of that wide on average
    return CoopPlain(s, (size_t)std::max(4.f, wide / 1.95f));
}
// : too long for its room it's written smaller first, and only then cut
static std::string WcFit(const std::string& s, float wide) {
    const float room = wide / 1.95f, n = (float)CoopPlain(s, 80).size();
    if (n <= room || !PieceOn("LISTFIT_OFF")) return WcCut(s, wide);
    const float size = fmaxf(2.8f, 4.f * room / n);
    char t[24];
    snprintf(t, sizeof(t), "<size=%.2f>", size);
    return t + CoopPlain(s, (size_t)(room * 4.f / size)) + "</size>";
}
struct WcPage {
    std::vector<WcLine> v;
    float y = 45;  // the next line's upper edge
    void line(uint8_t kind, int id, const std::string& l, const std::string& r = "", float h = 9, float gap = 1) {
        WcLine a;
        a.kind = kind, a.id = id, a.l = l, a.r = r, a.h = h, a.y = y - h / 2;
        v.push_back(a), y -= h + gap;
    }
    void head(const std::string& s) { line(WK_TEXT, WB_NONE, s, "", 6, 1); }
    void small(const std::string& s, float h = 4.5f) { line(WK_TEXT, WB_NONE, "<size=3.4><color=#B9C6F2>" + s + "</color></size>", "", h, 1.5f); }
    void half(int id, const std::string& l, const std::string& r, int side) {  // -1: the left half, then 1: the right one, on the same line
        line(WK_BUTTON, id, l, r);
        v.back().x = side * 22.75f, v.back().w = 44.5f;
        if (side < 0) y += 10;
    }
    void foot(uint8_t kind, int id, const std::string& s, int side = 0) {  // at the bottom; -1, 1: the left or right half
        WcLine a;
        a.kind = kind, a.id = id, a.l = s, a.y = -40.5f, a.x = side * 22.75f;
        if (side) a.w = 44.5f;
        v.push_back(a);
    }
};
static const char* WcOn(bool on) { return on ? TX("On") : TX("Off"); }
static std::string WcState() {  // how the connection stands, in a few words; connected: how
    if (M_.stopped) return CoopWordsNow().say;
    switch (M_.say) {
        case MS_CONNECTED: return PauseWay();
        case MS_WAITING: return CoopOpen() ? LobbyIsPublic() ? TX("Your lobby is public") : TX("Making your lobby public...") : TX("Others join with this code");
        case MS_ASKING: return TX("Getting a code...");
        case MS_CONNECTING: return TX("Connecting...");
        case MS_LOST: return TX("The connection was lost. Trying again...");
        case MS_GONE: return TX("The host's lobby isn't there right now");
    }
    return CoopWordsNow().say;
}
// ==== friends (170, friends.inc) ====
static void WcPals(WcPage& p, bool foot) {                    // the list of them, down to the page's end
    const std::vector<int> v = FriendsSorted();
    const int on = FriendsOnline();
    p.head(v.empty() ? TX("Friends") : TF("Friends ({1} online)", {std::to_string(on)}));
    if (v.empty()) return p.small(TX("Nobody yet. Play with somebody, press their name here, then Add Friend"), 9);
    const float low = foot ? -35 : -45;
    const size_t room = (size_t)std::max(1.f, floorf((p.y - low + 1) / 10)), all = v.size();
    const bool more = all > room;
    const size_t n = more && !foot ? room - 1 : room;         // then the last line is More's
    if (g_wcp.from >= all) g_wcp.from = 0;
    for (size_t i = g_wcp.from; i < all && i < g_wcp.from + n; i++) {
        const Friend& f = g_fr.all[v[i]];
        p.line(FriendInvites(f) || FriendWants(f) ? WK_GO : WK_BUTTON, WB_PAL0 + v[i], WcCut(f.name, 40), WcCut(FriendSays(f), std::max(44.f, 74 - 1.95f * f.name.size())) + "  >");
    }
    g_wcp.page_ = n;
    if (more) p.foot(WK_BUTTON, WB_MORE, TX("More"), foot ? 1 : 0);
}
static void WcAlone(WcPage& p) {                              // you play alone
    p.line(WK_GO, WB_HOST, TX("Create Lobby"));
    if (g_wcp.noteTill > NowSec()) p.small(g_wcp.note);
    WcPals(p, false);
}
static void WcFriends(WcPage& p) {                            // in a lobby
    WcPals(p, true);
    p.foot(WK_BUTTON, WB_BACK, TX("Back"), g_fr.all.size() > g_wcp.page_ ? -1 : 0);
}
static bool WcEnds() { return M_.role != MEET_NOBODY || g_fr.place.compare(0, 8, "Facility") == 0 || g_fr.place == "Between two levels"; }  // going to them ends something here
static void WcPal(WcPage& p, double now) {
    const int i = FriendOf(g_wcp.pal);
    if (i < 0) return p.foot(WK_BUTTON, WB_BACK, TX("Back"));
    const Friend& f = g_fr.all[i];
    const int sure = now < g_wcp.sureTill ? g_wcp.sure : 0;
    p.head(f.name), p.small(FriendSays(f));
    if (g_frJoin.state && g_frJoin.id == f.id) {
        p.line(WK_ROW, WB_NONE, g_frJoin.state == FJ_ASK ? f.is.flags & FF_HOST ? TX("Joining...") : TF("Opening {1}'s game for you...", {WcCut(f.name, 40)}) : TX("Going to the main menu..."));
        if (g_frJoin.state == FJ_ASK) p.line(WK_BUTTON, WB_STAY, TX("Stop"));
        return p.foot(WK_BUTTON, WB_BACK, TX("Back"));
    }
    if (FriendCan(f)) {
        p.line(WK_GO, WB_JOIN, sure == WB_JOIN ? TX("Press again to join") : TX("Join"), "", 9, 0.5f);
        p.small(M_.role == MEET_HOST ? TX("Your lobby closes, and you go to them") : M_.role == MEET_JOIN ? TX("You leave this lobby, and go to them") : WcEnds() ? TX("Your run ends, and you go to them") : TX("You go to them by the main menu"));
    } else if (const std::string why = FriendWhyNot(f); !why.empty()) FriendOn(f) && !FriendHere(f) ? p.small(why, 9) : (void)0;  // off, or here: said already
    else if (FriendWaits(f)) p.line(WK_ROW, WB_NONE, TX("Asked for an invite"), TF("again in {1} s", {std::to_string(FriendWaits(f))}));
    else if (!FriendWants(f)) p.line(WK_BUTTON, WB_WANT, TX("Ask for an Invite"));
    if (f.invite) p.line(WK_ROW, WB_NONE, TX("Invited"));
    else if (FriendAskable(f)) p.line(FriendWants(f) ? WK_GO : WK_BUTTON, WB_INVITE, FriendWants(f) ? TX("Send Invite") : M_.role == MEET_NOBODY ? TX("Invite to My Game") : TX("Invite to This Lobby"));
    p.foot(WK_BUTTON, WB_BACK, TX("Back"), -1), p.foot(WK_RED, WB_UNFRIEND, sure == WB_UNFRIEND ? TX("Press again to remove") : TX("Remove Friend"), 1);
}
static std::string SeatHex(int number);  // mapr.inc: their colour on the Mapr
static bool SeatColorsOn();
static std::string WcInColor(int seat, const std::string& name) { return SeatColorsOn() ? "<color=" + SeatHex(seat) + "><size=220%><voffset=0.027em>\u2022</voffset></size></color> <voffset=0.48em>" + name + "</voffset>" : name; }  // a dot in front of the name; raised, because the big dot pushes the line down
static void WcMain(WcPage& p) {
    if (M_.role == MEET_NOBODY) return WcAlone(p);
    switch (RunBackState()) {
        case RB_READY:
            if (RunBackAsked()) p.line(WK_ROW, WB_NONE, TX("Going in..."));
            else p.line(WK_GO, WB_GO, RunBackJoins() ? TX("Join the Run") : TX("Go Back In"));
            break;
        case RB_CLASS: p.line(WK_ROW, WB_NONE, TX("Pick a class in the Hub first")); break;
        case RB_WAIT: p.line(RunBackAsked() ? WK_GO : WK_BUTTON, WB_GO, TX("Go in at the next level"), WcOn(RunBackAsked())); break;
    }
    const bool host = M_.role == MEET_HOST, code = !M_.stopped && M_.code.size() == 6 && (host ? !M_.token.empty() : !g_lm.byList);
    if (code) p.line(WK_BUTTON, WB_CODE, CodeShown() ? TF("Code: {1}", {CoopCode(M_.code)}) : TX("Code: hidden"), CodeShown() ? TX("Hide") : TX("Show"));
    else if (!host && g_lm.byList && !M_.stopped) p.line(WK_ROW, WB_NONE, TX("Public Lobby"));
    if (!VoiceOff() && FriendsThere()) p.half(WB_MIC, TX("Mic"), VoiceSays(), -1), p.half(WB_FRIENDS, TX("Friends"), std::to_string(FriendsOnline()) + "  >", 1), p.v.back().kind = FriendsInvited() ? WK_GO : WK_BUTTON;
    else if (!VoiceOff()) p.line(WK_BUTTON, WB_MIC, TX("Microphone"), VoiceSays());
    else if (FriendsThere()) p.line(WK_BUTTON, WB_FRIENDS, TX("Friends"), std::to_string(FriendsOnline()) + "  >");
    const std::string how = g_wcp.noteTill > NowSec() ? g_wcp.note : WcState();
    if (!how.empty()) p.small(how);
    const std::vector<WristRow> rows = WristRows();
    p.head(TF("Players {1}/{2}", {std::to_string(rows.size()), std::to_string(std::max(LobbyMost(), (int)rows.size()))}));
    const float high = std::min(9.f, (p.y + 35) / std::max<size_t>(rows.size(), 1) - 1);
    for (auto& r : rows) {
        const bool open = !r.me && (host ? WcSeatIn(r.seat) : !VoiceOff() || FriendSeat(r.seat) != FA_NO), quiet = !r.me && VoiceMuted(r.seat);
        const std::string place = r.place.empty() && !r.me ? TX("On the way") : WcFit(TextPlace(r.place), std::max(46.f, 78.f - 1.95f * (float)std::min<size_t>(r.name.size() + (r.me ? 6 : quiet ? 8 : 0), 20)));
        p.line(!open ? WK_ROW : FriendSeat(r.seat) == FA_WANTS ? WK_GO : WK_BUTTON, open ? WB_SEAT0 + r.seat : WB_NONE, WcInColor(r.seat, r.me ? TF("{1} (you)", {WcCut(r.name, 28)}) : quiet ? TF("{1} (muted)", {WcCut(r.name, 24)}) : WcCut(r.name, 40)), place + (open ? "  >" : ""), high);
    }
    p.foot(WK_BUTTON, WB_SET, TX("Settings"), -1), p.foot(WK_RED, WB_LEAVE, host ? TX("Close Lobby") : TX("Leave"), 1);
}
static void WcPlayer(WcPage& p, double now) {
    p.head(g_wcp.who), p.small(g_wh.theirs[g_wcp.seat].empty() ? TX("On the way") : TextPlace(g_wh.theirs[g_wcp.seat]));
    if (!VoiceOff()) p.line(WK_BUTTON, WB_MUTE, VoiceMuted(g_wcp.seat) ? TX("Unmute") : TX("Mute"));
    switch (FriendSeat(g_wcp.seat)) {
        case FA_NONE: p.line(WK_BUTTON, WB_ADD, TX("Add Friend")); break;
        case FA_WANTS: p.line(WK_GO, WB_ADD, TX("Accept Friend Request")); break;
        case FA_ASKED: p.line(WK_ROW, WB_NONE, TX("Friend request sent")); break;
        case FA_FRIEND: p.line(WK_ROW, WB_NONE, TX("Your friend")); break;
    }
    if (!WcHost()) return p.foot(WK_BUTTON, WB_BACK, TX("Back"));
    const int sure = now < g_wcp.sureTill ? g_wcp.sure : 0;
    p.line(WK_RED, WB_KICK, sure == WB_KICK ? TX("Press again to kick") : TX("Kick"), "", 9, 0.5f), p.small(PieceOn("KICKBACK_OFF") ? TX("They can join again") : TX("Can't come back into this lobby"));
    p.line(WK_RED, WB_BAN, sure == WB_BAN ? TX("Press again to ban") : TX("Ban"), "", 9, 0.5f), p.small(TX("Can't join any lobby of yours"));
    p.foot(WK_BUTTON, WB_BACK, TX("Back"));
}
static void WcSettings(WcPage& p) {
    const bool host = WcHost();
    const bool voices = VoiceLoudThere();
    if (!NameTagsOff() && voices) p.half(WB_NAMES, TX("Names and Health"), WcOn(NamesShown()), -1), p.half(WB_VOICES, TX("Voices"), VoiceLoudSays(), 1);
    else if (!NameTagsOff()) p.line(WK_BUTTON, WB_NAMES, TX("Names and Health"), WcOn(NamesShown()));
    else if (voices) p.line(WK_BUTTON, WB_VOICES, TX("Voices of Others"), VoiceLoudSays());
    const bool pvp = PvpThere() && !M_.stopped, most = host && MostThere();
    if (pvp && PvpHosted() && !host) p.line(WK_ROW, WB_NONE, TX("PvP (the host decides)"), WcOn(PV.mine));
    else if (pvp && !PvpHosted()) p.line(WK_BUTTON, WB_PVP, WcCut(PvpWords(PauseName(host ? std::max(1, PauseGuest()) : 0)), 88));
    if (host) {
        p.head(TX("Only the host sees these"));
        const bool pvpHere = pvp && PvpHosted();
        if (pvpHere) p.half(WB_PVP, TX("PvP"), WcOn(PV.mine), -1);
        if (most) p.half(WB_MOST, TX("Max Players"), std::to_string(MostMine()), 1);
        else if (pvpHere) p.y -= 10;
        if (CoopLobbies()) p.line(WK_BUTTON, WB_PUBLIC, TX("Lobby"), LobbyIsPublic() ? TX("Public") : LobbyWantsPublic() ? TX("Going public...") : TX("Private"));
        const bool banned = !LobbyBanned().empty();
        if (HostSetThere()) p.line(WK_BUTTON, WB_STORE, TX("Who Can Use My Resources"), HostEveryone() ? TX("Everyone") : TX("Friends"));
        if (BeltThere()) p.line(WK_BUTTON, WB_BELT, TX("Share Belts and Vests"), WcOn(BeltMay()));
        if (banned) p.line(WK_BUTTON, WB_BANNED, TX("Banned Players"), std::to_string(LobbyBanned().size()) + "  >");
        if (g_pp.tried && !CoopOpen()) p.small(CoopLobbyWhy(g_lobbySay));
    } else if (M_.say == MS_CONNECTED) p.small(HostLetsStorage() ? TX("You can use the host's resources") : TX("The host isn't sharing resources")), p.small(BeltMay() ? TX("You can take things from each other's belts and vests") : TX("Belts and vests are off limits to others"));
    p.foot(WK_BUTTON, WB_BACK, TX("Back"));
}
static void WcList(WcPage& p) {
    std::vector<std::string> names;
    for (auto& b : LobbyBanned()) names.push_back(b.name);
    p.head(TX("Banned Players"));
    if (names.empty()) p.small(TX("Nobody"), 9);
    if (g_wcp.from >= names.size()) g_wcp.from = 0;
    for (size_t i = g_wcp.from; i < names.size() && i < g_wcp.from + kWcPerPage; i++) {
        const size_t k = names.size() - 1 - i;  // the newest first
        p.line(WK_BUTTON, WB_ITEM0 + (int)k, names[k].empty() ? TX("Somebody") : WcCut(names[k], 60), TX("Unban"));
    }
    const bool more = names.size() > (size_t)kWcPerPage;
    if (more) p.foot(WK_BUTTON, WB_MORE, TX("More"), 1);
    p.foot(WK_BUTTON, WB_BACK, TX("Back"), more ? -1 : 0);
}
static void WcLeave(WcPage& p) {
    const bool host = M_.role == MEET_HOST;
    p.head(host ? TX("Close your lobby?") : TX("Leave this lobby?"));
    p.small(host ? TX("Everybody else is disconnected, and the code is gone.")
                 : TX("You go to the main menu. Your own save isn't changed."), 14);
    p.line(WK_RED, WB_YES, host ? TX("Yes, close it") : TX("Yes, leave"));
    p.foot(WK_BUTTON, WB_BACK, TX("Back"));
}
static std::vector<WcLine> WcLines(double now) {
    WcPage p;
    switch (g_wcp.page) {
        case WP_PLAYER: WcPlayer(p, now); break;
        case WP_SET: WcSettings(p); break;
        case WP_BANNED: WcList(p); break;
        case WP_FRIENDS: WcFriends(p); break;
        case WP_PAL: WcPal(p, now); break;
        case WP_LEAVE: WcLeave(p); break;
        default: WcMain(p);
    }
    return p.v;
}
static void WcColor(WcPiece& p, uint8_t kind) {  // 0.84, 0.35, 0.35 is the menu's own red, of its button "close"
    WristColor c = kind == WK_GO ? WristColor{0.3f, 0.6f, 0.25f, 0.6f} : kind == WK_RED ? WristColor{0.84f, 0.35f, 0.35f, 0.5f} : WristColor{0, 0, 0, WcHovers() && kind == WK_ROW ? 0.1f : 0.25f};  // a row is fainter: without a finger on it a button has no border either
    Il2CppObject* gr = GetComponent(p.go, g_wlo.graphicType);
    bool hit = kind != WK_ROW;
    if (UAlive(gr)) WcWrite(g_wcp.setColor, gr, &c), WcWrite(g_wlo.hit, gr, &hit);
    if (!WcHovers() && UAlive(p.frame)) SetActive(p.frame, hit);
}
static void WcSay(Il2CppObject* text, const std::string& s) { WcWrite(CM.setText, text, il2cpp_string_new(s.empty() ? " " : s.c_str())); }
static void WcShow(double now) {
    const std::vector<WcLine> v = WcLines(now);
    int b = 0, t = kWcButtons;
    for (auto& l : v) {
        int& i = l.kind == WK_TEXT ? t : b;
        if (i >= (l.kind == WK_TEXT ? kWcButtons + kWcTexts : kWcButtons)) continue;
        WcPiece& p = g_wcp.p[i++];
        if (!UAlive(p.go)) continue;
        if (!p.on || !(p.is == l)) {
            const bool fresh = !p.on || p.is.id != l.id;
            CoopPut(CoopRect(p.go), false, l.x, l.y, l.w, l.h);
            if (l.kind != WK_TEXT) {
                if (p.is.kind != l.kind || !p.on) WcColor(p, l.kind);
                int at = l.r.empty() && l.kind != WK_ROW ? 514 : 513, end = 516;  // middle; left and right
                WcWrite(CM.align, p.left, &at), WcWrite(CM.align, p.right, &end);
                WcSay(p.right, l.r);
                if (fresh && UAlive(p.light)) SetActive(p.light, false);
                if (fresh && UAlive(p.press)) SetActive(p.press, false);
            }
            WcSay(p.left, l.l);
            p.is = l;
        }
        if (!p.on) SetActive(p.go, true), p.on = true;
    }
    for (int i = 0; i < kWcButtons + kWcTexts; i++) {
        WcPiece& p = g_wcp.p[i];
        if (p.on && i >= (i < kWcButtons ? b : t) && UAlive(p.go)) SetActive(p.go, false), p.on = false, WcNoFinger(p);
    }
}

// ==== coming and going ====
enum : uint8_t { WA_NONE, WA_WAIT, WA_IN, WA_OUT, WA_CLOSE };
static const double kWcAnimSecs = 0.125;
static bool WcAnimOff() {
    static const bool off = TEST_SWITCH("WRISTANIM_OFF");
    return off;
}
static bool WcOpenOff() {
    static const bool off = TEST_SWITCH("WRISTOPEN_OFF");
    return off;
}
static void WcFold(float open) {  // 0: shut, 1: open (never quite to nothing: coopmenu.inc, kCoopSmall)
    const Vec3 &c = g_wcp.shut, &d = g_wcp.from0, &p = g_wcp.at;
    auto to = [&](float shut) { return fmaxf(0.001f, shut + (1 - shut) * open); };
    Vec3 s = {to(c.x), to(c.y), to(c.z)}, at = {p.x + d.x * (1 - open), p.y + d.y * (1 - open), p.z + d.z * (1 - open)};
    void *a[1] = {&s}, *b[1] = {&at};
    SafeCall(U.mSetLocalScale, CoopRect(g_wcp.box), a, kWcWhat);
    if (H.mSetLocalPos && H.mGetLocalPos) SafeCall(H.mSetLocalPos, CoopRect(g_wcp.box), b, kWcWhat);
}
static void WcAnim(double now) {
    if (!g_wcp.anim || !UAlive(g_wcp.box)) return void(g_wcp.anim = WA_NONE);
    if (g_wcp.anim == WA_WAIT) {
        if (now - g_wcp.animAt < 0.25) return;
        WcFold(0), WcShow(now), SetActive(g_wcp.box, true);
        g_wcp.anim = WA_IN, g_wcp.animAt = g_wcp.pagedAt = now;
        return;
    }
    const float t = (float)std::min(1.0, std::max(0.0, (now - g_wcp.animAt) / kWcAnimSecs));
    const float k = t < 0.5f ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t);
    WcFold(g_wcp.anim == WA_IN ? k : 1 - k);
    if (t < 1) return;
    if (g_wcp.anim == WA_OUT) WcShow(now), g_wcp.anim = WA_IN, g_wcp.animAt = now;
    else {
        if (g_wcp.anim == WA_CLOSE) WcBoxOff(), WcFold(1);
        g_wcp.anim = WA_NONE;
    }
}

// ==== pressed ====
static void WcTo(uint8_t page, double now, size_t from = 0) {
    g_wcp.page = page, g_wcp.pagedAt = now, g_wcp.sure = 0, g_wcp.from = from;
    if (!g_wcp.on || WcAnimOff() || g_wcp.anim == WA_WAIT || g_wcp.anim == WA_OUT) return;
    g_wcp.anim = WA_OUT, g_wcp.animAt = now;  // it leaves as it was: what's new is written once it's shut
}
static void WcPressed(int id, double now) {
    if (id >= WB_PAL0) {
        if ((size_t)(id - WB_PAL0) >= g_fr.all.size()) return;
        g_wcp.pal = g_fr.all[id - WB_PAL0].id;
        return WcTo(WP_PAL, now);
    }
    if (id >= WB_ITEM0) {
        const size_t i = id - WB_ITEM0;
        if (g_wcp.page == WP_BANNED) LobbyUnban(i);
        return;
    }
    if (id >= WB_SEAT0) {
        if (!WcSeatThere(id - WB_SEAT0)) return;
        g_wcp.seat = id - WB_SEAT0, g_wcp.who = PauseName(g_wcp.seat);
        return WcTo(WP_PLAYER, now);
    }
    switch (id) {
        case WB_GO:
            if (RunBackState() == RB_WAIT) RunBackAsk(!RunBackAsked());
            else if (!RunBackGo()) g_wcp.note = TX("That didn't work. Try again in a moment"), g_wcp.noteTill = now + 5;
            break;
        case WB_MIC: VoiceMic(!VoiceMicOn()); break;
        case WB_MUTE: VoiceMute(g_wcp.seat, !VoiceMuted(g_wcp.seat)); break;
        case WB_VOICES: VoiceLoudNext(); break;
        case WB_CODE: g_codeShow = !CodeShown(); break;
        case WB_SET: WcTo(WP_SET, now); break;
        case WB_LEAVE: WcTo(WP_LEAVE, now); break;
        case WB_YES:
            PauseLeave(now);
            if (g_pp.wasHost) NoticeSay(TX("Your lobby is closed."), 5);
            else if (g_pp.stuck) NoticeSay(TX("You've left. Go to the main menu yourself: Return To Hub, then Return To Title."), 8);
            WcTo(WP_MAIN, now);
            break;
        case WB_BACK: WcTo(g_wcp.page == WP_BANNED ? WP_SET : g_wcp.page == WP_PAL && M_.role != MEET_NOBODY ? WP_FRIENDS : WP_MAIN, now); break;
        case WB_NAMES: NamesShow(!NamesShown()); break;
        case WB_PVP: PvpSet(!PV.mine); break;
        case WB_PUBLIC: PausePublic(!CoopOpen()); break;
        case WB_STORE: HostSetStorage(!HostEveryone()); break;
        case WB_MOST: MostNext(); break;
        case WB_BELT: BeltSet(!BeltMay()); break;
        case WB_HOST:                                        // right here, in the middle of your own game
            if (FriendsLoading() || g_frJoin.state) break;
            g_lm.byList = g_lm.open = g_lm.showCode = false;
            LOG("co-op on your wrist: you host from here on");
            MeetGo(MEET_HOST, "", false);
            WcTo(WP_MAIN, now);
            break;
        case WB_WANT: FriendWant(FriendOf(g_wcp.pal)); break;
        case WB_FRIENDS: WcTo(WP_FRIENDS, now); break;
        case WB_ADD: FriendAdd(g_wcp.seat); break;
        case WB_INVITE: FriendInvite(FriendOf(g_wcp.pal)); break;
        case WB_STAY: g_frJoin = {}, g_fr.next = 0; break;
        case WB_JOIN: case WB_UNFRIEND:
            if ((id == WB_UNFRIEND || WcEnds()) && (g_wcp.sure != id || now >= g_wcp.sureTill)) {
                g_wcp.sure = id, g_wcp.sureTill = now + 4;
                break;
            }
            g_wcp.sure = 0;
            if (id == WB_JOIN) return FriendJoin(g_wcp.pal);
            FriendRemove(FriendOf(g_wcp.pal));
            WcTo(M_.role != MEET_NOBODY ? WP_FRIENDS : WP_MAIN, now);
            break;
        case WB_BANNED: WcTo(WP_BANNED, now); break;
        case WB_MORE: WcTo(g_wcp.page, now, g_wcp.from + (g_wcp.page == WP_BANNED ? (size_t)kWcPerPage : std::max<size_t>(1, g_wcp.page_))); break;  // past the end: from the beginning, WcList
        case WB_KICK: case WB_BAN:
            if (g_wcp.sure != id || now >= g_wcp.sureTill) {
                g_wcp.sure = id, g_wcp.sureTill = now + 4;
                break;
            }
            LOG("co-op on your wrist: player %d is %s", g_wcp.seat + 1, id == WB_BAN ? "banned" : "sent away");
            id == WB_BAN ? LobbyBan(g_wcp.seat) : LobbyKick(g_wcp.seat);
            WcTo(WP_MAIN, now);
            break;
    }
}

static int WcPageNow() { return *(int*)((char*)(Il2CppObject*)g_wcp.handler + g_wcp.offState); }
static void WcTabOn(bool on) {
    if (g_wcp.tabOn == on) return;
    g_wcp.tabOn = on;
    if (UAlive(g_wcp.line)) SetActive(g_wcp.line, on);
    if (UAlive(g_wcp.tab)) SetActive(g_wcp.tab, on);
    WcRoom(on);
}
static void WristCoopFrame(uint32_t scene, double now) {  // after WristCodeFrame, which finds the menu
    if (scene != g_wcp.scene) g_wcp.scene = scene, g_wcp.sceneAt = now;
    const bool opened = g_wrc.open && !g_wcp.wasOpen;
    g_wcp.wasOpen = g_wrc.open;
    if (WristCoopOff() || g_wcp.bad) return;
    if (g_wcp.menu && (!UAlive(g_wcp.menu) || !UAlive(g_wcp.canvas) || (Il2CppObject*)g_wcp.menu != (Il2CppObject*)g_wrc.menu)) WcForget();
    const int all = 2 + kWcButtons + kWcTexts;
    if (M_.role == MEET_NOBODY && !FriendsThere()) {  // co-op is over: the menu as the game made it
        if (g_wcp.on || g_wcp.anim || g_wcp.left) WcBoxOff();
        g_wcp.on = false, g_wcp.anim = WA_NONE;
        if (g_wcp.tabOn && UAlive(g_wcp.handler) && WcPageNow() == kWristPage) {
            *(int*)((char*)(Il2CppObject*)g_wcp.handler + g_wcp.offState) = 0;  // Kit
            bool slow = false;
            void* a[1] = {&slow};
            SafeInvoke(g_wcp.update, g_wcp.handler, a, kWcWhat);
        }
        return WcTabOn(false);
    }
    if (!g_wrc.menu || !g_wrc.label) return;
    if (!WristCoopReady()) return void(g_wcp.bad = true);
    if (g_wcp.made < all) {
        bool ok = true;
        if (!g_wcp.menu) {
            g_wcp.menu = (Il2CppObject*)g_wrc.menu;
            g_wcp.canvas = CallObj0(H.mGetParent, CallObj0(H.mCompTransform, g_wrc.label));  // what the version stands on
            ok = UAlive(g_wcp.canvas) && WcTab();
        } else ok = g_wcp.made == 1 ? WcBox() : WcMake(g_wcp.made - 2);
        if (!ok) {
            LOG("co-op on your wrist: part %d can't be made; it's in the pause menu instead", g_wcp.made);
            if (UAlive(g_wcp.box)) SetActive(g_wcp.box, false);
            WcForget();
            g_wcp.bad = true;
            return;
        }
        if (++g_wcp.made < all) return;
        LOG("co-op on your wrist: there, beside Kit, Work and Game");
    }
    WcTabOn(true);
    const bool on = g_wrc.open && UAlive(g_wcp.handler) && WcPageNow() == kWristPage;
    if (on != g_wcp.on) {
        g_wcp.on = false, g_wcp.openAt = now;
        WcTo(WP_MAIN, now);
        g_wcp.on = on;
        if (!CoopOpen()) g_pp.tried = false;
        if (WcAnimOff()) {
            if (on) WcShow(now);
            SetActive(g_wcp.box, on);
        } else if (on && opened && !WcOpenOff()) {  // the menu came up with our page on
            for (auto& p : g_wcp.p) WcNoFinger(p);
            WcFold(1), WcShow(now), SetActive(g_wcp.box, true);
            g_wcp.anim = WA_NONE, g_wcp.left = false;
        } else if (!on && !g_wrc.open && !WcOpenOff()) {
            if (g_wcp.anim == WA_IN || g_wcp.anim == WA_OUT) WcFold(1);
            g_wcp.left = g_wcp.anim != WA_WAIT, g_wcp.anim = WA_NONE;
        } else {
            g_wcp.left = false;
            if (on || !g_wrc.open || g_wcp.anim == WA_WAIT) WcBoxOff(), g_wcp.anim = on ? WA_WAIT : WA_NONE;
            else g_wcp.anim = WA_CLOSE;
            g_wcp.animAt = now;
        }
        g_wcp.look = now;
    }
    if ((g_wcp.anim == WA_CLOSE && !g_wrc.open) || (g_wcp.left && g_wrc.open)) WcBoxOff(), g_wcp.anim = WA_NONE;  // left: opened again on another page
    WcAnim(now);
    if (!on) return;
    float k = !WcAnimOff() ? 1.f : std::min(1.f, 0.7f + 0.3f * (float)((now - g_wcp.openAt) / 0.12));  // the game's pages grow too
    if (k < 1 || g_wcp.stuck) {
        Vec3 s = {k, k, k};
        void* a[1] = {&s};
        SafeCall(U.mSetLocalScale, CoopRect(g_wcp.box), a, kWcWhat);
        g_wcp.stuck = k < 1;
    }
    if (g_wcp.page == WP_PLAYER && (!WcSeatThere(g_wcp.seat) || PauseName(g_wcp.seat) != g_wcp.who)) WcTo(WP_MAIN, now);  // they left, or somebody else sits there
    const bool alone = M_.role == MEET_NOBODY;               // 170: the pages of a lobby that's gone, or the other way round
    if (alone ? g_wcp.page != WP_MAIN && g_wcp.page != WP_PAL : false) WcTo(WP_MAIN, now);
    if (g_wcp.page == WP_PAL && FriendOf(g_wcp.pal) < 0) WcTo(alone ? WP_MAIN : WP_FRIENDS, now);
    if (g_wcp.page == WP_FRIENDS || g_wcp.page == WP_PAL || alone) FriendsLook();
    bool did = false;
    for (int i = 0; i < kWcButtons; i++) {
        WcPiece& p = g_wcp.p[i];
        if (!UAlive(p.press) || !GoActive(p.press)) continue;
        SetActive(p.press, false);
        if (did || !p.on || p.is.kind == WK_ROW || now - g_wcp.pagedAt < 0.3) continue;  // what comes under the finger with a new page isn't pressed
        did = true;
        WcPressed(p.is.id, now);
        if (M_.role == MEET_NOBODY && !FriendsThere()) return;
    }
    if (g_wcp.anim == WA_WAIT || g_wcp.anim == WA_OUT) return;
    if (did || now - g_wcp.look >= 0.25) g_wcp.look = now, WcShow(now);
    WcHover();
}
