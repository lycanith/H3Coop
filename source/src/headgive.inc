// A friend's drawn head gives a little when it's hit, shot, held or leaned on, as a Sosig's does, and comes back
static void HeadGiveFrame(double now) {
    static double was = 0;
    const float dt = (float)fmin(0.1, now - was);
    was = now;
    EachFriend([&] {
        HeadGive& g = g_headGive[g_who];
        Vec3 push = {};
        PER_FRIEND(uint32_t, on, 0);  // what touched it in the last picture: bit 0, 1 your hands, 2, 3 what's in them
        uint32_t is = 0;
        if (TouchOn() && PvpSeen() && UAlive(g_netPlayer)) {
            const Vec3 head = GetPos(g_dog.skelBones[kPvHead]);
            const float skin = kPwSkin * (g_dog.scale > 0.01f ? g_dog.scale : 1.f);
            for (int h = 0; h < 2; h++) {
                Il2CppObject *ih = HandOf(g_netPlayer, h), *hc = UAlive(ih) && NU.offHandCol ? RefAt(ih, NU.offHandCol) : nullptr;
                if (!UAlive(hc) || !TCH.mWant) continue;
                const Vec3 want = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(TCH.mWant))(hc, TCH.mWant);
                if (Len2(Minus(want, head)) > 0.8f * 0.8f) continue;
                if (g_touch[h].on && g_touch[h].who == g_who && g_touch[h].part == kPvHead) {  // held: it follows your hand a little
                    Il2CppObject* rb = RefAt(hc, NU.offHandBody);
                    if (UAlive(rb)) push = VAdd(push, Minus(want, RbVec(H.mRbGetPos, rb)), 0.4f);
                    continue;
                }
                const Vec3 mid = PvpAxis(kPvHead, want), to = Minus(mid, want);
                const float d = sqrtf(Len2(to)), deep = skin + 0.03f - d;
                if (!InHand(h) && deep > 0 && d > 0.01f) push = VAdd(push, to, 0.5f * deep / d), is |= 1u << h;
                NetItem* n = InHand(h);
                Il2CppObject* rb = n && MM.mTrigger && UAlive(n->key) ? VrbBody(n->key) : nullptr;
                if (!UAlive(rb) || !H.mRbGetLin) continue;
                bool touches = false;
                for (GcHandle c : PvpAllOf(*n, now)) {
                    Il2CppObject* col = il2cpp_gchandle_get_target(c);
                    if (touches || !UAlive(col)) continue;
                    const Vec3 p = PvClosest(col, mid);
                    touches = Len2(Minus(p, PvpAxis(kPvHead, p))) < (skin + 0.03f) * (skin + 0.03f);
                }
                if (!touches) continue;
                is |= 4u << h;
                const Vec3 v = RbVec(H.mRbGetLin, rb);
                if (const float s = sqrtf(Len2(v)); !(on & 4u << h) && s > 0.3f) HeadKick(v, fminf(1.2f, 0.25f * s));
            }
        }
        on = is;
        static const bool off = TEST_SWITCH("HEADGIVE_OFF");
        if (!off) HeadGiveStep(g, push, dt);
    });
}
