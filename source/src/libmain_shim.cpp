// Stand-in for Unity's libmain.so
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef HEADSET
#include <stdarg.h>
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

#ifdef HEADSET
// What happened before the game started: files/h3coop-start.txt, and Android's own log
static char g_files[1024] = "", g_obb[1024] = "";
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
#endif
    if (!LoadSibling("libh3coop.so")) {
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
