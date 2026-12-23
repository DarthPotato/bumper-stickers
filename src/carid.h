// The game's own id for a car the player owns: the number its save file knows the car by. It stays the same whatever is done to the car.
// The game's scripts keep a record for every owned car that is in the world: the id, the car's handle 76 bytes later and its model 72 bytes
// after that. It is in the scripts' own memory, 16 MB. Read only. Any other car: 0.
#pragma once
#include <windows.h>
#include <emmintrin.h>
#include <cstring>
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
}
// 0 when the car isn't the player's own or the id can't be read. A few milliseconds at most; at once when it stands where it was last time.
inline unsigned carId(Entity v, unsigned model) {
    static const char* last = nullptr; const char* h = carid::heap(); if (!h || !v.a) return 0;
    if (last && last - h >= (ptrdiff_t)carid::ID && last < h + carid::SIZE - 256) if (const unsigned id = carid::guarded(last - carid::ID, last + carid::MODEL + 4 + 12, v.a, v.b, model, &last)) return id;
    return carid::find(h, carid::SIZE, v.a, v.b, model, &last);
}
