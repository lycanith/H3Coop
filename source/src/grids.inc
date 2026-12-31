// ==== shared grids: the Hub's storage and the extraction pods ====
// Included by h3coop.cpp after economy.inc
// The host decides

enum { GO_RESET = 1, GO_ADD, GO_REMOVE, GO_END, GO_PAGES, GO_OK, GO_NO,  // the host says
       GO_PUT, GO_TAKE, GO_CHANGE, GO_DUMP, GO_ASK };                    // the joiner says
enum { GP_NONE = 0, GP_PUT, GP_TAKE, GP_CHANGE };
enum { GN_DENIED = 1 };  // GO_NO's second number: the host doesn't let others use the storage (134, hostset.inc): nothing has changed

struct GEntry {  // something lying in a grid of this game right now
    int page, x, y, w, h;
    uint32_t count;  // how many objects it is (a stack; storage only)
    uint64_t ident;  // changes when it's something else
    int index;       // where in its list
};
struct GCell {  // what both games know about
    int page, x, y, w, h;
    uint32_t count = 0;
    uint64_t ident = 0;
    std::string json, name;
    uint32_t serial = 0;
    uint8_t pend = GP_NONE;  // joiner: what the host hasn't answered yet
    uint32_t op = 0;
    bool away = false;       // joiner: it isn't in our grid any more, only the answer is missing
    bool left = false;       // joiner: you took it back out before the answer came
    GcHandle taken = 0;      // joiner: what came out of it
    uint32_t before = 0;     // joiner, a stack: how many it was before you changed it
    uint8_t from = 0;        // host: which friend put it in
    GcHandle part = 0;       // ...and what came off it
};
struct SharedGrid {
    bool pod = false;
    Vec3 pos = {};           // the pod's
    uint32_t gen = 0;        // which conversation: the host counts up whenever it starts anew
    bool on = false;         // both know what's in it
    bool hold = false;       // joiner: the host is still telling
    bool told = false;       // host: everything has been told once
    uint32_t pages = 0;      // host: as last told
    std::vector<GCell> cells;
    uint32_t nextSerial = 1, nextOp = 1;
    std::deque<FromFriend> in;   // messages waiting (GridWaits)
    size_t inBytes = 0;          // at most what they are together
    double inSince = 0, scanned = 0;
    bool more = false;       // the last look ran out of time
    std::vector<GCell> missing;  // joiner: the host has it, but it couldn't be put here: tried again
    double missingAt = 0;
    uint32_t with[kMaxPlayers] = {};  // host: the friends' games it was told to
    double startedAt = -1e9;  // ...last from the beginning
    int ruled = -1;          // do you decide about it (GridBoss)?
    bool here = false;       // a pod is there and open
    uint32_t bag = 0;        // it's in a bag: the bag's shared number (bags.inc; pod is true too)
    GcHandle obj = 0;        // the bag's object it was last filled for
    double since = 0;        // joiner: waiting to hear about it since
};
static SharedGrid g_store;
// Who decides about one: about the storage the host, about what's in a tube or a bag whoever does so in that place
static bool GridBoss(const SharedGrid& g) { return g.pod ? Leads() : IsHost(); }
static bool GridHeard(const SharedGrid& g) { return GridBoss(g) || (g.pod ? FromLead() : FromHost()); }  // is it for you, then?
// A message for it, waiting until it can be read. 134: not without end, whoever sends
static bool GridWaits(SharedGrid& g, const std::string& body) {
    if (g.in.empty()) g.inBytes = 0;
    if (!WireOff() && (g.in.size() >= 20000 || g.inBytes + body.size() > (64u << 20))) {
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("storage: far too much from your friend's game at once: the rest is left out (134)");
        return false;
    }
    g.inBytes += body.size();
    g.in.push_back(body);
    return true;
}
static std::vector<SharedGrid> g_pods;

struct GridOps {
    bool (*ready)(SharedGrid&);                                 // there is one, and it can be changed now
    void (*read)(SharedGrid&, std::vector<GEntry>&);
    bool (*json)(SharedGrid&, const GEntry&, std::string*, uint32_t* count);
    bool (*put)(SharedGrid&, const GCell&);                     // makes it lie there
    void (*drop)(SharedGrid&, int page, int x, int y);          // makes it go away
    void (*clear)(SharedGrid&, const std::vector<std::pair<int, int>>& pages);
    void (*pages)(SharedGrid&, std::vector<std::pair<int, int>>&);
    bool (*elsewhere)(SharedGrid&, const std::string& json);    // host: no room where it was: somewhere else
    void (*send)(SharedGrid&, const std::string& body);
    GcHandle (*inHand)(const std::string& name);                // what was just taken
    void (*destroy)(GcHandle);
    void (*swallowed)(SharedGrid&, std::vector<GEntry>&);       // cells our copy of a thing of the friend's went into (count over 1: onto something else)
    bool (*waiting)(SharedGrid&, const GEntry&);                // the friend hasn't said yet that it's ours (joiner: it came out of a shared grid; both: it was theirs)
    uint32_t (*idOf)(GcHandle);                                 // the shared item it is now
    void (*refuse)(uint32_t id);                                // host: the friend's item that is one too many
    void (*giveBack)(SharedGrid&, const std::string& json);     // joiner: you couldn't put it in: it's in front of you again
    bool (*friends)(const std::string& json);                   // it's a copy of something the friend has
    void (*vanished)(SharedGrid&, const GCell&);                // you took it out, or it went by itself
};
static GridOps g_gridOps;
static const char* GridName(const SharedGrid& g) { return g.bag ? "backpack" : g.pod ? "loot tube" : "storage"; }
static const char* g_putWhy = "";  // why the last put didn't work

static std::string GridItemName(const std::string& json) {  // of its first object
    size_t a = json.find("\"ItemDef\":\"");
    if (a == std::string::npos) return "";
    a += 11;
    size_t b = json.find('"', a);
    std::string s = json.substr(a, b == std::string::npos ? b : b - a);
    size_t c = s.find("://");
    if (c != std::string::npos) c = s.find('/', c + 3);
    return c == std::string::npos ? s : s.substr(c + 1);
}
static bool GridHits(int page, int x, int y, int w, int h, const GEntry& e) {
    return page == e.page && x < e.x + e.w && e.x < x + w && y < e.y + e.h && e.y < y + h;
}
// A stack with only n of its objects
static bool KeepObjects(std::string* json, size_t n) {
    J j;
    if (!JParse(*json, &j)) return false;
    J* c = j.get("contents");
    J *ob = c ? c->get("Objects") : nullptr, *af = c ? c->get("Affixments") : nullptr;
    if (!ob || ob->t != 'a' || !n || n > ob->a.size()) return false;
    if (n == ob->a.size()) return true;
    const J* multi = af && af->a.size() == 1 ? af->a[0].get("IsMultiGrab") : nullptr;
    J* idx = multi && multi->v == "true" ? af->a[0].get("ObjectIndices") : nullptr;
    if (!idx || idx->a.size() != ob->a.size()) return false;
    ob->a.resize(n);
    if (n == 1) af->a.clear();
    else {
        idx->a.clear();
        for (size_t i = 0; i < n; i++) idx->a.push_back(JNum((long long)i));
    }
    *json = JText(j);
    return true;
}

static void GridLog(const SharedGrid& g, const char* what, const GCell& c) {
    static double since = 0;
    static int n = 0;
    if (NowSec() - since > 60.0) since = NowSec(), n = 0;
    if (LogMore(n, 40)) LOG("%s: %s %s (%d: %d, %d)", GridName(g), what, c.name.c_str(), c.page, c.x, c.y);
}

static Wr GridMsg(const SharedGrid& g, uint8_t op) {
    Wr w;
    w.u8(op);
    w.u32(g.gen);
    return w;
}
static void SendCell(SharedGrid& g, uint8_t op, uint32_t id, const GCell& c) {
    Wr w = GridMsg(g, op);
    w.u32(id);
    w.u8((uint8_t)c.page), w.u8((uint8_t)c.x), w.u8((uint8_t)c.y), w.u8((uint8_t)c.w), w.u8((uint8_t)c.h);
    w.u32(c.count);
    w.str(c.json);
    g_gridOps.send(g, w.s);
}
static void SendGridId(SharedGrid& g, uint8_t op, uint32_t a, uint32_t b = 0, GcHandle taken = 0) {
    Wr w = GridMsg(g, op);
    w.u32(a);
    w.u32(b);
    if (op == GO_TAKE) w.u32(taken && g_gridOps.idOf ? g_gridOps.idOf(taken) : 0);
    g_gridOps.send(g, w.s);
}
static void SendPages(SharedGrid& g, uint8_t op) {
    std::vector<std::pair<int, int>> p;
    g_gridOps.pages(g, p);
    g.pages = (uint32_t)p.size();
    Wr w = GridMsg(g, op);
    w.u8((uint8_t)(p.size() > 200 ? 200 : p.size()));
    for (size_t i = 0; i < p.size() && i < 200; i++) w.u8((uint8_t)p[i].first), w.u8((uint8_t)p[i].second);
    g_gridOps.send(g, w.s);
}
static void FreeCells(SharedGrid& g) {
    for (auto& c : g.cells) FreeHandle(c.taken), FreeHandle(c.part);
    g.cells.clear();
    g.missing.clear();
}
static void NoteCell(SharedGrid& g, GCell& c);

static double g_gridWork = 0;  // spent in this frame so far
static const double kGridWork = 0.002;

// What the friend holds is a copy here that no hand of this game holds
static bool HomeThing(const std::string& json);  // home.inc
static void HomeSay(const std::string& name);
static void SeedsTaken(const std::string& json);  // below: a friend took it out, so it isn't something of yours that went in just now
static void SpitOut(SharedGrid& g) {
    if (!g_gridOps.swallowed) return;
    std::vector<GEntry> took;
    g_gridOps.swallowed(g, took);
    for (auto& e : took) {
        GCell* onto = nullptr;  // it went onto a stack: the stack stays, as it was
        bool known = false;
        for (auto& c : g.cells) {
            const bool at = !c.away && c.page == e.page && c.x == e.x && c.y == e.y;
            known |= at;
            if (e.count > 1 && at && !c.left) onto = &c;
        }
        // 105: something of yours was just put in with something of theirs on it, a backpack say: out again, it was gone
        if (e.count > 1 && !known && !SeedsOff()) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("105: %s: something of yours with something of your friend's on it (%d: %d, %d): it stays in", GridName(g), e.page, e.x, e.y);
            continue;
        }
        g_gridOps.drop(g, e.page, e.x, e.y);
        bool back = !onto || g_gridOps.put(g, *onto);
        if (onto && back) NoteCell(g, *onto);
        LOG("%s: it had taken in what your friend holds (%d: %d, %d); out again%s", GridName(g), e.page, e.x, e.y,
            !onto ? "" : back ? ", the stack there is as it was" : "; the stack there couldn't be put back");
    }
}

