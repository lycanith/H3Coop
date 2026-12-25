#pragma once
#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <time.h>
#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_ERROR 6
#define ANDROID_LOG_FATAL 7
static inline int __android_log_print(int, const char* tag, const char* fmt, ...) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    va_list ap; va_start(ap, fmt); fprintf(stderr, "[%s %d %.3f] ", tag, (int)getpid(), ts.tv_sec + ts.tv_nsec * 1e-9); vfprintf(stderr, fmt, ap); fputc('\n', stderr); va_end(ap); return 0; }
#include <unistd.h>
