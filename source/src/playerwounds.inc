// The game does this itself, in its mirrors
// Noticed in Player.Damage, the one place every loss of health goes through: only what really cost health is told

enum { PWK_SHOT, PWK_BLADE, PWK_CLUB, PWK_BLAST, PWK_FALL, PWK_COUNT };
static const char* const kPwName[PWK_COUNT] = {"a shot", "a blade", "a blow", "an explosion", "a fall"};
struct PlayerWound {
    uint8_t part = 2, partB = 2, kind = 0;
    bool line = false, fresh = false;  // fresh: just happened, not told again
    Vec3 a = {0, 0, 0}, b = {0, 0, 0};  // in the part's space, on its skin
    float r = 0, dmg = 0, deform = 0, rb = 0;  // rb: a line's width at its other end, 0: the same
    int8_t by = 0;                             // the friend who did it (g_who), 0: nobody
    double at = 0;                             // a guess: when it was drawn
};
struct GoreBlade { int part = -1; Vec3 a = {}, b = {}; double last = -1e9, vfx = 0, sound = 0; };  // pvpgore.inc
static const size_t kPwMax = 64;       // the game's renderer is a picture: it takes any number
static const float kPwSkin = 0.15f;    // SosigSkeleton.ClosestPointOnBone: a part is 0.15 thick, round at 0.15 above and below
static const float kPwTop = 4.f;       // a bullet's most on a Sosig (PlayerTakeDamage's own: 2)
static const double kPwFade = 1.5;     // so long a healing takes to be seen

struct PwSkinnedBody {  // something the game draws marks on: the ghost, or a mirror's body
    GcHandle rend = 0;
    float left[2] = {0, 0}, top = 0;  // still to be taken off (damage, dent); the strongest mark (mirrors)
    double until = 0;
    bool clear = false;               // ...and then nothing at all is left
};
static bool GoreOn();  // pvpgore.inc
struct GoreSize { float r = 0, strong = 0, out = 0; };  // a bullet's mark (out: how wide it comes out again, 0: it stays in)
static GoreSize g_goreTaking;                          // ...of the one that's hitting you just now (pvp.inc)
static struct {
    bool tried = false, ok = false;
    size_t offHealth = 0, offMax = 0, offEntity = 0, offMelee = 0, offBlades = 0;  // Player, Sosig, SosigHoldable, MeleeWeapon
    size_t offMap = 0, offOn = 0, offExtra = 0;                                    // SosigDamageRenderer
    size_t amount = 0, source = 0, collider = 0, position = 0, normal = 0, direction = 0;  // in a DamageSummary
    const MethodInfo *mMat = nullptr, *mKey = nullptr, *mIsKey = nullptr, *mNum = nullptr;  // Renderer.material, Material.EnableKeyword, .IsKeywordEnabled, .SetFloat (string)
    const MethodInfo *mInit = nullptr, *mReset = nullptr, *mHeal = nullptr, *mHealNow = nullptr, *mExtra = nullptr;
    // the hurt player's side
    void* player = nullptr;  // only compared
    uint32_t level = 0;
    double now = 0;  // this frame's
    double settle = 0, healAt = 0, blastAt = -1, backAt = -1;
    float last = 0;
    bool dead = false, inside = false;
    std::vector<PlayerWound> mine, news;
    std::vector<PwSkinnedBody> mirrors;
    float heal[2] = {0, 0};
    bool gone = false, goneSlow = false;
    double saidAt = 0, ownSplash = -1e9;
    int nTold = 0, nDrawn = 0;
} PW;
struct PwFriend {  // a friend's, on their ghost
    std::vector<PlayerWound> theirs, draw;  // all of them; what isn't on the ghost yet
    std::vector<PlayerWound> guess;         // drawn here as you did it, their game hasn't said so yet (pvpgore.inc)
    double cutMeant = -1e9;
    bool anew = false;  // the picture is painted again: all of it in one frame
    PwSkinnedBody skin;
    GcHandle dog = 0;
    double clothAt = 0;  // when to look at the clothes once more
    int clothLooks = 0;
    bool chewed = false;  // by the grinder
    uint32_t peer = 0, worn = 0, told = 0;  // told: their game that knows yours
    double lookAt = 0, splashAt = 0;
};
static PerFriend<PwFriend> g_pwOf;
#define PG g_pwOf[g_who]