// What changed in this game's grid since the last look, told to the other
static void ScanGrid(SharedGrid& g, bool all = false) {
    if (!g.on || g.hold) return;
    SpitOut(g);
    bool host = GridBoss(g);
    std::vector<GEntry> now;
    g_gridOps.read(g, now);
    g.more = false;
    g.scanned = NowSec();
    std::vector<bool> known(now.size());
    for (size_t i = 0; i < g.cells.size();) {
        GCell& c = g.cells[i];
        int at = -1;
        for (size_t k = 0; k < now.size() && !c.away; k++)
            if (now[k].page == c.page && now[k].x == c.x && now[k].y == c.y) at = (int)k;
        bool other = at >= 0 && (now[at].w != c.w || now[at].h != c.h);
        if (at >= 0) known[at] = true;
        bool changed = at >= 0 && !other && ((now[at].count && now[at].count != c.count) || now[at].ident != c.ident);
        if (c.pend && !c.away && !c.left && (at < 0 || other || changed)) {
            c.left = true;
            if (!c.taken) c.taken = g_gridOps.inHand(c.name);
        }
        if (c.away || c.pend || (at >= 0 && !other && !changed)) {  // a change made meanwhile is seen after the answer
            i++;
            continue;
        }
        if (changed) {
            std::string js;
            uint32_t n = 0;
            double t0 = NowSec();
            bool ok = g_gridOps.json(g, now[at], &js, &n);
            g_gridWork += NowSec() - t0;
            if (ok && GridItemName(js) != c.name) {  // something else lies there now
                other = true;
            } else if (ok && n == c.count) {  // a pod's stack weighs something else, or the like: nothing was taken
                c.ident = now[at].ident;
                i++;
                continue;
            } else if (ok) {
                uint32_t before = c.count;
                c.json = js, c.count = n, c.ident = now[at].ident;
                GridLog(g, "you changed the stack", c);
                if (host) {
                    SendGridId(g, GO_REMOVE, c.serial);
                    c.serial = g.nextSerial++;
                    SendCell(g, GO_ADD, c.serial, c);
                } else {
                    c.pend = GP_CHANGE;
                    c.before = before;
                    FreeHandle(c.part);
                    c.part = n < before ? g_gridOps.inHand(c.name) : 0;
                    c.op = g.nextOp++;
                    Wr w = GridMsg(g, GO_CHANGE);
                    w.u32(c.op), w.u32(c.serial), w.u32(before), w.u32(n), w.str(js);
                    w.u8((uint8_t)c.page), w.u8((uint8_t)c.x), w.u8((uint8_t)c.y);
                    g_gridOps.send(g, w.s);
                }
            }
            if (!other) {
                i++;
                continue;
            }
        }
        GridLog(g, "you took", c);
        if (g_gridOps.vanished) g_gridOps.vanished(g, c);
        if (host) {
            SendGridId(g, GO_REMOVE, c.serial);
            g.cells.erase(g.cells.begin() + i);
            if (other) known[at] = false;
            continue;
        }
        c.pend = GP_TAKE;
        c.op = g.nextOp++;
        c.away = true;
        if (!c.taken) c.taken = g_gridOps.inHand(c.name);
        SendGridId(g, GO_TAKE, c.op, c.serial, c.taken);
        if (other) known[at] = false;
        i++;
    }
    for (size_t k = 0; k < now.size(); k++) {
        if (known[k]) continue;
        if (!all && g_gridWork > kGridWork) {
            g.more = true;
            break;
        }
        if (g_gridOps.waiting && g_gridOps.waiting(g, now[k])) continue;  // told once it's ours
        GCell c = {now[k].page, now[k].x, now[k].y, now[k].w, now[k].h};
        double t0 = NowSec();
        bool ok = g_gridOps.json(g, now[k], &c.json, &c.count);
        g_gridWork += NowSec() - t0;
        if (!ok) continue;
        c.ident = now[k].ident;
        c.name = GridItemName(c.json);
        if (host && !g.pod && HomeThing(c.json)) {
            HomeSay(c.name), g_gridOps.drop(g, c.page, c.x, c.y);
            continue;
        }
        if (g.told || !host) GridLog(g, "you put in", c);
        if (host) {
            c.serial = g.nextSerial++;
            SendCell(g, GO_ADD, c.serial, c);
        } else {
            c.pend = GP_PUT;
            c.op = g.nextOp++;
            SendCell(g, GO_PUT, c.op, c);
        }
        g.cells.push_back(c);
    }
    if (!host) return;
    std::vector<std::pair<int, int>> p;
    g_gridOps.pages(g, p);
    if (p.size() != g.pages) SendPages(g, GO_PAGES);
    if (!g.told && !g.more) {
        g.told = true;
        Wr w = GridMsg(g, GO_END);
        w.u32((uint32_t)g.cells.size());
        g_gridOps.send(g, w.s);
        LOG("%s: your friend was told about %d things in it", GridName(g), (int)g.cells.size());
    }
}

static void StartGrid(SharedGrid& g) {  // host: from the beginning
    FreeCells(g);
    g.gen = NewSession();
    g.on = true;
    g.told = g.hold = false;
    g.startedAt = NowSec();
    g.in.clear();
    SendPages(g, GO_RESET);
    g.more = true;
}
static void TellGridTo(SharedGrid& g, int slot) {  // host: all of it to one who has just come; the others go on
    ScanGrid(g);
    To to(slot);
    SendPages(g, GO_RESET);
    for (auto& c : g.cells) SendCell(g, GO_ADD, c.serial, c);
    if (!g.told) return;  // the rest comes to everybody
    Wr w = GridMsg(g, GO_END);
    w.u32((uint32_t)g.cells.size());
    g_gridOps.send(g, w.s);
    LOG("%s: one who came later was told about %d things in it (22)", GridName(g), (int)g.cells.size());
}

static GCell* CellBy(SharedGrid& g, uint32_t serial, uint32_t op) {
    for (auto& c : g.cells)
        if (serial ? c.serial == serial : c.op == op && c.pend) return &c;
    return nullptr;
}
static void EraseCell(SharedGrid& g, GCell* c) {
    FreeHandle(c->taken), FreeHandle(c->part);
    g.cells.erase(g.cells.begin() + (c - g.cells.data()));
}
// What our grid says about a cell we just filled, so it isn't news at the next look
static void NoteCell(SharedGrid& g, GCell& c) {
    std::vector<GEntry> now;
    g_gridOps.read(g, now);
    for (auto& e : now)
        if (e.page == c.page && e.x == c.x && e.y == c.y) {
            c.ident = e.ident;
            if (e.count) c.count = e.count;
        }
}

static bool HomeThing(const std::string& json);  // home.inc
static void HomeSay(const std::string& name);
static void HostPut(SharedGrid& g, uint32_t op, GCell c) {  // the friend put something in
    if (!g.pod && HomeThing(c.json)) {
        LOG("177: %s is a guest's from home: it goes home with them, your storage doesn't take it", c.name.c_str());
        if (op) SendGridId(g, GO_NO, op);
        return;
    }
    // 22: from the beginning, and two of them had the same in it
    if (g.pod && NowSec() - g.startedAt < 5)
        for (auto& k : g.cells)
            if (k.from && k.from != g_who && k.page == c.page && k.x == c.x && k.y == c.y && k.name == c.name && k.count == c.count) return SendGridId(g, GO_OK, op, k.serial);
    std::vector<GEntry> now;
    g_gridOps.read(g, now);
    bool room = true;
    for (auto& e : now) room &= !GridHits(c.page, c.x, c.y, c.w, c.h, e);
    if (!g.pod && !WireOff()) {  // 134: on a page there is (or the next one), and inside of it: else it finds its own place
        std::vector<std::pair<int, int>> pages;
        g_gridOps.pages(g, pages);
        if (!pages.empty()) {
            const std::pair<int, int> z = (size_t)c.page < pages.size() ? pages[c.page] : pages[0];
            room &= (size_t)c.page < pages.size() + 2 && (z.first <= 0 || c.x + c.w <= z.first) && (z.second <= 0 || c.y + c.h <= z.second);
        }
    }
    if (room && g_gridOps.put(g, c)) {
        c.serial = g.nextSerial++, c.from = (uint8_t)g_who;
        NoteCell(g, c);
        g.cells.push_back(c);
        GridLog(g, "your friend put in", c);
        SendGridId(g, GO_OK, op, c.serial);
        ToTheOthers([&] { SendCell(g, GO_ADD, c.serial, c); });
        return;
    }
    if (op) SendGridId(g, GO_NO, op);
    GridLog(g, g_gridOps.elsewhere(g, c.json) ? "no room there for your friend's" : "couldn't keep your friend's", c);
}

// Joiner: the host has this there, so it lies there here too, whatever else does
static void JoinerPlace(SharedGrid& g, GCell c, bool again = false) {
    std::vector<GEntry> now;
    g_gridOps.read(g, now);
    for (auto& e : now) {
        if (!GridHits(c.page, c.x, c.y, c.w, c.h, e)) continue;
        GCell* mine = nullptr;
        for (auto& k : g.cells)
            if (!k.away && k.page == e.page && k.x == e.x && k.y == e.y) mine = &k;
        if (mine && mine->left) mine->away = true, mine = nullptr;  // what lies there now came after it
        if (!mine && g_gridOps.waiting && g_gridOps.waiting(g, e)) {  // whose is it? theirs is put in after the answer
            if (g.missing.empty()) g.missingAt = NowSec();
            g.missing.push_back(c);
            return;
        }
        if (!mine) {  // ours, and the host doesn't know it yet
            GCell own = {e.page, e.x, e.y, e.w, e.h};
            if (g_gridOps.json(g, e, &own.json, &own.count)) {
                own.name = GridItemName(own.json);
                if (own.name == c.name && own.count == c.count && e.x == c.x && e.y == c.y) {  // the same one
                    c.ident = e.ident;
                    g.cells.push_back(c);
                    return;
                }
                own.pend = GP_PUT, own.op = g.nextOp++, own.away = true;
                SendCell(g, GO_PUT, own.op, own);
                g.cells.push_back(own);
            }
        } else if (mine->pend) {  // the host will say no to it, and puts it elsewhere
            mine->away = true;
        }
        g_gridOps.drop(g, e.page, e.x, e.y);
        if (mine && !mine->pend) EraseCell(g, mine);
    }
    g_putWhy = "";
    if (!g_gridOps.put(g, c)) {
        if (!again) {
            char what[96];
            snprintf(what, sizeof(what), "couldn't show yet (%s)", g_putWhy);
            GridLog(g, what, c);
        }
        if (g.missing.empty()) g.missingAt = NowSec();
        g.missing.push_back(c);
        return;
    }
    NoteCell(g, c);
    g.cells.push_back(c);
    if (!g.hold) GridLog(g, again ? "is here now:" : "your friend put in", c);
}
static void PlaceMissing(SharedGrid& g, double now) {
    if (g.missing.empty() || g.hold || now - g.missingAt < 1.0) return;
    std::vector<GCell> l;
    l.swap(g.missing);
    for (size_t i = 0; i < l.size(); i++) {
        if (g_gridWork > kGridWork) {  // the rest in the next frame
            g.missing.insert(g.missing.end(), l.begin() + i, l.end());
            return;
        }
        double t0 = NowSec(), before = g_gridWork;
        JoinerPlace(g, l[i], true);
        g_gridWork = before + NowSec() - t0;
    }
    g.missingAt = now;
}

// 134: the host doesn't let others use the storage
static void DenyGrid(SharedGrid& g, uint8_t op, uint32_t id, Rd& r) {
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("storage: your friend %s; you don't let others use it: nothing changes (134)", op == GO_PUT ? "put something in" : "took something");
    if (op == GO_PUT) return SendGridId(g, GO_NO, id, GN_DENIED);
    uint32_t serial = r.u32(), item = op == GO_TAKE ? r.u32() : 0;
    if (r.bad) return;
    GCell* c = serial ? CellBy(g, serial, 0) : nullptr;
    if (item && g_gridOps.refuse) g_gridOps.refuse(item);
    SendGridId(g, GO_NO, id, GN_DENIED);
    if (!c) return;  // you had it already
    const uint32_t was = c->serial;
    c->serial = g.nextSerial++;
    SendCell(g, GO_ADD, c->serial, *c);
    ToTheOthers([&] { SendGridId(g, GO_REMOVE, was), SendCell(g, GO_ADD, c->serial, *c); });
}
// Joiner: that no
static void GridDenied(SharedGrid& g, GCell* c) {
    GridLog(g, "the host doesn't let others use it:", *c);
    const uint8_t what = c->pend;
    std::string back;
    const bool theirs = what == GP_PUT && g_gridOps.friends && g_gridOps.friends(c->json);  // asked before it's gone
    if (what == GP_TAKE) {
        if (!c->taken) c->taken = g_gridOps.inHand(c->name);
        if (c->taken) g_gridOps.destroy(c->taken);
    } else {
        if (!c->away && !c->left) g_gridOps.drop(g, c->page, c->x, c->y);
        if (what == GP_PUT && !c->left) back = c->json;  // taken out again meanwhile: you have it
        if (what == GP_CHANGE) {
            if (c->left && c->taken) g_gridOps.destroy(c->taken);  // the rest of the stack too
            if (c->part) g_gridOps.destroy(c->part);
            if (c->count > c->before) {
                back = c->json;
                if (!KeepObjects(&back, c->count - c->before)) back.clear();
            }
        }
    }
    if (theirs && !back.empty()) back.clear(), LOG("105: %s was a copy of your friend's: the storage had taken it in; not given to you a second time", c->name.c_str());
    EraseCell(g, c);
    if (!back.empty() && g_gridOps.giveBack) g_gridOps.giveBack(g, back);
}

