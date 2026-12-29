// The first thing on a real headset (libmain_shim.cpp, built with -DHEADSET): the player's save
// Android gives every installed game an identity of its own, and a reinstalled one a new one
#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct SaveTaken { int files = 0, aside = 0, failed = 0, why = 0; bool there = false, already = false; };

static bool JoinPath(char* out, size_t n, const char* a, const char* b) { return (size_t)snprintf(out, n, "%s/%s", a, b) < n; }

static bool CopyFile(const char* from, const char* to) {  // whole or not at all
    char part[1100];
    if ((size_t)snprintf(part, sizeof(part), "%s.h3part", to) >= sizeof(part)) return errno = ENAMETOOLONG, false;
    int in = open(from, O_RDONLY | O_CLOEXEC), out = in < 0 ? -1 : open(part, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0660);
    bool ok = in >= 0 && out >= 0;
    static char buf[65536];
    while (ok) {
        const ssize_t n = read(in, buf, sizeof(buf));
        if (n <= 0) { ok = n == 0; break; }
        for (ssize_t at = 0; ok && at < n;) {
            const ssize_t w = write(out, buf + at, (size_t)(n - at));
            if (w <= 0) ok = false; else at += w;
        }
    }
    int why = errno;
    if (in >= 0) close(in);
    if (out >= 0 && close(out) != 0 && ok) ok = false, why = errno;
    if (ok && rename(part, to) != 0) ok = false, why = errno;
    if (!ok && out >= 0) unlink(part);
    errno = why;
    return ok;
}
static bool MakeFolders(char* path) {  // every folder above the last name
    for (char* s = strchr(path + 1, '/'); s; s = strchr(s + 1, '/')) {
        *s = 0;
        mkdir(path, 0770);
        struct stat st;
        const bool ok = stat(path, &st) == 0 && S_ISDIR(st.st_mode);
        *s = '/';
        if (!ok) return false;
    }
    return true;
}
// rel: the folder that's looked through, below `from` ("" for itself)
static void TakeFolder(const char* from, const char* files, const char* rel, int deep, SaveTaken& t) {
    char dir[1024];
    if (!JoinPath(dir, sizeof(dir), from, rel)) return void(t.failed++);
    DIR* d = opendir(dir);
    if (!d) return void((t.failed++, t.why = errno));
    while (dirent* e = readdir(d)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || (!*rel && !strncmp(e->d_name, "il2cpp", 6))) continue;  // il2cpp: the engine's, made anew
        char sub[1024], src[1024], to[1024], away[1024];
        struct stat st;
        const bool fits = (*rel ? JoinPath(sub, sizeof(sub), rel, e->d_name) : (size_t)snprintf(sub, sizeof(sub), "%s", e->d_name) < sizeof(sub)) && JoinPath(src, sizeof(src), from, sub) &&
                          JoinPath(to, sizeof(to), files, sub) && (size_t)snprintf(away, sizeof(away), "%s/h3coop-before/%s", files, sub) < sizeof(away);
        if (!fits || stat(src, &st) != 0) { t.failed++, t.why = fits ? errno : ENAMETOOLONG; continue; }
        if (S_ISDIR(st.st_mode)) {
            if (deep < 16) TakeFolder(from, files, sub, deep + 1, t); else t.failed++;
            continue;
        }
        struct stat was;
        if (!MakeFolders(to)) { t.failed++, t.why = errno; continue; }
        if (stat(to, &was) == 0 && access(away, F_OK) != 0) {
            if (MakeFolders(away) && rename(to, away) == 0) t.aside++;
            else { t.failed++, t.why = errno; continue; }
        }
        if (CopyFile(src, to)) t.files++; else t.failed++, t.why = errno;
    }
    closedir(d);
}
static size_t ReadShort(const char* path, char* out, size_t n) {
    int f = open(path, O_RDONLY | O_CLOEXEC);
    const ssize_t got = f < 0 ? 0 : read(f, out, n - 1);
    if (f >= 0) close(f);
    out[got > 0 ? got : 0] = 0;
    return got > 0 ? (size_t)got : 0;
}
static SaveTaken TakeSave(const char* obb, const char* files) {
    SaveTaken t;
    char from[1024], idPath[1024], takenPath[1024], id[64], taken[64];
    if (!JoinPath(from, sizeof(from), obb, "h3coop-save/files") || !JoinPath(idPath, sizeof(idPath), obb, "h3coop-save/id.txt") || !JoinPath(takenPath, sizeof(takenPath), files, "h3coop-save-taken.txt")) return t;
    if (!ReadShort(idPath, id, sizeof(id))) return t.why = errno, t;
    t.there = true;
    if (ReadShort(takenPath, taken, sizeof(taken)) && !strcmp(id, taken)) return t.already = true, t;
    TakeFolder(from, files, "", 0, t);
    if (!t.failed) {
        FILE* f = fopen(takenPath, "wb");
        if (f) fputs(id, f), fclose(f);
    }
    return t;
}

