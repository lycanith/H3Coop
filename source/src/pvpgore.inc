// pvpgore.inc: what your weapon does to a friend's body, drawn in your game the moment you do it
// Until 0.56 only the hurt player's game said what wound it was

static const double kGoreWait = 3.0;
static const size_t kGoreMax = 160;  // a long cut has many pieces
static bool GoreOn() {
    static const bool off = TEST_SWITCH("PVPGORE_OFF");
    return !off && !PwOff();
}
static Vec3 PwInto(Il2CppObject* bone, Vec3 p);
// mass (kg) and speed (m/s) of all of it together, its energy (J), the bullet's own damage number
static GoreSize GoreOfShot(float mass, float speed, float energy, float damage, bool exits) {
    GoreSize g;
    const float hard = fmaxf(0.02f, fminf(1.f, mass * speed * 0.02f));
    g.r = hard * 0.47f + 0.03f;
    g.strong = fmaxf(0.4f, fminf(4.f, energy * 0.02f * fmaxf(0.2f, damage) * 0.004f / hard));
    if (exits) g.out = fminf(1.f, 1.2f * hard) * 0.56f + 0.04f, g.r *= 0.7f, g.strong *= 0.7f;
    if (!(g.r > 0.03f)) g.r = 0.03f;
    if (g.r > 0.3f) g.r = 0.3f;
    if (g.out > 0.3f) g.out = 0.3f;
    return g;
}

// Most were 58 mm wide, some 115: by the game's own sum for a Sosig
static GoreSize GoreOnPlayer(GoreSize g) {
    static const bool off = TEST_SWITCH("HOLESMALL_OFF");
    if (!off) g.r = fmaxf(0.02f, g.r * 0.66f), g.out *= 0.66f;
    return g;
}

// ==== sounds ====
static uint32_t g_goreSound[7][4] = {};  // cutStart, cut, blunt: large, middle, small, a fist; a bullet
static struct { bool tried = false; size_t material = 0, def = 0, sound = 0; } g_goreBullet;  // where a part's own sound of a hit stands
static double g_goreAt = -1e9;     // when it was last looked for
static bool g_goreHeard = false;  // the setting is called Intensity: speed / 20 for a blow
static void GoreSounds(double now) {  // what a Sosig sounds like: from any that's about, or that's loaded
    // It was only looked for while PvP was on: in a sandbox without a Sosig there was none, and all stayed silent
    const bool early = PieceOn("GOREEARLY_OFF");
    double& at = g_goreAt;
    static uint32_t level = 0;
    static int looks = 0;
    if (g_goreHeard || !FX.soundOk || now - at < 10 || !(early || PvpOn())) return;
    at = now;
    if (level != g_netLevel) level = g_netLevel, looks = 0;
    auto take = [&](Il2CppObject* body) {
        for (int i = 0; i < 6; i++) if (ME.body[i]) memcpy(g_goreSound[i], (char*)body + ME.body[i], 16), g_goreHeard |= g_goreSound[i][0] != 0;
        // a bullet's comes from what the part is made of (SosigLink.surfaceMaterial, its def)
        auto& gb = g_goreBullet;
        if (!gb.tried) {
            gb.tried = true;
            Il2CppClass *L = FindClass("Footlong.AI", "SosigLink"), *Mt = FindClass("Footlong", "SurfaceMaterial"), *D = FindClass("Footlong.Content", "SurfaceMaterialDef");
            gb.material = L ? FieldOff(L, "surfaceMaterial") : 0, gb.def = Mt ? FieldOff(Mt, "_defUnref") : 0, gb.sound = D ? FieldOff(D, "_projectileImpactAudio") : 0;
        }
        void* links = early && gb.material && gb.def && gb.sound && S.offBodyLinks ? *(void**)((char*)body + S.offBodyLinks) : nullptr;
        for (uint32_t i = 0, n = links ? il2cpp_array_length(links) : 0; i < n && i < 8 && !g_goreSound[6][0]; i++) {
            Il2CppObject *l = (Il2CppObject*)ArrayAt(links, i), *m = UAlive(l) ? RefAt(l, gb.material) : nullptr, *d = UAlive(m) ? RefAt(m, gb.def) : nullptr;
            if (UAlive(d)) memcpy(g_goreSound[6], (char*)d + gb.sound, 16);
        }
        if (g_goreHeard) LOG("the sounds of cuts and blows on a friend: found (138); of bullets: %s", g_goreSound[6][0] ? "found" : "a blow's instead");
    };
    for (auto& e : g_enemies) if (Il2CppObject* body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr; Alive(body) && !g_goreHeard) take(body);
    if (g_goreHeard) return;
    BurstFind();
    if (!PvpOn() && looks++ >= 3) return;  // it goes through all that's loaded
    if (g_goreHeard || !H.mFindAll || !MethodPtr(H.mFindAll) || !g_burst.bodyType) return;
    void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(g_burst.bodyType, H.mFindAll);
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 40 && !g_goreHeard; i++)
        if (Il2CppObject* body = (Il2CppObject*)ArrayAt(arr, i); UAlive(body)) take(body);
}
static void GoreSound(int kind, Vec3 at, float strong) {  // here, and for everybody else
    if (!g_goreHeard || !g_goreSound[kind][0] || !FX.soundOk) return;
    Wr w;
    w.u8(FE_SOUND), w.u32(0);
    const size_t body = w.s.size();
    w.s.append((const char*)g_goreSound[kind], 16);
    w.u8(0);
    PutV(w, at);
    w.f(1), w.f(0), w.u32(3), w.f(0.05f), w.u8(1), w.str("Intensity"), w.f(fmaxf(0, fminf(1.f, strong)));
    std::string s = w.s.substr(body);
    Rd r(s);
    SoundIn in;
    Il2CppObject* playing = nullptr;
    if (ReadSoundBody(r, &in)) PlaySoundIn(in, nullptr, &playing);
    if (FxOn()) FxQueue(w.s);
}

