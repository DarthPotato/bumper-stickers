// The whole plugin (src/bumperstickers.cpp) in a made-up game: cars, a clock, keys, the sticker tables, the game's records of owned cars. No game needed.
// The made-up game reads the tables a second after a sticker part goes on, as the real one does "a moment later", so what a car SHOWS is tested, not
// what was meant. build-test.bat runs it.
#undef NDEBUG
#define VICEHOOK_BUILDING
#include <windows.h>
#include <psapi.h>
#include <cassert>
#include <functional>
#include <map>
#include <string>
#include <vector>
static DWORD clock_ = 5000000; static DWORD simTick() { return clock_; }
#define GetTickCount simTick
#include "../src/bumperstickers.cpp"

// ---- the made-up game
struct SimCar { Entity v; unsigned model; std::vector<unsigned> parts; float x; unsigned id; std::vector<int> shows; };   // shows: a design per spot; -1 none, -2 any of several (the game's own choice)
static std::vector<SimCar> sim; static Entity in; static float meX = 0; static int sets = 0, cams = 0, setsMade = 0; static std::vector<std::string> notes, logs; static unsigned long long handles = 0x7700000000001ull;
static void (*script)() = nullptr; static void (*unload)() = nullptr; static KeyboardHandler keyb = nullptr; static void *mainFiber, *scriptFiber; static DWORD wake = 0;
static char *base, *mem; constexpr size_t RECORDS = 0x100000;   // the game's image, and its scripts' memory
struct Late { Entity v; unsigned part; DWORD at; }; static std::vector<Late> late; static std::vector<int> itemCars;
static SimCar* car(Entity v) { for (auto& c : sim) if (c.v == v) return &c; return nullptr; }
// The tables. Never a second good copy in memory: the search would find that one.
struct World { std::vector<unsigned> heap; std::vector<size_t> e, sp, de, li; } w;
static void build() {
    w = World{}; auto& h = w.heap; h.reserve(200000); auto gap = [&] { h.insert(h.end(), 7, 0xABABABAB); };
    for (int i = 0; i < PART_N; i++) { const Part& p = PARTS[i]; gap(); w.e.push_back(h.size()); static unsigned r[12]; r[0] = p.entry; r[2] = p.preset; r[5] = 0xB0D7B343u; r[6] = STICKER_LISTS[p.list].group; r[7] = 0x3400; h.insert(h.end(), r, r + 12); size_t twin = 0; for (int o = 0; o < i; o++) if (PARTS[o].preset == p.preset) twin = w.sp[o]; if (twin) { w.sp.push_back(twin); continue; }   // the Contender's two layouts are one preset
        gap(); w.sp.push_back(h.size()); for (int q = 0; q < p.n; q++) { const Spot& s = SPOTS[p.first + q]; static unsigned x[10]; x[0] = s.name; x[1] = s.tag; x[2] = Tables::shapeWord(s); x[3] = s.size; x[4] = s.pos; x[6] = x[7] = x[9] = 1; x[8] = 2; h.insert(h.end(), x, x + 10); } }
    for (int i = 0; i < DESIGN_N; i++) { gap(); w.de.push_back(h.size()); static unsigned r[22]; r[0] = DESIGNS[i].id; r[2] = (unsigned)DESIGNS[i].tex; r[3] = (unsigned)(DESIGNS[i].tex >> 32); ((unsigned char*)r)[59] = DESIGNS[i].w; ((unsigned char*)r)[60] = DESIGNS[i].h; h.insert(h.end(), r, r + 22); }
    for (int i = 0; i < LIST_N; i++) { gap(); w.li.push_back(h.size()); h.insert(h.end(), STICKER_LISTS[i].d, STICKER_LISTS[i].d + STICKER_LISTS[i].n); } gap(); h.resize(h.size() + 400);
}
static unsigned long long sum() { unsigned long long s = 14695981039346656037ull; for (unsigned x : w.heap) s = (s ^ x) * 1099511628211ull; return s; }
static std::vector<std::vector<unsigned>> graves; static void moveTables() { graves.emplace_back(); graves.back().swap(w.heap); for (auto& x : graves.back()) x = 0; build(); }   // the old place stays readable, all zero
constexpr unsigned PACK = 0xEE00A4FAu;   // one of the mod shop's sticker packs, a part of its own
static std::vector<int> look(int p, const SimCar& c) {   // what the game would put on a car now
    const Part& P = PARTS[p]; const bool pack = std::find(c.parts.begin(), c.parts.end(), PACK) != c.parts.end() && w.heap[w.e[p] + 5] == 0xB0D7B343u; /* a pack has its own designs for every placement with this word */ const auto& L = STICKER_LISTS[P.list]; std::vector<int> r;
    for (int i = 0; i < P.n; i++) { const unsigned char* s = (unsigned char*)&w.heap[w.sp[p] + i * 10]; int hit = -1; if (pack) { r.push_back(s[9] == 4 ? -1 : -2); continue; } for (int q = 0; q < L.n; q++) for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == w.heap[w.li[P.list] + q]) { const unsigned char* c = (unsigned char*)&w.heap[w.de[d]]; if (c[59] == s[9] && c[60] == s[10]) hit = hit == -1 || hit == d ? d : -2; } r.push_back(hit); }
    return r;
}
static void record(const SimCar& c, bool there = true) { char* q = mem + 0x4000 + (c.v.a & 0xFF) * 0x200; const unsigned id = there ? c.id : 0; memcpy(q - 76, &id, 4); memcpy(q, &c.v.a, 8); memcpy(q + 8, &c.v.b, 8); memcpy(q + 72, &c.model, 4); }
static Entity spawn(int part, float x, unsigned id, unsigned other = 1000, bool rec = true) {
    SimCar c; c.v.a = handles++; c.v.b = 0x200; c.model = PARTS[part].model; for (unsigned i = 0; i < 40; i++) c.parts.push_back(other + i); c.x = x; c.id = id; sim.push_back(c); if (id) record(c, rec); return c.v; }
