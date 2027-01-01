// handles.inc: what the mod keeps of the game's objects, and that it lets go of each only once
// Signal 11 right after the level was built, no line of the mod in the stack
static struct {
    GcHandle (*make)(Il2CppObject*, bool) = nullptr;
    void (*drop)(GcHandle) = nullptr;
    Il2CppObject* (*get)(GcHandle) = nullptr;
} g_realHandles;
struct KeptHandle { std::atomic<uint32_t> turn{0}; Il2CppObject* o = nullptr; GcHandle real = 0; };  // turn: odd while it's in use
static const uint32_t kHandlePage = 4096, kHandlePages = 256;
static KeptHandle* g_handlePage[kHandlePages];
static std::vector<uint32_t> g_handleFree;
static uint32_t g_handlesUsed = 0, g_handlesLive = 0, g_handlesTwice = 0, g_handlesLate = 0;
static pthread_mutex_t g_handleLock = PTHREAD_MUTEX_INITIALIZER;
static const uint64_t kHandleMark = 0xA7ull << 56;
static KeptHandle* HandleSlot(GcHandle h, uint32_t* turn) {
    if ((uint64_t)h >> 56 != 0xA7) return nullptr;
    const uint32_t i = (uint32_t)h;
    *turn = (uint32_t)((uint64_t)h >> 32) & 0xffffff;
    KeptHandle* page = i < kHandlePage * kHandlePages ? g_handlePage[i / kHandlePage] : nullptr;
    return page ? &page[i % kHandlePage] : nullptr;
}
static void HandleBad(const char* what, uint32_t& count, void* from) {
    Dl_info di;
    const uintptr_t at = dladdr(from, &di) && di.dli_fbase ? (uintptr_t)from - (uintptr_t)di.dli_fbase : (uintptr_t)from;
    if (++count <= 20) LOG("181: a handle %s, by the mod+0x%lx: left alone (%u so far)", what, (unsigned long)at, count);
}
static __attribute__((noinline)) GcHandle HandleMake(Il2CppObject* o, bool pinned) {
    const GcHandle real = g_realHandles.make(o, pinned);
    if (!o || !real) return real;
    pthread_mutex_lock(&g_handleLock);
    uint32_t i = ~0u;
    if (!g_handleFree.empty()) i = g_handleFree.back(), g_handleFree.pop_back();
    else if (g_handlesUsed < kHandlePage * kHandlePages) {
        i = g_handlesUsed++;
        if (!g_handlePage[i / kHandlePage]) g_handlePage[i / kHandlePage] = new KeptHandle[kHandlePage];
    }
    if (i == ~0u) return pthread_mutex_unlock(&g_handleLock), real;  // a million at once: the game's own number
    KeptHandle& k = g_handlePage[i / kHandlePage][i % kHandlePage];
    k.o = o, k.real = real;
    const uint32_t turn = k.turn.load() + 1;
    k.turn.store(turn);
    g_handlesLive++;
    pthread_mutex_unlock(&g_handleLock);
    return (GcHandle)(kHandleMark | (uint64_t)(turn & 0xffffff) << 32 | i);
}
static __attribute__((noinline)) void HandleDrop(GcHandle h) {
    uint32_t turn = 0;
    KeptHandle* k = HandleSlot(h, &turn);
    if (!k) {
        if (h) g_realHandles.drop(h);
        return;
    }
    pthread_mutex_lock(&g_handleLock);
    const bool live = (k->turn.load() & 0xffffff) == turn && (turn & 1);
    const GcHandle real = live ? k->real : 0;
    if (live) {
        k->turn.store(k->turn.load() + 1), k->o = nullptr, k->real = 0;
        g_handleFree.push_back((uint32_t)h), g_handlesLive--;
    }
    pthread_mutex_unlock(&g_handleLock);
    if (live) g_realHandles.drop(real);
    else HandleBad("was let go of twice", g_handlesTwice, __builtin_return_address(0));
}
static __attribute__((noinline)) Il2CppObject* HandleGet(GcHandle h) {
    uint32_t turn = 0;
    KeptHandle* k = HandleSlot(h, &turn);
    if (!k) return h ? g_realHandles.get(h) : nullptr;
    if ((k->turn.load(std::memory_order_acquire) & 0xffffff) == turn) return k->o;
    HandleBad("that was let go of was asked", g_handlesLate, __builtin_return_address(0));
    return nullptr;
}
static void HandlesGuard() {  // once the game's functions are known
    if (TEST_SWITCH("HANDLEGUARD_OFF") || !il2cpp_gchandle_new || !il2cpp_gchandle_free || !il2cpp_gchandle_get_target || il2cpp_gchandle_new == HandleMake) return;
    g_realHandles.make = il2cpp_gchandle_new, g_realHandles.drop = il2cpp_gchandle_free, g_realHandles.get = il2cpp_gchandle_get_target;
    il2cpp_gchandle_new = HandleMake, il2cpp_gchandle_free = HandleDrop, il2cpp_gchandle_get_target = HandleGet;
}
