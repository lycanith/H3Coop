// warm.inc: what a lobby needs is looked up in the main menu, a piece a frame
static void WarmFrame(double now) {
    static const bool off = TEST_SWITCH("WARMUP_OFF");
    static size_t at = 0;
    static double since = 0;
    typedef void (*Step)();
    static const Step kSteps[] = {
        // the first four: nearly all of the others ask NA.ok or g_wlo.ok
        [] { if (!R.tried) ResolveRun(); }, [] { if (!IT.tried) ResolveItems(); }, [] { ResolveNetOnce(); }, [] { ResolveGloves(); }, [] { WristLobbyReady(); }, [] { NamesReady(); }, [] { if (!MN.tried) ResolveMenus(); }, [] { if (!S.ok) ResolveSync(); }, [] { ResolveNudge(); }, [] { ResolveHeld(), ResolveShare(); },
        [] { ResolveHandBody(); }, [] { if (!AV.tried) ResolveAvatar(); }, [] { if (!W.tried) ResolveWorld(); }, [] { if (!VD.tried && W.tried && g_cfg.syncVendo) ResolveVendo(); },
        [] { if (!TB.tried) ResolveTubes(); }, [] { if (!WE.tried && W.tried && g_cfg.syncWeather) ResolveWeather(); }, [] { if (!FX.tried) ResolveFx(); },
        [] { if (!CAP.tried && NA.ok) ResolveCapsules(); }, [] { if (!EA.tried) EcoResolve(); }, [] { if (EA.tried) GridsResolve(); }, [] { if (!TR.tried) ResolveTray(); },
        [] { if (SG.tried && !BG.tried) ResolveBags(); }, [] { if (!SH.tried) ResolveStores(); }, [] { if (!GF.tried) ResolveGifts(); }, [] { if (S.ok && !ST.tried) ResolveStates(); },
        [] { if (S.ok && !GR.tried) ResolveGrips(); }, [] { if (!WN.tried) ResolveWeenies(); }, [] { if (!SI.tried) ResolveSight(); }, [] { ResolveSosigGuns(); }, [] { ResolveSosigActs(); },
        [] { if (!BU.tried && AV.tried && NA.ok && AV.dressOk) BubblesResolve(); }, [] { if (!AC.tried) ResolveActions(), ResolveRack(), ResolveBolt(); }, [] { if (!BL.tried) ResolveBlades(); },
        [] { if (!PT.tried) ResolvePartner(); }, [] { if (!MG.tried) ResolveMag(); }, [] { if (!AA.tried) ResolveAttach(); }, [] { if (!AO.tried) ResolveAttachOff(); },
        [] { if (!TU.tried) ResolveTurn(); }, [] { if (!TH.tried) ResolveThreads(); }, [] { StateResolve(); }, [] { PartLookResolve(); }, [] { if (!PU.tried && PT.tried && MG.tried) ResolvePuppet(); },
        [] { if (!GU.tried && MG.tried && PT.tried) ResolveGameGrip(); }, [] { if (!RL.tried) ResolveRelays(); }, [] { if (!CPR.tried) ResolveChipr(); }, [] { if (!TCH.tried && HB.tried && PT.ok) TouchResolve(); },
        [] { NoticeReady(); }, [] { if (!LV.tried) ResolveLevers(); }, [] { if (!LI.tried) ResolveLids(); }, [] { if (!PR.tried) ResolveProps(); }, [] { if (!TP.tried) ResolveTippy(); },
        [] { if (!AT.tried) ResolveAtm(); }, [] { if (!AB.tried) ResolveAlarmBtns(); }, [] { if (!CH.tried) ResolveContentApi(); }, [] { if (!FL.tried && HB.tried) FleshResolve(); },
        [] { CorpseResolve(); }, [] { ResolveSetup(); }, [] { ResolveNpcSpawner(); }, [] { ResolveMore(); }, [] { PartSoundResolve(); }, [] { InsidesResolve(); }, [] { HealthBarReady(); },
        [] { if (IT.ok && g_defs.empty()) ScanItemDefs(); },  // every item of the game, by number: 20 ms at the first piece of a friend's clothes
    };
    const size_t all = sizeof(kSteps) / sizeof(*kSteps);
    if (off || at >= all || !FriendsThere()) return;
    if (g_cfg.mode != Config::OFF) return void(at = all);
    if (!since) since = now;
    if (now - since < 2) return;                             // the menu itself first
    kSteps[at++]();
    if (at == all) LOG("what a lobby needs is looked up already: becoming one in the middle of a game costs no frame (170)");
}
