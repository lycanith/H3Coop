// voice.inc: voice chat
// Your microphone is read by a thread of its own
#include <dlfcn.h>
#include <pthread.h>
#include "voice_rules.h"
static bool VoiceOff() {
    static const bool off = TEST_SWITCH("VOICE_OFF");
    return off;
}

// ==== the microphone ====
enum MicState : int { MIC_SHUT, MIC_OPENING, MIC_OPEN, MIC_FAILED };
static struct {
    std::atomic<bool> want{false}, runs{false};
    std::atomic<int> state{MIC_SHUT}, error{0}, rate{0};
    std::atomic<uint32_t> zeros{0};  // samples in a row that are exactly nothing: no microphone behind it
    VoiceRing ring;
} g_mic;
static void MicListen() {
    void* lib = dlopen("libaaudio.so", RTLD_NOW);
#define AA(ret, name, ...) auto name = lib ? (ret(*)(__VA_ARGS__))dlsym(lib, "AAudio" #name) : nullptr
    AA(int, _createStreamBuilder, void**);
    AA(void, StreamBuilder_setDirection, void*, int); AA(void, StreamBuilder_setFormat, void*, int); AA(void, StreamBuilder_setChannelCount, void*, int);
    AA(void, StreamBuilder_setSampleRate, void*, int); AA(void, StreamBuilder_setInputPreset, void*, int); AA(int, StreamBuilder_openStream, void*, void**);
    AA(int, StreamBuilder_delete, void*); AA(int, Stream_requestStart, void*); AA(int, Stream_read, void*, void*, int, int64_t); AA(int, Stream_requestStop, void*);
    AA(int, Stream_close, void*); AA(int, Stream_getSampleRate, void*); AA(int, Stream_getChannelCount, void*); AA(int, Stream_getFormat, void*);
#undef AA
    void *b = nullptr, *s = nullptr;
    int r = -1;
    VoiceTurn turn;
    if (_createStreamBuilder && StreamBuilder_setDirection && StreamBuilder_setFormat && StreamBuilder_setChannelCount && StreamBuilder_setSampleRate && StreamBuilder_openStream && StreamBuilder_delete &&
        Stream_requestStart && Stream_read && Stream_requestStop && Stream_close && Stream_getSampleRate && Stream_getChannelCount && Stream_getFormat && !(r = _createStreamBuilder(&b))) {
        StreamBuilder_setDirection(b, 1), StreamBuilder_setFormat(b, 1), StreamBuilder_setChannelCount(b, 1);  // input; 16 bit
        if (StreamBuilder_setInputPreset) StreamBuilder_setInputPreset(b, 7);  // voice: a headset takes its own sound out again
        for (int rate : {kVoRate, 48000, 16000}) {  // not every microphone has every rate
            StreamBuilder_setSampleRate(b, rate), s = nullptr;
            r = StreamBuilder_openStream(b, &s);
            const int is = r ? 0 : Stream_getSampleRate(s);
            if (!r && (Stream_getChannelCount(s) != 1 || Stream_getFormat(s) != 1 || is < 8000 || is > 48000)) r = -2;
            turn.from = is;
            if (!r) break;
            if (s) Stream_close(s), s = nullptr;
        }
        StreamBuilder_delete(b);
        g_mic.rate = r ? 0 : turn.from;
        if (!r) r = Stream_requestStart(s);
    }
    if (!r) {
        g_mic.state = MIC_OPEN;
        int16_t x[160];
        while (g_mic.want.load()) {
            const int k = Stream_read(s, x, 160, 100000000LL);
            if (k < 0) {
                r = k;  // unplugged
                break;
            }
            bool some = false;
            for (int i = 0; i < k; i++) some |= x[i] != 0;
            if (some) g_mic.zeros = 0;
            else g_mic.zeros += k;
            int16_t y[320];
            if (k > 0) g_mic.ring.put(y, turn.run(x, k, y));  // nobody takes it, a level loads: gone
        }
        Stream_requestStop(s);
    }
    if (s) Stream_close(s);
    g_mic.error = r;
    g_mic.state = r ? MIC_FAILED : MIC_SHUT;
    g_mic.runs = false;
}
static void* MicThread(void*) { return MicListen(), nullptr; }
static void (*g_micStart)() = [] {  // the tests have none
    pthread_t t;
    g_mic.runs = true, g_mic.state = MIC_OPENING, g_mic.zeros = 0;
    if (pthread_create(&t, nullptr, MicThread, nullptr)) g_mic.runs = false, g_mic.state = MIC_FAILED;
    else pthread_detach(t);
};