// ---- ViceHook
static uint64_t nid, a_[32], ret[4]; static int na; static bool slow = false;   // slow: each vehicle from the game's list takes a frame's share
void nativeInit(uint64_t i) { nid = i; na = 0; } void nativePush64(uint64_t c) { if (na < 32) a_[na++] = c; }
template <class T> static void give(T v) { memset(ret, 0, sizeof ret); memcpy(ret, &v, sizeof v); }
uint64_t* nativeCall() {
    Entity e; e.a = a_[0]; e.b = a_[1]; SimCar* c = car(e); static Entity me; me.a = 1; me.b = 1; memset(ret, 0, sizeof ret);
    switch (nid) {
    case 0xD1F0E9882BD42914ull: give<BOOL>(c || e == me); break; case 0x6DEF2C9A2589560Cull: give<uint64_t>(c ? c->model : 0); break;
    case 0x6C660BB25792A0F9ull: { Vector3 p; p.x = c ? c->x : meX; give(p); break; } case 0x6471F11FF69D8A77ull: give(me); break; case 0xE5D157829F6B52FEull: give(in); break;
    case 0x93551A734004CA67ull: case 0x0430B50DC8065BD9ull: case 0xAC10A3892CF89A2Eull: give<BOOL>(TRUE); break;
    case 0xCCDFF9A55E50E9F7ull: sets++; give<int>(++setsMade); itemCars.clear(); break; case 0xEFAB646D8ED43960ull: sets--; break;
    case 0xF9ACE1E1A64A83B4ull: for (int i = 0; i < (int)sim.size(); i++) if (std::fabs(sim[i].x - meX) < 70) itemCars.push_back(i); break; case 0x539FE756AA0D1C8Aull: give<int>((int)itemCars.size()); break;
    case 0xF05489EDD8A5D1D3ull: if (slow) { LARGE_INTEGER f, x, y; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&x); do QueryPerformanceCounter(&y); while (y.QuadPart - x.QuadPart < f.QuadPart / 5000); } give<int>(itemCars[(int)a_[0]] + 1); break; case 0xE8C8E64C1A873751ull: give(sim[(int)a_[0] - 1].v); break;
    case 0x582C0998B0981713ull: give<int>((int)clock_); break; case 0xD81D29F467466460ull: give<int>(100 + ++cams); break; case 0x2802AEBAB1981F49ull: cams--; break;
    } return ret;
}
int getVehicleParts(Vehicle v, uint32_t* o, int cap) { SimCar* c = car(v); if (!c) return 0; for (int i = 0; i < (int)c->parts.size() && i < cap; i++) o[i] = c->parts[i]; return (int)c->parts.size(); }
BOOL addVehiclePart(Vehicle v, uint32_t p) { SimCar* c = car(v); if (!c) return FALSE; c->parts.push_back(p); late.push_back({v, p, clock_ + 1000}); return TRUE; }
BOOL removeVehiclePart(Vehicle v, uint32_t p) { SimCar* c = car(v); if (!c) return FALSE; c->parts.erase(std::remove(c->parts.begin(), c->parts.end(), p), c->parts.end()); if (isBumper(p)) { c->shows.clear(); late.erase(std::remove_if(late.begin(), late.end(), [&](const Late& l) { return l.v == v; }), late.end()); } return TRUE; }
void scriptWait(DWORD ms) { wake = clock_ + ms; SwitchToFiber(mainFiber); } void logLine(const char* s) { logs.push_back(s); } void showNotification(const char* s) { notes.push_back(s); }
unsigned int getGameVersion() { return BUILD; } void* getGameBase() { return base; } void drawRect(float, float, float, float, uint32_t) {} void drawText(const char*, float, float, float, uint32_t, int) {} void blockGameInput(uint32_t) {}
void keyboardHandlerRegister(KeyboardHandler h) { keyb = h; } void keyboardHandlerUnregister(KeyboardHandler) { keyb = nullptr; } void scriptRegister(HMODULE, void (*f)()) { script = f; } void scriptUnregister(HMODULE) {} void unloadHandlerRegister(HMODULE, void (*f)()) { unload = f; }
// ---- running it
static void CALLBACK scriptMain(void*) { script(); }
static void frames(int ms) {
    for (const DWORD to = clock_ + ms; (int)(to - clock_) > 0;) {
        clock_ += 16; if (!found) Sleep(1); if ((int)(clock_ - wake) >= 0) SwitchToFiber(scriptFiber);
        for (size_t i = 0; i < late.size();) if ((int)(clock_ - late[i].at) >= 0) { if (SimCar* c = car(late[i].v)) for (int p = 0; p < PART_N; p++) if (PARTS[p].part == late[i].part) c->shows = look(p, *c); late.erase(late.begin() + i); } else i++;
    }
}
static void press(int k) { keyb(k, 0, 0, FALSE, FALSE, FALSE, FALSE); frames(40); }
static bool until(const std::function<bool()>& f, int ms) { for (int t = 0; t < ms; t += 48) { if (f()) return true; frames(48); } return f(); }
static int said(const char* t) { int n = 0; for (auto& s : notes) n += s.find(t) != std::string::npos; return n; } static int logged(const char* t) { int n = 0; for (auto& s : logs) n += s.find(t) != std::string::npos; return n; }
static bool wears(Entity v, int part, const std::vector<int>& want) { SimCar* c = car(v); return c && std::count(c->parts.begin(), c->parts.end(), PARTS[part].part) == 1 && c->shows == want; }
static std::vector<int> picks() { std::vector<int> r; for (int i = 0; i < PARTS[m.part].n; i++) r.push_back(m.pick[i].design); return r; }
static std::string text(const std::wstring& name) { std::string s; if (FILE* f = files::open(name.c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); } return s; }
static void gone(Entity v) { if (in == v) in = Entity{}; sim.erase(std::remove_if(sim.begin(), sim.end(), [&](const SimCar& c) { return c.v == v; }), sim.end()); }
#define STEP(x) (printf("%s\n", x), fflush(stdout))
static int one(int not_ = -1) { for (int p = 0; p < PART_N; p++) { int same = 0; for (int q = 0; q < PART_N; q++) same += PARTS[q].model == PARTS[p].model; if (same == 1 && PARTS[p].n >= 3 && (not_ < 0 || PARTS[p].model != PARTS[not_].model)) return p; } return -1; }   // a car with one layout

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const int P = one(), Q = one(P); assert(P >= 0 && Q >= 0); build(); const auto original = sum();
    base = (char*)VirtualAlloc(nullptr, carid::CODE + 0x10000, MEM_RESERVE, PAGE_READWRITE); char* c = base + carid::CODE; VirtualAlloc(c, 64, MEM_COMMIT, PAGE_READWRITE); mem = (char*)VirtualAlloc(nullptr, carid::SIZE, MEM_RESERVE, PAGE_READWRITE); VirtualAlloc(mem, RECORDS, MEM_COMMIT, PAGE_READWRITE);
    memcpy(c, "\x48\x2B\x05\x09\x00\x00\x00", 7); memcpy(c + 16, &mem, 8);
    mainFiber = ConvertThreadToFiber(nullptr); assert(DllMain(GetModuleHandleW(nullptr), DLL_PROCESS_ATTACH, nullptr) && script && unload && keyb); scriptFiber = CreateFiber(1 << 20, scriptMain, nullptr);
    for (std::wstring e : {L".txt", L".ini", L".txt.damaged", L".txt.damaged2", L".txt.damaged3", L".txt.damaged4", L".txt.damaged5", L".txt.damaged6", L".txt.damaged7", L".txt.damaged8", L".txt.damaged9"}) { const std::wstring old = files::path((files::g_name + e).c_str()); SetFileAttributesW(old.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(old.c_str()); }

    STEP("the key while everything is still being searched for: the menu opens by itself"); Entity a = spawn(P, 2, 0x11110001); in = a; frames(2000); press(keyOpen); assert(!open_); assert(until([] { return open_; }, 60000) && said("getting ready") == 1);
    STEP("a sticker, saved"); press(VK_RIGHT); press(VK_DOWN); press(VK_RIGHT); press(VK_RIGHT); auto A = picks(); assert(std::count(A.begin(), A.end(), -1) == (int)A.size() - 2); press(VK_RETURN); assert(!open_ && said("Stickers saved.") == 1 && cams == 0); frames(4000); assert(wears(a, P, A) && sum() == original);
    assert(cars.size() == 1 && cars[0].id == 0x11110001 && text(saveFile()).find(" id 11110001") != std::string::npos);
    STEP("away and back, in another paint: on again, known by its id"); gone(a); frames(6000); a = spawn(P, 30, 0x11110001, 5000); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); assert(logged("known by its id") && sum() == original && cars.size() == 1);

    STEP("the menu on another car right when one is being dressed"); Entity b = spawn(Q, 3, 0x22220002, 9000);
    for (int delay : {0, 100, 200, 300, 600, 1200, 2400}) {
        gone(a); in = Entity{}; frames(8000); const int before = logged("dressed again"); a = spawn(P, 30, 0x11110001); assert(until([&] { return logged("dressed again") > before; }, 20000)); in = b; if (delay) frames(delay); press(keyOpen); assert(open_);
        press(VK_RIGHT); frames(1000); const auto B = picks(); press(VK_RETURN); assert(!open_); assert(until([&] { return wears(a, P, A) && wears(b, Q, B); }, 25000)); frames(3000); assert(wears(a, P, A) && wears(b, Q, B) && sum() == original); }
    for (int delay : {0, 100, 600}) {   // and a key that opens nothing
        gone(a); in = Entity{}; frames(8000); meX = -20; const int before = logged("dressed again"); a = spawn(P, 30, 0x11110001); assert(until([&] { return logged("dressed again") > before; }, 20000)); if (delay) frames(delay); press(keyOpen); assert(!open_); frames(2500); assert(wears(a, P, A)); meX = 0; }

    STEP("a stranger's car just like the saved one"); in = Entity{}; Entity twin = spawn(P, 6, 0, 1000); frames(15000); assert(car(twin)->shows.empty()); in = twin; press(keyOpen); assert(open_ && m.partBefore < 0); press(VK_RIGHT); press(VK_RIGHT); press(VK_RIGHT); auto T = picks(); press(VK_RETURN); frames(4000); assert(wears(twin, P, T) && wears(a, P, A) && cars.size() == 3);
    press(keyOpen); assert(open_ && m.partBefore == P); press(VK_DELETE); press(VK_RETURN); frames(1000); assert(cars.size() == 2 && said("Stickers removed.") == 1 && std::count_if(cars.begin(), cars.end(), [](const Car& k) { return k.id == 0x11110001; }) == 1); gone(twin);
    STEP("an owned car whose record comes late: one saved car in the end, with the last choice"); gone(a); frames(6000); a = spawn(P, 2, 0x11110001, 1000, false); in = a; assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); press(keyOpen); assert(open_); press(VK_RIGHT); press(VK_RIGHT); press(VK_RIGHT); A = picks(); press(VK_RETURN); frames(1000); assert(cars.size() == 3); record(*car(a)); frames(60000);
    assert(cars.size() == 2 && std::count_if(cars.begin(), cars.end(), [](const Car& k) { return k.id == 0x11110001; }) == 1 && wears(a, P, A)); gone(a); frames(6000); a = spawn(P, 30, 0x11110001, 7000); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000);

    STEP("cancel on a car dressed by its looks, before its record is there: its stickers come back"); gone(a); frames(6000); a = spawn(P, 2, 0x11110001, 7000, false); in = a; assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); press(keyOpen); assert(open_ && m.partBefore < 0); press(VK_RIGHT); press(VK_RIGHT); frames(1500); press(VK_BACK); assert(!open_); assert(until([&] { return wears(a, P, A); }, 20000)); record(*car(a)); frames(60000); assert(wears(a, P, A)); frames(3000);
    STEP("one car saved twice by an older version: the new choice wins, one line is left"); { const Car was = *std::find_if(cars.begin(), cars.end(), [](const Car& k) { return k.id == 0x11110001; }); Car old = was; old.key = ++lastKey; cars.push_back(old); in = a; press(keyOpen); assert(open_ && m.partBefore == P); press(VK_OEM_PLUS); frames(1500); press(VK_RETURN); frames(1000); assert(std::count_if(cars.begin(), cars.end(), [](const Car& k) { return k.id == 0x11110001; }) == 1);
      for (Car& k : cars) if (k.id == 0x11110001) std::copy(was.pick, was.pick + MAX_SPOTS, k.pick); assert(save()); gone(a); frames(6000); a = spawn(P, 2, 0x11110001, 7000); in = a; assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); }

    STEP("the size keys on the layout row"); in = a; press(keyOpen); assert(open_); press(VK_UP); assert(m.row == 0); press(VK_OEM_PLUS); press(VK_ADD); press(VK_DOWN); assert(m.pick[m.order[0]].size == 1.f); press(VK_BACK); assert(!open_); frames(3000); assert(wears(a, P, A));

    STEP("the tables move while the game reads them: nothing is written to the old place"); press(keyOpen); press(VK_RIGHT); frames(700); assert(applier.holding() >= 0); moveTables(); frames(4000); assert(sum() == original); for (unsigned x : graves.back()) assert(!x);
    press(VK_BACK); frames(2000); assert(until([] { return found && !applier.lost && !open_ && applier.holding() < 0; }, 120000)); assert(until([&] { return wears(a, P, A); }, 120000)); if (open_) press(VK_BACK); frames(4000); assert(wears(a, P, A) && sum() == original);

    STEP("one sticker's entry is gone: what the car wore stays on while it searches"); press(keyOpen); if (!open_) assert(until([] { return open_; }, 60000)); press(VK_RIGHT); frames(500); const int d = m.pick[m.order[m.row - 1]].design; press(VK_BACK); frames(3500); assert(wears(a, P, A)); { unsigned& x = w.heap[w.de[d] + 2]; press(keyOpen); assert(open_); x ^= 1; const int told = said("the game moved its stickers"); press(VK_RIGHT); frames(400); assert(!open_ && said("the game moved its stickers") == told + 1); frames(1500); assert(wears(a, P, A)); x ^= 1; }
    assert(until([] { return open_; }, 60000)); press(VK_BACK); assert(until([&] { return wears(a, P, A) && applier.holding() < 0; }, 15000)); frames(3500); assert(until([] { return applier.holding() < 0; }, 4000)); assert(wears(a, P, A) && sum() == original);

    STEP("a car whose layout is never found, next to one that is fine: no search after search"); in = Entity{}; { const int searches = logged("searching again"); unsigned& x = w.heap[w.e[Q]]; x ^= 1; frames(30000); gone(a); gone(b); frames(3000); a = spawn(P, 30, 0x11110001); b = spawn(Q, 40, 0x22220002, 9000); frames(600000); const int n = logged("searching again") - searches; printf("   %d searches in ten minutes\n", n); assert(n >= 1 && n <= 6 && wears(a, P, A)); x ^= 1; assert(until([&] { return car(b)->shows.size() > 0; }, 1300000)); frames(3000); }

    STEP("a saved sticker that's never found: the others go on after a while"); { frames(25000); for (Car& k : cars) if (k.id == 0x11110001) for (int i = 0, d = 0; i < PARTS[P].n; i++) if (k.pick[i].design < 0) { while (std::count(A.begin(), A.end(), d) || !Applier::inList(P, d)) d++; k.pick[i].design = A[i] = d; }   // a sticker on every spot
      gone(a); frames(6000); a = spawn(P, 30, 0x11110001); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); std::vector<int> want = A; int lost = -1; for (int& k : want) if (k >= 0 && lost < 0) { lost = k; k = -1; } assert(lost >= 0); w.heap[w.de[lost]] ^= 1; frames(30000); gone(a); a = spawn(P, 30, 0x11110001); assert(until([&] { return wears(a, P, want); }, 400000)); w.heap[w.de[lost]] ^= 1; tables.forget(); tables.find(stop); frames(25000); gone(a); frames(6000); a = spawn(P, 30, 0x11110001); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); }

    STEP("Kerosene: its Off switch and on again; no menu over its menu"); { static uint32_t state = 0; static KeroTickFn tick; KeroseneApiV1 k{}; k.size = sizeof k; k.abi_major = 1; k.context = &k; k.menu_create = [](void*, const char*) -> KeroMenu { return 1; }; k.add_action = [](void*, KeroMenu, const char*, const char*, KeroActionFn, void*) -> KeroItem { return 1; }; k.register_tick = [](void*, KeroTickFn f, void*) -> int32_t { tick = f; return 0; }; k.get_state = [](void*) -> uint32_t { return state; }; k.notify = [](void*, const char*) {};
      in = a; assert(kerosene_addon_init(&k) == KEROSENE_OK); press(keyOpen); press(VK_RIGHT); assert(open_); kerosene_addon_shutdown(); frames(100); assert(!open_ && cams == 0); frames(4000); assert(sum() == original && wears(a, P, A));
      press(keyOpen); assert(!open_); page::opened(); assert(said("switched off in Kerosene") == 1); gone(a); frames(3000); a = spawn(P, 30, 0x11110001); frames(20000); assert(car(a)->shows.empty());
      assert(kerosene_addon_init(&k) == KEROSENE_OK); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000);
      in = a; wanted = true; state = KEROSENE_STATE_MENU_OPEN; tick(nullptr, 0); frames(3000); assert(!open_); state = 0; tick(nullptr, 0); frames(100); assert(open_ && !wanted); press(VK_BACK); frames(3000);
      STEP("   the button while the menu is open already: no second camera later"); state = KEROSENE_STATE_MENU_OPEN; tick(nullptr, 0); wanted = true; press(keyOpen); assert(open_ && cams == 1); page::opened(); state = 0; tick(nullptr, 0); frames(500); assert(open_ && cams == 1); press(VK_BACK); frames(3000); assert(!open_ && cams == 0);
      STEP("   off in the middle of a look around: the car isn't dressed"); gone(a); frames(6000); a = spawn(P, 30, 0x11110001); const int before = logged("dressed again"); { unsigned id = 0; assert(until([&] { return owned.known(a, PARTS[P].model, id); }, 6000) && id == 0x11110001); }   /* it would go on in the very next look */ slow = true; for (int i = 0; i < 400 && !set; i++) frames(16); assert(set && logged("dressed again") == before); kerosene_addon_shutdown(); slow = false; frames(20000); assert(logged("dressed again") == before && car(a)->shows.empty() && !set && !sets); assert(kerosene_addon_init(&k) == KEROSENE_OK); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); }

    STEP("two owned cars that look alike, the second one's record comes late: each keeps its own"); { const size_t n = cars.size(); in = Entity{}; Car other; for (const Car& k : cars) if (k.id == 0x11110001) other = k; other.id = 0x33330003; other.key = ++lastKey; other.made = Vehicle{}; std::reverse(other.pick, other.pick + PARTS[P].n); std::vector<int> O; for (int i = 0; i < PARTS[P].n; i++) O.push_back(other.pick[i].design); assert(O != A); cars.insert(cars.begin(), other);
      Car x = other; x.id = 0; x.key = ++lastKey; for (Pick& p : x.pick) p = Pick{}; x.pick[0].design = O[0] >= 0 ? O[0] : A[0]; std::vector<int> X(O.size(), -1); X[0] = x.pick[0].design; assert(X != O); cars.push_back(x);   // and one without an id, chosen on a car that looks the same too
      gone(a); frames(6000); Entity z = spawn(P, 30, 0x33330003, 1000, false); assert(until([&] { return wears(z, P, X); }, 20000)); frames(3000); record(*car(z)); assert(until([&] { return wears(z, P, O); }, 90000)); frames(3000); a = spawn(P, 40, 0x11110001, 7000); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); assert(cars.size() == n + 2 && wears(z, P, O));
      for (const Car& k : cars) if (k.id == 0x33330003) for (int i = 0; i < PARTS[P].n; i++) assert(k.pick[i].design == O[i]);
      gone(z); cars.erase(std::remove_if(cars.begin(), cars.end(), [&](const Car& k) { return k.id == 0x33330003 || k.key == x.key; }), cars.end()); assert(save()); }
    STEP("a stranger's car that is taken for a saved one: the saved one's look stays as it was"); { gone(a); frames(6000); Car mine; for (const Car& k : cars) if (k.id == 0x11110001) mine = k; Entity z = spawn(P, 2, 0, 7000); in = z; assert(until([&] { return wears(z, P, A); }, 60000)); frames(3000); for (int i = 0; i < 6; i++) car(z)->parts[i] = 60000 + i; frames(60000); for (const Car& k : cars) if (k.id == 0x11110001) assert(k.looks == mine.looks); assert(wears(z, P, A)); gone(z); frames(3000); a = spawn(P, 30, 0x11110001, 7000); assert(until([&] { return wears(a, P, A); }, 20000)); frames(3000); }
    STEP("two saved cars without an id that look alike by now: both are loaded"); { const auto was = cars; Car x = cars[0]; x.id = 0; cars = {x, x}; cars[1].pick[0].size = 1.5f; assert(save()); cars.clear(); load(); assert(cars.size() == 2); cars = was; assert(save()); }

    STEP("a file that couldn't be read at first: the change made meanwhile wins, nothing twice"); { const auto was = cars; for (Car& k : cars) if (k.id == 0x11110001) k.pick[0].size = 2.f; loaded = false; for (size_t i = 0; i < cars.size();) if (cars[i].id != 0x11110001) cars.erase(cars.begin() + i); else i++; assert(save() && cars.size() == was.size()); for (Car& k : cars) if (k.id == 0x11110001) assert(k.pick[0].size == 2.f); }
    STEP("a damaged file: what's good is used, the file is kept"); { const auto was = cars; std::string s = text(saveFile()); const size_t n = cars.size(); s += "car 9E76DE37 E4B96D98 s 0 F2086154 1.000 X 0.0000 id 12345678\ncar nonsense\n\n"; FILE* f = files::open(saveFile().c_str(), L"wb"); fwrite(s.data(), 1, s.size(), f); fclose(f); cars.clear(); load(); assert(loaded && cars.size() == n && logged("2 lines of the saved stickers") == 1 && text(saveFile() + L".damaged").empty()); assert(save() && text(saveFile() + L".damaged") == s && text(saveFile()).find("12345678") == std::string::npos); DeleteFileW(files::path((saveFile() + L".damaged").c_str()).c_str()); cars.clear(); load(); assert(cars.size() == n && text(saveFile() + L".damaged").empty());
      const auto put = [&](const std::string& t) { FILE* o = files::open(saveFile().c_str(), L"wb"); fwrite(t.data(), 1, t.size(), o); fclose(o); cars.clear(); load(); }; const std::string good = text(saveFile()); char l[200]; const auto line = [&](int spot, float size) { sprintf_s(l, "car %08X %08X s %d %08X %.3f 0.0 0.0 id 00000077\n", PARTS[P].model, PARTS[P].part, spot, DESIGNS[A[0] >= 0 ? A[0] : 0].id, size); return std::string(l); };
      const auto kept = [&](const std::string& t, const wchar_t* as) { put(t); assert(loaded && damaged && text(saveFile()) == t); assert(save() && !damaged && text(saveFile() + as) == t); };
      kept(good + line(99, 1), L".damaged"); kept(good + line(PARTS[P].n, 1), L".damaged2"); assert(text(saveFile() + L".damaged") == good + line(99, 1));   // a spot that isn't there; the older copy stays
      kept(good + std::string("car 1\0 2\n", 9), L".damaged3"); kept(good + "car " + std::string(40000, '1') + "\n", L".damaged4"); put(good + line(0, 1)); assert(!damaged && cars.size() == n + 1);
      for (int i = 5; i <= 9; i++) { FILE* o = files::open((saveFile() + L".damaged" + std::to_wstring(i)).c_str(), L"wb"); fclose(o); } const std::wstring ninth = files::path((saveFile() + L".damaged9").c_str()); SetFileAttributesW(ninth.c_str(), FILE_ATTRIBUTE_READONLY); put(good + line(99, 1)); assert(damaged && !save() && text(saveFile()) == good + line(99, 1));   // no copy: not written over
      SetFileAttributesW(ninth.c_str(), FILE_ATTRIBUTE_NORMAL); assert(save() && text(saveFile() + L".damaged9") == good + line(99, 1)); for (int i = 1; i <= 9; i++) DeleteFileW(files::path((saveFile() + L".damaged" + (i > 1 ? std::to_wstring(i) : L"")).c_str()).c_str()); cars = was; damaged = false; assert(save()); }

    STEP("a car with a sticker pack: the player's stickers, not the pack's"); { Entity k = spawn(Q, 3, 0x33330003, 7000); car(k)->parts.push_back(PACK); in = k; press(keyOpen); if (!open_) assert(until([] { return open_; }, 60000)); press(VK_RIGHT); press(VK_DOWN); press(VK_RIGHT); press(VK_RIGHT); const auto K = picks(); assert(std::count(K.begin(), K.end(), -1) < (int)K.size());
      press(VK_RETURN); frames(4000); assert(wears(k, Q, K) && sum() == original); gone(k); frames(6000); k = spawn(Q, 30, 0x33330003, 7000); car(k)->parts.push_back(PACK); assert(until([&] { return wears(k, Q, K); }, 20000)); frames(3000); assert(sum() == original); gone(k); frames(3000); }

    STEP("stickers out of the packs: the car's own first, any pack on any car, next to standard ones"); { Entity k = spawn(Q, 3, 0x33330004, 7000); car(k)->parts.push_back(PACK); in = k; press(keyOpen); if (!open_) assert(until([] { return open_; }, 60000)); assert(m.own == 1 && (int)m.groups.size() == 4 + 19 && m.groups[4] == 4 + 1);
      while (m.row != 1) press(VK_DOWN); press(VK_RIGHT); assert(picks()[m.order[0]] >= 0 && picks()[m.order[0]] < STANDARD_N); press(VK_UP); if (m.layouts.size() > 1) assert(m.row == 0); while (m.row != PARTS[Q].n + 1) press(VK_UP);   /* the group's row is over the layout's */ const auto before = picks(); press(VK_LEFT); assert(m.groups[m.group] == 4 + 18); press(VK_RIGHT); for (int i = 0; i < 4; i++) press(VK_RIGHT); assert(m.groups[m.group] == 4 + 1 && picks() == before); press(VK_DELETE); press(VK_OEM_PLUS); press('R'); assert(picks() == before);   // keys for a spot do nothing here
      press(VK_DOWN); while (m.row != 2) press(VK_DOWN); std::vector<int> seen; do { press(VK_RIGHT); const int d = picks()[m.order[1]]; if (d >= 0) { assert(inGroup(d, 4 + 1) && d >= STANDARD_N); seen.push_back(d); } } while (picks()[m.order[1]] >= 0); std::sort(seen.begin(), seen.end()); assert(seen.size() == 39 && std::unique(seen.begin(), seen.end()) == seen.end()); press(VK_RIGHT);
      press(VK_TAB); assert(m.groups[m.group] == 4); press(VK_DOWN); press('R'); const int other = picks()[m.order[2]]; assert(inGroup(other, 4) && !inGroup(other, 0)); const auto K = picks(); press(VK_RETURN); frames(4000); assert(wears(k, Q, K) && sum() == original);
      gone(k); frames(6000); cars.clear(); load(); k = spawn(Q, 30, 0x33330004, 7000); assert(until([&] { return wears(k, Q, K); }, 20000)); frames(3000); assert(sum() == original);   // read back from the file, and without its pack
      in = k; car(k)->x = 2; press(keyOpen); assert(open_ && m.own == -1 && m.group == 4 && picks() == K); press(VK_BACK); frames(3000); lastGroup = 0; assert(wears(k, Q, K) && sum() == original); gone(k); frames(3000); }

    STEP("the plugin goes with the menu open and a list being read"); in = a; press(keyOpen); assert(open_); press(VK_RIGHT); frames(500); set = ITEMSET::CREATE_ITEMSET(TRUE); assert(sets == 1); unload(); assert(!open_ && cams == 0 && sets == 0 && sum() == original && !keyb);
    printf("PASS: %d lines in the log, %d messages\n", (int)logs.size(), (int)notes.size()); return 0;
}
