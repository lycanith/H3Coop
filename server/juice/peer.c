// One side of a connection through libjuice, for meet_test.mjs
#include <juice/juice.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { N = 300 };
static volatile int g_state, g_gathered, g_got, g_bad, g_hello;
static unsigned char g_seen[N];

static void Fill(unsigned char* p, int i, int len) {
    p[0] = 0xC3;
    p[1] = (unsigned char)(i >> 8);
    p[2] = (unsigned char)i;
    for (int k = 3; k < len; k++) p[k] = (unsigned char)(i * 7 + k);
}
static int Size(int i) { return i % 3 == 0 ? 1200 : 32 + i; }
static void OnState(juice_agent_t* a, juice_state_t s, void* u) { g_state = s; }
static void OnGathered(juice_agent_t* a, void* u) { g_gathered = 1; }
static void OnRecv(juice_agent_t* a, const char* d, size_t n, void* u) {
    const unsigned char* p = (const unsigned char*)d;
    if (n == 1) { g_hello = *p > g_hello ? *p : g_hello; return; }
    int i = n > 2 ? p[1] << 8 | p[2] : N;
    unsigned char want[1200];
    if (i >= N || (int)n != Size(i)) { g_bad++; return; }
    Fill(want, i, (int)n);
    if (memcmp(want, d, n)) g_bad++;
    else if (!g_seen[i]) g_seen[i] = 1, g_got++;
}
int main(int argc, char** argv) {
    juice_set_log_level(getenv("LOUD") ? JUICE_LOG_LEVEL_DEBUG : JUICE_LOG_LEVEL_FATAL);
#ifndef NO_TURN_SERVER
    if (argc == 6 && !strcmp(argv[1], "turn")) {
        juice_server_credentials_t c = {argv[3], argv[4], 10};
        juice_server_config_t s = {.credentials = &c, .credentials_count = 1, .max_allocations = 20, .max_peers = 20,
                                   .port = (uint16_t)atoi(argv[2]), .relay_port_range_begin = 45000,
                                   .relay_port_range_end = 45100, .bind_address = argv[5], .external_address = argv[5], .realm = "h3coop"};
        juice_server_t* sv = juice_server_create(&s);
        printf(sv ? "TURN\n" : "FAILED\n");
        fflush(stdout);
        char b[8];
        while (sv && fgets(b, sizeof b, stdin)) {}
        return !sv;
    }
#endif
    if (argc != 7) return 2;
    int joiner = !strcmp(argv[1], "joiner");
    juice_config_t c = {0};
    c.concurrency_mode = JUICE_CONCURRENCY_MODE_POLL;
    if (strcmp(argv[2], "-")) c.stun_server_host = argv[2], c.stun_server_port = 3478;
    juice_turn_server_t t = {argv[3], argv[5], argv[6], (uint16_t)atoi(argv[4])};
    if (strcmp(argv[3], "-")) c.turn_servers = &t, c.turn_servers_count = 1;
    c.cb_state_changed = OnState;
    c.cb_gathering_done = OnGathered;
    c.cb_recv = OnRecv;
    juice_agent_t* a = juice_create(&c);
    char sdp[JUICE_MAX_SDP_STRING_LEN], line[JUICE_MAX_SDP_STRING_LEN + 8];
    for (int turn = 0; turn < 2; turn++) {
        if ((turn == 0) == joiner) {  // the joiner speaks first, the host only once it has heard them
            juice_gather_candidates(a);
            for (int i = 0; i < 1000 && !g_gathered; i++) usleep(10000);
            juice_get_local_description(a, sdp, sizeof sdp);
            for (char* p = sdp; *p; p++) if (*p == '\r' || *p == '\n') *p = '|';
            printf("ICE %s\n", sdp);
            fflush(stdout);
        } else {
            if (!fgets(line, sizeof line, stdin) || strncmp(line, "ICE ", 4)) return 3;
            line[strcspn(line, "\n")] = 0;
            for (char* p = line; *p; p++) if (*p == '|') *p = '\n';
            if (juice_set_remote_description(a, line + 4)) return 4;
            juice_set_remote_gathering_done(a);
        }
    }
    int ms = 0;
    while (g_state != JUICE_STATE_CONNECTED && g_state != JUICE_STATE_COMPLETED && g_state != JUICE_STATE_FAILED && ms < 12000) usleep(5000), ms += 5;
    if (g_state == JUICE_STATE_FAILED || ms >= 12000) { printf("FAILED after %d ms\n", ms); return 1; }
    // One side is connected as soon as the other's program answers, seconds before that one has heard how to reach it
    for (int i = 0; i < 1200 && g_hello < 2; i++) {
        char h = g_hello ? 2 : 1;
        juice_send(a, &h, 1);
        usleep(10000);
    }
    for (int i = 0; i < 5; i++) juice_send(a, "\2", 1), usleep(20000);
    int refused = 0;
    for (int i = 0; i < N; i++) {
        unsigned char p[1200];
        Fill(p, i, Size(i));
        refused += juice_send(a, (const char*)p, (size_t)Size(i)) != 0;
        usleep(2000);
    }
    usleep(1000000);
    char l[256] = "?", r[256] = "?";
    juice_get_selected_candidates(a, l, sizeof l, r, sizeof r);
    const char *lt = strstr(l, "typ "), *rt = strstr(r, "typ ");
    printf("DONE connected %d got %d bad %d refused %d way %.5s/%.5s\n", ms, g_got, g_bad, refused, lt ? lt + 4 : "?", rt ? rt + 4 : "?");
    fflush(stdout);
    usleep(300000);
    juice_destroy(a);
    return 0;
}
