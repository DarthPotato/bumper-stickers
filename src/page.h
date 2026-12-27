// The mod's page in the menus the player has, with one button for the sticker menu (a controller can't press its key):
//   ViceMenu > Plugins (ViceHook's menu pages; looked up, so without them there's just no page)
//   Kerosene > Addons  (Kerosene's addon API; Kerosene finds the plugin by the exports at the end)
// Neither menu closes when its button is pressed, and they read the same keys as the sticker menu. So the button only notes the wish, and
// opened() runs once that menu is closed.
// Include it once, define page::opened, call page::add() when the script starts and page::leave() from the unload handler.
#pragma once
#include <windows.h>
#include <cstdio>
#include "main.h"
#include "../sdk/kerosene/kerosene_addon.h"
#include "kerosene_off.h"
#define PAGE_ID "io.github.darthpotato.bumperstickers"
#define PAGE_NAME "Bumper Stickers"
#define PAGE_VERSION "0.2.0"   // the mod's version, the only place in the code

namespace page {
void opened();   // the player wants the sticker menu, and no other menu is in the way
constexpr const char *BUTTON = "Open the Sticker Menu", *HELP = "Sit in your car or stand next to it, with the car standing still. Press this, then close this menu: the sticker menu opens.", *NEXT = "Bumper Stickers: now close this menu.";
enum { NO, KEROSENE, VICEMENU };
inline volatile LONG asked = NO;   // in which menu the button was pressed
inline volatile LONG keroMenu = 0, viceMenu = 0;   // is that menu open now? A wish can be minutes old when the search is done, and the menus read the same keys
inline bool inMenu() { return keroMenu || viceMenu; }
inline const KeroseneApiV1* volatile kero = nullptr;
inline void closed(LONG menu) { if (InterlockedCompareExchange(&asked, NO, menu) == menu) opened(); }

// ViceMenu's page. False: this ViceHook has no menu pages.
inline bool add(HMODULE self) {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll"); if (!vh) return false;
    const auto pageAdd = reinterpret_cast<int (*)(HMODULE, const char*)>(GetProcAddress(vh, "menuPageAdd"));
    const auto itemAdd = reinterpret_cast<int (*)(int, const VhMenuItem*)>(GetProcAddress(vh, "menuItemAdd"));
    const auto subscribe = reinterpret_cast<int (*)(HMODULE, const char*, VhEventHandler, void*)>(GetProcAddress(vh, "eventSubscribe"));
    if (!pageAdd || !itemAdd || !subscribe || subscribe(self, "menu_closed", [](const char*, const char*, void*) { InterlockedExchange(&viceMenu, 0); closed(VICEMENU); }, nullptr) <= 0) return false;
    subscribe(self, "menu_opened", [](const char*, const char*, void*) { InterlockedExchange(&viceMenu, 1); }, nullptr);
    const int p = pageAdd(self, PAGE_NAME); if (p <= 0) return false;
    VhMenuItem button{}; button.size = sizeof button; button.kind = VH_ITEM_ACTION; button.label = BUTTON;
    button.callback = [](int, int, int, void*) { InterlockedExchange(&asked, VICEMENU); showNotification(NEXT); };
    bool all = itemAdd(p, &button) >= 0;
    for (const char* line : {"Stand at your car or sit in it, not moving.", "Press, then close this menu: it opens."}) {   // ViceMenu doesn't wrap: at most about 44 letters
        VhMenuItem help{}; help.size = sizeof help; help.kind = VH_ITEM_INFO; help.label = line; all &= itemAdd(p, &help) >= 0;
    }
    return all;
}

// Before the plugin goes: Kerosene notices that only once a second, and would call our tick until then. It counts that as a fault, and
// switches an addon off after a few.
inline void leave() {
    const KeroseneApiV1* const k = kero; kero = nullptr; InterlockedExchange(&asked, NO); InterlockedExchange(&keroMenu, 0);
    __try { if (k) k->register_tick(k->context, nullptr, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}   // Kerosene went first
}
}  // namespace page

KEROSENE_ADDON_MANIFEST(PAGE_ID, PAGE_NAME, PAGE_VERSION, 1);   // API 1.1: get_state
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR; out->abi_minor = 1;
    snprintf(out->id, sizeof out->id, "%s", PAGE_ID); snprintf(out->name, sizeof out->name, "%s", PAGE_NAME); snprintf(out->version, sizeof out->version, "%s", PAGE_VERSION);
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR) return KEROSENE_UNSUPPORTED_ABI;
    if (!KEROSENE_API_HAS(api, get_state)) return KEROSENE_ERROR;   // older than the Workshop: no way to know when its menu is closed
    InterlockedExchange(&page::asked, page::NO); page::kero = api; kerooff::set(false);
    const KeroMenu menu = api->menu_create(api->context, PAGE_NAME);
    api->add_action(api->context, menu, page::BUTTON, page::HELP, [](void*) { InterlockedExchange(&page::asked, page::KEROSENE); if (const KeroseneApiV1* k = page::kero) k->notify(k->context, page::NEXT); }, nullptr);
    return api->register_tick(api->context, [](void*, double) {
        const KeroseneApiV1* const k = page::kero; if (!k) return; const uint32_t state = k->get_state(k->context); const bool open = (state & KEROSENE_STATE_MENU_OPEN) != 0; kerooff::g_clean = (state & KEROSENE_STATE_CLEAN_MODE) != 0;
        InterlockedExchange(&page::keroMenu, open); if (page::asked == page::KEROSENE && !open) page::closed(page::KEROSENE); }, nullptr);
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) { page::kero = nullptr; InterlockedExchange(&page::asked, page::NO); InterlockedExchange(&page::keroMenu, 0); kerooff::g_clean = false; kerooff::set(true); }   // switched off or removed
}
