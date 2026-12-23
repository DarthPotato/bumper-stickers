// The game's own id for a car the player owns: the number its save file knows the car by. It stays the same whatever is done to the car.
// The game's scripts keep a record for every owned car that is in the world: the id, the car's handle 76 bytes later and its model 72 bytes
// after that. It is in the scripts' own memory, 16 MB. Read only. Any other car: 0.
#pragma once
#include <windows.h>
#include <emmintrin.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include "main.h"
namespace carid {
constexpr size_t SIZE = 0x1000000, ID = 76, MODEL = 72, CODE = 0x4BEAAB5;   // CODE: sub rax, [the scripts' memory]
inline unsigned u32(const char* p) { unsigned v; memcpy(&v, p, 4); return v; }
// Looks from AT up to END for the record of the car with handle A, B. Stays inside [from, to).
inline unsigned inside(const char* from, const char* to, unsigned long long a, unsigned long long b, unsigned model, const char** where) {
    const __m128i want = _mm_set1_epi32((int)a); const char* p = from;
    for (; p + 16 <= to; p += 16) {
        int hit = _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(_mm_loadu_si128((const __m128i*)p), want)));
        for (int i = 0; hit; i++, hit >>= 1) { if (!(hit & 1)) continue; const char* q = p + i * 4; if (q < from + ID || q + MODEL + 4 > to) continue;
            unsigned long long x, y; memcpy(&x, q, 8); memcpy(&y, q + 8, 8); const unsigned id = u32(q - ID); if (x == a && y == b && id > 0xFFFF && id != ~0u && u32(q + MODEL) == model) { *where = q; return id; } }
    }
    return 0;
}
inline unsigned guarded(const char* from, const char* to, unsigned long long a, unsigned long long b, unsigned model, const char** where) {
    __try { return inside(from, to, a, b, model, where); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
inline const char* const* place() { const char* c = (const char*)getGameBase() + CODE; __try { return memcmp(c, "\x48\x2B\x05", 3) ? nullptr : (const char* const*)(c + 7 + (int)u32(c + 3)); } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
inline const char* deref(const char* const* p) { __try { return p ? *p : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
inline const char* heap() { static const char* const* const at = place(); return deref(at); }
// The part of the memory that is in use comes in pieces; a record doesn't cross from one into the next that isn't there.
inline unsigned find(const char* h, size_t size, unsigned long long a, unsigned long long b, unsigned model, const char** where) {
    const char* p = h; const char* const end = h + size; MEMORY_BASIC_INFORMATION m;
    while (p < end && VirtualQuery(p, &m, sizeof m)) {
        const char* q = p; while (q < end && VirtualQuery(q, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) q = (const char*)m.BaseAddress + m.RegionSize;
        if (q > p) { if (const unsigned id = guarded(p, q < end ? q : end, a, b, model, where)) return id; p = q; } else p = (const char*)m.BaseAddress + m.RegionSize;
    }
    return 0;
}
// Whether any of N (1 to 4) handles' first halves stands at a multiple of 4 in [from, to): 64 bytes at a time, all of them at once.
inline bool any(const char* from, const char* to, const unsigned* a, int n) {
    const __m128i w0 = _mm_set1_epi32((int)a[0]), w1 = _mm_set1_epi32((int)a[n > 1 ? 1 : 0]), w2 = _mm_set1_epi32((int)a[n > 2 ? 2 : 0]), w3 = _mm_set1_epi32((int)a[n > 3 ? 3 : 0]);
    auto four = [&](const char* p) { const __m128i x = _mm_loadu_si128((const __m128i*)p); return _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi32(x, w0), _mm_cmpeq_epi32(x, w1)), _mm_or_si128(_mm_cmpeq_epi32(x, w2), _mm_cmpeq_epi32(x, w3))); };
    const char* p = from; __try {
        for (; p + 64 <= to; p += 64) if (_mm_movemask_epi8(_mm_or_si128(_mm_or_si128(four(p), four(p + 16)), _mm_or_si128(four(p + 32), four(p + 48))))) return true;
        for (; p + 16 <= to; p += 16) if (_mm_movemask_epi8(four(p))) return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return false;
}
// The same, a piece in each frame: all 16 MB at once takes 8 to 12 ms, a stutter. Ask with known() until it says true.
class Finder {
    struct Ask { Entity v; unsigned model, id; DWORD at, asked; bool done, now; };   // now: part of the pass that's running
    static constexpr size_t PIECE = 0x20000, OVER = ID + MODEL + 4; static constexpr int SOME = 4;   // cars in one pass
    std::vector<Ask> asks; const char* p = nullptr; const char* h = nullptr; const char* last = nullptr;
    void finish() { const DWORD t = GetTickCount(); for (Ask& a : asks) if (a.now) { a.now = false; if (!a.done) { a.done = true; a.id = 0; a.at = t; } } p = nullptr; }
public:
    // True: ID is the car's own (0: not the player's), at most MAXAGE ms old if it's 0. An id stays right as long as the car is there.
    bool known(Entity v, unsigned model, unsigned& id, DWORD maxAge = 3000) {
        const DWORD t = GetTickCount();
        for (Ask& a : asks) if (a.v == v && a.model == model) { a.asked = t; if (a.done && !a.id && t - a.at > maxAge) a.done = false; if (a.done) id = a.id; return a.done; }
        asks.push_back({v, model, 0, t, t, false, false}); return false;
    }
    void tick(const char* heap, size_t size = SIZE) {
        const DWORD t = GetTickCount(); if (asks.empty()) return;
        if (!p) {
            asks.erase(std::remove_if(asks.begin(), asks.end(), [&](const Ask& a) { return t - a.asked > 60000; }), asks.end());
            int n = 0; for (Ask& a : asks) if (!a.done && n < SOME) {
                if (heap && last && last - heap >= (ptrdiff_t)ID && last < heap + size - 256 && (a.id = guarded(last - ID, last + MODEL + 4 + 12, a.v.a, a.v.b, a.model, &last)) != 0) { a.done = true; a.at = t; continue; }
                a.now = true; n++; }
            if (!n) return; if (!heap) { finish(); return; } p = h = heap;
        }
        if (heap != h) { for (Ask& a : asks) a.now = false; p = nullptr; return; }   // the scripts' memory is another one now: from the start
        const char* const end = h + size; MEMORY_BASIC_INFORMATION m;
        for (int gaps = 0; gaps < 8 && p < end; gaps++) {
            m = {}; const char* to = p; const char* const want = (std::min)(p + PIECE, end); bool gap = false;
            while (to < want) { if (!VirtualQuery(to, &m, sizeof m)) { finish(); return; } if (m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) { gap = true; break; } to = (const char*)m.BaseAddress + m.RegionSize; }
            if (gap && to == p) { p = (const char*)m.BaseAddress + m.RegionSize; continue; }   // nothing there
            if (to > want) to = want; bool open = false; unsigned first[SOME]; int k = 0; for (const Ask& a : asks) if (a.now && !a.done && k < SOME) first[k++] = (unsigned)a.v.a;
            const bool look = k && any(p, to, first, k); open = !look && k;
            if (look) for (Ask& a : asks) if (a.now && !a.done) { if ((a.id = guarded(p, to, a.v.a, a.v.b, a.model, &last)) != 0) { a.done = true; a.at = t; } else open = true; }
            if (!open) { finish(); return; }
            p = gap || to >= end ? to : to - OVER; break;
        }
        if (p >= end) finish();
    }
};
}
// 0 when the car isn't the player's own or the id can't be read. A few milliseconds at most; at once when it stands where it was last time.
inline unsigned carId(Entity v, unsigned model) {
    static const char* last = nullptr; const char* h = carid::heap(); if (!h || !v.a) return 0;
    if (last && last - h >= (ptrdiff_t)carid::ID && last < h + carid::SIZE - 256) if (const unsigned id = carid::guarded(last - carid::ID, last + carid::MODEL + 4 + 12, v.a, v.b, model, &last)) return id;
    return carid::find(h, carid::SIZE, v.a, v.b, model, &last);
}
