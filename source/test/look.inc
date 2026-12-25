// Part of "units": your friend's own hand works the slide of their own gun, seen from here
static void LookTest(const std::function<void(bool, const char*)>& check) {
    auto trackWas = g_track; auto timeWas = g_time; auto baseWas = g_trackBase; auto wasWas = g_trackWas; auto rackWas = g_theirRack; auto levelWas = g_netLevel; const bool naWas = NA.ok, rkWas = RK.ok; auto boWas = BO; auto peerWas = E.peerSession;
    NA.ok = RK.ok = true; BO.ok = false; g_netLevel = 7; E.peerSession = 5; bool near = true, even = true, shot = true;
    for (double lag : {0.0, 0.04, 0.11}) for (int shots = 0; shots < 2; shots++) {
        g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5201; n.epoch = 3; n.kind = NK_RIGHT; FObj *st = MakeItem("Item_Look", {0, 1, 0}, 0), *slide = New(&kTr); slide->go = New(&kGO); n.key = (Il2CppObject*)VrbOf(st);
        n.partsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({st->go, slide}), false); n.partCount = 2; n.parts.assign(2, NetItem::PartState{}); n.partHash.assign(2, 0); g_seqClock = {}; srand(52);
        const double t0 = 1000, way = lag + 0.004, behind = 0.056; g_trackBase = t0; g_trackWas = (uint32_t)(int64_t)(t0 * 1e4); g_track = FriendTrack(); g_track.pace = 0; g_track.delay = behind;
        auto pull = [&](double t) { const double x = fmod(t, 1.0); return shots ? (x < 0.03 ? x / 0.03 : x < 0.07 ? (0.07 - x) / 0.04 : 0.0) * 0.05 : x < 0.4 ? 0.025 * (1 - cos(x / 0.4 * 6.2831853)) : 0.0; };  // a rack in 0.4 s; a shot's slide in 0.07 s
        struct Said { double at, t; uint32_t seq; bool pose; }; std::vector<Said> out; uint32_t seq = 100; double poseAt = 0, partAt = 0;
        for (double t = t0; t < t0 + 20; t += 1 / 90.0) { seq++; const double at = t + way + rand() % 13 * 0.001; if (t - poseAt >= 0.03) poseAt = t, out.push_back({at, t, seq, true}); if (t - partAt >= 0.03) partAt = t, out.push_back({at, t, seq, false}); }
        std::stable_sort(out.begin(), out.end(), [](const Said& a, const Said& b) { return a.at < b.at; });
        size_t i = 0; double apart = 0, rough = 0, was = 0, speed = 0, top = 0; const float dt = 1 / 72.f;
        for (double now = t0 + 0.3; now < t0 + 20; now += dt) {
            g_track.play = now - way - behind;
            for (; i < out.size() && out[i].at <= now; i++) { const Said& s = out[i];
                if (s.pose) { NetPosePacket p = {}; p.level = 7, p.session = 5, p.seq = s.seq, p.at = (uint32_t)(int64_t)(s.t * 1e4); OnNetPosePacket((char*)&p, offsetof(NetPosePacket, e)); continue; }
                PartsPacket p = {}; p.session = 5, p.level = 7, p.seq = s.seq, p.id = 5201, p.epoch = 3, p.partCount = 2, p.count = 1; p.e[0] = MakeEntry(1, PE_ON, 0, {0, 0, (float)-pull(s.t), 0, 0, 0, 1}); OnPartsPacket((char*)&p, offsetof(PartsPacket, e) + sizeof(PartEntry)); }
            TheirRack& r = g_theirRack[5201]; r.epoch = 3, r.on = !shots, r.at = shots ? -1e9 : NowSec();
            ApplyParts(n, NowSec(), dt, true); const double x = -slide->pos.z, v = (x - was) / dt; was = x; if (now < t0 + 1.5) { speed = v; continue; }
            apart = fmax(apart, fabs(x - pull(g_track.play))); rough = fmax(rough, fabs(v - speed)); speed = v; top = fmax(top, x); }
        printf("  (their %s, %.0f ms on the way: slide and hand %.1f mm apart at most, its speed changes by %.2f m/s from picture to picture, back to %.0f mm)\n", shots ? "shot" : "own hand", lag * 1000, apart * 1000, rough, top * 1000);
        if (shots) shot &= top > 0.02; else near &= apart < 0.004, even &= rough < 0.2; }
    check(near, "2971: your friend works the slide of their own gun: slide and hand go together, however far away they are"); check(even, "2972: ...evenly, in between two words of it"); check(shot, "2973: ...when they shoot, the slide is still seen to go back");
    g_net.clear(); g_track = trackWas; g_time = timeWas; g_trackBase = baseWas; g_trackWas = wasWas; g_theirRack = rackWas; g_netLevel = levelWas; NA.ok = naWas; RK.ok = rkWas; BO = boWas; E.peerSession = peerWas; g_seqClock = {};
}
