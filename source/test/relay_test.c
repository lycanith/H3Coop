// A seat that is by the detour only never sends anything from its own address to * the other side
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <juice/juice.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>

enum { TURN = 47100 };
static int SEAT = 47001, SLY = 47002; /* other ones for each meeting: the TURN server remembers the last ones */
static int g_seatTurn, g_seatOther, g_slyToSeat, g_fails; /* packets: seat to TURN, seat to anywhere else, the other one directly to the seat */
static int PortOf(const struct sockaddr* a) { return ntohs(a->sa_family == AF_INET6 ? ((const struct sockaddr_in6*)a)->sin6_port : ((const struct sockaddr_in*)a)->sin_port); }
ssize_t sendto(int fd, const void* d, size_t n, int fl, const struct sockaddr* to, socklen_t len) {
    struct sockaddr_storage me;
    socklen_t ml = sizeof me;
    if (to && !getsockname(fd, (struct sockaddr*)&me, &ml)) {
        int from = PortOf((struct sockaddr*)&me), dst = PortOf(to);
        if (from == SEAT) __atomic_add_fetch(dst == TURN ? &g_seatTurn : &g_seatOther, 1, __ATOMIC_RELAXED);
        if (from == SLY && dst == SEAT) __atomic_add_fetch(&g_slyToSeat, 1, __ATOMIC_RELAXED);
    }
    return syscall(SYS_sendto, fd, d, n, fl, to, len);
}
static void Check(int ok, const char* what) { printf("  %-100s %s\n", what, ok ? "OK" : "FAIL"); g_fails += !ok; }

struct Side { juice_agent_t* a; volatile int state, gathered, got; char sdp[JUICE_MAX_SDP_STRING_LEN]; };
static void OnState(juice_agent_t* a, juice_state_t s, void* p) { ((struct Side*)p)->state = s; }
static void OnGathered(juice_agent_t* a, void* p) { ((struct Side*)p)->gathered = 1; }
static void OnRecv(juice_agent_t* a, const char* d, size_t n, void* p) { ((struct Side*)p)->got += n == 500 && d[0] == 'x'; }
static void Make(struct Side* s, int port, int only, int turn) {
    memset(s, 0, sizeof *s);
    juice_config_t c = {0};
    juice_turn_server_t t = {"127.0.0.1", "u", "p", TURN};
    c.concurrency_mode = JUICE_CONCURRENCY_MODE_POLL;
    if (turn) c.turn_servers = &t, c.turn_servers_count = 1;
    c.local_port_range_begin = c.local_port_range_end = port;
    c.cb_state_changed = OnState, c.cb_gathering_done = OnGathered, c.cb_recv = OnRecv, c.user_ptr = s;
    c.relay_only = only && !getenv("DETOUR_OFF");
    s->a = juice_create(&c);
}
static void Gather(struct Side* s) {
    juice_gather_candidates(s->a);
    for (int i = 0; i < 800 && !s->gathered; i++) usleep(10000);
    juice_get_local_description(s->a, s->sdp, sizeof s->sdp);
}
static void MyAddress(char* out) { /* this PC's own, as a real player's: not 127.0.0.1 */
    struct ifaddrs *l, *i;
    strcpy(out, "127.0.0.1");
    if (getifaddrs(&l)) return;
    for (i = l; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && strcmp(i->ifa_name, "lo")) { inet_ntop(AF_INET, &((struct sockaddr_in*)i->ifa_addr)->sin_addr, out, 64); break; }
    freeifaddrs(l);
}
/* The seat (detour only) and the other one. first: who speaks first, as the joiner does */
static int Meet(struct Side* seat, struct Side* sly, int seatFirst, int slyOnly, int turn) {
    char mine[64], told[JUICE_MAX_SDP_STRING_LEN + 200];
    SEAT += 2, SLY += 2;
    g_seatTurn = g_seatOther = g_slyToSeat = 0;
    Make(seat, SEAT, 1, turn), Make(sly, SLY, slyOnly, turn);
    struct Side *one = seatFirst ? seat : sly, *two = seatFirst ? sly : seat;
    Gather(one);
    for (int k = 0; k < 2; k++) {
        struct Side *from = k ? two : one, *to = k ? one : two;
        if (k) Gather(two);
        if (from == seat && !slyOnly) { /* it has found out where the seat really is */
            char* end = strstr(seat->sdp, "a=end-of-candidates");
            int n = end ? (int)(end - seat->sdp) : (int)strlen(seat->sdp);
            MyAddress(mine);
            snprintf(told, sizeof told, "%.*sa=candidate:9 1 UDP 2122317823 %s %d typ host\r\n%s", n, seat->sdp, mine, SEAT, end ? end : "");
        } else snprintf(told, sizeof told, "%s", from->sdp);
        juice_set_remote_description(to->a, told);
        juice_set_remote_gathering_done(to->a);
    }
    int up = 0;
    for (int i = 0; i < 800 && !up; i++) usleep(10000), up = (seat->state == JUICE_STATE_CONNECTED || seat->state == JUICE_STATE_COMPLETED) && (sly->state == JUICE_STATE_CONNECTED || sly->state == JUICE_STATE_COMPLETED);
    char p[500];
    memset(p, 'x', sizeof p);
    for (int i = 0; up && i < 300; i++) juice_send(seat->a, p, sizeof p), juice_send(sly->a, p, sizeof p), usleep(20000); /* 6 s: also what's sent every 5 s to keep the way open */
    usleep(300000);
    return up;
}
static void End(struct Side* a, struct Side* b) { juice_destroy(a->a), juice_destroy(b->a); }