static void HandleGrid(SharedGrid& g, const std::string& body) {
    Rd r(body);
    uint8_t op = r.u8();
    uint32_t gen = r.u32();
    if (r.bad) return;
    auto cell = [&](GCell* c) {
        c->page = r.u8(), c->x = r.u8(), c->y = r.u8(), c->w = r.u8(), c->h = r.u8();
        c->count = r.u32();
        c->json = r.str();
        c->name = GridItemName(c->json);
    };
    if (GridBoss(g)) {
        if (op == GO_DUMP) {  // loose things the joiner put away when leaving the Hub
            std::string js = r.str();
            if (!r.bad && (g.pod || GuestMayStore())) g_gridOps.elsewhere(g, js);
            return;
        }
        if (!g.on || gen != g.gen) return;
        if (!g.told) ScanGrid(g, true);
        else ScanGrid(g);  // what we did came first
        uint32_t id = r.u32();
        To them(g_who);  // the answer; the others hear what came of it: ToTheOthers
        if (!g.pod && !r.bad && (op == GO_PUT || op == GO_TAKE || op == GO_CHANGE) && !GuestMayStore()) return DenyGrid(g, op, id, r);
        if (op == GO_PUT) {
            GCell c = {};
            cell(&c);
            if (!r.bad && c.w && c.h) HostPut(g, id, c);
        } else if (op == GO_TAKE) {
            uint32_t serial = r.u32(), item = r.u32();
            GCell* c = CellBy(g, serial, 0);
            if (!serial || !c) {
                if (item && g_gridOps.refuse) g_gridOps.refuse(item);
                LOG("%s: your friend took something you had already taken; theirs goes away", GridName(g));
                SendGridId(g, GO_NO, id);
                return;
            }
            GridLog(g, "your friend took", *c);
            if (!g.pod) SeedsTaken(c->json);
            g_gridOps.drop(g, c->page, c->x, c->y);
            EraseCell(g, c);
            SendGridId(g, GO_OK, id);
            ToTheOthers([&] { SendGridId(g, GO_REMOVE, serial); });
        } else if (op == GO_CHANGE) {
            uint32_t serial = r.u32(), before = r.u32(), after = r.u32();
            GCell n = {};
            n.json = r.str();
            if (r.bad || !serial) return;
            if (GCell* c = CellBy(g, serial, 0)) {
                g_gridOps.drop(g, c->page, c->x, c->y);
                c->json = n.json;
                c->count = after;
                GridLog(g, "your friend changed the stack", *c);
                if (!g_gridOps.put(g, *c)) {
                    EraseCell(g, c);
                    SendGridId(g, GO_NO, id);
                    ToTheOthers([&] { SendGridId(g, GO_REMOVE, serial); });
                    return;
                }
                NoteCell(g, *c);
                c->serial = g.nextSerial++;
                SendGridId(g, GO_OK, id, c->serial);
                ToTheOthers([&] { SendGridId(g, GO_REMOVE, serial), SendCell(g, GO_ADD, c->serial, *c); });
                return;
            }
            // both changed it: as many are gone as you took together
            SendGridId(g, GO_NO, id);
            int page = r.u8(), x = r.u8(), y = r.u8();
            GCell* c = nullptr;
            for (auto& k : g.cells)
                if (k.page == page && k.x == x && k.y == y) c = &k;
            if (r.bad) return;
            if (after > before) {  // they added some
                std::string js = n.json;
                if (KeepObjects(&js, after - before)) g_gridOps.elsewhere(g, js);
                return;
            }
            uint32_t k = before - after;
            if (!c) return;
            To all(0);
            GridLog(g, "you both took from the stack", *c);
            GCell left = *c;
            g_gridOps.drop(g, page, x, y);
            SendGridId(g, GO_REMOVE, c->serial);
            EraseCell(g, c);
            if (left.count <= k || !KeepObjects(&left.json, left.count - k)) return;
            left.count -= k;
            if (!g_gridOps.put(g, left)) return;
            left.serial = g.nextSerial++;
            NoteCell(g, left);
            SendCell(g, GO_ADD, left.serial, left);
            g.cells.push_back(left);
        }
        return;
    }

    // ==== joiner ====
    if (op == GO_RESET || op == GO_PAGES) {
        std::vector<std::pair<int, int>> pages;
        for (int n = r.u8(); n > 0 && !r.bad; n--) {
            int w = r.u8(), h = r.u8();
            pages.push_back({w, h});
        }
        if (r.bad || (op == GO_PAGES && gen != g.gen)) return;
        if (op == GO_RESET) {
            FreeCells(g);
            g.gen = gen;
            g.on = g.hold = true;
            if (!g.pod) g_gridOps.clear(g, pages);  // a pod may hold something you put in before they came
        } else if (!g.pod) {
            g_gridOps.pages(g, pages);
        }
        return;
    }
    if (!g.on || gen != g.gen) return;
    if (op == GO_END) {
        g.hold = false;
        LOG("%s: you have %d of the %d things the host has in it", GridName(g), (int)g.cells.size(), (int)r.u32());
        return;
    }
    ScanGrid(g, true);  // what we did is known before theirs is done
    uint32_t id = r.u32();
    if (op == GO_ADD) {
        GCell c = {};
        cell(&c);
        if (r.bad || !c.w || !c.h) return;
        c.serial = id;
        JoinerPlace(g, c);
    } else if (op == GO_REMOVE) {
        for (size_t i = g.missing.size(); i-- > 0;)
            if (id && g.missing[i].serial == id) g.missing.erase(g.missing.begin() + i);
        GCell* c = CellBy(g, id, 0);
        if (!id || !c) return;
        if (!c->away && !c->left) g_gridOps.drop(g, c->page, c->x, c->y);
        if (c->pend) c->away = true;  // the answer is still on its way: a no
        else {
            GridLog(g, "your friend took", *c);
            if (!g.pod) SeedsTaken(c->json);
            EraseCell(g, c);
        }
    } else if (op == GO_OK || op == GO_NO) {
        uint32_t serial = r.u32();
        GCell* c = CellBy(g, 0, id);
        if (!c) return;
        uint8_t what = c->pend;
        if (op == GO_OK && what != GP_TAKE) {
            c->serial = serial;
            c->pend = GP_NONE;
            if (c->away && c->left) {  // you have it, and something of the host's lay there meanwhile
                c->pend = GP_TAKE;
                c->op = g.nextOp++;
                SendGridId(g, GO_TAKE, c->op, c->serial, c->taken);
            } else if (c->away) {  // the same, but it lay there: it's back
                GCell k = *c;
                k.away = false;
                EraseCell(g, c);
                JoinerPlace(g, k);
                return;
            }
            FreeHandle(c->part);
            c->left = false;  // taken out again: the next look tells
            return;
        }
        if (op == GO_NO && serial == GN_DENIED) return GridDenied(g, c);
        if (op == GO_NO) {
            GridLog(g, what == GP_TAKE ? "your friend had already taken" : "the host moves", *c);
            if ((what == GP_TAKE || c->left) && c->taken) g_gridOps.destroy(c->taken);
            if (what != GP_TAKE && !c->away && !c->left) g_gridOps.drop(g, c->page, c->x, c->y);
        }
        EraseCell(g, c);
    }
}

// Somebody else decides about it from now on, or you do: it starts over
static void GridRuled(SharedGrid& g) {
    const int boss = GridBoss(g), was = g.ruled;
    g.ruled = boss;
    if (was < 0 || was == boss) return;
    for (auto& c : g.cells)  // yours, but something else lay there: you hadn't been told where it goes
        if (boss && c.pend == GP_PUT && c.away && !c.left) g_gridOps.elsewhere(g, c.json);
    FreeCells(g);
    g.on = g.hold = g.told = false;
    memset(g.with, 0, sizeof(g.with));
    g.since = NowSec();
}
// One grid, every frame: what came in, then what's new here
static void RunGrid(SharedGrid& g, double now) {
    bool ready = g_gridOps.ready(g);
    if (g.in.empty()) g.inSince = now;
    while (!g.in.empty() && g_gridWork < kGridWork && ready) {
        FromFriend m = std::move(g.in.front());
        g.in.pop_front();
        double t0 = NowSec(), before = g_gridWork;
        {
            Who w(m.who);
            HandleGrid(g, m.s);
        }
        g_gridWork = before + NowSec() - t0;
        g.inSince = now;
        ready = g_gridOps.ready(g);
    }
    if (ready && g.on && !GridBoss(g)) PlaceMissing(g, now);
    if (ready && g.on && (g.more || now - g.scanned > 0.1) && g_gridWork < kGridWork) ScanGrid(g);
}

// ==== the game's side ====

struct GridApi {
    bool tried = false, ok = false, podOk = false;
    Il2CppObject *itemType = nullptr, *pageType = nullptr, *looseType = nullptr;
    size_t offPages = 0, offQueue = 0, offItems = 0, offPageSize = 0, offContents = 0, offMin = 0, offSize = 0, offPos = 0, offRot = 0,
           offObjects = 0, offGsMin = 0, offGsSize = 0, offGsStorage = 0, offStStorable = 0, offStMass = 0, offGridSize = 0,
           offHoverL = 0, offHoverR = 0, offPodGrids = 0, offStBag = 0, offMayAdd = 0, offMayTake = 0;
    const MethodInfo *mDestroyStored = nullptr, *mDispose = nullptr, *mMass = nullptr, *mStore = nullptr, *mSaveState = nullptr,
                     *mGetStorable = nullptr, *mPose = nullptr, *mToWorld = nullptr, *mDirty = nullptr, *mValidPages = nullptr;
} SG;

static size_t StructOff(Il2CppClass* k, const char* name) {  // a struct's fields count from 0x10
    size_t o = k ? FieldOff(k, name) : 0;
    return o >= 0x10 ? o - 0x10 : 0;
}

