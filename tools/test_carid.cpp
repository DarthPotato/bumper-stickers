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
    check(carid::guarded(h + 3 * 0x40000, h + 4 * 0x40000, A, B, M, &w) == 0, "memory that isn't there: no crash"); puts(bad ? "FAILED" : "PASS"); return bad;
}
