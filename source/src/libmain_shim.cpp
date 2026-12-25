// Stand-in for Unity's libmain.so
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <stdio.h>
#include <string.h>

#define TAG "H3Coop"

// Loads a library that sits next to this one, by full path first, then by name
static void* LoadSibling(const char* name) {
    Dl_info info;
    if (dladdr((void*)LoadSibling, &info) && info.dli_fname) {
        char path[1024];
        snprintf(path, sizeof(path), "%s", info.dli_fname);
        char* slash = strrchr(path, '/');
        if (slash) {
            snprintf(slash + 1, sizeof(path) - (slash + 1 - path), "%s", name);
            if (void* h = dlopen(path, RTLD_NOW | RTLD_GLOBAL)) return h;
        }
    }
    return dlopen(name, RTLD_NOW | RTLD_GLOBAL);
}

extern "C" __attribute__((visibility("default"))) jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    if (!LoadSibling("libh3coop.so"))
        __android_log_print(ANDROID_LOG_ERROR, TAG, "could not load libh3coop.so: %s", dlerror());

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