typedef void (*StoreLooseFn)(Il2CppObject*, const MethodInfo*);
static StoreLooseFn orig_StoreLoose = nullptr;
static void hk_StoreLoose(Il2CppObject* self, const MethodInfo* mi);
typedef void (*ThrownInFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static ThrownInFn orig_ThrownIn = nullptr;
static void hk_ThrownIn(Il2CppObject* self, Il2CppObject* collider, const MethodInfo* mi);

// ==== 76: the storage machine's tray stays open while either of you is at it ====
typedef void (*InvUpdateFn)(Il2CppObject*, const MethodInfo*);
static InvUpdateFn orig_InvUpdate = nullptr;
static struct {
    bool tried, ok;
    size_t offHead, offVolume, offOpen;
    const MethodInfo* mDist;  // Volume.DistanceToPoint
} TR;
static Pin g_trayPlayer;  // the local Player (hk_PlayerUpdate)
static int g_trayLogs = 0;
static float TrayDist(Il2CppObject* vol, Il2CppObject* head) {
    return ((float (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(TR.mDist))(vol, GetPos(head), TR.mDist);
}
static void EachInVentO(const std::function<void(Il2CppObject*)>& f);  // economy.inc
struct HeadSwap {  // put back even if the game's code throws
    Il2CppObject *pl, *mine;
    HeadSwap(Il2CppObject* p, Il2CppObject* m, Il2CppObject* theirs) : pl(p), mine(m) { StoreRef(pl, (char*)pl + TR.offHead, theirs); }
    ~HeadSwap() { StoreRef(pl, (char*)pl + TR.offHead, mine); }
};
static void hk_InvUpdate(Il2CppObject* self, const MethodInfo* mi) {
    Il2CppObject* pl = g_trayPlayer;
    Il2CppObject* vol = TR.ok && UAlive(self) ? RefAt(self, TR.offVolume) : nullptr;
    Il2CppObject* mine = UAlive(pl) ? RefAt(pl, TR.offHead) : nullptr;
    Il2CppObject* theirs = g_dog.visible && UAlive(g_dog.head) && PeerLive() ? g_dog.head : nullptr;
    if (vol && UAlive(vol) && UAlive(mine) && g_cfg.mode == Config::JOIN && !HostLetsStorage()) {  // 134: not for you: only the host's head opens it
        if (!theirs && !*((bool*)self + TR.offOpen)) return;
        static bool told = false;
        if (!told && TrayDist(vol, mine) <= 0) told = true, LOG("storage: it stays shut for you: the host doesn't let others use it (134)");
        HeadSwap swap(pl, mine, theirs ? theirs : mine);
        return orig_InvUpdate(self, mi);
    }
    if (!vol || !UAlive(vol) || !UAlive(mine) || !theirs || TEST_SWITCH("TRAYOPEN_OFF")) return orig_InvUpdate(self, mi);
    float dm = TrayDist(vol, mine), df = TrayDist(vol, theirs);
    bool elsewhere = false;  // you're at another storage machine
    EachInVentO([&](Il2CppObject* v) {
        Il2CppObject* ov = v != self ? RefAt(v, TR.offVolume) : nullptr;
        if (UAlive(ov) && TrayDist(ov, mine) < 1.5f) elsewhere = true;
    });
    if (!(df < dm) || elsewhere) return orig_InvUpdate(self, mi);
    bool was = *((bool*)self + TR.offOpen);
    {
        HeadSwap swap(pl, mine, theirs);
        orig_InvUpdate(self, mi);
    }
    bool now = *((bool*)self + TR.offOpen);
    if (was != now && LogMore(g_trayLogs, 20)) LOG("storage: the tray %s for your friend (they're at it, you aren't)", now ? "opens" : "shuts");
}
static void ResolveTray() {
    TR.tried = true;
    Il2CppClass *P = FindClass("Footlong", "Player"), *V = FindClass("Footlong", "Volume");
    TR.offHead = P ? FieldOff(P, "_transHead") : 0;
    TR.offVolume = EA.InVentO ? FieldOff(EA.InVentO, "openVolume") : 0;
    TR.offOpen = EA.InVentO ? FieldOff(EA.InVentO, "open") : 0;
    TR.mDist = V ? FindMethod(V, "DistanceToPoint", 1) : nullptr;
    const MethodInfo* up = EA.InVentO ? FindMethod(EA.InVentO, "Update", 0) : nullptr;
    TR.ok = TR.offHead && TR.offVolume && TR.offOpen && TR.mDist && up && MethodPtr(up);
    if (TR.ok) SwapMethodPtr(up, (void*)hk_InvUpdate, (void**)&orig_InvUpdate);
    TR.ok = TR.ok && orig_InvUpdate;
    LOG("storage: the tray %s", TR.ok ? "stays open while either of you is at it" : "opens for each game's own player only (something wasn't found)");
}
typedef void (*AppPauseFn)(Il2CppObject*, bool, const MethodInfo*);
static AppPauseFn orig_AppPause = nullptr, orig_AppFocus = nullptr;
static void hk_AppPause(Il2CppObject* self, bool b, const MethodInfo* mi);
static void hk_AppFocus(Il2CppObject* self, bool b, const MethodInfo* mi);

static void ResolveGrids() {
    if (!EA.ok) return;  // too early: ask again later
    if (!TB.tried) ResolveTubes();
    SG.tried = true;
    Il2CppClass *Grid = FindClass("Footlong", "GridStorage"), *GS = NestedIn("Footlong", "GridStorage", "GridStored"),
                *Page = NestedIn("Footlong", "GridStorage", "SavedState"), *Inv = NestedIn("Footlong", "InventoryManager", "InventorySaveData"),
                *St = NestedIn("Footlong", "IStorage", "ObjectStorage"), *Is = FindClass("Footlong", "IStorage"),
                *Storable = FindClass("Footlong", "Storable"), *State = FindClass("Footlong.Serialization", "CompoundObjectState"),
                *Box = FindClass("Footlong", "PneumaticContainer"), *Comp = FindClass("Footlong.Save", "VersionedJsonSaveComponent"),
                *Item = nullptr;
    if (!Grid || !GS || !Page || !Inv || !St || !Is || !Storable || !State || !Comp) return;
    void* it = nullptr;
    while (Il2CppClass* k = il2cpp_class_get_nested_types(Page, &it))
        if (!strcmp(il2cpp_class_get_name(k), "SavedItem")) Item = k;
    if (!Item) return;
    SG.itemType = TypeObj(Item);
    SG.pageType = TypeObj(Page);
    SG.offPages = FieldOff(Inv, "<InventoryPages>k__BackingField");
    SG.offQueue = FieldOff(Inv, "<DumpQueue>k__BackingField");
    SG.offItems = FieldOff(Page, "items");
    SG.offPageSize = FieldOff(Page, "gridSize");
    SG.offContents = FieldOff(Item, "contents");
    SG.offMin = FieldOff(Item, "rectMin");
    SG.offSize = FieldOff(Item, "rectSize");
    SG.offPos = FieldOff(Item, "position");
    SG.offRot = FieldOff(Item, "rotation");
    SG.offObjects = FieldOff(State, "Objects");
    SG.offGsMin = FieldOff(GS, "min");
    SG.offGsSize = FieldOff(GS, "size");
    SG.offGsStorage = FieldOff(GS, "storage");
    SG.offStStorable = StructOff(St, "storable");
    SG.offStMass = StructOff(St, "storedMassGrams");
    SG.offGridSize = FieldOff(Grid, "gridSize");
    SG.offMayAdd = FieldOff(Grid, "canPlayerAddItems");
    SG.offMayTake = FieldOff(Grid, "canPlayerRemoveItems");
    SG.offStBag = FieldOff(Storable, "<bag>k__BackingField");
    if (Il2CppClass* V = FindClass("Footlong", "InVentO")) SG.mValidPages = FindMethod(V, "get_ValidPageCount", 0);
    SG.offHoverL = FieldOff(Grid, "oldHoveringStoredLeftHand");
    SG.offHoverR = FieldOff(Grid, "oldHoveringStoredRightHand");
    SG.mDestroyStored = FindMethod(St, "DestroyStored", 0);
    SG.mDispose = FindMethod(GS, "Dispose", 0);
    SG.mMass = FindMethod(Grid, "UpdateStoredMass", 0);
    SG.mStore = FindMethod(Grid, "StoreInGrid", 5);
    SG.mSaveState = FindMethod(Grid, "SaveState", 0);
    SG.mGetStorable = FindMethod(Is, "GetDeserializedStorable", 1);
    SG.mPose = FindMethod(Storable, "ForceMultiGrabToInventoryPose", 0);
    Il2CppClass* Tr = FindClass("UnityEngine", "Transform");
    SG.mToWorld = Tr ? FindMethod(Tr, "TransformPoint", 1) : nullptr;
    SG.mDirty = FindMethod(Comp, "SetDirty", 0);
    bool open = SG.offGsMin && SG.offGsSize && SG.offGsStorage && SG.offStStorable && SG.offStMass && SG.offGridSize && SG.mDestroyStored &&
                SG.mDispose && SG.mMass && SG.mStore && SG.mGetStorable && SG.mToWorld && NA.mRestore && EA.offStored;
    SG.ok = open && SG.offPages && SG.offItems && SG.offPageSize && SG.offContents && SG.offMin && SG.offSize && SG.offPos && SG.offRot &&
            SG.offObjects && SG.mDirty && EA.mSavePage && EA.mChangePage && EA.offShowing && EA.offChanging && EA.offGrid;
    if (Box) SG.offPodGrids = FieldOff(Box, "grids");
    SG.podOk = open && SG.offContents && SG.offMin && SG.offSize && SG.offItems && SG.offPos && SG.offRot && SG.mSaveState &&
               SG.offPodGrids && TB.ok && NA.offInStorage && g_cfg.shareItems;
    Il2CppClass* Loose = FindClass("Footlong", "AutoStoreLooseItems");
    if (!Loose) Loose = FindClass("", "AutoStoreLooseItems");
    const MethodInfo* sl = Loose ? FindMethod(Loose, "StoreLooseItems", 0) : nullptr;
    if (sl && MethodPtr(sl) && SG.offQueue) SwapMethodPtr(sl, (void*)hk_StoreLoose, (void**)&orig_StoreLoose);
    const MethodInfo *ap = Loose ? FindMethod(Loose, "OnApplicationPause", 1) : nullptr, *af = Loose ? FindMethod(Loose, "AppFocusChanged", 1) : nullptr,
                     *ti = EA.InVentO ? FindMethod(EA.InVentO, "ThrowTriggerEnter", 1) : nullptr;
    if (ap && MethodPtr(ap)) SwapMethodPtr(ap, (void*)hk_AppPause, (void**)&orig_AppPause);
    if (af && MethodPtr(af)) SwapMethodPtr(af, (void*)hk_AppFocus, (void**)&orig_AppFocus);
    if (ti && MethodPtr(ti)) SwapMethodPtr(ti, (void*)hk_ThrownIn, (void**)&orig_ThrownIn);
    if (!TR.tried) ResolveTray();
    LOG("storage: it %s what your friend holds", orig_ThrownIn ? "leaves alone" : "can't be kept from taking in (taken out again)");
    LOG("storage: %s; what's in the loot tubes: %s", SG.ok ? "shared item by item" : "shared as a whole (slow)",
        SG.podOk ? "shown to both" : "not shown to the other");
}

static Il2CppObject* InvComp() { return FindComp("InventorySaveData"); }
static Il2CppObject* InvPages() { return RefAt(InvComp(), SG.offPages); }
static Il2CppObject* PageItems(Il2CppObject* page) { return RefAt(page, SG.offItems); }
static bool ListAdd(Il2CppObject* list, Il2CppObject* o) {
    const MethodInfo* m = list ? FindMethod(il2cpp_object_get_class(list), "Add", 1) : nullptr;
    void* a[1] = {o};
    return m && o && SafeCall(m, list, a, "adding to a list");
}
static bool ListRemoveAt(Il2CppObject* list, int i) {
    const MethodInfo* m = list ? FindMethod(il2cpp_object_get_class(list), "RemoveAt", 1) : nullptr;
    void* a[1] = {&i};
    return m && SafeCall(m, list, a, "removing from a list");
}
static Il2CppObject* EmptyListLike(Il2CppObject* list) {  // a new one of the same kind
    Il2CppClass* k = il2cpp_object_get_class(list);
    const MethodInfo* ctor = FindMethod(k, ".ctor", 0);
    Il2CppObject* o = ctor ? il2cpp_object_new(k) : nullptr;
    return o && SafeCall(ctor, o, nullptr, "making a list") ? o : nullptr;
}
static Il2CppObject* FromText(const std::string& json, Il2CppObject* type) {
    void* a[3] = {il2cpp_string_new(json.c_str()), type, JsonSettings()};
    return SafeInvoke(NA.mDeserialize, nullptr, a, "reading a stored item");
}
static std::string ToText(Il2CppObject* o, Il2CppObject* type) {
    void* a[3] = {o, type, JsonSettings()};
    Il2CppObject* s = o ? SafeInvoke(NA.mSerialize, nullptr, a, "writing a stored item") : nullptr;
    return s ? ManagedToUtf8((Il2CppString*)s) : std::string();
}
static uint32_t ObjectCount(Il2CppObject* savedItem) {
    Il2CppObject* list = RefAt(RefAt(savedItem, SG.offContents), SG.offObjects);
    int n = 0;
    ListAt(list, 0, &n);
    return (uint32_t)n;
}

static size_t g_objSeedOff = 0;  // ObjectState.InstanceSeed
static uint32_t SeedAtOf(Il2CppObject* savedItem, int i, int* n) {  // of its i-th object
    Il2CppObject* o = ListAt(RefAt(RefAt(savedItem, SG.offContents), SG.offObjects), i, n);
    if (o && !g_objSeedOff) g_objSeedOff = FieldOff(il2cpp_object_get_class(o), "InstanceSeed");
    return o && g_objSeedOff ? *(uint32_t*)((char*)o + g_objSeedOff) : 0;
}
static uint64_t SeedOf(Il2CppObject* savedItem) {  // a number each thing keeps
    int n = 0;
    return SeedAtOf(savedItem, 0, &n);
}

// ==== an open grid with real things in it ====

static Il2CppObject* PodBox(SharedGrid& g) {
    for (auto& t : g_tubes)
        if (t.pos.x == g.pos.x && t.pos.y == g.pos.y && t.pos.z == g.pos.z) {
            Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
            Il2CppObject* box = UAlive(o) ? RefAt(o, TB.offBox) : nullptr;
            return UAlive(box) ? box : nullptr;
        }
    return nullptr;
}
static Il2CppObject* BagGrid(uint32_t id, int page);  // bags.inc
static bool BagPutAway(uint32_t id);
static void ResolveBags();
static bool SpillFromBag(uint32_t id, const std::string& json);
static Il2CppObject* PodGrid(SharedGrid& g, int page) {
    if (g.bag) return BagGrid(g.bag, page);
    int n = 0;
    Il2CppObject* grid = ListAt(RefAt(PodBox(g), SG.offPodGrids), page, &n);
    return UAlive(grid) ? grid : nullptr;
}
// (tubes.inc) A pod whose contents are shown to both: the host's own one pays for everything
static bool PodIsShared(Il2CppObject* box) {
    int n = 0;
    return SG.podOk && UAlive(box) && UAlive(ListAt(RefAt(box, SG.offPodGrids), 0, &n));
}
static std::vector<Il2CppObject*> OpenGrids(int page) {  // the Hub's storages that show this page
    std::vector<Il2CppObject*> out;
    EachInVentO([&](Il2CppObject* v) {
        Il2CppObject* g = RefAt(v, EA.offGrid);
        if (*(int*)((char*)v + EA.offShowing) == page && !*((bool*)v + EA.offChanging) && UAlive(g)) out.push_back(g);
    });
    return out;
}
// N2: a stack in a storage goes
static void StoredBunchGoes(Il2CppObject* st) {
    static const bool off = TEST_SWITCH("STOREDBUNCH_OFF");
    WholeBunchGoes(CallObj0(H.mCompGameObject, st));
    Il2CppObject* bunch = off ? nullptr : BunchOf(StorableVrb(st));
    if (bunch) WholeBunchGoes(CallObj0(H.mCompGameObject, bunch));
}
static void DropFromOpen(Il2CppObject* grid, int x, int y) {
    Il2CppObject* list = RefAt(grid, EA.offStored);
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n; i++) {
        Il2CppObject* gs = ListAt(list, i, &n);
        if (!gs || *(int*)((char*)gs + SG.offGsMin) != x || *(int*)((char*)gs + SG.offGsMin + 4) != y) continue;
        GcHandle keep = il2cpp_gchandle_new(gs, false);
        for (size_t off : {SG.offHoverL, SG.offHoverR})
            if (off && RefAt(grid, off) == gs) *(Il2CppObject**)((char*)grid + off) = nullptr;
        if (ListRemoveAt(list, i)) {
            Il2CppObject* st = SG.offStStorable ? *(Il2CppObject**)((char*)gs + SG.offGsStorage + SG.offStStorable) : nullptr;
            if (UAlive(st)) StoredBunchGoes(st);
            SafeCall(SG.mDestroyStored, (char*)gs + SG.offGsStorage, nullptr, "removing a stored item");  // a struct: by its address
            SafeCall(SG.mDispose, gs, nullptr, "removing a stored item");
            SafeCall(SG.mMass, grid, nullptr, "weighing a grid");
        }
        il2cpp_gchandle_free(keep);
        return;
    }
}
// Like GridStorage.RestoreState does it, for one item
static bool PlaceInOpen(Il2CppObject* grid, Il2CppObject* item) {
    Il2CppObject* contents = RefAt(item, SG.offContents);
    Il2CppObject* tr = CallObj0(H.mCompTransform, grid);
    if (!contents || !Alive(tr)) return false;
    void* a1[1] = {(char*)item + SG.offPos};
    Il2CppObject* at = SafeInvoke(SG.mToWorld, tr, a1, "placing a stored item");
    if (!at) return false;
    Vec3 p = *(Vec3*)((char*)at + 0x10);
    Quat rel = *(Quat*)((char*)item + SG.offRot), base = GetRot(tr);
    Pose t = PoseMul({0, 0, 0, base.x, base.y, base.z, base.w}, {0, 0, 0, rel.x, rel.y, rel.z, rel.w});
    Quat q = {t.qx, t.qy, t.qz, t.qw};
    void* a2[3] = {contents, &p, &q};
    Il2CppObject* arr = SafeInvoke(NA.mRestore, nullptr, a2, "making a stored item");
    void* a3[1] = {arr};
    Il2CppObject* st = arr ? SafeInvoke(SG.mGetStorable, nullptr, a3, "making a stored item") : nullptr;
    if (!UAlive(st)) return false;
    if (SG.mPose) SafeCall(SG.mPose, st, nullptr, "stacking a stored item");
    bool byPlayer = false, ease = true;
    NoteInGrid(st);
    void* a4[5] = {st, (char*)item + SG.offMin, (char*)item + SG.offSize, &byPlayer, &ease};
    return SafeCall(SG.mStore, grid, a4, "storing an item");
}

// ==== what the rules need ====

static bool RealReady(SharedGrid& g) {
    // the host is heard a moment before it can be told anything: what you took or put in now would never reach it
    if (!GridBoss(g)) {
        Who w(g.pod ? LeadSlot() : SlotOf(0));
        if (!E.peerSession) return false;
    }
    if (g.pod) return PodGrid(g, 0) != nullptr && !(g.bag && BagPutAway(g.bag));
    if (!InvPages() || !EcoMayWrite()) return false;
    // while a page slides or is being filled its things belong to neither the page nor the save
    bool busy = PageChanging();
    EachInVentO([&](Il2CppObject* v) {
        Il2CppObject* grid = RefAt(v, EA.offGrid);
        busy |= UAlive(grid) && EA.offDeserializing && *((bool*)grid + EA.offDeserializing);
    });
    static double since = 0;
    if (!busy) since = NowSec();
    return !busy || NowSec() - since > 8.0;
}
static void RealRead(SharedGrid& g, std::vector<GEntry>& out) {
    out.clear();
    if (!g.pod) {
        Il2CppObject* pages = InvPages();
        int np = 0;
        ListAt(pages, 0, &np);
        for (int p = 0; p < np && p < 200; p++) {
            Il2CppObject* items = PageItems(ListAt(pages, p, &np));
            int n = 0;
            ListAt(items, 0, &n);
            for (int i = 0; i < n; i++) {
                char* s = (char*)ListAt(items, i, &n);
                if (!s) continue;
                int *m = (int*)(s + SG.offMin), *z = (int*)(s + SG.offSize);
                out.push_back({p, m[0], m[1], z[0] > 0 ? z[0] : 1, z[1] > 0 ? z[1] : 1, ObjectCount((Il2CppObject*)s), SeedOf((Il2CppObject*)s), i});
            }
        }
        return;
    }
    for (int p = 0; p < 16; p++) {
        Il2CppObject* grid = PodGrid(g, p);
        if (!grid) return;
        Il2CppObject* list = RefAt(grid, EA.offStored);
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n; i++) {
            char* s = (char*)ListAt(list, i, &n);
            if (!s) continue;
            int *m = (int*)(s + SG.offGsMin), *z = (int*)(s + SG.offGsSize);
            uint32_t mass;
            memcpy(&mass, s + SG.offGsStorage + SG.offStMass, 4);
            uint64_t ident = (uint64_t)(uintptr_t)*(void**)(s + SG.offGsStorage + SG.offStStorable) * 31 + mass;
            out.push_back({p, m[0], m[1], z[0] > 0 ? z[0] : 1, z[1] > 0 ? z[1] : 1, 0, ident, i});
        }
    }
}
static bool RealJson(SharedGrid& g, const GEntry& e, std::string* json, uint32_t* count) {
    Il2CppObject* item = nullptr;
    GcHandle keep = 0;
    if (!g.pod) {
        int n = 0;
        item = ListAt(PageItems(ListAt(InvPages(), e.page, &n)), e.index, &n);
    } else {
        Il2CppObject* grid = PodGrid(g, e.page);
        // the game writes down a grid as a whole; with only this one in it, it costs one item's time
        Il2CppObject* list = RefAt(grid, EA.offStored);
        int ns = 0;
        Il2CppObject *gs = ListAt(list, e.index, &ns), *solo = gs && ns > 1 ? EmptyListLike(list) : nullptr;
        GcHandle all = 0;
        if (solo && ListAdd(solo, gs)) {
            all = il2cpp_gchandle_new(list, false);
            StoreRef(grid, (char*)grid + EA.offStored, solo);
        }
        Il2CppObject* state = grid ? SafeInvoke(SG.mSaveState, grid, nullptr, "writing down a stored item") : nullptr;
        if (all) StoreRef(grid, (char*)grid + EA.offStored, il2cpp_gchandle_get_target(all));
        FreeHandle(all);
        if (state) keep = il2cpp_gchandle_new(state, false);
        Il2CppObject* items = PageItems(state);
        int n = 0;
        ListAt(items, 0, &n);
        for (int i = 0; i < n; i++) {
            Il2CppObject* s = ListAt(items, i, &n);
            if (s && *(int*)((char*)s + SG.offMin) == e.x && *(int*)((char*)s + SG.offMin + 4) == e.y) item = s;
        }
    }
    bool ok = item && RefAt(item, SG.offContents);
    if (ok) {
        *count = ObjectCount(item);
        *json = ToText(item, SG.itemType);
        ok = !json->empty();
    }
    FreeHandle(keep);
    return ok;
}
static void InvDirty() {
    if (Il2CppObject* c = InvComp()) SafeCall(SG.mDirty, c, nullptr, "noting a change of the storage");  // the game writes it in its own time
}
static bool GrowPages(size_t n, int w, int h) {
    Il2CppObject* pages = InvPages();
    for (int have = 0; pages && n <= 200;) {
        ListAt(pages, 0, &have);
        if ((size_t)have >= n) return true;
        char js[96];
        snprintf(js, sizeof(js), "{\"gridSize\":[%d,%d],\"items\":[],\"Version\":0}", w, h);
        if (!ListAdd(pages, FromText(js, SG.pageType))) return false;
    }
    return false;
}
// The game's own page count (UpdatePageCount) also throws away every empty page beyond the ones you bought
static void ShowPageCount(bool count = true) {
    Il2CppObject* pages = InvPages();
    int np = 0;
    ListAt(pages, 0, &np);
    bool empty = false;
    for (int p = 0; p < np; p++) {
        int n = 0;
        ListAt(PageItems(ListAt(pages, p, &np)), 0, &n);
        if (!n) empty = true;
        else if (empty) count = false;
    }
    EachInVentO([&](Il2CppObject* v) {
        if (EA.mPageCount && count) SafeCall(EA.mPageCount, v, nullptr, "updating the storage");
        if (EA.mInterface) SafeCall(EA.mInterface, v, nullptr, "updating the storage");
    });
}
static void ShowPageAgain(int page) {  // all, if < 0
    EachInVentO([&](Il2CppObject* v) {
        int at = *(int*)((char*)v + EA.offShowing);
        bool save = false;
        void* a[2] = {&at, &save};
        if (at >= 0 && (page < 0 || page == at)) SafeCall(EA.mChangePage, v, a, "showing a storage page");
    });
}
static std::vector<std::pair<int, int>> g_pageSizes;  // joiner: the host's pages
static bool RealPut(SharedGrid& g, const GCell& c) {
    Il2CppObject* item = FromText(c.json, SG.itemType);
    g_putWhy = "it can't be read";
    if (!item || !RefAt(item, SG.offContents)) return false;
    GcHandle keep = il2cpp_gchandle_new(item, false);
    int *m = (int*)((char*)item + SG.offMin), *z = (int*)((char*)item + SG.offSize);
    m[0] = c.x, m[1] = c.y, z[0] = c.w, z[1] = c.h;
    bool ok = false;
    if (g.pod) {
        Il2CppObject* grid = PodGrid(g, c.page);
        int* size = grid ? (int*)((char*)grid + SG.offGridSize) : nullptr;
        g_putWhy = !grid ? "there's no such part" : c.x + c.w > size[0] || c.y + c.h > size[1] ? "it's too big there" : "the game didn't make it";
        ok = grid && c.x + c.w <= size[0] && c.y + c.h <= size[1] && PlaceInOpen(grid, item);
    } else if (!EcoMayWrite()) {
        g_putWhy = "this isn't the shared save";
    } else {
        int n = 0;
        ListAt(InvPages(), 0, &n);
        bool fresh = c.page >= n;
        while (c.page >= n) {
            std::pair<int, int> z = (size_t)n < g_pageSizes.size() ? g_pageSizes[n] : g_pageSizes.empty() ? std::make_pair(12, 8) : g_pageSizes[0];
            if (!GrowPages((size_t)n + 1, z.first, z.second)) break;
            n++;
        }
        g_putWhy = c.page >= n ? "there's no such page" : "the page didn't take it";
        ok = ListAdd(PageItems(ListAt(InvPages(), c.page, &n)), item);
        if (ok) {
            if (fresh) ShowPageCount();
            bool shown = true;
            for (Il2CppObject* grid : OpenGrids(c.page)) shown &= PlaceInOpen(grid, item);
            if (!shown) ShowPageAgain(c.page);  // or the game would save the page without it
            InvDirty();
        }
    }
    il2cpp_gchandle_free(keep);
    return ok;
}
static void RealDrop(SharedGrid& g, int page, int x, int y) {
    if (g.pod) {
        if (Il2CppObject* grid = PodGrid(g, page)) DropFromOpen(grid, x, y);
        return;
    }
    if (!EcoMayWrite()) return;
    int n = 0;
    Il2CppObject* items = PageItems(ListAt(InvPages(), page, &n));
    ListAt(items, 0, &n);
    for (int i = n - 1; i >= 0; i--) {
        char* s = (char*)ListAt(items, i, &n);
        if (s && *(int*)(s + SG.offMin) == x && *(int*)(s + SG.offMin + 4) == y) ListRemoveAt(items, i);
    }
    for (Il2CppObject* grid : OpenGrids(page)) DropFromOpen(grid, x, y);
    InvDirty();
}
static void RealClear(SharedGrid&, const std::vector<std::pair<int, int>>& sizes) {  // joiner's stand-in only
    if (IsHost() || !EcoMayWrite()) return;
    Il2CppObject* pages = InvPages();
    int n = 0;
    ListAt(pages, 0, &n);
    while (n > 0 && ListRemoveAt(pages, n - 1)) ListAt(pages, 0, &n);
    g_pageSizes = sizes;
    for (size_t i = 0; i < sizes.size(); i++) GrowPages(i + 1, sizes[i].first, sizes[i].second);
    ShowPageAgain(-1);
    ShowPageCount(false);  // they're all empty still
}
static void RealPages(SharedGrid& g, std::vector<std::pair<int, int>>& sizes) {
    if (g.pod) return;
    Il2CppObject* pages = InvPages();
    int n = 0;
    ListAt(pages, 0, &n);
    if (IsHost()) {
        for (int i = 0; i < n; i++)
            if (char* p = (char*)ListAt(pages, i, &n)) sizes.push_back({*(int*)(p + SG.offPageSize), *(int*)(p + SG.offPageSize + 4)});
        return;
    }
    if (!EcoMayWrite()) return;
    g_pageSizes = sizes;
    for (size_t i = (size_t)n; i < sizes.size(); i++) GrowPages(i + 1, sizes[i].first, sizes[i].second);
    for (ListAt(pages, 0, &n); n > (int)sizes.size(); ListAt(pages, 0, &n)) {  // an empty overflow page went
        int k = 0;
        ListAt(PageItems(ListAt(pages, n - 1, &k)), 0, &k);
        if (k || !OpenGrids(n - 1).empty() || !ListRemoveAt(pages, n - 1)) break;
        ListAt(pages, 0, &n);
    }
    ShowPageCount(false);
}
static bool RealElsewhere(SharedGrid& g, const std::string& json) {
    bool bare = json.find("\"rectMin\"") == std::string::npos;
    Il2CppObject* item = bare ? nullptr : FromText(json, SG.itemType);
    Il2CppObject* contents = bare ? FromText(json, NA.compoundStateType) : RefAt(item, SG.offContents);
    if (!contents) return false;
    if (!g.pod) {
        bool ok = SG.offQueue && ListAdd(RefAt(InvComp(), SG.offQueue), contents);
        InvDirty();
        return ok;
    }
    std::vector<GEntry> now;
    RealRead(g, now);
    int *z = (int*)((char*)item + SG.offSize), w = z[0] > 0 ? z[0] : 1, h = z[1] > 0 ? z[1] : 1;
    for (int p = 0; p < 16; p++) {
        Il2CppObject* grid = PodGrid(g, p);
        if (!grid) break;
        int* size = (int*)((char*)grid + SG.offGridSize);
        for (int y = 0; y + h <= size[1]; y++)
            for (int x = 0; x + w <= size[0]; x++) {
                bool room = true;
                for (auto& e : now) room &= !GridHits(p, x, y, w, h, e);
                GCell c = {p, x, y, w, h};
                c.json = json;
                if (room) return RealPut(g, c);  // seen at the next look, and told
            }
    }
    if (g.bag) return SpillFromBag(g.bag, json);
    Il2CppObject* fac = TB.Facility ? SingletonOf(TB.Facility) : nullptr;
    return ListAdd(fac ? RefAt(fac, TB.offLoot) : nullptr, contents);
}
static void RealSend(SharedGrid& g, const std::string& body) {
    To to(GridBoss(g) ? g_to : g.pod ? LeadSlot() : SlotOf(0));
    Wr w;
    if (g.pod) {
        w.u8(NM_GRID);
        w.u32(g.bag), w.u32(0), w.u32(g_netLevel);
        if (!g.bag) w.f(g.pos.x), w.f(g.pos.y), w.f(g.pos.z);
    } else {
        w.u8(EC_GRID);
    }
    w.s += body;
    if (g.pod) MsgSend(w.s);
    else MsgSendBulk(w.s);
}
static GcHandle RealInHand(const std::string& name) {
    Il2CppObject* best = nullptr;
    for (int h = 0; h < 2; h++) {
        if (!UAlive(g_held[h].vrb) || !UAlive(g_held[h].storable)) continue;
        uint32_t d = 0, o = 0;
        char nm[64] = "";
        ItemIdentity(g_held[h].storable, &d, &o, nm, sizeof(nm));
        size_t n = strlen(nm);
        if (n && name.size() >= n && !name.compare(name.size() - n, n, nm)) best = g_held[h].vrb;
    }
    return best ? il2cpp_gchandle_new(best, false) : 0;
}
static Il2CppObject* StoredEntry(Il2CppObject* grid, Il2CppObject* storable, int* count) {
    Il2CppObject* list = RefAt(grid, EA.offStored);
    ListAt(list, 0, count);
    for (int i = 0; i < *count; i++) {
        char* s = (char*)ListAt(list, i, count);
        if (s && *(Il2CppObject**)(s + SG.offGsStorage + SG.offStStorable) == storable) return (Il2CppObject*)s;
    }
    return nullptr;
}
static std::vector<SharedGrid>& BagGrids();  // bags.inc
static bool RealWaiting(SharedGrid& g, const GEntry& e) {
    std::vector<Il2CppObject*> open;
    auto look = [&](SharedGrid& q) {
        for (auto& c : q.cells)
            if (c.pend == GP_TAKE && c.taken) open.push_back(il2cpp_gchandle_get_target(c.taken));
    };
    look(g_store);
    for (auto& q : g_pods) look(q);
    for (auto& q : BagGrids()) look(q);
    for (auto& n : g_net)
        if (Unanswered(n)) open.push_back(n.key);
    if (open.empty()) return false;
    std::vector<Il2CppObject*> grids;
    if (g.pod) grids.push_back(PodGrid(g, e.page));
    else grids = OpenGrids(e.page);
    for (Il2CppObject* grid : grids) {
        Il2CppObject* list = RefAt(grid, EA.offStored);
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n; i++) {
            char* s = (char*)ListAt(list, i, &n);
            if (!s || *(int*)(s + SG.offGsMin) != e.x || *(int*)(s + SG.offGsMin + 4) != e.y) continue;
            Il2CppObject* v = StorableVrb(*(Il2CppObject**)(s + SG.offGsStorage + SG.offStStorable));
            for (Il2CppObject* o : open)
                if (v && UAlive(o) && (o == v || KeyVrb(o) == KeyVrb(v))) return true;
        }
    }
    return false;
}
static uint32_t RealIdOf(GcHandle h) {
    Il2CppObject* v = il2cpp_gchandle_get_target(h);
    NetItem* n = UAlive(v) ? NetByKey(v) : nullptr;
    if (!n && UAlive(v)) n = NetByKey(KeyVrb(v));
    return n && n->mine ? n->id : 0;
}
// 134: it couldn't go into the host's storage: at your right hand again
static void RealGiveBack(SharedGrid&, const std::string& json) {
    const bool bare = json.find("\"rectMin\"") == std::string::npos;
    Il2CppObject* item = bare ? nullptr : FromText(json, SG.itemType);
    const std::string js = bare ? json : item ? ToText(RefAt(item, SG.offContents), NA.compoundStateType) : std::string();
    Il2CppObject *pl = g_trayPlayer, *key = nullptr;
    if (js.empty() || !UAlive(pl)) {
        LOG("storage: %s couldn't be given back to you (134)", GridItemName(json).c_str());
        return;
    }
    RestoreItem(js, ReadHandPose(pl, 1, U.mPlayerRight), &key);
    if (key) NetRegister(key, nullptr, "the host doesn't let others use the storage");
    LOG("storage: %s %s (134)", GridItemName(json).c_str(), key ? "is back at your right hand" : "couldn't be given back to you");
}
static std::vector<std::string> g_looseBack;  // 134: what you left lying in the Hub: it lies there again when you come back
static void LooseBackFrame(double now) {
    static double at = 0;
    if (g_looseBack.empty() || now - at < 0.25) return;
    at = now;
    if (!EC.swapped) return g_looseBack.clear();
    if (now - EC.sceneSince < 4.0 || g_here.loading || !InHub() || !UAlive(g_trayPlayer)) return;
    const std::string js = g_looseBack.back();
    g_looseBack.pop_back();
    RealGiveBack(g_store, js);
}
static void RealRefuse(uint32_t id) {
    NetItem* n = NetById(id);
    if (!n || MadeHere(id)) return;
    if (n->mine) VoidItem(id);  // you grabbed it out of their hand in the same moment
    else RemoveNet(id, true);   // their game takes it away too, when it hears the no
}
// Out of the storage, tube or bag it was put into (the object goes with it)
static bool OutOfGrid(Il2CppObject* v) {
    Il2CppObject* st = UAlive(v) && NA.offInStorage ? KeyStorable(v) : nullptr;
    Il2CppObject* in = st ? RefAt(st, NA.offInStorage) : nullptr;
    const char* cn = in ? il2cpp_class_get_name(il2cpp_object_get_class(in)) : nullptr;
    if (!cn || strcmp(cn, "GridStorage") || !UAlive(in) || !SG.podOk) return false;
    int n = 0;
    char* s = (char*)StoredEntry(in, st, &n);
    if (!s) return false;
    int* m = (int*)(s + SG.offGsMin);
    DropFromOpen(in, m[0], m[1]);
    return true;
}
static void RealDestroy(GcHandle h) {
    Il2CppObject* v = il2cpp_gchandle_get_target(h);
    if (!UAlive(v)) return;
    ForceDropKey(v);
    if (OutOfGrid(v)) return;  // put into something meanwhile
    if (BunchFix() && InBundle(v)) LeaveBundle(KeyGo(v));  // 99: only it, not the bunch it's in
    DestroyWhole(v);
}

