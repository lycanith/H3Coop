// venture_probe.c: libjuice as the mod has it, run inside Venture itself, without the game and without a headset
#include <juice/juice.h>
#include <android/log.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static void P(const char* f, ...) {
    char b[400];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof b, f, a);
    va_end(a);
    __android_log_print(ANDROID_LOG_INFO, "PROBE", "%s", b);
}
static int bad = 0;
static void Check(int ok, const char* what) { P("%s %s", ok ? "ok  " : "FAIL", what), bad += !ok; }
static double Now() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}
// Two homes that let nothing in: whoever isn't the detour may send only to its front door (linked with --wrap=sendto)
enum { kDoor = 40100, kRelays = 40101, kRelayEnd = 40120 };
static int g_shut = 0, g_stopped = 0;
static int Port(const struct sockaddr_storage* a) { return ntohs(a->ss_family == AF_INET6 ? ((const struct sockaddr_in6*)a)->sin6_port : ((const struct sockaddr_in*)a)->sin_port); }
ssize_t __real_sendto(int fd, const void* d, size_t n, int fl, const struct sockaddr* to, socklen_t len);
ssize_t __wrap_sendto(int fd, const void* d, size_t n, int fl, const struct sockaddr* to, socklen_t len) {
    struct sockaddr_storage me, it;
    socklen_t ml = sizeof me;
    if (g_shut && to && len <= sizeof it && !getsockname(fd, (struct sockaddr*)&me, &ml)) {
        memcpy(&it, to, len);
        if (Port(&me) < kDoor || Port(&me) > kRelayEnd)
            if (Port(&it) != kDoor) return __atomic_add_fetch(&g_stopped, 1, __ATOMIC_RELAXED), (ssize_t)n;
    }
    return __real_sendto(fd, d, n, fl, to, len);
}
struct Side { int state, gathered, got, wrong; };
static void OnState(juice_agent_t* a, juice_state_t s, void* p) { __atomic_store_n(&((struct Side*)p)->state, (int)s, __ATOMIC_RELEASE); }
static void OnGathered(juice_agent_t* a, void* p) { __atomic_store_n(&((struct Side*)p)->gathered, 1, __ATOMIC_RELEASE); }
static void OnRecv(juice_agent_t* a, const char* d, size_t n, void* p) {
    struct Side* s = (struct Side*)p;
    if (n != 1200 || (unsigned char)d[0] != 0xC3 || d[1199] != 7) s->wrong++;
    else s->got++;
}
static int Up(struct Side* s) { int v = __atomic_load_n(&s->state, __ATOMIC_ACQUIRE); return v == JUICE_STATE_CONNECTED || v == JUICE_STATE_COMPLETED; }
static int Ways(const char* sdp, const char* kind) {
    int n = 0;
    for (const char* p = sdp; (p = strstr(p, " typ ")); p += 5) n += !strncmp(p + 5, kind, strlen(kind));
    return n;
}
// only: leave nothing of this kind in what the other side is told ("" all, "relay": so only the detour can work)
static void Two(const char* name, const char* only, int turnPort) {
    struct Side s[2];
    juice_agent_t* a[2];
    char sdp[JUICE_MAX_SDP_STRING_LEN], cut[JUICE_MAX_SDP_STRING_LEN], what[200];
    memset(s, 0, sizeof s);
    juice_turn_server_t t;
    memset(&t, 0, sizeof t);
    t.host = "127.0.0.1", t.username = "probe", t.password = "probe", t.port = (uint16_t)turnPort;
    int ok = 1;
    for (int i = 0; i < 2; i++) {
        juice_config_t c;
        memset(&c, 0, sizeof c);
        c.concurrency_mode = JUICE_CONCURRENCY_MODE_POLL;
        if (turnPort) c.turn_servers = &t, c.turn_servers_count = 1;
        else c.stun_server_host = "stun.cloudflare.com", c.stun_server_port = 3478;
        c.cb_state_changed = OnState, c.cb_gathering_done = OnGathered, c.cb_recv = OnRecv, c.user_ptr = &s[i];
        a[i] = juice_create(&c);
        ok = ok && a[i];
    }
    ok = ok && !juice_gather_candidates(a[0]);
    snprintf(what, sizeof what, "%s: a connection can be opened", name), Check(ok, what);
    double b = Now();
    for (int i = 0; ok && i < 2; i++) {  // as in the game: the joiner first, then the host, who knows the joiner's ways by then
        if (i) ok = !juice_gather_candidates(a[1]);
        while (!__atomic_load_n(&s[i].gathered, __ATOMIC_ACQUIRE) && Now() - b < 8) usleep(5000);
        juice_get_local_description(a[i], sdp, sizeof sdp);
        P("     %s: side %d has %d ways at home, %d from outside, %d by the detour", name, i, Ways(sdp, "host"), Ways(sdp, "srflx"), Ways(sdp, "relay"));
        snprintf(what, sizeof what, "%s: side %d knows how to be reached", name, i), Check(Ways(sdp, turnPort ? "relay" : "srflx") > 0, what);
        cut[0] = 0;
        for (char *save, *l = strtok_r(sdp, "\r\n", &save); l; l = strtok_r(NULL, "\r\n", &save))
            if (!*only || !strstr(l, " typ ") || strstr(l, only)) strcat(cut, l), strcat(cut, "\r\n");
        juice_set_remote_description(a[!i], cut);
        juice_set_remote_gathering_done(a[!i]);
    }
    while (ok && !(Up(&s[0]) && Up(&s[1])) && Now() - b < 12) usleep(5000);
    snprintf(what, sizeof what, "%s: connected after %.1f s", name, Now() - b), Check(Up(&s[0]) && Up(&s[1]), what);
    char m[1200], l[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = "", r[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = "";
    memset(m, 7, sizeof m), m[0] = (char)0xC3;
    for (int k = 0; k < 300 && Up(&s[0]) && Up(&s[1]); k++) juice_send(a[0], m, sizeof m), juice_send(a[1], m, sizeof m), usleep(3000);
    usleep(200000);
    snprintf(what, sizeof what, "%s: 300 packets each way: %d and %d came, %d damaged", name, s[0].got, s[1].got, s[0].wrong + s[1].wrong);
    Check(s[0].got > 290 && s[1].got > 290 && !(s[0].wrong + s[1].wrong), what);
    int det = 0;
    for (int i = 0; i < 2 && ok; i++) {
        juice_get_selected_candidates(a[i], l, sizeof l, r, sizeof r);
        const char *x = strstr(l, " typ "), *y = strstr(r, " typ ");
        P("     %s: side %d talks from its %.5s to the other one's %.5s", name, i, x ? x + 5 : "?", y ? y + 5 : "?");
        det += strstr(l, "typ relay") || strstr(r, "typ relay");
    }
    if (turnPort) snprintf(what, sizeof what, "%s: really by the detour (%d packets stopped at the shut doors)", name, g_stopped), Check(det > 0 && g_stopped > 0, what);
    for (int i = 0; i < 2; i++)
        if (a[i]) juice_destroy(a[i]);
}
int vtest_main(void) {
    juice_set_log_level(JUICE_LOG_LEVEL_NONE);  // it would print addresses
    char x[16];
    Check(getrandom(x, 16, 0) == 16, "random numbers from the system");
    Two("directly", "", 0);
    Two("again", "", 0);
    juice_server_credentials_t who;
    memset(&who, 0, sizeof who);
    who.username = "probe", who.password = "probe";
    juice_server_config_t c;
    memset(&c, 0, sizeof c);
    c.credentials = &who, c.credentials_count = 1, c.max_allocations = 8, c.bind_address = "127.0.0.1", c.external_address = "127.0.0.1", c.realm = "probe";
    c.port = kDoor, c.relay_port_range_begin = kRelays, c.relay_port_range_end = kRelayEnd;
    juice_server_t* server = juice_server_create(&c);
    Check(server != NULL, "a detour of our own, on this PC");
    if (server) g_shut = 1, Two("detour", "relay", juice_server_get_port(server)), juice_server_destroy(server);
    P("%s, %d wrong", bad ? "NOT ALL RIGHT" : "all right", bad);
    return bad;
}
