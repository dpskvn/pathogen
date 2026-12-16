// SPDX-License-Identifier: MIT
// Realtime tripwire for move-harness (Linux/glibc only).
//
// Schwung calls render_block, on_midi and every live set_param / get_param on the
// audio callback (docs/MODULES.md, "Realtime safety"), where allocation, file I/O,
// logging, locks and thread creation cause device-wide dropouts. The harness exports
// these functions (link with -rdynamic), so the dlopen'ed module's calls land here;
// they count while rt::Scope is active and otherwise pass straight through.
//
// macOS cannot redirect a loaded library's calls this way, so there rt::available()
// is false and the harness says the check was skipped.
#pragma once

#include <stddef.h>
#include <stdio.h>

namespace rt {

enum Kind { kAlloc, kFile, kPrint, kLock, kThread, kNumKinds };
inline const char* kindName(int k) {
    static const char* const n[] = {"memory allocation", "file I/O", "printing/logging", "a mutex lock",
                                    "thread creation"};
    return n[k];
}

struct State {
    int depth = 0;                  // > 0 while the module runs "on the audio thread"
    int hits[kNumKinds] = {};
    const char* firstFn[kNumKinds] = {}; // first intercepted function of each kind since resetFirst()
};
inline State& state() {
    static State s;
    return s;
}
inline void hit(Kind k, const char* fn) {
    State& s = state();
    if (s.depth <= 0) return;
    if (!s.firstFn[k]) s.firstFn[k] = fn;
    ++s.hits[k];
}

inline void resetFirst() {
    for (auto& f : state().firstFn) f = nullptr;
}

// Marks a stretch of code as running on the audio thread.
struct Scope {
    Scope() { ++state().depth; }
    ~Scope() { --state().depth; }
};

#if defined(__linux__) && defined(__GLIBC__)
inline bool available() { return true; }
#else
inline bool available() { return false; }
#endif

} // namespace rt

#if defined(__linux__) && defined(__GLIBC__)
#include <dlfcn.h>
#include <pthread.h>
#include <stdarg.h>
#include <sys/types.h>

extern "C" {
// glibc's own allocator entry points: calling these avoids dlsym (which may allocate).
void* __libc_malloc(size_t);
void* __libc_calloc(size_t, size_t);
void* __libc_realloc(void*, size_t);
void __libc_free(void*);
void* __libc_memalign(size_t, size_t);
}

#define RT_NEXT(type, name) reinterpret_cast<type>(dlsym(RTLD_NEXT, name))