// ==== drawing at once ====
static void PwDrawOn(Il2CppObject* rend, const PlayerWound& w);  // below: PwTheirs draws the same way
static bool MarksOn() { return PieceOn("MARKS3_OFF"); }
static void GoreGuess(PlayerWound w, bool mine = true) {
    // Now whoever does it tells the others what was drawn, piece by piece
    if (mine && MarksOn()) {
        const int whose = TheirNumber();
        ToTheOthers([&] {
            if (!PeerLive()) return;
            Wr m;
            m.u8(78), m.u8(7), m.u8((uint8_t)whose);  // kNmPvp, PVK_MARK: pvp.inc
            PwPut(m, w, true);
            MsgSend(m.s);
        });
    }
    Il2CppObject* rend = PG.skin.rend ? il2cpp_gchandle_get_target(PG.skin.rend) : nullptr;
    if (!UAlive(rend) || !g_dog.visible || !*((uint8_t*)rend + PW.offOn)) return;
    w.fresh = false, w.at = NowSec();
    PwDrawOn(rend, w);
    if (PG.guess.size() >= kGoreMax) PG.guess.erase(PG.guess.begin());
    PG.guess.push_back(w);
}
static void OnGoreMark(Rd& r) {  // another player hurt a third one: drawn here as well
    PlayerWound w;
    const int whose = r.u8();
    w.part = r.u8(), w.partB = r.u8(), w.kind = r.u8(), w.line = w.kind & 128, w.kind &= 63;
    w.a.x = r.f(), w.a.y = r.f(), w.a.z = r.f(), w.b = w.a;
    if (w.line) w.b.x = r.f(), w.b.y = r.f(), w.b.z = r.f(), w.rb = r.f();
    w.r = r.f(), w.dmg = r.f(), w.deform = r.f();
    auto near = [](Vec3 p) { return fabsf(p.x) + fabsf(p.y) + fabsf(p.z) <= 2.f; };
    if (r.bad || !GoreOn() || !PW.ok || !MarksOn() || whose >= kMaxPlayers || whose == MyNumber() || whose == TheirNumber() || w.part > 3 || w.partB > 3 || w.kind >= PWK_COUNT || !near(w.a) || !near(w.b) || !(w.r > 0 && w.r <= 0.5f) ||
        !(w.rb >= 0 && w.rb <= 0.5f) || !(w.dmg >= 0 && w.dmg <= kPwTop) || !(w.deform >= 0 && w.deform <= kPwTop)) return;
    const int by = g_who;
    Who who(SlotOf(whose));
    if (!FriendHere() || !Alive(g_dog.skelBones[w.part]) || !Alive(g_dog.skelBones[w.partB])) return;
    GoreGuess(w, false);
    if (g_dog.visible) PwSplash(g_dog.skelBones[w.part], PwWorld(g_dog.skelBones[w.part], w.a), w, NowSec());
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("player %d hurt player %d: %s, seen here too, part %d (138)", NumberOf(by), whose, kPwName[w.kind], w.part);
}
// Their game says: that was you
static bool GoreMeant(uint8_t kind) {
    size_t first = 0;
    while (first < PG.guess.size() && PG.guess[first].kind != kind) first++;
    if (first == PG.guess.size()) return false;
    // a blade: every piece drawn up to now, their game tells one mark for many of them
    for (size_t i = first; i < PG.guess.size();) {
        if (PG.guess[i].kind != kind) { i++; continue; }
        if (PG.theirs.size() >= (PieceOn("GOREKEEP_OFF") ? 4 * kGoreMax : kGoreMax)) PG.theirs.erase(PG.theirs.begin());
        PG.theirs.push_back(PG.guess[i]);
        PG.guess.erase(PG.guess.begin() + (long)i);
        if (kind != PWK_BLADE) break;
    }
    if (kind == PWK_BLADE) PG.cutMeant = NowSec();
    return true;
}
static void GoreFrame(double now) {  // g_who's: what nobody confirmed goes
    if (PG.guess.empty() || now - PG.guess.front().at < kGoreWait) return;
    if (now - PG.cutMeant < kGoreWait && PG.guess.front().kind == PWK_BLADE) return void(GoreMeant(PWK_BLADE));  // the last bits of a cut that counted
    size_t n = 0;
    while (n < PG.guess.size() && now - PG.guess[n].at >= kGoreWait) n++;
    // And only the last 64 were known
    if (PieceOn("GOREKEEP_OFF") && PG.theirs.size() >= 6) {
        PG.theirs.insert(PG.theirs.end(), PG.guess.begin(), PG.guess.begin() + (long)n);
        if (PG.theirs.size() > 4 * kGoreMax) PG.theirs.erase(PG.theirs.begin(), PG.theirs.end() - (long)(4 * kGoreMax));
        PG.guess.erase(PG.guess.begin(), PG.guess.begin() + (long)n);
        return;
    }
    PG.guess.erase(PG.guess.begin(), PG.guess.begin() + (long)n);
    if (!PG.skin.rend) return;
    PG.anew = true;
    PwHealBody(PG.skin, 0, 0, true, false);
    PG.draw = PG.theirs;
    PG.draw.insert(PG.draw.end(), PG.guess.begin(), PG.guess.end());
    for (auto& w : PG.draw) w.fresh = false;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("%d mark(s) you made on your friend never counted in their game: taken off again (138)", (int)n);
}

