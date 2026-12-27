// Finds the game's bumper sticker tables in memory and puts chosen stickers on one car. Game thread only, but for Tables::find.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "main.h"
#include "data.h"
constexpr unsigned BUMPER_SLOT = 0xE9E16D84u;
constexpr int DESIGN_N = (int)_countof(DESIGNS), PART_N = (int)_countof(PARTS), LIST_N = (int)_countof(STICKER_LISTS), MAX_SPOTS = 8, STANDARD_N = DESIGN_N - PACK_DESIGN_N;   // the first STANDARD_N designs are in the game's own bumper lists, the rest in the sticker packs
struct Pick { int design = -1; float size = 1.f, dx = 0.f, dy = 0.f; };   // design -1: empty. dx, dy: moved, in the bumper's own units

inline float fromHalf(unsigned h) { h &= 0xFFFF; const int e = h >> 10 & 31, m = h & 1023; const float v = e ? std::ldexp(1.f + m / 1024.f, e - 15) : std::ldexp(m / 1024.f, -14); return h & 0x8000 ? -v : v; }
inline unsigned toHalf(float f) {
    unsigned s = 0; if (f < 0) { s = 0x8000; f = -f; } if (!(f > 6.2e-5f)) return s; if (f > 65000.f) f = 65000.f;
    int e; const float m = std::frexp(f, &e); unsigned r = (unsigned)std::lround((m * 2 - 1) * 1024); e += 14; if (r == 1024) { r = 0; e++; } return s | (unsigned)e << 10 | r;
}
inline bool peek(const void* p, void* o, size_t n) { SIZE_T g; return ReadProcessMemory(GetCurrentProcess(), p, o, n, &g) && g == n; }
inline bool poke(void* p, const void* o, size_t n) { SIZE_T g; return WriteProcessMemory(GetCurrentProcess(), p, o, n, &g) && g == n; }

