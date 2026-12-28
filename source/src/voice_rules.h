//  Every packet carries where its decoding starts, so a lost one costs its own 40 ms and nothing after it
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <atomic>
static const int kVoRate = 24000, kVoMs = kVoRate / 1000, kVoBlock = 20 * kVoMs, kVoPacket = 40 * kVoMs, kVoBits = 5;

// ==== one thread writes, another reads, nobody waits ====
struct VoiceRing {
    static const uint32_t N = 32768;  // more than a second
    int16_t v[N];
    std::atomic<uint32_t> in{0}, out{0};
    uint32_t here() const { return in.load(std::memory_order_acquire) - out.load(std::memory_order_acquire); }
    bool put(const int16_t* s, uint32_t n) {  // all of it, or nothing
        const uint32_t i = in.load(std::memory_order_relaxed);
        if (i - out.load(std::memory_order_acquire) + n > N) return false;
        for (uint32_t k = 0; k < n; k++) v[(i + k) % N] = s[k];
        in.store(i + n, std::memory_order_release);
        return true;
    }
    bool get(int16_t* s, uint32_t n) {
        const uint32_t o = out.load(std::memory_order_relaxed);
        if (in.load(std::memory_order_acquire) - o < n) return false;
        for (uint32_t k = 0; k < n; k++) s[k] = v[(o + k) % N];
        out.store(o + n, std::memory_order_release);
        return true;
    }
    void skip(uint32_t n) { out.store(out.load(std::memory_order_relaxed) + std::min(n, here()), std::memory_order_release); }  // the reader
};

