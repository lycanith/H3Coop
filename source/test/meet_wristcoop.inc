// meet_wristcoop.inc: the page Co-op on the wrist menu (wristcoop.inc), with the menu's tabs and pages as the game has them
static FakeObj *g_wcMenu = nullptr, *g_wcHandler = nullptr;
static int g_wcUpdates = 0, g_wcCleared = 0, g_wcSaid = 0; static std::string g_wcSays;
static void WcUpdate() {  // WristMenuStateHandler.UpdateActivePage, and what the tabs do on OnStateChange
    const int at = *(int*)&g_wcHandler->f[0]; g_wcUpdates++;
    const char* pages[] = {"WearablesMenu", "WorkOrdersMenu", "SceneMenu"};
    for (int i = 0; i < 3; i++) if (FakeObj* p = AtPath(g_wcMenu, pages[i])) p->active = i == at;
    if (FakeObj* bar = AtPath(g_wcMenu, "TopMenuBar/Background")) for (FakeObj* t : bar->kids) for (FakeObj* c : t->comps) if (c->k == K("WristMenuStateButton")) AtPath(t, "Highlight")->active = *(int*)&c->f[1] == at; }
static void WcGame() {
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.insert(K(c)->m.begin(), new FM{(void*)1, n, argc, f, {"x"}}); };
    for (const char* n : {"WristMenuStateHandler", "WristMenuStateButton", "ReactiveButton"}) K(n);
    g_fieldAt["_currentState"] = 0; g_fieldAt["_wristMenuState"] = 1; g_fieldAt["OnClick"] = 0;
    add("WristMenuStateHandler", "UpdateActivePage", 1, [](FakeObj*, void**) { WcUpdate(); return nullptr; });
    add("Graphic", "set_color", 1, [](FakeObj* o, void** a) { o->go->g[8] = ((float*)a[0])[0]; return nullptr; });
    add("Transform", "Find", 1, [](FakeObj* o, void** a) { return (void*)AtPath(o, Str(a[0])); });
    add("Graphic", "set_raycastTarget", 1, [](FakeObj* o, void** a) { o->go->g[9] = *(bool*)a[0]; return nullptr; });
    K("Selectable"); g_fieldAt["<isPointerDown>k__BackingField"] = 0; add("TMP_Text", "set_fontSize", 1, [](FakeObj*, void**) { return nullptr; });
    K("LayoutElement"); K("HashSet`1"); g_fieldAt["_currentPointers"] = 3;
    auto two = [](float x, float y) { auto* r = (float*)calloc(1, 0x20); r[4] = x, r[5] = y; return (void*)r; };
    add("RectTransform", "get_sizeDelta", 0, [two](FakeObj* o, void**) { return two(o->g[2], o->g[3]); }); add("RectTransform", "get_anchoredPosition", 0, [two](FakeObj* o, void**) { return two(o->g[0], o->g[1]); });
    add("LayoutElement", "get_flexibleWidth", 0, [two](FakeObj* o, void**) { return two(o->g[0], 0); }); add("LayoutElement", "set_flexibleWidth", 1, [](FakeObj* o, void** a) { o->g[0] = *(float*)a[0]; return nullptr; });
    add("HashSet`1", "Clear", 0, [](FakeObj* o, void**) { o->g[0] = 0; return nullptr; });
    add("ReactiveButton", "get_IsHovered", 0, nullptr); K("ReactiveButton")->m.front()->fn = (void*)+[](Il2CppObject* o, const MethodInfo*) { FakeObj* s = (FakeObj*)((FakeObj*)o)->f[3]; return s && s->g[0] > 0; }; }
