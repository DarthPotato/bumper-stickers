// Bumper Stickers: pick single bumper stickers, live on your car. ViceHook plugin, story build 1.0.2.1 only.
#include "stickers.h"
#include "natives.h"
#include <cstdarg>
#include <cstdio>
#include <string>
namespace {
constexpr DWORD BUILD = 1794606036; constexpr int KEY_OPEN = VK_F7;
Tables tables; Applier applier(tables); volatile LONG found = 0; HMODULE self; std::string saveFile;
void note(const char* f, ...) { char s[400]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a); logLine(s); }
DWORD WINAPI finder(LPVOID) {
    tables.find(); int cars = 0; for (int i = 0; i < PART_N; i++) cars += tables.ready(i); int d = 0; for (auto x : tables.design) d += x != nullptr; note("BumperStickers: %d of %d tables in %lu ms: %d of %d bumper layouts, %d of %d stickers", tables.found, Tables::ALL, tables.ms, cars, PART_N, d, DESIGN_N); for (int i = 0; i < PART_N; i++) if (!tables.ready(i)) note("BumperStickers: missing model %08X part %08X: entry %d spots %d", PARTS[i].model, PARTS[i].part, tables.entry[i] != nullptr, tables.spots[i] != nullptr); InterlockedExchange(&found, 1); return 0; }