// You grabbed it just as the friend put it away or used it up: theirs counts, yours goes, wherever you have it by now
static void VoidItem(uint32_t id) {
    NetItem* n = NetById(id);
    if (!n || !UAlive(n->key)) return;
    NLOG("your friend had already put %s away: yours goes", NN(*n));
    GcHandle h = il2cpp_gchandle_new(n->key, false);
    RemoveNet(id, false);
    RealDestroy(h);
    il2cpp_gchandle_free(h);
}

// None, if one of them is of something of yours
static bool InSomeGrid(Il2CppObject* key) {
    Il2CppObject* st = NA.offInStorage ? KeyStorable(KeyVrb(key)) : nullptr;
    return st && RefAt(st, NA.offInStorage);
}
static int FriendsSeeds(const std::vector<int32_t>& seeds) {
    int theirs = 0;
    if (SeedsOff()) return 0;
    for (int32_t s : seeds) {
        if (!s) continue;
        if (SeedNoted(g_seedsIn, s)) return 0;
        bool is = SeedNoted(g_seedsLost, s);
        for (auto& n : g_net) {
            if (n.seed != s || n.lookalike) continue;
            if (n.mine) return 0;
            // : held against the machine, the copy of the gun went back in here, and in the third one's game
            is |= UAlive(n.key) && (InSomeGrid(n.key) || (KeptByPeer(n) && PieceOn("SEEDHELD_OFF")));
        }
        theirs += is;
    }
    return theirs;
}
static std::vector<int32_t> SeedsIn(const std::string& json) {
    std::vector<int32_t> l;
    J j;
    J* c = JParse(json, &j) ? j.get("contents") : nullptr;
    J* ob = c ? c->get("Objects") : nullptr;
    if (ob && ob->t == 'a')
        for (auto& o : ob->a)
            if (J* s = o.get("InstanceSeed")) l.push_back((int32_t)strtoll(s->v.c_str(), nullptr, 10));
    return l;
}
static void SeedsTaken(const std::string& json) {
    if (SeedsOff() || g_seedsIn.empty()) return;
    for (int32_t s : SeedsIn(json)) for (size_t i = g_seedsIn.size(); i-- > 0;) if (g_seedsIn[i].seed == s) g_seedsIn.erase(g_seedsIn.begin() + (long)i);
}
static bool RealFriends(const std::string& json) { return FriendsSeeds(SeedsIn(json)) > 0; }
static int32_t SeedOfKey(Il2CppObject* key) {
    Il2CppObject *go = NA.serRootType ? KeyGo(key) : nullptr, *sr = UAlive(go) ? GetComponent(go, NA.serRootType) : nullptr;
    static size_t off = 0;
    if (sr && !off) off = FieldOff(il2cpp_object_get_class(sr), "_instanceSeed");
    return sr && off ? *(int32_t*)((char*)sr + off) : 0;
}
static void SeedsFrame() {  // a component is asked for once per object
    if (SeedsOff()) return;
    for (auto& n : g_net) {
        const bool there = !n.lookalike && UAlive(n.key);
        if (there && n.seedOf == n.key && n.seed) continue;
        if (n.seed && n.seedOf != n.key && !n.mine) NoteSeed(g_seedsLost, n.seed);
        if (n.seed && !there && !n.mine) NoteSeed(g_seedsLost, n.seed);
        if (there && n.seedOf == n.key && g_netFrameNo % 64) continue;  // it has none yet
        n.seed = there ? SeedOfKey(n.key) : 0;
        n.seedOf = there ? n.key : nullptr;
    }
}
static std::unordered_map<int, double> g_pageShown;  // when a storage machine last showed a page
// What a page got that nobody here put there: its object may be long gone (SWALLOWSEED_OFF)
static void SeedSwallowed(SharedGrid& g, std::vector<GEntry>& out) {
    if (SeedsOff() || g.pod || (GridBoss(g) && !g.told)) return;
    bool any = !g_seedsLost.empty();
    for (auto& n : g_net) any |= !n.mine && n.seed;
    if (!any) return;
    const double now = NowSec();
    Il2CppObject* pages = InvPages();
    int np = 0;
    ListAt(pages, 0, &np);
    for (auto& p : g_pageShown) {
        if (now - p.second > 10.0 || p.first < 0 || p.first >= np) continue;
        Il2CppObject* items = PageItems(ListAt(pages, p.first, &np));
        int n = 0;
        ListAt(items, 0, &n);
        for (int i = 0; i < n; i++) {
            char* s = (char*)ListAt(items, i, &n);
            if (!s) continue;
            const int* m = (int*)(s + SG.offMin);
            const uint32_t count = ObjectCount((Il2CppObject*)s);
            const uint64_t ident = SeedOf((Il2CppObject*)s);
            bool known = false;
            for (auto& c : g.cells) known |= !c.away && c.page == p.first && c.x == m[0] && c.y == m[1] && c.ident == ident && c.count == count;
            for (auto& e : out) known |= e.page == p.first && e.x == m[0] && e.y == m[1];
            if (known) continue;
            std::vector<int32_t> seeds;
            for (int k = 0, nk = (int)count; k < nk && k < 64; k++) seeds.push_back((int32_t)SeedAtOf((Il2CppObject*)s, k, &nk));
            const int theirs = FriendsSeeds(seeds);
            if (!theirs) continue;
            LOG("105: storage: a copy of your friend's thing was on page %d (%d, %d), %d of its %d parts theirs: known by its number", p.first + 1, m[0], m[1], theirs, (int)count);
            out.push_back({p.first, m[0], m[1], 1, 1, 1u + (count > (uint32_t)theirs), 0, i});
        }
    }
}

