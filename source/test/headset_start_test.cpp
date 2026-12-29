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
// the game's package, as a folder
static const char* const kNames[] = {"Metadata/global-metadata.dat", "Resources/mscorlib.dll-resources.dat"};
static bool g_packBad = false;
static bool PName(void*, int i, char* o, size_t n) { return i < 2 && snprintf(o, n, "%s", kNames[i]) > 0; }
static long long PSize(void*, const char* f) { return (long long)Get(std::string("/apk/") + f).size(); }
static bool PCopy(void*, const char* f, int fd) { std::string s = Get(std::string("/apk/") + f); if (g_packBad) s.resize(s.size() / 2); return write(fd, s.data(), s.size()) == (ssize_t)s.size(); }
static bool PGuid(void*, char* o, size_t n) { snprintf(o, n, "%s", Get("/apk/guid").c_str()); return *o; }
static Unpacked Unp() { return UnpackEngine({nullptr, PName, PSize, PCopy, PGuid}, (R + "/files").c_str()); }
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
    // the engine's own files
    const std::string meta(700001, 'm');
    Put(std::string("/apk/") + kNames[0], meta), Put(std::string("/apk/") + kNames[1], "res"), Put("/apk/guid", "0123456789abcdef0123456789abcdef0123");
    Unpacked u = Unp();
    Ok(!u.bad && u.files == 2 && !u.there && Get("/files/il2cpp/Metadata/global-metadata.dat") == meta && Get("/files/il2cpp/unity.ver") == Get("/apk/guid"), "the engine's files are put in place, whole");
    Put("/files/il2cpp/il2cpp.usym", "made by Unity");
    u = Unp();
    Ok(u.there && !u.files && Get("/files/il2cpp/il2cpp.usym") == "made by Unity", "a second start leaves them alone");
    Put("/apk/guid", "another game version");
    u = Unp();
    Ok(!u.there && u.files == 2 && Get("/files/il2cpp/unity.ver") == "another game version" && Get("/files/il2cpp/il2cpp.usym").empty(), "another game version: all of them anew");
    unlink((R + "/files/il2cpp/" + kNames[1]).c_str());
    u = Unp();
    Ok(!u.there && u.files == 2 && Get("/files/il2cpp/Resources/mscorlib.dll-resources.dat") == "res", "one of them missing: anew");
    Put("/apk/guid", "a third"), g_packBad = true;
    u = Unp();
    Ok(u.bad == 1 && u.why == EIO && Get("/files/il2cpp/unity.ver").empty() && access((R + "/files/il2cpp/Metadata/global-metadata.dat.h3part").c_str(), F_OK) != 0, "one comes out short: says so, no mark, no half file");
    g_packBad = false;
    if (geteuid()) {  // a folder of an earlier install: not ours to write in or to empty
        Put("/files/il2cpp/Metadata/global-metadata.dat", "old");
        chmod((R + "/files/il2cpp/Metadata").c_str(), 0500), chmod((R + "/files/il2cpp").c_str(), 0500);
        u = Unp();
        Ok(!u.bad && u.moved && u.files == 2 && Get("/files/il2cpp/Metadata/global-metadata.dat") == meta && Get("/files/il2cpp-old-1/Metadata/global-metadata.dat") == "old", "a folder that isn't ours: moved aside, a new one made");
        chmod((R + "/files/il2cpp-old-1").c_str(), 0700), chmod((R + "/files/il2cpp-old-1/Metadata").c_str(), 0700);
    }
    Put("/obb/h3coop-save/files/il2cpp/unity.ver", "from another PC"), Put("/obb/h3coop-save/id.txt", "10");
    a = Take();
    Ok(!a.failed && Get("/files/il2cpp/unity.ver") == "a third", "the engine's files don't come with the save");
    printf("%d of %d checks passed\n", checks - fails, checks);
    return fails != 0;
}
