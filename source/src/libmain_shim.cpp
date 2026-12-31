// Stand-in for Unity's libmain.so
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "update_rules.h"
#ifdef HEADSET
#include <android/asset_manager_jni.h>
#include <stdarg.h>
#include <sys/statvfs.h>
#include <time.h>
#include "headset_start.h"
#endif

#define TAG "H3Coop"

// Loads a library that sits next to this one, by full path first, then by name
static void* LoadSibling(const char* name, int how = RTLD_NOW | RTLD_GLOBAL) {
    Dl_info info;
    if (dladdr((void*)LoadSibling, &info) && info.dli_fname) {
        char path[1024];
        snprintf(path, sizeof(path), "%s", info.dli_fname);
        char* slash = strrchr(path, '/');
        if (slash) {
            snprintf(slash + 1, sizeof(path) - (slash + 1 - path), "%s", name);
            if (void* h = dlopen(path, how)) return h;
        }
    }
    return dlopen(name, how);
}

// The mod that came by itself, if there's one that's newer than the one in the game's file (update_rules.h, update.inc)
static void* LoadUpdate(JavaVM* vm) {
    static char home[1000] = "", path[1100], version[17] = "";
    JNIEnv* env = nullptr;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return nullptr;
    auto bad = [&]() { const bool b = env->ExceptionCheck(); if (b) env->ExceptionClear(); return b; };
    jclass at = env->FindClass("android/app/ActivityThread");
    jmethodID cur = !bad() && at ? env->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;") : nullptr;
    jobject app = !bad() && cur ? env->CallStaticObjectMethod(at, cur) : nullptr;
    if (bad() || !app) return nullptr;
    jclass ctx = env->FindClass("android/content/Context"), file = env->FindClass("java/io/File");
    if (bad() || !ctx || !file) return nullptr;
    jmethodID dir = env->GetMethodID(ctx, "getFilesDir", "()Ljava/io/File;"), abs = env->GetMethodID(file, "getAbsolutePath", "()Ljava/lang/String;");
    jobject f = !bad() && dir && abs ? env->CallObjectMethod(app, dir) : nullptr;
    jstring s = !bad() && f ? (jstring)env->CallObjectMethod(f, abs) : nullptr;
    if (bad() || !s) return nullptr;
    if (const char* c = env->GetStringUTFChars(s, nullptr)) snprintf(home, sizeof(home), "%s", c), env->ReleaseStringUTFChars(s, c);
    setenv("H3LINKED_HOME", home, 1);  // the mod keeps an update there
    if (!UpdatePick(home, OWN_VERSION, path, sizeof(path), version)) return nullptr;
    setenv("H3LINKED_FROM", OWN_VERSION, 1);
    void* h = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
    __android_log_print(h ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, TAG, "loader: H3-Linked %s came by itself, %s is in the game's file: %s", version, OWN_VERSION, h ? "started" : dlerror());
    if (!h) setenv("H3LINKED_FROM", "", 1);
    return h;
}