// ==== five bits a sample ====
struct VoiceCode { int pred = 0, step = 0; };
static inline int VoiceStep(VoiceCode& c, int code) {
    static const int16_t kStep[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
        337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
        9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static const int8_t kNext[16] = {-1, -1, -1, -1, -1, -1, -1, -1, 1, 2, 3, 4, 5, 6, 7, 8};
    if (code < 0) return kStep[c.step];
    const int d = kStep[c.step] * (2 * (code & 15) + 1) / 16;
    c.pred = std::max(-32768, std::min(32767, code & 16 ? c.pred - d : c.pred + d));
    c.step = std::max(0, std::min(88, c.step + kNext[code & 15]));
    return c.pred;
}
static inline int VoiceEncode(VoiceCode& c, int x) {
    const int s = VoiceStep(c, -1), d = x - c.pred, code = std::min(15, abs(d) * 8 / s) | (d < 0 ? 16 : 0);
    VoiceStep(c, code);
    return code;
}
static inline void VoiceBits(uint8_t* to, int i, int code) {  // the i-th of them, one behind the other
    const int at = i * kVoBits, b = at / 8, sh = at % 8;
    to[b] = (uint8_t)((sh ? to[b] : 0) | code << sh);
    if (sh > 8 - kVoBits) to[b + 1] = (uint8_t)(code >> (8 - sh));
}
static inline int VoiceBits(const uint8_t* from, int i) {
    const int at = i * kVoBits, b = at / 8, sh = at % 8;
    return (from[b] >> sh | (sh > 8 - kVoBits ? from[b + 1] << (8 - sh) : 0)) & 31;
}
// A microphone that only has another rate (48,000 or 16,000 a second)
struct VoiceTurn {
    int from = kVoRate;
    float a = 0, b = 0, c = 0;
    double at = 0;
    int run(const int16_t* in, int n, int16_t* out) {  // out: room for twice as many
        int m = 0;
        if (from == kVoRate) return memcpy(out, in, n * sizeof(int16_t)), n;
        for (int i = 0; i < n; i++) {
            const float x = in[i], was = c;
            c = from > kVoRate ? (a + 2 * b + x) / 4 : x, a = b, b = x;  // what's too high for the lower rate is taken out
            for (at += (double)kVoRate / from; at >= 1 && m < 2 * n; at -= 1) {
                const float t = 1 - (float)((at - 1) * from / kVoRate);
                out[m++] = (int16_t)(was + (c - was) * std::max(0.f, std::min(1.f, t)));
            }
        }
        return m;
    }
};

enum : uint8_t { VF_RADIO = 1, VF_FIRST = 2, VF_LAST = 4 };  // to everybody wherever they are; the first and the last of what's said
#pragma pack(push, 1)
struct VoicePacket {
    char magic[4];
    uint8_t flags, step;
    int16_t pred;
    uint16_t seq;
    uint8_t data[kVoPacket * kVoBits / 8];
};
#pragma pack(pop)
static const size_t kVoHead = offsetof(VoicePacket, data);
static_assert(sizeof(VoicePacket) == 610, "VoicePacket");

static inline float VoiceRms(const int16_t* s, int n) {
    double sum = 0;
    for (int i = 0; i < n; i++) sum += (double)s[i] * s[i];
    return n ? (float)sqrt(sum / n) : 0;
}

// ==== what goes out: only while somebody speaks, about as loud for everybody ====
struct VoiceOut {
    float quiet = 100, gain = 2, x = 0, y = 0;  // quiet: how loud the room is
    int hang = 0, had = 0, held = 0;
    int16_t before[3][kVoBlock], hold[kVoPacket + kVoBlock * 4];  // the 60 ms before a word: its beginning is softer than the rest
    bool live = false, radio = false, first = false;
    uint16_t seq = 0;
    VoiceCode code;
    bool speaks(int16_t* s) {  // one block
        for (int i = 0; i < kVoBlock; i++) {
            y = 0.977f * (y + s[i] - x), x = s[i];  // below 90 Hz
            s[i] = (int16_t)std::max(-32000.f, std::min(32000.f, y));
        }
        const float loud = VoiceRms(s, kVoBlock);
        quiet = std::max(20.f, std::min(1200.f, loud < quiet ? quiet + (loud - quiet) * 0.2f : quiet * 1.004f));
        if (loud > std::max(160.f, quiet * 3)) {
            hang = 20;
            gain += (std::max(0.7f, std::min(6.f, 3200 / loud)) - gain) * 0.04f;
            return true;
        }
        return hang > 0 && hang-- > 0;  // 400 ms: the pauses between words
    }
    template <class F> void pack(bool last, F& send) {
        VoicePacket p;
        memcpy(p.magic, "H3VC", 4);
        const int n = std::min(held, kVoPacket) & ~7;
        p.flags = (radio ? VF_RADIO : 0) | (first ? VF_FIRST : 0) | (last ? VF_LAST : 0);
        p.step = (uint8_t)code.step, p.pred = (int16_t)code.pred, p.seq = ++seq;
        for (int i = 0; i < n; i++) VoiceBits(p.data, i, VoiceEncode(code, hold[i]));
        held -= n, first = false;
        memmove(hold, hold + n, held * sizeof(hold[0]));
        send(p, kVoHead + n * kVoBits / 8);
    }
    template <class F> void add(const int16_t* s, F& send) {
        for (int i = 0; i < kVoBlock; i++) {
            float v = s[i] * gain, a = fabsf(v);
            if (a > 20000) v = copysignf(20000 + 12000 * (1 - 1 / (1 + (a - 20000) / 12000)), v);
            hold[held++] = (int16_t)v;
        }
        if (held >= kVoPacket) pack(false, send);
    }
    template <class F> void end(F& send) {
        if (live) pack(true, send);
        live = false, had = 0, held = 0;
    }
    template <class F> void block(const int16_t* in, bool toAll, bool open, F& send) {  // toAll: the radio is held; open: the microphone is on
        int16_t s[kVoBlock];
        memcpy(s, in, sizeof(s));
        const bool talk = speaks(s) ? toAll || open : toAll;
        if (live && (!talk || radio != toAll)) end(send);
        if (!talk) {
            if (had == 3) memmove(before[0], before[1], sizeof(before[0]) * 2), had = 2;
            memcpy(before[had++], s, sizeof(s));
            return;
        }
        if (!live) {
            live = first = true, radio = toAll, held = 0, code = VoiceCode();
            if (!radio) for (int i = 0; i < had; i++) add(before[i], send);
            had = 0;
        }
        add(s, send);
    }
};

// ==== the radio: thin, a little overdriven, with a hiss; a click when it's pressed, a rush when it's let go ====
struct VoiceRadio {
    struct Band {
        float b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
        Band(bool high, float hz) {
            const float w = 6.2831853f * hz / kVoRate, c = cosf(w), al = sinf(w) / 1.6f, a0 = 1 + al;
            b1 = (high ? -(1 + c) : 1 - c) / a0, b0 = b2 = fabsf(b1) / 2, a1 = -2 * c / a0, a2 = (1 - al) / a0;
        }
        float run(float x) {
            const float r = b0 * x + z1;
            z1 = b1 * x - a1 * r + z2, z2 = b2 * x - a2 * r;
            return r;
        }
    };
    Band low{true, 480}, low2{true, 480}, high{false, 2700}, high2{false, 2700};
    uint32_t dice = 1;
    float noise() { return (float)(int32_t)(dice = dice * 1664525u + 1013904223u) / 2147483648.f; }
    float run(float x) { return high2.run(high.run(low2.run(low.run(x)))); }
    void voice(int16_t* s, int n) {
        for (int i = 0; i < n; i++) {
            const float d = run(s[i] / 32768.f + noise() * 0.012f) * 5;
            s[i] = (int16_t)(d / (1 + fabsf(d)) * 13000);
        }
    }
    int click(int16_t* s) {  // 40 ms
        const int n = 40 * kVoMs;
        for (int i = 0; i < n; i++) s[i] = (int16_t)(run((i * 16 / (9 * kVoMs) % 2 ? 0.5f : -0.5f) * expf(-i / (3.75f * kVoMs)) + noise() * 0.10f) * 9000);
        return n;
    }
    // For whoever talks: no notes any more but what a hand-held radio does
    int keyed(int16_t* s, int kind) {  // 130 ms, as bloop()
        const int n = 130 * kVoMs;
        auto burst = [](float t, float from, float to, float fall) { return t < from || t > to ? 0.f : std::min(1.f, (t - from) / 1.5f) * std::min(1.f, (to - t) / 2.f) * expf(-(t - from) / fall); };
        auto key = [](float t, float at) { return t < at ? 0.f : (fmodf(t - at, 0.9f) < 0.45f ? 1.f : -1.f) * expf(-(t - at) / 1.6f); };
        float rough = 1;
        for (int i = 0; i < n; i++) {
            const float t = i / (float)kVoMs;
            if (i % (kVoMs / 2) == 0) rough = 0.65f + 0.35f * fabsf(noise());  // it crackles
            const float e = kind == 0 ? burst(t, 9, 62, 24) : kind == 1 ? 0.9f * burst(t, 2, 96, 160) : burst(t, 2, 34, 40) + burst(t, 66, 98, 40);
            const float c = kind == 0 ? key(t, 0) : kind == 1 ? 0.8f * key(t, 97) : 0;
            const float d = run(noise() * 0.75f * rough * e + c * 0.5f + noise() * 0.012f * std::min(1.f, (130 - t) / 20)) * 1.7f;
            s[i] = (int16_t)(d / (1 + fabsf(d)) * 13000);
        }
        return n;
    }
    // Until 0.63: two notes up, they hear you now; two down, not any more; the same low one twice: no microphone
    int bloop(int16_t* s, int kind) {  // 130 ms. kind: 0 on, 1 off, 2 no microphone
        static const float hz[3][2] = {{740, 1110}, {1110, 740}, {560, 560}};
        const int n = 130 * kVoMs, half = n / 2, ramp = 6 * kVoMs;
        float ph = 0;
        for (int i = 0; i < n; i++) {
            const int k = i % half;
            const float soft = std::min(1.f, std::min(k, half - 1 - k) / (float)ramp);
            ph += 6.2831853f * hz[kind][i / half] * (1 + 0.06f * k / half) / kVoRate;  // each slides up a little: a bloop, not a beep
            s[i] = (int16_t)(run((sinf(ph) * 0.6f * expf(-k / (30.f * kVoMs)) + noise() * 0.03f) * soft) * 13000);
        }
        return n;
    }
    int rush(int16_t* s) {  // 100 ms, for whoever's listening: they're done
        const int n = 100 * kVoMs, tail = 19 * kVoMs;
        for (int i = 0; i < n; i++) s[i] = (int16_t)(run(noise() * (i < n - tail ? 0.30f : 0.30f * (n - i) / tail)) * 9000);
        return n;
    }
};

// ==== how loud others are here: whatever arrives is brought to the same loudness, and past ====
// that it's rounded off instead of cut. want: the setting on the wrist menu, 0 leaves it as it came
struct VoiceLevel {
    float gain = 2;
    void run(int16_t* s, int n, float loud, float want) {
        if (want <= 0) return;
        if (loud > 250) {
            const float to = std::max(0.7f, std::min(6.f, want / loud));
            gain += (to - gain) * (to < gain ? 0.4f : 0.08f);  // a shout at once, a whisper within a second
        }
        for (int i = 0; i < n; i++) {
            const float v = s[i] * gain, a = fabsf(v);
            s[i] = (int16_t)(a > 18000 ? copysignf(18000 + 14000 * (1 - 1 / (1 + (a - 18000) / 14000)), v) : v);
        }
    }
};

// ==== a wall in between: duller, and a little quieter. much: 0 none, 1 thick ones ====
struct VoiceWall {
    float is = 0, g = 1, a = 0, b = 0;
    int left = 0;
    float run(float x, float much, int rate) {
        if (--left < 0) {
            left = 31;
            is += (much - is) * (1 - expf(-32.f / (0.08f * rate)));  // 80 ms
            g = tanf(3.1415927f * std::min(0.4f * rate, 12000 * expf(-3.2f * is)) / rate);  // 12,000 Hz down to 490
        }
        const float h = (x - 1.4142136f * a - g * a - b) / (1 + 1.4142136f * g + g * g), m = g * h + a, l = g * m + b;  // 12 dB an octave
        a = g * h + m, b = g * m + l;
        const float in = std::min(1.f, is * 20);
        return (x + (l - x) * in) * (1 - 0.3f * is);
    }
};
// How much of a wall there is. mid
static inline float VoiceWallOf(bool mid, int around, float solid) {
    if (!mid) return 0;
    const float thick = 0.8f + 0.2f * std::max(0.f, std::min(1.f, (solid - 0.5f) / 5));
    return thick * (0.4f + 0.2f * around);  // round a corner: less
}

// ==== what comes in. packet(): the game's thread. render(): the sound's ====
struct VoiceIn {
    VoiceRing ring;
    std::atomic<uint32_t> need{70 * kVoMs}, gaps{0};  // so much is collected before a word is heard (70 ms); how often it wasn't enough
    std::atomic<bool> ended{true};
    std::atomic<float> wall{0};  // between you (VoiceWallOf)
    // the game's thread
    VoiceRadio fx;
    uint16_t last = 0;
    bool any = false, onAir = false;
    uint32_t seen = 0, more = 0, came = 0, lost = 0;
    float loud = 0, want = 0;  // want: VoiceLevel
    VoiceLevel level;
    bool packet(const VoicePacket& p, size_t bytes) {
        if (bytes < kVoHead || bytes > sizeof(p) || p.step > 88) return false;
        const int n = (int)(bytes - kVoHead) * 8 / kVoBits, gap = (int16_t)(p.seq - last);
        if (any && gap <= 0 && gap > -100) return false;  // late, or twice
        if (const uint32_t g = gaps.load(); g != seen) seen = g, more = std::min(180u * kVoMs, more + 30 * kVoMs);
        int16_t s[kVoPacket + 100 * kVoMs];
        const bool radio = p.flags & VF_RADIO, fresh = !any || ended.load() || radio != onAir || (p.flags & VF_FIRST);
        ended.store(false);
        if (any && gap > 1 && gap <= 4 && !fresh) {
            lost += gap - 1;
            memset(s, 0, sizeof(int16_t) * kVoPacket);
            for (int i = 1; i < gap; i++) ring.put(s, kVoPacket);
        }
        any = true, last = p.seq, onAir = radio, came++;
        if (radio && fresh) ring.put(s, fx.click(s));
        VoiceCode c;
        c.pred = p.pred, c.step = p.step;
        for (int i = 0; i < n; i++) s[i] = (int16_t)VoiceStep(c, VoiceBits(p.data, i));
        loud = VoiceRms(s, n);
        if (radio) fx.voice(s, n);
        else level.run(s, n, loud, want);
        ring.put(s, n);
        if (p.flags & VF_LAST) {
            if (radio) ring.put(s, fx.rush(s));
            if (more) more -= std::min(more, 60u);
            ended.store(true);
        }
        need.store(70 * kVoMs + more);
        return true;
    }
    // the sound's thread
    bool on = false;
    float h[4] = {}, amp = 0;
    double at = 0;
    VoiceWall walls;
    void render(float* out, int n, int rate, int ch) {
        const bool done = ended.load();  // before the count: what ended is all in there
        uint32_t have = ring.here();
        const uint32_t want = need.load();
        if (have > 800u * kVoMs) ring.skip(have - want), have = want;  // nobody listened for a while: too far away
        if (!on && have && (done || have >= want)) on = true;
        const float between = wall.load();
        if (!on && amp < 0.001f) walls.is = between;  // from the first word on
        const double step = (double)kVoRate / rate * (have > want + 100 * kVoMs ? 1.06 : 1);  // falling behind: a little faster
        for (int i = 0; i < n; i++) {
            for (at += step; at >= 1; at -= 1) {
                int16_t s = 0;
                if (on && !ring.get(&s, 1)) {
                    on = false;
                    if (!done) gaps++;
                }
                h[0] = h[1], h[1] = h[2], h[2] = h[3], h[3] = on ? s / 32768.f : h[3] * 0.9f;
            }
            amp += ((on ? 1.f : 0.f) - amp) * 0.02f;
            const float t = (float)at, a = h[1] + 0.5f * t * (h[2] - h[0] + t * (2 * h[0] - 5 * h[1] + 4 * h[2] - h[3] + t * (3 * (h[1] - h[2]) + h[3] - h[0])));
            const float v = walls.run(a * (on ? 1.f : amp), between, rate);
            for (int k = 0; k < ch; k++) out[i * ch + k] = v;
        }
    }
};