// ---- What each car wears. A car is known by its model and its other parts (paint, wheels...), as the game gives no lasting id.
struct Car { unsigned model = 0, part = 0; Pick pick[MAX_SPOTS]; std::vector<unsigned> looks; };
std::vector<Car> cars;
bool real(const Vehicle& v) { static const Vehicle none{}; return memcmp(&v, &none, sizeof v) && ENTITY::DOES_ENTITY_EXIST(v); }
int partIndex(unsigned model, unsigned part) { for (int i = 0; i < PART_N; i++) if (PARTS[i].model == model && PARTS[i].part == part) return i; return -1; }
std::vector<unsigned> looksOf(Vehicle v) { std::vector<unsigned> r = partsOf(v); r.erase(std::remove_if(r.begin(), r.end(), isBumper), r.end()); std::sort(r.begin(), r.end()); return r; }
float alike(const std::vector<unsigned>& a, const std::vector<unsigned>& b) { if (a.empty() || b.empty()) return a.empty() && b.empty() ? 1.f : 0.f; size_t same = 0; for (unsigned x : a) same += std::binary_search(b.begin(), b.end(), x); return 2.f * same / (a.size() + b.size()); }
int carOf(Vehicle v) { const unsigned model = ENTITY::GET_ENTITY_MODEL(v); int best = -1; float score = .9f;   /* two random cars of a model were 60 to 75 % alike */ std::vector<unsigned> looks; for (int i = 0; i < (int)cars.size(); i++) if (cars[i].model == model) { if (looks.empty()) looks = looksOf(v); const float s = alike(looks, cars[i].looks); if (s >= score) { score = s; best = i; } } return best; }
void load() {
    FILE* f = nullptr; if (fopen_s(&f, saveFile.c_str(), "r") || !f) return; static char line[32768];
    while (fgets(line, sizeof line, f)) { Car c; int at = 0, used = 0; if (sscanf_s(line, "car %x %x%n", &c.model, &c.part, &at) < 2) continue; const char* s = line + at; unsigned id; Pick p; int spot;
        while (sscanf_s(s, " s %d %x %f %f %f%n", &spot, &id, &p.size, &p.dx, &p.dy, &used) == 5) { s += used; p.design = -1; for (int d = 0; d < DESIGN_N; d++) if (DESIGNS[d].id == id) p.design = d; if (spot >= 0 && spot < MAX_SPOTS && std::isfinite(p.size) && std::isfinite(p.dx) && std::isfinite(p.dy)) c.pick[spot] = p; }
        while (sscanf_s(s, " p %x%n", &id, &used) == 1) { s += used; c.looks.push_back(id); } std::sort(c.looks.begin(), c.looks.end()); if (partIndex(c.model, c.part) >= 0) cars.push_back(c); }
    fclose(f); note("BumperStickers: stickers for %d cars loaded", (int)cars.size());
}
bool save() {
    const std::string tmp = saveFile + ".new"; FILE* f = nullptr; if (fopen_s(&f, tmp.c_str(), "w") || !f) return false; fputs("# Bumper Stickers: one car a line\n", f);
    for (auto& c : cars) { fprintf(f, "car %08X %08X", c.model, c.part); for (int i = 0; i < MAX_SPOTS; i++) if (c.pick[i].design >= 0) fprintf(f, " s %d %08X %.3f %.4f %.4f", i, DESIGNS[c.pick[i].design].id, c.pick[i].size, c.pick[i].dx, c.pick[i].dy); for (unsigned p : c.looks) fprintf(f, " p %08X", p); fputc('\n', f); }
    const bool ok = !ferror(f); return fclose(f) == 0 && ok && MoveFileExA(tmp.c_str(), saveFile.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// ---- The menu
volatile LONG toggle = 0; volatile LONG pressed[256]; volatile bool open_ = false;
void keys(DWORD k, WORD, BYTE, BOOL, BOOL alt, BOOL before, BOOL up) { if (up || alt || k > 255) return; if (k == KEY_OPEN && !before) InterlockedExchange(&toggle, 1); else if (open_) InterlockedIncrement(&pressed[k]); }
bool hit(int k) { return InterlockedExchange(&pressed[k], 0) > 0; }
bool hit(int a, int b) { const bool x = hit(a), y = hit(b); return x || y; }
Vehicle dressed{};   // the car whose stickers are on already
struct Menu {
    Vehicle v{}; int part = -1, row = 0, cam = 0, filter = 0; std::vector<int> layouts; int layout = 0; Pick pick[MAX_SPOTS], before[MAX_SPOTS]; int partBefore = -1; unsigned stock = 0; std::vector<int> order; DWORD change = 0; bool wait = false, touched = false; float mid = 0, yaw = 0, turn = 0; std::vector<std::vector<Pick>> kept; unsigned rng = 1;
} m;
int kindOf(int d) { return !strncmp(DESIGNS[d].name, "Pair:", 5) ? 1 : !strncmp(DESIGNS[d].name, "Cluster:", 8) ? 2 : 0; }
std::vector<int> choices() { std::vector<int> r; for (int d = 0; d < DESIGN_N; d++) if (tables.design[d] && Applier::inList(m.part, d) && (!m.filter || kindOf(d) == m.filter - 1)) r.push_back(d); std::sort(r.begin(), r.end(), [](int a, int b) { const int x = kindOf(a), y = kindOf(b); return x != y ? x < y : _stricmp(DESIGNS[a].name, DESIGNS[b].name) < 0; }); return r; }
void sortSpots() { const Part& p = PARTS[m.part]; m.order.clear(); for (int i = 0; i < p.n; i++) m.order.push_back(i); std::sort(m.order.begin(), m.order.end(), [&](int a, int b) { return fromHalf(SPOTS[p.first + a].pos) > fromHalf(SPOTS[p.first + b].pos); }); }
void show() { m.wait = m.touched = true; m.change = GetTickCount(); }
Vehicle myCar() {
    const Ped me = PLAYER::PLAYER_PED_ID(); Vehicle v = PED::GET_VEHICLE_PED_IS_USING(me, FALSE); if (real(v)) return v;
    v = PLAYER::GET_PLAYERS_LAST_VEHICLE(); if (!real(v)) return Vehicle{}; const Vector3 a = ENTITY::GET_ENTITY_COORDS(me, TRUE), b = ENTITY::GET_ENTITY_COORDS(v, TRUE); const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return x * x + y * y + z * z < 12.f * 12.f ? v : Vehicle{};
}
float across(int spot) { return fromHalf(SPOTS[PARTS[m.part].first + spot].pos) + m.pick[spot].dx; }
float g_rear = 2.25f, g_half = .95f;   // the car's size: middle to rear end, middle to side
void measure() {
    g_rear = 2.25f; g_half = .95f; Vector3 lo{}, hi{}; MISC::GET_MODEL_DIMENSIONS(ENTITY::GET_ENTITY_MODEL(m.v), (Any)&lo, (Any)&hi);
    if (lo.y < -1.2f && lo.y > -9.f && hi.x > .4f && hi.x < 2.5f) { g_rear = -lo.y; g_half = hi.x; }   // else: an ordinary car's
    note("BumperStickers: size of %08X: x %.2f to %.2f, y %.2f to %.2f, z %.2f to %.2f", ENTITY::GET_ENTITY_MODEL(m.v), lo.x, hi.x, lo.y, hi.y, lo.z, hi.z);
}
void aim(bool jump = false) {   // from behind, turned towards the chosen spot: the outer ones are often round the corner, on the car's side
    float to = m.turn; if (m.row) to += std::clamp((across(m.order[m.row - 1]) - m.mid) * 340.f, -80.f, 80.f); to = std::clamp(to, -100.f, 100.f); m.yaw = jump ? to : m.yaw + (to - m.yaw) * .12f;   // to the left of the car: more than 0
    const float a = m.yaw * .0174533f, s = std::sin(a), c = std::cos(a), big = std::clamp(g_rear / 2.3f, 1.f, 1.5f), far_ = (m.row ? 1.55f : 2.2f) * big; const Vector3 on{-(g_half - .2f) * s, -g_rear + .55f * (1 - c), 0.f}, at{on.x - (m.row ? .3f : .4f) * c, on.y + (m.row ? .3f : .4f) * s, .02f}, off{at.x - far_ * s, at.y - far_ * c, .5f * big};   // the car to the right of the menu
    CAM::SET_CAM_COORD(m.cam, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m.v, off), FALSE); CAM::POINT_CAM_AT_COORD(m.cam, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m.v, at)); CAM::SET_CAM_ACTIVE(m.cam, TRUE); CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
}
bool begin() {
    if (!found) { showNotification("Bumper Stickers: getting ready. Try again in a few seconds."); return false; }
    m = Menu{}; m.v = myCar(); if (!real(m.v)) { showNotification("Bumper Stickers: get in your car, or stand next to the last one you drove."); return false; }
    if (ENTITY::GET_ENTITY_SPEED(m.v) > 1.f) { showNotification("Bumper Stickers: stop the car first."); return false; }
    const unsigned model = ENTITY::GET_ENTITY_MODEL(m.v); for (int i = 0; i < PART_N; i++) if (PARTS[i].model == model && tables.ready(i)) m.layouts.push_back(i);
    if (m.layouts.empty()) { note("BumperStickers: no layout for model %08X", model); showNotification("This car has no bumper sticker spots in the game."); return false; }
    m.part = m.layouts[0]; const int c = carOf(m.v); if (c >= 0) { const int p = partIndex(cars[c].model, cars[c].part); for (int i = 0; i < (int)m.layouts.size(); i++) if (m.layouts[i] == p) { m.layout = i; m.part = m.partBefore = p; std::copy(cars[c].pick, cars[c].pick + MAX_SPOTS, m.pick); std::copy(cars[c].pick, cars[c].pick + MAX_SPOTS, m.before); } }
    for (unsigned p : partsOf(m.v)) if (partIndex(model, p) >= 0) m.stock = p;
    float lo = 9, hi = -9; for (int l : m.layouts) for (int i = 0; i < PARTS[l].n; i++) { const float x = fromHalf(SPOTS[PARTS[l].first + i].pos); lo = std::min(lo, x); hi = std::max(hi, x); } m.mid = (lo + hi) / 2;   // both layouts together go as far to the left as to the right
    m.rng = GetTickCount() | 1; sortSpots(); for (auto& p : pressed) InterlockedExchange(&p, 0); m.cam = CAM::CREATE_CAMERA_WITH_PARAMS(0x19286A9u, ENTITY::GET_ENTITY_COORDS(m.v, TRUE), Vector3{}, 45.f, TRUE, 2); measure(); aim(true); if (m.partBefore >= 0 && !(dressed == m.v)) { show(); m.touched = false; } open_ = true; return true;
}
void end(bool keep) {
    open_ = false; const bool there = ENTITY::DOES_ENTITY_EXIST(m.v); bool any = false; for (auto& p : m.pick) any |= p.design >= 0;
    if (keep && there && !m.touched) { if (!m.wait) dressed = m.v; } else if (keep && there) {
        const int c = carOf(m.v); if (c >= 0) cars.erase(cars.begin() + c); if (any) { Car n; n.model = PARTS[m.part].model; n.part = PARTS[m.part].part; std::copy(m.pick, m.pick + MAX_SPOTS, n.pick); n.looks = looksOf(m.v); cars.push_back(n); } dressed = m.v;
        if (!any) { applier.release(); clearBumper(m.v); } else if (m.wait) applier.put(m.v, m.part, m.pick);
        showNotification(save() ? any ? "Stickers saved." : "Stickers removed." : "Bumper Stickers: couldn't write the save file.");
    } else if (there && m.touched) { if (m.partBefore >= 0) applier.put(m.v, m.partBefore, m.before); else { applier.release(); clearBumper(m.v); if (m.stock) addVehiclePart(m.v, m.stock); } }
    m.wait = false; m.change = GetTickCount(); CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); CAM::DESTROY_CAM(m.cam, FALSE);
}
void step(int by) {
    if (m.row == 0) { if (m.layouts.size() < 2) return; const auto from = m.order; Pick old[MAX_SPOTS]; std::copy(m.pick, m.pick + MAX_SPOTS, old); for (auto& p : m.pick) p = Pick{};
        m.kept.resize(m.layouts.size()); m.kept[m.layout].assign(old, old + MAX_SPOTS); m.layout = (m.layout + by + (int)m.layouts.size()) % (int)m.layouts.size(); m.part = m.layouts[m.layout]; sortSpots();
        if (!m.kept[m.layout].empty()) std::copy(m.kept[m.layout].begin(), m.kept[m.layout].end(), m.pick);   // been here: as it was left
        else for (size_t i = 0; i < std::min(from.size(), m.order.size()); i++) { const Pick& p = old[from[i]]; if (p.design >= 0 && Applier::inList(m.part, p.design)) m.pick[m.order[i]].design = p.design; }   // the same stickers, left to right, if this layout can show them
        show(); return; }
    Pick& p = m.pick[m.order[m.row - 1]]; const auto c = choices(); if (c.empty()) return; int at = (int)(std::find(c.begin(), c.end(), p.design) - c.begin()); const int n = (int)c.size() + 1; if (p.design < 0 || at >= (int)c.size()) at = n - 1; at = (at + by + n) % n; p.design = at == n - 1 ? -1 : c[at]; show();
}
void draw() {
    const float x = .03f, w = .33f, y = .16f, h = .036f; const int n = PARTS[m.part].n; drawRect(x, y, w, .062f + h * (n + 1) + .115f, 0x0B0F16E0); drawRect(x, y, w, .004f, 0xFF4F9AFF); drawText("BUMPER STICKERS", x + .012f, y + .016f, .030f, 0xFFFFFFFF, 0);
    char s[160]; for (int r = 0; r <= n; r++) { const float t = y + .062f + h * r; if (r == m.row) drawRect(x + .004f, t - .003f, w - .008f, h - .002f, 0xFF4F9A50); const char* left; char l[32];
        if (!r) { left = "Layout"; sprintf_s(s, "< %d of %d >", m.layout + 1, (int)m.layouts.size()); } else { sprintf_s(l, "Spot %d", r); left = l; const Pick& p = m.pick[m.order[r - 1]]; const char* name = p.design < 0 ? "empty" : DESIGNS[p.design].name; sprintf_s(s, strlen(name) > 41 ? "< %.39s... >" : "< %s >", name); }
        drawText(left, x + .012f, t + .004f, .021f, 0xC9D2E0FF, 0); drawText(s, x + w - .012f, t + .004f, .021f, 0xFFFFFFFF, 2); }
    const float t = y + .070f + h * (n + 1); static const char* F[] = {"all", "singles", "pairs", "clusters"}; sprintf_s(s, "Left / Right: sticker     Tab: show %s     R: random     Del: empty", F[m.filter]); drawText(s, x + .012f, t, .017f, 0xAAB4C4FF, 0);
    drawText("W A S D: move     + / -: size     Home: put back", x + .012f, t + .028f, .017f, 0xAAB4C4FF, 0); drawText("Q / E: turn the view     Enter: keep     Backspace: cancel", x + .012f, t + .056f, .017f, 0xAAB4C4FF, 0);
}
void frame() {
    if (!ENTITY::DOES_ENTITY_EXIST(m.v) || !PLAYER::IS_PLAYER_PLAYING(0)) { end(false); return; }
    blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV); aim(); const int rows = PARTS[m.part].n + 1;
    if (hit(VK_BACK, VK_ESCAPE) | hit(VK_GAMEPAD_B)) { end(false); return; } if (hit(VK_RETURN, VK_GAMEPAD_A)) { end(true); return; }
    if (hit(VK_UP, VK_GAMEPAD_DPAD_UP)) m.row = (m.row + rows - 1) % rows, m.turn = 0; if (hit(VK_DOWN, VK_GAMEPAD_DPAD_DOWN)) m.row = (m.row + 1) % rows, m.turn = 0; if (hit(VK_LEFT, VK_GAMEPAD_DPAD_LEFT)) step(-1); if (hit(VK_RIGHT, VK_GAMEPAD_DPAD_RIGHT)) step(1); if (hit('Q', VK_GAMEPAD_LEFT_SHOULDER)) m.turn += 20.f; if (hit('E', VK_GAMEPAD_RIGHT_SHOULDER)) m.turn -= 20.f; m.turn = std::clamp(m.turn, -100.f, 100.f); if (hit(VK_TAB)) m.filter = (m.filter + 1) % 4;
    if (m.row) { Pick& p = m.pick[m.order[m.row - 1]]; const Pick was = p; if (hit(VK_DELETE)) p = Pick{};
        if (hit('R')) { const auto c = choices(); m.rng = m.rng * 1664525u + 1013904223u; if (!c.empty()) p.design = c[(m.rng >> 8) % c.size()]; }
        if (hit('A')) p.dx += .006f; if (hit('D')) p.dx -= .006f; if (hit('W')) p.dy += .0025f; if (hit('S')) p.dy -= .0025f; if (hit(VK_OEM_PLUS, VK_ADD)) p.size *= 1.12f; if (hit(VK_OEM_MINUS, VK_SUBTRACT)) p.size /= 1.12f; if (hit(VK_HOME)) { p.dx = p.dy = 0; p.size = 1; }
        p.dx = std::clamp(p.dx, -.2f, .2f); p.dy = std::clamp(p.dy, -.06f, .06f); p.size = std::clamp(p.size, .4f, 2.5f); if (memcmp(&p, &was, sizeof p)) show(); }
    else for (int k : {(int)'R', (int)'A', (int)'D', (int)'W', (int)'S', VK_DELETE, VK_HOME}) hit(k);
    if (m.wait && GetTickCount() - m.change > 300) { m.wait = false; m.change = GetTickCount(); if (!applier.put(m.v, m.part, m.pick)) { note("BumperStickers: couldn't put the stickers on"); showNotification("Bumper Stickers: couldn't change this car."); end(false); return; } }
    draw();
}
HANDLE only = nullptr;
void run() {
    while (!PLAYER::IS_PLAYER_PLAYING(0) || !CAM::IS_SCREEN_FADED_IN()) WAIT(500); if (getGameVersion() != BUILD) { showNotification("Bumper Stickers: made for game version 1.0.2.1 only. Off."); note("BumperStickers: wrong game build"); for (;;) WAIT(5000); }
    // Two copies (one in mods, one in VISE's plugins) would write over each other: only the first one runs.
    if (char n[64]; sprintf_s(n, "BumperStickers-%lu", GetCurrentProcessId()) > 0) { only = CreateMutexA(nullptr, FALSE, n); if (only && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(only); only = nullptr; note("BumperStickers: installed twice, this copy stays off"); showNotification("Bumper Stickers is installed twice. Remove one copy."); for (;;) WAIT(5000); } }
    load(); WAIT(4000); CloseHandle(CreateThread(nullptr, 0, finder, nullptr, 0, nullptr)); while (!found) WAIT(500); showNotification("Bumper Stickers ready. F7 at your car.");  DWORD look = 0;
    int searches = 0;
    for (;; WAIT(0)) {
        if (applier.lost && found && !open_ && searches >= 3) applier.lost = false;   // not getting anywhere: leave it
        if (applier.lost && found && !open_) { applier.lost = false; searches++; note("BumperStickers: the tables have moved, searching again"); InterlockedExchange(&found, 0); tables.forget(); dressed = Vehicle{}; CloseHandle(CreateThread(nullptr, 0, finder, nullptr, 0, nullptr)); }
        if (!found) { if (InterlockedExchange(&toggle, 0)) begin(); continue; }
        if (applier.tick()) { m.change = GetTickCount(); note("BumperStickers: layout %08X on: %d", PARTS[applier.holding()].part, applier.worked()); }
        const bool t = InterlockedExchange(&toggle, 0) != 0; if (open_) { if (t) end(true); else frame(); continue; } if (t && begin()) continue;
        if (applier.holding() >= 0 && GetTickCount() - m.change > 2600) applier.release();
        if (GetTickCount() - look < 700 || applier.holding() >= 0) continue; look = GetTickCount(); const Vehicle v = PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(), FALSE);   // a saved car: its stickers go back on
        if (real(dressed) && !real(v)) { const Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE), q = ENTITY::GET_ENTITY_COORDS(dressed, TRUE); if (std::hypot(p.x - q.x, p.y - q.y) > 80.f) dressed = Vehicle{}; }   // far away the game may drop its look: once more on the way back
        if (!real(v) || v == dressed) continue; dressed = v; const int c = carOf(v); if (c < 0) continue; const int p = partIndex(cars[c].model, cars[c].part);
        if (p >= 0 && applier.put(v, p, cars[c].pick)) { m.change = GetTickCount(); note("BumperStickers: car %08X dressed again", cars[c].model); auto now = looksOf(v); if (now != cars[c].looks) { cars[c].looks = now; save(); } }
    }
}
}
BOOL WINAPI DllMain(HMODULE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { self = h; char p[MAX_PATH]; const DWORD n = GetModuleFileNameA(h, p, MAX_PATH); if (!n || n >= MAX_PATH) return FALSE; saveFile = p; saveFile.erase(saveFile.find_last_of('.')); saveFile += ".txt"; scriptRegister(h, run); keyboardHandlerRegister(keys); }
    else if (why == DLL_PROCESS_DETACH) { if (only) CloseHandle(only); applier.release(); keyboardHandlerUnregister(keys); scriptUnregister(h); }
    return TRUE;
}