static bool g_wcNoLock = false;
static void WcNew(bool odd = false) {
    NewWrist("20261215C", 30); g_wcMenu = g_wl->up; g_wcHandler = Comp(g_wcMenu, "WristMenuStateHandler"); FakeObj* bar = Way(g_wcMenu, "TopMenuBar/Background"); bar->up->g[2] = -100, bar->up->g[3] = 16; FakeObj* bell = Way(g_wcMenu, "Notifications"); bell->g[0] = -50, bell->g[1] = 8;
    auto text = [](FakeObj* on, const char* n, const char* s) { FakeObj* t = Node(n, on); t->b = s; Comp(t, "TextMeshProUGUI"); return t; };
    const char *names[] = {"Wearables", "Work Orders", odd ? "Level" : "Scene"}, *says[] = {"Kit", "Work", "Game"};
    for (int i = 0; i < 3; i++) {
        if (i) Node(i == 1 ? "Divider" : "Divider (1)", bar);
        FakeObj* t = Node(names[i], bar); Node("Highlight", t)->active = !i; text(t, "Text (TMP)", says[i]); FakeObj* b = Comp(t, "WristMenuStateButton"); *(int*)&b->f[1] = i; Comp(t, "LayoutElement")->g[0] = 1; }
    Way(g_wcMenu, "WearablesMenu"); Way(g_wcMenu, "WorkOrdersMenu")->active = false; Comp(Way(g_wcMenu, "SceneMenu/Canvas/Shadow"), "Graphic"); AtPath(g_wcMenu, "SceneMenu")->active = false;
    FakeObj* group = Way(g_wcMenu, "SceneMenu/Canvas/Layout/Sandbox Stuff"); Comp(text(group, "Sandbox Cleanup Header", "Sandbox Cleanup"), "Graphic"); group = Node("Sandbox Cleanup Buttons", group);
    FakeObj* b = Node("Sandbox Button Clear Empty Mags", group, 22.5f, -4.5f, 44, 9); ButtonOf(b, {CallOf(nullptr, "Footlong.WristMenuScenePage, Footlong", "Btn_Sandbox_ClearEmptyMags", 1)})->k = K("ReactiveButton"); Comp(b, "Graphic");
    Node("Highlight", b)->active = false; Node("Border", b); text(b, "Text (TMP)", "Clear Empty Mags"); Comp(b, "Selectable"); if (!g_wcNoLock) { FakeObj* lock = Way(g_wcMenu, "WorldLockedMenu"); lock->active = false; Comp(text(lock, "Lock Icon", "\xEF\x80\xA3"), "Graphic"); } }
static FakeObj* WcTabObj() { return (FakeObj*)(Il2CppObject*)g_wcp.tab; }
static FakeObj* WcBoxObj() { return (FakeObj*)(Il2CppObject*)g_wcp.box; }
static bool WcUp() { return WcBoxObj() && Shown(WcBoxObj()); }
static void WcStill() { if (g_wcp.anim) Frames(3, [] { return !g_wcp.anim; }); Frames(0.03); }  // it has unfolded
static void WcTap(FakeObj* tab) { for (FakeObj* c : tab->comps) if (c->k == K("WristMenuStateButton")) { *(int*)&g_wcHandler->f[0] = *(int*)&c->f[1]; WcUpdate(); } Frames(0.05); WcStill(); }
static std::string WcPlain(const std::string& b) { std::string s; bool tag = false; for (char c : b) { if (c == '<') tag = true; if (!tag) s += c; if (c == '>') tag = false; } return s; }
static std::string WcReads() {  // everything that shows, from the top
    std::vector<std::pair<float, std::string>> v; for (auto& p : g_wcp.p) if (FakeObj* o = (FakeObj*)(Il2CppObject*)p.go) if (o->active) { std::string s = WcPlain(((FakeObj*)(Il2CppObject*)p.left)->go->b); if (p.right) { std::string r = ((FakeObj*)(Il2CppObject*)p.right)->go->b; if (r != " ") s += " | " + r; } v.push_back({-o->g[1] + o->g[0] / 1000, s}); }
    std::sort(v.begin(), v.end()); std::string s; for (auto& x : v) s += x.second + "\n"; return s; }
