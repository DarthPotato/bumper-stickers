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
    for (int i = 0; i < PART_N; i++) { const Part& p = PARTS[i]; gap(); e[i] = heap.size(); static unsigned r[12]; r[0] = p.entry; r[2] = p.preset; r[5] = 0xB0D7B343u; r[6] = STICKER_LISTS[p.list].group; r[7] = 0x3400; heap.insert(heap.end(), r, r + 12); for (int o = 0; o < i; o++) if (PARTS[o].preset == p.preset) sp[i] = sp[o]; if (sp[i]) continue;   // the Contender's two layouts are one preset
        gap(); sp[i] = heap.size(); for (int q = 0; q < p.n; q++) { const Spot& s = SPOTS[p.first + q]; static unsigned x[10]; x[0] = s.name; x[1] = s.tag; x[2] = Tables::shapeWord(s); x[3] = s.size; x[4] = s.pos; x[6] = x[7] = x[9] = 1; x[8] = 2; heap.insert(heap.end(), x, x + 10); } }
    for (int i = 0; i < DESIGN_N; i++) { gap(); de[i] = heap.size(); static unsigned r[22]; r[0] = DESIGNS[i].id; r[2] = (unsigned)DESIGNS[i].tex; r[3] = (unsigned)(DESIGNS[i].tex >> 32); ((unsigned char*)r)[59] = DESIGNS[i].w; ((unsigned char*)r)[60] = DESIGNS[i].h; heap.insert(heap.end(), r, r + 22); }
    for (int i = 0; i < LIST_N; i++) { gap(); li[i] = heap.size(); heap.insert(heap.end(), STICKER_LISTS[i].d, STICKER_LISTS[i].d + STICKER_LISTS[i].n); } gap(); heap.resize(heap.size() + 400); assert(heap.size() < 200000);
    Tables t; t.find(go); printf("found %d of %d in %lu ms\n", t.found, Tables::ALL, t.ms); assert(t.found == Tables::ALL); static Applier a(t); int tested = 0;   // static, as in the plugin: what it keeps has to be in the program itself
    // No second good copy anywhere, or the search may find that one: so the memory is compared by a sum. And what is found has to be at the exact place.
    auto sum = [&] { unsigned long long h = 14695981039346656037ull; for (unsigned x : heap) h = (h ^ x) * 1099511628211ull; return h; }; const auto before = sum();
    auto exact = [&](const unsigned* in) { for (int i = 0; i < PART_N; i++) if (t.entry[i] != in + e[i] || t.spots[i] != in + sp[i]) return false; for (int i = 0; i < DESIGN_N; i++) if (t.design[i] != in + de[i]) return false; for (int i = 0; i < LIST_N; i++) if (t.list[i] != in + li[i]) return false; return true; }; assert(exact(heap.data()));
    for (int p = 0; p < PART_N; p++) { const Part& P = PARTS[p]; const auto& L = STICKER_LISTS[P.list]; Pick k[MAX_SPOTS]; auto idx = [&](int q) { for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == L.d[q]) return d; return -1; };
        for (int i = 0; i < P.n; i++) k[i].design = i == 1 ? -1 : idx(9 + i);   // neighbours in the list share a shape: the hard case
        k[0].dx = .01f; k[0].size = 2; assert(a.put(Vehicle{}, p, k)); assert(on == 0); assert(a.tick(true) && a.worked() && !a.tick(true)); assert(on == P.part); assert((t.entry[p][7] & 0xFFFF) == 0);
        for (int i = 0; i < P.n; i++) { const unsigned char* s = (unsigned char*)(t.spots[p] + i * 10); int fit = 0; unsigned hit = 0; for (int q = 0; q < L.n; q++) for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == t.list[P.list][q]) { const unsigned char* c = (unsigned char*)t.design[d]; if (c[59] == s[9] && c[60] == s[10]) { fit = 1; assert(!hit || hit == DESIGNS[d].id); hit = DESIGNS[d].id; } } assert(fit == (i != 1)); if (i != 1) assert(hit == DESIGNS[k[i].design].id); assert(s[9] < 5 && s[10] < 4); }
        a.release(); assert(sum() == before); tested++; }
    Pick none[MAX_SPOTS]; assert(a.put(Vehicle{}, 0, none)); a.release(); assert(sum() == before);
    assert(a.put(Vehicle{}, 0, none)); t.entry[0][7] = 0x12345678; const unsigned theirs = t.entry[0][7]; a.release(); assert(t.entry[0][7] == theirs); t.entry[0][7] = 0x3400; assert(sum() == before);   // somebody else wrote there since: left alone, the rest put back
    int used = -1; for (int d = 0; d < DESIGN_N && used < 0; d++) if (Applier::inList(0, d)) used = d; const int other = (used + 1) % DESIGN_N; Pick one[MAX_SPOTS]; one[0].design = used;
    for (unsigned* x : {t.spots[0] + 3, t.entry[0] + 2, t.list[PARTS[0].list] + 5, t.design[used] + 2}) { *x ^= 1; const auto wrong = sum(); a.lost = false; assert(!a.put(Vehicle{}, 0, one) && a.lost && *a.why && sum() == wrong); *x ^= 1; }   // anything unexpected: nothing written
    { unsigned* x = t.design[other] + 2; *x ^= 1; const auto odd = sum(); a.lost = false; assert(!t.soundDesign(other) && a.put(Vehicle{}, 0, one) && !a.lost); a.release(); assert(sum() == odd); *x ^= 1; }   // another sticker's entry doesn't matter
    { assert(a.put(Vehicle{}, 0, one)); t.entry[0][0] = t.entry[0][2] = 0; const auto theirs = sum(); a.release(); assert(sum() != theirs && t.entry[0][7] == 0); t.entry[0][0] = PARTS[0].entry; t.entry[0][2] = PARTS[0].preset; t.entry[0][7] = 0x3400; assert(sum() == before); }   // the place is another thing's now, and holds the zero written there by chance: left alone
    { assert(a.put(Vehicle{}, 0, one)); a.strict = true; a.release(); unsigned* x = t.design[used]; t.design[used] = nullptr; a.lost = false; assert(!a.put(Vehicle{}, 0, one) && a.lost && sum() == before); a.strict = false; a.lost = false; assert(a.put(Vehicle{}, 0, one) && !a.lost); a.release(); a.strict = true; t.design[used] = x; assert(sum() == before); }   // a sticker that wasn't found: refused, or left out when asked to
    { assert(!a.over() && a.put(Vehicle{}, 0, one) && !a.over() && !a.tick()); Sleep(270); assert(!a.over() && a.tick() && !a.over()); a.release(); assert(!a.over() && sum() == before); }   // it isn't over while the part still has to go on
    for (int k = 0; k < 40; k++) for (int i = 0; i < PART_N; i++) { t.sound(i); if (i < DESIGN_N) t.soundDesign(i); }   // some minutes of play: now the checks have had copies of everything in their hands
    for (int k = 0; k < 40; k++) { assert(a.put(Vehicle{}, k, one) || a.lost); a.release(); }
    { const size_t size = heap.size() * 4; unsigned* const moved = (unsigned*)VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE); memcpy(moved, heap.data(), size);   // behind everything else, so a copy left in the heap or on the stack is found first
      for (auto& x : heap) x = 0xCDCDCDCD; const auto junk = sum(); a.lost = false; assert(!t.sound(0) && !a.put(Vehicle{}, 0, one) && a.lost && sum() == junk); t.forget(); a.lost = false; t.find(go); assert(t.found == Tables::ALL && exact(moved));   // the game moved them all: refused, and found again at the new place, not in a copy of our own
      on = 0; assert(a.put(Vehicle{}, 0, one) && a.tick(true) && a.worked() && on == PARTS[0].part); a.release(); assert(sum() == junk); memcpy(heap.data(), moved, size); assert(sum() == before); VirtualFree(moved, 0, MEM_RELEASE); t.forget(); }
    { t.find(go); assert(t.found == Tables::ALL && t.sound(0) && exact(heap.data())); }
    assert(sum() == before); printf("PASS: %d layouts, every spot gets its own sticker, memory put back\n", tested);
}
