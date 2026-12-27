// Bumper Stickers: pick single bumper stickers, live on your car. ViceHook plugin, story build 1.0.2.1 only.
#include "stickers.h"
#include "natives.h"
#include "carid.h"
#include "files.h"
#include "page.h"
#include <cstdarg>
#include <cstdio>
#include <string>
namespace {
constexpr DWORD BUILD = 1794606036; int keyOpen = VK_OEM_5; std::string keyName = "\\";   // the key next to ] (every F key belongs to a launcher or a mod menu)
Tables tables; Applier applier(tables); volatile LONG found = 0; volatile LONG stop = 0; HMODULE self;
std::wstring saveFile() { return files::g_name + L".txt"; }
void note(const char* f, ...) { char s[400]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a); logLine(s); }
DWORD WINAPI finder(LPVOID) {
    tables.find(stop); if (stop) FreeLibraryAndExitThread(self, 0); int cars = 0; for (int i = 0; i < PART_N; i++) cars += tables.ready(i); int d = 0; for (auto x : tables.design) d += x != nullptr; note("BumperStickers: %d of %d tables in %lu ms: %d of %d bumper layouts, %d of %d stickers", tables.found, Tables::ALL, tables.ms, cars, PART_N, d, DESIGN_N); for (int i = 0; i < PART_N && !stop; i++) if (!tables.ready(i)) note("BumperStickers: missing model %08X part %08X: entry %d spots %d", PARTS[i].model, PARTS[i].part, tables.entry[i] != nullptr, tables.spots[i] != nullptr); InterlockedExchange(&found, 1); FreeLibraryAndExitThread(self, 0); }
// The search, on a thread of its own that keeps this plugin in memory until it's done.
HANDLE searcher = nullptr;
bool search() {
    if (searcher) CloseHandle(searcher); searcher = nullptr;
    HMODULE m; if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&finder), &m)) return false;
    const HANDLE t = CreateThread(nullptr, 0, finder, nullptr, 0, nullptr); if (!t) { FreeLibrary(m); return false; } searcher = t; return true;
}
// The search again, when the game has moved its tables. FAILS: searches since everything last stayed right for a whole round of checks (20 s); each one
// makes the next wait longer. A car that could be dressed says nothing about the next one, whose layout may be the one that's never found.
bool wanted = false; int fails = 0; DWORD searched = 0;   // wanted: the player waits for the menu, so it opens by itself after the search
bool anyReady() { for (int i = 0; i < PART_N; i++) if (tables.ready(i)) return true; return false; }

