#include "headset_start.h"
#include <stdlib.h>
#include <string>
static int checks = 0, fails = 0;
static void Ok(bool ok, const char* what) { checks++, fails += !ok, printf("%s %s\n", ok ? "ok  " : "FAIL", what); }
static std::string R;
static void Put(std::string p, std::string t) {
    p = R + p;
    char b[1024];
    snprintf(b, sizeof(b), "%s", p.c_str());
    MakeFolders(b);
    FILE* f = fopen(p.c_str(), "wb");
    if (f) fwrite(t.data(), 1, t.size(), f), fclose(f);
}
static std::string Get(std::string p) {
    std::string s;
    if (FILE* f = fopen((R + p).c_str(), "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) s.append(b, n); fclose(f); }
    return s;
}
static SaveTaken Take() { return TakeSave((R + "/obb").c_str(), (R + "/files").c_str()); }
int main() {
    char t[] = "/tmp/h3startXXXXXX";
    R = mkdtemp(t);
    mkdir((R + "/obb").c_str(), 0770), mkdir((R + "/files").c_str(), 0770);
    SaveTaken a = Take();
    Ok(!a.there && !a.failed, "nothing to take: nothing happens");
    const std::string big(300001, 'x');
    Put("/obb/h3coop-save/files/SaveData/Profile1/PlayStats.json.gz", big), Put("/obb/h3coop-save/files/a.cfg", "a"), Put("/obb/h3coop-save/id.txt", "7");
    a = Take();
    Ok(a.there && a.files == 2 && !a.failed && Get("/files/SaveData/Profile1/PlayStats.json.gz") == big && Get("/files/a.cfg") == "a", "the save is taken over, whole");
    Put("/files/a.cfg", "played since");
    a = Take();
    Ok(a.already && Get("/files/a.cfg") == "played since", "a second start leaves it alone");
    Put("/obb/h3coop-save/id.txt", "8");
    a = Take();
    Ok(a.files == 2 && a.aside == 2 && Get("/files/a.cfg") == "a" && Get("/files/h3coop-before/a.cfg") == "played since", "another save: the one that's there goes aside, nothing is lost");
    Put("/obb/h3coop-save/id.txt", "9");
    if (geteuid()) {
        chmod((R + "/obb/h3coop-save/files/a.cfg").c_str(), 0);
        a = Take();
        Ok(a.failed == 1 && a.why == EACCES && Get("/files/h3coop-save-taken.txt") == "8", "a file it may not read: says so, and tries again next time");
        chmod((R + "/obb/h3coop-save/files/a.cfg").c_str(), 0600);
        a = Take();
        Ok(!a.failed && Get("/files/h3coop-save-taken.txt") == "9" && Get("/files/h3coop-before/a.cfg") == "played since", "...and then it works");
    }
    Ok(Get("/files/a.cfg.h3part").empty() && access((R + "/files/a.cfg.h3part").c_str(), F_OK) != 0, "no half files are left");
    printf("%d of %d checks passed\n", checks - fails, checks);
    return fails != 0;
}