// The engine's own files (assets/bin/Data/Managed: the names of everything in the game's code)
struct Packed {
    void* ctx;
    bool (*name)(void* ctx, int which, char* out, size_t n);                       // the which-th file; false: no more
    long long (*size)(void* ctx, const char* name);                                // -1: can't be read
    bool (*copy)(void* ctx, const char* name, int fd);                             // all of it into fd
    bool (*guid)(void* ctx, char* out, size_t n);
};
struct Unpacked { int files = 0, bad = 0, why = 0; bool there = false, moved = false; char what[200] = ""; };

static void ClearFolder(const char* dir, int deep = 0) {  // only for il2cpp and what's in it: all of it is made from the game's package
    DIR* d = opendir(dir);
    if (!d) return;
    while (dirent* e = readdir(d)) {
        char p[1100];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || !JoinPath(p, sizeof(p), dir, e->d_name) || lstat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { if (deep < 3) ClearFolder(p, deep + 1); rmdir(p); }
        else unlink(p);
    }
    closedir(d);
}
static bool PutPacked(const Packed& z, const char* name, const char* to) {
    char path[1100], part[1110];
    if (!JoinPath(path, sizeof(path), to, name) || (size_t)snprintf(part, sizeof(part), "%s.h3part", path) >= sizeof(part)) return errno = ENAMETOOLONG, false;
    if (!MakeFolders(path)) return false;
    const long long size = z.size(z.ctx, name);
    if (size < 0) return errno = ENODATA, false;
    const int fd = open(part, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0660);
    if (fd < 0) return false;
    errno = 0;
    bool ok = z.copy(z.ctx, name, fd);
    int why = ok ? 0 : errno ? errno : EIO;
    struct stat st = {};
    if (ok && (fstat(fd, &st) != 0 || st.st_size != size)) ok = false, why = EIO;
    if (close(fd) != 0 && ok) ok = false, why = errno;
    if (ok && rename(part, path) != 0) ok = false, why = errno;
    if (!ok) unlink(part);
    errno = why;
    return ok;
}
static Unpacked UnpackEngine(const Packed& z, const char* files) {
    Unpacked u;
    char to[1024], ver[1100], want[64] = "", have[64] = "", name[300];
    auto fail = [&](const char* what) { u.bad++, u.why = errno; snprintf(u.what, sizeof(u.what), "%s", what); return u; };
    if (!JoinPath(to, sizeof(to), files, "il2cpp") || !JoinPath(ver, sizeof(ver), to, "unity.ver")) return errno = ENAMETOOLONG, fail("the folder's name");
    if (!z.guid(z.ctx, want, sizeof(want)) || !*want || !z.name(z.ctx, 0, name, sizeof(name))) return errno = ENODATA, fail("the game's package can't be read");
    ReadShort(ver, have, sizeof(have));
    u.there = !strcmp(want, have);
    for (int i = 0; u.there && z.name(z.ctx, i, name, sizeof(name)); i++) {
        char p[1400];
        struct stat st;
        u.there = JoinPath(p, sizeof(p), to, name) && access(p, R_OK) == 0 && stat(p, &st) == 0 && st.st_size == z.size(z.ctx, name);
    }
    if (u.there) return u;
    struct stat st;
    if (lstat(to, &st) == 0) {
        ClearFolder(to);
        if (rmdir(to) != 0) {
            char away[1100];
            for (int i = 1; i < 100 && !u.moved; i++) u.moved = (size_t)snprintf(away, sizeof(away), "%s/il2cpp-old-%d", files, i) < sizeof(away) && access(away, F_OK) != 0 && rename(to, away) == 0;
            if (!u.moved) return fail("the old il2cpp folder can't be moved");
        }
    }
    if (mkdir(to, 0770) != 0) return fail("the il2cpp folder can't be made");
    for (int i = 0; z.name(z.ctx, i, name, sizeof(name)); i++) {
        if (!PutPacked(z, name, to)) return fail(name);
        u.files++;
    }
    const int fd = open(ver, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0660);  // last: without it Unity starts over
    if (fd < 0) return fail("unity.ver");
    const bool ok = write(fd, want, strlen(want)) == (ssize_t)strlen(want);
    if (close(fd) != 0 || !ok) return fail("unity.ver");
    return u;
}
