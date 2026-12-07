// win_compat2.h: second-pass shims, included only by the few engine sources that need them (keeps the kernels' dependencies unchanged)
#pragma once
#include "win_compat.h"
#ifdef OUT
#undef OUT
#endif
#ifdef IN
#undef IN
#endif
#ifdef OPTIONAL
#undef OPTIONAL
#endif
#ifdef ERROR
#undef ERROR
#endif
#ifdef DELETE
#undef DELETE
#endif
#ifdef NEAR
#undef NEAR
#endif
#ifdef FAR
#undef FAR
#endif
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#ifdef small
#undef small
#endif
#ifdef interface
#undef interface
#endif
#ifdef aligned_alloc
#undef aligned_alloc
#endif
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2
#endif
#include <psapi.h>
#include <cstdlib>
inline int setenv(const char* k, const char* v, int overwrite) {
    if (!overwrite && std::getenv(k)) return 0;
    return _putenv_s(k, v);
}
inline int unsetenv(const char* k) { return _putenv_s(k, ""); }
namespace std {
inline void* aligned_alloc(size_t al, size_t n) { return _aligned_malloc(n, al); }
}
inline void* aligned_alloc(size_t al, size_t n) { return _aligned_malloc(n, al); }
struct rusage { long ru_maxrss; struct { long tv_sec, tv_usec; } ru_utime, ru_stime; long ru_minflt, ru_majflt, ru_nvcsw, ru_nivcsw; };
#define RUSAGE_SELF 0
inline int getrusage(int, struct rusage* r) {
    PROCESS_MEMORY_COUNTERS pmc = {}; GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    *r = {}; r->ru_maxrss = (long) (pmc.PeakWorkingSetSize / 1024); r->ru_majflt = (long) pmc.PageFaultCount;
    FILETIME c, e, k, u; if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
        unsigned long long uu = (((unsigned long long) u.dwHighDateTime << 32) | u.dwLowDateTime) / 10, kk = (((unsigned long long) k.dwHighDateTime << 32) | k.dwLowDateTime) / 10;
        r->ru_utime = {(long) (uu / 1000000), (long) (uu % 1000000)}; r->ru_stime = {(long) (kk / 1000000), (long) (kk % 1000000)};
    }
    return 0;
}