extern "C" {
__attribute__((visibility("default"))) void* malloc(size_t n) {
    rt::hit(rt::kAlloc, "malloc");
    return __libc_malloc(n);
}
__attribute__((visibility("default"))) void* calloc(size_t a, size_t b) {
    rt::hit(rt::kAlloc, "calloc");
    return __libc_calloc(a, b);
}
__attribute__((visibility("default"))) void* realloc(void* p, size_t n) {
    rt::hit(rt::kAlloc, "realloc");
    return __libc_realloc(p, n);
}
__attribute__((visibility("default"))) void free(void* p) {
    if (p) rt::hit(rt::kAlloc, "free");
    __libc_free(p);
}
__attribute__((visibility("default"))) int posix_memalign(void** out, size_t align, size_t n) {
    rt::hit(rt::kAlloc, "posix_memalign");
    void* p = __libc_memalign(align, n);
    if (!p) return 12; // ENOMEM
    *out = p;
    return 0;
}
__attribute__((visibility("default"))) void* aligned_alloc(size_t align, size_t n) {
    rt::hit(rt::kAlloc, "aligned_alloc");
    return __libc_memalign(align, n);
}
__attribute__((visibility("default"))) void* memalign(size_t align, size_t n) {
    rt::hit(rt::kAlloc, "memalign");
    return __libc_memalign(align, n);
}

__attribute__((visibility("default"))) FILE* fopen(const char* path, const char* mode) {
    rt::hit(rt::kFile, "fopen");
    return RT_NEXT(FILE* (*)(const char*, const char*), "fopen")(path, mode);
}
__attribute__((visibility("default"))) FILE* fopen64(const char* path, const char* mode) {
    rt::hit(rt::kFile, "fopen64");
    return RT_NEXT(FILE* (*)(const char*, const char*), "fopen64")(path, mode);
}
__attribute__((visibility("default"))) int open(const char* path, int flags, ...) {
    rt::hit(rt::kFile, "open");
    va_list ap;
    va_start(ap, flags);
    const int mode = va_arg(ap, int);
    va_end(ap);
    return RT_NEXT(int (*)(const char*, int, ...), "open")(path, flags, mode);
}
__attribute__((visibility("default"))) int open64(const char* path, int flags, ...) {
    rt::hit(rt::kFile, "open64");
    va_list ap;
    va_start(ap, flags);
    const int mode = va_arg(ap, int);
    va_end(ap);
    return RT_NEXT(int (*)(const char*, int, ...), "open64")(path, flags, mode);
}
__attribute__((visibility("default"))) int openat(int dir, const char* path, int flags, ...) {
    rt::hit(rt::kFile, "openat");
    va_list ap;
    va_start(ap, flags);
    const int mode = va_arg(ap, int);
    va_end(ap);
    return RT_NEXT(int (*)(int, const char*, int, ...), "openat")(dir, path, flags, mode);
}
__attribute__((visibility("default"))) ssize_t read(int fd, void* b, size_t n) {
    rt::hit(rt::kFile, "read");
    return RT_NEXT(ssize_t (*)(int, void*, size_t), "read")(fd, b, n);
}
__attribute__((visibility("default"))) ssize_t write(int fd, const void* b, size_t n) {
    rt::hit(rt::kFile, "write");
    return RT_NEXT(ssize_t (*)(int, const void*, size_t), "write")(fd, b, n);
}
__attribute__((visibility("default"))) size_t fwrite(const void* b, size_t s, size_t n, FILE* f) {
    rt::hit(rt::kFile, "fwrite");
    return RT_NEXT(size_t (*)(const void*, size_t, size_t, FILE*), "fwrite")(b, s, n, f);
}
__attribute__((visibility("default"))) void* opendir(const char* path) {
    rt::hit(rt::kFile, "opendir");
    return RT_NEXT(void* (*)(const char*), "opendir")(path);
}

__attribute__((visibility("default"))) int vfprintf(FILE* f, const char* fmt, va_list ap) {
    rt::hit(rt::kPrint, "vfprintf");
    return RT_NEXT(int (*)(FILE*, const char*, va_list), "vfprintf")(f, fmt, ap);
}
__attribute__((visibility("default"))) int fprintf(FILE* f, const char* fmt, ...) {
    rt::hit(rt::kPrint, "fprintf");
    va_list ap;
    va_start(ap, fmt);
    const int r = RT_NEXT(int (*)(FILE*, const char*, va_list), "vfprintf")(f, fmt, ap);
    va_end(ap);
    return r;
}
__attribute__((visibility("default"))) int printf(const char* fmt, ...) {
    rt::hit(rt::kPrint, "printf");
    va_list ap;
    va_start(ap, fmt);
    const int r = RT_NEXT(int (*)(FILE*, const char*, va_list), "vfprintf")(stdout, fmt, ap);
    va_end(ap);
    return r;
}
__attribute__((visibility("default"))) int puts(const char* s) {
    rt::hit(rt::kPrint, "puts");
    return RT_NEXT(int (*)(const char*), "puts")(s);
}
__attribute__((visibility("default"))) int fputs(const char* s, FILE* f) {
    rt::hit(rt::kPrint, "fputs");
    return RT_NEXT(int (*)(const char*, FILE*), "fputs")(s, f);
}

// _FORTIFY_SOURCE builds (Ubuntu's default) call these checked variants instead.
__attribute__((visibility("default"))) int __printf_chk(int flag, const char* fmt, ...) {
    rt::hit(rt::kPrint, "__printf_chk");
    va_list ap;
    va_start(ap, fmt);
    const int r = RT_NEXT(int (*)(FILE*, int, const char*, va_list), "__vfprintf_chk")(stdout, flag, fmt, ap);
    va_end(ap);
    return r;
}
__attribute__((visibility("default"))) int __fprintf_chk(FILE* f, int flag, const char* fmt, ...) {
    rt::hit(rt::kPrint, "__fprintf_chk");
    va_list ap;
    va_start(ap, fmt);
    const int r = RT_NEXT(int (*)(FILE*, int, const char*, va_list), "__vfprintf_chk")(f, flag, fmt, ap);
    va_end(ap);
    return r;
}
__attribute__((visibility("default"))) int __vfprintf_chk(FILE* f, int flag, const char* fmt, va_list ap) {
    rt::hit(rt::kPrint, "__vfprintf_chk");
    return RT_NEXT(int (*)(FILE*, int, const char*, va_list), "__vfprintf_chk")(f, flag, fmt, ap);
}
__attribute__((visibility("default"))) int __open_2(const char* path, int flags) {
    rt::hit(rt::kFile, "__open_2");
    return RT_NEXT(int (*)(const char*, int), "__open_2")(path, flags);
}
__attribute__((visibility("default"))) int __open64_2(const char* path, int flags) {
    rt::hit(rt::kFile, "__open64_2");
    return RT_NEXT(int (*)(const char*, int), "__open64_2")(path, flags);
}
__attribute__((visibility("default"))) ssize_t __read_chk(int fd, void* b, size_t n, size_t cap) {
    rt::hit(rt::kFile, "__read_chk");
    return RT_NEXT(ssize_t (*)(int, void*, size_t, size_t), "__read_chk")(fd, b, n, cap);
}

__attribute__((visibility("default"))) int pthread_mutex_lock(pthread_mutex_t* m) {
    rt::hit(rt::kLock, "pthread_mutex_lock");
    return RT_NEXT(int (*)(pthread_mutex_t*), "pthread_mutex_lock")(m);
}
__attribute__((visibility("default"))) int pthread_create(pthread_t* t, const pthread_attr_t* a, void* (*fn)(void*),
                                                          void* arg) {
    rt::hit(rt::kThread, "pthread_create");
    return RT_NEXT(int (*)(pthread_t*, const pthread_attr_t*, void* (*)(void*), void*), "pthread_create")(t, a, fn,
                                                                                                       arg);
}
} // extern "C"

#undef RT_NEXT
#endif
