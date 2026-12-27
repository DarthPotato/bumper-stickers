// Offline test of carid.h: a made-up 16 MB with holes in it, one owned car's record, and things that look like one.
#include "../src/carid.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
int bad = 0; void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
void put(char* at, unsigned id, unsigned long long a, unsigned long long b, unsigned model) { memcpy(at - 76, &id, 4); memcpy(at, &a, 8); memcpy(at + 8, &b, 8); memcpy(at + 72, &model, 4); }
int main() {
    char* h = (char*)VirtualAlloc(nullptr, carid::SIZE, MEM_RESERVE, PAGE_READWRITE); const unsigned long long A = 0xE30E7A3711F74D2Eull, B = 0x000200256B2B490Dull; const unsigned M = 0x0B6B7ED5; const char* w = nullptr;
    for (size_t o = 0; o < carid::SIZE; o += 0x40000) if (o / 0x40000 % 7 != 3) VirtualAlloc(h + o, 0x40000, MEM_COMMIT, PAGE_READWRITE);
    check(carid::find(h, carid::SIZE, A, B, M, &w) == 0, "nothing there");
    for (int i = 0; i < 3000; i++) { char* q = h + (rand() % 63) * 0x40000ull + (rand() % 0x3F0 + 1) * 0x100 + rand() % 8 * 4; MEMORY_BASIC_INFORMATION m; VirtualQuery(q, &m, sizeof m); if (m.State == MEM_COMMIT) put(q, i % 3 ? 0x12345678 : 2, A, i % 3 == 1 ? B ^ 0x100000000ull : B, i % 3 == 2 ? M ^ 1 : M); }
    check(carid::find(h, carid::SIZE, A, B, M, &w) == 0, "another car's handle, another model, a small number: none taken");
    for (size_t off : {(size_t)0x4A4E30, (size_t)0x4A4E34, (size_t)0x4A4E38, (size_t)0x4A4E3C, (size_t)0x40000 - 80, (size_t)76, carid::SIZE - 92}) { MEMORY_BASIC_INFORMATION m; VirtualQuery(h + off, &m, sizeof m); if (m.State != MEM_COMMIT) { printf("skipped %zX\n", off); continue; } char old[164]; memcpy(old, h + off - 76, 164); put(h + off, 0xCAFE1234, A, B, M); char t[60]; sprintf_s(t, "found at %zX", off); check(carid::find(h, carid::SIZE, A, B, M, &w) == 0xCAFE1234 && w == h + off, t); check(carid::guarded(w - 76, w + 88, A, B, M, &w) == 0xCAFE1234, "  and again where it was"); memcpy(h + off - 76, old, 164); check(carid::guarded(w - 76, w + 88, A, B, M, &w) == 0, "  gone once it's gone"); }
    LARGE_INTEGER f, x, y; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&x); for (int i = 0; i < 20; i++) carid::find(h, carid::SIZE, A, B, M, &w); QueryPerformanceCounter(&y); printf("%.2f ms a search\n", (y.QuadPart - x.QuadPart) * 50. / f.QuadPart);
    check(carid::guarded(h + 3 * 0x40000, h + 4 * 0x40000, A, B, M, &w) == 0, "memory that isn't there: no crash");
    // The same search in pieces. The records are put right before, across and after the pieces' edges and the holes.
    int wrong = 0, places = 0, ticks = 0; double most = 0;
    std::vector<size_t> edges; MEMORY_BASIC_INFORMATION run; for (char* r = h; r < h + carid::SIZE && VirtualQuery(r, &run, sizeof run); r = (char*)run.BaseAddress + run.RegionSize) if (run.State == MEM_COMMIT) { const size_t from = r - h, to = from + run.RegionSize; edges.push_back(from); edges.push_back(to); for (size_t e = from + 0x20000; e < to; e += 0x20000 - 152) edges.push_back(e); }   // as Finder goes: from the start of each run, 128 KB at a time, 152 bytes twice
    for (size_t edge : edges) for (int d = -240; d <= 240; d += 12) {
        char* q = h + (((long long)edge + d) & ~3ll); if (q < h + 76 || q + 92 > h + carid::SIZE) continue; MEMORY_BASIC_INFORMATION m, m2; VirtualQuery(q - 76, &m, sizeof m); VirtualQuery(q + 91, &m2, sizeof m2); if (m.State != MEM_COMMIT || m2.State != MEM_COMMIT) continue;
        char was[168]; memcpy(was, q - 76, 168); put(q, 0x00ABCDEF, A + 1, B, M); carid::Finder f1; Entity e; e.a = A + 1; e.b = B; unsigned id = 7; int n = 0; bool got = false;
        while (!(got = f1.known(e, M, id)) && n < 500) { f1.tick(h); n++; } places++; ticks = std::max(ticks, n); if (!got || id != 0x00ABCDEF) { if (wrong++ < 5) printf("  missed at %zx after %d\n", (size_t)(q - h), n); } memcpy(q - 76, was, 168); }
    check(!wrong && places > 300, "in pieces: found at every edge"); printf("%d places, at most %d frames\n", places, ticks);
    { carid::Finder f2; Entity e[6]; unsigned id = 7; for (int i = 0; i < 6; i++) { e[i].a = A + 10 + i; e[i].b = B; f2.known(e[i], M, id); } char* q = h + 0x4A4E30; put(q, 0x00123456, e[5].a, B, M); int n = 0;
      for (; n < 1000; n++) { QueryPerformanceCounter(&x); f2.tick(h); QueryPerformanceCounter(&y); most = std::max(most, (y.QuadPart - x.QuadPart) * 1000. / f.QuadPart); bool all = true; for (auto& v : e) all &= f2.known(v, M, id, 60000); if (all) break; }
      check(n <= 2 * 129 && f2.known(e[5], M, id) && id == 0x00123456 && f2.known(e[0], M, id, 60000) && id == 0, "six cars at once: the owned one and five that aren't"); printf("%d frames, at most %.3f ms in one\n", n, most);
      { carid::Finder f3; for (int i = 0; i < 4; i++) { e[i].a = A + 100 + i; f3.known(e[i], M, id); } double sum = 0; int k = 0; most = 0; bool all = false; while (!all && k < 1000) { QueryPerformanceCounter(&x); f3.tick(h); QueryPerformanceCounter(&y); const double t = (y.QuadPart - x.QuadPart) * 1000. / f.QuadPart; sum += t; most = std::max(most, t); k++; all = f3.known(e[3], M, id, 60000); } printf("four cars that aren't owned: %d frames, %.4f ms each, at most %.3f\n", k, sum / k, most); }
      unsigned z = 9; check(!f2.known(e[0], M, z, 0) || z == 0, "asked again"); f2.tick(nullptr); f2.tick(nullptr); check(f2.known(e[0], M, z, 60000) && z == 0, "no memory: not owned, no crash"); }
    puts(bad ? "FAILED" : "PASS"); return bad;
}
