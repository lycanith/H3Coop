// ==== Sec chips ====
// The boxes that power lasers and alarms (SecurityNode), each with a chip to pull or shoot out
// The chip itself is an item like any other: taking it shares it, and the other game's own goes (FindTwin)

enum { NF_OFF = 1, NF_TAKEN = 2 };

static bool& NodePower(Il2CppObject* node) { return *(bool*)((char*)node + W.offPowered); }
static Il2CppObject* ChipOf(const WorldThing& t) {  // its Interactable, if it's still there
    Il2CppObject* in = t.chip ? il2cpp_gchandle_get_target(t.chip) : nullptr;
    return UAlive(in) ? in : nullptr;
}
static Il2CppObject* ChipVrb(Il2CppObject* in) {
    Il2CppObject* go = in && NA.vrbType ? CallObj0(H.mCompGameObject, in) : nullptr;
    Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
    return UAlive(v) ? v : nullptr;
}
// The chip the box made for itself (CreateFuse: an item, put directly under the box)
static void FindChip(WorldThing& t, Il2CppObject* node) {
    if (t.chip || !NA.interactableType || !H.mGetParent || !H.mGetComponentsInternal) return;
    Il2CppObject *go = CallObj0(H.mCompGameObject, node), *tr = CallObj0(H.mCompTransform, node);
    void* arr = UAlive(go) ? GetComponentsDeep(go, NA.interactableType) : nullptr;
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
        Il2CppObject* in = (Il2CppObject*)ArrayAt(arr, i);
        Il2CppObject* v = UAlive(in) ? ChipVrb(in) : nullptr;
        Il2CppObject* at = v ? CallObj0(H.mCompTransform, v) : nullptr;
        if (!Alive(at) || CallObj0(H.mGetParent, at) != tr) continue;
        t.chip = il2cpp_gchandle_new(in, false);
        t.chipAt = GetPos(at);
        return;
    }
}
static uint8_t NodeFlags(const WorldThing& t, Il2CppObject* node) {
    if (NodePower(node)) return 0;
    if (t.flags & NF_OFF) return t.flags;  // how it came out doesn't change any more
    Il2CppObject* v = ChipVrb(ChipOf(t));
    return t.chip && (!v || NetByKey(KeyVrb(v))) ? NF_OFF | NF_TAKEN : NF_OFF;
}
// Shot out, and somebody has picked it up since: for who comes in later it's one that was taken
static void ChipLater(WorldThing& t) {
    Il2CppObject* v = t.kind == WK_NODE && (t.flags & NF_OFF) ? ChipVrb(ChipOf(t)) : nullptr;
    if (v && NetByKey(KeyVrb(v))) t.flags |= NF_TAKEN;
}
static void SetNodePower(Il2CppObject* node, bool on) {
    void* a[1] = {&on};
    SafeInvoke(W.mSetPower, node, a, on ? "giving a Sec box power" : "cutting a Sec box's power");
}

static void ApplyNode(WorldThing& t, Il2CppObject* node, uint8_t to) {
    if (!(to & NF_OFF)) {
        if (!NodePower(node)) SetNodePower(node, true);
        t.flags = 0;
        return;
    }
    if (NodePower(node)) {
        FindChip(t, node);
        Il2CppObject *in = ChipOf(t), *v = ChipVrb(in);
        if (!(to & NF_TAKEN) && v && W.mRemoveFuse && !NetByKey(KeyVrb(v))) {
            static const uint64_t none[64] = {};  // Nullable<HitSummary>: no hit
            void* a[3] = {nullptr, (void*)none, in};
            SafeInvoke(W.mRemoveFuse, node, a, "a Sec chip falling out");
        }
        if (NodePower(node)) SetNodePower(node, false);
        LOG("your friend %s a Sec chip at (%.1f, %.1f, %.1f): its box is off here too", to & NF_TAKEN ? "pulled out" : "shot out",
            t.pos.x, t.pos.y, t.pos.z);
    }
    t.flags = to & (NF_OFF | NF_TAKEN);
    t.chipGoes = (to & NF_TAKEN) && NA.ok ? NowSec() + 2.0 : 0;
}

static float ChipOut(const WorldThing& t, Il2CppObject* vrb) {  // how far it is from where it sits
    Vec3 p = GetPos(CallObj0(H.mCompTransform, vrb));
    float x = p.x - t.chipAt.x, y = p.y - t.chipAt.y, z = p.z - t.chipAt.z;
    return sqrtf(x * x + y * y + z * z);
}
static void NodesFrame(double now) {
    static double last = 0;
    if (!W.nodeOk || now - last < 0.1) return;
    last = now;
    for (auto& t : g_things) {
        if (t.kind != WK_NODE || !t.chip) continue;
        Il2CppObject *node = il2cpp_gchandle_get_target(t.h), *in = Alive(node) ? ChipOf(t) : nullptr, *v = ChipVrb(in);
        if (!v) continue;
        NetItem* n = NetByKey(KeyVrb(v));
        if (NodePower(node) && n && !n->mine && ChipOut(t, v) > *(float*)((char*)node + W.offPullDist) + 0.05f) {
            ApplyNode(t, node, NF_OFF | NF_TAKEN);
            t.chipGoes = 0;  // it's theirs: the very one
            if (GroupSession()) SendThing(t);
        }
        if (!t.chipGoes || now < t.chipGoes) continue;
        t.chipGoes = 0;
        bool held = NA.mIsHeld && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mIsHeld))(in, NA.mIsHeld);
        if (n || held || ChipOut(t, v) > 0.05f) continue;
        LOG("a Sec chip your friend took still sat in its box here: gone");
        DestroyLater(CallObj0(H.mCompGameObject, v));
    }
}
