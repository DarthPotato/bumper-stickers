// Offline test of stickers.h on made-up tables. No game needed.
#include <cassert>
#include <cstdio>
#define VICEHOOK_BUILDING
#include "../src/stickers.h"
static unsigned on = 0; int removed = 0;
int getVehicleParts(Vehicle, uint32_t* o, int) { if (on) o[0] = on; return on ? 1 : 0; } BOOL addVehiclePart(Vehicle, uint32_t p) { on = p; return TRUE; } BOOL removeVehiclePart(Vehicle, uint32_t p) { if (on == p) { on = 0; removed++; } return TRUE; }
static const volatile LONG go = 0;   // never told to stop
int main() {
    for (float f : {30.f, 120.f, 55.f, -0.0385f, 0.4494f, 0.f, 1.f, 0.25f}) assert(std::fabs(fromHalf(toHalf(f)) - f) <= std::fabs(f) * .001f + 1e-6f); assert(toHalf(.25f) == 0x3400 && toHalf(1.f) == 0x3C00);
    for (auto& s : SPOTS) { assert(toHalf(fromHalf(s.pos)) == (s.pos & 0xFFFF)); assert(s.w < 5 && s.h < 4); }
    std::vector<unsigned> heap; heap.reserve(200000);   // no second copy left behind by a growing vector
    std::vector<size_t> e(PART_N), sp(PART_N), de(DESIGN_N), li(LIST_N); auto gap = [&] { heap.insert(heap.end(), 7, 0xABABABAB); };
    for (int i = 0; i < PART_N; i++) { const Part& p = PARTS[i]; gap(); e[i] = heap.size(); unsigned r[12] = {p.entry, 0, p.preset, 0, 0, 0xB0D7B343u, STICKER_LISTS[p.list].group, 0x3400}; heap.insert(heap.end(), r, r + 12); gap(); sp[i] = heap.size(); for (int q = 0; q < p.n; q++) { const Spot& s = SPOTS[p.first + q]; unsigned x[10] = {s.name, s.tag, Tables::shapeWord(s), s.size, s.pos, 0, 1, 1, 2, 1}; heap.insert(heap.end(), x, x + 10); } }
    for (int i = 0; i < DESIGN_N; i++) { gap(); de[i] = heap.size(); unsigned r[22] = {DESIGNS[i].id, 0, (unsigned)DESIGNS[i].tex, (unsigned)(DESIGNS[i].tex >> 32)}; ((unsigned char*)r)[59] = DESIGNS[i].w; ((unsigned char*)r)[60] = DESIGNS[i].h; heap.insert(heap.end(), r, r + 22); }
    for (int i = 0; i < LIST_N; i++) { gap(); li[i] = heap.size(); heap.insert(heap.end(), STICKER_LISTS[i].d, STICKER_LISTS[i].d + STICKER_LISTS[i].n); } gap(); heap.resize(heap.size() + 400); assert(heap.size() < 200000);
    Tables t; t.find(go); printf("found %d of %d in %lu ms\n", t.found, Tables::ALL, t.ms); assert(t.found == Tables::ALL); const auto before = heap; Applier a(t); int tested = 0;
    for (int p = 0; p < PART_N; p++) { const Part& P = PARTS[p]; const auto& L = STICKER_LISTS[P.list]; Pick k[MAX_SPOTS]; auto idx = [&](int q) { for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == L.d[q]) return d; return -1; };
        for (int i = 0; i < P.n; i++) k[i].design = i == 1 ? -1 : idx(9 + i);   // neighbours in the list share a shape: the hard case
        k[0].dx = .01f; k[0].size = 2; assert(a.put(Vehicle{}, p, k)); assert(on == 0); assert(a.tick(true) && a.worked() && !a.tick(true)); assert(on == P.part); assert((t.entry[p][7] & 0xFFFF) == 0);
        for (int i = 0; i < P.n; i++) { const unsigned char* s = (unsigned char*)(t.spots[p] + i * 10); int fit = 0; unsigned hit = 0; for (int q = 0; q < L.n; q++) for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == t.list[P.list][q]) { const unsigned char* c = (unsigned char*)t.design[d]; if (c[59] == s[9] && c[60] == s[10]) { fit = 1; assert(!hit || hit == DESIGNS[d].id); hit = DESIGNS[d].id; } } assert(fit == (i != 1)); if (i != 1) assert(hit == DESIGNS[k[i].design].id); assert(s[9] < 5 && s[10] < 4); }
        a.release(); assert(heap == before); tested++; }
    Pick none[MAX_SPOTS]; assert(a.put(Vehicle{}, 0, none)); a.release(); assert(heap == before);
    assert(a.put(Vehicle{}, 0, none)); t.entry[0][7] = 0x12345678; const unsigned theirs = t.entry[0][7]; a.release(); assert(t.entry[0][7] == theirs); t.entry[0][7] = before[e[0] + 7]; assert(heap == before);   // somebody else wrote there since: left alone, the rest put back
    int used = -1; for (int d = 0; d < DESIGN_N && used < 0; d++) if (Applier::inList(0, d)) used = d; const int other = (used + 1) % DESIGN_N; Pick one[MAX_SPOTS]; one[0].design = used;
    for (unsigned* x : {t.spots[0] + 3, t.entry[0] + 2, t.list[PARTS[0].list] + 5, t.design[used] + 2}) { *x ^= 1; const auto wrong = heap; a.lost = false; assert(!a.put(Vehicle{}, 0, one) && a.lost && *a.why && heap == wrong); *x ^= 1; }   // anything unexpected: nothing written
    { unsigned* x = t.design[other] + 2; *x ^= 1; const auto odd = heap; a.lost = false; assert(!t.soundDesign(other) && a.put(Vehicle{}, 0, one) && !a.lost); a.release(); assert(heap == odd); *x ^= 1; }   // another sticker's entry doesn't matter
    { std::vector<unsigned> moved = heap; for (auto& x : heap) x = 0xCDCDCDCD; const auto junk = heap; a.lost = false; assert(!t.sound(0) && !a.put(Vehicle{}, 0, one) && a.lost && heap == junk); t.forget(); a.lost = false; t.find(go); assert(t.found == Tables::ALL && (t.spots[0] < heap.data() || t.spots[0] >= heap.data() + heap.size()));   // the game moved them all: refused, found again in a copy, and it works there
      const auto there = moved, first = before; on = 0; assert(a.put(Vehicle{}, 0, one) && a.tick(true) && a.worked() && on == PARTS[0].part); a.release(); assert(moved == there && before == first && heap == junk); heap = moved; for (auto& x : moved) x = 0; t.forget(); }
    { t.find(go); assert(t.found == Tables::ALL && t.sound(0)); }
    assert(heap == before); { std::vector<unsigned> copy = heap; t.forget(); for (auto& x : heap) x = 0; t.find(go); assert(t.found == Tables::ALL && t.sound(0)); heap = copy; } printf("PASS: %d layouts, every spot gets its own sticker, memory put back\n", tested);
}