static bool PwOff() {
    static const bool off = TEST_SWITCH("PLAYERWOUND_OFF");
    return off;
}
static void ResolvePlayerWounds() {
    PW.tried = true;
    if (!WD.tried) ResolveWounds();
    Il2CppClass *P = FindClass("Footlong", "Player"), *R = FindClass("Footlong", "SosigDamageRenderer"), *D = FindClass("Footlong.Damage", "DamageSummary");
    if (P) PW.offHealth = FieldOff(P, "_currentHealth"), PW.offMax = FieldOff(P, "_maxHealth");
    if (R) {
        PW.offMap = FieldOff(R, "damageMap"), PW.offOn = FieldOff(R, "damageEnabledInSettings"), PW.offExtra = FieldOff(R, "extraDamageRenderers");
        PW.mInit = FindMethod(R, "InitSkin", 0), PW.mReset = FindMethod(R, "ResetDamage", 0);
        PW.mHeal = FindMethod(R, "HealDamage", 3), PW.mHealNow = FindMethod(R, "HealDamageImmediate", 3), PW.mExtra = FindMethod(R, "UpdateExtraRenderers", 0);
    }
    if (Il2CppClass* Mt = FindClass("UnityEngine", "Material")) {
        PW.mMat = FindMethod(FindClass("UnityEngine", "Renderer"), "get_material", 0), PW.mKey = FindMethod(Mt, "EnableKeyword", 1, "System.String");
        PW.mIsKey = FindMethod(Mt, "IsKeywordEnabled", 1, "System.String"), PW.mNum = FindMethod(Mt, "SetFloat", 2, "System.String");
    }
    if (D) {  // a struct: its fields' numbers count a header it doesn't have here
        auto at = [&](const char* f) { const size_t o = FieldOff(D, f); return o >= 0x10 ? o - 0x10 : SIZE_MAX; };
        PW.amount = at("amount"), PW.source = at("source"), PW.collider = at("collider"), PW.position = at("position"), PW.normal = at("normal"), PW.direction = at("direction");
    }
    if (Il2CppClass* k = FindClass("Footlong", "Sosig")) PW.offEntity = FieldOff(k, "<AIEntity>k__BackingField");
    if (Il2CppClass* k = FindClass("Footlong", "SosigHoldable")) PW.offMelee = FieldOff(k, "<MeleeWeapon>k__BackingField");
    if (Il2CppClass* k = FindClass("Footlong", "MeleeWeapon")) PW.offBlades = FieldOff(k, "blades");
    const bool sum = D && PW.source != SIZE_MAX && PW.collider != SIZE_MAX && PW.position != SIZE_MAX && PW.normal != SIZE_MAX && PW.direction != SIZE_MAX;
    PW.ok = WD.ok && sum && PW.offHealth && PW.offMax && PW.offMap && PW.offOn && PW.mInit && PW.mReset;
    LOG("wounds on players: %s%s", PW.ok ? "seen by both" : "missing, as in 0.48", PW.ok && !PW.mHeal ? " (they only go at full health)" : "");
}

// ==== where on the body ====

static Vec3 PwSurface(int part, Vec3 p) {  // the place on a part's skin that's nearest (as SosigSkeleton.ClosestPointOnBone)
    float mid = part == 3 && p.y > kPwSkin ? kPwSkin : part == 0 && p.y < -kPwSkin ? -kPwSkin : p.y;
    Vec3 v = {p.x, p.y - mid, p.z};
    float l = sqrtf(Len2(v));
    if (l < 1e-4f) v = mid == p.y ? Vec3{0, 0, 1} : Vec3{0, mid > 0 ? 1.f : -1.f, 0}, l = 1;
    return {v.x / l * kPwSkin, mid + v.y / l * kPwSkin, v.z / l * kPwSkin};
}
// A place in the world on a player whose head is there: which part of the body, and where on it
static uint8_t PwPlace(Vec3 head, Quat rot, float floor, Vec3 at, Vec3* local) {
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f, h = g_dog.halfUp > 0.01f ? g_dog.halfUp : 0.2f, foot = g_dog.firstY > 0.01f ? g_dog.firstY : 0.3f;
    const Vec3 d = Minus(at, head);
    if (Len2(d) < 0.25f * 0.25f) {  // turned with the head
        const Vec3 v = QRot(QInv(rot), d);
        *local = PwSurface(3, {v.x / s, fmaxf(v.y / s, -h), v.z / s});
        return 3;
    }
    const Vec3 v = QRot(QInv(YawQuat(QYaw(rot))), d);
    float high = floor == floor ? head.y - floor : 1.6f;
    high = high < 0.3f ? 0.3f : high > 2.5f ? 2.5f : high;
    float down = -d.y / high;
    down = (down > 1.f ? 1.f : down) * (6.f * h + foot);  // along the body, from the middle of the head
    int part = 3;
    if (down > h) part = 2 - (int)((down - h) / (2 * h)), part = part < 0 ? 0 : part;
    *local = PwSurface(part, {v.x / s, fmaxf(-0.6f, fminf(0.6f, (3 - part) * 2 * h - down)), v.z / s});
    return (uint8_t)part;
}

// ==== the hurt player's side ====

