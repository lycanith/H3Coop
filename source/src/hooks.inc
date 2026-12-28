// ==== game methods patched in place ====
// The one list of them (besides MetaPlatform.ThreadWorker in h3coop.cpp)
static void InstallInlineHooks() {
    static const InlineHook g_inlineHooks[] = {
        // shots and sounds (fx.inc)
        {"", "Audio", "PlaySound", 2, 1, "Footlong.SoundParams", 500, (void*)hk_PlaySound, (void**)&orig_PlaySound},
        {"Footlong", "FirearmBase", "Fire", 2, 0, "Footlong.FirearmModules.Chamber", 2000, (void*)hk_Fire,
         (void**)&orig_Fire},
        {"Footlong.Ballistics", "Ballistics", "Spawn", 2, 1, "UnityEngine.Vector3", 250, (void*)hk_Spawn,
         (void**)&orig_Spawn},
        // vibration (fx.inc)
        {"Footlong", "Haptic", "PlayHaptic", 2, 0, "Oculus.Haptics.HapticClip", 250, (void*)hk_HapticClip,
         (void**)&orig_HapticClip, "Footlong.Player.Handedness"},
        {"Footlong", "Haptic", "PlayHaptic", 3, 0, "System.Single", 450, (void*)hk_HapticBuzz, (void**)&orig_HapticBuzz},
        // the shared economy (economy.inc)
        {"Footlong.Save", "CompressionUtils", "WriteCompressedFile", 2, 0, "System.String", 500, (void*)hk_WriteFile,
         (void**)&orig_WriteFile},
        {"Footlong", "EventTracker", "Track", 3, 1, "System.Object", 300, (void*)hk_Track, (void**)&orig_Track},
        {"", "WorkOrderManager", "CompleteWorkOrder", 1, 0, "Footlong.WorkOrderDefinition.WorkOrderData", 1500,
         (void*)hk_CompleteOrder, (void**)&orig_CompleteOrder},
        {"", "WorkOrderManager", "FailWorkOrder", 1, 0, "Footlong.WorkOrderDefinition.WorkOrderData", 600,
         (void*)hk_FailOrder, (void**)&orig_FailOrder},
        {"Footlong", "ExperienceManager", "AwardExperience", 1, 0, "System.Int32", 700, (void*)hk_AwardXp,
         (void**)&orig_AwardXp},
        {"Footlong", "ProcGenWorkOrderManager", "CreateRandomWorkOrderForNPC", 4, 1, "System.Int32", 2500,
         (void*)hk_RollOrder, (void**)&orig_RollOrder},
        // Sosigs (sync.inc): a dizzy one's walk
        {"Footlong.AI", "SosigLocomotor", "OnUpdate", 0, 0, nullptr, 2000, (void*)hk_LocoUpdate, (void**)&orig_LocoUpdate},
        // a standing one held where the host's is, before the game holds its core (sosigs.inc, 123)
        {"Footlong.AI", "SosigBody", "BodyPhysics", 0, 0, nullptr, 2200, (void*)hk_BodyPhysics, (void**)&orig_BodyPhysics},
        // a Sosig's shot (sosigguns.inc, S3)
        {"Footlong", "SosigGun", "TryToFire", 0, 0, nullptr, 1700, (void*)hk_SosigFire, (void**)&orig_SosigFire},
        // what a Sosig says (sosigacts.inc, S2)
        {"Footlong.AI", "SosigBrain", "Speak", 4, 0, "FMODUnity.EventReference", 600, (void*)hk_SosigSpeak, (void**)&orig_SosigSpeak},
        // the seed a Sosig is made from (spawns.inc)
        {"Footlong", "AIManager", "SpawnSosig", 6, 5, "System.Int32", 2500, (void*)hk_SpawnSosig, (void**)&orig_SpawnSosig},
        // more loot with more players (crowdlevel.inc, 22)
        {"Footlong", "LevelLayoutUtils/GenericLootSpawner", "Spawn", 4, 0, "Footlong.PCG.GeneratedLevel", 200, (void*)hk_LootSpawn, (void**)&orig_LootSpawn},
        // what hurts the player (playerwounds.inc)
        {"Footlong", "Player", "Damage", 5, 0, "Footlong.Damage.DamageSummary", 800, (void*)hk_PlayerDamage, (void**)&orig_PlayerDamage},
        // which bullets hit whom: yours on your friend (pvp.inc)
        {"Footlong.Ballistics", "ProjectileCbHitSend", "Distribute", 1, 0, nullptr, 2500, (void*)hk_Distribute, (void**)&orig_Distribute},
        // a blade against a friend's armour (pvparmor.inc)
        {"Footlong", "MeleeBlade", "TryStartCut", 5, 1, "UnityEngine.Vector3", 800, (void*)hk_TryCut, (void**)&orig_TryCut},
        // palming a magazine out of the gun your friend holds (magpalm.inc, 121)
        {"Footlong", "MagazinePalming", "IsFirearmHeld", 1, 0, "Footlong.FirearmBase", 700, (void*)hk_GunHeld, (void**)&orig_GunHeld},
        // the beam at a magazine in a gun that lies there (partgrip.inc, 120)
        {"Footlong", "InteractionHand", "DistanceGrab", 3, 0, "Footlong.Throwable", 1500, (void*)hk_DistanceGrab, (void**)&orig_DistanceGrab},
        // Sosig wounds (wounds.inc)
        {"Footlong", "SosigDamageRenderer", "AddDamage", 5, 0, "UnityEngine.Vector3", 450, (void*)hk_AddDamage,
         (void**)&orig_AddDamage},
        {"Footlong", "SosigDamageRenderer", "AddDamageLine", 7, 0, "UnityEngine.Vector3", 600, (void*)hk_AddDamageLine,
         (void**)&orig_AddDamageLine},
    };
    for (auto& ih : g_inlineHooks) HookChecked(ih);
    if (PuppetWanted()) {  // the friend's hand as a real one (puppet.inc)
        static const InlineHook hands[] = {
            {"Footlong", "Input", "GetButton", 2, 0, "Footlong.Input.XRKeyCode", 400, (void*)hk_PupButton, (void**)&orig_PupButton},
            {"Footlong", "Input", "GetButtonDown", 2, 0, "Footlong.Input.XRKeyCode", 600, (void*)hk_PupDown, (void**)&orig_PupDown},
            {"Footlong", "Input", "GetButtonUp", 2, 0, "Footlong.Input.XRKeyCode", 600, (void*)hk_PupUp, (void**)&orig_PupUp},
            // 80 bytes, the one small one: looked at by hand, nothing jumps into its first 20
            {"Footlong", "Input", "GetAxis1D", 2, 0, "Footlong.Input.XRKeyCode", 76, (void*)hk_PupAxis, (void**)&orig_PupAxis},
            {"Footlong", "Input", "GetTouch", 2, 0, "Footlong.Input.XRKeyCode", 160, (void*)hk_PupTouch, (void**)&orig_PupTouch},
            {"Footlong", "GrabPoint", "ReadBlendedPose", 1, 0, "Footlong.Input.XRHand", 200, (void*)hk_PupPose, (void**)&orig_PupPose},
            {"Footlong", "GrabPoint", "GetPalmHoldPose", 1, 0, "Footlong.Input.XRHand", 800, (void*)hk_PupPalm, (void**)&orig_PupPalm},
            {"Footlong", "GrabPoint", "GetControllerHoldPose", 1, 0, "Footlong.Input.XRHand", 800, (void*)hk_PupController, (void**)&orig_PupController},
            {"Footlong", "Interactable", "GetHoldingHandedness", 2, 0, "System.Boolean", 600, (void*)hk_PupWho, (void**)&orig_PupWho},
        };
        PU.hooks = true;
        for (auto& ih : hands) PU.hooks = HookChecked(ih) && PU.hooks;
        // refused: a gun held by both players kicks as if held with one hand
        static const InlineHook recoil = {"Footlong", "Recoil", "TrySetGrabPoint", 2, 0, "Footlong.GrabPoint", 380, (void*)hk_PupRecoil, (void**)&orig_PupRecoil};
        if (PU.hooks) HookChecked(recoil);
    }
}
