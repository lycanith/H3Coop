// pausemenu.inc: a Co-op page in the game's pause menu: the code, who's in, how you're connected, and out of it
// The place across from Unstuck is free: Co-op goes there, and on the page it's Back, as in the main menu
enum : uint8_t { PP_CLOSED = 1, PP_STATUS = 2, PP_ASK = 4, PP_DONE = 8, PP_SET = 16 };
enum { PB_MAIN, PB_LEAVE, PB_SAY, PB_BIG, PB_WHO, PB_WHY, PB_SET, PB_CODE, PB_NAMES, PB_PUBLIC, PB_STORE, PB_KICK, PB_PVP, PB_NOTE, PB_COUNT };
static CoopItem PauseItemOf(int i) {
    switch (i) {
        case PB_MAIN: return {PP_CLOSED | PP_STATUS | PP_ASK | PP_DONE | PP_SET, true, -348.6f, -327.5f, 165, 77.8f, 34};  // Unstuck: +348.6
        case PB_LEAVE: return {PP_STATUS | PP_ASK, true, 0, -316, 398.9f, 110, 46};                                       // the column's lowest
        case PB_SAY: return {PP_STATUS | PP_ASK | PP_DONE, false, 0, 40, 960, 50, 40};
        case PB_BIG: return {PP_STATUS, false, 0, -34, 960, 92, 84};
        case PB_WHO: return {PP_STATUS, false, 0, -104, 960, 42, 30};
        case PB_WHY: return {PP_STATUS | PP_ASK | PP_DONE, false, 0, -152, 900, 50, 26};
        case PB_SET: return {PP_STATUS, true, 0, -217, 398.9f, 78, 40};
        case PB_CODE: return {PP_STATUS, true, 215, -217, 398.9f, 78, 40};
        case PB_NAMES: return {PP_SET, true, 0, 36, 640, 66, 36};
        case PB_PVP: return {PP_SET, true, 0, -37, 640, 66, 36};
        case PB_PUBLIC: return {PP_SET, true, 0, -110, 640, 66, 36};
        case PB_STORE: return {PP_SET, true, 0, -182, 640, 66, 36};
        case PB_KICK: return {PP_SET, true, 0, -255, 640, 66, 36};
        case PB_NOTE: return {PP_SET, false, 0, -329, 500, 72, 26};
    }
    return {};
}
static bool WristCoopHere();  // wristcoop.inc
static const char kTitleScene[] = "extref://footlong.base/SceneDef_StartScreen";  // as the game's own log names it
static struct {
    bool looked = false, ok = false, bad = false;
    size_t offMenu = 0, offButtons = 0;
    Pin menu, go, canvas, column, first;  // the PauseMenu, its object; the canvas's transform; the column's object; the button copied
    CoopThing t[PB_COUNT];
    int made = 0;
    uint8_t page = PP_CLOSED;
    bool hid = false;
    int lay = -1;             // how that page's parts stand (PauseLayOut)
    bool showCode = false;    // a public lobby's code is shown
    bool tried = false;       // public was chosen here: say why it isn't
    int askSeat = 0;          // the question is about sending this one away; 0: about leaving
    std::string askWho, note;
    double noteTill = 0;
    double pagedAt = 0, seen = 0;
    bool left = false;      // out of it in the middle of a level: the role ends in the main menu
    bool wasHost = false, stuck = false;  // for the last page: which side it was; the main menu didn't come
} g_pp;