#ifdef HEADSET
// What happened before the game started: files/h3coop-start.txt, and Android's own log
static char g_files[1024] = "", g_obb[1024] = "";
static AAssetManager* g_assets = nullptr;  // the game's package
static void Say(const char* what, ...) {
    char line[700];
    va_list a;
    va_start(a, what);
    vsnprintf(line, sizeof(line), what, a);
    va_end(a);
    __android_log_print(ANDROID_LOG_INFO, TAG, "start: %s", line);
    char path[1100];
    if (!*g_files || !JoinPath(path, sizeof(path), g_files, "h3coop-start.txt")) return;
    if (FILE* f = fopen(path, "ab")) {
        struct timespec now;
        clock_gettime(CLOCK_REALTIME, &now);
        fprintf(f, "%lld.%03ld %s\n", (long long)now.tv_sec, now.tv_nsec / 1000000, line);
        fclose(f);
    }
}
static double Seconds() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
// The game's own folders
static void FindFolders(JavaVM* vm) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return;
    auto bad = [&]() { const bool b = env->ExceptionCheck(); if (b) env->ExceptionClear(); return b; };
    jclass at = env->FindClass("android/app/ActivityThread");
    if (bad() || !at) return;
    jmethodID cur = env->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;");
    if (bad() || !cur) return;
    jobject app = env->CallStaticObjectMethod(at, cur);
    if (bad() || !app) return;
    jclass ctx = env->FindClass("android/content/Context"), file = env->FindClass("java/io/File");
    if (bad() || !ctx || !file) return;
    jmethodID ext = env->GetMethodID(ctx, "getExternalFilesDir", "(Ljava/lang/String;)Ljava/io/File;"), obb = env->GetMethodID(ctx, "getObbDir", "()Ljava/io/File;"),
              path = env->GetMethodID(file, "getAbsolutePath", "()Ljava/lang/String;");
    if (bad() || !ext || !obb || !path) return;
    auto read = [&](jobject f, char* out, size_t n) {
        if (bad() || !f) return;
        jstring s = (jstring)env->CallObjectMethod(f, path);
        if (bad() || !s) return;
        if (const char* c = env->GetStringUTFChars(s, nullptr)) snprintf(out, n, "%s", c), env->ReleaseStringUTFChars(s, c);
    };
    read(env->CallObjectMethod(app, ext, (jobject) nullptr), g_files, sizeof(g_files));
    read(env->CallObjectMethod(app, obb), g_obb, sizeof(g_obb));
    jmethodID assets = env->GetMethodID(ctx, "getAssets", "()Landroid/content/res/AssetManager;");
    if (bad() || !assets) return;
    jobject am = env->CallObjectMethod(app, assets);
    if (!bad() && am && (am = env->NewGlobalRef(am))) g_assets = AAssetManager_fromJava(env, am);
}
// What the engine unpacks (headset_start.h, UnpackEngine), read from the game's package by Android
static AAsset* OpenPacked(const char* name) {
    char p[400];
    return g_assets && JoinPath(p, sizeof(p), "bin/Data/Managed", name) ? AAssetManager_open(g_assets, p, AASSET_MODE_STREAMING) : nullptr;
}
static bool PackedName(void*, int which, char* out, size_t n) {
    static const char* const dirs[] = {"", "Metadata", "Resources"};
    for (const char* dir : dirs) {
        char p[100];
        snprintf(p, sizeof(p), "bin/Data/Managed%s%s", *dir ? "/" : "", dir);
        AAssetDir* d = g_assets ? AAssetManager_openDir(g_assets, p) : nullptr;
        const char* f = nullptr;
        while (d && (f = AAssetDir_getNextFileName(d)) && which-- > 0) {}
        const bool ok = f && (size_t)snprintf(out, n, "%s%s%s", dir, *dir ? "/" : "", f) < n;
        if (d) AAssetDir_close(d);
        if (ok) return true;
    }
    return false;
}
static long long PackedSize(void*, const char* name) {
    AAsset* a = OpenPacked(name);
    const long long n = a ? (long long)AAsset_getLength64(a) : -1;
    if (a) AAsset_close(a);
    return n;
}
static bool PackedCopy(void*, const char* name, int fd) {
    AAsset* a = OpenPacked(name);
    if (!a) return false;
    static char buf[65536];
    int n;
    while ((n = AAsset_read(a, buf, sizeof(buf))) > 0) for (int at = 0; at < n;) {
        const ssize_t w = write(fd, buf + at, (size_t)(n - at));
        if (w <= 0) return AAsset_close(a), false;
        at += (int)w;
    }
    AAsset_close(a);
    return n == 0;
}
static bool PackedGuid(void*, char* out, size_t n) {
    AAsset* a = g_assets ? AAssetManager_open(g_assets, "bin/Data/unity_app_guid", AASSET_MODE_BUFFER) : nullptr;
    const int got = a ? AAsset_read(a, out, n - 1) : 0;
    if (a) AAsset_close(a);
    out[got > 0 ? got : 0] = 0;
    return got > 0;
}
static void Unpack() {
    struct statvfs v = {};
    const bool room = statvfs(g_files, &v) == 0;
    struct stat st = {};
    char old[1100];
    const bool was = JoinPath(old, sizeof(old), g_files, "il2cpp") && stat(old, &st) == 0;
    Say("room: %lld MB free; the engine's folder: %s (its owner %d, we are %d)", room ? (long long)v.f_bavail * (long long)v.f_frsize >> 20 : -1LL, was ? "there" : "not there", was ? (int)st.st_uid : -1, (int)getuid());
    const double t0 = Seconds();
    const Unpacked u = UnpackEngine({nullptr, PackedName, PackedSize, PackedCopy, PackedGuid}, g_files);
    if (u.bad) Say("the engine's files: %s: %s, after %d of them", u.what, strerror(u.why), u.files);
    else if (u.there) Say("the engine's files were in place");
    else Say("the engine's files: %d put in place in %.2f s%s", u.files, Seconds() - t0, u.moved ? "; the folder that was there wasn't ours and is moved aside" : "");
}
static void LookAtGameData() {  // can the game open its 2.6 GB?
    DIR* d = *g_obb ? opendir(g_obb) : nullptr;
    if (!d) return Say("the game data folder can't be opened: %s", *g_obb ? strerror(errno) : "Android names none");
    int n = 0;
    while (dirent* e = readdir(d)) {
        const size_t l = strlen(e->d_name);
        char p[1300];
        if (l < 5 || strcmp(e->d_name + l - 5, ".hdog") || !JoinPath(p, sizeof(p), g_obb, e->d_name)) continue;
        n++;
        struct stat st = {};
        const int f = open(p, O_RDONLY | O_CLOEXEC), why = errno;
        if (f >= 0) fstat(f, &st), close(f);
        Say("game data %s: %s, %lld MB", e->d_name, f >= 0 ? "can be read" : strerror(why), (long long)(st.st_size >> 20));
    }
    closedir(d);
    if (!n) Say("there's no game data in its folder");
}
// The mod has to be in before the game's code starts
static void WaitForMod() {
    const double from = Seconds();
    void* lib = LoadSibling("libil2cpp.so", RTLD_NOW);
    if (!lib) return Say("the game's library didn't load yet: %s", dlerror());
    const double loaded = Seconds();
    bool in = true;
    static const char* const names[2] = {"il2cpp_init", "il2cpp_init_utf16"};
    for (const char* name : names) {
        const volatile uint32_t* code = (const volatile uint32_t*)dlsym(lib, name);
        auto hooked = [&]() {  // And64InlineHook: a jump, or [nop] ldr x17, #8 / br x17
            const uint32_t w = code[0];
            return w == 0x58000051u || (w == 0xd503201fu && code[1] == 0x58000051u) || (w & 0xfc000000u) == 0x14000000u;
        };
        while (code && !hooked() && Seconds() - loaded < 5) usleep(1000);
        in &= code && hooked();
    }
    usleep(20 * 1000);  // the last instruction is written after the first
    Say("the game's library took %.2f s; the mod is %s after another %.2f s", loaded - from, in ? "in" : "NOT in", Seconds() - loaded);
}
#endif

