#pragma once
#include <stdint.h>
#include <intrin.h>
struct U128 {
    uint64_t lo, hi;
    U128() : lo(0), hi(0) {}
    template <class T> U128(T v) : lo((uint64_t) v), hi(0) {}
    U128(uint64_t l, uint64_t h) : lo(l), hi(h) {}
    explicit operator uint64_t() const { return lo; }
    explicit operator unsigned() const { return (unsigned) lo; }
    explicit operator int() const { return (int) lo; }
    explicit operator bool() const { return lo || hi; }
    U128& operator++() { if (++lo == 0) ++hi; return *this; }
};
inline U128 operator<<(U128 a, unsigned s) {
    if (s == 0) return a;
    if (s >= 128) return U128();
    if (s >= 64) return U128(0, a.lo << (s - 64));
    return U128(a.lo << s, (a.hi << s) | (a.lo >> (64 - s)));
}
inline U128 operator>>(U128 a, unsigned s) {
    if (s == 0) return a;
    if (s >= 128) return U128();
    if (s >= 64) return U128(a.hi >> (s - 64), 0);
    return U128((a.lo >> s) | (a.hi << (64 - s)), a.hi >> s);
}
inline U128 operator+(U128 a, U128 b) { U128 r(a.lo + b.lo, a.hi + b.hi); if (r.lo < a.lo) ++r.hi; return r; }
inline U128 operator-(U128 a, U128 b) { U128 r(a.lo - b.lo, a.hi - b.hi); if (a.lo < b.lo) --r.hi; return r; }
inline U128 operator&(U128 a, U128 b) { return U128(a.lo & b.lo, a.hi & b.hi); }
inline bool operator==(U128 a, U128 b) { return a.lo == b.lo && a.hi == b.hi; }
inline bool operator!=(U128 a, U128 b) { return !(a == b); }
inline bool operator<(U128 a, U128 b) { return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo); }
inline bool operator>(U128 a, U128 b) { return b < a; }