static bool PauseReady(Il2CppObject* player) {
    if (g_pp.looked) return g_pp.ok;
    g_pp.looked = true;
    if (TEST_SWITCH("PAUSEPAGE_OFF")) {
        LOG("co-op in the pause menu: off (PAUSEPAGE_OFF)");
        return false;
    }
    Il2CppClass* K = FindClass("Footlong", "PauseMenu");
    if (K) g_pp.offButtons = FieldOff(K, "buttons");
    g_pp.offMenu = FieldOff(il2cpp_object_get_class(player), "PauseMenu");
    g_pp.ok = CoopMenuReady() && g_pp.offButtons && g_pp.offMenu;
    LOG("co-op in the pause menu: %s", g_pp.ok ? "available" : "missing");
    return g_pp.ok;
}
static void PauseGone() {
    for (auto& t : g_pp.t) {
        t.go = nullptr, t.title = nullptr, t.sub = nullptr, t.press = nullptr;
        t = CoopThing();
    }
    g_pp.menu = nullptr, g_pp.go = nullptr, g_pp.canvas = nullptr, g_pp.column = nullptr, g_pp.first = nullptr;
    g_pp.made = 0;
    g_pp.page = PP_CLOSED;
    g_pp.hid = g_pp.showCode = g_pp.tried = false;
    g_pp.lay = -1;
}
static bool PauseSettings() {
    static const bool off = TEST_SWITCH("PAUSESET_OFF");
    return !off;
}
static Il2CppObject* NamesText() {  // names.inc copies it: the writing of the menu's first button
    if (!CM.textType || !g_pp.menu || !UAlive(g_pp.menu) || !UAlive(g_pp.first)) return nullptr;
    void* texts = GetComponentsDeep(g_pp.first, CM.textType);
    return texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
}
static bool PauseMake(int i) {
    CoopItem it = PauseItemOf(i);
    CoopThing& t = g_pp.t[i];
    t.made = true;
    void* texts = GetComponentsDeep(g_pp.first, CM.textType);
    Il2CppObject* src = texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
    if (!UAlive(src) || !NurseryReady()) return false;
    Il2CppObject* go = CoopClone(it.button ? (Il2CppObject*)g_pp.first : CallObj0(H.mCompGameObject, src), CoopRect(g_nursery));
    if (!UAlive(go)) return false;
    t.go = go;
    SetActive(go, false);
    texts = GetComponentsDeep(go, CM.textType);
    Il2CppObject* title = texts && il2cpp_array_length(texts) ? (Il2CppObject*)ArrayAt(texts, 0) : nullptr;
    if (!UAlive(title) || !CoopFont(title, it.font)) return false;
    t.title = title;
    bool stay = false;
    if (it.button) {
        Il2CppObject* marker = il2cpp_object_new(CM.Go);
        void* na[1] = {il2cpp_string_new("H3Coop pressed")};
        if (!marker || !SafeCall(CM.goCtor, marker, na, "a pause menu button's click")) return false;
        t.press = marker;
        SetActive(marker, false);
        void* pa[2] = {CoopRect(go), &stay};
        if (!SafeCall(g_mSetParent, CoopRect(marker), pa, "a pause menu button's click") || !CoopRewire(go, marker) ||
            !CoopPut(CallObj0(H.mCompTransform, title), true, 0, 0, -20, -12))
            return false;
    }
    if (CM.setName) {
        char name[32];
        snprintf(name, sizeof(name), "H3Coop %d", i);
        void* na[1] = {il2cpp_string_new(name)};
        SafeCall(CM.setName, go, na, "naming a pause menu button");
    }
    void* pa[2] = {(Il2CppObject*)g_pp.canvas, &stay};
    if (!SafeCall(g_mSetParent, CoopRect(go), pa, "placing a pause menu button") || !CoopPut(CoopRect(go), false, it.x, it.y, it.w, it.h)) return false;
    if (Il2CppObject* at = SafeInvoke(CM.getSib, CoopRect(g_pp.column), nullptr, "placing a pause menu button")) {
        int n = *(int*)((char*)at + 0x10);
        void* sa[1] = {&n};
        SafeCall(CM.setSib, CoopRect(go), sa, "placing a pause menu button");
    }
    return true;
}

