#include <sys/stat.h>
// Every text of the mod's own menus goes through here
struct TextHash { size_t operator()(const char* s) const { size_t h = 1469598103934665603ull; while (*s) h = (h ^ (uint8_t)*s++) * 1099511628211ull; return h; } };
struct TextSame { bool operator()(const char* a, const char* b) const { return !strcmp(a, b); } };
static std::unordered_map<const char*, const char*, TextHash, TextSame> g_texts;
static const char* TextKeep(std::string s) {  // never freed: a menu may still be holding the last one
    for (char& c : s)
        if (c == '|') c = '\n';
    return strdup(s.c_str());
}
static void TextsRead(FILE* f) {
    g_texts.clear();
    char l[1024];
    std::string key;
    int lines = 0;
    while (fgets(l, sizeof(l), f) && ++lines < 4000) {
        std::string s = l;
        if (lines == 1 && !s.compare(0, 3, "\xEF\xBB\xBF")) s.erase(0, 3);  // Notepad's mark
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
        for (char& c : s)
            if ((unsigned char)c < 32) c = ' ';
        if (s.empty() || s[0] == '#') continue;
        if (s[0] == '[' && s.back() == ']') key = s.substr(1, s.size() - 2);
        else if (!key.empty()) {
            if (s != key) g_texts[TextKeep(key)] = TextKeep(s);
            key.clear();
        }
    }
    LOG("menu texts: %d changed by h3coop-texts.txt", (int)g_texts.size());
}
static void TextsLook() {
    static double next = 0;
    static long long was = 0;
    const double now = NowSec();
    if (g_settingsLocked || now < next || !g_dataDir[0]) return;
    next = now + 2;
    const std::string path = std::string(g_dataDir) + "/h3coop-texts.txt";
    struct stat st;
    const long long is = stat(path.c_str(), &st) ? 0 : (long long)st.st_mtime * 1000003 + (long long)st.st_size + 1;
    if (is == was) return;
    was = is;
    FILE* f = is ? fopen(path.c_str(), "rb") : nullptr;
    if (!f) return void(g_texts.clear());
    TextsRead(f);
    fclose(f);
}
static const char* TX(const char* s) {
    TextsLook();
    if (g_texts.empty()) return s;
    auto it = g_texts.find(s);
    return it == g_texts.end() ? s : it->second;
}
static std::string TF(const char* s, std::initializer_list<std::string> with) {
    std::string r;
    for (const char* p = TX(s); *p; p++) {
        if (p[0] == '{' && p[1] >= '1' && p[1] <= '9' && p[2] == '}') {
            if ((size_t)(p[1] - '1') < with.size()) r += *(with.begin() + (p[1] - '1'));
            p += 2;
        } else r += *p;
    }
    return r;
}
// Where a player is, as it's sent: only shown in other words here
static std::string TextPlace(const std::string& p) {
    if (p == "Hub") return TX("Hub");
    if (p == "Hub - until the next level") return TX("Hub - until the next level");
    if (p == "Between two levels") return TX("Between two levels");
    if (p == "In the menu") return TX("In the menu");
    if (!p.compare(0, 11, "Facility - ")) return TF("Facility - {1}", {p.substr(11)});
    if (!p.compare(0, 10, "Sandbox - ")) return TF("Sandbox - {1}", {p.substr(10)});
    if (!p.compare(0, 12, "Challenge - ")) return TF("Challenge - {1}", {p.substr(12)});
    return p;
}