// Not known how
struct BagIn { int page, x, y; GcHandle st; };
struct BagLeft { GcHandle st; std::string json, name; double at; uint32_t scene; };
static std::vector<BagIn> g_bagsIn;
static std::vector<BagLeft> g_bagsLeft;
static bool BagLostOff() {
    static const bool off = TEST_SWITCH("BAGLOST_OFF");
    return off;
}
static void NoteBagIn(Il2CppObject* st, int page, int x, int y) {
    if (BagLostOff() || !SG.offStBag || !UAlive(RefAt(st, SG.offStBag))) return;
    for (size_t i = g_bagsIn.size(); i-- > 0;) {
        BagIn& b = g_bagsIn[i];
        Il2CppObject* o = il2cpp_gchandle_get_target(b.st);
        if (o == st && b.page == page && b.x == x && b.y == y) return;
        if (o == st || (b.page == page && b.x == x && b.y == y)) il2cpp_gchandle_free(b.st), g_bagsIn.erase(g_bagsIn.begin() + (long)i);
    }
    if (g_bagsIn.size() < 64) g_bagsIn.push_back({page, x, y, il2cpp_gchandle_new(st, false)});
}
static void RealVanished(SharedGrid& g, const GCell& c) {
    if (g.pod || BagLostOff()) return;
    for (size_t i = 0; i < g_bagsIn.size(); i++) {
        if (g_bagsIn[i].page != c.page || g_bagsIn[i].x != c.x || g_bagsIn[i].y != c.y) continue;
        g_bagsLeft.push_back({g_bagsIn[i].st, c.json, c.name, NowSec(), ActiveSceneHash()});
        g_bagsIn.erase(g_bagsIn.begin() + (long)i);
        return;
    }
}
// Is there one with that number anywhere else that's known: shared, or on a page?
static bool BagElsewhere(const BagLeft& b) {
    const std::vector<int32_t> seeds = SeedsIn(b.json);
    bool any = false;
    for (int32_t s : seeds) {
        if (!s) continue;
        any = true;
        for (auto& n : g_net)
            if (n.seed == s && UAlive(n.key)) return true;
        for (auto& c : g_store.cells)
            if (!c.away && c.json.find("\"InstanceSeed\":" + std::to_string(s)) != std::string::npos) return true;
    }
    return !any;  // no number: it can't be told
}
static void BagsLeftFrame(double now) {
    for (size_t i = 0; i < g_bagsLeft.size();) {
        BagLeft& b = g_bagsLeft[i];
        const bool moved = b.scene != ActiveSceneHash() || g_here.loading;  // it's made anew over there
        if (!moved && now - b.at < 1.0) { i++; continue; }
        Il2CppObject* st = il2cpp_gchandle_get_target(b.st);
        Il2CppObject* v = UAlive(st) ? StorableVrb(st) : nullptr;
        if (moved) {}
        else if (v) {
            const Vec3 p = GetPos(KeyTransform(v));
            LOG("105: %s left the storage a second ago: it's %s, at (%.1f, %.1f, %.1f)%s", b.name.c_str(), InAHand(KeyVrb(v)) ? "in a hand" : InSomeGrid(v) ? "put away" : "loose or worn",
                p.x, p.y, p.z, NetByKey(v) || NetByKey(KeyVrb(v)) ? "" : ", not shared");
        } else if (BagElsewhere(b)) {
            LOG("105: %s left the storage a second ago and was made anew elsewhere", b.name.c_str());
        } else {
            const bool back = GridBoss(g_store) && g_store.on && EcoMayWrite() && g_gridOps.elsewhere(g_store, b.json);
            LOG("105: %s left the storage a second ago and is NOWHERE: %s", b.name.c_str(), back ? "back into the storage as it was" : "it couldn't be put back");
        }
        il2cpp_gchandle_free(b.st);
        g_bagsLeft.erase(g_bagsLeft.begin() + (long)i);
    }
}