// ==== what it says ====
static const char* PauseWay() {  // how the friend's game is reached (meet.inc notes it when the way is there)
    int best = 0;
    for (auto& s : M_.s)
        if (MeetLinkUp(s.link)) best = std::max(best, (int)s.way);
    return best == 1 ? TX("Direct connection") : best == 2 ? TX("Same home network") : best == 3 ? TX("Connection by detour") : "";
}
static std::string PauseName(int seat) { return CoopPlain(PlayerName(seat)); }
static int PauseGuest() { return M_.role == MEET_HOST && !M_.stopped && LobbyHere() > 1 ? NamesSeat() : 0; }  // the host: whose seat is taken; 0: nobody's
static CoopWords PauseWordsNow() {
    const bool host = M_.role == MEET_HOST, open = CoopOpen(), list = !host && g_lm.byList;
    std::string code = !M_.stopped && M_.code.size() == 6 && (!host || !M_.token.empty()) ? CoopCode(M_.code) : "";
    if (list || (open && !g_pp.showCode)) code = TX("Public Lobby");
    std::string brief = TF("Players: {1} of {2}", {std::to_string(LobbyHere()), std::to_string(LobbyMost())});
    if (!M_.stopped) {  // who, as far as this game knows
        if (FriendsIn() > 1) {
            const char* sep = ": ";
            for (auto& r : WristRows()) brief += sep + (r.me ? TF("{1} (you)", {PauseName(r.seat)}) : PauseName(r.seat)), sep = ", ";
        } else if (host) brief += ": " + TF("{1} (you)", {PauseName(0)}) + (PauseGuest() ? ", " + PauseName(PauseGuest()) : "");
        else if (M_.say == MS_CONNECTED && MySeat()) brief += ": " + PauseName(0) + ", " + TF("{1} (you)", {PauseName(MySeat())});
    }
    if (M_.say == MS_CONNECTED && *PauseWay()) brief += std::string("     ") + PauseWay();
    const char* hidden = g_pp.showCode ? TX("Anybody with this code can join.") : TX("The code is hidden.");
    switch (M_.say) {
        case MS_CONNECTED:
            return host ? CoopWords{FriendsIn() > 1 ? TF("You're host. {1} others are in.", {std::to_string(FriendsIn())}) : TF("You're host. {1} is in.", {PauseName(PauseGuest())}), code, open ? hidden : TX("They can rejoin with the same code."), brief}
                        : CoopWords{TF("You're in {1}'s lobby.", {PauseName(0)}), code, TX("Your own save isn't changed."), brief};
        case MS_WAITING: return open ? CoopWords{LobbyIsPublic() ? TX("Your lobby is public. Nobody has joined yet.") : TX("Making your lobby public..."), code, hidden, brief}
                                     : CoopWords{TX("Share this code:"), code, TX("Others type it in under Linked in the main menu."), brief};
        case MS_ASKING: return {TX("Getting a code..."), " ", "", brief};
        case MS_CONNECTING: return {host ? TX("Somebody is joining. Connecting...") : TX("Connecting..."), code, "", brief};
        case MS_LOST: return {TX("The connection was lost."), code, TX("Trying again..."), brief};
        case MS_GONE: return {TX("The host's lobby isn't there right now."), code, M_.stopped ? "" : TX("You'll rejoin when they're back."), brief};
    }
    CoopWords w = CoopWordsNow();  // what went wrong: as in the main menu
    return {w.say, code.empty() ? w.big : code, w.why, brief};
}
static std::string PauseNote(double now) {
    if (now < g_pp.noteTill) return g_pp.note;
    if (M_.role == MEET_JOIN) return M_.say != MS_CONNECTED ? "" : HostLetsStorage() ? TX("You may use the host's resources.") : TX("The host isn't sharing resources.");
    if (g_pp.tried && !CoopOpen()) return CoopLobbyWhy(g_lobbySay);
    return "";
}
static void PauseWrite(double now) {
    auto put = [](int i, const std::string& s) {
        if (g_pp.t[i].go) CoopText(g_pp.t[i].title, g_pp.t[i].text, s.empty() ? " " : s);
    };
    const bool host = M_.role == MEET_HOST;
    put(PB_MAIN, g_pp.page == PP_CLOSED ? TX("Linked") : TX("Back"));
    if (g_pp.page == PP_STATUS) {
        CoopWords w = PauseWordsNow();
        put(PB_SAY, w.say), put(PB_BIG, w.big), put(PB_WHO, w.brief), put(PB_WHY, w.why);
        put(PB_LEAVE, host ? TX("Close Your Lobby") : TX("Leave"));
        put(PB_SET, TX("Settings"));
        put(PB_CODE, g_pp.showCode ? TX("Hide the Code") : TX("Show the Code"));
    } else if (g_pp.page == PP_SET) {
        put(PB_NAMES, NamesShown() ? TX("Names and health: on") : TX("Names and health: off"));
        put(PB_PVP, PvpWords(PauseName(host ? std::max(1, PauseGuest()) : 0)));
        put(PB_PUBLIC, LobbyIsPublic() ? TX("This lobby: public") : LobbyWantsPublic() ? TX("This lobby: going public...") : TX("This lobby: private"));
        put(PB_STORE, HostEveryone() ? TX("Guests use my resources: on") : TX("Guests use my resources: off"));
        if (int k = PauseGuest()) put(PB_KICK, TF("Kick {1}", {PauseName(k)}));
        put(PB_NOTE, PauseNote(now));
    } else if (g_pp.page == PP_ASK && g_pp.askSeat) {
        put(PB_SAY, TF("Kick {1}?", {g_pp.askWho}));
        put(PB_WHY, PieceOn("KICKBACK_OFF") ? TX("They can join again. To keep them out, ban them.") : TX("They can't come back into this lobby."));
        put(PB_LEAVE, TX("Yes, kick"));
    } else if (g_pp.page == PP_ASK) {
        put(PB_SAY, host ? TX("Close your lobby?") : TX("Leave this lobby?"));
        put(PB_WHY, host ? TX("Everybody else is disconnected, and the code is gone.")
                    : g_lm.byList ? TX("You go to the main menu. Your own save isn't changed.")
                         : TX("You go to the main menu. The same code brings you back."));
        put(PB_LEAVE, host ? TX("Yes, close it") : TX("Yes, leave"));
    } else if (g_pp.page == PP_DONE) {
        put(PB_SAY, g_pp.wasHost ? TX("Your lobby is closed.") : TX("You've left the lobby."));
        put(PB_WHY, g_pp.wasHost ? TX("You're playing alone now.") : g_pp.stuck ? TX("Please go to the main menu yourself: Return To Hub, then Return To Title.") : TX("On to the main menu..."));
    }
}
static bool PauseWant(int i) {
    if (!(PauseItemOf(i).pages & g_pp.page) || WristCoopHere() || (M_.role == MEET_NOBODY && g_pp.page != PP_DONE)) return false;
    const bool host = M_.role == MEET_HOST && !M_.stopped;
    switch (i) {
        case PB_SET: return PauseSettings();
        case PB_CODE: return PauseSettings() && host && CoopOpen() && !M_.token.empty();
        case PB_NAMES: return !NameTagsOff();
        case PB_PVP: return PvpThere() && !M_.stopped;
        case PB_PUBLIC: return host && CoopLobbies();
        case PB_STORE: return host && g_cfg.shareEconomy && !TEST_SWITCH("HOSTSET_OFF");
        case PB_KICK: return PauseGuest() != 0;
    }
    return true;
}
// Two buttons stand beside each other, one in the middle; without a code the explanation has more room, and stands higher
static void PauseLayOut() {
    const int up = (g_pp.page & (PP_ASK | PP_DONE)) != 0, lay = up | (PauseWant(PB_CODE) ? 2 : 0);
    if (lay == g_pp.lay || !(g_pp.page & (PP_STATUS | PP_ASK | PP_DONE))) return;
    g_pp.lay = lay;
    CoopItem why = PauseItemOf(PB_WHY), set = PauseItemOf(PB_SET);
    if (UAlive(g_pp.t[PB_WHY].go)) CoopPut(CoopRect(g_pp.t[PB_WHY].go), false, why.x, up ? -100.f : why.y, why.w, up ? 120.f : why.h);
    if (UAlive(g_pp.t[PB_SET].go)) CoopPut(CoopRect(g_pp.t[PB_SET].go), false, lay & 2 ? -215.f : set.x, set.y, set.w, set.h);
}