static void PwPlay(PwSkinnedBody& b, double now, float dt) {  // what heals, bit by bit
    if (!b.until) return;
    Il2CppObject* r = b.rend ? il2cpp_gchandle_get_target(b.rend) : nullptr;
    if (!UAlive(r)) return void(b.until = 0);
    const float k = b.until - now <= dt ? 1.f : dt / (float)(b.until - now);
    float d = b.left[0] * k, f = b.left[1] * k, none = 0;
    if ((d > 0 || f > 0) && PW.mHeal) {
        void* a[3] = {&d, &f, &none};
        SafeInvoke(PW.mHeal, r, a, "a player's wounds healing");
    }
    b.left[0] -= d, b.left[1] -= f;
    if (now < b.until) return;
    b.until = 0, b.left[0] = b.left[1] = 0;
    if (b.clear && RefAt(r, PW.offMap)) SafeInvoke(PW.mReset, r, nullptr, "a player's wounds are healed");
    b.clear = false;
}
static void PwHealBody(PwSkinnedBody& b, float dmg, float deform, bool clear, bool slow) {
    static const bool jump = TEST_SWITCH("PLAYERWOUNDHEAL_OFF");
    b.left[0] += dmg, b.left[1] += deform, b.clear |= clear;
    b.until = PW.now + (slow && !jump ? kPwFade : 1e-6);
    if (clear && !slow) b.left[0] = b.left[1] = 0;
}
static void PwStrongest(const std::vector<PlayerWound>& v, float* dmg, float* deform) {
    *dmg = *deform = 0;
    for (auto& w : v) *dmg = fmaxf(*dmg, w.dmg), *deform = fmaxf(*deform, w.deform);
}
static void PwTakeOff(std::vector<PlayerWound>& v, float dmg, float deform) {
    size_t keep = 0;
    for (auto& w : v) {
        w.dmg = fmaxf(0, w.dmg - dmg), w.deform = fmaxf(0, w.deform - deform);
        if (w.dmg > 0.01f || w.deform > 0.01f) v[keep++] = w;
    }
    v.resize(keep);
}
// The same spot again (a laser, a burst): one mark that gets stronger
static bool PwAdd(std::vector<PlayerWound>& v, PlayerWound& w) {
    const float top = w.by ? kPwTop : 2.f;
    for (auto& o : v)
        if (!w.line && !o.line && o.part == w.part && Len2(Minus(o.a, w.a)) < 0.03f * 0.03f) {
            const float d = fminf(w.dmg, fmaxf(0, top - o.dmg)), f = fminf(w.deform, fmaxf(0, top - o.deform));
            if (d < 0.01f && f < 0.01f && w.r <= o.r * 1.2f) return false;
            w.dmg = d, w.deform = f;
            o.dmg += d, o.deform += f, o.r = fmaxf(o.r, w.r);
            return true;
        }
    if (v.size() >= kPwMax) {  // the faintest goes; what's drawn of it stays
        size_t least = 0;
        for (size_t i = 1; i < v.size(); i++)
            if (v[i].dmg + v[i].deform < v[least].dmg + v[least].deform) least = i;
        v.erase(v.begin() + (long)least);
    }
    v.push_back(w);
    return true;
}
static void PwAllGone(bool slow) {
    if (!PW.mine.empty() || !PW.news.empty()) PW.gone = true, PW.goneSlow = slow;
    PW.mine.clear(), PW.news.clear();
    PW.heal[0] = PW.heal[1] = 0;
    for (auto& m : PW.mirrors) {
        if (m.top > 0) PwHealBody(m, m.top, m.top, true, slow);
        m.top = 0;
    }
}
static void PwGained(float was, float is, float max) {  // health came back
    if (max <= 0 || is <= was) return;
    if (is >= max - 0.01f) return PwAllGone(true);
    const float part = (is - was) / (max - was);  // of what was missing, so much is back: and so much of the marks goes
    float d, f;
    PwStrongest(PW.mine, &d, &f);
    d *= part, f *= part;
    PwTakeOff(PW.mine, d, f), PwTakeOff(PW.news, d, f);
    PW.heal[0] += d, PW.heal[1] += f;
    for (auto& m : PW.mirrors) {
        if (m.top <= 0) continue;
        PwHealBody(m, m.top * part, m.top * part, false, true);
        m.top *= 1.f - part;
    }
}