// The search goes through all of the game's memory, and this plugin's stack and heap are in there too: a copy of a table left behind in one of them looks
// just like the table, and stickers would be written there. So every copy is in a static, which is part of the DLL: the search leaves those out.
constexpr int MAX_LIST = 128;
// The sixth word of a placement says what kind of place it is. A sticker pack (a part from the mod shop, slot 0xD1588A4A) names a kind and a list of its own, and the
// game takes that list for every such placement on the car. So while our stickers go on, the bumper's has a kind that no pack names.
constexpr unsigned BODY = 0xB0D7B343u, NO_PACK = 1;
struct Tables {
    unsigned *entry[PART_N]{}, *spots[PART_N]{}, *design[DESIGN_N]{}, *list[LIST_N]{};
    // The names of the pictures the game loads when this part goes on a car: those of its list and one more. A design whose picture isn't among them stays invisible, unless something else on the car loads it.
    unsigned long long* pics[PART_N]{}; int picsFound = 0;
    unsigned short chance[PART_N]{}; int found = 0; unsigned long ms = 0; static constexpr int ALL = 3 * PART_N + DESIGN_N + LIST_N;
    static unsigned shapeWord(const Spot& s) { return 3u | s.w << 8 | s.h << 16 | (unsigned)s.flag << 24; }
    static bool isRun(const unsigned* b, const Part& p) { for (int q = 0; q < p.n; q++, b += 10) { const Spot& s = SPOTS[p.first + q]; if (b[0] != s.name || b[1] != s.tag || b[2] != shapeWord(s) || b[3] != s.size || b[4] != s.pos) return false; } return true; }
    // About 15 seconds, so on a thread of its own.
    // STOP: give up (the plugin is being unloaded).
    void find(const volatile LONG& stop) {
        const DWORD t0 = GetTickCount(); constexpr size_t PART = 4u << 20, EXTRA = 1024; std::vector<unsigned> store((PART + EXTRA) / 4); unsigned* buf = store.data(); const char *mine = (char*)buf, *mineEnd = mine + PART + EXTRA;
        struct Key { unsigned v; int kind, i; }; std::vector<Key> keys; std::vector<unsigned char> maybe(65536);
        for (int i = 0; i < PART_N; i++) { keys.push_back({PARTS[i].entry, 0, i}); keys.push_back({PARTS[i].part, 4, i}); keys.push_back({SPOTS[PARTS[i].first].name, 1, i}); }
        for (int i = 0; i < DESIGN_N; i++) keys.push_back({DESIGNS[i].id, 2, i}); for (int i = 0; i < LIST_N; i++) keys.push_back({STICKER_LISTS[i].d[0], 3, i});
        std::sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.v < b.v; }); for (auto& k : keys) maybe[k.v & 0xFFFF] = 1;
        MEMORY_BASIC_INFORMATION m;
        for (char* a = nullptr; found < ALL && !stop && VirtualQuery(a, &m, sizeof m); a = (char*)m.BaseAddress + m.RegionSize) {
            if (m.State != MEM_COMMIT || m.Type == MEM_IMAGE || (m.Protect & (PAGE_GUARD | PAGE_WRITECOMBINE | PAGE_NOCACHE)) || !(m.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE))) continue;
            for (size_t o = 0; o < m.RegionSize && found < ALL && !stop; o += PART) {
                const size_t left = m.RegionSize - o, ask = left < PART + EXTRA ? left : PART + EXTRA; char* base = (char*)m.BaseAddress + o; SIZE_T got = 0;
                if ((mine < base + ask && base < mineEnd) || !ReadProcessMemory(GetCurrentProcess(), base, buf, ask, &got)) continue; if (got < ask) memset((char*)buf + got, 0, ask - got);
                for (size_t i = 0; i * 4 < PART && i * 4 + 4 <= got; i++) {
                    const unsigned v = buf[i]; if (!maybe[v & 0xFFFF]) continue; const size_t room = got / 4 - i; unsigned* at = (unsigned*)(base + i * 4);
                    for (auto k = std::lower_bound(keys.begin(), keys.end(), v, [](const Key& x, unsigned y) { return x.v < y; }); k != keys.end() && k->v == v; ++k) {
                        if (k->kind == 0) { const Part& p = PARTS[k->i]; if (room >= 12 && !buf[i + 1] && buf[i + 2] == p.preset && buf[i + 6] == STICKER_LISTS[p.list].group && (buf[i + 7] & 0xFFFF) <= 0x3C00) { if (!entry[k->i]) { entry[k->i] = at; chance[k->i] = (unsigned short)buf[i + 7]; found++; } } }
                        else if (k->kind == 1) { const Part& p = PARTS[k->i]; if (room >= (size_t)p.n * 10 && isRun(buf + i, p)) { if (!spots[k->i]) { spots[k->i] = at; found++; } } }
                        else if (k->kind == 2) { const Design& d = DESIGNS[k->i]; if (room >= 22 && buf[i + 2] == (unsigned)d.tex && buf[i + 3] == (unsigned)(d.tex >> 32) && ((unsigned char*)(buf + i))[59] == d.w && ((unsigned char*)(buf + i))[60] == d.h) { if (!design[k->i]) { design[k->i] = at; found++; } } }
                        else if (k->kind == 4) { if (i >= 2 && room >= 10 && !pics[k->i] && buf[i - 2] == 0x100 && buf[i + 2] == buf[i + 3] && buf[i + 6] == buf[i + 7] && buf[i + 6] == picsOf(k->i)) { auto* p = (unsigned long long*)(buf[i + 8] | (unsigned long long)buf[i + 9] << 32); if (goodPics(k->i, p)) { pics[k->i] = p; picsFound++; found++; } } }
                        else { const auto& l = STICKER_LISTS[k->i]; if (room >= (size_t)l.n && !memcmp(buf + i, l.d, l.n * 4)) { if (!list[k->i]) { bool taken = false; for (auto x : list) taken |= x == at; if (!taken) { list[k->i] = at; found++; } } } }
                    }
                }
            }
        }
        ms = GetTickCount() - t0;
    }
    static unsigned picsOf(int part) { return (unsigned)STICKER_LISTS[PARTS[part].list].n + 1; }
    // Every standard design of the part's list is in there, and nothing else but one.
    static bool goodPics(int part, const void* at) {
        static unsigned long long now[MAX_LIST]; const auto& l = STICKER_LISTS[PARTS[part].list]; const int n = (int)picsOf(part); if (n > MAX_LIST || !at || (size_t)at & 7 || !peek(at, now, n * 8)) return false;
        int has = 0; for (int q = 0; q < n; q++) for (int d = 0; d < STANDARD_N; d++) if (DESIGNS[d].tex == now[q]) { if (std::find(l.d, l.d + l.n, DESIGNS[d].id) == l.d + l.n) return false; has++; break; } return has == l.n;
    }
    bool ready(int p) const { return entry[p] && spots[p] && list[PARTS[p].list]; }
    // Is everything for this part still what the game's files say? The game moves these tables now and then while it runs. Only with the
    // game's own values in place (nothing held by an Applier). WHY: what isn't, for the log.
    bool sound(int i, const char** why = nullptr) const {
        const char* none; if (!why) why = &none; const Part& p = PARTS[i]; const auto& l = STICKER_LISTS[p.list]; static unsigned e[12], s[MAX_SPOTS * 10], now[MAX_LIST]; *why = "layout"; if (l.n > MAX_LIST) return false;
        if (!ready(i) || !peek(entry[i], e, 48) || e[0] != p.entry || e[1] || e[2] != p.preset || e[6] != l.group || (unsigned short)e[7] != chance[i]) return false;
        *why = "spots"; if (!peek(spots[i], s, p.n * 40) || !isRun(s, p)) return false;
        *why = "sticker list"; return peek(list[p.list], now, l.n * 4) && !memcmp(now, l.d, l.n * 4);
    }
    // The same for one design. A design that wasn't found is never shown or written to, so nothing is wrong with it.
    bool soundDesign(int k) const { static unsigned d[22]; return !design[k] || (peek(design[k], d, 88) && d[0] == DESIGNS[k].id && d[2] == (unsigned)DESIGNS[k].tex && d[3] == (unsigned)(DESIGNS[k].tex >> 32) && ((unsigned char*)d)[59] == DESIGNS[k].w && ((unsigned char*)d)[60] == DESIGNS[k].h); }
    void forget() { *this = Tables{}; }
};