// ==== out of it ====
static void ForgetFriend();  // h3coop.cpp
static void PauseLeave(double now) {
    const bool host = M_.role == MEET_HOST;
    g_pp.wasHost = host, g_pp.stuck = false;
    g_pp.left = true;
    if (!host) {
        EC.wantHub = false;  // no other place meanwhile
        g_pp.stuck = !R.startOk || g_here.loading || !LoadScene(kTitleScene, 0, false);
    }
    MeetGoodbye();
    MeetClear(true);                // tells the meeting point too: the seat, or the room, is free
    if (host) MeetForgetRoom();     // a joiner may come back: "Back to last lobby"
    g_iLeave = !host;
    EachFriend([] { ForgetFriend(); });
    g_iLeave = false;
    LOG("co-op in the menu: %s", host ? "you closed your lobby, and play on alone" : g_pp.stuck ? "you left, but the main menu couldn't be loaded" : "you left; on to the main menu");
}
static void PauseLeft() {  // in the main menu: now the role may end
    if (!g_pp.left) return;
    g_pp.left = false;
    if (M_.role == MEET_NOBODY) CoopRole(Config::OFF);
}
// You were in your save, and now the main menu is there
static double g_titleAway = 0;  // since when it wasn't the main menu
static void TitleLeave(bool menu, double now) {
    static const bool off = TEST_SWITCH("TITLELEAVE_OFF");
    g_atTitle = menu;
    if (!menu) {
        if (!g_titleAway) g_titleAway = now;
        return;
    }
    const bool back = g_titleAway && now - g_titleAway > 2;
    g_titleAway = 0;
    if (off || !back || M_.role == MEET_NOBODY) return;
    const bool host = M_.role == MEET_HOST;
    MeetGoodbye();
    if (host && !M_.stopped && !M_.token.empty()) MeetRemember(now);
    MeetClear(true);
    if (host) g_meetLeaveCode.clear(), g_meetLeaveToken.clear();  // the room stays, for "Back to last lobby"; a new Host closes it
    CoopRole(Config::OFF);
    LOG("co-op: you quit to the title, so you're disconnected%s", MeetCanReturn() != MEET_NOBODY ? "; \"Back to last lobby\" is there" : "");
}
static void PausePage(uint8_t p, double now) { g_pp.page = p, g_pp.pagedAt = now; }
static void PausePublic(bool on) {
    g_pp.tried = g_lm.open = on, g_pp.showCode = false, g_codeShow = -1;
    LOG("co-op in the menu: your lobby shall be %s", on ? "public" : "private");
    LobbyPublic(on);
}
static void PausePressed(int i, double now) {
    if (i == PB_MAIN) {
        const uint8_t p = g_pp.page;
        return PausePage(p == PP_CLOSED || p == PP_SET ? PP_STATUS : p == PP_ASK ? g_pp.askSeat ? PP_SET : PP_STATUS : PP_CLOSED, now);
    }
    if (i == PB_LEAVE && now - g_pp.pagedAt < 0.5) return;  // "Yes" comes where "Leave" was: not by pressing twice
    switch (i) {
        case PB_SET: PausePage(PP_SET, now); break;
        case PB_CODE: g_pp.showCode = !g_pp.showCode; break;
        case PB_NAMES: NamesShow(!NamesShown()); break;
        case PB_PUBLIC: PausePublic(!CoopOpen()); break;
        case PB_PVP: PvpSet(!PV.mine); break;
        case PB_STORE: HostSetStorage(!HostEveryone()); break;
        case PB_KICK:
            g_pp.askSeat = PauseGuest(), g_pp.askWho = PauseName(g_pp.askSeat);
            if (g_pp.askSeat) PausePage(PP_ASK, now);
            break;
        case PB_LEAVE:
            if (g_pp.page == PP_STATUS) g_pp.askSeat = 0, PausePage(PP_ASK, now);
            else if (g_pp.page == PP_ASK && g_pp.askSeat) {
                LOG("co-op in the pause menu: player %d is sent away", g_pp.askSeat);
                LobbyKick(g_pp.askSeat);
                g_pp.note = TF("{1} was kicked", {g_pp.askWho}), g_pp.noteTill = now + 8;
                PausePage(PP_SET, now);
            } else if (g_pp.page == PP_ASK) PauseLeave(now), PausePage(PP_DONE, now);
            break;
    }
}
// What changed elsewhere while the page is open
static void PauseChanged(double now) {
    if ((M_.role == MEET_NOBODY && g_pp.page != PP_DONE) || WristCoopHere()) g_pp.page = PP_CLOSED;
    if (g_pp.page == PP_ASK && g_pp.askSeat && (PauseGuest() != g_pp.askSeat || PauseName(g_pp.askSeat) != g_pp.askWho)) PausePage(PP_SET, now);
    if (!CoopOpen()) g_pp.showCode = false;
}