static bool WcHas(const char* s) { return WcReads().find(s) != std::string::npos; }
static WcPiece* WcFind(int id) { for (auto& p : g_wcp.p) if (p.on && p.is.id == id && p.go && ((FakeObj*)(Il2CppObject*)p.go)->active) return &p; return nullptr; }
static void WcPress(int id, bool wait = true) { if (wait) Frames(0.35); WcPiece* p = WcFind(id); Tap(p ? (FakeObj*)(Il2CppObject*)p->go : nullptr); Frames(0.05); WcStill(); }
static void WcPoint(int id, bool on) { WcPiece* p = WcFind(id); if (!p) return; FakeObj* r = (FakeObj*)(Il2CppObject*)p->react; if (!r->f[3]) r->f[3] = NewObj(K("HashSet`1")); ((FakeObj*)r->f[3])->g[0] = on; Frames(0.03); }  // a finger on a button
static std::string WcLit() { std::string s; for (auto& p : g_wcp.p) if (p.on && p.frame && ((FakeObj*)(Il2CppObject*)p.frame)->active) s += WcPlain(p.is.l) + ";"; return s; }  // which have a border
static std::string WcWide() {  // the bar, the bell, each tab's share
    std::string s = std::to_string((int)AtPath(g_wcMenu, "TopMenuBar")->g[2]) + " " + std::to_string((int)AtPath(g_wcMenu, "Notifications")->g[0]) + " " + std::to_string((int)AtPath(g_wcMenu, "Notifications")->g[1]);
    for (FakeObj* t : AtPath(g_wcMenu, "TopMenuBar/Background")->kids) for (FakeObj* c : t->comps) if (c->k == K("LayoutElement")) { char b[16]; snprintf(b, sizeof(b), " %g", c->g[0]); s += b; }
    return s; }
static bool WcTidy() {  // nothing over another, nothing outside
    std::vector<WcLine> v = WcLines(NowSec()); int b = 0, t = 0; bool ok = true;
    for (size_t i = 0; i < v.size(); i++) { auto& l = v[i]; (l.kind == WK_TEXT ? t : b)++; ok &= fabsf(l.x) + l.w / 2 <= 48 && fabsf(l.y) + l.h / 2 <= 48;
        for (size_t k = 0; k < i; k++) ok &= fabsf(l.x - v[k].x) >= (l.w + v[k].w) / 2 - 0.01f || fabsf(l.y - v[k].y) >= (l.h + v[k].h) / 2 - 0.01f; }
    return ok && b <= kWcButtons && t <= kWcTexts; }
static void WcDump(const char* page) {
    static const char* to = getenv("WC_DUMP"); if (!to) return; FILE* f = fopen(to, "a"); fprintf(f, "PAGE\t%s\n", page);
    for (auto& l : WcLines(NowSec())) fprintf(f, "%d\t%g\t%g\t%g\t%g\t%s\t%s\n", l.kind, l.x, l.y, l.w, l.h, l.l.c_str(), l.r.c_str()); fclose(f); }
