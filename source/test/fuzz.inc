// 134: what a stranger's game could send
static uint32_t g_fzWord = 0;  // one number for the session, the level and the enemies' level: wherever a handler looks for it
static std::vector<uint32_t> g_fzIds;
static uint32_t FzWord() {
    auto f = [](float v) { uint32_t u; memcpy(&u, &v, 4); return u; };
    switch (rand() % 16) {
        case 0: case 1: case 2: return g_fzWord;
        case 3: case 4: case 5: return g_fzIds.empty() ? 1 : g_fzIds[(size_t)rand() % g_fzIds.size()];
        case 6: return (uint32_t)(rand() % 5);
        case 7: return f(NAN);
        case 8: return f(rand() % 2 ? INFINITY : -INFINITY);
        case 9: return f(rand() % 2 ? 3e38f : -3e38f);
        case 10: return 0xffffffffu - (uint32_t)(rand() % 2);
        case 11: return 0x7fffffffu + (uint32_t)(rand() % 2);
        case 12: case 13: return f((float)(rand() % 2001 - 1000) / 250.f);
        case 14: return 0x01010101u * (uint32_t)(rand() % 4);
        default: return (uint32_t)rand() * 2654435761u;
    }
}
static std::string FzBody(size_t most) {  // fields as the handlers read them, in any order
    Wr w;
    while (w.s.size() < most) {
        switch (rand() % 9) {
            case 0: w.u8((uint8_t)(rand() % 3 ? rand() % 8 : rand())); break;
            case 1: w.u16((uint16_t)(rand() % 3 ? rand() % 5 : rand())); break;
            case 2: { std::string s; for (int k = rand() % 12; k > 0; k--) s += (char)(rand() % 4 ? "{}[]\":,0eE.-%s/\\tn"[rand() % 19] : rand()); w.str(s); break; }
            case 3: w.u32((uint32_t)(rand() % 100000)); break;  // a length that isn't there
            case 4: for (int k = 0; k < 7; k++) w.f(k == 6 ? 1.f : (float)(rand() % 100) / 50.f); break;  // a pose
            default: w.u32(FzWord());
        }
    }
    return w.s;
}
static bool FzFinite(const Pose& p) {
    for (float v : {p.px, p.py, p.pz, p.qx, p.qy, p.qz, p.qw}) if (!std::isfinite(v)) return false;
    return true;
}
// what the fake game hasn't got answers with nothing, so that every handler gets as far as it can
template <class R, class... A> static void FzFill(R (*&f)(A...)) { if (!f) f = [](A...) -> R { return R(); }; }
static decltype(il2cpp_runtime_invoke) g_fzInvoke = nullptr;
template <class C> static void FuzzTest(C& check) {
#define FZ_FILL(ret, name, args) FzFill(name);
    IL2CPP_API(FZ_FILL)
    g_fzInvoke = il2cpp_runtime_invoke;
    g_fairOn = false;  // each handler itself is meant here
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { return m ? g_fzInvoke(m, self, a, exc) : nullptr; };
    SR.ok = HF.ok = SF2.ok = AC.hingeOk = WN.ok = S.ok = S.enemyOk = WD.ok = RL.ok = MN.ok = PR.ok = SH.ok = SQ.shots = SX.talk = SX.fear = true;
    static const char* kKinds[] = {kEvMagic, kPosMagic, kBodyMagic, "H3G1", "H3V1", kItemMagic, kWorldMagic, kMsgMagic, kNetPoseMagic, kFxMagic, kLaserMagic, "H3A1", "H3Y1", "H3Z1",
                                   "H3O1", "H3Q1", "H3J1", "H3T1", "H3H1", "H3T2", "H3R1", "H3S1", kPartsMagic, "H3C1", "H3D1", "????"};
    const char* e = getenv("FUZZSEED");
    srand(e ? (unsigned)atoi(e) : 134);
    const int times = getenv("FUZZ") ? atoi(getenv("FUZZ")) : 1;
    const auto modeWas = g_cfg.mode;
    g_fzWord = g_netLevel = g_enemyLevelKey = g_w.level = E.peerSession = M.inSession = 7;
    g_haveRemote = true;
    g_net.clear();
    for (int i = 0; i < 4; i++) {  // two of ours, two of theirs
        NetItem n;
        n.id = 9001 + (uint32_t)i, n.mine = i < 2, n.epoch = 3, n.lastReplace = 0, n.heldLocal = !i;
        FObj* o = MakeItem("Item_Fuzz", {(float)i, 1, 0}, 0);
        n.key = (Il2CppObject*)VrbOf(o);  // a thing is known by its body, not by its Storable
        g_net.push_back(n), g_fzIds.push_back(n.id);
    }
    g_fzIds.push_back(77);  // the enemy
    auto enemy = [&]() {  // what comes in kills it, or puts it away
        if (EnemyInfo* x = EnemyByNet(77)) if (!x->deadSent && Alive(x->sosig)) return;
        g_enemies.clear();
        EnemyInfo x = {};
        x.sosig = (Il2CppObject*)New(&kObj), x.handle = il2cpp_gchandle_new(x.sosig, false), x.netId = 77;
        g_enemies.push_back(x);
    };
    const std::vector<NetItem> start(g_net.begin(), g_net.end());  // they get lost on the way: put back for every kind
    auto finite = [&]() {
        for (auto& n : g_net) if (!FzFinite(n.target) || !FzFinite(n.rideRel)) return false;
        for (auto& x : g_enemies) for (int k = 0; k < kBodyLinks; k++) if ((x.gripLinks >> k & 1) && !FzFinite(x.gripPose[k])) return false;
        for (auto& r : g_rides) if (!FzFinite(r.rel)) return false;
        return true;
    };
    long packets = 0, msgs = 0, evs = 0;
    bool sane = true, small = true;
    for (int as = 0; as < 2; as++) {
        g_cfg.mode = as ? Config::HOST : Config::JOIN;
        for (const char* kind : kKinds) {
            g_net.assign(start.begin(), start.end());
            for (int i = 0; i < 1500 * times; i++) {
                const size_t n = i % 5 ? 8 + (size_t)rand() % 200 : 8 + (size_t)rand() % 1150;
                std::string b = i % 2 ? FzBody(n) : std::string();
                while (b.size() < n) { uint32_t w = FzWord(); b.append((const char*)&w, 4); }
                if (i % 3) { const uint32_t w[3] = {g_fzWord, g_fzWord, (uint32_t)(rand() % 6)}; memcpy(&b[4], w, n < 16 ? n - 4 : 12); }
                memcpy(&b[0], kind, 4);
                std::vector<char> exact(b.begin(), b.begin() + (long)n);  // its own piece of memory, exactly as long: a byte too far is seen
                enemy();
                E.peerSession = M.inSession = 7;
                g_msgWork = 1;  // whole messages: below
                Dispatch(exact.data(), n);
                packets++;
            }
            sane &= finite(), g_msgQueue.clear(), M.out.clear(), E.outbox.clear();
        }
        for (int type = 1; type < 80; type++) {
            g_net.assign(start.begin(), start.end());
            for (int i = 0; i < 300 * times; i++) {
                Wr w;
                w.u8((uint8_t)type);
                if (type < 32 || (type > 40 && type < 45)) w.u32(FzWord()), w.u32(i % 2 ? 3 : FzWord()), w.u32(7);
                else if (i % 2) w.u8((uint8_t)(rand() % 8)), w.u32(7);
                std::string m = w.s + FzBody((size_t)rand() % (i % 7 ? 120 : 1500));
                if (i % 4 == 0) m.resize(1 + (size_t)rand() % m.size());
                m.shrink_to_fit();
                enemy();
                E.peerSession = M.inSession = 7;
                ReadMessage(m);
                msgs++;
                if (M.out.size() > 2000) M.out.clear();
            }
        }
        sane &= finite();
        for (int type = 0; type < 256; type++) {
            g_net.assign(start.begin(), start.end());
            for (int i = 0; i < 100 * times; i++) {
                Ev ev = {};
                ev.type = (uint8_t)type;
                for (auto& p : ev.pad) p = (uint8_t)(rand() % 3 ? rand() % 4 : rand());
                ev.a = FzWord(), ev.b = i % 2 ? FzWord() : (uint32_t)(rand() % 0x40000);
                for (float& f : ev.f) { uint32_t u = FzWord(); memcpy(&f, &u, 4); }
                if (i % 3) { uint32_t u = 7; memcpy(&ev.f[3], &u, 4); }
                enemy();
                ApplyEvent(ev);
                evs++;
                if (E.outbox.size() > 2000) E.outbox.clear();
            }
        }
        sane &= finite();
        small &= g_net.size() <= 6000 && g_hostSpawns.size() <= 3100 && g_docJobs.size() <= 201;
    }
    printf("  (%ld packets, %ld messages, %ld events)\n", packets, msgs, evs);
    check(packets >= 70000 && msgs >= 40000 && evs >= 50000, "fuzz: cut and random packets, messages and events of every kind: nothing reads too far (134)");
    check(sane, "fuzz: no place of a thing, a grip or a blade is ever not a number (134)");
    check(small, "fuzz: nothing grows without end (134)");
    M.out.clear(), E.outbox.clear(), g_early.clear(), g_earlyBytes = 0;

    // ==== every repair by itself ====
    g_cfg.mode = Config::HOST;
    g_netLevel = g_enemyLevelKey = E.peerSession = M.inSession = 7;
    Pose q = {0, 0, 0, 0, 0, 0, 1.6f};
    check(SanePose(&q) && fabsf(q.qw - 1.f) < 1e-4f, "a rotation that's too long is made right (134)");
    enemy();
    EnemyInfo* en = EnemyByNet(77);
    if (en) {
        GripPacket p = {};
        memcpy(&p, "H3G1", 4), p.levelKey = 7, p.count = 1;
        p.e[0].id = 77, p.e[0].link = 1, p.e[0].qw = NAN;
        en->gripLinks = 0;
        OnGripPacket((const char*)&p, sizeof(p));
        const bool no = !en->gripLinks;
        p.e[0].qw = 1;
        OnGripPacket((const char*)&p, sizeof(p));
        const bool yes = en->gripLinks == 2;
        g_rides.clear();
        p.e[0].pad[0] = 8, p.e[0].item = 5, p.e[0].rqx = INFINITY;
        OnGripPacket((const char*)&p, sizeof(p));
        check(no && yes && g_rides.empty(), "a grip or a blade whose turn isn't a number is left out, a right one isn't (134)");
        // two parts held, then one let go and that word lost: the other one's packets free it
        p.count = 2, p.e[0] = {}, p.e[1] = {};
        for (int i = 0; i < 2; i++) p.e[i].id = 77, p.e[i].link = 1 + i, p.e[i].pad[0] = i, p.e[i].qw = 1;
        en->gripLinks = 0;
        OnGripPacket((const char*)&p, sizeof(p));
        const bool two = en->gripLinks == 6 && en->cutLinks == 4;
        p.count = 1;
        OnGripPacket((const char*)&p, sizeof(p));
        check(two && en->gripLinks == 2 && !en->cutLinks, "2746: a blade out of one part while a hand holds another: that part is free, though the word was lost");
        en->gripLinks = 0;
    } else check(false, "(the enemy is there)");
    {
        g_net.clear();
        NetItem n;
        n.id = 9001, n.epoch = 3, n.lastReplace = 0, n.mine = false;
        g_net.push_back(n);
        auto claim = [&](uint32_t epoch) { Wr w; w.u8(NM_KEEP), w.u32(9001), w.u32(epoch), w.u32(7); ReadMessage(w.s); return NetById(9001)->epoch; };
        const uint32_t a = claim(0xffffffffu), b = claim(9);
        check(a == 3 && b == 9, "nobody makes a thing theirs for good with a huge number; a usual one counts (134)");
        NetPosePacket p = {};
        memcpy(&p, kNetPoseMagic, 4), p.session = 7, p.level = 7, p.count = 1, p.seq = 1;
        p.e[0].id = 9001, p.e[0].epoch = 9, p.e[0].kind = NK_ITEM, p.e[0].parent = 9001, p.e[0].q[3] = 32767;
        NetById(9001)->lastSeq = 0, NetById(9001)->epoch = 9;
        OnNetPosePacket((const char*)&p, sizeof(p));
        check(NetById(9001)->kind != NK_ITEM, "a thing can't be in itself (134)");
        while (g_net.size() < 6000) { n.id++; g_net.push_back(n); }
        Wr w;
        w.u8(NM_SPAWN), w.u32(1234567), w.u32(1), w.u32(7), w.u32(5);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 7; i++) w.f(i == 6);
        w.u8(0), w.u8(0), w.u32(0);
        for (int i = 0; i < 7; i++) w.f(i == 6);
        w.u8(0), w.u32(0), w.u8(0), w.u8(0), w.str("{}");
        ReadMessage(w.s);
        const bool full = !NetById(1234567);
        g_net.resize(10);
        ReadMessage(w.s);
        check(full && NetById(1234567), "6000 shared things are enough; one less and it's there (134)");
        g_net.clear();
    }
    {
        g_setups.clear();
        Wr w;
        w.u8(NM_SOSIG), w.u32(0), w.u32(0), w.u32(7), w.u32(7), w.u8(2), w.u32(2001);
        for (uint32_t i = 0; i < 2001; i++) w.u32(i == 2000 ? 1 : i + 1), w.u32(i == 2000 ? 99 : 5);
        ReadMessage(w.s);
        check(g_setups.size() == 2000 && g_setups[0].seed == 5, "a list of a million enemies isn't gone through (134)");
        g_setups.clear();
    }
    {
        g_store.in.clear();
        for (int i = 0; i < 20100; i++) GridMessage(std::string("\x07\0\0\0\0", 5));
        const size_t many = g_store.in.size();
        g_store.in.clear();
        for (int i = 0; i < 9; i++) GridMessage(std::string(8 << 20, 'x'));
        check(many == 20000 && g_store.in.size() == 8, "the storage's messages don't pile up without end (134)");
        g_store.in.clear();
        g_msgWork = 1;
        for (int i = 0; i < 50100; i++) NetOnMessage("x");
        check(g_msgQueue.size() == 50000, "nor do all the others (134)");
        g_msgQueue.clear();
    }
    {
        const bool ok = SH.ok;
        SH.ok = true, g_stockMsgs.clear();
        auto stock = [&](int price) {
            Wr w;
            w.u8(SM_STOCK), w.f(5), w.f(0), w.f(0), w.u16(1), w.u16(3), w.u32(1), w.str("a"), w.str("b"), w.u32((uint32_t)price), w.u8(0);
            for (int i = 0; i < 7; i++) w.f(i == 6);
            Rd r(w.s);
            OnShopMsg(r);
            return g_stockMsgs.size();
        };
        g_cfg.mode = Config::JOIN;
        const bool keeps = KeepsPlace();
        const size_t none = stock(-100), one = stock(100);
        check(!keeps && none == 0 && one == 1, "a shop where you're paid for buying isn't taken over (134)");
        SH.ok = ok, g_stockMsgs.clear(), g_cfg.mode = Config::HOST;
    }
    {
        auto pipe = [](const char* cmd) { std::string s; char b[4096]; FILE* f = popen(cmd, "r"); for (size_t n; f && (n = fread(b, 1, sizeof(b), f)) > 0;) s.append(b, n); if (f) pclose(f); return s; };
        std::string text;
        for (int i = 0; i < 60000; i++) text += "{\"id\":" + std::to_string(rand() % 100000) + "},";
        FILE* f = fopen("fuzz.txt", "wb");
        fwrite(text.data(), 1, text.size(), f), fclose(f);
        bool exact = true;
        for (const char* cmd : {"gzip -1 -c fuzz.txt", "gzip -9 -c fuzz.txt", "gzip -n < fuzz.txt", "head -c 700000 /dev/urandom | tee fuzz.txt | gzip -c", "printf aaaa | tee fuzz.txt | gzip -c"}) {
            const std::string z = pipe(cmd);
            FILE* g = fopen("fuzz.txt", "rb");
            fseek(g, 0, SEEK_END);
            const size_t n = (size_t)ftell(g);
            fclose(g);
            exact &= z.size() > 18 && GunzipLen(z, n) && !GunzipLen(z, n - 1);
            if (z.size() > 100) exact &= !GunzipLen(z.substr(0, z.size() / 2), n);
        }
        check(exact, "how long a packed save is once unpacked is known to the byte, without unpacking it (134)");
        std::string bomb = pipe("head -c 200000000 /dev/zero | gzip -c");
        memset(&bomb[bomb.size() - 4], 0, 4);  // and it says it's empty
        double t = NowSec();
        const bool no = !GunzipLen(bomb, 48u << 20);
        printf("  (%zu bytes that hold 200 MB: %.0f ms)\n", bomb.size(), (NowSec() - t) * 1000);
        check(no, "one that would fill the memory isn't unpacked (134)");
        for (int i = 0; i < 20000; i++) { std::string z = bomb.substr(0, 400); for (int k = 0; k < 6; k++) z[10 + (size_t)rand() % 390] = (char)rand(); GunzipLen(z, 48u << 20); }
        unlink("fuzz.txt");
    }
    {
        const bool live = EC.live, tried = EA.tried, ok = EA.ok;
        g_docJobs.clear(), g_ecoParked.clear();
        EC.live = EG.live = true, HG = {};
        Wr w;
        w.u8(EC_EDIT), w.u8(1), w.u32(1), w.u32(1), w.str("zz");
        for (int i = 0; i < 300; i++) EcoHandle(w.s);
        const size_t jobs = g_docJobs.size();
        g_docJobs.clear();
        EC.live = EG.live = false, EA.tried = EA.ok = true;
        std::string m = w.s;
        m[1] = DOC_INVENTORY;
        g_ecoParked.push_back(m);
        for (int i = 0; i < 100; i++) EconomyMessage(m);
        printf("  (%zu jobs, %zu parked)\n", jobs, g_ecoParked.size());
        check(jobs == 200 && g_ecoParked.size() == 64, "the save's changes don't pile up without end (134)");
        g_docJobs.clear(), g_ecoParked.clear();
        EC.live = live, EA.tried = tried, EA.ok = ok;
    }
    g_cfg.mode = modeWas;
    g_net.clear(), M.out.clear(), E.outbox.clear(), g_rides.clear();
}
