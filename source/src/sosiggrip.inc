// ==== your hand on a friend, as it sits on a Sosig ====
// A Sosig's four parts have one grab point each ("sosigGrabPoint": a line of 20 cm along the part's middle)
static struct {
    bool tried = false;
    size_t pose = 0;              // GrabPoint.mainPose
    Pin made;                     // our own copy's object, kept in the nursery
    Pin on[2];                    // your hands': the object with the grab point, on the part held
    double at = -1e9;
    uint32_t level = 0;           // what's loaded was looked through in it
    double since = 0;
    int logs = 0;
} SGR;
static bool SosigGripOn() { return PieceOn("SOSIGPOSE_OFF") && GG.type && PT.mAlign && PT.mSetGrab; }
static Il2CppObject* SosigGripOf(Il2CppObject* go) { Il2CppObject* gp = UAlive(go) ? GetComponent(go, GG.type) : nullptr; return UAlive(gp) && UAlive(RefAt(gp, SGR.pose)) ? gp : nullptr; }
// An ordinary Sosig's: a thick one's hand would hover 5 cm beside them, a thin one's sink in
static bool SosigGripFits(Il2CppObject* gp) {
    char nm[96];
    Il2CppObject *go = UAlive(gp) ? CallObj0(H.mCompGameObject, gp) : nullptr, *pose = go ? RefAt(gp, SGR.pose) : nullptr;
    if (!UAlive(pose)) return false;
    ObjNameHash(go, nm, sizeof(nm));
    if (strncmp(nm, "sosigGrabPoint", 14)) return false;
    ObjNameHash(pose, nm, sizeof(nm));
    return !strstr(nm, "Thick") && !strstr(nm, "Thin") && !strstr(nm, "Small");
}
static bool SosigGripKeep(Il2CppObject* gp, const char* from) {
    if (!NurseryReady()) return false;
    Il2CppObject* go = CoopClone(CallObj0(H.mCompGameObject, gp), CallObj0(U.mGoGetTransform, g_nursery));
    if (!SosigGripOf(go)) return false;
    SGR.made = go;
    if (LogMore(SGR.logs, 10)) LOG("your hand on a friend: as on a Sosig, its grab point is %s (133)", from);
    return true;
}
// So its body is loaded for that, as the game would for a Sosig (SosigProfile.sosigBody, an item like any other); nothing is made
static bool SosigGripLoad() {
    static size_t offBody = 0;
    static bool tried = false;
    if (tried || !S.profileType || !R.mRefGet || !H.mFindAll || !PieceOn("SOSIGEARLY_OFF")) return false;
    void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(S.profileType, H.mFindAll);
    const double t0 = NowSec();
    int asked = 0;
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && asked < 3; i++) {
        Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, i), *def = nullptr;
        if (!Alive(p)) continue;
        if (!offBody && !(offBody = FieldOff(il2cpp_object_get_class(p), "sosigBody"))) return false;
        alignas(16) uint8_t ref[64] = {};
        const std::string id = RefOf(p, offBody);
        if (id.empty() || !MakeRef(id, ref) || !((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))(ref, &def, R.mRefGet) || !Alive(def)) continue;
        tried = true, asked++;
        Il2CppObject* go = ItemPrefab(def);
        void* gps = UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
        for (uint32_t k = 0, m = gps ? il2cpp_array_length(gps) : 0; k < m && k < 12; k++)
            if (Il2CppObject* gp = (Il2CppObject*)ArrayAt(gps, k); SosigGripFits(gp) && SosigGripKeep(gp, "of a Sosig loaded for it")) {
                LOG("...loading it took %.0f ms (133)", (NowSec() - t0) * 1000);
                return true;
            }
    }
    return false;
}
static void SosigGripFind(double now) {  // a look at one Sosig now and then until there's one; what's loaded once in each level
    if (!SosigGripOn() || now - SGR.at < 1.0) return;
    SGR.at = now;
    if (!SGR.tried) {
        SGR.tried = true;
        if (Il2CppClass* G_ = FindClass("Footlong", "GrabPoint")) SGR.pose = FieldOff(G_, "mainPose");
        if (!SGR.pose) LOG("your hand on a friend: no hand shape to be found, it stays as it closed (133)");
    }
    if (!SGR.pose || SosigGripOf(SGR.made)) return;
    SGR.made = nullptr;
    int looked = 0;
    for (auto& e : g_enemies) {
        if (!Alive(e.sosig) || ++looked > 3) continue;
        Il2CppObject *body = SosigBodyOf(e.sosig), *link = body ? BodyLink(body, 1) : nullptr, *go = UAlive(link) ? CallObj0(H.mCompGameObject, link) : nullptr;
        void* arr = UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 8; i++)
            if (Il2CppObject* gp = (Il2CppObject*)ArrayAt(arr, i); SosigGripFits(gp) && SosigGripKeep(gp, "a Sosig's here")) return;
    }
    if (SGR.level != g_netLevel) return void((SGR.since = now, SGR.level = g_netLevel));
    if (SGR.since <= 0 || now - SGR.since < 3 || !H.mFindAll) return;
    SGR.since = 0;  // once
    void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(GG.type, H.mFindAll);
    const uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++)
        if (Il2CppObject* gp = (Il2CppObject*)ArrayAt(arr, i); SosigGripFits(gp) && SosigGripKeep(gp, "one the game has loaded")) return;
    if (SosigGripLoad()) return;
    if (LogMore(SGR.logs, 10)) LOG("your hand on a friend: no Sosig's grab point among the %u loaded here (133)", n);
}
static bool SosigGripHold(int h, Il2CppObject* ih, Il2CppObject* bone) {  // every frame of a hold
    if (!SosigGripOn() || !SGR.pose || !UAlive(ih) || !Alive(bone)) return false;
    Il2CppObject* gp = SosigGripOf(SGR.on[h]);
    if (!gp) {
        if (!SosigGripOf(SGR.made)) return false;
        SGR.on[h] = CoopClone(SGR.made, CallObj0(U.mGoGetTransform, g_nursery));
        if (!(gp = SosigGripOf(SGR.on[h]))) return false;
        HangOn(SGR.on[h], bone, -1);
        const float r = 0.70710678f;  // its line along the part, as in a Sosig
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(CallObj0(U.mGoGetTransform, SGR.on[h]), {-r, 0, 0, r}, H.mSetLocalRot);
    }
    PartnerPose(ih, gp, nullptr);
    return true;
}
static void SosigGripEnd(int h, Il2CppObject* ih) {
    Il2CppObject* go = SGR.on[h];
    if (!go) return;
    if (UAlive(go)) {
        if (Il2CppObject* gp = GetComponent(go, GG.type); UAlive(gp) && UAlive(ih)) PartnerPose(ih, nullptr, gp);
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(go, H.mDestroyImmediate);
    }
    SGR.on[h] = nullptr;
}