static MeetLink g_wcLink;
static void WcFriend(bool on) { g_wcLink.ready = 1, g_wcLink.state = JUICE_STATE_CONNECTED; M_.s[1].link = on ? &g_wcLink : nullptr; Together(on); M_.s[1].secret = on ? "x" : ""; M_.s[1].ice = on ? "x" : ""; M_.s[1].told = on; M_.s[1].id = on ? std::string(16, 'w') : ""; g_link.rows[0].player = 1; g_link.rows[0].known = on; }  // a way that's there, with nobody at its end
static FakeObj* VwGo(int i) { return (FakeObj*)(Il2CppObject*)g_vw.b[i].go; }
static std::string VwIcon(const char* s) { std::string o; for (; *s; s++) o += (char)(0xC0 | (uint8_t)*s >> 6), o += (char)(0x80 | (*s & 63)); return o; }  // the pretend strings take each byte for a letter
static std::string VwSays(int i) { return g_vw.sign[i] ? ((FakeObj*)(Il2CppObject*)g_vw.sign[i])->go->b : ((FakeObj*)(Il2CppObject*)g_vw.b[i].left)->go->b; }
static void WcVoice() {  // the microphone and the radio, on the page Co-op of a lobby with a friend in it
    if (VoiceOff()) return;
    const auto start = g_micStart; g_micStart = [] { g_mic.runs = true; g_mic.state = MIC_OPEN; }; g_vo.allowed = true;
    Check(VwGo(0) && VwGo(1) && Shown(VwGo(0)) && Shown(VwGo(1)) && VwSays(0) == VwIcon(kVwMuted) && VwSays(1) == VwIcon(kVwRadio) && WcHas("Microphone | Muted"), "3400: the microphone and the radio beside the tabs; it's muted at first");
    WcTap(AtPath(g_wcMenu, "TopMenuBar/Background/Wearables")); Check(!WcUp() && Shown(VwGo(0)) && Shown(VwGo(1)), "3401: on another page of the menu: still there");
    Frames(0.35); Tap(VwGo(0)); Frames(0.1); const bool on = VoiceMicOn() && VwSays(0) == VwIcon(kVwMic) && SwitchNumber("mic", 9) == 1; WcTap(WcTabObj()); Check(on && WcHas("Microphone | On"), "3402: pressed: on, and it's remembered");
    WcPress(WB_MIC); Check(!VoiceMicOn() && WcHas("Microphone | Muted") && VwSays(0) == VwIcon(kVwMuted) && SwitchNumber("mic", 9) == 0, "3403: the one on the page does the same");
    FakeObj* down = (FakeObj*)(Il2CppObject*)g_vw.down; *(bool*)&down->f[0] = true; Frames(0.05); const bool air = g_vo.radio && g_vw.kind[1] == WK_GO; Frames(0.5); const bool stays = g_vo.radio; *(bool*)&down->f[0] = false; Frames(0.05);
    Check(air && stays && !g_vo.radio && g_vw.kind[1] == WK_BUTTON, "3404: the radio is on for as long as it's held");
    *(bool*)&down->f[0] = true; Frames(0.05); WristOpen(false); Frames(0.05); const bool shut = !g_vo.radio; *(bool*)&down->f[0] = false; WristOpen(true); Frames(0.1); WcStill(); Check(shut, "3405: the menu shut meanwhile: off");
    WcPress(WB_SEAT0 + 1); WcPress(WB_MUTE); const bool quiet = VoiceMuted(1) && WcHas("Unmute"); WcPress(WB_BACK); const bool said = WcHas("Casey (muted) | "); WcPress(WB_SEAT0 + 1); WcPress(WB_MUTE); Check(quiet && said && !VoiceMuted(1) && WcHas("\nMute\n") && WcTidy(), "3406: a player muted, and heard again"); WcPress(WB_BACK);
    {   // as a guest: a name opens a page too, with only that on it
        const auto was = M_.role; const auto say = M_.say; M_.role = MEET_JOIN; M_.say = MS_CONNECTED; std::string first, second; auto read = [](std::string& to) { for (auto& l : WcLines(NowSec())) to += l.l + ";"; };
        bool name = false; for (auto& l : WcLines(NowSec())) name |= l.id == WB_SEAT0 && l.kind == WK_BUTTON; WcPressed(WB_SEAT0, NowSec()); const bool there = g_wcp.page == WP_PLAYER; read(second); printf("  (%s)\n", WcPlain(second).c_str());
        Check(name && there && second.find("Mute;Back;") != std::string::npos && second.find("Kick") == std::string::npos && second.find("Whitelist") == std::string::npos, "3407: a guest can mute, not kick"); WcDump("Guest, pressed on the host"); M_.role = was, M_.say = say; WcTo(WP_MAIN, NowSec()); Frames(0.6); }
    g_micStart = start, g_vo.allowed = false, g_mic.runs = false, g_mic.state = MIC_SHUT, g_mic.want = false; }