static void OutNote(bool banned) {  // before the names are forgotten
    if (!PieceOn("THROWNOUT_OFF") || g_out.why) return;
    const std::string who = g_names.theirs[0].empty() ? "" : PlayerName(0);
    g_out = {}, g_out.why = banned ? OUT_BANNED : OUT_KICKED, g_out.who = who;
}
// The host kicked or banned you: out of their level at once, and in the main menu nothing of co-op is left but the words
static void NoticeSay(const std::string& text, double seconds);  // notice.inc
// 0.65 The host's game is gone for a minute (crashed, no internet) while you're in a level
static bool OutLost(bool closed = false) {  // closed: they said goodbye (closed the lobby, quit to the title)
    if (!PieceOn("HOSTLOST_OFF") || g_atTitle || !R.startOk || M_.role != MEET_JOIN) return false;
    if (g_out.why) return true;
    const std::string who = g_names.theirs[0].empty() ? "" : PlayerName(0);
    g_out = {}, g_out.why = closed ? OUT_CLOSED : OUT_LOST, g_out.who = who;
    LOG("co-op: %s: back to the main menu, with your own save", closed ? "the host has left" : "nothing from the host for a minute");
    return true;
}
static void OutFrame(bool menu, double now) {
    if (!g_out.why) return;
    if (!menu) {
        if (M_.role == MEET_NOBODY) return void(g_out = {});  // it's over already, and this is a game of your own, whether you pressed OK or not
        if (!g_out.said) g_out.said = true, NoticeSay(CoopWordsNow().say, 8);
        EC.wantHub = false;
        if (!R.startOk || g_here.loading || now < g_out.next) return;
        g_out.next = now + 4;  // asked again until the menu is there
        const bool goes = LoadScene(kTitleScene, 0, false);
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("co-op: the host has %s you: on to the main menu%s", g_out.why == OUT_BANNED ? "banned" : g_out.why == OUT_LOST ? "lost" : g_out.why == OUT_CLOSED ? "left" : "kicked", goes ? "" : " (it couldn't be loaded yet)");
        return;
    }
    const bool lost = g_out.why == OUT_LOST || g_out.why == OUT_CLOSED;
    if (M_.role != MEET_JOIN || (!M_.stopped && !lost)) return;
    if (lost) MeetGoodbye();
    MeetClear(lost);
    CoopRole(Config::OFF);
    LOG("co-op: %s, so it's over: your own save is back", lost ? "the host is gone" : "you were sent away");
}
static void PauseMenuFrame(Il2CppObject* player, bool menu, double now) {
    OutFrame(menu, now);
    TitleLeave(menu, now);
    if (menu) {
        if (g_pp.menu) PauseGone();
        g_pp.bad = false;
        return PauseLeft();
    }
    if (g_pp.bad || (M_.role == MEET_NOBODY && !g_pp.menu)) return;
    if (!PauseReady(player)) return;
    Il2CppObject* pm = RefAt(player, g_pp.offMenu);
    if (g_pp.menu && (pm != (Il2CppObject*)g_pp.menu || !UAlive(g_pp.menu) || !UAlive(g_pp.canvas) || !UAlive(g_pp.column) || !UAlive(g_pp.first))) PauseGone();
    if (!g_pp.menu) {
        if (!UAlive(pm)) return void(g_pp.seen = 0);
        if (!g_pp.seen) g_pp.seen = now;
        if (now - g_pp.seen < 1.5) return;  // not into the middle of a level's start
        g_pp.seen = 0;
        void* arr = (void*)RefAt(pm, g_pp.offButtons);
        Il2CppObject* first = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
        Il2CppObject* column = UAlive(first) ? CallObj0(H.mGetParent, CoopRect(first)) : nullptr;
        Il2CppObject* canvas = UAlive(column) ? CallObj0(H.mGetParent, column) : nullptr;
        if (!UAlive(canvas)) {
            g_pp.bad = true;
            LOG("co-op in the pause menu: the menu isn't built as expected; left as it is");
            return;
        }
        g_pp.menu = pm, g_pp.first = first, g_pp.canvas = canvas;
        g_pp.go = CallObj0(H.mCompGameObject, pm), g_pp.column = CallObj0(H.mCompGameObject, column);
    }
    if (g_pp.made < PB_COUNT && WristCoopHere()) return;
    if (g_pp.made < PB_COUNT) {  // one a frame
        int i = g_pp.made++;
        if (!PauseMake(i)) {
            LOG("co-op in the pause menu: part %d couldn't be made; the menu stays as the game made it", i);
            for (auto& t : g_pp.t)
                if (UAlive(t.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(t.go, H.mDestroyImmediate);
            PauseGone();
            g_pp.bad = true;
        } else if (g_pp.made == PB_COUNT) LOG("co-op in the pause menu: there, %d parts", PB_COUNT);
        return;
    }
    if (!GoActive(g_pp.go)) {  // shut: it opens as the game made it
        for (auto& t : g_pp.t)
            if (t.press && UAlive(t.press) && GoActive(t.press)) SetActive(t.press, false);
        g_pp.page = PP_CLOSED;
        g_pp.showCode = g_pp.tried = false;
        g_pp.noteTill = 0;
    } else {
        PauseChanged(now);  // first: a "yes" is only good for the one it was asked about
        for (int i = 0; i < PB_COUNT; i++) {
            CoopThing& t = g_pp.t[i];
            if (!t.on || !t.press || !UAlive(t.press) || !GoActive(t.press)) continue;
            SetActive(t.press, false);
            PausePressed(i, now);
            break;
        }
    }
    PauseChanged(now);
    PauseWrite(now);
    PauseLayOut();
    for (int i = 0; i < PB_COUNT; i++) {
        CoopThing& t = g_pp.t[i];
        bool want = PauseWant(i);
        if (want == t.on || !UAlive(t.go)) continue;
        t.on = want;
        if (t.press && UAlive(t.press)) SetActive(t.press, false);
        SetActive(t.go, want);
    }
    bool hide = g_pp.page != PP_CLOSED;
    if (hide != g_pp.hid) {
        g_pp.hid = hide;
        SetActive(g_pp.column, !hide);
    }
}