static bool PvpStopped();  // pvparmor.inc
static bool PvpTaking();  // pvp.inc: the friend hurts you just now...
static bool PvpBlade();   // ...with an edge
static bool PwBlade(const char* sum, Vec3 at) {  // what hit you: has it an edge?
    if (PvpTaking()) return PvpBlade();
    uint64_t who = 0;
    memcpy(&who, sum + PW.source, 8);
    if (!who || !PW.offEntity || !PW.offMelee || !PW.offBlades) return false;
    for (auto& e : g_enemies) {
        if (!Alive(e.sosig) || memcmp((char*)e.sosig + PW.offEntity, &who, 8)) continue;
        bool blade = false;
        float best = 1e9f;
        for (int h = 0; h < 2; h++) {
            Il2CppObject *hold = InSosigHand(e.sosig, h), *mw = Alive(hold) ? RefAt(hold, PW.offMelee) : nullptr, *tr = Alive(mw) ? CallObj0(H.mCompTransform, hold) : nullptr;
            if (!Alive(tr)) continue;
            const float d = Len2(Minus(GetPos(tr), at));
            Il2CppObject* list = RefAt(mw, PW.offBlades);
            if (d < best) best = d, blade = list && *(int*)((char*)list + 0x18) > 0;
        }
        return blade;
    }
    return false;
}
// A hand has no skin that can show a hole: so nothing is drawn, and it splashes at the hand
static int PwHandAt(Il2CppObject* player, Vec3 at, Vec3 head) {  // 0 left, 1 right, -1 none
    if (!PieceOn("HANDHIT_OFF") || Len2(at) < 1e-8f || Len2(Minus(at, head)) < 0.16f * 0.16f) return -1;
    int best = -1;
    float bd = 0.14f * 0.14f;
    for (int h = 0; h < 2; h++) {
        Il2CppObject *ih = HandOf(player, h), *tr = UAlive(ih) ? CallObj0(H.mCompTransform, ih) : nullptr;
        const float d = UAlive(tr) ? Len2(Minus(GetPos(tr), at)) : 1e9f;
        if (d < bd) bd = d, best = h;
    }
    return best;
}
static void PwHit(Il2CppObject* player, const char* sum, float lost, bool sound, bool vfx, bool scaled, double now) {
    if (!vfx) return;  // radiation: it comes from nowhere
    Il2CppObject* ht = U.mPlayerHead ? CallObj0(U.mPlayerHead, player) : nullptr;
    if (!Alive(ht)) return;
    const Vec3 head = GetPos(ht);
    const Quat rot = GetRot(ht);
    Vec3 at, n, dir;
    memcpy(&at, sum + PW.position, 12), memcpy(&n, sum + PW.normal, 12), memcpy(&dir, sum + PW.direction, 12);
    for (float v : {at.x, at.y, at.z, n.x, n.y, n.z, dir.x, dir.y, dir.z})
        if (!SaneF(v)) return;
    PlayerWound w;
    const float feet = g_myFloor == g_myFloor ? g_myFloor : head.y - 1.6f, even = fmaxf(0, fminf(1.f, (lost - 1.f) / 99.f));
    w.r = even * 0.39f + 0.01f, w.dmg = w.deform = fminf(lost / 5.f, 2.f);  // as PlayerMirrorBody.PlayerTakeDamage
    const bool nowhere = Len2(at) < 1e-8f, push = Len2(dir) > 1e-8f;
    if (!scaled) {  // Player.ApplyFallDamage: at your feet, and a dent
        w.kind = PWK_FALL, w.dmg = 0, w.r = 0.15f;
    } else if (nowhere) {  // ForceExplosion's: no place, only which way it pushed
        if (!push) return;
        const bool second = now - PW.blastAt < 0.002;
        PW.blastAt = second ? -1 : now;
        const float l = sqrtf(Len2(dir));
        const Vec3 mid = {head.x, second ? head.y - 0.35f * (head.y - feet) : head.y, head.z};
        at = {mid.x - dir.x / l * 0.2f, mid.y - dir.y / l * 0.2f, mid.z - dir.z / l * 0.2f};
        w.kind = PWK_BLAST, w.r = fmaxf(w.r, 0.12f);
    } else if (!sound && Len2(n) > 1e-8f && (!push || Len2({n.x + dir.x, n.y + dir.y, n.z + dir.z}) < 1e-6f)) {
        // a Sosig's swing: the normal is the weapon's speed turned round
        if (push && !PwBlade(sum, at)) {  // SosigLink.BluntHit: a dent, no wound, at most 0.1 wide
            w.kind = PWK_CLUB, w.dmg = 0, w.r = 0.1f, w.deform = fmaxf(0.17f, fminf(1.f, lost / 30.f));
        } else {  // SosigLink.UpdateCut: a line 0.05 wide, damage twice the dent
            w.kind = PWK_BLADE, w.r = 0.05f, w.dmg = GoreOn() && PvpTaking() ? fmaxf(0.3f, fminf(1.2f, lost / 25.f)) : fmaxf(0.4f, fminf(2.f, lost / 10.f)), w.deform = w.dmg * 0.5f;
            Vec3 out = VNorm({at.x - head.x, Len2(Minus(at, head)) < 0.25f * 0.25f ? at.y - head.y : 0, at.z - head.z});
            Vec3 v = push ? VNorm(dir) : Vec3{out.z, 0, -out.x};
            Vec3 along = VAdd(v, out, -VDot(v, out));
            if (Len2(along) > 0.25f) {  // else it was a stab: a spot
                along = VNorm(along);
                w.line = true;
                const float half = GoreOn() && PvpTaking() ? fmaxf(0.04f, fminf(0.13f, lost * 0.003f)) : 0.13f;  // a scratch isn't a gash
                w.partB = PwPlace(head, rot, feet, VAdd(at, along, half), &w.b);
                at = VAdd(at, along, -half);
            }
        }
    }
    // What's above is the mirror's rule for you: up to 40 cm by the health you lost
    if (PieceOn("WOUNDSIZE_OFF") && (w.kind == PWK_SHOT || w.kind == PWK_BLAST)) w.r = fminf(w.r, w.kind == PWK_SHOT ? 0.07f : 0.09f);
    if (PvpStopped() && w.kind == PWK_SHOT) w.kind = PWK_CLUB, w.dmg = PieceOn("CLOTHAGAIN_OFF") ? 0.2f : 0, w.r = 0.08f, w.deform = fmaxf(0.1f, fminf(0.5f, lost / 30.f));  // your armour stopped it: a dent
    if (const int hand = w.kind == PWK_FALL || w.kind == PWK_BLAST ? -1 : PwHandAt(player, at, head); hand >= 0) {
        w.part = w.partB = (uint8_t)(4 + hand), w.line = false, w.a = w.b = {0, 0, 0};
        if (PvpTaking()) w.by = (int8_t)g_who;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("you were hurt by %s (%.1f health) on your %s hand: told so, nothing is drawn on the body", kPwName[w.kind], lost, hand ? "right" : "left");
        return PW.news.push_back(w);
    }
    w.part = PwPlace(head, rot, feet, at, &w.a);
    if (!w.line) w.partB = w.part, w.b = w.a;
    // PVPHOLE_OFF: the game's mark
    static const bool wide = TEST_SWITCH("PVPHOLE_OFF");
    if (PvpTaking()) w.by = (int8_t)g_who;
    if (GoreOn() && w.kind == PWK_SHOT && PvpTaking() && g_goreTaking.r > 0) {  // the same hole the shooter's game has drawn already
        w.r = g_goreTaking.r, w.dmg = w.deform = g_goreTaking.strong;
        if (g_goreTaking.out > 0 && push) w.line = true, w.rb = g_goreTaking.out, w.partB = PwPlace(head, rot, feet, VAdd(at, VNorm(dir), 0.24f), &w.b);
    } else if (!wide && w.kind == PWK_SHOT && PvpTaking()) {
        w.r = 0.018f + 0.0004f * fminf(50.f, lost), w.deform = fminf(w.deform, 0.6f);
        if (lost > 25 && push) {
            const Vec3 d = VNorm(dir);
            w.line = true, w.partB = PwPlace(head, rot, feet, VAdd(at, d, 0.24f), &w.b);
        }
    }
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("you were hurt by %s (%.1f health): told as on part %d of the body", kPwName[w.kind], lost, w.part);
    if (PwAdd(PW.mine, w)) PW.news.push_back(w);
}

