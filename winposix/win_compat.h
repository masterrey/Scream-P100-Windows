// win_compat.h: POSIX shims so Scream-P100's engine builds with MSVC + nvcc on Windows (port, 2026-12-05).
#pragma once
#ifndef WIN_COMPAT_H
#define WIN_COMPAT_H
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <malloc.h>
#include <intrin.h>
#include <map>
#include <mutex>

#ifndef __restrict__
#define __restrict__ __restrict
#endif
#ifndef ssize_t
typedef long long ssize_t;
#endif
#ifndef O_DIRECT
#define O_DIRECT 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

// ---- mmap family -------------------------------------------------------------------------------------------------
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_POPULATE 0
#define MAP_NORESERVE 0
#define MAP_HUGETLB 0
#define MAP_FAILED ((void*) -1)
#define MADV_NORMAL 0
#define MADV_RANDOM 1
#define MADV_SEQUENTIAL 2
#define MADV_WILLNEED 3
#define MADV_DONTNEED 4
#define MADV_HUGEPAGE 14
#define MADV_NOHUGEPAGE 15

namespace wincompat {
struct MapInfo { bool file; };
inline std::map<void*, MapInfo>& maps() { static std::map<void*, MapInfo> m; return m; }
inline std::mutex& maps_mu() { static std::mutex m; return m; }
}

inline void* mmap(void* /*addr*/, size_t len, int prot, int flags, int fd, long long off) {
    if (flags & MAP_ANONYMOUS) {
        void* p = VirtualAlloc(nullptr, len, MEM_RESERVE | MEM_COMMIT, (prot & PROT_WRITE) ? PAGE_READWRITE : PAGE_READONLY);
        if (!p) { errno = ENOMEM; return MAP_FAILED; }
        std::lock_guard<std::mutex> g(wincompat::maps_mu());
        wincompat::maps()[p] = {false};
        return p;
    }
    HANDLE fh = (HANDLE) _get_osfhandle(fd);
    if (fh == INVALID_HANDLE_VALUE) { errno = EBADF; return MAP_FAILED; }
    const bool wr = (prot & PROT_WRITE) && (flags & MAP_SHARED);
    const bool cow = (prot & PROT_WRITE) && (flags & MAP_PRIVATE);
    HANDLE mh = CreateFileMappingW(fh, nullptr, wr ? PAGE_READWRITE : (cow ? PAGE_WRITECOPY : PAGE_READONLY), 0, 0, nullptr);
    if (!mh) { errno = ENOMEM; return MAP_FAILED; }
    void* p = MapViewOfFile(mh, wr ? FILE_MAP_WRITE : (cow ? FILE_MAP_COPY : FILE_MAP_READ), (DWORD) ((unsigned long long) off >> 32), (DWORD) (off & 0xffffffffu), len);
    CloseHandle(mh);   // the view keeps the mapping alive
    if (!p) { errno = ENOMEM; return MAP_FAILED; }
    std::lock_guard<std::mutex> g(wincompat::maps_mu());
    wincompat::maps()[p] = {true};
    return p;
}
inline int munmap(void* p, size_t /*len*/) {
    bool file = true;
    {
        std::lock_guard<std::mutex> g(wincompat::maps_mu());
        auto it = wincompat::maps().find(p);
        if (it != wincompat::maps().end()) { file = it->second.file; wincompat::maps().erase(it); }
    }
    return (file ? UnmapViewOfFile(p) : VirtualFree(p, 0, MEM_RELEASE)) ? 0 : -1;
}
inline int madvise(void*, size_t, int) { return 0; }
inline int mlock(const void* p, size_t n) { return VirtualLock((LPVOID) p, n) ? 0 : -1; }
inline int munlock(const void* p, size_t n) { return VirtualUnlock((LPVOID) p, n) ? 0 : -1; }
inline int posix_madvise(void*, size_t, int) { return 0; }
#define POSIX_MADV_DONTNEED 4
#define POSIX_MADV_WILLNEED 3
inline int posix_fadvise(int, long long, long long, int) { return 0; }
#define POSIX_FADV_DONTNEED 4
#define POSIX_FADV_WILLNEED 3
#define POSIX_FADV_RANDOM 1
#define POSIX_FADV_SEQUENTIAL 2
inline int posix_memalign(void** out, size_t al, size_t n) { *out = _aligned_malloc(n, al); return *out ? 0 : ENOMEM; }
#define aligned_alloc(al, n) _aligned_malloc((n), (al))

