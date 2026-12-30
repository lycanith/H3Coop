// notice.inc: a short line of text low in view for a few seconds: who came, left, went elsewhere or was sent away
// Writing and plate are copies of the pause menu's, on a canvas of their own
struct NoticeWait { std::string text; double secs, at, age; };  // age: seconds in which it could have been seen
struct NoticeUp {
    std::string text;
    double left;
    int slot;                      // which of the three writings
    float alpha = 0, y = 0;
};
static struct {
    bool looked = false, ok = false, bad = false, told = false, none = false, on = false;
    const MethodInfo* find = nullptr;
    Il2CppObject* graphicType = nullptr;
    std::vector<NoticeWait> wait;
    std::vector<NoticeUp> up;      // the newest last
    std::string last[4];           // said a moment ago
    double lastAt[4] = {};
    int lastN = 0;
    Pin from, go, tr, plate, platePen;
    struct { Pin tr, text, pen; std::string says; float alpha = -1, y = -1; } slot[3];
    float plateAlpha = -1, plateW = 0, plateH = 0;
    double was = 0, lookAt = 0, sceneAt = 0;
    uint32_t scene = 0;
    float yaw = 0, pitch = 0;
    bool aimed = false;
} g_no;
static const char kNoticeWhat[] = "a line in view";
static const float kNoticeLine = 58, kNoticeScale = 0.0008f;  // letters about 2.3 cm high at 1.2 m
static bool NoticeOff() {
    static const bool off = TEST_SWITCH("NOTICE_OFF");
    return off;
}
#ifdef MENU_TEST
static std::vector<std::string> g_noticeSaid;
#endif
static void NoticeSay(const std::string& text, double seconds) {
    if (NoticeOff() || text.empty()) return;
    const double now = NowSec();
    for (int i = 0; i < 4; i++)
        if (g_no.last[i] == text && now - g_no.lastAt[i] < 3) return;
    g_no.last[g_no.lastN] = text, g_no.lastAt[g_no.lastN] = now, g_no.lastN = (g_no.lastN + 1) & 3;
#ifdef MENU_TEST
    g_noticeSaid.push_back(text);
#endif
    if (g_no.wait.size() >= 12) g_no.wait.erase(g_no.wait.begin());
    g_no.wait.push_back({text, fmax(1, fmin(30, seconds)), now, 0});
}

// 0.70: the wrist menu's own sound for "done"
static void NoticeSound() {
    static size_t off = 0;
    static bool tried = false;
    if (!UAlive(g_wrc.menu) || !PieceOn("ALERTSOUND_OFF")) return;
    if (!tried) tried = true, off = FieldOff(FindClass("Footlong", "WristMenuManager"), "confirmSound");
    if (!off) return;
    const bool ok = PlayEventAt(g_wrc.menu, (const uint8_t*)(Il2CppObject*)g_wrc.menu + off, "an alert");
    static int logs = 0;
    if (LogMore(logs, 5)) LOG("an alert with a sound: %s", ok ? "played" : "the game gave nothing to play");
}