// Every loss of the player's health (hooks.inc)
typedef void (*PlayerDamageFn)(Il2CppObject*, void*, bool, bool, bool, bool, const MethodInfo*);
static PlayerDamageFn orig_PlayerDamage = nullptr;
static void hk_PlayerDamage(Il2CppObject* self, void* sum, bool sound, bool vfx, bool scaled, bool resist, const MethodInfo* mi) {
    if (PwOff() || !PW.ok || !self || !sum || PW.inside || g_cfg.mode == Config::OFF) return orig_PlayerDamage(self, sum, sound, vfx, scaled, resist, mi);
    const double now = NowSec();
    float* health = (float*)((char*)self + PW.offHealth);
    const float was = *health, max = *(float*)((char*)self + PW.offMax);
    if (self == PW.player && now > PW.settle && was > PW.last + 0.01f) PwGained(PW.last, was, max);
    PW.inside = true;  // the game's mirrors draw theirs in there: PlayerWoundMirror
    // Your friend's hits count in full: the difficulty cuts what a player loses to 35 %, and two players may have two difficulties
    static const bool cut = TEST_SWITCH("PVPSCALE_OFF");
    orig_PlayerDamage(self, sum, sound, vfx, scaled && (cut || !PvpTaking()), resist, mi);
    PW.inside = false;
    const float is = *health, lost = was - is;
    PW.last = is;
    if (!(lost > 0) || !SaneF(lost)) return;
    for (auto& m : PW.mirrors) m.top = fmaxf(m.top, fminf(2.f, lost / 5.f));
    if (is > 0) PwHit(self, (const char*)sum, lost, sound, vfx, scaled, now);
}
// A mark drawn while you're being hurt is on a mirror's body (wounds.inc asks): remembered, so it can heal there too
static bool PlayerWoundMirror(Il2CppObject* rend) {
    if (!PW.inside) return false;
    for (auto& m : PW.mirrors)
        if (il2cpp_gchandle_get_target(m.rend) == rend) return true;
    if (PW.mirrors.size() < 4 && UAlive(rend)) {
        PwSkinnedBody b;
        b.rend = il2cpp_gchandle_new(rend, false);
        PW.mirrors.push_back(b);
    }
    return true;
}

static void PwPut(Wr& m, const PlayerWound& w, bool all) {
    m.u8(w.part), m.u8(w.partB), m.u8(w.kind | (w.line ? 128 : 0) | (!all && w.by && (w.by == g_who || PieceOn("MARKS3_OFF")) ? 64 : 0));
    m.f(w.a.x), m.f(w.a.y), m.f(w.a.z);
    if (w.line) m.f(w.b.x), m.f(w.b.y), m.f(w.b.z), m.f(w.rb);
    m.f(w.r), m.f(w.dmg), m.f(w.deform);
}
static void PwTell() {
    EachFriend([] {
    To to(g_who);
    if (!PeerLive() || !E.peerSession) {
        PG.told = 0;
    } else {
        const bool all = PG.told != E.peerSession;  // their game is new: it knows none of them
        const std::vector<PlayerWound>& v = all ? PW.mine : PW.news;
        const bool heal = !all && (PW.heal[0] > 0 || PW.heal[1] > 0);
        if (all || heal || PW.gone || !v.empty()) {
            Wr m;
            m.u8(74);
            m.u8((all || (PW.gone && !PW.goneSlow) ? 1 : 0) | (heal ? 2 : 0) | (!all && PW.gone && PW.goneSlow ? 4 : 0));
            if (heal) m.f(PW.heal[0]), m.f(PW.heal[1]);
            const size_t n = v.size() < kPwMax ? v.size() : kPwMax;
            m.u8((uint8_t)n);
            for (size_t i = v.size() - n; i < v.size(); i++) PwPut(m, v[i], all);
            MsgSend(m.s);
            PW.nTold += (int)n;
        }
        if (all && !PW.mine.empty()) LOG("your friend's game is told the wounds you have (%d)", (int)PW.mine.size());
        PG.told = E.peerSession;
    }
    });
    PW.news.clear();
    PW.heal[0] = PW.heal[1] = 0, PW.gone = PW.goneSlow = false;
}
static bool GoreOn();
static void GoreSounds(double now);
static void PwMine(double now, float dt) {
    if (GoreOn()) GoreSounds(now);  // looks once every 10 s until it has them
    for (size_t i = PW.mirrors.size(); i-- > 0;) {
        if (UAlive(il2cpp_gchandle_get_target(PW.mirrors[i].rend))) {
            PwPlay(PW.mirrors[i], now, dt);
            continue;
        }
        FreeHandle(PW.mirrors[i].rend);
        PW.mirrors.erase(PW.mirrors.begin() + (long)i);
    }
    Il2CppObject* p = g_netPlayer;
    if (UAlive(p)) {
        const float is = *(float*)((char*)p + PW.offHealth), max = *(float*)((char*)p + PW.offMax);
        const bool dead = PlayerDead(p);
        if (PW.player != p || PW.level != g_netLevel) {  // another level: your health comes back into it a moment later
            PW.player = p, PW.level = g_netLevel, PW.settle = now + 3.0, PW.dead = dead;
        } else if (dead) {
            if (!PW.dead) PwAllGone(false);
            PW.dead = true, PW.last = is;
        } else if (g_myDeath.kind == DeathWatch::PUTBACK && g_myDeath.told && g_myDeath.at != PW.backAt) {
            PW.backAt = g_myDeath.at, PW.last = is;  // fell out of the level: a new body out of the dispenser
            PwAllGone(false);
        } else if (PW.dead || now < PW.settle) {
            PW.dead = false;
            if (PW.last <= 0 || is < PW.last) PW.last = is;
        } else if (is >= max - 0.01f) {
            if (is > PW.last + 0.01f || !PW.mine.empty()) PwAllGone(true);
            PW.last = is;
        } else if (is > PW.last + 0.01f) {
            if (now - PW.healAt >= 0.25) PwGained(PW.last, is, max), PW.last = is, PW.healAt = now;
        } else {
            PW.last = is;
        }
    }
    PwTell();
}