// ==== a friend's mouth ====
struct VoiceDspDesc {  // FMOD_DSP_DESCRIPTION, 2.03
    uint32_t sdk = 110;
    char name[32] = "H3Coop voice";
    uint32_t version = 0x10000;
    int ins = 0, outs = 1;
    void *create = nullptr, *release = nullptr, *reset = nullptr;
    int (*read)(void**, float*, float*, unsigned, int, int*) = nullptr;
    void *process = nullptr, *setPosition = nullptr;
    int params = 0;
    void *param[10] = {}, *user = nullptr, *sys[3] = {};
};
static_assert(sizeof(void*) != 8 || sizeof(VoiceDspDesc) == 216, "FMOD_DSP_DESCRIPTION");
static struct {
    bool tried = false, ok = false;
    int rate = 48000;
    const MethodInfo* core = nullptr;
    int (*createDsp)(void*, VoiceDspDesc*, void**) = nullptr;
    int (*playDsp)(void*, void*, void*, int, void**) = nullptr;
    int (*format)(void*, unsigned, int, int) = nullptr;
    int (*rates)(void*, int*, int*, int*) = nullptr;
    int (*mode)(void*, unsigned) = nullptr;
    int (*range)(void*, float, float) = nullptr;
    int (*place)(void*, Vec3*, Vec3*) = nullptr;
    int (*volume)(void*, float) = nullptr;
    int (*doppler)(void*, float) = nullptr;
    int (*priority)(void*, int) = nullptr;
    int (*pause)(void*, int) = nullptr;
    int (*playing)(void*, int*) = nullptr;
    int (*stop)(void*) = nullptr;
} VS;
struct VoiceMouth {
    VoiceIn in;
    void *dsp = nullptr, *ch = nullptr;
    bool flat = false;       // the radio: from nowhere
    double heardAt = -1e9, lookAt = 0, tryAt = 0, wallAt = 0;
    int logs = 0, casts = 0;
    uint32_t session = 0;    // whose game: a new one counts its packets from the start
};
static PerFriend<VoiceMouth> g_mouthOf;
#define g_mouth g_mouthOf[g_who]
static struct {
    bool read = false, on = false, told = false, asked = false, allowed = false, talks = false;
    bool radio = false, head = false;  // held just now: on the wrist (voicewrist.inc), at your head (headradio.inc)
    double askedAt = 0, lookAt = 0, triedAt = -1e9, sumAt = 0;
    const MethodInfo *has = nullptr, *ask = nullptr;
    int was = MIC_SHUT, sent = 0;
    bool looked = false;
    VoiceOut out;
    std::vector<std::string> muted;  // by name: until the game is closed, also if they leave and come back
} g_vo;
static int VoiceFill(void** state, float*, float* out, unsigned n, int, int* channels) {  // the sound engine's thread
    void* user = nullptr;
    void** fn = (void**)state[5];  // FMOD_DSP_STATE.functions; getuserdata
    if (fn) ((int (*)(void**, void**))fn[11])(state, &user);
    if (user) ((VoiceIn*)user)->render(out, (int)n, VS.rate, *channels);
    else memset(out, 0, sizeof(float) * n * *channels);
    return 0;
}
static bool VoiceSounds() {
    if (VS.tried) return VS.ok;
    void* lib = dlopen("libfmod.so", RTLD_NOW | RTLD_NOLOAD);  // the game's own
    if (!lib) lib = dlopen("libfmod.so", RTLD_NOW);  // a system that doesn't know that question
    VS.core = FindMethod(FindClass("FMODUnity", "RuntimeManager"), "get_CoreSystem", 0);
    VS.tried = true;
    if (lib) {
#define FM(field, name) VS.field = (decltype(VS.field))dlsym(lib, "FMOD5_" name)
        FM(createDsp, "System_CreateDSP"), FM(playDsp, "System_PlayDSP"), FM(format, "DSP_SetChannelFormat"), FM(rates, "System_GetSoftwareFormat"), FM(mode, "Channel_SetMode");
        FM(range, "Channel_Set3DMinMaxDistance"), FM(place, "Channel_Set3DAttributes"), FM(volume, "Channel_SetVolume"), FM(doppler, "Channel_Set3DDopplerLevel");
        FM(priority, "Channel_SetPriority"), FM(pause, "Channel_SetPaused"), FM(playing, "Channel_IsPlaying"), FM(stop, "Channel_Stop");
#undef FM
    }
    VS.ok = VS.core && VS.createDsp && VS.playDsp && VS.format && VS.rates && VS.mode && VS.range && VS.place && VS.volume && VS.doppler && VS.priority && VS.pause && VS.playing && VS.stop;
    LOG("voice chat: hearing others: %s", VS.ok ? "available" : lib ? "missing" : "missing (the game's sound engine wasn't found)");
    return VS.ok;
}
static Vec3 VoiceHead() { return {g_smooth[0].px, g_smooth[0].py + GhostLift(), g_smooth[0].pz}; }
static void VoiceFlat(bool flat) {
    g_mouth.flat = flat;
    VS.mode(g_mouth.ch, flat ? 0x8u : 0x10u | 0x00800000u);  // 2D; or 3D, fading as in the open air and gone at the end
}
static void VoiceShut() {
    if (g_mouth.ch) VS.stop(g_mouth.ch);
    g_mouth.ch = nullptr;
}
static int VoiceChannel(VoiceIn& in, void*& dsp, void*& to) {  // a channel that plays what's in there, still paused. 0: it's there
    Il2CppObject* core = SafeInvoke(VS.core, nullptr, nullptr, "voice chat");
    void *sys = core ? *(void**)((char*)core + 0x10) : nullptr, *ch = nullptr;
    int a = 0, b = 0, r = sys ? 0 : -1;
    if (!r && !dsp) {
        VoiceDspDesc d;
        d.read = VoiceFill, d.user = &in;
        if (!VS.rates(sys, &VS.rate, &a, &b) && VS.rate < 8000) VS.rate = 48000;
        if (!(r = VS.createDsp(sys, &d, &dsp))) VS.format(dsp, 0, 1, 2);  // one channel, mono
        else dsp = nullptr;
    }
    if (!r) r = VS.playDsp(sys, dsp, nullptr, 1, &ch);
    if (r || !ch) return dsp = nullptr, r ? r : -1;
    to = ch;
    return 0;
}
static bool VoiceLoudThere();
static float VoiceWant();
static bool VoiceMouthOpen(bool flat, double now) {
    if (g_mouth.ch || now - g_mouth.tryAt < 2) return g_mouth.ch;
    g_mouth.tryAt = now;
    if (!VoiceSounds()) return false;
    void* ch = nullptr;
    if (const int r = VoiceChannel(g_mouth.in, g_mouth.dsp, ch)) {
        if (LogMore(g_mouth.logs, 5)) LOG("voice chat: player %d can't be heard: the sound engine says %d", TheirNumber() + 1, r);
        return false;
    }
    g_mouth.ch = ch;
    Vec3 at = VoiceHead(), still = {0, 0, 0};
    // VOICEFADE_OFF
    static const bool as66 = TEST_SWITCH("VOICEFADE_OFF");
    VoiceFlat(flat), VS.range(ch, !VoiceLoudThere() ? 4 : as66 ? 8 : 5, as66 ? 60 : 45), VS.doppler(ch, 0), VS.priority(ch, 0), VS.volume(ch, 1), VS.place(ch, &at, &still);
    VS.pause(ch, 0);
    if (LogMore(g_mouth.logs, 5)) LOG("voice chat: player %d is heard%s", TheirNumber() + 1, flat ? ", over the radio" : "");
    return true;
}
// Walls dull a voice
static bool VoiceBlocked(Vec3 from, Vec3 to, float shy, float* dist = nullptr) {  // shy: so far before its end it's looked for
    const Vec3 way = VAdd(to, from, -1.f);
    const float len = sqrtf(VDot(way, way)) - shy;
    if (!(len > 0.05f) || !isfinite(len)) return false;
    alignas(8) char hit[96] = {};  // RaycastHit
    g_mouth.casts++;
    const bool any = ((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(from, 0.03f, VNorm(way), hit, len, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast);
    if (any && dist) memcpy(dist, hit + 28, 4);
    return any;
}
static float VoiceWallNow(Vec3 me, Vec3 head) {
    static const bool off = TEST_SWITCH("VOICEWALL_OFF");
    if (off || !g_mSphereCast || !g_bodyMask) return 0;
    const Vec3 way = VAdd(head, me, -1.f);
    const float len = sqrtf(VDot(way, way));
    float mine = 0, theirs = 0;
    if (!(len < 100) || !VoiceBlocked(me, head, 0.2f, &mine)) return 0;
    VoiceBlocked(head, me, 0.2f, &theirs);
    const Vec3 side = QRot(YawQuat(atan2f(way.x, way.z)), {0.7f, 0, 0});
    const int around = VoiceBlocked(me, VAdd(head, side, 1.f), 0) + VoiceBlocked(me, VAdd(head, side, -1.f), 0) + VoiceBlocked(me, {head.x, head.y + 0.7f, head.z}, 0);
    const float solid = len - mine - theirs;
    return VoiceWallOf(true, around, isfinite(solid) ? solid : 0);
}
static void VoiceMouthFrame(double now) {
    if (!g_mouth.ch) return;
    int plays = 1;
    if (now - g_mouth.lookAt > 1) {
        g_mouth.lookAt = now;
        if (VS.playing(g_mouth.ch, &plays) || !plays) return void(g_mouth.ch = nullptr);  // taken away: made anew with the next word
    }
    if (!PeerLive() || now - g_mouth.heardAt > 5 || (!g_mouth.flat && !FriendHere())) return VoiceShut();
    if (g_mouth.flat) return g_mouth.in.wall.store(0);
    Vec3 at = VoiceHead(), still = {0, 0, 0};
    VS.place(g_mouth.ch, &at, &still);
    if (now - g_mouth.wallAt < 0.2 || now - g_mouth.heardAt > 1) return;
    g_mouth.wallAt = now;
    const float was = g_mouth.in.wall, is = VoiceWallNow(g_myHeadPos, at);
    g_mouth.in.wall = is;
    static int logs = 0;
    if ((was > 0) != (is > 0) && LogMore(logs, 20)) LOG("voice chat: player %d is %s (%.2f) (157)", TheirNumber() + 1, is > 0 ? "behind a wall: duller" : "in the open again", is);
}

// ==== muted here ====
static bool VoiceMuted(int seat) { return std::find(g_vo.muted.begin(), g_vo.muted.end(), PlayerName(seat)) != g_vo.muted.end(); }
static void VoiceMute(int seat, bool on) {
    const std::string n = PlayerName(seat);
    g_vo.muted.erase(std::remove(g_vo.muted.begin(), g_vo.muted.end(), n), g_vo.muted.end());
    if (on) g_vo.muted.push_back(n);
    LOG("voice chat: you've %s player %d", on ? "muted" : "unmuted", seat + 1);
    EachFriend([&] { if (on && TheirNumber() == seat) VoiceShut(); });
}
static float VoiceTalks() { return NowSec() - g_mouth.heardAt < 0.25 && !VoiceMuted(TheirNumber()) ? fminf(1, g_mouth.in.loud / 6000) : 0; }  // g_who speaks: how loud. 0: no
static void OnVoicePacket(const char* buf, size_t n) {
    VoicePacket p;
    if (VoiceOff() || n < kVoHead || n > sizeof(p) || !FairOk(FAIR_VOICE)) return;
    memcpy(&p, buf, n);
    const bool radio = p.flags & VF_RADIO;
    if (g_mouth.session != M.inSession) g_mouth.session = M.inSession, g_mouth.in.any = false;
    g_mouth.in.want = VoiceWant();
    if (VoiceMuted(TheirNumber()) || (!radio && !FriendHere()) || !g_mouth.in.packet(p, n)) return;
    const double now = NowSec();
    g_mouth.heardAt = now;
    if (!VoiceMouthOpen(radio, now)) return;
    if (radio != g_mouth.flat) VoiceFlat(radio);
}

// ==== yours ====
static bool VoiceMicOn() {
    SwitchRead("mic", &g_vo.read, &g_vo.on);
    return g_vo.on && !VoiceOff();
}
static void VoiceMic(bool on) {
    if (VoiceMicOn() == on) return;
    g_vo.on = on;
    if (on) g_vo.asked = false, g_vo.triedAt = -1e9;
    SwitchKeep("mic", "# mic: 1 = others hear you (voice chat), 0 = your microphone is closed (also on the wrist menu)\n", "your microphone", on);
}
// How loud the others are for you: a setting of your own
static int g_voLoud = -1;
static bool VoiceLoudThere() { return !VoiceOff() && !TEST_SWITCH("VOICELOUD_OFF"); }
static int VoiceLoud() {  // 0 quieter, 1 normal, 2 louder
    if (g_voLoud < 0 && g_dataDir[0]) g_voLoud = std::max(0, std::min(2, SwitchNumber("voices", 1)));
    return g_voLoud < 0 ? 1 : g_voLoud;
}
static float VoiceWant() {
    // VOICESOFT_OFF
    static const bool as63 = TEST_SWITCH("VOICESOFT_OFF");
    static const float to[2][3] = {{3500, 5250, 9000}, {3500, 7000, 11000}};
    return VoiceLoudThere() ? to[as63][VoiceLoud()] : 0;
}
static void VoiceLoudNext() {
    g_voLoud = (VoiceLoud() + 1) % 3;
    LOG("voice chat: others are %s for you from now on", g_voLoud == 0 ? "quieter" : g_voLoud == 1 ? "as loud as usual" : "louder");
    SwitchWrite("voices", "# voices: how loud others are in voice chat, 0 = quieter, 1 = normal, 2 = louder (also on the wrist menu)\n", "how loud voices are", g_voLoud);
}
static const char* VoiceLoudSays() { return VoiceLoud() == 0 ? TX("Quieter") : VoiceLoud() == 1 ? TX("Normal") : TX("Louder"); }
// For the wrist menu: how it stands
static const char* VoiceSays() {
    if (!VoiceMicOn()) return TX("Muted");
    if (g_mic.state == MIC_FAILED) return g_vo.allowed ? TX("Not found") : TX("Not allowed");
    if (!g_vo.allowed && g_vo.asked) return TX("Waiting for permission");
    return g_mic.state == MIC_OPEN && g_mic.zeros > (uint32_t)kVoRate * 3 ? TX("On, but silent") : TX("On");
}
static bool VoiceAllowed(double now) {  // Android asks the player once; whoever has said yes isn't asked again
    if (g_vo.allowed) return true;
    if (!g_vo.looked) {
        g_vo.looked = true;
        Il2CppClass* P = FindClass("UnityEngine.Android", "Permission");
        g_vo.has = FindMethod(P, "HasUserAuthorizedPermission", 1), g_vo.ask = FindMethod(P, "RequestUserPermission", 2);
        LOG("voice chat: asking for the microphone: %s", g_vo.has && g_vo.ask ? "available" : "missing");
    }
    if (now - g_vo.lookAt > 0.5) {
        g_vo.lookAt = now;
        void* a[2] = {il2cpp_string_new("android.permission.RECORD_AUDIO"), nullptr};
        g_vo.allowed = g_vo.has && BoxedTrue(SafeInvoke(g_vo.has, nullptr, a, "voice chat: the permission"));
        if (!g_vo.allowed && !g_vo.asked) {
            g_vo.asked = true, g_vo.askedAt = now;
            LOG("voice chat: asking for the microphone");
            if (g_vo.ask) SafeCall(g_vo.ask, nullptr, a, "voice chat: the permission");
        } else if (g_vo.allowed) LOG("voice chat: the microphone is allowed");
    }
    return g_vo.allowed || (g_vo.asked && now - g_vo.askedAt > 6);  // no answer: trying does no harm, it fails or is silent
}
// ==== what you hear of your own radio ====
static struct {
    VoiceIn in;
    VoiceRadio fx;
    void *dsp = nullptr, *ch = nullptr;
    bool air = false, told = false;           // they hear you now; it was said that there's no microphone
    double heldAt = 0, shutAt = 0, openAt = -1e9, tryAt = -1e9;
    int bloops = 0;
} g_ear;
static void EarShut() {
    if (g_ear.ch) VS.stop(g_ear.ch);
    g_ear.ch = nullptr;
}
static void EarBloop(int kind, double now) {
    static const bool off = TEST_SWITCH("RADIOBLOOP_OFF");
    if (off || !VoiceSounds()) return;
    int plays = 1;
    if (g_ear.ch && (VS.playing(g_ear.ch, &plays) || !plays)) g_ear.ch = nullptr;  // taken away
    if (!g_ear.ch) {
        if (now - g_ear.tryAt < 2) return;
        g_ear.in.ring.skip(VoiceRing::N);  // what's left of an earlier one: nobody reads it just now
        if (VoiceChannel(g_ear.in, g_ear.dsp, g_ear.ch)) return void(g_ear.tryAt = now);
        VS.mode(g_ear.ch, 0x8), VS.priority(g_ear.ch, 0), VS.volume(g_ear.ch, 1), VS.pause(g_ear.ch, 0);
    }
    if (g_ear.in.ring.here() > 300u * kVoMs) return;  // clicked again and again
    int16_t s[130 * kVoMs];
    static const bool notes = TEST_SWITCH("RADIOSTATIC_OFF");
    g_ear.in.ring.put(s, notes ? g_ear.fx.bloop(s, kind) : g_ear.fx.keyed(s, kind)), g_ear.in.ended.store(true), g_ear.bloops++;
    g_ear.shutAt = now + 1;
}
static void EarFrame(bool held, bool wants, double now) {  // held: you hold the radio; wants: the microphone is allowed and asked for
    if (g_mic.want && g_mic.state == MIC_OPEN) g_ear.openAt = now;
    const bool air = held && now - g_ear.openAt < (g_ear.air ? 0.4 : 0.001);  // let go and pressed again at once: it opens anew
    static int logs = 0;
    if (!held) g_ear.heldAt = now, g_ear.told = false;
    if (air != g_ear.air) {
        g_ear.air = air;
        EarBloop(air ? 0 : 1, now);
        if (LogMore(logs, 20)) LOG("voice chat: you're %s", air ? g_vo.head ? "on the radio, your hand at your head" : "on the radio, by the wrist menu" : "off the radio");
    } else if (held && wants && !air && !g_ear.told && now - g_ear.heldAt > 1.5) {  // it opens within some hundredths of a second
        g_ear.told = true;
        EarBloop(2, now);
        NoticeSay(TX("Your radio can't hear you: no microphone"), 4);
        if (LogMore(logs, 20)) LOG("voice chat: you hold the radio, but there's no microphone");
    }
    if (g_ear.ch && !g_ear.air && now > g_ear.shutAt) EarShut();
}
static void VoiceFrame(double now) {  // before the frame's packets go out
    if (VoiceOff()) return;
    const bool with = g_cfg.mode != Config::OFF && AnyLive(), on = VoiceMicOn(), radio = with && (g_vo.radio || g_vo.head);
    if (with && !g_vo.told) {
        g_vo.told = true;
        if (!on && SwitchNumber("mic", -1) < 0) NoticeSay(TX("Your microphone is off. Turn it on from your wrist menu"), 7);
    }
    const bool want = (radio || (with && on && FriendsHere())) && VoiceAllowed(now);
    g_mic.want = want;
    const int is = g_mic.state;
    if (want && !g_mic.runs && (is != MIC_FAILED || now - g_vo.triedAt > 5)) g_vo.triedAt = now, g_mic.ring.skip(VoiceRing::N), g_micStart();
    if (is != g_vo.was) {
        g_vo.was = is;
        static int logs = 0;
        if (is != MIC_OPENING && LogMore(logs, 20)) LOG("voice chat: your microphone is %s", is == MIC_OPEN ? ("open, " + std::to_string(g_mic.rate) + " a second").c_str() : is == MIC_SHUT ? "closed" : ("not there: " + std::to_string(g_mic.error)).c_str());
    }
    EarFrame(radio, want, now);
    auto send = [&](const VoicePacket& p, size_t n) {
        g_vo.sent++;
        bool all = p.flags & VF_RADIO;
        if (!all) all = true, EachFriend([&] { all &= !PeerLive() || FriendHere(); });
        if (all) return NetSend(&p, n);
        EachFriend([&] {
            if (!FriendHere()) return;
            To to(g_who);
            NetSend(&p, n);
        });
    };
    if (g_mic.ring.here() > (uint32_t)kVoRate / 3) g_mic.ring.skip(g_mic.ring.here() - kVoBlock * 2);  // a long frame: what's old isn't said any more
    int16_t s[kVoBlock];
    if (!want) g_mic.ring.skip(VoiceRing::N), g_vo.out.end(send);
    else while (g_mic.ring.get(s, kVoBlock)) g_vo.out.block(s, radio, on, send);
    g_vo.talks = g_vo.out.live;
    EachFriend([&] { VoiceMouthFrame(now); });
    if (now - g_vo.sumAt > 60) {
        g_vo.sumAt = now;
        static int logs = 0;
        uint32_t came = 0, lost = 0, gaps = 0, wait = 0;
        EachFriend([&] { auto& m = g_mouth.in; came += m.came, lost += m.lost, gaps += m.gaps, wait = std::max(wait, m.need.load()), m.came = m.lost = 0, m.gaps = 0, m.seen = 0; });
        if ((g_vo.sent || came) && LogMore(logs, 30)) LOG("voice chat: a minute: %d packets sent, %u came, %u lost, ran dry %u times, heard %u ms late; your room is %.0f loud", g_vo.sent, came, lost, gaps, wait / kVoMs, g_vo.out.quiet);
        g_vo.sent = 0;
    }
}