// ---- What each car wears. A car the player owns is known by the game's own id for it (carid.h), so nothing done to it matters. Any other
// car is known by its model and its other parts (paint, wheels...), which are kept up to date while it's around.
struct Car { unsigned model = 0, part = 0, id = 0; Pick pick[MAX_SPOTS]; std::vector<unsigned> looks; int key = 0; Vehicle made{}; };   // made: the car it was chosen on in the menu, since the game was started
std::vector<Car> cars; int lastKey = 0;
bool real(const Vehicle& v) { static const Vehicle none{}; return memcmp(&v, &none, sizeof v) && ENTITY::DOES_ENTITY_EXIST(v); }
int partIndex(unsigned model, unsigned part) { for (int i = 0; i < PART_N; i++) if (PARTS[i].model == model && PARTS[i].part == part) return i; return -1; }
std::vector<unsigned> looksOf(Vehicle v) { std::vector<unsigned> r = partsOf(v); r.erase(std::remove_if(r.begin(), r.end(), isBumper), r.end()); std::sort(r.begin(), r.end()); return r; }
float alike(const std::vector<unsigned>& a, const std::vector<unsigned>& b) { if (a.empty() || b.empty()) return a.empty() && b.empty() ? 1.f : 0.f; size_t same = 0; for (unsigned x : a) same += std::binary_search(b.begin(), b.end(), x); return 2.f * same / (a.size() + b.size()); }
unsigned carId(Vehicle v) { return carId(v, ENTITY::GET_ENTITY_MODEL(v)); }
bool sameCar(const Car& a, const Car& b) { return a.model == b.model && (a.id || b.id ? a.id == b.id : alike(a.looks, b.looks) >= .9f); }
carid::Finder owned;   // the same for the cars around, without a stutter
// Two cars the player owns are never the same one, however alike they are. LATER: -2 when its id is still being looked for. Then a car without an id may
// also be a saved one that has one (its record may come late): fine for putting stickers on, but the menu would change or empty the saved car's
// for a stranger's that looks the same, so there it isn't. ID: the car's.
int carOf(Vehicle v, bool later = false, unsigned* idOut = nullptr) {
    const unsigned model = ENTITY::GET_ENTITY_MODEL(v); if (!idOut && std::none_of(cars.begin(), cars.end(), [&](const Car& c) { return c.model == model; })) return -1;
    unsigned id = 0; if (later) { if (!owned.known(v, model, id)) return -2; } else id = carId(v); if (idOut) *idOut = id;
    if (id) for (int i = 0; i < (int)cars.size(); i++) if (cars[i].id == id) return cars[i].model == model ? i : -1;
    const auto looks = looksOf(v); int best = -1; float score = .9f;   // two random cars of a model were 60 to 75 % alike
    for (int i = 0; i < (int)cars.size(); i++) if (cars[i].model == model) { const float a = alike(looks, cars[i].looks); if (a >= score && (!cars[i].id || (later && !id))) { score = a; best = i; } }
    return best;
}
// The game's id for V is known now, and it wears the stickers of the saved car KEY. If another saved car has that id, that one is V's own: false, unless
// the player chose these on V itself, before the id was there. Then the other one is an older choice for the same car.
bool nowOwned(int key, unsigned id, Vehicle v) {
    const auto mine = std::find_if(cars.begin(), cars.end(), [&](const Car& c) { return c.key == key; }); if (mine == cars.end()) return true;
    if (!(mine->made == v) && std::any_of(cars.begin(), cars.end(), [&](const Car& c) { return c.id == id && c.key != key; })) return false;
    cars.erase(std::remove_if(cars.begin(), cars.end(), [&](const Car& c) { return c.id == id && c.key != key; }), cars.end()); for (Car& c : cars) if (c.key == key) c.id = id; return true;
}
bool loaded = false;   // false: the file is there but couldn't be read, so it isn't written over either
bool damaged = false;   // some of it couldn't be used: a copy is made before it's written over
bool keepCopy() {   // never over an older copy, as long as there's room
    const std::wstring from = files::path(saveFile().c_str()); for (int i = 1; i <= 9; i++) { const std::wstring to = from + L".damaged" + (i > 1 ? std::to_wstring(i) : L""); if (CopyFileW(from.c_str(), to.c_str(), i < 9)) { note("BumperStickers: the file as it was is kept as %ls", to.substr(to.find_last_of(L'\\') + 1).c_str()); return true; } if (GetLastError() != ERROR_FILE_EXISTS) break; }
    note("BumperStickers: couldn't keep a copy of the damaged file, so it isn't written over (error %lu)", GetLastError()); return false;
}
void load() {
    WIN32_FILE_ATTRIBUTE_DATA a; const bool there = files::info(saveFile().c_str(), &a); FILE* f = files::open(saveFile().c_str(), L"r"); if (!f) { loaded = !there; if (there) note("BumperStickers: couldn't read the saved stickers"); return; }
    std::vector<Car> read; static char line[32768]; int odd = 0;   // odd: lines that aren't what save() writes (damaged, or from a newer version)
    while (fgets(line, sizeof line, f)) { Car c; int at = 0, used = 0; const size_t len = strlen(line); const bool cut = (!len || line[len - 1] != '\n') && !feof(f);   /* too long, or a zero in it */ if (cut) odd++; if (line[0] == '#' || !line[strspn(line, " \t\r\n")]) continue; if (sscanf_s(line, "car %x %x%n", &c.model, &c.part, &at) < 2) { odd++; continue; } const char* s = line + at; unsigned id; Pick p; int spot; bool all = true;
        while (sscanf_s(s, " s %d %x %f %f %f%n", &spot, &id, &p.size, &p.dx, &p.dy, &used) == 5) { s += used; p.design = -1; for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == id) p.design = d; all &= p.design >= 0; if (spot >= 0 && spot < MAX_SPOTS && std::isfinite(p.size) && std::isfinite(p.dx) && std::isfinite(p.dy)) c.pick[spot] = p; else all = false; }
        if (sscanf_s(s, " id %x%n", &c.id, &used) == 1) s += used; while (sscanf_s(s, " p %x%n", &id, &used) == 1) { s += used; c.looks.push_back(id); } std::sort(c.looks.begin(), c.looks.end());
        if (s[strspn(s, " \t\r\n")] || partIndex(c.model, c.part) < 0) { odd++; continue; } for (int i = PARTS[partIndex(c.model, c.part)].n; i < MAX_SPOTS; i++) if (c.pick[i].design >= 0) { c.pick[i] = Pick{}; all = false; } if (!all) odd++; c.key = ++lastKey; read.push_back(c); }
    loaded = !ferror(f); fclose(f); if (!loaded) { note("BumperStickers: couldn't read all of the saved stickers"); return; }
    damaged = odd > 0; if (damaged) note("BumperStickers: %d lines of the saved stickers couldn't be used", odd);   // the next save writes only what was understood
    const size_t changed = cars.size(); for (const Car& c : read) if (std::none_of(cars.begin(), cars.begin() + changed, [&](const Car& o) { return sameCar(o, c); })) cars.push_back(c);   // changed before the file could be read: the change wins
    note("BumperStickers: stickers for %d cars loaded", (int)read.size());
}
bool save() {
    if (!loaded) load(); if (!loaded || (damaged && !keepCopy())) return false; damaged = false; const std::wstring tmp = saveFile() + L".new"; FILE* f = files::open(tmp.c_str(), L"w"); if (!f) return false; fputs("# Bumper Stickers: one car a line\n", f);
    for (auto& c : cars) { fprintf(f, "car %08X %08X", c.model, c.part); for (int i = 0; i < MAX_SPOTS; i++) if (c.pick[i].design >= 0) fprintf(f, " s %d %08X %.3f %.4f %.4f", i, DESIGNS[c.pick[i].design].id, c.pick[i].size, c.pick[i].dx, c.pick[i].dy); if (c.id) fprintf(f, " id %08X", c.id); for (unsigned p : c.looks) fprintf(f, " p %08X", p); fputc('\n', f); }
    const bool ok = !ferror(f); return fclose(f) == 0 && ok && MoveFileExW(files::path(tmp.c_str()).c_str(), files::path(saveFile().c_str()).c_str(), MOVEFILE_REPLACE_EXISTING);
}

// ---- The settings file: which key opens the menu
std::string nameOf(int vk) {   // what's printed on the key without Shift or AltGr, as UTF-8
    const wchar_t w = (wchar_t)(MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR) & 0xFFFF); char s[8]{}; return w > 32 && WideCharToMultiByte(CP_UTF8, 0, &w, 1, s, 7, nullptr, nullptr) > 0 ? s : "";
}
int keyFrom(const std::wstring& t, std::string& name) {   // one character, F1 to F24, or a key code like 0xDC; 0 when it's none of these
    if (t.size() == 1) {
        const SHORT k = VkKeyScanW(t[0]); int vk = k == -1 ? 0 : k & 0xFF; const bool plain = vk && !(k & 0x600);   // no AltGr
        if (t[0] == L'\\' && !plain) vk = MapVirtualKeyW(0x2B, MAPVK_VSC_TO_VK);   // keyboards without a \ key of its own: the key in its place
        else if (vk && !(k & 0xF00)) { name = nameOf(vk); if (name.empty()) name = "the menu key"; return vk; }
        name = nameOf(vk); return name.empty() ? 0 : vk; }
    if (t.size() > 1 && (t[0] == L'F' || t[0] == L'f')) { const int n = _wtoi(t.c_str() + 1); name = "F" + std::to_string(n); return n >= 1 && n <= 24 ? VK_F1 + n - 1 : 0; }
    if (t.size() > 2 && t[0] == L'0' && (t[1] == L'x' || t[1] == L'X')) { const long k = wcstol(t.c_str(), nullptr, 16); if (k <= 6 || k >= 255) return 0; name = nameOf(k); if (name.empty()) { char s[8]; sprintf_s(s, "0x%02lX", k); name = s; } return (int)k; }
    return 0;
}
void settings() {
    const std::wstring ini = files::g_name + L".ini"; WIN32_FILE_ATTRIBUTE_DATA a; if (!files::info(ini.c_str(), &a)) if (FILE* f = files::open(ini.c_str(), L"w")) { fputs("; Bumper Stickers. The key that opens the menu: one character, F1 to F24, or a key code like 0xDC. Read when the game starts.\n[BumperStickers]\nkey=\\\n", f); fclose(f); }
    const std::wstring t = files::iniText(ini.c_str(), L"BumperStickers", L"key", L"\\"); std::string name; int k = keyFrom(t, name); if (!k) { note("BumperStickers: key=%ls isn't a key, using \\", t.c_str()); k = keyFrom(L"\\", name); }
    if (k) { keyOpen = k; keyName = name; } note("BumperStickers: menu on %s (key code %02X)", keyName.c_str(), keyOpen);
}