extern "C" __attribute__((visibility("default"))) jint JNI_OnLoad(JavaVM* vm, void* reserved) {
#ifdef HEADSET
    FindFolders(vm);
    Say("---- H3Coop starts; the game's folder is %s", !*g_files ? "not known" : access(g_files, R_OK | W_OK | X_OK) == 0 ? "its own" : strerror(errno));
    LookAtGameData();
    if (*g_files && *g_obb) {
        const SaveTaken t = TakeSave(g_obb, g_files);
        if (t.there) Say(t.already ? "the save was taken over before" : "the save: %d files taken over, %d put aside, %d failed (%s)", t.files, t.aside, t.failed, t.failed ? strerror(t.why) : "none");
        else Say("no save to take over (%s)", strerror(t.why));
    }
    if (*g_files) Unpack();
#endif
    if (!LoadUpdate(vm) && !LoadSibling("libh3coop.so")) {
        const char* why = dlerror();
        __android_log_print(ANDROID_LOG_ERROR, TAG, "could not load libh3coop.so: %s", why);
#ifdef HEADSET
        Say("the mod didn't load: %s", why);
    } else {
        WaitForMod();
#endif
    }

    void* orig = LoadSibling("libmain_orig.so");
    if (!orig) {
        __android_log_print(ANDROID_LOG_FATAL, TAG, "could not load libmain_orig.so: %s", dlerror());
        return JNI_ERR;
    }
    auto onLoad = (jint(*)(JavaVM*, void*))dlsym(orig, "JNI_OnLoad");
    if (!onLoad) {
        __android_log_print(ANDROID_LOG_FATAL, TAG, "libmain_orig.so has no JNI_OnLoad");
        return JNI_ERR;
    }
    return onLoad(vm, reserved);
}