int main(int argc, char** argv) {
    const int only = argc > 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    juice_set_log_level(JUICE_LOG_LEVEL_NONE);
    juice_server_credentials_t c = {"u", "p", 20};
    juice_server_config_t s = {.credentials = &c, .credentials_count = 1, .max_allocations = 20, .max_peers = 20, .port = only ? atoi(argv[2]) : TURN,
                               .relay_port_range_begin = only ? 40000 + atoi(argv[2]) % 1000 * 20 : 47200, .relay_port_range_end = only ? 40399 + atoi(argv[2]) % 1000 * 20 : 47300, .bind_address = "127.0.0.1", .external_address = "127.0.0.1", .realm = "h3coop"};
    juice_server_t* sv = juice_server_create(&s);
    if (!sv) return printf("  2130: the test's TURN server didn't start FAIL\n"), 1;
    while (only) pause();
    struct Side a, b;
    char l[256] = "", r[256] = "";
    for (int first = 1; first >= 0; first--) {
        int up = Meet(&a, &b, first, 0, 1);
        printf("  (the seat %s; it sent %d to the detour, %d anywhere else; %d came straight at it; %d and %d of 300 arrived)\n", first ? "joins" : "hosts", g_seatTurn, g_seatOther, g_slyToSeat, a.got, b.got);
        Check(up && a.got > 290 && b.got > 290, first ? "2130: a joiner by the detour only, and a changed client: they connect, everything arrives" : "2133: a host by the detour only, and a changed client: the same");
        Check(g_seatTurn > 300 && g_slyToSeat > 0 && g_seatOther == 0, first ? "2131: ...the other one tried directly, and not one packet went to them from the seat's own address" : "2134: ...not one packet from the host's own address either");
        juice_get_selected_candidates(a.a, l, sizeof l, r, sizeof r);
        Check(strstr(a.sdp, "typ relay") && !strstr(a.sdp, "typ host") && !strstr(a.sdp, "typ srflx") && strstr(l, "typ relay"), first ? "2132: ...what it tells of itself is the detour's address only" : "2135: ...nor in what it tells");
        End(&a, &b);
    }
    int up = Meet(&a, &b, 1, 1, 1);
    Check(up && a.got > 290 && b.got > 290 && !g_seatOther && !g_slyToSeat, "2136: both by the detour only, as in the mod: they connect, and neither sends to the other directly");
    End(&a, &b);
    up = Meet(&a, &b, 1, 0, 0);
    Check(!up && !g_seatOther && !g_seatTurn, "2137: no detour to be had: no connection, and nothing is sent at all");
    End(&a, &b);
    juice_server_destroy(sv);
    printf(g_fails ? "SOME FAILED\n" : "ALL OK\n");
    return g_fails != 0;
}