// ---- The menu
volatile LONG toggle = 0; volatile LONG pressed[256]; volatile bool open_ = false, pad = false;   // pad: the last press was a controller's

bool ends(DWORD k) { return k == VK_BACK || k == VK_ESCAPE || k == VK_RETURN || k == VK_GAMEPAD_A || k == VK_GAMEPAD_B; }   // held, it doesn't count: it may still be down from closing the menu before this one
void keys(DWORD k, WORD, BYTE, BOOL, BOOL alt, BOOL before, BOOL up) { if (up || alt || k > 255) return; pad = k >= VK_GAMEPAD_A && k <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; if ((int)k == keyOpen && !before) InterlockedExchange(&toggle, 1); else if (open_ && !(before && ends(k))) InterlockedIncrement(&pressed[k]); }
bool hit(int k) { return InterlockedExchange(&pressed[k], 0) > 0; }
bool hit(int a, int b) { const bool x = hit(a), y = hit(b); return x || y; }
// The cars looked at already: on (their stickers are on) or not one of the player's. One that isn't is looked at again now and then,
// since a car that just appeared may not have all its parts yet.
struct Seen { Vehicle v; bool on; int part; DWORD at; int key, tries; bool guess = false; };   // key: which saved car it is; tries: times it wasn't one; guess: that one has an id, this car none so far, it only looks like it
std::vector<Seen> seen;
Seen* seenOf(Vehicle v) { for (auto& s : seen) if (s.v == v) return &s; return nullptr; }
void mark(Vehicle v, bool on, int part, int key = 0, bool guess = false) { if (Seen* s = seenOf(v)) *s = {v, on, part, GetTickCount(), key, on ? 0 : s->tries + 1, guess}; else seen.push_back({v, on, part, GetTickCount(), key, on ? 0 : 1, guess}); }
void redo(Vehicle v) { if (Seen* s = seenOf(v)) { s->on = false; s->at = GetTickCount(); s->tries = 0; } }   // dress it again in a moment
DWORD again(const Seen& s) { return s.tries < 3 ? 5000 : s.tries < 6 ? 15000 : 40000; }   // the parts and the id may come late, but not after minutes
bool isOn(Vehicle v) { const Seen* s = seenOf(v); return s && s->on; }
// The menu puts stickers on at once. Another car that was just being dressed hasn't got its own yet then: it's dressed again after that.
void letGo(Vehicle v) { if (applier.holding() >= 0 && !(applier.whose() == v) && !applier.over()) redo(applier.whose()); applier.release(); }
bool putOn(Vehicle v, int part, const Pick* pick) { letGo(v); return applier.put(v, part, pick); }
float away(Vehicle v) { const Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE), q = ENTITY::GET_ENTITY_COORDS(v, TRUE); return std::hypot(p.x - q.x, p.y - q.y); }
struct Menu {
    Vehicle v{}; int part = -1, row = 0, cam = 0, group = 0; std::vector<int> groups; std::vector<int> layouts; int layout = 0; Pick pick[MAX_SPOTS], before[MAX_SPOTS]; int partBefore = -1, own = -1; unsigned stock = 0; std::vector<int> order; DWORD change = 0; bool wait = false, touched = false; float mid = 0, yaw = 0, turn = 0; std::vector<std::vector<Pick>> kept; unsigned rng = 1;
} m;
int kindOf(int d) { return !strncmp(DESIGNS[d].name, "Pair:", 5) ? 1 : !strncmp(DESIGNS[d].name, "Cluster:", 8) ? 2 : 0; }
// The groups of stickers: 0 to 3 the game's own bumper stickers (all, singles, pairs, clusters), from FIRST_PACK on the mod shop's packs.
constexpr int FIRST_PACK = 4, PACK_N = (int)_countof(PACKS); int lastGroup = 0;   // lastGroup: the menu opens with it
int group() { return m.groups[m.group]; }
bool inGroup(int d, int g) { if (g < FIRST_PACK) return d < STANDARD_N && (!g || kindOf(d) == g - 1); const Pack& p = PACKS[g - FIRST_PACK]; return std::find(PACKED + p.first, PACKED + p.first + p.n, d) != PACKED + p.first + p.n; }
void toGroup(int by) { const int n = (int)m.groups.size(); m.group = (m.group + by + n) % n; lastGroup = group(); }
Pick* spot() { return m.row > 0 && m.row <= PARTS[m.part].n ? &m.pick[m.order[m.row - 1]] : nullptr; }   // row 0: the layout, then the spots, the last one: the group (drawn at the top)
std::vector<int> choices() { std::vector<int> r; for (int d = 0; d < DESIGN_N; d++) if (tables.design[d] && Applier::inList(m.part, d) && inGroup(d, group())) r.push_back(d); std::sort(r.begin(), r.end(), [](int a, int b) { const int x = kindOf(a), y = kindOf(b); return x != y ? x < y : _stricmp(DESIGNS[a].name, DESIGNS[b].name) < 0; }); return r; }
void sortSpots() { const Part& p = PARTS[m.part]; m.order.clear(); for (int i = 0; i < p.n; i++) m.order.push_back(i); std::sort(m.order.begin(), m.order.end(), [&](int a, int b) { return fromHalf(SPOTS[p.first + a].pos) > fromHalf(SPOTS[p.first + b].pos); }); }
void show() { m.wait = m.touched = true; m.change = GetTickCount(); }
Vehicle myCar() {
    const Ped me = PLAYER::PLAYER_PED_ID(); Vehicle v = PED::GET_VEHICLE_PED_IS_USING(me, FALSE); if (real(v)) return v;
    v = PLAYER::GET_PLAYERS_LAST_VEHICLE(); if (!real(v)) return Vehicle{}; const Vector3 a = ENTITY::GET_ENTITY_COORDS(me, TRUE), b = ENTITY::GET_ENTITY_COORDS(v, TRUE); const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return x * x + y * y + z * z < 12.f * 12.f ? v : Vehicle{};
}
float across(int spot) { return fromHalf(SPOTS[PARTS[m.part].first + spot].pos) + m.pick[spot].dx; }
float g_rear = 2.25f, g_half = .95f;   // the car's size: middle to rear end, middle to side
void measure() {
    g_rear = 2.25f; g_half = .95f; alignas(16) Vector3 lo{}; alignas(16) Vector3 hi{};   // the game writes them with aligned moves
    const auto key = vh::invoke<unsigned long long>(0x6DEF2C9A2589560Cull, m.v); if (key >> 32) vh::invoke<void>(0x2FAB58182347222Aull, key, &lo, &hi);   // GET_ENTITY_MODEL, GET_MODEL_DIMENSIONS: it wants all 64 bits of the model's name
    if (lo.y < -1.2f && lo.y > -9.f && hi.x > .4f && hi.x < 2.5f) { g_rear = -lo.y; g_half = hi.x; }   // else: an ordinary car's
    note("BumperStickers: size of %08X: x %.2f to %.2f, y %.2f to %.2f, z %.2f to %.2f", ENTITY::GET_ENTITY_MODEL(m.v), lo.x, hi.x, lo.y, hi.y, lo.z, hi.z);
}
void aim(bool jump = false) {   // from behind, turned towards the chosen spot: the outer ones are often round the corner, on the car's side
    const bool on_ = spot() != nullptr; float to = m.turn; if (on_) to += std::clamp((across(m.order[m.row - 1]) - m.mid) * 340.f, -80.f, 80.f); to = std::clamp(to, -100.f, 100.f); m.yaw = jump ? to : m.yaw + (to - m.yaw) * .12f;   // to the left of the car: more than 0
    const float a = m.yaw * .0174533f, s = std::sin(a), c = std::cos(a), big = std::clamp(g_rear / 2.3f, 1.f, 1.5f), far_ = (on_ ? 1.55f : 2.2f) * big * big; const Vector3 on{-(g_half - .2f) * s, -g_rear + .55f * (1 - c), 0.f}, at{on.x - (on_ ? .3f : .4f) * c, on.y + (on_ ? .3f : .4f) * s, .02f}, off{at.x - far_ * s, at.y - far_ * c, .5f * big};   // the car to the right of the menu
    CAM::SET_CAM_COORD(m.cam, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m.v, off), FALSE); CAM::POINT_CAM_AT_COORD(m.cam, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m.v, at)); CAM::SET_CAM_ACTIVE(m.cam, TRUE); CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
}
constexpr const char* READY_SOON = "Bumper Stickers: getting ready, about 20 seconds. Stay at your car, the menu opens by itself.";
// The player asked for the menu, but the tables have to be found first. AGAIN: they were just searched for, so don't go round in circles.
bool wait(const char* why, bool again) {
    if (again) { showNotification("Bumper Stickers: the game's stickers for this car can't be found right now. Try again later."); return false; }
    note("BumperStickers: menu: %s, searching first", why); applier.lost = wanted = true; showNotification(READY_SOON); return false;
}
bool begin(bool again = false) {
    if (!found) { wanted = true; showNotification(READY_SOON); return false; }
    m = Menu{}; m.v = myCar(); if (!real(m.v)) { showNotification("Bumper Stickers: get in your car, or stand next to the last one you drove."); return false; }
    if (ENTITY::GET_ENTITY_SPEED(m.v) > 1.f) { showNotification("Bumper Stickers: stop the car first."); return false; }
    const unsigned model = ENTITY::GET_ENTITY_MODEL(m.v); for (int i = 0; i < PART_N; i++) if (PARTS[i].model == model && tables.ready(i)) m.layouts.push_back(i);
    if (m.layouts.empty()) { note("BumperStickers: no layout for model %08X", model); if (std::any_of(std::begin(PARTS), std::end(PARTS), [&](const Part& p) { return p.model == model; })) return wait("this car's layout wasn't found", again); showNotification("This car has no bumper sticker spots in the game."); return false; }
    if (applier.holding() < 0) {   // better now than in the middle of choosing. While a car is being dressed they were checked a moment ago
        const char* why; for (int i : m.layouts) if (!tables.sound(i, &why)) return wait(why, again); for (int d = 0; d < DESIGN_N; d++) if (!tables.soundDesign(d)) return wait("sticker", again); }
    m.part = m.layouts[0]; const int c = carOf(m.v); if (c >= 0) { const int p = partIndex(cars[c].model, cars[c].part); for (int i = 0; i < (int)m.layouts.size(); i++) if (m.layouts[i] == p) { m.layout = i; m.part = m.partBefore = p; std::copy(cars[c].pick, cars[c].pick + MAX_SPOTS, m.pick); std::copy(cars[c].pick, cars[c].pick + MAX_SPOTS, m.before); } }
    int own = -1; for (unsigned p : partsOf(m.v)) { if (partIndex(model, p) >= 0) m.stock = p; for (int i = 0; i < PACK_N; i++) if (PACKS[i].part == p) own = i; }
    m.own = own; for (int g = 0; g < FIRST_PACK; g++) m.groups.push_back(g); if (own >= 0) m.groups.push_back(FIRST_PACK + own); for (int i = 0; i < PACK_N; i++) if (i != own) m.groups.push_back(FIRST_PACK + i);   // the car's own pack first
    m.group = (int)(std::find(m.groups.begin(), m.groups.end(), lastGroup) - m.groups.begin());
    float lo = 9, hi = -9; for (int l : m.layouts) for (int i = 0; i < PARTS[l].n; i++) { const float x = fromHalf(SPOTS[PARTS[l].first + i].pos); lo = std::min(lo, x); hi = std::max(hi, x); } m.mid = (lo + hi) / 2;   // both layouts together go as far to the left as to the right
    m.rng = GetTickCount() | 1; sortSpots(); for (auto& p : pressed) InterlockedExchange(&p, 0); m.cam = CAM::CREATE_CAMERA_WITH_PARAMS(0x19286A9u, ENTITY::GET_ENTITY_COORDS(m.v, TRUE), Vector3{}, 45.f, TRUE, 2); m.row = m.layouts.size() < 2; measure(); aim(true); if (m.partBefore >= 0 && !isOn(m.v)) { show(); m.touched = false; } open_ = true; wanted = false; return true;
}
void end(bool keep) {
    open_ = false; const bool there = ENTITY::DOES_ENTITY_EXIST(m.v); bool any = false; for (auto& p : m.pick) any |= p.design >= 0;
    if (keep && there && !m.touched) { const int c = carOf(m.v); if (!m.wait) mark(m.v, true, m.part, c < 0 ? 0 : cars[c].key); } else if (keep && there) {
        bool put = true; if (!any) { letGo(m.v); clearBumper(m.v); } else if (m.wait) put = putOn(m.v, m.part, m.pick);
        if (!put) { note("BumperStickers: couldn't put the stickers on (%s)", applier.why); showNotification("Bumper Stickers: couldn't change this car. Try again in about 20 seconds."); mark(m.v, false, -1); }
        else {
            if (!loaded) load();   // before anything is taken out, or an emptied car would come back with the file
            unsigned id = 0; const int c = carOf(m.v, false, &id); if (c >= 0) cars.erase(cars.begin() + c); if (id) cars.erase(std::remove_if(cars.begin(), cars.end(), [&](const Car& o) { return o.id == id; }), cars.end());   /* 0.1.3 could save one car twice */ int key = 0; if (any) { Car n; n.model = PARTS[m.part].model; n.part = PARTS[m.part].part; std::copy(m.pick, m.pick + MAX_SPOTS, n.pick); n.looks = looksOf(m.v); n.id = id; n.made = m.v; n.key = key = ++lastKey; note("BumperStickers: car %08X saved, the game's id for it %08X", n.model, n.id); cars.push_back(n); } mark(m.v, true, m.part, key);
            showNotification(save() ? any ? "Stickers saved." : "Stickers removed." : "Bumper Stickers: couldn't write the save file, so they stay on until you close the game.");
        }
    } else if (there && m.touched) { if (m.partBefore >= 0) putOn(m.v, m.partBefore, m.before); else { letGo(m.v); clearBumper(m.v); if (m.stock) addVehiclePart(m.v, m.stock); if (isOn(m.v)) redo(m.v); } }   // isOn: it wore a saved car's by its looks, those go on again
    m.wait = false; m.change = GetTickCount(); CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); CAM::DESTROY_CAM(m.cam, FALSE);
}
void step(int by) {
    if (m.row > PARTS[m.part].n) { toGroup(by); return; }
    if (m.row == 0) { if (m.layouts.size() < 2) return; const auto from = m.order; Pick old[MAX_SPOTS]; std::copy(m.pick, m.pick + MAX_SPOTS, old); for (auto& p : m.pick) p = Pick{};
        m.kept.resize(m.layouts.size()); m.kept[m.layout].assign(old, old + MAX_SPOTS); m.layout = (m.layout + by + (int)m.layouts.size()) % (int)m.layouts.size(); m.part = m.layouts[m.layout]; sortSpots();
        if (!m.kept[m.layout].empty()) std::copy(m.kept[m.layout].begin(), m.kept[m.layout].end(), m.pick);   // been here: as it was left
        else for (size_t i = 0; i < std::min(from.size(), m.order.size()); i++) { const Pick& p = old[from[i]]; if (p.design >= 0 && Applier::inList(m.part, p.design)) m.pick[m.order[i]].design = p.design; }   // the same stickers, left to right, if this layout can show them
        show(); return; }
    Pick& p = m.pick[m.order[m.row - 1]]; const auto c = choices(); if (c.empty()) return; int at = (int)(std::find(c.begin(), c.end(), p.design) - c.begin()); const int n = (int)c.size() + 1; if (p.design < 0 || at >= (int)c.size()) at = n - 1; at = (at + by + n) % n; p.design = at == n - 1 ? -1 : c[at]; show();
}
void draw() {
    const float x = .03f, w = .33f, y = .16f, h = .036f; const int n = PARTS[m.part].n; drawRect(x, y, w, .062f + h * (n + 2) + .115f, 0x0B0F16E0); drawRect(x, y, w, .004f, 0xFF4F9AFF); drawText("BUMPER STICKERS", x + .012f, y + .016f, .030f, 0xFFFFFFFF, 0);
    char s[160]; for (int r = 0; r <= n + 1; r++) { const float t = y + .062f + h * (r > n ? 0 : r + 1); if (r == m.row) drawRect(x + .004f, t - .003f, w - .008f, h - .002f, 0xFF4F9A50); const char* left; char l[32];
        if (r > n) { static const char* F[] = {"standard, all", "standard, singles", "standard, pairs", "standard, clusters"}; const int g = group(); left = "Stickers"; if (g < FIRST_PACK) sprintf_s(s, "< %s >", F[g]); else sprintf_s(s, g - FIRST_PACK == m.own ? "< this car's pack: %s >" : "< pack: %s >", PACKS[g - FIRST_PACK].name); }
        else if (!r) { left = "Layout"; sprintf_s(s, "< %d of %d >", m.layout + 1, (int)m.layouts.size()); } else { sprintf_s(l, "Spot %d", r); left = l; const Pick& p = m.pick[m.order[r - 1]]; const char* name = p.design < 0 ? "empty" : DESIGNS[p.design].name; sprintf_s(s, strlen(name) > 41 ? "< %.39s... >" : "< %s >", name); }
        drawText(left, x + .012f, t + .004f, .021f, 0xC9D2E0FF, 0); drawText(s, x + w - .012f, t + .004f, .021f, 0xFFFFFFFF, 2); }
    const float t = y + .070f + h * (n + 2); if (pad) { drawText("D-pad: choose a row, change it     LB / RB: turn the view", x + .012f, t, .017f, 0xAAB4C4FF, 0); drawText("A: keep     B: cancel     A keyboard can also move and resize them", x + .012f, t + .028f, .017f, 0xAAB4C4FF, 0); return; }
    drawText("Left / Right: change     Tab: next pack     R: random     Del: empty", x + .012f, t, .017f, 0xAAB4C4FF, 0);
    drawText("W A S D: move     + / -: size     Home: put back", x + .012f, t + .028f, .017f, 0xAAB4C4FF, 0); drawText("Q / E: turn the view     Enter: keep     Backspace: cancel", x + .012f, t + .056f, .017f, 0xAAB4C4FF, 0);
}
void frame() {
    if (!ENTITY::DOES_ENTITY_EXIST(m.v) || !PLAYER::IS_PLAYER_PLAYING(0)) { end(false); return; }
    blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV); aim(); const int rows = PARTS[m.part].n + 2;
    if (hit(VK_BACK, VK_ESCAPE) | hit(VK_GAMEPAD_B)) { end(false); return; } if (hit(VK_RETURN, VK_GAMEPAD_A)) { end(true); return; }
    if (hit(VK_UP, VK_GAMEPAD_DPAD_UP)) m.row = (m.row + rows - 1) % rows, m.turn = 0; if (hit(VK_DOWN, VK_GAMEPAD_DPAD_DOWN)) m.row = (m.row + 1) % rows, m.turn = 0; if (hit(VK_LEFT, VK_GAMEPAD_DPAD_LEFT)) step(-1); if (hit(VK_RIGHT, VK_GAMEPAD_DPAD_RIGHT)) step(1); if (hit('Q', VK_GAMEPAD_LEFT_SHOULDER)) m.turn += 20.f; if (hit('E', VK_GAMEPAD_RIGHT_SHOULDER)) m.turn -= 20.f; m.turn = std::clamp(m.turn, -100.f, 100.f); if (hit(VK_TAB)) toGroup(1);
    if (Pick* const at = spot()) { Pick& p = *at; const Pick was = p; if (hit(VK_DELETE)) p = Pick{};
        if (hit('R')) { const auto c = choices(); m.rng = m.rng * 1664525u + 1013904223u; if (!c.empty()) p.design = c[(m.rng >> 8) % c.size()]; }
        if (hit('A')) p.dx += .006f; if (hit('D')) p.dx -= .006f; if (hit('W')) p.dy += .0025f; if (hit('S')) p.dy -= .0025f; if (hit(VK_OEM_PLUS, VK_ADD)) p.size *= 1.12f; if (hit(VK_OEM_MINUS, VK_SUBTRACT)) p.size /= 1.12f; if (hit(VK_HOME)) { p.dx = p.dy = 0; p.size = 1; }
        p.dx = std::clamp(p.dx, -.2f, .2f); p.dy = std::clamp(p.dy, -.06f, .06f); p.size = std::clamp(p.size, .4f, 2.5f); if (memcmp(&p, &was, sizeof p)) show(); }
    else for (int k : {(int)'R', (int)'A', (int)'D', (int)'W', (int)'S', VK_DELETE, VK_HOME, VK_OEM_PLUS, VK_ADD, VK_OEM_MINUS, VK_SUBTRACT}) hit(k);
    if (m.wait && GetTickCount() - m.change > 300) { m.wait = false; m.change = GetTickCount(); if (!putOn(m.v, m.part, m.pick)) { note("BumperStickers: couldn't put the stickers on (%s)", applier.why); showNotification("Bumper Stickers: the game moved its stickers. Stay at your car, the menu opens again in about 20 seconds."); end(false); wanted = true; return; } }
    draw();
}
// The looks around run a little in each frame: how long one native takes differs a lot from one start of the game to the next (3 to 25 us
// under ViceHook 0.31). go() waits for the next frame once this one's share is used; false: the menu key was pressed or Kerosene switched the mod off, stop here.
struct Share {
    LARGE_INTEGER from{};
    Share() { QueryPerformanceCounter(&from); }
    static bool stopped() { return toggle || kerooff::isOff(); }
    bool go() {
        static const LONGLONG share = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart * 15 / 100000; }();   // 0.15 ms
        if (stopped()) return false; LARGE_INTEGER t; QueryPerformanceCounter(&t); if (t.QuadPart - from.QuadPart < share) return true;
        WAIT(0); owned.tick(carid::heap()); QueryPerformanceCounter(&from); return !stopped();
    }
};
// The vehicles within RADIUS metres, from the game's own search.
int set = 0;   // the game's list while it's read, over several frames: a reload in between has to give it back
// The lists here and below that are read over several frames are static: a reload in between takes the script away without cleaning up behind it.
const std::vector<Vehicle>& around(float radius, Share& share) {
    static std::vector<Vehicle> r; r.clear(); set = ITEMSET::CREATE_ITEMSET(TRUE); if (!ITEMSET::IS_ITEMSET_VALID(set)) { set = 0; return r; }
    vh::invoke<int>(0xF9ACE1E1A64A83B4ull, ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE), radius, set, 2);   // _GET_ENTITIES_NEAR_POINT; 2: vehicles
    const int n = ITEMSET::GET_ITEMSET_SIZE(set); for (int i = 0; i < n && i < 512 && share.go(); i++) if (const int item = ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i, set)) { const Vehicle v = vh::invoke<Vehicle>(0xE8C8E64C1A873751ull, item); if (real(v)) r.push_back(v); }   // _GET_VEHICLE_FROM_INDEXED_ITEM
    ITEMSET::DESTROY_ITEMSET(set); set = 0; return r;
}
// What was done to a car that wears its stickers (paint, wheels, a new spoiler...) goes into the save file, so it's still known next time.
void learn(Share& share) {
    static DWORD last = 0; if (GetTickCount() - last < 4000) return; last = GetTickCount(); bool changed = false; struct Id { int key; unsigned id; Vehicle v; }; static std::vector<Id> ids; ids.clear();
    for (Seen& s : seen) { if (!s.on || !s.key) continue; if (!share.go()) break; if (!real(s.v)) continue; for (Car& c : cars) if (c.key == s.key) {
        if (ENTITY::GET_ENTITY_MODEL(s.v) != c.model) break; unsigned id = 0;
        if (s.guess) { if (owned.known(s.v, c.model, id, 30000) && id) { if (id == c.id) s.guess = false; else redo(s.v); } break; }   // nothing is learned from a car that may be a stranger's
        if (!c.id && !owned.known(s.v, c.model, id, 30000)) id = 0;
        auto looks = looksOf(s.v); if (looks.size() * 10 < c.looks.size() * 7) break;   // half loaded
        const auto parts = partsOf(s.v); if (std::find(parts.begin(), parts.end(), c.part) == parts.end()) { note("BumperStickers: car %08X lost its stickers (a respray or a new preset?), putting them back", c.model); s.on = false; s.at = GetTickCount() - 3000; }
        if (looks != c.looks) { note("BumperStickers: car %08X looks different now (%.0f %% the same)", c.model, 100 * alike(looks, c.looks)); c.looks = looks; changed = true; }
        if (id) { note("BumperStickers: car %08X is one of the player's own, id %08X", c.model, id); ids.push_back({c.key, id, s.v}); } break; } }
    for (const Id& i : ids) if (nowOwned(i.key, i.id, i.v)) changed = true; else { note("BumperStickers: it has stickers of its own, those go on"); redo(i.v); }
    if (changed && !save()) note("BumperStickers: couldn't write the save file");
}
// A saved car nearby: its stickers go back on, one car at a time. The one the player is in goes first.
void dressOne() {
    Share share; for (size_t i = 0; i < seen.size();) { if (!share.go()) return; if (!real(seen[i].v) || away(seen[i].v) > 90.f) seen.erase(seen.begin() + i); else i++; }   // far away the game may drop its look: once more on the way back
    static bool entered = false; const Vehicle in = PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(), FALSE); const bool now = real(in), justIn = now && !entered; entered = now;
    static std::vector<Vehicle> near_; near_.clear(); if (now) near_.push_back(in); for (const Vehicle v : around(70.f, share)) near_.push_back(v);
    for (const Vehicle v : near_) {
        if (!share.go()) { if (justIn) entered = false; return; } if (!real(v)) continue;
        const unsigned model = ENTITY::GET_ENTITY_MODEL(v); if (std::none_of(cars.begin(), cars.end(), [&](const Car& c) { return c.model == model; })) continue;
        const bool mine = now && v == in; if (const Seen* s = seenOf(v)) if (s->on || (!(mine && justIn) && GetTickCount() - s->at < again(*s))) continue;
        const int c = carOf(v, true); if (c == -2) { if (mine) entered = false; continue; }   // its id comes in a moment
        const int p = c < 0 ? -1 : partIndex(cars[c].model, cars[c].part);
        unsigned id = 0; owned.known(v, model, id); const bool sure = c >= 0 && id && id == cars[c].id;   // known by the game's id
        const bool twin = c >= 0 && !mine && !sure && std::any_of(seen.begin(), seen.end(), [&](const Seen& s) { return s.on && s.key == cars[c].key && !(s.v == v); });   // the player's own is here already
        if (p < 0 || twin) { mark(v, false, -1); continue; }
        if (!applier.put(v, p, cars[c].pick)) { mark(v, false, -1); return; }
        const int key = cars[c].key; mark(v, true, p, key, cars[c].id && !sure); note("BumperStickers: car %08X dressed again, %.0f m away%s, known by its %s", model, away(v), mine ? ", in it" : "", sure ? "id" : "looks");
        if (id && !sure && nowOwned(key, id, v)) save();
        return;
    }
    learn(share);
}
HANDLE only = nullptr; const char* off = nullptr;   // off: why the mod does nothing
// Older VISE versions refuse natives while a plugin is unloaded, so a reload with the menu open left the view stuck. The old copy leaves the camera
// here and the new one puts the view back.
const char* CAM_LEFT = "BUMPERSTICKERS_CAMERA";
void viewBack() {
    char s[16]; const DWORD n = GetEnvironmentVariableA(CAM_LEFT, s, sizeof s); if (!n || n >= sizeof s) return; SetEnvironmentVariableA(CAM_LEFT, nullptr);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); CAM::DESTROY_CAM(atoi(s), FALSE); note("BumperStickers: reloaded with the menu open, view put back");
}
void run() {
    note("BumperStickers: version " PAGE_VERSION ", ViceMenu page: %s", page::add(self) ? "added" : "not in this ViceHook"); viewBack();
    while (!PLAYER::IS_PLAYER_PLAYING(0) || !CAM::IS_SCREEN_FADED_IN()) WAIT(500); if (getGameVersion() != BUILD) { showNotification(off = "Bumper Stickers: made for game version 1.0.2.1 only. Off."); note("BumperStickers: wrong game build"); for (;;) WAIT(5000); }
    // Two copies (one in mods, one in VISE's plugins) would write over each other: only the first one runs.
    if (char n[64]; sprintf_s(n, "BumperStickers-%lu", GetCurrentProcessId()) > 0) { only = CreateMutexA(nullptr, FALSE, n); if (only && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(only); only = nullptr; note("BumperStickers: installed twice, this copy stays off"); showNotification(off = "Bumper Stickers is installed twice. Remove one copy."); for (;;) WAIT(5000); } }
    settings(); load(); if (kerooff::now()) { note("BumperStickers: switched off in Kerosene"); while (kerooff::now()) WAIT(500); note("BumperStickers: switched on in Kerosene"); }
    InterlockedExchange(&toggle, 0); WAIT(4000);
    const auto asked = [] { if (InterlockedExchange(&toggle, 0) && !kerooff::now()) { wanted = true; showNotification(READY_SOON); } };   // the menu key, before everything is found: the menu opens by itself then
    for (int tries = 1;; tries++) {   // right after loading the tables may not be there yet
        asked(); InterlockedExchange(&found, 0); if (search()) while (!found) { WAIT(200); asked(); } if (anyReady()) { applier.lost = false; break; }
        note("BumperStickers: no sticker tables found, try %d", tries); if (tries == 4) { showNotification("Bumper Stickers: couldn't find the game's stickers yet. It keeps looking."); InterlockedExchange(&found, 1); applier.lost = true; fails = 4; searched = GetTickCount(); break; }
        for (int i = 0; i < 20; i++) { WAIT(1000); asked(); } tables.forget();
    }
    asked(); if (!wanted && !applier.lost && !kerooff::quiet()) showNotification(("Bumper Stickers ready. Press " + keyName + " at your car.").c_str()); DWORD look = 0, rest = 700, checked = 0; int check = 0, checkDesign = 0; bool waited = false, wasOff = false;
    for (;; WAIT(0)) {
        const bool isOff = kerooff::now(); if (isOff != wasOff) { wasOff = isOff; note("BumperStickers: switched %s in Kerosene", isOff ? "off" : "on"); if (isOff) { if (open_) end(false); wanted = false; } }
        if (isOff) { InterlockedExchange(&toggle, 0); if (applier.tick() && !applier.worked()) applier.release(); if (applier.over()) applier.release(); continue; }   // what was begun is finished; cars keep the stickers they wear
        if (applier.lost && found && !open_ && applier.holding() < 0 && ((wanted && !page::inMenu()) || !fails || GetTickCount() - searched >= std::min(30000ul << std::min(fails, 5), 600000ul))) {   // at once, then after 1, 2, 4, 8, 10 minutes, or when the player asks
            applier.lost = false; fails++; applier.strict = fails < 2; note("BumperStickers: the tables have moved, searching again"); InterlockedExchange(&found, 0); tables.forget(); seen.clear(); check = 0; if (!search()) { InterlockedExchange(&found, 1); applier.lost = true; wanted = false; } searched = GetTickCount(); waited = true; }
        if (!found) { if (InterlockedExchange(&toggle, 0)) begin(); continue; }
        const bool fresh = waited; if (waited) { waited = false; searched = GetTickCount(); if (!anyReady()) applier.lost = true; if (tables.found == Tables::ALL) applier.strict = true; }
        if (wanted && !open_ && (fresh || !applier.lost) && !page::inMenu()) { wanted = false; InterlockedExchange(&toggle, 0); if (begin(fresh)) continue; }
        owned.tick(carid::heap());
        if (!applier.lost && applier.holding() < 0 && !open_ && GetTickCount() - checked > 500) {   // moved while nobody was looking? Everything once in about 20 seconds, so the menu seldom has to wait
            checked = GetTickCount(); const char* why = "sticker"; bool good = true; for (int i = 0; i < 4 && good; i++) { check = (check + 1) % PART_N; if (!check) fails = 0; good = (!tables.ready(check) || tables.sound(check, &why)); for (int k = 0; k < 6 && good; k++) { checkDesign = (checkDesign + 1) % DESIGN_N; if (!tables.soundDesign(checkDesign)) { good = false; why = "sticker"; } } } if (!good) { note("BumperStickers: moved: %s", why); applier.lost = true; } }
        if (applier.tick()) { note("BumperStickers: layout %08X on: %d", PARTS[applier.holding()].part, applier.worked()); if (!applier.worked()) { showNotification("Bumper Stickers: the game didn't take the stickers on this car."); applier.release(); } }
        const bool t = InterlockedExchange(&toggle, 0) != 0; if (open_) { if (t) end(true); else frame(); if (applier.over()) applier.release(); continue; } if (t && begin()) continue;
        if (applier.over()) applier.release();
        if (GetTickCount() - look < rest || applier.holding() >= 0) continue; const DWORD from = GetTickCount(); if (!cars.empty()) dressOne();
        look = GetTickCount(); rest = (std::min)((std::max)(700ul, 2 * (look - from)), 3000ul);   // where natives are slow a look takes seconds: rest twice as long, or it would never stop
    }
}
// Before a plugin reload, and again (nothing left to do) when the plugin goes.
void leave() {
    InterlockedExchange(&stop, 1); applier.release(); if (only) CloseHandle(only); only = nullptr; keyboardHandlerUnregister(keys); scriptUnregister(self);
}
void unloading() {
    const bool natives = MISC::GET_GAME_TIMER() != 0;   // do they work here? Not in older VISE versions
    if (set && natives) ITEMSET::DESTROY_ITEMSET(set); set = 0;
    if (open_) { open_ = false; if (natives) { CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); CAM::DESTROY_CAM(m.cam, FALSE); } else SetEnvironmentVariableA(CAM_LEFT, std::to_string(m.cam).c_str()); } leave();
    // A reload loads the plugin again at once. While the search still holds this copy, Windows gives that same copy back and the new one
    // never starts. The search stops within a few ms. (Never wait for it in DllMain: its end needs the lock that DllMain holds.)
    page::leave(); if (searcher) { WaitForSingleObject(searcher, 1000); CloseHandle(searcher); searcher = nullptr; } }
}
// The button in ViceMenu or Kerosene. While the tables are searched for, the menu opens by itself afterwards.
void page::opened() {
    if (off) showNotification(off); else if (kerooff::now()) showNotification("Bumper Stickers is switched off in Kerosene's Addon Settings."); else if (!open_) { wanted = true; if (!found || applier.lost) showNotification(READY_SOON); }
}
const char* const kerooff::id = PAGE_ID;
BOOL WINAPI DllMain(HMODULE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { self = h; files::init(h); if (files::g_name.empty()) files::g_name = L"BumperStickers"; unloadHandlerRegister(h, unloading); scriptRegister(h, run); keyboardHandlerRegister(keys); }
    else if (why == DLL_PROCESS_DETACH) leave();
    return TRUE;
}