// ==== the friend's: on the ghost ====

static void PwForget(bool slow) {
    PG.theirs.clear(), PG.draw.clear(), PG.guess.clear();
    if (PG.skin.rend) PwHealBody(PG.skin, slow ? kPwTop : 0, slow ? kPwTop : 0, true, slow);
}
static bool GoreMeant(uint8_t kind);
static void GoreFrame(double now);
static void OnPlayerWounds(const std::string& msg) {
    if (PwOff()) return;
    Rd r(msg);
    r.u8();
    const uint8_t flags = r.u8();
    const float d = flags & 2 ? r.f() : 0, f = flags & 2 ? r.f() : 0;
    const int n = r.u8();
    std::vector<PlayerWound> got;
    auto near = [](Vec3 p) { return fabsf(p.x) + fabsf(p.y) + fabsf(p.z) <= 2.f; };  // false for what isn't a number
    for (int i = 0; i < n && !r.bad; i++) {
        PlayerWound w;
        w.part = r.u8(), w.partB = r.u8(), w.kind = r.u8();
        w.line = w.kind & 128, w.by = w.kind & 64 ? 1 : 0, w.kind &= 63;
        w.a.x = r.f(), w.a.y = r.f(), w.a.z = r.f(), w.b = w.a;
        if (w.line) w.b.x = r.f(), w.b.y = r.f(), w.b.z = r.f(), w.rb = r.f();
        w.r = r.f(), w.dmg = r.f(), w.deform = r.f();
        if (r.bad || n > (int)kPwMax || w.part > 5 || w.partB > 5 || (w.part > 3) != (w.partB > 3) || w.kind >= PWK_COUNT || !near(w.a) || !near(w.b) || !(w.r > 0 && w.r <= 1.f) || !(w.rb >= 0 && w.rb <= 1.f) ||
            !(w.dmg >= 0 && w.dmg <= kPwTop) || !(w.deform >= 0 && w.deform <= kPwTop))
            return;
        w.fresh = !(flags & 1);
        got.push_back(w);
    }
    if (r.bad || !(d >= 0 && d <= 100.f) || !(f >= 0 && f <= 100.f)) return;
    if (flags & 5) PwForget(!(flags & 1));
    if (flags & 2) {
        PwTakeOff(PG.theirs, d, f), PwTakeOff(PG.draw, d, f);
        if (PG.skin.rend) PwHealBody(PG.skin, d, f, false, true);
    }
    for (auto& w : got)
        if (w.part > 3) {  // a hand: it splashes there, and nothing stays
            Il2CppObject* hand = w.part == 4 ? g_dog.left : g_dog.right;
            if (w.fresh && !w.by && Alive(hand) && g_dog.visible) MustardAt(GetPos(hand), {0, 1, 0}, fminf(1.f, 0.3f + 0.35f * w.dmg));
        } else if (w.by && GoreOn() && GoreMeant(w.kind)) continue;  // drawn already, as you did it
        else if (PwAdd(PG.theirs, w) && PG.draw.size() < 2 * kPwMax) PG.draw.push_back(w);
}
static Vec3 PwWorld(Il2CppObject* bone, Vec3 p) { return ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(WD.mFwd))(bone, p, WD.mFwd); }
// The one who hurts them sees it at once, not when their game has said how much it was (a long way there and back)
static bool PwOwnSplash() {
    static const bool off = TEST_SWITCH("PVPSPLASH_OFF");
    return !off;
}
static void PwSplashNow(Vec3 at, Vec3 n, float strong) {
    const double now = NowSec();
    if (!PwOwnSplash() || now - PW.ownSplash < 0.03) return;
    if (!MustardAt(at, n, strong)) return;
    PW.ownSplash = now;
    static int logs = 0;
    if (LogMore(logs, 5)) LOG("mustard splashes from your friend where you hit them (17)");
}
static void PwSplash(Il2CppObject* bone, Vec3 at, const PlayerWound& w, double now) {  // mustard, as from a Sosig that's hit
    static const bool off = TEST_SWITCH("PLAYERWOUNDSPLASH_OFF");
    if (off || !S.mHitVfx || now - PG.splashAt < 0.25 || w.kind == PWK_FALL || w.kind == PWK_BLAST) return;
    if (now - PW.ownSplash < 1.0 && now >= PW.ownSplash) return;  // seen already
    if (PwOwnSplash() && MustardAt(at, VNorm(Minus(at, PwWorld(bone, {0, w.a.y, 0}))), fminf(1.f, 0.3f + 0.35f * fmaxf(w.dmg, w.deform)))) {
        PG.splashAt = now;
        return;
    }
    for (auto& e : g_enemies) {  // SosigLink.StabVFX only uses its Sosig's kind of mustard: the place is ours
        Il2CppObject *body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr, *l = Alive(body) ? BodyLink(body, 0) : nullptr;
        if (!UAlive(l)) continue;
        PG.splashAt = now;
        Vec3 n = VNorm(Minus(at, PwWorld(bone, {0, w.a.y, 0})));
        float s = 0.3f + 0.35f * fmaxf(w.dmg, w.deform);
        Mirroring m;
        void* a[3] = {&at, &n, &s};
        SafeInvoke(S.mHitVfx, l, a, "a hit on your friend");
        return;
    }
}
// 0.59, "still no clothing destruction on pvp". in the game's files
static bool PwClothTears(Il2CppObject* r, bool* later) {
    if (!PieceOn("CLOTHHOLES_OFF") || !PW.mMat || !PW.mKey || !PW.mIsKey) return false;
    Il2CppObject* m = SafeInvoke(PW.mMat, r, nullptr, "a friend's clothes");
    void* skin[1] = {il2cpp_string_new("_ENABLESKINNING")};
    void* dmg[1] = {il2cpp_string_new("_ENABLE_DAMAGE")};
    if (UAlive(m) && !BoxedTrue(SafeInvoke(PW.mIsKey, m, skin, "a friend's clothes"))) *later = true;
    if (!UAlive(m) || !BoxedTrue(SafeInvoke(PW.mIsKey, m, skin, "a friend's clothes")) || BoxedTrue(SafeInvoke(PW.mIsKey, m, dmg, "a friend's clothes"))) return false;
    SafeInvoke(PW.mKey, m, dmg, "a friend's clothes tear");
    float one = 1;
    void* num[2] = {dmg[0], &one};
    if (PW.mNum) SafeInvoke(PW.mNum, m, num, "a friend's clothes tear");
    return true;
}
// Their clothes show the marks too: the game links every skinned piece the same way (WearableRenderer.LinkDamageRenderer)
static void PwClothes(Il2CppObject* rend) {
    static const bool off = TEST_SWITCH("PLAYERWOUNDCLOTH_OFF");
    uint32_t sig = 1;
    const bool again = PieceOn("CLOTHAGAIN_OFF");
    for (auto& w : g_worn) {
        sig = sig * 31 + w.hash + (uint32_t)w.parts.size();
        if (again) for (GcHandle h : w.parts) sig = sig * 31 + (uint32_t)((uintptr_t)il2cpp_gchandle_get_target(h) >> 4);
    }
    const bool look = again && sig == PG.worn && PG.clothLooks > 0 && PW.now >= PG.clothAt;
    if (off || (sig == PG.worn && !look) || !PW.offExtra || !PW.mExtra || g_wornOn != g_dog.go) return;
    if (!look) PG.clothLooks = 20;
    PG.worn = sig, PG.clothLooks--, PG.clothAt = PW.now + 0.5;
    Il2CppObject* list = RefAt(rend, PW.offExtra);
    if (!list) return;
    const MethodInfo *clear = FindMethod(il2cpp_object_get_class(list), "Clear", 0), *add = FindMethod(il2cpp_object_get_class(list), "Add", 1);
    if (!clear || !add) return;
    SafeInvoke(clear, list, nullptr, "wounds on clothes");
    int n = 0, tears = 0, wait = 0;
    for (auto& w : g_worn)
        for (GcHandle h : w.parts) {
            Il2CppObject* go = il2cpp_gchandle_get_target(h);
            Il2CppObject* r = UAlive(go) && UAlive(GetComponent(go, AV.skinnerType)) ? GetComponent(go, U.rendererType) : nullptr;
            void* a[1] = {r};
            if (UAlive(r)) SafeInvoke(add, list, a, "wounds on clothes"), n++;
            bool later = false;
            if (UAlive(r)) tears += PwClothTears(r, &later), wait += later;
        }
    if (!wait) PG.clothLooks = 0;
    SafeInvoke(PW.mExtra, rend, nullptr, "wounds on clothes");
    static int logs = 0;
    if ((!look || tears) && LogMore(logs, 20)) LOG("your friend's clothes show their wounds too (%d pieces, %d of them made to tear%s)", n, tears, wait ? "; not all are on yet, once more in a moment" : "");
}
static void PwDrawOn(Il2CppObject* rend, const PlayerWound& w) {
    Il2CppObject *a = g_dog.skelBones[w.part], *b = g_dog.skelBones[w.partB];
    if (!Alive(a) || !Alive(b)) return;
    if (PG.skin.until && PW.mHealNow) {  // still healing: that first, or it would take from the new one
        float none = 0;
        void* h[3] = {&PG.skin.left[0], &PG.skin.left[1], &none};
        if (PG.skin.clear) SafeInvoke(PW.mReset, rend, nullptr, "a player's wounds are healed");
        else SafeInvoke(PW.mHealNow, rend, h, "a player's wounds healing");
        PG.skin.until = 0, PG.skin.left[0] = PG.skin.left[1] = 0, PG.skin.clear = false;
    }
    const Vec3 at = PwWorld(a, w.a);
    g_woundReplay = true;
    if (w.line) ((AddLineFn)MethodPtr(WD.mLine))(rend, at, w.r, PwWorld(b, w.b), w.rb > 0 ? w.rb : w.r, w.dmg, w.deform, 0, WD.mLine);
    else ((AddDamageFn)MethodPtr(WD.mAdd))(rend, at, w.r, w.dmg, w.deform, 0, WD.mAdd);
    g_woundReplay = false;
}
static void GnawChew(Vec3 at) {  // 165: the grinder's blades at a friend's body; once it's all in, the picture is made anew, with only their own wounds
    Il2CppObject* rend = PG.skin.rend ? il2cpp_gchandle_get_target(PG.skin.rend) : nullptr;
    if (!WD.ok || !UAlive(rend) || !*((uint8_t*)rend + PW.offOn)) return;
    g_woundReplay = true;
    ((AddDamageFn)MethodPtr(WD.mAdd))(rend, at, 0.3f, 0.5f, 0.5f, 0, WD.mAdd);
    g_woundReplay = false;
    PG.chewed = true;
}
static void PwTheirs(double now, float dt) {
    if (PG.chewed && !Gnawing(now)) PG.chewed = false, PG.lookAt = 0, FreeHandle(PG.skin.rend);
    if (PG.peer != E.peerSession) {  // another game over there
        PG.peer = E.peerSession;
        PwForget(false);
    }
    if (!Alive(g_dog.go) || !g_dog.visible) return;
    if (PG.dog != g_dog.handle) PG.dog = g_dog.handle, PG.lookAt = 0, FreeHandle(PG.skin.rend);
    Il2CppObject* rend = PG.skin.rend ? il2cpp_gchandle_get_target(PG.skin.rend) : nullptr;
    if (!UAlive(rend)) {  // a ghost made anew: everything once more
        FreeHandle(PG.skin.rend);
        if (now < PG.lookAt) return;
        PG.lookAt = now + 5.0;
        void* arr = GetComponentsDeep(g_dog.go, WD.type);
        rend = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
        static bool said = false;
        if (!UAlive(rend) && !said) said = true, LOG("wounds on your friend's body: missing (it has no SosigDamageRenderer)");
        if (!UAlive(rend)) return;
        // it's a copy of the mirror's body: its picture may still be the mirror's, with your wounds on it
        if (!RefAt(rend, PW.offMap)) SafeInvoke(PW.mInit, rend, nullptr, "a picture for your friend's wounds");
        if (!RefAt(rend, PW.offMap)) return;
        SafeInvoke(PW.mReset, rend, nullptr, "a picture for your friend's wounds");
        PG.skin = PwSkinnedBody();
        PG.skin.rend = il2cpp_gchandle_new(rend, false);
        PG.worn = 0;
        PG.guess.clear();
        PG.draw = PG.theirs, PG.anew = true;
        for (auto& w : PG.draw) w.fresh = false;
    }
    GoreFrame(now);
    PwPlay(PG.skin, now, dt);
    PwClothes(rend);
    if (!*((uint8_t*)rend + PW.offOn)) return;  // switched off in this player's settings, or not started up yet
    size_t n = 0;
    for (; n < PG.draw.size() && (n < 4 || (PG.anew && PieceOn("GOREKEEP_OFF"))); n++) {  // each is a drawing on a small picture, 64 by 64
        const PlayerWound& w = PG.draw[n];
        Il2CppObject *a = g_dog.skelBones[w.part], *b = g_dog.skelBones[w.partB];
        if (!Alive(a) || !Alive(b)) continue;
        const Vec3 at = PwWorld(a, w.a);
        PwDrawOn(rend, w);
        PW.nDrawn++;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("your friend was hurt by %s: drawn on part %d of their body", kPwName[w.kind], w.part);
        if (w.fresh) PwSplash(a, at, w, now);
    }
    PG.draw.erase(PG.draw.begin(), PG.draw.begin() + (long)n);
    PG.anew = false;
}

static void PlayerWoundFrame(double now) {
    if (PwOff() || g_cfg.mode == Config::OFF || !R.tried) return;
    if (!PW.tried) ResolvePlayerWounds();
    if (!PW.ok) return;
    static double was = 0;
    const float dt = was && now > was ? fminf((float)(now - was), 0.1f) : 0.014f;
    was = PW.now = now;
    PW.inside = false;  // if the game threw something in the middle of Player.Damage
    PwMine(now, dt);
    EachFriend([&] { PwTheirs(now, dt); });
    if ((PW.nTold || PW.nDrawn) && now - PW.saidAt > 60) {
        LOG("wounds on players in the last minute: %d of yours told, %d of your friend's drawn", PW.nTold, PW.nDrawn);
        PW.nTold = PW.nDrawn = 0, PW.saidAt = now;
    }
}