// ---- unistd ------------------------------------------------------------------------------------------------------
#define _SC_PAGESIZE 1
#define _SC_NPROCESSORS_ONLN 2
#define _SC_NPROCESSORS_CONF 3
#define _SC_PHYS_PAGES 4
#define _SC_AVPHYS_PAGES 5
inline long sysconf(int n) {
    SYSTEM_INFO si; GetSystemInfo(&si);
    MEMORYSTATUSEX ms; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
    switch (n) {
        case _SC_PAGESIZE: return (long) si.dwPageSize;
        case _SC_NPROCESSORS_ONLN: case _SC_NPROCESSORS_CONF: return (long) si.dwNumberOfProcessors;
        case _SC_PHYS_PAGES: return (long) (ms.ullTotalPhys / si.dwPageSize);
        case _SC_AVPHYS_PAGES: return (long) (ms.ullAvailPhys / si.dwPageSize);
    }
    return -1;
}
inline int getpagesize() { SYSTEM_INFO si; GetSystemInfo(&si); return (int) si.dwPageSize; }
inline int usleep(unsigned us) { Sleep((us + 999) / 1000); return 0; }
inline unsigned sleep(unsigned s) { Sleep(s * 1000); return 0; }
#define getpid _getpid
#define pread(fd, buf, n, off) wincompat_pread((fd), (buf), (n), (off))
inline ssize_t wincompat_pread(int fd, void* buf, size_t n, long long off) {
    HANDLE h = (HANDLE) _get_osfhandle(fd); OVERLAPPED ov = {}; ov.Offset = (DWORD) (off & 0xffffffff); ov.OffsetHigh = (DWORD) ((unsigned long long) off >> 32);
    DWORD got = 0; if (!ReadFile(h, buf, (DWORD) n, &got, &ov)) { DWORD e = GetLastError(); if (e != ERROR_HANDLE_EOF) return -1; } return (ssize_t) got;
}

// ---- sched / affinity --------------------------------------------------------------------------------------------
typedef struct { unsigned long long bits; } cpu_set_t;
#define CPU_ZERO(s) ((s)->bits = 0ull)
#define CPU_SET(i, s) ((s)->bits |= (1ull << ((i) & 63)))
#define CPU_CLR(i, s) ((s)->bits &= ~(1ull << ((i) & 63)))
#define CPU_ISSET(i, s) ((((s)->bits) >> ((i) & 63)) & 1ull)
#define CPU_COUNT(s) ((int) __popcnt64((s)->bits))
inline int sched_setaffinity(int, size_t, const cpu_set_t* s) { return SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR) s->bits) ? 0 : -1; }
inline int sched_getaffinity(int, size_t, cpu_set_t* s) {
    DWORD_PTR pm = 0, sm = 0; GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm); s->bits = (unsigned long long) pm; return 0;
}
inline int sched_getcpu() { return (int) GetCurrentProcessorNumber(); }
inline int sched_yield() { SwitchToThread(); return 0; }

// ---- resource ----------------------------------------------------------------------------------------------------
struct rlimit { unsigned long long rlim_cur, rlim_max; };
#define RLIMIT_MEMLOCK 8
#define RLIMIT_NOFILE 7
#define RLIM_INFINITY (~0ull)
inline int getrlimit(int, struct rlimit* r) { r->rlim_cur = r->rlim_max = RLIM_INFINITY; return 0; }
inline int setrlimit(int, const struct rlimit*) { return 0; }

// ---- builtins ----------------------------------------------------------------------------------------------------
inline int win_clzll(unsigned long long x) { unsigned long i; return _BitScanReverse64(&i, x) ? 63 - (int) i : 64; }
inline int win_ctzll(unsigned long long x) { unsigned long i; return _BitScanForward64(&i, x) ? (int) i : 64; }
inline int win_clz(unsigned x) { unsigned long i; return _BitScanReverse(&i, x) ? 31 - (int) i : 32; }
inline int win_ctz(unsigned x) { unsigned long i; return _BitScanForward(&i, x) ? (int) i : 32; }
#define __builtin_clzll(x) win_clzll(x)
#define __builtin_ctzll(x) win_ctzll(x)
#define __builtin_clz(x) win_clz(x)
#define __builtin_ctz(x) win_ctz(x)
#define __builtin_popcountll(x) ((int) __popcnt64(x))
#define __builtin_popcount(x) ((int) __popcnt(x))
#define __builtin_expect(x, y) (x)
#define __builtin_prefetch(...) ((void) 0)
#define __builtin_unreachable() __assume(0)

// ---- more shims (second pass) ------------------------------------------------------------------------------------
#ifndef F_OK
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 0
#endif
#define lstat(p, s) stat((p), (s))
#define CPU_SETSIZE 64
#define SYS_set_mempolicy 237
#define SYS_get_mempolicy 239
#define SYS_ioprio_set 251
#define SYS_gettid 186
inline long syscall(long, ...) { errno = ENOSYS; return -1; }
inline int malloc_trim(size_t) { return 0; }
inline int mincore(void*, size_t len, unsigned char* vec) { size_t n = (len + 4095) / 4096; for (size_t i = 0; i < n; ++i) vec[i] = 1; return 0; }
#define MPOL_DEFAULT 0
#define MPOL_PREFERRED 1
#define MPOL_BIND 2
#define MPOL_INTERLEAVE 3
template <class A, class B, class R> inline bool win_mul_overflow(A a, B b, R* r) {
    unsigned long long hi, lo = _umul128((unsigned long long) a, (unsigned long long) b, &hi);
    *r = (R) lo;
    return hi != 0 || (unsigned long long) *r != lo;
}
template <class A, class B, class R> inline bool win_add_overflow(A a, B b, R* r) {
    unsigned long long s = (unsigned long long) a + (unsigned long long) b;
    *r = (R) s;
    return s < (unsigned long long) a || (unsigned long long) *r != s;
}
#define __builtin_mul_overflow(a, b, r) win_mul_overflow((a), (b), (r))
#define __builtin_add_overflow(a, b, r) win_add_overflow((a), (b), (r))
#define __builtin_mul_overflow_p(...) 0
#endif

