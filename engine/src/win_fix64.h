#pragma once
// Windows: 64-bit file sizes/offsets (MSVC's stat/off_t/lseek are 32-bit)
#ifdef _MSC_VER
#include <sys/stat.h>
#include <io.h>
#undef stat
#undef fstat
#undef off_t
#undef lseek
#define stat _stat64
#define fstat _fstat64
#define off_t long long
#define lseek _lseeki64
#endif

#ifdef _MSC_VER
#define FNX_AFREE(p) _aligned_free(p)
#else
#define FNX_AFREE(p) std::free(p)
#endif
