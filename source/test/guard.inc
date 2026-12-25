// 134: the host doesn't let others use their storage, money and resources (hostset.inc)
static int GuardTest(bool host, double secs) {
    char cwd[256]; getcwd(cwd, sizeof(cwd));
    std::string root = std::string(cwd) + "/SaveData/Profile0"; mkdir("SaveData", 0775); mkdir(root.c_str(), 0775);
    void* own = Scope(root, Comps(host ? 1000 : 5, host ? 70 : 1, {host ? "host" : "mine"}));
    void* sl = Obj(&kList); FLD(sl, 0x10, void*) = Arr({own}); FLD(sl, 0x18, int) = 1; g_scopes = sl;
    auto ups = []() { return FindComp("VendOsSaveData"); };
    auto add = [&](const char* w) { auto v = Words(ups()); v.push_back(w); FLD(ups(), 0x20, void*) = List(v); };
    auto has = [&](const char* w) { for (auto& x : Words(ups())) if (x == w) return true; return false; };
    auto pay = [](int n) { FLD(FindComp("EconomySaveData"), 0x20, int) += n; };
    StartSession();
    if (host) HostSetStorage(false);
    double start = NowSec(); std::vector<bool> done(30);
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start < t) return false; done[i] = true; return true; };
    snprintf(g_dataDir, sizeof(g_dataDir), "%s", cwd); remove("h3coop-whitelist.txt");
    while (NowSec() - start < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        HostSetFrame(NowSec());
        Receive();
        if (g_havePeer) { static uint32_t q = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++q; sp.sceneHash = 7; sp.head = sp.left = sp.right = {0, 1, 0, 0, 0, 0, 1}; SendNoLoss(&sp, sizeof(sp)); }
        SendEvents(false); EconomyFrame(nullptr); MsgPump();
        if (!host) {
            if (at(0, 6.0)) {
                int v[9]; ReadNumbers(v);
                Check(EC.live && !HostLetsStorage() && v[0] == 0 && v[4] == 70, "guest, not allowed: none of the host's money, the host's experience (134)");
                g_wallet[1] = 9; pay(30); add("jj");  // recycled something, uploaded something
            }
            if (at(1, 7.0)) { Check(Money() == 30 && g_wallet[1] == 9 && EC.spends.empty(), "guest, not allowed: what they earn is theirs, and not told (134)"); pay(-10); EcoChargeClass(5, "Scout"); }
            if (at(2, 7.5)) {  // a game that keeps to nothing
                Check(Money() == 15 && has("jj"), "guest, not allowed: they pay from that; what they uploaded stays in their copy (134)");
                SendSpend({5000, false, g_netLevel, {2000000000, 5, 5, 5}}); SendSpend({5001, false, g_netLevel, {-900, 0, 0, 0}}); SendSpend({5002, true, g_netLevel, {7, 7, 7, 7}});
                EC.nextSpend = 5003;
                Wr w; w.u8(EC_EDIT); w.u8(DOC_VENDOS); w.u32(g_docs[DOC_VENDOS].rev); w.u32(++g_docs[DOC_VENDOS].editId); PackDoc(w, P("{\"UploadedItems\":[\"evil\"]}")); MsgSend(w.s);
            }
            if (at(3, 11.0)) {
                Check(HostLetsStorage() && Money() == 1015 && has("host") && !has("jj"), "guest, allowed now: the host's money with what they had earned; the host's uploads (134)");
                pay(-115); add("join3");
            }
            if (at(5, 19.2)) Check(HostLetsStorage() && Money() == 850, "2740: guest, on the whitelist: the host's money, though not everybody may (134)");
            if (at(6, 21.4)) Check(!HostLetsStorage() && Money() == 0, "2741: guest, off the whitelist again: an empty purse (134)");
            if (at(4, 16.0)) { Check(!HostLetsStorage() && Money() == 0, "guest, not allowed again: an empty purse (134)"); }
        } else {
            if (at(0, 9.0)) {
                int v[9]; ReadNumbers(v);
                Check(v[0] == 1000 && v[1] == 0, "host, not allowed: money and resources stay, whatever the guest's game sends (134)"); Check(v[5] == 7 && v[6] == 16, "2861: ...but what the guest recycled into a vendo of this level is there for both");
                Check(has("host") && !has("evil") && !has("jj") && Words(ups()).size() == 1, "host, not allowed: the uploads stay, whatever the guest's game sends (134)");
                HostSetStorage(true);
            }
            if (at(1, 13.5)) { Check(Money() == 900 && has("join3") && !has("jj") && !has("evil"), "host, allowed: what they pay and upload counts, as before (134)"); HostSetStorage(false); }
            if (at(2, 16.2)) {
                auto spend = [&](int n) { Wr w; w.u32(EG.lastSpend + 1); w.u8(0); w.u32(0); w.u32((uint32_t)n); for (int i = 0; i < 3; i++) w.u32(0); Rd r(w.s); OnSpend(r); return Money(); };
                bool knows = HG.offAt < 0; HG.offAt = NowSec();
                Check(knows && spend(-50) == 850, "host, just switched off: what the guest bought before they knew is paid (134)");
                HG.offAt = -1e9; Check(spend(-50) == 850, "...and nothing after (134)");
            }
            if (at(3, 16.8)) {  // who they are, as guests.inc would have learned it
                M_.role = MEET_HOST; M_.s[1].secret = "x"; M_.s[1].id = std::string(16, 'w'); M_.s[2].secret = "x"; M_.s[2].id = std::string(16, 'v');
                for (auto& r : g_link.rows) if (r.state == ROW_LIVE) r.known = true;
                HostSetFrame(NowSec()); const bool before = HostLetsStorage(); g_whitelist.add((const uint8_t*)M_.s[2].id.data(), "Other"); HostSetFrame(NowSec());
                Check(!before && !HostLetsStorage() && !HostEveryone(), "2742: host: only somebody else is on the whitelist: still no (134)");
                HostSetWhite(1, true); HostSetFrame(NowSec()); Check(HostLetsStorage() && !HostEveryone() && HostWhite(1) && !HostWhite(0), "2743: host: put on the whitelist: they may, at once (134)");
            }
            if (at(4, 19.6)) { HostSetWhite(1, false); HostSetFrame(NowSec()); Check(!HostLetsStorage() && !HostWhite(1), "2744: host: taken off: not any more (134)"); }
        }
        NetFlush();
        usleep(5000);
    }
    puts(fails ? "SOME FAILED" : "ALL OK");
    fflush(stdout); _exit(fails != 0);
}