// Everything a car wears now. A car can have well over 128 parts.
inline std::vector<unsigned> partsOf(Vehicle v) { std::vector<unsigned> p(1024); const int n = getVehicleParts(v, p.data(), (int)p.size()); p.resize(n < 0 ? 0 : std::min<size_t>(n, p.size())); return p; }
inline bool isBumper(unsigned part) { for (const Part& o : PARTS) if (o.part == part) return true; return false; }
// Takes every bumper sticker part off.
inline bool clearBumper(Vehicle v) { bool any = false; for (unsigned p : partsOf(v)) if (isBumper(p)) { removeVehiclePart(v, p); any = true; } return any; }

// Puts picks into the game's tables and the part on the car. The tables stay changed until release(): the game reads them a moment after
// the part goes on, so hold them until over(). Then the car keeps its stickers and other cars get the usual ones.
class Applier {
    enum { ITSELF = -1, CHANCE = -2, KIND = -3, PICS = -4 };
    struct Change { void* at; size_t n; int of; unsigned char was[MAX_LIST * 8], now[MAX_LIST * 8]; };   // one place written to: before and after. OF: a design's number, CHANCE, KIND, or ITSELF: long enough to be known by what was written
    Tables& t; int held = -1; Change changes[2 * MAX_SPOTS + 4]; int count = 0; bool ok = true; Vehicle car{}; bool adding = false; DWORD offAt = 0, since = 0;
    bool write(void* at, const void* v, size_t n, int of = ITSELF) {
        if (count == (int)_countof(changes) || n > sizeof changes->was) return false; Change& c = changes[count]; c.at = at; c.n = n; c.of = of; memcpy(c.now, v, n);
        if (!peek(at, c.was, n) || !poke(at, v, n)) return false; count++; return true;
    }
    // Two bytes say nothing about whose memory it is by now: what's around them has to be the same thing still.
    bool ours(const Change& c, int part) const {
        static unsigned r[7]; if (c.of == ITSELF || c.of == PICS) return true;
        if (c.of == CHANCE || c.of == KIND) return peek((char*)c.at - (c.of == KIND ? 20 : 28), r, 28) && r[0] == PARTS[part].entry && !r[1] && r[2] == PARTS[part].preset && r[6] == STICKER_LISTS[PARTS[part].list].group;
        const Design& d = DESIGNS[c.of]; return peek((char*)c.at - 59, r, 16) && r[0] == d.id && r[2] == (unsigned)d.tex && r[3] == (unsigned)(d.tex >> 32);
    }
public:
    explicit Applier(Tables& tables) : t(tables) {}
    int holding() const { return held; }
    Vehicle whose() const { return car; }
    bool over() const { return held >= 0 && !adding && GetTickCount() - since > 2600; }   // the game has read the tables: give them back
    bool strict = true;   // a sticker that wasn't found: refuse, so it's searched for again. False: put the others on
    // Can this layout show it? A standard one if it's in the layout's list, one of a pack anywhere.
    static bool inList(int part, int d) { if (d >= STANDARD_N) return true; const auto& l = STICKER_LISTS[PARTS[part].list]; return std::find(l.d, l.d + l.n, DESIGNS[d].id) != l.d + l.n; }
    // The pictures of the chosen designs that this part doesn't load take the place of pictures nobody chose.
    bool load(int part, const std::vector<unsigned>& chosen) {
        static unsigned long long now[MAX_LIST]; const int n = (int)Tables::picsOf(part); std::vector<unsigned long long> want; for (unsigned id : chosen) for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == id) want.push_back(DESIGNS[d].tex);
        if (!t.pics[part] || !Tables::goodPics(part, t.pics[part]) || !peek(t.pics[part], now, n * 8)) return true;   // not found: the standard ones and those of the car's own pack show all the same
        bool any = false; for (auto x : want) { if (std::find(now, now + n, x) != now + n) continue; for (int q = 0; q < n; q++) { bool free = false; for (int d = 0; d < STANDARD_N && !free; d++) free = DESIGNS[d].tex == now[q]; if (free && std::find(want.begin(), want.end(), now[q]) == want.end()) { now[q] = x; any = true; break; } } }
        return !any || write(t.pics[part], now, n * 8, PICS);
    }
    bool put(Vehicle v, int part, const Pick* pick) {
        release(); const Part& p = PARTS[part]; bool good = t.sound(part, &why); for (int i = 0; i < p.n && good; i++) if (const int d = pick[i].design; d >= 0 && d < DESIGN_N && (!t.soundDesign(d) || (strict && !t.design[d] && inList(part, d)))) { good = false; why = "sticker"; }
        if (!good) { lost = true; return false; }   // not what the files say: leave it alone, look again
        static unsigned was[MAX_SPOTS][10]; if (!peek(t.spots[part], was, p.n * 40)) return false;
        held = part; ok = true; bool used[5][4]{}; unsigned char code[DESIGN_N][2]; bool has[DESIGN_N]{}; std::vector<unsigned> chosen;
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < p.n; i++) {   // a shape number of its own for each design: first those that can keep theirs
            const int d = pick[i].design; if (d < 0 || d >= DESIGN_N || !t.design[d] || !inList(part, d) || has[d]) continue; int w = DESIGNS[d].w, h = DESIGNS[d].h;
            if (used[w][h]) { if (!pass) continue; bool got = false; for (int x = 0; x < 4 && !got; x++) for (int y = 0; y < 4 && !got; y++) if (!used[x][y]) { w = x; h = y; got = true; } if (!got) continue; }
            used[w][h] = true; has[d] = true; code[d][0] = (unsigned char)w; code[d][1] = (unsigned char)h; chosen.push_back(DESIGNS[d].id);
            if (w != DESIGNS[d].w || h != DESIGNS[d].h) ok &= write((char*)t.design[d] + 59, code[d], 2, d);
        }
        const unsigned char none[2] = {4, 0};
        for (int i = 0; i < p.n; i++) {
            static unsigned r[10]; memcpy(r, was[i], 40); const int d = pick[i].design; const bool on = d >= 0 && d < DESIGN_N && has[d]; memcpy((char*)r + 9, on ? code[d] : none, 2);
            if (on) { float fx, fy; natural(DESIGNS[d], fx, fy); const float s = std::clamp(pick[i].size, .4f, 2.5f); r[3] = toHalf(fx / s) | toHalf(fy / s) << 16; r[4] = toHalf(fromHalf(r[4]) + pick[i].dx) | toHalf(fromHalf(r[4] >> 16) + pick[i].dy) << 16; }
            ok &= write(t.spots[part] + i * 10, r, 40);
        }
        const auto& l = STICKER_LISTS[p.list]; if (chosen.empty()) chosen.push_back(l.d[0]); static unsigned now[MAX_LIST]; for (int q = 0; q < l.n; q++) now[q] = chosen[q % chosen.size()]; ok &= write(t.list[p.list], now, l.n * 4);
        ok &= load(part, chosen); const unsigned short always = 0; ok &= write(t.entry[part] + 7, &always, 2, CHANCE);
        unsigned kind = 0; if (peek(t.entry[part] + 5, &kind, 4) && kind == BODY) ok &= write(t.entry[part] + 5, &NO_PACK, 4, KIND);
        if (!ok) { release(); return false; }   // the car keeps what it has
        if (clearBumper(v)) offAt = GetTickCount();
        car = v; adding = true; since = GetTickCount(); return true;
    }
    // Call every frame. Off and on again in one go changes nothing for the game, so the new part waits a moment. True: it went on now.
    bool tick(bool now = false) { if (!adding || (!now && GetTickCount() - offAt < 250)) return false; adding = false; since = GetTickCount(); ok = addVehiclePart(car, PARTS[held].part) != FALSE; return true; }
    bool worked() const { return ok; }
    bool lost = false; const char* why = "";   // the tables aren't where they were: search again; what was wrong
    void release() {   // everything back as the game had it. A place that no longer holds what was written there isn't ours any more: left alone
        const int part = held; adding = false; held = -1; static unsigned char is[MAX_LIST * 8];
        while (count) { const Change& c = changes[--count]; if (peek(c.at, is, c.n) && !memcmp(is, c.now, c.n) && ours(c, part)) poke(c.at, c.was, c.n); }
    }
    // How often a design's picture would fit across and up the bumper (bigger: smaller sticker), as the game's own spots have it.
    static void natural(const Design& d, float& x, float& y) {
        static const float T[4][4] = {{55, 32, 16, 16}, {54, 32, 16, 8}, {28, 28, 15, 15}, {25, 25, 14, 14}}; static const float RATIO[4] = {1, 2, 4, 8}; x = T[d.w][d.h]; y = x * RATIO[d.w];
    }
};