// The cells our copies of the friend's things went into
static void RealSwallowed(SharedGrid& g, std::vector<GEntry>& out) {
    bool any = false;
    for (auto& n : g_net) any |= !n.mine && !n.lookalike;
    any |= !g_goneCopies.empty();
    auto look = [&](Il2CppObject* grid, int page) {
        Il2CppObject* list = UAlive(grid) ? RefAt(grid, EA.offStored) : nullptr;
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n; i++) {
            char* s = (char*)ListAt(list, i, &n);
            Il2CppObject* st = s ? *(Il2CppObject**)(s + SG.offGsStorage + SG.offStStorable) : nullptr;
            if (!UAlive(st)) continue;
            NoteInGrid(st);
            if (!g.pod) NoteBagIn(st, page, *(int*)(s + SG.offGsMin), *(int*)(s + SG.offGsMin + 4));
            if (!any) continue;
            Il2CppObject* v = StorableVrb(st);
            NetItem* k = NetByKey(v);
            if (!k) k = NetByKey(KeyVrb(v));
            if (!k) {  // one that was stacked onto what lay there
                for (auto& c : g_net)
                    if (!c.mine && !c.lookalike && UAlive(c.key) && v && KeyVrb(c.key) == KeyVrb(v)) k = &c;
            }
            if (!k && (RecentlyGoneCopy(v) || RecentlyGoneCopy(KeyVrb(v)))) {  // let go of just now: still the friend's
                int* m = (int*)(s + SG.offGsMin);
                out.push_back({page, m[0], m[1], 1, 1, 1, 0, i});
                continue;
            }
            if (!k || k->mine) continue;
            Il2CppObject* stuck[16];  // is there something else in it that isn't the friend's?
            uint32_t others = k->key != v && k->key != KeyVrb(v) ? 1 : 0;
            for (int q = 0, ns = StuckBodies(KeyVrb(v), stuck, 16); q < ns; q++) {
                NetItem* o = NetByKey(stuck[q]);
                others += o ? o->mine : !IsOurCopyObject(KeyGo(stuck[q]));
            }
            int* m = (int*)(s + SG.offGsMin);
            out.push_back({page, m[0], m[1], 1, 1, 1 + others, 0, i});
        }
    };
    if (g.pod) {
        for (int p = 0; p < 16; p++) {
            Il2CppObject* grid = PodGrid(g, p);
            if (!grid) return;
            look(grid, p);
        }
    } else {
        EachInVentO([&](Il2CppObject* v) {
            int page = *(int*)((char*)v + EA.offShowing);
            if (page >= 0) g_pageShown[page] = NowSec();
            if (page >= 0 && !*((bool*)v + EA.offChanging)) look(RefAt(v, EA.offGrid), page);
        });
        SeedSwallowed(g, out);
    }
}

// Something touches the open storage: what isn't held, it takes in
static void hk_ThrownIn(Il2CppObject* self, Il2CppObject* collider, const MethodInfo* mi) {
    NetItem* n = UAlive(collider) ? NetItemAt(CallObj0(H.mCompTransform, collider)) : nullptr;
    static bool called = false;
    if (!called) called = true, LOG("storage: something touched it (this can tell whose it is)");
    if (!n && UAlive(collider) && GoneCopyAt(CallObj0(H.mCompTransform, collider))) return;  // the friend's, let go of just now
    if (n && !n->mine) {
        static uint32_t last = 0;
        if (last != n->id) {
            last = n->id;
            NLOG("storage: your friend's %s touched it; it stays outside", NN(*n));
        }
        return;
    }
    if (g_cfg.mode == Config::JOIN && !HostLetsStorage()) {
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("storage: it takes in nothing of yours: the host doesn't let others use it (134)");
        return;
    }
    orig_ThrownIn(self, collider, mi);
}

static void HideShopBoxes(std::vector<Il2CppObject*>& off);  // stores.inc
// Our copies of the friend's things, out of the way while the game writes down what lies around. ours
static void HideCopies(std::vector<Il2CppObject*>& off, bool ours = false) {
    HideShopBoxes(off);
    for (auto& n : g_net) {
        if (ours && MadeHere(n.id) && n.kind == NK_WORLD && !n.stored) continue;
        Il2CppObject* go = !n.mine && !n.lookalike ? KeyGo(n.key) : nullptr;
        if (!UAlive(go) || !GoActive(go)) continue;
        SetActive(go, false);
        off.push_back(go);
    }
}
static void ShowCopies(const std::vector<Il2CppObject*>& off) {
    for (Il2CppObject* go : off)
        if (UAlive(go)) SetActive(go, true);
}
// The game loses the window: it notes what lies around, and puts it back at the next start
static void hk_AppPause(Il2CppObject* self, bool b, const MethodInfo* mi) {
    std::vector<Il2CppObject*> off;
    HideCopies(off);
    orig_AppPause(self, b, mi);
    ShowCopies(off);
}
static void hk_AppFocus(Il2CppObject* self, bool b, const MethodInfo* mi) {
    std::vector<Il2CppObject*> off;
    HideCopies(off);
    orig_AppFocus(self, b, mi);
    ShowCopies(off);
}

// Leaving the Hub, the game puts everything that lies around into the storage
static void hk_StoreLoose(Il2CppObject* self, const MethodInfo* mi) {
    if (EcoHubAgain()) {  // 125: from before the host's save was here: not theirs
        LOG("the Hub is loaded again: what lay around in it isn't put into the host's storage");
        return;
    }
    std::vector<Il2CppObject*> off;
    const bool mayNot = !HostLetsStorage();
    HideCopies(off, mayNot && IsHost());
    if (EcoJoined()) {  // what was never shared lies in the host's game too, and is stored there
        std::vector<Il2CppObject*> loose = AllOf(IT.storableType);
        for (Il2CppObject* st : loose) {
            Il2CppObject* v = UAlive(st) && !(NA.offInStorage && RefAt(st, NA.offInStorage)) ? StorableVrb(st) : nullptr;
            if (!UAlive(v)) continue;
            NetItem *n = NetByKey(v), *root = NetByKey(KeyVrb(v));
            NetItem* mine = n && n->mine ? n : root && root->mine ? root : nullptr;
            if (mine && (!mayNot || MadeHere(mine->id))) continue;  // 134: the host's own things are stored by the host's game
            Il2CppObject* go = CallObj0(H.mCompGameObject, st);
            if (!UAlive(go) || !GoActive(go)) continue;
            SetActive(go, false);
            off.push_back(go);
        }
    }
    Il2CppObject* queue = SG.ok ? RefAt(InvComp(), SG.offQueue) : nullptr;
    int before = 0, after = 0;
    ListAt(queue, 0, &before);
    orig_StoreLoose(self, mi);
    ListAt(queue, 0, &after);
    ShowCopies(off);
    for (int i = after - 1, n; i >= before; i--) if (HomeThing(ToText(ListAt(queue, i, &n), NA.compoundStateType))) ListRemoveAt(queue, i), after--;
    std::string what;  // 105: which
    for (int i = before, n; i < after && i < before + 24; i++) {
        what += std::string(what.empty() ? "" : ", ") + GridItemName(ToText(ListAt(queue, i, &n), NA.compoundStateType));
    }
    if (!what.empty()) LOG("105: leaving, put away: %s", what.c_str());
    int told = 0;
    if (!IsHost() && g_store.on && EcoJoined())
        for (int i = after - 1, n; i >= before; i--) {
            std::string js = ToText(ListAt(queue, i, &n), NA.compoundStateType);
            if (js.empty()) continue;
            if (mayNot) {  // 134: not into the host's storage
                if (g_looseBack.size() < 60) g_looseBack.push_back(js);
                ListRemoveAt(queue, i);
                continue;
            }
            Wr w = GridMsg(g_store, GO_DUMP);
            w.str(js);
            g_gridOps.send(g_store, w.s);
            ListRemoveAt(queue, i);
            told++;
        }
    if (after > before || !off.empty())
        LOG("leaving: %d loose thing(s) go into the storage%s; %d that aren't yours don't", after - before, told ? " (the host's)" : "", (int)off.size());
    if (!g_looseBack.empty()) LOG("leaving: %d thing(s) of yours lie in the Hub again when you're back: the host doesn't let others use the storage (134)", (int)g_looseBack.size());
}

// 134: a guest who may not use the storage can't reach into it either: the game's own lock, as while a page slides
static bool g_storeLocked = false;
static void LockGrid(Il2CppObject* grid, bool lock, bool sliding, bool room) {
    bool *add = (bool*)((char*)grid + SG.offMayAdd), *take = (bool*)((char*)grid + SG.offMayTake);
    if (lock) *add = *take = false;
    else if (!sliding) *add = room, *take = true;  // sliding: the game opens it itself, InVentO.UpdateChangingPage
}
static void StoreLockFrame() {
    static const bool off = TEST_SWITCH("STORELOCK_OFF");
    const bool lock = !off && g_cfg.mode == Config::JOIN && PeerLive() && !HostLetsStorage();
    if ((!lock && !g_storeLocked) || !SG.offMayAdd || !SG.offMayTake) return;
    EachInVentO([&](Il2CppObject* v) {
        Il2CppObject* grid = RefAt(v, EA.offGrid);
        if (!UAlive(grid)) return;
        const bool room = lock || !SG.mValidPages || *(int*)((char*)v + EA.offShowing) < ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(SG.mValidPages))(v, SG.mValidPages);
        LockGrid(grid, lock, *((bool*)v + EA.offChanging), room);
    });
    if (lock != g_storeLocked) LOG("storage: %s (134)", lock ? "locked for you: the host doesn't let you use it" : "open for you again");
    g_storeLocked = lock;
}