// ==== what you did ====
static void GoreShot(int part, Vec3 at, Vec3 v, const GoreSize& g) {
    if (!GoreOn() || !PW.ok || part >= 6) return;
    if (part > 3 && PieceOn("HANDHIT_OFF")) {  // a hand has no skin that shows it, and it isn't a wound of the body: only its sound, and the splash. playerwounds.inc
        if (PieceOn("GORESHOT_OFF")) GoreSound(g_goreSound[6][0] ? 6 : g.strong > 1.2f ? 2 : 3, at, fmaxf(0.35f, fminf(1.f, g.strong / 2)));
        return;
    }
    if (part > 3) {  // a hand has no skin that shows it: on the body beside it, as in the game's mirror
        float best = 1e9f;
        int on = 2;
        for (int i = 0; i < 4; i++) if (float d = Len2(Minus(at, GetPos(g_dog.skelBones[i]))); d < best) best = d, on = i;
        part = on;
    }
    PlayerWound w;
    w.kind = PWK_SHOT, w.part = w.partB = (uint8_t)part, w.r = g.r, w.dmg = w.deform = g.strong;
    w.a = PwSurface(part, PwInto(g_dog.skelBones[part], at)), w.b = w.a;
    if (g.out > 0 && Len2(v) > 1) {
        const Vec3 through = VAdd(at, VNorm(v), 0.3f * (g_dog.scale > 0.01f ? g_dog.scale : 1.f));
        w.line = true, w.rb = g.out, w.b = PwSurface(part, PwInto(g_dog.skelBones[part], through));
    }
    GoreGuess(w);
    if (PieceOn("GORESHOT_OFF")) GoreSound(g_goreSound[6][0] ? 6 : g.strong > 1.2f ? 2 : 3, at, fmaxf(0.35f, fminf(1.f, g.strong / 2)));  // 138: a shot had none at all
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your shot's mark on your friend, part %d: %.0f mm wide, strength %.1f%s (138)", part, w.r * 1000, w.dmg, w.line ? ", through and out" : "");
}
static void GoreBlow(int part, Vec3 at, Vec3 v, float amount) {
    if (!GoreOn() || !PW.ok || part > 3) return;
    PlayerWound w;
    w.kind = PWK_CLUB, w.part = w.partB = (uint8_t)part, w.r = 0.1f, w.deform = fmaxf(0.17f, fminf(1.5f, amount / 30.f));
    w.a = PwSurface(part, PwInto(g_dog.skelBones[part], at)), w.b = w.a;
    GoreGuess(w);
    const float speed = sqrtf(Len2(v));
    PwSplashNow(at, VNorm({-v.x, -v.y, -v.z}), 0.3f + 0.7f * fminf(1.f, w.deform));
    if (speed > 3) GoreSound(amount > 35 ? 2 : amount > 18 ? 3 : 4, at, speed / 20.f);  // the game: by the kind of weapon, how loud: speed / 20
}
// Each frame while a blade of yours is in them (the game's own cut). way: along the blade, base to tip
static void GoreCut(GoreBlade& c, int part, Vec3 base, Vec3 tip, float width, Vec3 at, double now) {
    if (!GoreOn() || !PW.ok || part < 0 || part > 3) return;
    Il2CppObject* bone = g_dog.skelBones[part];
    const Vec3 a = PwInto(bone, base), b = PwInto(bone, tip);
    const bool starts = c.part != part || now - c.last > 0.25;
    c.last = now;
    const Vec3 along = VNorm(Minus(tip, base));
    if (starts) c.part = part, c.a = a, c.b = b, c.vfx = c.sound = now;
    // what counts is how far it went in and how far it was drawn sideways, there where it's in: not how the handle turns
    const Vec3 d = Minus(b, a), to = {-a.x, fmaxf(-0.2f, fminf(0.2f, a.y)) - a.y, -a.z};
    const float t = Len2(d) > 1e-6f ? fmaxf(0, fminf(1.f, VDot(to, d) / Len2(d))) : 0;  // the place of the blade that's nearest to the part's middle
    const float moved = sqrtf(Len2(Minus(VAdd(a, d, t), VAdd(c.a, Minus(c.b, c.a), t))));
    if (!starts && moved < 0.02f) return;
    const float steps = starts ? 1.f : fminf(4.f, moved / 0.02f);
    c.a = a, c.b = b;
    PlayerWound w;
    w.kind = PWK_BLADE, w.line = true, w.part = w.partB = (uint8_t)part, w.a = a, w.b = b;
    w.r = w.rb = fminf(0.15f, width + 0.05f), w.dmg = 0.2f * steps, w.deform = 0.1f * steps;
    GoreGuess(w);
    if (starts || (now - c.vfx > 0.25 && moved > 0)) {
        c.vfx = now;
        PwSplashNow(at, {-along.x, -along.y, -along.z}, 0.5f);
    }
    if (starts || now - c.sound > 0.5) {
        GoreSound(starts ? 0 : 1, at, starts ? 0.7f : fminf(1.f, 0.3f + moved * 5));
        c.sound = now;
    }
    static int logs = 0;
    if (starts && LogMore(logs, 40)) LOG("your blade cuts your friend, part %d: drawn here at once (138)", part);
}