// ==== the thing itself ====
static bool NoticeReady() {
    if (g_no.looked) return g_no.ok;
    g_no.looked = true;
    g_no.graphicType = TypeObj(FindClass("UnityEngine.UI", "Graphic"));
    g_no.find = FindMethod(U.Transform, "Find", 1);
    g_no.ok = NamesReady() && CoopMenuReady() && U.mPlayerHead;
    LOG("lines in view: %s%s", g_no.ok ? "available" : "missing", g_no.graphicType && g_no.find ? "" : ", without a plate behind them");
    return g_no.ok;
}
static void NoticeGone() {
    if (UAlive(g_no.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(g_no.go, H.mDestroyImmediate);
    g_no.from = nullptr, g_no.go = nullptr, g_no.tr = nullptr, g_no.plate = nullptr, g_no.platePen = nullptr;
    for (auto& s : g_no.slot) s.tr = nullptr, s.text = nullptr, s.pen = nullptr, s.says.clear(), s.alpha = s.y = -1;
    g_no.plateAlpha = -1, g_no.plateW = g_no.plateH = 0;
    g_no.on = false;
}
static bool NoticeAlive() {
    bool ok = UAlive(g_no.go) && UAlive(g_no.from) && UAlive(g_no.tr) && (!g_no.plate || (UAlive(g_no.plate) && UAlive(g_no.platePen)));
    for (auto& s : g_no.slot) ok = ok && UAlive(s.tr) && UAlive(s.text) && UAlive(s.pen);
    return ok;
}
static Il2CppObject* NoticeWords(Il2CppObject* go) {
    void* t = GetComponentsDeep(go, g_nm.textType);
    Il2CppObject* w = t && il2cpp_array_length(t) ? (Il2CppObject*)ArrayAt(t, 0) : nullptr;
    return UAlive(w) ? w : nullptr;
}
static bool NoticeInto(Il2CppObject* go) {
    bool stay = false;
    void* a[2] = {(Il2CppObject*)g_no.tr, &stay};
    return SafeCall(g_mSetParent, CoopRect(go), a, kNoticeWhat) && CoopPut(CoopRect(go), false, 0, 0, 900, kNoticeLine);
}
static void NoticePlate() {  // the dark piece behind the pause menu
    Il2CppObject* canvas = g_pp.canvas;
    if (!g_no.graphicType || !g_no.find || !UAlive(canvas)) return;
    void* a[1] = {il2cpp_string_new("shadow")};
    Il2CppObject* t = SafeInvoke(g_no.find, canvas, a, kNoticeWhat);  // the canvas is its Transform already
    if (!UAlive(t)) return;
    Il2CppObject* go = CoopClone(CallObj0(H.mCompGameObject, t), CoopRect(g_nursery));
    if (!UAlive(go)) return;
    void* all = GetComponentsDeep(go, g_no.graphicType);
    Il2CppObject* image = all && il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, 0) : nullptr;
    Il2CppObject* pen = UAlive(image) ? SafeInvoke(g_nm.paint, image, nullptr, kNoticeWhat) : nullptr;
    if (!UAlive(pen) || !NoticeInto(go)) return ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(go, H.mDestroyImmediate);
    SetActive(go, true);
    g_no.plate = go, g_no.platePen = pen;
}
static bool NoticeMake(Il2CppObject* src) {
    if (!NurseryReady()) return false;
    Il2CppObject *words = CallObj0(H.mCompGameObject, src), *root = CoopClone(words, CoopRect(g_nursery));
    if (!UAlive(root)) return false;
    g_no.from = src, g_no.go = root, g_no.tr = CoopRect(root);
    SetActive(root, false);
    Il2CppObject* blank = NoticeWords(root);  // it only holds the others, so that the plate is drawn before the writing
    void *none[1] = {il2cpp_string_new("")}, *out[2];
    bool stay = false;
    out[0] = nullptr, out[1] = &stay;
    if (!blank || !SafeCall(g_nm.setText, blank, none, kNoticeWhat) || !WorldCanvas(root, kNoticeWhat)) return false;
    NoticePlate();
    for (auto& s : g_no.slot) {
        Il2CppObject* go = CoopClone(words, CoopRect(g_nursery));
        Il2CppObject* text = UAlive(go) ? NoticeWords(go) : nullptr;
        if (!text) return false;
        if (!CoopFont(text, 42) || !SafeCall(g_nm.setText, text, none, kNoticeWhat) || !NoticeInto(go)) return false;
        SetActive(go, true);
        s.tr = CoopRect(go), s.text = text, s.pen = SafeInvoke(g_nm.paint, text, nullptr, kNoticeWhat);
        if (!UAlive(s.pen)) return false;
    }
    return SafeCall(g_mSetParent, g_no.tr, out, kNoticeWhat);  // out of the switched-off holder: it stays where no level takes it
}
static void NoticeOn(bool on) {
    if (g_no.on == on) return;
    g_no.on = on;
    if (UAlive(g_no.go)) SetActive(g_no.go, on);
    for (auto& s : g_no.slot) s.alpha = -1;  // said anew when it's back
    g_no.plateAlpha = -1;
    if (!on) g_no.aimed = false;
}
// How wide a line is: the letters' average width in this writing, as WristCut has it
static float NoticeWide(const std::string& s) {
    float w = 0;
    for (unsigned char c : s)
        if ((c & 0xc0) != 0x80) w += 42 * (c >= 0x80 ? 0.9f : (c >= 'A' && c <= 'Z') || c == 'm' || c == 'w' ? 0.64f : 0.46f);
    return fminf(w, 900);
}
static float NoticeTurn(float a) { return a - 6.2831853f * roundf(a / 6.2831853f); }
static void NoticePlace(Il2CppObject* player, float dt) {
    const Pose head = ReadPose(CallObj0(U.mPlayerHead, player));
    const Vec3 f = QRot({head.qx, head.qy, head.qz, head.qw}, {0, 0, 1});
    if (!isfinite(head.px) || !isfinite(head.py) || !isfinite(head.pz) || !isfinite(f.x) || !isfinite(f.y) || !isfinite(f.z)) return;
    // looking straight up or down there's no "ahead": the last one stays
    const float yaw = fabsf(f.y) < 0.95f || !g_no.aimed ? atan2f(f.x, f.z) : g_no.yaw;
    const float pitch = fmaxf(-1.05f, fminf(0.7f, asinf(fmaxf(-1, fminf(1, f.y))) - 0.35f));
    const float k = g_no.aimed ? 1 - expf(-dt / 0.3f) : 1;
    g_no.yaw = NoticeTurn(g_no.yaw + NoticeTurn(yaw - g_no.yaw) * k);
    g_no.pitch += (pitch - g_no.pitch) * k;
    g_no.aimed = true;
    const Vec3 way = {sinf(g_no.yaw) * cosf(g_no.pitch), sinf(g_no.pitch), cosf(g_no.yaw) * cosf(g_no.pitch)};
    SetPosRot(g_no.tr, {head.px + way.x * 1.2f, head.py + way.y * 1.2f, head.pz + way.z * 1.2f}, QMul(YawQuat(g_no.yaw), QPitch(-g_no.pitch)));
}
static void NoticeDraw(float dt) {
    float wide = 0, high = 0, most = 0;
    for (size_t i = 0; i < g_no.up.size(); i++) {
        NoticeUp& u = g_no.up[i];
        auto& s = g_no.slot[u.slot];
        const float to = kNoticeLine * (g_no.up.size() - 1 - i);
        u.y = fabsf(u.y - to) < 0.5f ? to : u.y + (to - u.y) * fminf(1, dt * 12);
        CoopText(s.text, s.says, u.text);
        if (u.y != s.y) {
            s.y = u.y;
            Vec2 at = {0, u.y};
            void* a[1] = {&at};
            SafeCall(CM.pos, s.tr, a, kNoticeWhat);
        }
        const float alpha = roundf(u.alpha * 16) / 16;  // only a new step is told to the game
        if (alpha != s.alpha) s.alpha = alpha, WorldTint(s.pen, alpha, kNoticeWhat);
        wide = fmaxf(wide, NoticeWide(u.text)), high = fmaxf(high, u.y), most = fmaxf(most, u.alpha);
    }
    for (int i = 0; i < 3; i++) {
        bool used = false;
        for (auto& u : g_no.up) used |= u.slot == i;
        if (!used && g_no.slot[i].alpha != 0) g_no.slot[i].alpha = 0, WorldTint(g_no.slot[i].pen, 0, kNoticeWhat);
    }
    if (!g_no.plate) return;
    wide += 70, high += kNoticeLine + 14;
    if (fabsf(wide - g_no.plateW) > 1 || fabsf(high - g_no.plateH) > 1) {
        g_no.plateW = wide, g_no.plateH = high;
        CoopPut(CoopRect(g_no.plate), false, 0, (high - kNoticeLine - 14) / 2, wide, high);
    }
    const float alpha = roundf(most * 16) / 16 * 0.7f;
    if (alpha != g_no.plateAlpha) g_no.plateAlpha = alpha, WorldTint(g_no.platePen, alpha, kNoticeWhat);
}
static void NoticeWhoFrame(double now);
static void NoticeFrame(Il2CppObject* player, uint32_t scene, bool menu, double now) {
    if (NoticeOff()) return;
    NoticeWhoFrame(now);
    if (scene != g_no.scene) g_no.scene = scene, g_no.sceneAt = now;
    if (g_no.wait.empty() && g_no.up.empty()) return void(g_no.was = 0);
    const float dt = g_no.was && now - g_no.was < 0.1 ? (float)(now - g_no.was) : 0.011f;
    g_no.was = now;
    const bool sees = !menu && !g_localPaused && !g_here.loading && !(g_here.fac && g_here.state == 0) && now - g_no.sceneAt > 2.5;
    for (size_t i = 0; i < g_no.wait.size();) {
        NoticeWait& w = g_no.wait[i];
        if (sees) w.age += dt;
        if (w.age <= 10 && now - w.at <= 60) {
            i++;
            continue;
        }
        if (sees && !g_no.go && !g_no.none) g_no.none = true, LOG("lines in view: the pause menu's writing isn't known here yet: not shown");
        g_no.wait.erase(g_no.wait.begin() + i);
    }
    if (!sees) return NoticeOn(false);
    if (g_no.bad || !NoticeReady()) {
        g_no.bad = true;
        g_no.wait.clear(), g_no.up.clear();
        return;
    }
    if (g_no.go && !NoticeAlive()) NoticeGone();
    if (!g_no.go) {
        if (now - g_no.lookAt < 0.5) return;
        g_no.lookAt = now;
        Il2CppObject* src = NamesText();
        if (!UAlive(src)) return;
        if (!NoticeMake(src)) {
            NoticeGone();
            g_no.bad = true;
            LOG("lines in view: couldn't be made; there are none");
            return;
        }
        LOG("lines in view: made, from the pause menu's own writing%s", g_no.plate ? "" : ", without a plate");
    }
    while (!g_no.wait.empty() && g_no.up.size() < 3) {
        NoticeUp u = {g_no.wait[0].text, g_no.wait[0].secs, 0};
        for (bool used = true; used; u.slot += used) {
            used = false;
            for (auto& o : g_no.up) used |= o.slot == u.slot;
        }
        g_no.up.push_back(u);
        g_no.wait.erase(g_no.wait.begin());
    }
    for (size_t i = 0; i < g_no.up.size();) {
        NoticeUp& u = g_no.up[i];
        u.left -= dt;
        u.alpha = u.left > 0 ? fminf(1, u.alpha + dt / 0.2f) : fmaxf(0, u.alpha - dt / 0.2f);
        if (u.left <= 0 && u.alpha <= 0) g_no.up.erase(g_no.up.begin() + i);
        else i++;
    }
    if (g_no.up.empty()) return NoticeOn(false);
    if (!g_no.on) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(g_no.tr, {kNoticeScale, kNoticeScale, kNoticeScale}, U.mSetLocalScale);
    NoticePlace(player, dt);
    NoticeOn(true);
    NoticeDraw(dt);
    if (!g_no.told) g_no.told = true, LOG("lines in view: one is shown");
}

// ==== who came, left, went elsewhere: each of the others by their seat ====
enum : uint8_t { NW_NOBODY, NW_COMING, NW_HERE, NW_LOST };
struct NoticeWho {
    uint8_t at = NW_NOBODY;
    bool been = false;                   // the joiner: the host has been here before, in this lobby
    std::string id, name, place, going;  // place: where they are, as it was last taken note of; going: where they've gone since
    double since = 0, broken = 0, goAt = 0;
};
static struct {
    NoticeWho w[kMaxPlayers];
    uint32_t lobby = 0;
    int mode = -1;
    std::string mine;
    double mineAt = 0;
    double inAt = 0;  // a joiner: since when the host is here
} g_nw;
static double NoticeSilent(int k, double now) {
    double best = 1e9;
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && (!g_link.host || r.player == k)) best = fmin(best, now - r.lastRx);
    return best;
}
static bool NoticeHere(int k) {  // in the game, not only connected
    if (!E.peerSession || !PeerLive()) return false;
    if (!g_link.host && k) return FriendIn(g_who);
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && (!g_link.host || (r.player == k && (r.known || !g_link.ids)))) return g_link.host || k == 0;
    return false;
}
static bool NoticeBroken(int k, double now) {  // a long load is only silence: the way is still good
    if (NoticeHere(k)) return false;
    if (!g_link.host && k) return !FriendIn(g_who);  // the host says who's in
    const double quiet = NoticeSilent(k, now);
    const int seat = g_link.host ? k : M_.seat;
    const bool way = M_.role != MEET_NOBODY && seat > 0 && seat < kMaxPlayers && MeetLinkUp(M_.s[seat].link);
    return quiet > (way ? 75 : 4);
}
static void NoticeName(NoticeWho& w, const char* what, const std::string& where = "") { NoticeSay(TF(what, {w.name, where}), 4); }
static void NoticeKeepName(NoticeWho& w, int k) {
    const bool known = g_names.session[k] == E.peerSession && !g_names.theirs[k].empty();
    if (known || w.name.empty()) w.name = CoopPlain(PlayerName(k));
}
static void NoticeAway(int seat, bool banned) {  // the host: before it's done, while the name is known
    if (NoticeOff() || seat < 0 || seat >= kMaxPlayers) return;
    NoticeWho& w = g_nw.w[seat];
    if (w.name.empty()) w.name = CoopPlain(PlayerName(seat));
    NoticeName(w, banned ? "{1} was banned" : "{1} was kicked");
    w = NoticeWho();
}
static void NoticeLeft(int number) {  // they said goodbye
    if (NoticeOff()) return;
    for (int k = 0; k < kMaxPlayers; k++) {
        NoticeWho& w = g_nw.w[k];
        if (number && k != number) continue;  // the host: then nobody is left
        if (w.at == NW_HERE) NoticeName(w, "{1} left");
        const bool been = w.been;
        w = NoticeWho();
        w.been = been;
    }
}
static std::string NoticeKey(const std::string& p) { return p == "Hub" || !p.compare(0, 4, "Hub ") ? "Hub" : p; }  // waiting there is the Hub too
static bool NoticeRun(const std::string& p) { return !p.compare(0, 8, "Facility") || p == "Between two levels"; }
static void NoticePlaces(NoticeWho& w, int k, double now) {
    if (g_wh.session[k] != E.peerSession || g_wh.theirs[k].empty()) return;
    const std::string key = NoticeKey(g_wh.theirs[k]);
    if (w.place.empty()) w.place = key;  // the first one after coming in
    const bool soon = PieceOn("ALERTSOON_OFF");
    if (soon && w.place == "Facility" && !key.compare(0, 11, "Facility - ")) w.place = key;  // said as they left; now it's known which level
    if (key == w.place) return w.going.clear();
    if (key != w.going) w.going = key, w.goAt = now;
    const std::string mine = NoticeKey(g_nw.mine);
    const bool here = mine == key;
    if (here && (NoticeRun(key) || fabs(g_nw.mineAt - w.goAt) <= 15)) return void(w.place = key);  // together
    // Where one takes the other along it can take a while until both are there
    const bool along = (NoticeRun(key) || NoticeRun(w.place)) && g_wh.theirs[k].find("until the next level") == std::string::npos;
    // you're in the run too, or on your way: together, most likely
    const bool with = !soon || NoticeRun(mine) || g_here.loading || g_follow.type;
    if (!here && now - w.goAt < (along && with ? 15 : soon ? 0.7 : 4)) return;
    w.place = key;
    if (key == "Between two levels") NoticeName(w, "{1} is between two levels");
    else if (key == "Hub") NoticeName(w, here ? "{1} came to the Hub" : "{1} went to the Hub");
    else NoticeName(w, here ? "{1} came to {2}" : "{1} went to {2}", TextPlace(CoopPlain(key, 32)));
}
static void NoticeWhoFrame(double now) {
    if (g_nw.lobby != g_meetSerial || g_nw.mode != g_cfg.mode) {  // another lobby, or none: nothing is said about the last one's
        for (auto& w : g_nw.w) w = NoticeWho();
        g_nw.lobby = g_meetSerial, g_nw.mode = g_cfg.mode;
    }
    if (g_cfg.mode == Config::OFF) return;
    if (M_.role == MEET_JOIN && M_.say == MS_AWAY) return void(g_nw.w[0] = NoticeWho());  // you were sent away: nobody left or was lost
    if (g_nw.mine != g_wh.mine) {
        if (NoticeKey(g_nw.mine) != NoticeKey(g_wh.mine)) g_nw.mineAt = now;
        g_nw.mine = g_wh.mine;
    }
    for (int k = 0; k < kMaxPlayers; k++) {
        if (k == (g_link.host ? 0 : g_myNumber)) continue;
        Who who(SlotOf(k));
        NoticeWho& w = g_nw.w[k];
        const bool here = NoticeHere(k);
        if (w.at == NW_NOBODY && !here) continue;
        const std::string& id = M_.s[k].id;
        if (w.at == NW_LOST && here && (w.id == id || !g_link.host)) {
            NoticeName(w, "{1} is back");
            w.at = NW_HERE, w.broken = 0;
        } else if ((w.at == NW_NOBODY || w.at == NW_LOST) && here) {
            const bool been = w.been;
            w = NoticeWho();
            w.at = NW_COMING, w.since = now, w.been = been;
        }
        if (w.at == NW_COMING) {
            if (!here) {
                w.at = NW_NOBODY;
                continue;
            }
            NoticeKeepName(w, k);
            const bool known = g_names.session[k] == E.peerSession && !g_names.theirs[k].empty();
            if (!known && now - w.since < (PieceOn("ALERTSOON_OFF") ? 1.5 : 3)) continue;
            w.at = NW_HERE, w.id = id;
            if (!k) g_nw.inAt = now;
            if (g_link.host || (k && !w.been && g_nw.w[0].at == NW_HERE && now - g_nw.inAt > 10)) NoticeName(w, "{1} joined");
            else if (w.been) NoticeName(w, "{1} is back");  // coming in yourself: it's their lobby, they didn't join
            w.been = true;
        }
        if (w.at != NW_HERE) continue;
        if (here) NoticeKeepName(w, k), NoticePlaces(w, k, now);
        if (M_.role == MEET_HOST && M_.s[k].secret.empty()) {  // gave up their seat, and the goodbye was lost
            NoticeName(w, "{1} left");
            w = NoticeWho();
            continue;
        }
        if (!NoticeBroken(k, now)) w.broken = 0;
        else if (!w.broken) w.broken = now;
        else if (now - w.broken > 4) NoticeName(w, "{1} lost the connection"), w.at = NW_LOST;
    }
}
// Somebody else sits there now: neither the name nor the place of whoever sat there before is theirs (guests.inc)
static void GuestNew(int seat) { g_names.theirs[seat].clear(), g_wh.theirs[seat].clear(); }