static void WcTest() {
    g_menu = true; g_sceneName = "Menu"; Frames(0.1); MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); }); M_.nextAsk = NowSec() + 999; const std::string code = CoopCode(M_.code);
    g_fl.on = true; g_fl.names[0] = "Admin"; g_fl.names[1] = "Casey"; g_wh.look = NowSec() + 1e6; g_wh.mine = "Hub";
    g_menu = false; g_sceneName = "Hub"; WcNew(); const size_t own = g_wcMenu->kids.size(); NewPause(); Frames(3);
    FakeObj* bar = AtPath(g_wcMenu, "TopMenuBar/Background");
    Check(bar->kids.size() == 7 && WcTabObj() && Shown(WcTabObj()) && WcTabObj()->up == bar && bar->kids.back() == WcTabObj() && !WcUp() && g_wcMenu->kids.size() == own + 1 + 2 * !VoiceOff() && !AtPath(WcTabObj(), "Highlight")->active, "2700: a fourth tab after Game, made while the menu is shut; the page doesn't show yet");
    Check(WcWide() == "-90 -45 8 18 29 24.5 25", "3041: room for four: the bar is wider, the bell moved along, Work has the most");
    WristOpen(true); Frames(0.1); const bool kit = WcUp(); WcTap(WcTabObj());
    Check(!kit && WcUp() && AtPath(WcTabObj(), "Highlight")->active && !AtPath(g_wcMenu, "WearablesMenu")->active && !AtPath(g_wcMenu, "SceneMenu")->active, "2701: pressed: it lights up as the game's do, the other pages go, ours comes");
    Check(WcHas(("Code: " + code + " | Hide").c_str()) && WcHas("Players 1/4") && WcHas("Admin (you) | Hub") && WcHas("Settings\nClose Lobby") && !WcHas("Go in") && WcTidy(), "2702: the code, who's in and where, Settings and Close lobby, tidy"); WcDump("Host, alone");
    { Frames(0.3); FakeObj* o = WcBoxObj(); Check(fabsf(o->scale - 1) < 0.01f || o->scale == 0, "2703: it has grown to its full size"); }
    {   // as the game's own pages come and go (2690-2694)
        FakeObj* o = WcBoxObj(); const bool plain = getenv("WRISTANIM_OFF"); Frames(0.35); std::string was = WcReads(); WcPiece* p = WcFind(WB_SET); Tap((FakeObj*)(Il2CppObject*)p->go); Frames(0.05);
        const bool shutting = WcReads() == was && o->g[7] < 0.99f; float least = 1; bool mixed = false; const double t = NowSec();
        while (NowSec() - t < 0.4) { Frames(0.004); least = fminf(least, o->g[7]); mixed |= WcReads() != was && WcHas("Close Lobby") ; }
        Check(plain || shutting, "2690: another page: the old one folds shut as it was, nothing changes on it meanwhile");
        Check(plain || (least < 0.1f && fabsf(o->g[7] - 1) < 0.001f && fabsf(o->scale - 1) < 0.001f && WcHas("Names and Health") && !mixed), "2691: ...and the new one unfolds to its full size");
        *(int*)&g_wcHandler->f[0] = 0; WcUpdate(); Frames(0.04); const bool still = WcUp(); Frames(0.3); Check(plain || (still && !WcUp()), "2692: the game's tab pressed: ours folds shut, then it's gone");
        *(int*)&g_wcHandler->f[0] = kWristPage; WcUpdate(); Frames(0.1); const bool early = WcUp(); Frames(0.5); Check(plain || (!early && WcUp() && fabsf(o->g[7] - 1) < 0.001f && WcHas("Players 1/4")), "2693: back: it waits for the other one to go, as the game's do, and starts on the first page");
        WcPiece* s = WcFind(WB_SET); Tap((FakeObj*)(Il2CppObject*)s->go); Frames(0.05); WristOpen(false); Frames(0.1); const bool gone = !WcUp() || !WcOpenOff(); WristOpen(true); Frames(0.6); Check(gone && WcUp() && WcHas("Players 1/4") && (plain || fabsf(o->g[7] - 1) < 0.001f), "2694: closed in the middle of it: nothing stays half shut");
        WristOpen(false); Frames(0.1); const bool stays = WcUp(); WristOpen(true); Frames(0.02); Check(stays && WcUp() && !g_wcp.anim && fabsf(o->g[7] - 1) < 0.001f && WcHas("Players 1/4"), "3042: the wrist opened with our page on: it's just there, nothing unfolds; and it shuts with the menu");
        WristOpen(false); Frames(0.1); *(int*)&g_wcHandler->f[0] = 0; WcUpdate(); WristOpen(true); Frames(0.03); Check(!WcUp(), "3043: opened on another page: ours isn't there"); *(int*)&g_wcHandler->f[0] = kWristPage; WcUpdate(); Frames(0.1); Check(plain || !WcUp(), "3043: ...and a pressed tab still unfolds it"); Frames(0.6); }
    {   // a border only where a finger points
        const std::string none = WcLit(); WcPoint(WB_SET, true); const std::string one = WcLit(); WcPoint(WB_SET, false); Check(none.empty() && one == "Settings;" && WcLit().empty(), "3044: a border only while a finger points at it");
        WcPoint(WB_LEAVE, true); const std::string there = WcLit(); WcPress(WB_LEAVE); const std::string back = WcLit(); WcPress(WB_BACK); Check(there == "Close Lobby;" && back.empty() && WcLit().empty(), "3045: switched off under the finger: it doesn't stay lit");
        WcPoint(WB_SET, true); WristOpen(false); Frames(0.1); WristOpen(true); Frames(0.1); WcStill(); Check(WcLit().empty(), "3046: ...nor after the wrist was shut"); }
    WcPress(WB_CODE); Check(WcHas("Code: hidden | Show") && !WcHas(code.c_str()) && (Frames(0.4), !Has(code)) && Has("Lobby (1/4)"), "2704: Hide: gone here and beside the version"); WcPress(WB_CODE); Frames(0.4); Check(WcHas(code.c_str()) && Has(code), "2705: Show: back in both");
    // a friend
    WcFriend(true); g_wh.session[1] = E.peerSession; g_wh.theirs[1] = "Sandbox"; Frames(0.4);
    Check(WcHas("Players 2/4") && WcHas("Casey | Sandbox  >") && WcTidy(), "2706: a friend: their name can be pressed"); WcDump("Host, a friend is in");
    { WcPiece* me = nullptr; for (auto& p : g_wcp.p) if (p.on && p.is.l == "Admin (you)") me = &p; Check(me && me->is.kind == WK_ROW && !((FakeObj*)(Il2CppObject*)me->go)->g[9] && !((FakeObj*)(Il2CppObject*)me->frame)->active, "2707: your own can't: no frame, the pointer goes through"); }
    WcPress(WB_SEAT0 + 1); g_fl.storage = false; Frames(0.3);
    Check(WcHas("Casey\nSandbox\nMute\nWhitelist | Off\nMay not use your resources\nKick\nCan't come back into this lobby\nBan\nCan't join any lobby of yours\nBack") && WcTidy(), "2708: their page: whitelist, kick, ban"); WcDump("Host, pressed on Casey");
    WcPress(WB_PWHITE); Check(WcHas("Whitelist | On") && WcHas("May use your resources") && g_whitelist.all.size() == 1 && !g_whitelist.all[0].name.empty(), "2709: on the whitelist, with their name"); WcPress(WB_PWHITE); Check(WcHas("Whitelist | Off") && g_whitelist.all.empty(), "2710: ...and off again"); WcPress(WB_PWHITE);
    WcPress(WB_KICK); Check(!g_fl.kicked && WcHas("Press again to kick") && WcHas("\nBan\n"), "2711: Kick asks for a second press"); Frames(4.2); Check(WcHas("\nKick\n"), "2712: not pressed again: forgotten");
    WcPress(WB_BAN); WcPress(WB_KICK); Check(!g_fl.kicked && WcHas("Press again to kick") && WcHas("\nBan\n"), "2713: Ban, then Kick: neither yet"); WcPress(WB_KICK); Check(g_fl.kicked == 1 && g_wcp.page == WP_MAIN, "2714: twice: kicked"); g_fl.kicked = 0;
    WcVoice();
    WcPress(WB_SEAT0 + 1); g_fl.names[1] = "Eve"; Frames(0.1); Check(g_wcp.page == WP_MAIN, "2715: somebody else has that seat now: not the page about the one before"); g_fl.names[1] = "Casey"; Frames(0.3);
    // settings
    WcPress(WB_SET); Check(WcHas("Names and Health | On\nVoices of Others") && WcHas("Only the host sees these\nLobby | Private\nWho Can Use My Resources | Whitelist\nShare Belts and Vests | Off\nWhitelist | 1  >\n") && !WcHas("Banned") && !WcHas("Alerts") && !WcHas("Max Players") && !WcHas("Loot") && WcTidy(), "2716: the settings, the host's too: only what's needed, the banned only if there are any");
    WcPress(WB_BELT); { const bool on = BeltMay() && WcHas("Share Belts and Vests | On"); WcPress(WB_BELT); Check(on && !BeltMay() && WcHas("Share Belts and Vests | Off") && WcTidy(), "3765: things on belts and vests: off at first, the host switches it on and off (BELTTAKE_OFF)"); }
    WcDump("Settings, host");
    { MostNext(); const bool two = LobbyMost() == 2 && SwitchNumber("max_players", 9) == 2 && !CoopOpen(); MostNext(); Frames(0.45); const bool three = LobbyMost() == 3 && Has("(2/3)"); MostNext();
      Check(two && three && LobbyMost() == 4 && SwitchNumber("max_players", 9) == 4, "3047: Max Players: 2, 3 and 4 again, and it's remembered"); }
    WcPress(WB_NAMES); WcPress(WB_STORE); WcPress(WB_PUBLIC); Frames(0.3); Check(!NamesShown() && g_fl.storage && g_fl.publics == 1 && WcHas("Names and Health | Off\n") && !WcHas("Whitelist") && !WcFind(WB_WHITE) && WcHas("Going public...") && WcHas("Resources | Everyone"), "2717: each does what it says; open to everyone there's no whitelist to see"); WcPress(WB_NAMES); WcPress(WB_STORE); g_fl.wants = false; Frames(0.3);
    WcPress(WB_WHITE); Check(WcHas(("Can Use Your Resources\n" + g_whitelist.all[0].name + " | Remove\nBack").c_str()) && WcTidy(), "2718: the whitelist"); WcDump("Whitelist"); WcPress(WB_ITEM0); Check(WcHas("Nobody yet") && g_whitelist.all.empty(), "2719: Remove"); WcPress(WB_BACK); Check(g_wcp.page == WP_SET, "2720: Back: the settings");
    for (int i = 0; i < 8; i++) { uint8_t id[16] = {9, (uint8_t)i}; g_banned.add(id, "Player " + std::to_string(i)); }
    Frames(0.3); { const bool there = WcHas("Whitelist | 0  >\nBanned | 8  >\n") && WcTidy(); WcPress(WB_STORE); Check(there && WcHas("Banned Players | 8  >\n") && WcTidy(), "5974: somebody is banned: there's the list, beside the whitelist or alone"); WcPress(WB_STORE); }
    WcPress(WB_BANNED); Check(WcHas("Player 7 | Unban\n") && WcHas("Player 2") && !WcHas("Player 1") && WcHas("Back\nMore") && WcTidy(), "2721: eight banned: the newest first, six at a time"); WcDump("Banned players"); WcPress(WB_MORE); const bool rest = WcHas("Player 1 | Unban\nPlayer 0 | Unban\nBack"); WcPress(WB_ITEM0); WcPress(WB_ITEM0);
    Check(rest && g_banned.all.size() == 6 && g_banned.all[0].name == "Player 2" && WcHas("Player 7") && !WcFind(WB_MORE), "2722: the rest; the one that's pressed is let in again"); WcPress(WB_BACK); WcPress(WB_BACK);
    // back into a run
    g_rbState = RB_WAIT; Frames(0.3); Check(WcReads().find("Go in at the next level | Off\n") == 0 && WcTidy(), "2723: waiting in the Hub: first line, ahead of time"); WcDump("You died, still waiting"); WcPress(WB_GO); Check(g_rbAsk && WcHas("Go in at the next level | On"), "2724: pressed: at the next level by itself"); WcPress(WB_GO); Check(!g_rbAsk, "2725: ...and not after all");
    g_rbState = RB_CLASS; Frames(0.3); Check(WcReads().find("Pick a class in the Hub first\n") == 0 && !WcFind(WB_GO), "2726: no class yet: said, nothing to press"); WcDump("Joined mid-run, no class yet");
    g_rbState = RB_READY; Frames(0.3); const bool back = WcReads().find("Go Back In\n") == 0; g_rbDied = false; Frames(0.3); Check(back && WcReads().find("Join the Run\n") == 0, "2727: now: who died goes back in, who came later joins"); g_rbDied = true; Frames(0.3); WcDump("You died, the others are in a new level"); WcPress(WB_GO); Check(g_rbWent == 1 && !WcFind(WB_GO), "2728: pressed: in, once");
    // the pages of the game
    WcTap(AtPath(bar, "Wearables")); Check(!WcUp() && AtPath(g_wcMenu, "WearablesMenu")->active && !AtPath(WcTabObj(), "Highlight")->active, "2729: Kit: ours goes, theirs is there"); WcTap(WcTabObj()); WcPress(WB_SET); WristOpen(false); Frames(0.1); WristOpen(true); Frames(0.1); WcStill(); Check(WcUp() && g_wcp.page == WP_MAIN, "2730: shut and opened again: from the start");
    Check(!g_wlo.go, "2731: the list on the page Kit isn't there twice"); g_pmGo->active = true; Frames(0.1); Check(!g_pp.made && g_pmCanvas->kids.size() == 5, "2732: nothing of ours in the pause menu"); g_pmGo->active = false;
    // pressed as the page comes up
    { Frames(0.4); WcPiece* p = WcFind(WB_SET); Tap((FakeObj*)(Il2CppObject*)p->go); Frames(0.02); Frames(0.27, [] { return WcFind(WB_BACK) != nullptr; }); if (WcPiece* b = WcFind(WB_BACK)) Tap((FakeObj*)(Il2CppObject*)b->go); Frames(0.05); Check(g_wcp.page == WP_SET, "2733: what comes under the finger with a new page isn't pressed at once"); WcPress(WB_BACK); }
    // the next level, and out
    FakeObj* was = WcTabObj(); Gone(g_wm->go); g_sceneName = "Level"; WcNew(); WristOpen(true); Frames(3); Check(WcTabObj() && WcTabObj() != was && Shown(WcTabObj()), "2734: the next level has another menu: there too"); WcTap(WcTabObj());
    WcFriend(true); WcPress(WB_LEAVE); Check(M_.role == MEET_HOST && WcHas("Close your lobby?") && WcTidy(), "2735: Close lobby asks first"); WcDump("Close lobby"); const int up = g_wcUpdates; M_.s[1].link = nullptr; WcPress(WB_YES); WcFriend(false); Frames(0.1);
    Check(M_.role == MEET_NOBODY && IsHost() && !WcUp() && !Shown(WcTabObj()) && WcTabObj()->up && g_wcUpdates == up + 1 && *(int*)&g_wcHandler->f[0] == 0 && AtPath(g_wcMenu, "WearablesMenu")->active, "2736: Yes: closed; the menu is the game's own again, on Kit");
    Check(WcWide() == "-100 -50 8 1 1 1 1", "3048: ...the tabs and the bell as the game had them");
    std::string log = WristLog(); Check(log.find("Casey") == log.npos && log.find(code) == log.npos && log.find("Sandbox\n") == log.npos, "2737: no name, code or place in the log");
    g_pp.left = false; g_menu = true; g_sceneName = "Menu"; Frames(0.1); MeetGo(MEET_HOST, "", false); M_.nextAsk = NowSec() + 999; Gone(g_wm->go); g_menu = false; g_sceneName = "Level 2"; WcNew(true); WristOpen(true); Frames(3.5);
    Check(g_wcp.bad && !WristCoopHere() && WristLog().find("it's in the pause menu instead") != std::string::npos && g_pp.made == PB_COUNT, "2738: a game update changed the menu: Co-op is in the pause menu instead"); MeetLeave(); }
