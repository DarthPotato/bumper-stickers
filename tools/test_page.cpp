// The button in Kerosene and ViceMenu (src/page.h), against a made-up Kerosene and a made-up ViceHook.dll (this file built with STUB). No game.
#ifdef STUB
#include <windows.h>
#include "main.h"
static VhMenuItem items[8]; static int n = 0; static VhEventHandler handler = nullptr; static char event_[32];
extern "C" {
__declspec(dllexport) int menuPageAdd(HMODULE, const char* t) { return t && *t ? 7 : 0; }
__declspec(dllexport) int menuItemAdd(int p, const VhMenuItem* i) { if (p != 7 || i->size != sizeof *i || n > 7) return -1; items[n] = *i; return n++; }
__declspec(dllexport) int eventSubscribe(HMODULE, const char* name, VhEventHandler h, void*) { strcpy_s(event_, name); handler = h; return 1; }
__declspec(dllexport) void showNotification(const char*) {}
__declspec(dllexport) int testItems() { return n; }
__declspec(dllexport) void testPress(int i) { if (items[i].callback) items[i].callback(7, i, 0, items[i].ctx); }
__declspec(dllexport) void testEvent(const char* name) { if (handler && !strcmp(event_, name)) handler(name, "{}", nullptr); }
}
#else
#undef NDEBUG
#include <cassert>
#include <cstring>
#include <vector>
#include "../src/page.h"
static int opens = 0; void page::opened() { opens++; }
static KeroActionFn press; static KeroTickFn tick; static uint32_t state = 0; static int ticksSet = 0, notes = 0; static std::vector<const char*> menus, labels;
int main() {
    // what the Workshop reads
    KeroseneAddonInfoV1 info{}; info.size = sizeof info; assert(kerosene_addon_info(&info) == KEROSENE_OK);
    const auto& m = kerosene_addon_manifest; assert(m.magic == KEROSENE_MANIFEST_MAGIC && m.size == sizeof m && m.abi_major == info.abi_major && m.abi_minor == info.abi_minor);
    assert(!strcmp(m.id, info.id) && !strcmp(m.name, info.name) && !strcmp(m.version, info.version));

    KeroseneApiV1 k{}; k.size = sizeof k; k.abi_major = KEROSENE_ADDON_ABI_MAJOR; k.context = &k;
    k.menu_create = [](void*, const char* t) -> KeroMenu { menus.push_back(t); return 1; };
    k.add_action = [](void*, KeroMenu, const char* l, const char* d, KeroActionFn f, void*) -> KeroItem { assert(strlen(l) < KEROSENE_MAX_LABEL && strlen(d) < KEROSENE_MAX_DESCRIPTION); labels.push_back(l); press = f; return 1; };
    k.register_tick = [](void*, KeroTickFn f, void*) -> int32_t { tick = f; ticksSet++; return KEROSENE_OK; };
    k.get_state = [](void*) -> uint32_t { return state; };
    k.notify = [](void*, const char* t) { assert(strlen(t) <= 120); notes++; };

    KeroseneApiV1 bad = k; bad.abi_major = 2; assert(kerosene_addon_init(&bad) == KEROSENE_UNSUPPORTED_ABI && menus.empty());
    bad = k; bad.size = offsetof(KeroseneApiV1, get_state); assert(kerosene_addon_init(&bad) == KEROSENE_ERROR && menus.empty());
    assert(kerosene_addon_init(&k) == KEROSENE_OK && menus.size() == 1 && labels.size() == 1 && tick);

    state = 0; for (int i = 0; i < 5; i++) tick(nullptr, .016); assert(!opens);                                      // nobody pressed it
    state = KEROSENE_STATE_MENU_OPEN; press(nullptr); assert(notes == 1); for (int i = 0; i < 5; i++) tick(nullptr, .016); assert(!opens);   // not over Kerosene's own menu
    state = KEROSENE_STATE_CLEAN_MODE; for (int i = 0; i < 5; i++) tick(nullptr, .016); assert(opens == 1);          // closed: once
    state = KEROSENE_STATE_MENU_OPEN; press(nullptr); press(nullptr); state = 0; tick(nullptr, .016); tick(nullptr, .016); assert(opens == 2);

    state = KEROSENE_STATE_MENU_OPEN; press(nullptr); kerosene_addon_shutdown(); state = 0; tick(nullptr, .016); press(nullptr); tick(nullptr, .016); assert(opens == 2);   // switched off with the wish still open
    assert(kerosene_addon_init(&k) == KEROSENE_OK); tick(nullptr, .016); assert(opens == 2); state = KEROSENE_STATE_MENU_OPEN; press(nullptr); state = 0; tick(nullptr, .016); assert(opens == 3);   // and on again

    const KeroTickFn old = tick; press(nullptr); page::leave(); assert(!tick); old(nullptr, .016); assert(opens == 3);   // the plugin goes: the tick is taken back
    page::leave(); assert(ticksSet == 3);

    assert(!page::add(nullptr));   // no ViceHook.dll at all
    HMODULE vh = LoadLibraryW(L"build\\stub\\ViceHook.dll"); assert(vh); const auto items = (int (*)())GetProcAddress(vh, "testItems"); const auto use = (void (*)(int))GetProcAddress(vh, "testPress"); const auto event = (void (*)(const char*))GetProcAddress(vh, "testEvent");
    assert(page::add(nullptr) && items() == 3);
    event("menu_closed"); assert(opens == 3); use(0); assert(opens == 3); event("menu_opened"); assert(opens == 3); event("menu_closed"); event("menu_closed"); assert(opens == 4);
    assert(kerosene_addon_init(&k) == KEROSENE_OK); use(0); state = 0; tick(nullptr, .016); assert(opens == 4); event("menu_closed"); assert(opens == 5);   // Kerosene's menu being closed says nothing about ViceMenu's
    puts("page: ok"); return 0;
}
#endif
