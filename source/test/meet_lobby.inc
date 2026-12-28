// meet_lobby.inc: public lobbies and names (lobby.inc)
static bool List(const char* find = "", int page = 0, LobbySay want = LS_HERE) { LobbyAsk(find, page); Frames(8, [] { return g_lobbySay != LS_ASKING; }); return g_lobbySay == want; }
static std::string Stat(const char* k) { J j; JParse(Ctl("{\"stats\":1}"), &j); const J* v = j.get(k); return v ? v->v : ""; }
static int g_handed = 0; static decltype(g_link.tx) g_wasTx = nullptr;
static void PublicTest() {
    J p; std::string port = g_url.substr(g_url.rfind(':') + 1); g_turnPort = atoi(port.c_str()) + 500;
    g_names.mine = g_host ? "Annabel" : "Bobby"; std::string id;
    if (g_host) {
        MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); });
        Check(!LobbyIsPublic() && !LobbyWantsPublic(), "2122: a lobby starts private"); LobbyPublic(true);
        Check(LobbyWantsPublic() && !LobbyIsPublic(), "2123: on its way into the list"); Frames(8, [] { return LobbyIsPublic(); });
        Check(LobbyIsPublic() && !LobbyWantsPublic() && g_lobbySay == LS_HERE && Said(MS_WAITING), "2124: ...and in it"); Tell("open", "x");
    } else {
        Hear("open"); Check(List() && g_lobbyRows.size() == 1 && !g_lobbyMore, "2125: the list, without a lobby of one's own"); if (g_lobbyRows.empty()) return;
        LobbyRow r = g_lobbyRows[0]; id = r.id;
        Check(r.name == "Annabel" && r.place == "In the menu" && r.fits && !r.storage && r.in == 1 && r.most == 4 && r.version == H3COOP_VERSION, "2126: ...says whose, where they are, how many, and that the storage stays theirs (134)");
        Check(List("nobel") && g_lobbyRows.empty() && List("anna") && g_lobbyRows.size() == 1, "2127: looking for a part of a name"); LobbyJoin(id);
    }
    Frames(40, [] { return Said(MS_CONNECTED); });
    Check(Said(MS_CONNECTED) && M_.s[1].detour && M_.s[1].way == 3 && (g_host || (M_.code.empty() && M_.room.size() == 64)), "2128: joined from the list: connected by the detour, and the joiner isn't told the code");
    ToHub(); Frames(8, [] { return PeerLive() && E.peerSession; }); Frames(3, [] { return g_names.theirs[!g_host ? 0 : 1].size() > 0; });
    Check(PlayerName(0) == "Annabel" && PlayerName(1) == "Bobby" && MySeat() == !g_host, "2129: both know each other's name");
    // the counter itself: everything the mod hands over in four seconds has to go by it
    g_wasTx = g_link.tx; g_link.tx = [](const uint8_t* p, size_t n, const sockaddr_in& a) { g_handed++; g_wasTx(p, n, a); }; int was = g_byTurn; g_handed = 0; Frames(4); int went = g_byTurn - was; g_link.tx = g_wasTx;
    printf("  (handed over %d, seen on their way %d)\n", g_handed, went); Check(g_handed > 5 && went >= g_handed, "2140: (every packet of the mod's is counted)");
    Tell(g_host ? "h1" : "j1", "x"); Hear(g_host ? "j1" : "h1");
    if (g_host) { Check(List() && g_lobbyRows.size() == 1 && g_lobbyRows[0].in == 2 && g_lobbyRows[0].most == 4, "2138: two in it, room for two more: still in the list"); Tell("h2", "x"); }
    else { Hear("h2"); MeetDropLink(M_.s[1]); Frames(3); Frames(35, [] { return NetSilent(g_link, NowSec()) < 1 && MeetLinkUp(M_.s[1].link); });
           Check(MeetLinkUp(M_.s[1].link) && M_.s[1].way == 3 && PlayerName(0) == "Annabel", "2139: the way is lost: another one, by the detour too; the name stays"); Tell("j2", "x"); }
    if (g_host) Hear("j2", 60);
    printf("  (%d packets to the detour, %d anywhere else)\n", g_byTurn, g_direct);
    Check(g_byTurn > g_handed && g_handed > 5 && g_direct == 0, "2140: not one packet of either game went anywhere but to the detour");
    {   // 129: the guest quits to the title, which gives the seat back, and presses "Back to last lobby"
        if (g_host) { Tell("q1", "x"); Hear("quit", 60); Frames(8, [] { return M_.s[1].secret.empty(); }); const bool freed = M_.s[1].secret.empty(); Tell("freed", "x"); Frames(45, [] { return PeerLive() && Said(MS_CONNECTED); }); Check(freed && PeerLive(), "5418: somebody from the list quit, their seat is free, and they come back (LOBBYBACK_OFF)"); Hear("back", 60); }
        else { Hear("q1", 60); g_menu = true; g_sceneName = "Menu"; Frames(1.5); const bool off = M_.role == MEET_NOBODY && MeetCanReturn() == MEET_JOIN; Tell("quit", "x"); Hear("freed", 30); MeetGo(MeetCanReturn(), "", true); Frames(45, [] { return Said(MS_CONNECTED); });
               Check(off && Said(MS_CONNECTED) && M_.code.empty(), "5419: ...by the lobby's number in the list, still without seeing the code"); ToHub(); Frames(8, [] { return PeerLive(); }); Tell("back", "x"); }
    }
    if (g_host) { Tell("h3", "x"); Hear("j3"); LobbyKick(1); Check(M_.s[1].secret.empty() && !PeerLive() && !g_haveRemote, "2141: sent away: gone here at once"); }
    else { Tell("j3", "x"); Hear("h3"); Frames(30, [] { return Said(MS_AWAY); }); Check(Said(MS_AWAY) && M_.stopped && !MeetCanReturn(), "2142: they're told that they were sent away, and it doesn't go on trying");
           Check(List() && g_lobbyRows.size() == 1, "2143: ...the lobby is in the list again"); LobbyJoin(g_lobbyRows.empty() ? id : g_lobbyRows[0].id); Frames(8, [] { return Said(MS_AWAY); }); Check(Said(MS_AWAY), "2144: ...but not for them"); Tell("j4", "x"); }
    if (g_host) {
        Hear("j4", 60); Frames(3); Check(LobbyIsPublic() && Said(MS_WAITING) && PlayerName(1) == "Player 2", "2145: the host waits for the next one");
        LobbyPublic(false); Frames(6, [] { return !g_pub.on; }); Check(!LobbyIsPublic() && Stat("public") == "0" && Stat("rooms") == "1", "2146: private: off the list, the lobby stays");
        MeetLeave(); Frames(1.5); Tell("h4", "x");
    } else Hear("h4", 60);
}
static FakeObj *g_plat = nullptr, *g_scn = nullptr, *g_loaded = nullptr;
static void LobbyTest() {
    // ==== an older meeting point ====
    Ctl("{\"old\":true}"); Check(List("", 0, LS_NOTYET), "2147: a meeting point without a list: said so");
    MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); }); LobbyPublic(true); Frames(8, [] { return !LobbyWantsPublic(); });
    Check(!LobbyIsPublic() && !LobbyWantsPublic() && g_lobbySay == LS_NOTYET && Said(MS_WAITING), "2147: ...the lobby stays a private one, and goes on as before");
    Ctl("{\"old\":false,\"nodetour\":true}"); Check(List("", 0, LS_FULLUP), "2148: no detour left: said so"); LobbyPublic(true); Frames(8, [] { return !LobbyWantsPublic(); }); Check(!LobbyIsPublic() && g_lobbySay == LS_FULLUP, "2148: ...and no lobby goes public");
    Ctl("{\"nodetour\":false,\"down\":true}"); Check(List("", 0, LS_NONET), "2148: nobody answers: said so"); LobbyPublic(true); Frames(3); Check(LobbyWantsPublic(), "2148: ...the host's wish stays"); Ctl("{\"down\":false}"); Frames(12, [] { return LobbyIsPublic(); }); Check(LobbyIsPublic(), "2148: ...and comes true when it's back");
    Ctl("{\"tries\":30}"); Check(List("", 0, LS_WAIT), "2148: asked too often: a break"); int n = g_requests; LobbyAsk("", 0); Frames(0.5); Check(g_lobbySay == LS_WAIT && g_requests <= n + 1, "2148: ...in which nothing is asked"); g_look.waitUntil = 0; Ctl("{\"tries\":0}");
    // ==== the lobby itself: a new code, another place, a seat nobody uses, quitting to the title ====
    std::string was = M_.code; Ctl("{\"kill\":true}"); Frames(12, [&] { return M_.code != was && LobbyIsPublic(); }); Check(M_.code != was && LobbyIsPublic() && Stat("public") == "1", "2149: a new code: in the list with the new one");
    Check(List() && g_lobbyRows.size() == 1 && g_lobbyRows[0].name == "Player 1", "2149: no name found: \"Player 1\"");
    Ctl("{\"take\":true}"); Frames(12, [] { return M_.s[1].detour; }); bool came = M_.s[1].detour; M_.s[1].lonely = NowSec() - 121; Frames(6, [] { return M_.s[1].secret.empty() && Stat("seats") == "0"; });
    Check(came && Stat("seats") == "0" && LobbyIsPublic(), "2149: somebody took the seat and never came: free again after two minutes");
    {   // an older meeting point only frees the seat: whoever was sent away gets another one, and is sent away again here
        Ctl("{\"old\":true}"); auto& r = g_link.rows[0]; auto in = [&](uint8_t who, const char* secret) { NetWipeRow(r); r.state = ROW_LIVE; r.player = 1; r.lastRx = NowSec(); memset(r.who, who, 16); M_.s[1] = MeetSeat(); M_.s[1].secret = secret; };
        in(9, "one"); LobbyKick(1); Check(M_.s[1].secret.empty() && r.state != ROW_LIVE && M_.away[1] == "one", "2141: sent away with an older meeting point");
        in(9, "two"); LobbySeats(NowSec()); Check(M_.s[1].secret.empty() && r.state != ROW_LIVE, "2141: ...they come again: out again");
        in(8, "three"); LobbySeats(NowSec()); Check(M_.s[1].secret == "three" && r.state == ROW_LIVE, "2141: ...somebody else may stay"); NetWipeRow(r); M_.s[1] = MeetSeat(); Ctl("{\"old\":false}"); Frames(3); }
    { std::string code = M_.code, token = M_.token; g_meetOld.code = code; MeetRemember(NowSec()); MeetClear(); g_meetLeaveCode.clear(), g_meetLeaveToken.clear(); CoopRole(Config::OFF); Frames(4); Check(Stat("public") == "0" && Stat("rooms") == "1", "2149: quit to the title: off the list, the room stays");
      MeetGo(MEET_HOST, "", true); Frames(6, [] { return Said(MS_WAITING); }); Frames(2); Check(M_.code == code && !LobbyIsPublic() && !LobbyWantsPublic(), "2149: ...back again: the same code, private"); }
    // ==== what stands in the list comes from strangers ====
    Ctl("{\"rows\":[{\"id\":\"a\",\"name\":\"<size=900>Big\\n\\u0007</size>\",\"place\":\"<b>Hub\",\"version\":\"9\",\"in\":-5,\"most\":1e9,\"fits\":true},{\"id\":5},7,null,{\"id\":\"b\",\"name\":\"<>\"},{\"id\":\"c\"},{\"id\":\"d\"},{\"id\":\"e\"},{\"id\":\"f\"},{\"id\":\"g\"}]}");
    Check(List() && g_lobbyRows.size() == 3 && g_lobbyRows[0].name == "size900Bigsize" && g_lobbyRows[0].place == "bHub" && g_lobbyRows[0].in == 1 && g_lobbyRows[0].most == 8 && g_lobbyRows[1].name == "Player" && !g_lobbyRows[1].fits && g_lobbyMore, "2149: garbage in the list: cleaned, or left out");
    Check(List("", 1) && g_lobbyRows.size() == 4 && !g_lobbyMore, "2149: the next page"); Ctl("{\"rows\":[]}");
    // ==== names ====
    Check(LobbyClean("  J\xC3\xB6rg   <b>1</b>\n", 20) == "Jorg b1b" && LobbyClean("\xF0\x9F\x98\x80", 20).empty() && LobbyClean("...", 20).empty() && LobbyClean(std::string(300, 'x'), 20).size() == 20 && LobbyClean("\xC3", 20).empty(), "2149: names are cleaned and cut");
    auto said = [](const std::string& s, uint32_t session) { E.peerSession = M.inSession = session; Wr w; w.u8(70), w.u32(0), w.u32(0), w.u32(0), w.str(s); ReadMessage(w.s); };
    said("<color=red>Eve", 5); Check(PlayerName(1) == "colorredEve", "2149: ...what the other game says too"); said("", 5); Check(PlayerName(1) == "Player 2" && PlayerName(99) == "Player 2" && PlayerName(-1) == "Player 2", "2149: ...none: \"Player 2\"");
    said("Eve", 5); std::string shorty(1, (char)70); ReadMessage(shorty); ReadMessage(shorty + std::string(12, '\0') + "\xff\xff"); Check(PlayerName(1) == "Eve", "2149: ...half a message changes nothing"); E.peerSession = 6; Frames(0.1); Check(PlayerName(1) == "Player 2", "2149: ...somebody else came: the old name is gone"); E.peerSession = 0;
    // ==== the account's name and the place, as the game has them ====
    g_fieldAt.insert({{"<Current>k__BackingField", 0}, {"_user", 1}, {"DisplayName", 2}, {"OculusID", 3}, {"_current", 0}, {"<SceneDef>k__BackingField", 4}, {"_name", 5}});
    il2cpp_class_get_field_from_name = [](Il2CppClass* c, const char* n) { auto i = g_fieldAt.find(n); return i == g_fieldAt.end() ? nullptr : !strcmp(((FC*)c)->name, "SceneSettings") && !strcmp(n, "_current") ? (FieldInfo*)1 : !strcmp(n, "_currentScene") ? (FieldInfo*)2 : (FieldInfo*)(offsetof(FakeObj, f) + 8 * i->second); };
    il2cpp_field_get_offset = [](FieldInfo* f) { return (size_t)f; };
    il2cpp_field_static_get_value = [](FieldInfo* f, void* o) { *(void**)o = f == (FieldInfo*)1 ? g_scn : f == (FieldInfo*)2 ? g_loaded : g_plat; };
    g_fieldAt["_currentScene"] = 0; for (const char* k : {"Platform", "MetaPlatform", "User", "SceneSettings", "SceneDef", "OtherPlatform", "FLSceneManager"}) K(k);
    FakeObj *u = NewObj(K("User")), *d = NewObj(K("SceneDef")); g_plat = NewObj(K("MetaPlatform")); g_scn = NewObj(K("SceneSettings")); LB = {}; LobbyResolve();
    Check(LobbyAccount().empty(), "2149: not signed in yet: no name"); g_plat->f[1] = (FakeObj*)u; u->f[3] = (FakeObj*)MkStr("bob_99"); Check(LobbyAccount() == "bob_99", "2149: the account's name: its short one if there's no other"); u->f[2] = (FakeObj*)MkStr("Bob <i>B."); Check(LobbyAccount() == "Bob iB.", "2149: ...else the one shown to others"); g_plat->k = K("OtherPlatform"); Check(LobbyAccount().empty(), "2149: ...another shop's: not read"); g_plat->k = K("MetaPlatform"); u->f[3] = (FakeObj*)MkStr(""); NickTest([&](const char* n) { Il2CppString* s = MkStr(n); for (int i = 0; i < s->length; i++) if (s->chars[i] < 9) s->chars[i] = (uint16_t)(0x3041 + s->chars[i]); u->f[2] = (FakeObj*)s; });  // \1 to \8: Japanese letters
    g_plat->k = K("OtherPlatform");
    ToHub(); g_scn->f[4] = d; d->f[5] = (FakeObj*)MkStr("Proving Grounds"); Frames(1.5); Check(LobbyPlace() == "Proving Grounds", "2149: where they play, as the game calls it"); d->f[5] = (FakeObj*)MkStr("FacilityScoreboard"); Check(LobbyPlace() == "Between two levels", "2149: ...between two levels"); d->f[5] = (FakeObj*)MkStr("Proving Grounds");
    { FakeObj* real = NewObj(K("SceneDef")); real->f[5] = (FakeObj*)MkStr("Duney Range"); g_loaded = real; Check(LobbyPlace() == "Duney Range", "2149: Duney Range calls itself Proving Grounds: the scene that was loaded counts"); g_loaded = nullptr; }
    g_scn = nullptr; Check(LobbyPlace().empty(), "2149: ...between two scenes: nothing");
    MeetLeave(); Frames(1);
}
