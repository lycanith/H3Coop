// headradio.inc: the radio at the right side of your head
// An empty hand, either one, at your right ear: a short buzz says it's there
struct HeadHand {
    bool in = false, felt = false, talks = false;
    bool trig = true;                   // as last seen (true: a closed hand has to open first)
    double since = 0, outAt = -1e9;
};
static const Vec3 kHrAt = {0.11f, -0.02f, -0.05f};       // seen from between your eyes: right, up, forward (m)
static const float kHrIn = 0.13f, kHrOut = 0.17f;        // m around it: in, and out again (a shoulder's holster is 22 away)
static const double kHrRest = 0.05, kHrAgain = 0.3;      // s: a hand on its way to your back isn't meant; not twice for one visit

// at: the palm, seen from the head
static bool HeadHandStep(HeadHand& h, Vec3 at, bool trig, bool grip, bool busy, double now) {
    const float d = sqrtf(Dist2(at, kHrAt));
    const bool was = h.in, press = trig && !h.trig;
    h.trig = trig;
    h.in = !busy && d < (was ? kHrOut : kHrIn);  // no number at all: not in
    if (h.in && !was) h.since = now, h.felt = now - h.outAt < kHrAgain;
    if (!h.in && was) h.outAt = now;
    if (h.talks) h.talks = trig && !busy;
    else h.talks = press && h.in && !grip;
    if (!h.in || h.felt || (now - h.since < kHrRest && !h.talks)) return false;
    return h.felt = true;
}

static struct {
    bool tried = false, ok = false;
    size_t hover = 0, holds = 0, stores = 0, input = 0, down[2] = {}, state[2] = {};
    const MethodInfo *grip = nullptr, *trig = nullptr, *buzz = nullptr;
    HeadHand hand[2];
    Il2CppObject* quiet[2] = {};        // this hand's trigger is the radio's just now (only compared)
    int kept = 0;
} HR;
static void (*orig_HandUpdate)(Il2CppObject*, const MethodInfo*) = nullptr;
static void hk_HandUpdate(Il2CppObject* self, const MethodInfo* mi) {
    for (int h = 0; h < 2 && self; h++) {
        if (HR.quiet[h] != self) continue;
        Il2CppObject* in = RefAt(self, HR.input);  // no Unity object
        if (!in) continue;
        bool &down = *(bool*)((char*)in + HR.down[h]), &state = *(bool*)((char*)in + HR.state[h]);
        HR.kept += down, down = state = false;
    }
    if (orig_HandUpdate) orig_HandUpdate(self, mi);
}
static bool HeadRadioFind() {
    if (HR.tried) return HR.ok;
    if (!G.mGetInteractionHand || !U.mPlayerHead) return false;  // too early: ask again
    HR.tried = true;
    Il2CppClass *IH = FindClass("Footlong", "InteractionHand"), *CI = NestedIn("Footlong", "Input", "ConsumableInput");
    if (IH) {
        HR.hover = FieldOff(IH, "hoverPos"), HR.holds = FieldOff(IH, "<HoldingInteractable>k__BackingField"), HR.stores = FieldOff(IH, "<HoldingStorable>k__BackingField");
        HR.grip = FindMethod(IH, "get_GripInput", 0), HR.trig = FindMethod(IH, "get_TriggerInputRaw", 0), HR.buzz = FindMethod(IH, "PlayHapticBuzz", 2);
    }
    HR.ok = HR.hover && HR.holds && HR.stores && HR.grip && HR.trig;
    if (HR.ok && CI && !TEST_SWITCH("HEADRADIOGRAB_OFF")) {
        HR.input = FieldOff(IH, "triggerInput");
        HR.down[0] = FieldOff(CI, "buttonDownL"), HR.down[1] = FieldOff(CI, "buttonDownR"), HR.state[0] = FieldOff(CI, "buttonStateL"), HR.state[1] = FieldOff(CI, "buttonStateR");
        const MethodInfo* m = FindMethod(IH, "Update", 0);
        if (m && MethodPtr(m) && HR.input && HR.down[0] && HR.down[1] && HR.state[0] && HR.state[1]) SwapMethodPtr(m, (void*)hk_HandUpdate, (void**)&orig_HandUpdate);
    }
    LOG("voice chat: the radio at the right side of your head: %s%s", HR.ok ? "available" : "missing", !HR.ok ? "" : orig_HandUpdate ? "; your hat stays on" : "; the trigger takes your hat too");
    return HR.ok;
}
static void HeadRadioFrame(Il2CppObject* player, double now) {  // before VoiceFrame
    static const bool off = TEST_SWITCH("HEADRADIO_OFF");
    g_vo.head = false, HR.quiet[0] = HR.quiet[1] = nullptr;
    const bool on = !off && !VoiceOff() && g_cfg.mode != Config::OFF && AnyLive() && UAlive(player) && HeadRadioFind();
    Il2CppObject* head = on ? CallObj0(U.mPlayerHead, player) : nullptr;
    if (!UAlive(head)) return void(HR.hand[0] = HR.hand[1] = HeadHand());
    const Pose eyes = ReadPose(head);
    for (int h = 0; h < 2; h++) {
        HeadHand& t = HR.hand[h];
        Il2CppObject *ih = HandOf(player, h), *palm = UAlive(ih) ? RefAt(ih, HR.hover) : nullptr;
        if (!UAlive(palm)) {
            t = HeadHand();
            continue;
        }
        const Vec3 p = GetPos(palm);
        const Pose at = PoseRel(eyes, {p.x, p.y, p.z, 0, 0, 0, 1});
        const bool busy = UAlive(RefAt(ih, HR.holds)) || UAlive(RefAt(ih, HR.stores)) || PartnerHolding(h), trigWas = t.trig;
        const float far = sqrtf(Dist2({at.px, at.py, at.pz}, kHrAt));
        bool trig = false, grip = false;
        if (t.talks || t.in || far < 0.4f) trig = BoxedBool(SafeInvoke(HR.trig, ih, nullptr, "reading the trigger")), grip = BoxedBool(SafeInvoke(HR.grip, ih, nullptr, "reading the grip"));
        else trig = true;  // too far away to ask; whoever comes with a closed hand has to open it first
        const bool talked = t.talks, buzz = HeadHandStep(t, {at.px, at.py, at.pz}, trig, grip, busy, now);
        if (buzz && HR.buzz) {
            float strong = 0.3f, secs = 0.04f;
            void* a[2] = {&strong, &secs};
            g_buzzMine = true;
            SafeCall(HR.buzz, ih, a, "your hand is at your radio");
            g_buzzMine = false;
        }
        static int logs = 0;
        if (t.talks && !talked && LogMore(logs, 20)) LOG("your %s hand holds the radio at your head, %.0f cm from its middle (157)", h ? "right" : "left", far * 100);
        static int misses = 0;
        if (trig && !trigWas && !busy && !t.in && far < 0.3f && LogMore(misses, 20))
            LOG("trigger pulled %.0f cm from the radio at your head: %.0f right, %.0f up, %.0f forward of your eyes (157)", far * 100, at.px * 100, at.py * 100, at.pz * 100);
        if (t.in) HR.quiet[h] = ih;
        g_vo.head |= t.talks;
    }
}