// Something shared that went into a shared grid is the grid's now
static void GridsTakeItems() {
    std::vector<void*> grids;
    if (g_store.on) EachInVentO([&](Il2CppObject* v) { grids.push_back(RefAt(v, EA.offGrid)); });
    for (auto* l : {&g_pods, &BagGrids()}) for (auto& g : *l)
        for (int p = 0; g.on && p < 16; p++) {
            Il2CppObject* grid = PodGrid(g, p);
            if (!grid) break;
            grids.push_back(grid);
        }
    if (grids.empty() || !NA.offInStorage) return;
    for (size_t i = 0; i < g_net.size();) {
        NetItem& n = g_net[i];
        Il2CppObject* st = n.mine && !Unanswered(n) && !n.heldLocal && UAlive(n.key) ? KeyStorable(KeyVrb(n.key)) : nullptr;
        void* in = st ? RefAt(st, NA.offInStorage) : nullptr;
        bool is = false;
        for (void* g : grids) is |= in && g == in;
        if (!is) {
            i++;
            continue;
        }
        NoteSeed(g_seedsIn, n.seed);
        SendSmall(NM_GONE, n.id, n.epoch);
        FreeCopy(n, false);
        g_net.erase(g_net.begin() + i);
    }
}

static void GridMessage(const std::string& body) {  // the storage's
    if (!GridHeard(g_store)) return;
    if (body.size() >= 5 && (uint8_t)body[0] == GO_RESET) g_store.in.clear();
    GridWaits(g_store, body);
}
static void GridsResolve() {
    if (SG.tried) return;
    g_gridOps = {RealReady, RealRead, RealJson, RealPut, RealDrop, RealClear, RealPages, RealElsewhere, RealSend, RealInHand, RealDestroy, RealSwallowed,
                 RealWaiting, RealIdOf, RealRefuse, RealGiveBack, RealFriends, RealVanished};
    ResolveGrids();
    if (SG.tried) ResolveBags();
}
static bool StorageIsGrid() {
    GridsResolve();
    return SG.ok;
}
static void StorageStarts() {  // host: the friend works on our save now
    GridsResolve();
    if (!SG.ok) return;
    if (g_store.on && OtherGuests()) TellGridTo(g_store, g_who);
    else StartGrid(g_store);
}
static bool PodStartsOver(const SharedGrid& g, bool arrived, bool newHere) { return newHere || !g.on || arrived; }
// ...`may`: it's there and can be told about now
static void GridTell(SharedGrid& g, bool may, bool arrived) {
    const uint32_t scene = ActiveSceneHash();
    int here = 0, fresh = 0;
    EachFriend([&] {
        if (PeerLive() && g_remote.sceneHash != scene) g.with[g_who] = 0;  // a short break changes nothing
        else if (PeerLive() && E.peerSession) here |= 1 << g_who, fresh |= (g.with[g_who] != E.peerSession) << g_who;
    });
    if (!may || !here || !PodStartsOver(g, arrived, fresh)) return;
    EachFriend([&] { if (here >> g_who & 1) g.with[g_who] = E.peerSession; });
    if (arrived || !g.on || fresh == here) return StartGrid(g);
    for (int s = 1; s < kMaxPlayers; s++)
        if (fresh >> s & 1) TellGridTo(g, s);
}
static void OnBagGrid(uint32_t id, const std::string& body);  // bags.inc
static void BagsFrame(double now);
static void OnPodGrid(Rd& r, const std::string& msg, uint32_t bag) {
    if (bag) {
        OnBagGrid(bag, msg.substr(r.o));
        return;
    }
    Vec3 at;
    at.x = r.f(), at.y = r.f(), at.z = r.f();
    if (r.bad || !SG.podOk) return;
    std::string body = msg.substr(r.o);
    for (auto& g : g_pods) {
        float x = at.x - g.pos.x, y = at.y - g.pos.y, z = at.z - g.pos.z;
        if (x * x + y * y + z * z > 0.25f) continue;
        if (!GridHeard(g)) return;
        if (!body.empty() && (uint8_t)body[0] == GO_ASK) {  // 22: they missed who decides here
            if (GridBoss(g)) g.with[g_who] = 0;
            return;
        }
        if (!body.empty() && (uint8_t)body[0] == GO_RESET) g.in.clear();
        GridWaits(g, body);
        return;
    }
    SharedGrid g;  // not looked for yet: the place is corrected when it's found
    g.pod = true;
    g.pos = at;
    g.in.push_back(body);
    if (g_pods.size() < 32) g_pods.push_back(g);
}

// Their game is new, and what was on its way to the old one is lost
static void GridsOnPeerInstance() {
    for (auto& g : g_pods) g.with[g_who] = 0;
    for (auto& g : BagGrids()) g.with[g_who] = 0;
}

// ==== the same page for both ====
struct PageSeen { GcHandle h; int page; int applied; int want; };  // want: told while the page before was still sliding, or -1
static std::vector<PageSeen> g_pagesSeen;
static void TurnPageTo(size_t i, Il2CppObject* v, int page) {
    g_pagesSeen[i].applied = page;
    bool save = true;
    void* a[2] = {&page, &save};
    SafeInvoke(EA.mChangePage, v, a, "turning the storage's page");
    // 77: else the little squares still show the page before
    if (EA.mInterface && !TEST_SWITCH("PAGEDOTS_OFF")) SafeInvoke(EA.mInterface, v, nullptr, "showing which page it's on");
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("storage: your friend turned to page %d; so does yours", page + 1);
}
static bool PageSlides(Il2CppObject* v) {  // InVentO.ChangePage does nothing at all while a page slides
    static const bool off = TEST_SWITCH("PAGEWAIT_OFF");
    return !off && EA.offChanging && *(bool*)((char*)v + EA.offChanging) && *(int*)((char*)v + EA.offTarget) >= 0;
}
static void PagesFrame() {
    if (!EA.offTarget || !EA.mChangePage) return;
    static double last = 0;
    double now = NowSec();
    if (now - last < 0.1) return;
    last = now;
    std::vector<Il2CppObject*> vs;
    EachInVentO([&](Il2CppObject* v) { vs.push_back(v); });
    if (vs.size() != g_pagesSeen.size() || (vs.size() && il2cpp_gchandle_get_target(g_pagesSeen[0].h) != vs[0])) {
        for (auto& p : g_pagesSeen) il2cpp_gchandle_free(p.h);
        g_pagesSeen.clear();
        for (auto* v : vs) g_pagesSeen.push_back({il2cpp_gchandle_new(v, false), *(int*)((char*)v + EA.offTarget), -1, -1});
        return;
    }
    for (size_t i = 0; i < vs.size(); i++) {
        int page = *(int*)((char*)vs[i] + EA.offTarget);
        PageSeen& p = g_pagesSeen[i];
        if (page == p.page) {
            if (p.want < 0 || PageSlides(vs[i])) continue;
            const int want = p.want;
            p.want = -1;
            TurnPageTo(i, vs[i], want);
            continue;
        }
        p.page = page;
        bool told = page == p.applied;
        p.applied = -1;
        if (!told) p.want = -1;  // you turned it yourself since
        if (told && !IsHost()) continue;  // the host's: not sent back
        if (!PeerLive()) continue;
        QueueEvent(EV_PAGE, (uint32_t)page, (uint32_t)i | (uint32_t)vs.size() << 8, 0, 0, 0, 0);
        static int logs = 0;
        if (!told && LogMore(logs, 20)) LOG("storage: you turned to page %d; your friend's turns too", page + 1);
    }
}
static void OnPageEvent(const Ev& e) {
    size_t i = e.b & 0xff, n = e.b >> 8;
    std::vector<Il2CppObject*> vs;
    EachInVentO([&](Il2CppObject* v) { vs.push_back(v); });
    if (vs.size() != n || i >= n || g_pagesSeen.size() != n || e.a > 999) return;
    Il2CppObject* v = vs[i];
    int page = (int)e.a;
    g_pagesSeen[i].want = -1;
    if (*(int*)((char*)v + EA.offTarget) == page) return;
    if (PageSlides(v)) {
        g_pagesSeen[i].want = page;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("storage: your friend turned to page %d while yours still slides: right after that", page + 1);
        return;
    }
    TurnPageTo(i, v, page);
}

// each part says so in the log when it took longer than a frame has: 52
static void GridsFrame() {
    TIMED_D("save: storage");
    { SlowStep s("turning pages", "storage"); PagesFrame(); }
    if (!NA.ok || g_cfg.mode == Config::OFF) return;
    GridsResolve();
    double now = NowSec();
    g_gridWork = 0;
    LooseBackFrame(now);
    if (SG.ok) SeedsFrame(), BagsLeftFrame(now);
    if (SG.ok) {
        bool live = IsHost() ? EC.live && PeerLive() : EcoJoined() && PeerLive();
        if (!live && g_store.on) g_store.on = false, FreeCells(g_store);
        if (live || (!IsHost() && EC.swapped)) { SlowStep s("what's in it", "storage"); RunGrid(g_store, now); }
    }
    if (!SG.podOk) return;
    { SlowStep s("backpacks", "storage"); BagsFrame(now); }
    SlowStep pods("the loot tubes' contents", "storage");
    static uint32_t level = 0;
    if (level != g_netLevel) {
        level = g_netLevel;
        for (auto& g : g_pods) FreeCells(g);
        // what came before we got here is kept: OnPodGrid runs after the change was noticed
        std::vector<SharedGrid> early;
        for (auto& g : g_pods)
            if (!g.on && !g.in.empty()) early.push_back(g);
        g_pods.swap(early);
    }
    for (auto& t : g_tubes) {
        bool have = false;
        for (auto& g : g_pods) {
            float x = t.pos.x - g.pos.x, y = t.pos.y - g.pos.y, z = t.pos.z - g.pos.z;
            if (x * x + y * y + z * z < 0.25f) have = true, g.pos = t.pos;
        }
        if (have || g_pods.size() >= 32) continue;
        SharedGrid g;
        g.pod = true;
        g.pos = t.pos;
        g_pods.push_back(g);
    }
    bool together = PeerLive() && GroupSession() && g_remote.sceneHash == ActiveSceneHash();
    for (auto& g : g_pods) {
        GridRuled(g);
        const bool boss = GridBoss(g);
        Il2CppObject* box = PodBox(g);
        uint8_t state = 0;
        for (auto& t : g_tubes)
            if (t.pos.x == g.pos.x && t.pos.y == g.pos.y && t.pos.z == g.pos.z && box) state = TubeState(il2cpp_gchandle_get_target(t.h));
        bool here = state == TM_HERE && PodIsShared(box);
        bool arrived = here && !g.here;
        if (g.here && !here && g.on) {  // it's leaving: the last changes, and that's it
            if (box && together) ScanGrid(g, true);
            if (!boss) g.on = false, FreeCells(g);
        }
        g.here = here;
        if (!box && g.on) g.on = false, FreeCells(g);
        if (boss) {
            GridTell(g, here, arrived);
            // the pod is gone already, and they had just put something in: it counts
            while (!box && !g.in.empty()) {
                Rd r(g.in.front().s);
                uint8_t op = r.u8();
                r.u32(), r.u32();
                for (int i = 0; i < 5; i++) r.u8();
                r.u32();
                std::string js = op == GO_PUT ? r.str() : "";
                if (!js.empty() && !r.bad) {
                    Il2CppObject *item = FromText(js, SG.itemType), *fac = SingletonOf(TB.Facility);
                    bool ok = item && fac && ListAdd(RefAt(fac, TB.offLoot), RefAt(item, SG.offContents));
                    LOG("loot tube: your friend's last %s %s", GridItemName(js).c_str(), ok ? "counts too" : "couldn't be counted");
                }
                g.in.pop_front();
            }
        } else if (!box && now - g.inSince > 20.0) {
            g.in.clear();
        } else if (FriendsIn() > 1 && here && !g.on && g.in.empty() && together && now - g.since > 2.0) {
            g.since = now;
            Wr w;
            w.u8(GO_ASK);
            g_gridOps.send(g, w.s);
        }
        // leaving: the host still takes in what the joiner put there in time, but looks no more
        if (!here && boss && g.in.empty()) continue;
        if (box || g.in.empty()) RunGrid(g, now);
    }
    StoreLockFrame();
    static double last = 0;
    if (now - last > 0.1) { SlowStep s("taking in items", "storage"); last = now, GridsTakeItems(); }
}
