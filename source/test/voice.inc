// Part of "units" (ONLY=voice): voice chat and the radio (src/voice.inc, src/voice_rules.h, src/headradio.inc, 157)
static std::vector<int16_t> VoSpeech(double secs, float loud, uint32_t seed = 7) {
    std::vector<int16_t> v((size_t)(secs * kVoRate));
    double ph[3] = {};
    for (size_t i = 0; i < v.size(); i++) {
        const double t = i / (double)kVoRate, syl = sin(3.14159 * fmod(t * 4, 1.0)), hz = 130 + 25 * sin(t * 5);
        const double f[3] = {hz, 5 * hz + 200 * sin(t * 11), 14 * hz};
        double x = 0;
        for (int k = 0; k < 3; k++) ph[k] += 6.28318 * f[k] / kVoRate, x += sin(ph[k]) / (k + 1);
        seed = seed * 1664525u + 1013904223u;
        v[i] = (int16_t)(x * syl * loud + ((int)(seed >> 24) - 128) * 0.3);
    }
    return v;
}
static std::vector<int16_t> VoNoise(double secs, float loud) {
    std::vector<int16_t> v((size_t)(secs * kVoRate));
    uint32_t seed = 3;
    for (auto& s : v) seed = seed * 1664525u + 1013904223u, s = (int16_t)(((int)(seed >> 20) - 2048) / 2048.f * loud);
    return v;
}
static void VoWav(const char* name, const std::vector<float>& s, int rate) {
    const char* to = getenv("VOICE_WAV");
    FILE* f = to ? fopen((std::string(to) + "/" + name + ".wav").c_str(), "wb") : nullptr;
    if (!f) return;
    const uint32_t n = (uint32_t)s.size() * 2, h[11] = {0x46464952, n + 36, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, (uint32_t)rate, (uint32_t)rate * 2, 2 | 16 << 16, 0x61746164, n};
    fwrite(h, 1, 44, f);
    for (float x : s) { int16_t i = (int16_t)(fmaxf(-1, fminf(1, x)) * 32000); fwrite(&i, 2, 1, f); }
    fclose(f);
}
struct VoSent { VoicePacket p; size_t n; double at; };
static std::vector<VoSent> VoSay(VoiceOut& o, const std::vector<int16_t>& s, bool radio, double t0 = 0) {
    std::vector<VoSent> v;
    double t = t0;
    auto send = [&](const VoicePacket& p, size_t n) { v.push_back({p, n, t}); };
    for (size_t i = 0; i + kVoBlock <= s.size(); i += kVoBlock) t += 0.02, o.block(&s[i], radio, true, send);
    if (radio) o.end(send);
    return v;
}
static float VoTone(const std::vector<float>& s, int rate, double hz) {  // how much of that tone is in it
    double a = 0, b = 0;
    for (size_t i = 0; i < s.size(); i++) a += s[i] * cos(6.28318 * hz * i / rate), b += s[i] * sin(6.28318 * hz * i / rate);
    return (float)(2 * sqrt(a * a + b * b) / s.size());
}
static struct { int made = 0, plays = 0, stops = 0, playing = 1; unsigned mode = 0; float near = 0, far = 0; Vec3 at = {}; VoiceIn* user = nullptr; void* fns[12] = {}; } g_vof;
static int VoUser(void**, void** u) { *u = g_vof.user; return 0; }
static void VoiceTest(const std::function<void(bool, const char*)>& check) {
    check(!VoiceOff(), "3370: voice chat is built in (VOICE_OFF: none of it)");
    if (VoiceOff()) return;
    {   // five bits a sample
        const auto s = VoSpeech(2, 5000);
        VoiceCode a, b;
        double err = 0, all = 0;
        for (int16_t x : s) { const int y = VoiceStep(b, VoiceEncode(a, x)); err += (double)(x - y) * (x - y), all += (double)x * x; }
        const double db = 10 * log10(all / err);
        printf("  (%.1f dB above its own noise)\n", db);
        check(db > 25, "3371: packed to a third, a voice stays a voice");
        // 3460: a microphone with another rate
        double worst = 0;
        for (int from : {48000, 16000}) {
            VoiceTurn t; t.from = from; std::vector<int16_t> out; int16_t y[320];
            for (int k = 0; k < from; k += 160) { int16_t x[160]; for (int i = 0; i < 160; i++) x[i] = (int16_t)(8000 * sin(6.28318 * 440 * (k + i) / from)); const int n = t.run(x, 160, y); out.insert(out.end(), y, y + n); }
            std::vector<float> f; for (int16_t v : out) f.push_back(v / 8000.f); worst = fmax(worst, fabs(VoTone(f, kVoRate, 440) - 1) + fabs((double)out.size() - kVoRate) / kVoRate);
        }
        check(worst < 0.03, "3460: a microphone that only has 48,000 or 16,000 samples a second sounds the same");
    }
    {   // only while somebody speaks
        VoiceOut o;
        const auto room = VoSay(o, VoNoise(5, 200), false);
        const auto said = VoSay(o, VoSpeech(3, 1500), false), after = VoSay(o, VoNoise(3, 200), false);
        size_t bytes = 0;
        for (auto& x : said) bytes += x.n;
        printf("  (%zu packets of a quiet room, %zu of 3 s of speech, %.1f KB a second, %zu after it)\n", room.size(), said.size(), bytes / 3e3, after.size());
        check(room.empty() && said.size() > 60 && bytes / 3 < 17000, "3372: a quiet room sends nothing, a voice 15 KB a second");
        check(said[0].p.flags == VF_FIRST && said[0].at < 0.15 && !after.empty() && after.size() < 16 && after.back().p.flags == VF_LAST, "3373: its first word at once; it ends within half a second");
        VoiceOut l;
        VoSay(l, VoSpeech(20, 400), false);
        VoiceOut h;
        VoSay(h, VoSpeech(20, 9000), false);
        printf("  (quiet: %.1f times as loud, loud: %.1f)\n", l.gain, h.gain);
        check(l.gain > 3 && h.gain < 1, "3374: a quiet microphone is made louder, a loud one quieter");
        VoiceOut f;
        VoSay(f, VoNoise(12, 900), false);
        check(VoSay(f, VoNoise(3, 900), false).empty(), "3375: a fan that never stops isn't speech");
    }
    auto hear = [](VoiceIn& in, const std::vector<VoSent>& v, int rate, double secs, uint32_t seed, int drop, double late) {  // drop: percent. late: up to so many s
        std::vector<std::pair<double, size_t>> q;
        auto dice = [&] { return (seed = seed * 1664525u + 1013904223u) >> 16; };
        for (size_t i = 0; i < v.size(); i++) if ((int)(dice() % 100) >= drop) q.push_back({v[i].at + (dice() % 1000) / 1000.0 * late, i});
        std::sort(q.begin(), q.end());
        std::vector<float> out((size_t)(secs * rate));
        const int step = 512;
        size_t k = 0;
        for (size_t i = 0; i + step <= out.size(); i += step) {
            for (; k < q.size() && q[k].first <= i / (double)rate; k++) in.packet(v[q[k].second].p, v[q[k].second].n);
            in.render(&out[i], step, rate, 1);
        }
        return out;
    };
    {   // heard
        VoiceOut o;
        auto v = VoSay(o, VoSpeech(6, 3000), false); for (auto& x : VoSay(o, VoNoise(0.6, 50), false, 6)) v.push_back(x);
        static VoiceIn a, b, c;
        const auto good = hear(a, v, 48000, 7, 1, 0, 0), bad = hear(b, v, 24000, 7, 2, 10, 0.06), far = hear(c, v, 48000, 7, 3, 2, 0.12);
        VoWav("head", good, 48000), VoWav("head-bad-line", bad, 24000);
        auto starts = [](const std::vector<float>& s, int rate) { for (size_t i = 0; i < s.size(); i++) if (fabsf(s[i]) > 0.02f) return i / (double)rate; return 99.0; };
        auto jumps = [](const std::vector<float>& s) { int n = 0; for (size_t i = 1; i < s.size(); i++) n += fabsf(s[i] - s[i - 1]) > 0.35f; return n; };
        double e = 0;
        for (float x : good) e += x * x;
        printf("  (first heard after %.0f ms, loudness %.3f; %u gaps; a bad line: %u lost, %u gaps, %u ms collected; a far one: %u gaps, %u ms)\n", starts(good, 48000) * 1000, sqrt(e / good.size()), a.gaps.load(), b.lost, b.gaps.load(), b.need / kVoMs, c.gaps.load(), c.need / kVoMs);
        check(starts(good, 48000) < 0.25 && a.gaps == 0 && a.lost == 0 && jumps(good) == 0, "3376: heard a quarter of a second later at most, in one piece");
        check(b.lost > 5 && b.need > 70 * kVoMs && b.need <= 250 * kVoMs && jumps(bad) < 40, "3377: a bad line: what's lost is a short hole, and more is collected first");
        check(a.ring.here() == 0 && b.ring.here() < 250 * kVoMs, "3378: nothing piles up");
        const auto again = a.came;
        VoicePacket p = v[v.size() - 9].p;
        a.packet(p, sizeof(p));
        p.step = 89;
        p.seq = (uint16_t)(a.last + 1);
        const bool wrong = a.packet(p, sizeof(p)) || a.packet(p, 3) || a.packet(p, sizeof(p) + 1);
        check(a.came == again && !wrong, "3379: late, twice or nonsense: left out");
        uint32_t seed = 5;
        for (int i = 0; i < 20000; i++) { for (size_t k = 4; k < sizeof(p); k++) seed = seed * 1664525u + 1013904223u, ((uint8_t*)&p)[k] = seed >> 24; c.packet(p, kVoHead + seed % (sizeof(p) - kVoHead + 1)); if (i % 3 == 0) { float o2[512]; c.render(o2, 256, 48000, 2); for (float x : o2) if (!(fabsf(x) < 4)) wrong ? (void)0 : check(false, "3379: a number that isn't one"); } }
        static VoiceIn far2;
        VoiceOut o2;
        const auto w = VoSay(o2, VoSpeech(3, 3000), false);
        for (auto& x : w) far2.packet(x.p, x.n);  // nobody listens meanwhile
        std::vector<float> out(48000);
        far2.render(out.data(), 512, 48000, 1);
        check(far2.ring.here() < 94 * kVoMs, "3380: out of hearing and back: what's old isn't heard any more");
    }
    {   // 5412, 5413: how loud others are here
        auto level = [&](float mic, float want) { VoiceOut o; static VoiceIn in[8]; static int k = 0; VoiceIn& i = in[k++]; i.want = want; const auto h = hear(i, VoSay(o, VoSpeech(6, mic), false), 48000, 6, 1, 0, 0);
            double e = 0; float top = 0; size_t n = 0; for (size_t j = h.size() / 2; j < h.size(); j++) if (fabsf(h[j]) > 0.004f) e += h[j] * h[j], n++, top = fmaxf(top, fabsf(h[j])); return std::make_pair((float)sqrt(e / std::max<size_t>(n, 1)), top); };
        const auto was = level(400, 0), now = level(400, 7000), more = level(400, 11000), shout = level(9000, 11000);
        printf("  (a quiet friend: %.3f as it came, %.3f normal, %.3f louder; one who shouts %.3f, at most %.2f)\n", was.first, now.first, more.first, shout.first, shout.second);
        check(now.first > was.first * 1.5f && more.first > now.first * 1.15f, "5412: a quiet friend is brought up, more with the setting");
        check(shout.first < more.first * 1.6f && shout.second < 1, "5413: one who shouts isn't much louder than that, and nothing is cut off");
    }
    {   // 5975-5977: a wall between you (VOICEWALL_OFF: in the mod, below)
        VoiceOut o; const auto v = VoSay(o, VoSpeech(4, 3000), false); static VoiceIn in[3]; std::vector<float> h[3]; const float much[3] = {0, 0.8f, 1};
        auto part = [](const std::vector<float>& s, double lo, double hi) { double e = 0; for (double f = lo; f < hi; f *= 1.03) e += pow(VoTone(s, 48000, f), 2); return sqrt(e); };
        double low[3], up[3], all[3]; for (int i = 0; i < 3; i++) { in[i].wall = much[i]; h[i] = hear(in[i], v, 48000, 4, 1, 0, 0); low[i] = part(h[i], 100, 200), up[i] = part(h[i], 1600, 3000), all[i] = 0; for (float x : h[i]) all[i] += x * x; all[i] = sqrt(all[i] / h[i].size()); }
        VoWav("wall", h[1], 48000), VoWav("walls", h[2], 48000);
        printf("  (deep: %.4f, a wall %.4f, thick ones %.4f; high: %.4f, %.5f, %.5f; loudness %.3f, %.3f, %.3f)\n", low[0], low[1], low[2], up[0], up[1], up[2], all[0], all[1], all[2]);
        check(low[1] > 0.6 * low[0] && up[1] < 0.3 * up[0] && up[2] < up[1] && all[2] > 0.2 * all[0], "5975: a voice behind a wall: its high part is gone, its deep part isn't, and it can still be heard (157)");
        static VoiceIn turn; std::vector<float> t; { size_t k = 0; for (int i = 0; i + 512 <= 48000 * 4; i += 512) { for (; k < v.size() && v[k].at <= i / 48000.0; k++) turn.packet(v[k].p, v[k].n); turn.wall = (i / 24000) % 2 ? 0.8f : 0; float o2[512]; turn.render(o2, 512, 48000, 1); t.insert(t.end(), o2, o2 + 512); } }
        float jump = 0, was = 0; for (size_t i = 1; i < t.size(); i++) jump = fmaxf(jump, fabsf(t[i] - t[i - 1])); for (size_t i = 1; i < h[0].size(); i++) was = fmaxf(was, fabsf(h[0][i] - h[0][i - 1]));
        check(jump <= was * 1.1f, "5976: in and out of a doorway all the time: no clicks (157)");
        check(VoiceWallOf(false, 3, 9) == 0 && VoiceWallOf(true, 0, 0) < 0.4f && VoiceWallOf(true, 3, 0.2f) > 0.75f && VoiceWallOf(true, 3, 9) > 0.99f && VoiceWallOf(true, 3, 9) <= 1.001f, "5977: nothing between you: as ever; round a corner: a little; a wall: clearly; several rooms: most (157)");
    }
    {   // the radio
        VoiceOut o;
        const auto quiet = VoSay(o, VoNoise(1, 100), true);
        check(quiet.size() == 26 && quiet[0].p.flags == (VF_RADIO | VF_FIRST) && quiet.back().p.flags == (VF_RADIO | VF_LAST), "3381: held: all of it goes, also silence; let go: said");
        std::vector<int16_t> tones(kVoRate * 3);
        for (size_t i = 0; i < tones.size(); i++) tones[i] = (int16_t)(1500 * (sin(6.28318 * 150 * i / kVoRate) + sin(6.28318 * 1200 * i / kVoRate)));
        VoiceOut r1, r2;
        static VoiceIn plain, radio;
        const auto a = hear(plain, VoSay(r1, tones, false), 48000, 4, 1, 0, 0), b = hear(radio, VoSay(r2, tones, true), 48000, 4, 1, 0, 0);
        const float pl = VoTone(a, 48000, 150) / VoTone(a, 48000, 1200), rl = VoTone(b, 48000, 150) / VoTone(b, 48000, 1200);
        printf("  (deep against middle: %.2f as it is, %.3f by radio)\n", pl, rl);
        check(pl > 0.4f && rl < 0.05f, "3382: by radio it's thin");
        VoiceOut r3;
        static VoiceIn said;
        const auto c = hear(said, VoSay(r3, VoSpeech(4, 3000), true), 48000, 5, 1, 0, 0);
        VoWav("radio", c, 48000);
        float most = 0, tail = 0;
        for (float x : c) most = fmaxf(most, fabsf(x));
        for (size_t i = 48000 * 4 + 2400; i < 48000 * 4 + 7200; i++) tail += c[i] * c[i];
        printf("  (loudest %.2f, the rush at its end %.4f)\n", most, sqrtf(tail / 4800));
        check(most > 0.1f && most < 0.7f && sqrtf(tail / 4800) > 0.002f && said.ring.here() == 0, "3383: never too loud, a rush at the end, then silence");
        VoiceOut m;
        std::vector<VoSent> v;
        auto send = [&](const VoicePacket& p, size_t n) { v.push_back({p, n, 0}); };
        const auto s = VoSpeech(2, 3000);
        for (size_t i = 0; i + kVoBlock <= s.size(); i += kVoBlock) m.block(&s[i], i > s.size() / 2, true, send);
        int turns = 0;
        for (size_t i = 1; i < v.size(); i++) if ((v[i].p.flags ^ v[i - 1].p.flags) & VF_RADIO) turns += (v[i - 1].p.flags & VF_LAST) && (v[i].p.flags & VF_FIRST);
        check(turns == 1, "3384: pressed in the middle of a word: it goes on over the radio");
    }
    // ==== in the mod, with a sound engine made of notes ====
    const auto vsWas = VS; const auto cfgWas = g_cfg.mode; const auto remoteWas = g_remote; const auto recvWas = g_lastRecv; const bool haveWas = g_haveRemote, fairWas = g_fairOn; const auto sceneWas = g_myScene; const auto lobbyWas = g_inLobby; const auto invokeWas = il2cpp_runtime_invoke; const auto startWas = g_micStart;
    const auto smoothWas = g_smooth[0];
    VS.tried = VS.ok = true, VS.core = MI(3370), g_vof = {}, g_fairOn = true, g_fair[g_who] = FairPlayer();
    static struct { void *k, *mon; void* v; } core = {nullptr, nullptr, (void*)0x99};
    static int asked = 0; static bool yes = false; static struct { void *k, *mon; bool v; } box = {};
    asked = 0, yes = false;
    g_vo.looked = true, g_vo.has = MI(3371), g_vo.ask = MI(3372), g_vo.allowed = g_vo.asked = false, g_vo.lookAt = 0, g_vo.read = true, g_vo.on = false, g_vo.told = true;
    static decltype(il2cpp_runtime_invoke) next; next = invokeWas;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        if (m == VS.core) return (Il2CppObject*)&core;
        if (m == g_vo.has) return box.v = yes, (Il2CppObject*)&box;
        if (m == g_vo.ask) return asked++, nullptr;
        return next(m, self, a, exc);
    };
    VS.createDsp = [](void* s, VoiceDspDesc* d, void** o) { g_vof.made += s == (void*)0x99 && d->sdk == 110 && d->read == VoiceFill; g_vof.user = (VoiceIn*)d->user; *o = (void*)0x11; return 0; };
    VS.playDsp = [](void*, void*, void*, int, void** o) { g_vof.plays++; *o = (void*)0x22; return 0; };
    VS.format = [](void*, unsigned, int, int) { return 0; }; VS.rates = [](void*, int* r, int*, int*) { *r = 24000; return 0; }; VS.mode = [](void*, unsigned m) { g_vof.mode = m; return 0; };
    VS.range = [](void*, float a, float b) { g_vof.near = a, g_vof.far = b; return 0; }; VS.place = [](void*, Vec3* p, Vec3*) { g_vof.at = *p; return 0; }; VS.volume = VS.doppler = [](void*, float) { return 0; }; VS.priority = VS.pause = [](void*, int) { return 0; };
    VS.playing = [](void*, int* p) { *p = g_vof.playing; return 0; }; VS.stop = [](void*) { g_vof.stops++; return 0; };
    static int opened; opened = 0;
    g_micStart = [] { opened++; g_mic.runs = true, g_mic.state = MIC_OPEN; };
    g_cfg.mode = Config::HOST, g_haveRemote = true, g_remote.sceneHash = g_myScene = 77, g_inLobby = 1 << g_who, g_lastRecv = NowSec();
    g_smooth[0] = {10, 1.6f, 20, 0, 0, 0, 1};
    VoiceOut o;
    const auto v = VoSay(o, VoSpeech(1, 3000), false), gap = VoSay(o, VoNoise(1, 50), false), r = VoSay(o, VoSpeech(1, 3000), true);
    auto come = [&](const VoSent& x) { OnVoicePacket((const char*)&x.p, x.n); };
    double t = NowSec();
    auto frame = [&](double dt = 0.011) { t += dt, g_lastRecv = NowSec(); VoiceFrame(t); };
    const std::string name = PlayerName(TheirNumber());
    g_mouth.in.any = false, g_mouth.tryAt = 0;
    come(v[0]), come(v[1]);
    check(g_vof.made == 1 && g_vof.plays == 1 && (g_vof.mode & 0x10) && fabsf(g_vof.at.x - 10) < 0.01f && VoiceTalks() > 0, "3385: a friend speaks: heard from their head, and it's known who speaks");
    {   // the engine asks for it by itself
        g_vof.fns[11] = (void*)VoUser;
        void* state[7] = {}; state[5] = g_vof.fns;
        float out[1024]; int ch = 2;
        VoiceFill(state, nullptr, out, 512, 0, &ch);
        double e = 0; for (float x : out) e += x * x;
        check(e > 0 && VS.rate == 24000, "3386: the sound engine gets it, as fast as it mixes");
    }
    g_smooth[0].px = 12; frame();
    check(fabsf(g_vof.at.x - 12) < 0.01f, "3387: ...and it goes with them");
    {   // 5978, 5979 (VOICEWALL_OFF), 5980 (VOICEFADE_OFF)
        static int blocked, asks; const auto castWas = g_mSphereCast; const int maskWas = g_bodyMask; const Vec3 headWas = g_myHeadPos; blocked = 1, asks = 0; g_bodyMask = 1, g_myHeadPos = {4, 1.6f, 20};
        g_mSphereCast = MI(+[](Vec3, float, Vec3, void* hit, float len, int, int, const MethodInfo*) { asks++; const float d = 3; if (blocked && len > d) return memcpy((char*)hit + 28, &d, 4), true; return false; });
        g_mouth.heardAt = NowSec() + 60; g_mouth.wallAt = 0; for (int i = 0; i < 100; i++) frame(); const float behind = g_mouth.in.wall; const int often = asks; blocked = 0; for (int i = 0; i < 30; i++) frame(); const float open = g_mouth.in.wall;
        check(behind > 0.75f && !open, "5978: they speak behind a wall: duller, and clear again in the open (157)");
        g_mouth.heardAt = NowSec() - 3; asks = 0; for (int i = 0; i < 50; i++) frame(); check(often >= 20 && often <= 40 && !asks, "5979: ...looked for five times a second, and only while they speak (157)");
        check(g_vof.near == 5 && g_vof.far == 45, "5980: a voice gets quieter from 5 m on, and is gone at 45 (157)");
        g_mSphereCast = castWas, g_bodyMask = maskWas, g_myHeadPos = headWas, g_mouth.heardAt = NowSec(); }
    come(r[0]);
    check(g_vof.mode == 0x8, "3388: the radio comes from nowhere");
    come(r.back());
    const int plays = g_vof.plays;
    VoiceMute(TheirNumber(), true);
    const int stopped = g_vof.stops;
    for (int i = 0; i < 5; i++) come(v[i]), come(r[i]);
    check(stopped == 1 && g_vof.plays == plays && VoiceTalks() == 0 && VoiceMuted(TheirNumber()), "3389: muted: nothing of them, not by radio either");
    VoiceMute(TheirNumber(), false);
    g_mouth.in.any = false, g_mouth.tryAt = 0, g_remote.sceneHash = 78, g_mouth.heardAt = -1e9;
    come(v[0]);
    const bool there = g_mouth.ch;
    come(r[0]);
    check(!there && g_mouth.ch && g_mouth.flat, "3390: in another place: only the radio is heard");
    g_mouth.heardAt = NowSec() - 10; frame();
    check(!g_mouth.ch, "3391: silent for a while: the channel is given back");
    g_remote.sceneHash = 77;
    g_fair[g_who] = FairPlayer();
    { Who w(1); const auto modeWas = g_cfg.mode; g_cfg.mode = Config::HOST; int took = 0; for (int i = 0; i < 2000; i++) took += FairOk(FAIR_VOICE); g_cfg.mode = modeWas; check(took >= 119 && took < 140 && g_fair[1].marks == 0, "3392: a flood of voice is cut off, and nobody is sent home for it"); }
    g_fair[g_who] = FairPlayer();
    // yours
    frame(), frame();
    check(!opened && !g_mic.want && !asked, "3393: off, as it is at first: the microphone isn't touched, nothing is asked");
    VoiceMicOn(); g_vo.on = true;
    frame(1), frame(1);
    const bool waits = asked == 1 && !opened && !g_mic.want;
    yes = true; frame(1);
    check(waits && opened == 1 && g_mic.want, "3394: switched on: the player is asked once, then it opens");
    const int sentWas = g_vo.sent;
    const auto mine = VoSpeech(1, 3000);
    for (size_t i = 0; i + 160 <= mine.size(); i += 160) g_mic.ring.put(&mine[i], 160), frame(0.01);
    check(g_vo.sent - sentWas > 18 && g_vo.sent - sentWas < 30 && g_vo.talks, "3395: what you say goes out");
    g_remote.sceneHash = 78; frame();
    check(!g_mic.want && !g_vo.talks, "3396: nobody in the same place: it's closed");
    g_vo.radio = true; const int s2 = g_vo.sent; g_mic.runs = false; g_mic.state = MIC_SHUT; frame();
    for (size_t i = 0; i + 160 <= mine.size(); i += 160) g_mic.ring.put(&mine[i], 160), frame(0.01);
    const bool air = g_mic.want && g_vo.sent - s2 > 20 && g_vo.out.radio;
    g_vo.on = false; frame(); const bool still = g_mic.want;
    g_vo.radio = false; frame();
    check(air && still && !g_mic.want && !g_vo.out.live, "3397: the radio, held: open for that long, also while you're muted");
    g_remote.sceneHash = 77; g_vo.on = true; g_mic.runs = false; frame(); g_haveRemote = false; frame();
    check(!g_mic.want, "3398: nobody there any more: closed");
    g_haveRemote = true; frame(); g_cfg.mode = Config::OFF; frame();
    check(!g_mic.want, "3399: co-op is over: closed");
    {   // the radio at your head
        const Vec3 ear = {0.10f, -0.02f, -0.04f}, chest = {0.1f, -0.45f, 0.2f}, back = {0.14f, -0.24f, -0.14f}, left = {-0.11f, -0.02f, -0.05f};
        auto go = [](HeadHand& h, Vec3 at, bool trig, bool grip, bool busy, double from, double secs) { int b = 0; for (double k = 0; k < secs; k += 0.011) b += HeadHandStep(h, at, trig, grip, busy, from + k); return b; };
        HeadHand h;
        const int far = go(h, chest, false, false, false, 1, 0.5) + go(h, back, false, false, false, 2, 0.5) + go(h, left, false, false, false, 3, 0.5), in = go(h, ear, false, false, false, 4, 2);
        check(!far && in == 1 && h.in && !h.talks, "3720: a hand at your right ear: one short buzz; not at your chest, your shoulder's holster or your left ear");
        go(h, chest, false, false, false, 6, 0.5);
        const int by = go(h, ear, false, false, false, 7, 0.03); go(h, chest, false, false, false, 7.05, 0.5);
        check(!by, "3721: only passing by on its way to your back: no buzz");
        go(h, ear, false, false, false, 8, 0.2), go(h, ear, true, false, false, 8.2, 0.1);
        const bool on = h.talks; go(h, chest, true, false, false, 8.3, 0.5);
        const bool still = h.talks; go(h, chest, false, false, false, 8.8, 0.02);
        check(on && still && !h.talks, "3722: the trigger talks for as long as it's held, also when the hand sinks; let go: over");
        go(h, ear, false, true, false, 10, 0.2), go(h, ear, true, true, false, 10.2, 0.1);
        const bool grip = h.talks; go(h, chest, true, false, false, 10.4, 0.2), go(h, ear, true, false, false, 10.7, 0.2);
        check(!grip && !h.talks, "3723: not by the grip, and not by a trigger that was pulled before it got there");
        go(h, chest, false, false, true, 11, 0.2);
        const int held = go(h, ear, true, false, true, 11.2, 0.3);
        check(!held && !h.in && !h.talks, "3724: a hand with a gun in it: nothing, the trigger is the gun's");
        go(h, ear, false, false, false, 12, 0.2), go(h, ear, true, false, false, 12.2, 0.1), go(h, ear, true, false, true, 12.3, 0.03);
        check(!h.talks, "3725: it takes something meanwhile: the radio is off");
        HeadHand n; const float bad = NAN;
        check(!HeadHandStep(n, {bad, bad, bad}, true, false, false, 1) && !n.in && !n.talks, "3726: a place that's no number: not there");
        // the trigger is hidden from the game's own grab, and only that hand's
        const auto hrWas = HR; const auto updWas = orig_HandUpdate;
        static uint8_t hands[2][64], ins[2][64]; memset(hands, 0, sizeof(hands)), memset(ins, 0, sizeof(ins));
        HR.input = 0x20, HR.down[0] = 0x20, HR.down[1] = 0x21, HR.state[0] = 0x24, HR.state[1] = 0x25, HR.kept = 0;
        for (int k = 0; k < 2; k++) *(void**)(hands[k] + 0x20) = ins[k], ins[k][0x20 + k] = ins[k][0x24 + k] = 1;
        static int ran; static bool saw[2]; ran = 0;
        orig_HandUpdate = [](Il2CppObject* s, const MethodInfo*) { const int k = (uint8_t*)s == hands[1]; saw[k] = ins[k][0x20 + k] || ins[k][0x24 + k], ran++; };
        HR.quiet[0] = nullptr, HR.quiet[1] = (Il2CppObject*)hands[1];
        for (auto& x : hands) hk_HandUpdate((Il2CppObject*)x, nullptr);
        check(ran == 2 && saw[0] && !saw[1] && HR.kept == 1, "3727: the trigger at your ear doesn't take your hat off; the other hand's does what it always did");
        HR = hrWas, orig_HandUpdate = updWas;
        // what you hear of it
        auto play = [&](double dt = 0.011) { frame(dt); static float o[264]; g_ear.in.render(o, 264, kVoRate, 1); };  // the sound engine
        g_cfg.mode = Config::HOST, g_vo.on = false, g_mic.runs = false, g_mic.state = MIC_SHUT; play(1.1), play(1.1); EarShut();
        const int b0 = g_ear.bloops, p0 = g_vof.plays;
        g_vo.head = true; play(), play();
        const bool up = g_ear.bloops == b0 + 1 && g_ear.air && g_vof.plays == p0 + 1 && g_vof.mode == 0x8 && g_mic.want;
        for (int i = 0; i < 100; i++) play();
        const bool once = g_ear.bloops == b0 + 1;
        g_vo.head = false; play();
        check(up && once && g_ear.bloops == b0 + 2 && !g_ear.air && !g_mic.want, "3728: you hear it when it starts and when it ends, once each, also while you're muted");
        play(1.2); play();
        check(!g_ear.ch, "3729: ...and the channel is given back");
        const auto start = g_micStart; g_micStart = [] { g_mic.runs = false, g_mic.state = MIC_FAILED; }; g_mic.runs = false, g_mic.state = MIC_SHUT;
        g_vo.head = true; for (int i = 0; i < 300; i++) play();
        check(g_ear.bloops == b0 + 3 && !g_ear.air && g_ear.told, "3730: no microphone: another sound, once, and never the one that says they hear you");
        g_vo.head = false; play(); g_micStart = start; g_mic.state = MIC_SHUT, g_ear.dsp = nullptr, g_ear.ch = nullptr;
        // how it sounds
        VoiceRadio fx; std::vector<float> all; float most = 0, part[3][4], tone = 0; int16_t s[130 * kVoMs]; const bool notes = TEST_SWITCH("RADIOSTATIC_OFF");
        for (int k = 0; k < 3; k++) {
            const int c = notes ? fx.bloop(s, k) : fx.keyed(s, k); std::vector<float> f; for (int i = 0; i < c; i++) f.push_back(s[i] / 32768.f), most = fmaxf(most, fabsf(f.back()));
            const float at[4][2] = {{2, 34}, {38, 62}, {68, 94}, {104, 128}};  // ms
            for (int p = 0; p < 4; p++) { double e = 0; int m = 0; for (int i = (int)(at[p][0] * kVoMs); i < (int)(at[p][1] * kVoMs); i++) e += f[i] * f[i], m++; part[k][p] = (float)sqrt(e / m); }
            for (int lag = kVoMs; lag < 3 * kVoMs; lag++) { double x = 0, y = 0, z = 0; for (int i = 12 * kVoMs; i < 30 * kVoMs; i++) x += f[i] * f[i + lag], y += f[i] * f[i], z += f[i + lag] * f[i + lag]; tone = fmaxf(tone, (float)(x / sqrt(y * z + 1e-12))); }
            all.insert(all.end(), f.begin(), f.end()), all.insert(all.end(), kVoRate / 3, 0.f);
        }
        VoWav("bloops", all, kVoRate);
        printf("  (loudest %.2f, like a tone %.2f; on %.3f %.3f %.3f %.3f, off %.3f %.3f %.3f %.3f, none %.3f %.3f %.3f %.3f)\n", most, tone, part[0][0], part[0][1], part[0][2], part[0][3], part[1][0], part[1][1], part[1][2], part[1][3], part[2][0], part[2][1], part[2][2], part[2][3]);
        check(most > 0.08f && most < 0.5f && tone < 0.7f, "3731: the radio's own sounds are noise and clicks, no notes, and never too loud (RADIOSTATIC_OFF)");
        check(part[0][0] > 4 * part[0][2] && part[1][2] > 0.5f * part[1][0] && part[2][0] > 4 * part[2][1] && part[2][2] > 4 * part[2][1], "3815: a short one when it starts, a long one when it ends, two scratches without a microphone");
        check(VoiceWant() == (TEST_SWITCH("VOICELOUD_OFF") ? 0 : 5250), "3816: others are a little quieter than in 0.63 (VOICESOFT_OFF)");
        g_cfg.mode = Config::OFF;
    }
    VoiceShut(); g_mouth.dsp = nullptr, g_mouth.heardAt = -1e9;
    EarShut(); g_vo.head = false;
    VS = vsWas, g_cfg.mode = cfgWas, g_remote = remoteWas, g_lastRecv = recvWas, g_haveRemote = haveWas, g_fairOn = fairWas, g_myScene = sceneWas, g_inLobby = lobbyWas, il2cpp_runtime_invoke = invokeWas, g_micStart = startWas, g_smooth[0] = smoothWas;
    g_vo.on = false, g_vo.looked = false, g_vo.allowed = g_vo.asked = false, g_mic.runs = false, g_mic.state = MIC_SHUT, g_mic.want = false;
}
