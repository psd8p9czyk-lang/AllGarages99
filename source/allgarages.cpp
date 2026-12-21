// AllGarages99 - garage capacity extension (VODKA + VISE, ViceHook compatibility bridge)
// Expands every base garage layout (garage_01, garage_02, garage_03) to 99 spots.
// Based on publicly published community research and offsets.

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cstdarg>
#include <algorithm>
#include <vector>
#include <cfloat>
#include "MinHook.h"

namespace {

constexpr uint32_t kBuild = 1794606036u;  // 1.0.2.1
constexpr int kSpots = 99;
constexpr int kGameSlots = 20;
constexpr int kRoom = 15;
constexpr int kMost = 64;

constexpr uint32_t kGarageItems[] = {0xB614395B, 0x87D55CDE, 0xFB904456};  // garage_01, garage_02, garage_03
constexpr int kGarageKinds = 3;

struct TableInfo {
    const char* name;
    uint32_t global, rows, count, stride;
    int expect;
};
constexpr TableInfo kItems{"items", 0xABB75A0, 0x58, 0x60, 0x68, 27114};
constexpr TableInfo kPrices{"prices", 0xABB9AA8, 0x18, 0x20, 0x40, 26696};

struct HookInfo {
    uint32_t at;
    const char* name;
    size_t len;
    uint64_t sum;
};
constexpr HookInfo kFindPlace{0x2B219D0, "find place", 12, 0x28D56ED1F636C033ull};
constexpr HookInfo kFreeSpots{0x2B21DA0, "free spots", 12, 0x045AA609D2BDB0DEull};
constexpr HookInfo kPickSpot{0x2B22FA0, "pick spot", 12, 0x045AA609D2BDB0DEull};
constexpr HookInfo kNoteTaken{0x2B231F0, "note taken", 12, 0xDA89586B4CCC3501ull};
constexpr HookInfo kBuildList{0x1EC5750, "build places", 12, 0x045AA609D2BDB0DEull};
constexpr HookInfo kFreePlaces{0x2B214B0, "free places", 9, 0x1C9765A5486CD103ull};
    constexpr uint32_t kExitPlaces = 0x2ABFE80;  // checked for an E9 jmp only
    // Game start: it makes the room for all registered cars from the "sizes" table entry
    // named 0xC5CAFB2C, which is 40.  ViceGarage 0.3.2 raises that entry to 400 and this
    // hook does the same, so more than 40 registered vehicles can live in the save.
        constexpr HookInfo kMakeCarRoom{0x5D19040, "make car room", 12, 0xA2FF9985F8913E36ull};
        constexpr uint32_t kSizes = 0xABBEEF0, kCarRoom = 0x7ED5610, kCarRoomName = 0xC5CAFB2C;
        // "我的载具" empty-card filler: gamemodes func_23B642 calls
        // _CONDITION_IS_ACTIVE(0xC95E7E5E) at 0x23B9F2 and 0x23BF63 to decide whether to
        // append an `_isEmpty=1` placeholder card when fewer than 2 personal cars exist.
        // Selecting that placeholder writes through a bogus count and crashes at
        // larp-image+0x22FA017.  Force this one condition false at its evaluator so no
        // empty card is added (personal=0 still has a fallback, tested separately).
        constexpr HookInfo kCondActive{0xFCE80, "condition active", 12, 0x6856DA8D070B439Eull};
        constexpr uint32_t kEmptyCardCondition = 0xC95E7E5Eu;

// The places table is where the game keeps each car park's real point list: the spot points that give the
// garage its capacity, and the sign/entrance points. It is an in-place table {rows, count} at g_base + 0x7BD5BE8.
// We keep the game's rows as they are and swap in our own copy with the spots expanded (restored before the
// game frees the table, so it only ever frees its own memory).
constexpr uint32_t kPlacesGlobal = 0x7BD5BE8;
constexpr int kPlaceStride = 0x90;
constexpr int kPlacePoints = 0x58;
constexpr int kPlacePointCount = 0x60;
uint8_t* g_placesOrig = nullptr;
uint8_t g_placesOrigWhole[4] = {};
uint8_t* g_placesMine = nullptr;
uint32_t g_placesOrigCount = 0;
CRITICAL_SECTION g_placesCs;
bool g_placesCsReady = false;

// ViceHook API, resolved from the ViceHook.dll that VISE preloads (ViceHook compatibility bridge).
using GetGameBaseFn = void* (*)();
using GetGameVersionFn = uint32_t (*)();
using LogLineFn = void (*)(const char*);
using ShowNotificationFn = void (*)(const char*);
using GetHookVersionFn = uint32_t (*)();
GetGameBaseFn p_getGameBase = nullptr;
GetGameVersionFn p_getGameVersion = nullptr;
LogLineFn p_logLine = nullptr;
ShowNotificationFn p_showNotification = nullptr;
GetHookVersionFn p_getHookVersion = nullptr;

HMODULE g_module = nullptr;
HMODULE g_vh = nullptr;
wchar_t g_logPath[MAX_PATH] = {};
CRITICAL_SECTION g_logCs;
bool g_logCsReady = false;
uint8_t* g_base = nullptr;
volatile bool g_hooked = false;
volatile bool g_applied = false;
volatile bool g_failed = false;
int g_cars = 0;
void init_log();

bool resolve_vicehook() {
    if (g_vh) return true;
    g_vh = GetModuleHandleA("ViceHook.dll");
    if (!g_vh) return false;
    p_getGameBase = reinterpret_cast<GetGameBaseFn>(GetProcAddress(g_vh, "getGameBase"));
    p_getGameVersion = reinterpret_cast<GetGameVersionFn>(GetProcAddress(g_vh, "getGameVersion"));
    p_logLine = reinterpret_cast<LogLineFn>(GetProcAddress(g_vh, "logLine"));
    p_showNotification = reinterpret_cast<ShowNotificationFn>(GetProcAddress(g_vh, "showNotification"));
    p_getHookVersion = reinterpret_cast<GetHookVersionFn>(GetProcAddress(g_vh, "getHookVersion"));
    return p_getGameBase && p_getGameVersion;
}

void logf(const char* fmt, ...) {
    char body[768];
    va_list a;
    va_start(a, fmt);
    vsnprintf(body, sizeof(body), fmt, a);
    va_end(a);
    char line[900];
    SYSTEMTIME st{};
    GetLocalTime(&st);
    snprintf(line, sizeof(line), "[%02d:%02d:%02d.%03d] AllGarages99: %s", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    OutputDebugStringA(line);
    OutputDebugStringA("\n");
    if (g_logCsReady) {
        EnterCriticalSection(&g_logCs);
        HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD wrote = 0;
            WriteFile(h, line, static_cast<DWORD>(strlen(line)), &wrote, nullptr);
            WriteFile(h, "\r\n", 2, &wrote, nullptr);
            CloseHandle(h);
        }
        LeaveCriticalSection(&g_logCs);
    }
    if (p_logLine) p_logLine(line);
}

bool copy_mem(void* d, const void* s, size_t n) {
    __try {
        memcpy(d, s, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool write_float(float* p, float v) {
    __try {
        *p = v;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uint8_t* alloc_mem(size_t n) {
    return static_cast<uint8_t*>(VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
}
void free_mem(void* p) {
    if (p) VirtualFree(p, 0, MEM_RELEASE);
}
template <class T>
T& at(uint8_t* p) {
    return *reinterpret_cast<T*>(p);
}

uint32_t spot_name(int i) {
    char name[32];
    snprintf(name, sizeof(name), "slotid_vehicle_%d", i);
    uint32_t h = 0;
    for (const char* c = name; *c; c++) {
        h += static_cast<uint8_t>(*c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

bool fits_cars(const uint32_t* list, int n) {
    int have = 0;
    for (int s = 0; s < kGameSlots; s++) have += std::binary_search(list, list + n, spot_name(s));
    return have == kGameSlots;
}

int add_slots(const uint32_t* list, int n, uint32_t* out) {
    uint32_t ours[kSpots];
    int m = 0;
    for (int s = 0; s < kSpots; s++)
        if (!std::binary_search(list, list + n, spot_name(s))) ours[m++] = spot_name(s);
    if (!m) return 0;
    std::sort(ours, ours + m);
    std::merge(list, list + n, ours, ours + m, out);
    return n + m;
}

uint64_t checksum(const uint8_t* p, size_t n) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
}

// ---- game tables ----

bool get_table(const TableInfo& t, uint8_t*& rows, int& n) {
    uint8_t* h = nullptr;
    if (!copy_mem(&h, g_base + t.global, 8) || !h) return false;
    uint8_t* r = nullptr;
    uint16_t cnt[2] = {};
    if (!copy_mem(&r, h + t.rows, 8) || !copy_mem(cnt, h + t.count, 4) || !r) return false;
    // Early in the game load the table is filled gradually. Take any non-empty table as soon as there is one;
    // apply_all() is followed by a loop that puts our changes back if the game rebuilds the table.
    //
    // IMPORTANT: do NOT reject a count that differs from the count we saw on 1.0.2.1 without VISE 0.9.
    // VISE/ViceHook or another shop/garage mod may add or remove rows from items/prices, shifting the
    // count (e.g. 27114 -> 27115). The rows are found by their item hash below, so the nominal count is
    // only a sanity hint. Rejecting changed counts left places expanded (99 points) while layouts and
    // prices stayed vanilla: new cars did not replace old ones, registration stayed locked, and there was
    // never an "all base garage layouts expanded to 99 spots" line.
    if (!cnt[0] || cnt[0] > 60000) return false;
    rows = r;
    n = cnt[0];
    return true;
}

struct TableRaw {
    bool globalOk, rowsOk;
    uint32_t count;
};
TableRaw probe_table(const TableInfo& t) {
    TableRaw out{};
    uint8_t* h = nullptr;
    if (!copy_mem(&h, g_base + t.global, 8) || !h) return out;
    out.globalOk = true;
    uint8_t* r = nullptr;
    uint16_t cnt[2] = {};
    out.rowsOk = copy_mem(&r, h + t.rows, 8) && r;
    if (copy_mem(cnt, h + t.count, 4)) out.count = cnt[0];
    return out;
}

int find_row(const uint8_t* rows, int n, uint32_t stride, uint32_t key) {
    for (int i = 0; i < n; i++) {
        uint32_t k = 0;
        if (!copy_mem(&k, rows + size_t(i) * stride, 4)) return -1;
        if (k == key) return i;
    }
    return -1;
}

// ---- layout / price list expansion ----

struct Slot {
    uint32_t name, one, any;
};
struct PriceSlot {
    uint32_t hash, name, zero, one, rest[4];
};
struct List {
    void* at;
    uint16_t count, room;
};

void set_list(uint8_t* where, void* list, int n) {
    InterlockedExchange64(&at<LONG64>(where), reinterpret_cast<LONG64>(list));
    InterlockedExchange(&at<LONG>(where + 8), static_cast<LONG>(static_cast<uint32_t>(n) | static_cast<uint32_t>(n) << 16));
}

bool layout_slots(uint8_t* layout) {
    if (!layout) return false;
    List l = {};
    if (!copy_mem(&l, layout + 0x18, sizeof(l)) || !l.at || !l.count) return false;
    if (l.count >= kSpots) return true;
    Slot* slots = reinterpret_cast<Slot*>(alloc_mem(kSpots * sizeof(Slot)));
    if (!slots) return false;
    for (int i = 0; i < kSpots; i++) slots[i] = {spot_name(i), 1, 0xFFFFFFFFu};
    std::sort(slots, slots + kSpots, [](const Slot& a, const Slot& b) { return a.name < b.name; });
    set_list(layout + 0x18, slots, kSpots);
    return true;
}

bool price_slots(uint8_t* row, uint32_t item) {
    if (!row) return false;
    uint8_t* src = nullptr;
    if (!copy_mem(&src, row + 0x20, 8) || !src) return false;
    uint32_t hdr[12] = {};
    if (!copy_mem(hdr, src, 0x30)) return false;
    if (hdr[0] != item) return false;
    const int old = static_cast<int>(hdr[4]);  // +0x10
    if (old >= kSpots) return true;
    if (old < 1 || old > 20) return false;
    PriceSlot* oldSlots = nullptr;
    if (!copy_mem(&oldSlots, src + 0x18, 8) || !oldSlots) return false;
    uint8_t* entry = alloc_mem(0x30 + kSpots * sizeof(PriceSlot));
    if (!entry) return false;
    memcpy(entry, src, 0x30);
    auto* slots = reinterpret_cast<PriceSlot*>(entry + 0x30);
    if (!copy_mem(slots, oldSlots, size_t(old) * sizeof(PriceSlot))) {
        free_mem(entry);
        return false;
    }
    int n = old;
    for (int i = 0; i < kSpots; i++) {
        bool have = false;
        for (int j = 0; j < n; j++)
            if (slots[j].name == spot_name(i)) { have = true; break; }
        if (!have) slots[n++] = {spot_name(i) ^ item, spot_name(i), 0, 1, {}};
    }
    std::sort(slots, slots + n, [](const PriceSlot& a, const PriceSlot& b) { return a.hash < b.hash; });
    *reinterpret_cast<uint32_t*>(entry + 0x10) = static_cast<uint32_t>(n);
    *reinterpret_cast<uint32_t*>(entry + 0x14) = static_cast<uint32_t>(n);
    *reinterpret_cast<void**>(entry + 0x18) = slots;
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(row + 0x20), reinterpret_cast<LONG64>(entry));
    return n == kSpots;
}

bool car_slots(const uint8_t* rows, int n, uint32_t stride) {
    std::vector<uint8_t*> layouts;
    layouts.reserve(n);
    for (int i = 0; i < n; i++) {
        uint8_t* layout = nullptr;
        if (copy_mem(&layout, rows + size_t(i) * stride + 8, 8) && layout) layouts.push_back(layout);
    }
    std::sort(layouts.begin(), layouts.end());
    layouts.erase(std::unique(layouts.begin(), layouts.end()), layouts.end());
    uint8_t* out = alloc_mem(layouts.size() * size_t(kMost + kSpots) * 4);
    if (!out) return false;
    g_cars = 0;
    uint8_t* cursor = out;
    for (uint8_t* layout : layouts) {
        List l = {};
        uint32_t fits[kMost + kSpots];
        if (!copy_mem(&l, layout + 0x28, sizeof(l)) || l.count < kGameSlots || l.count > kMost + kSpots ||
            !copy_mem(fits, l.at, l.count * size_t(4)) || !fits_cars(fits, l.count))
            continue;
        g_cars++;
        if (l.count > kMost) continue;
        const int m = add_slots(fits, l.count, reinterpret_cast<uint32_t*>(cursor));
        if (m) {
            set_list(layout + 0x28, cursor, m);
            cursor += size_t(m) * 4;
        }
    }
    return g_cars > 0;
}

// ---- places: turn every parking spot list into 99 spots ----

bool expand_places_core() {
    if (!g_base) return false;
    uint8_t* cur = nullptr;
    uint8_t whole[4] = {};
    if (!copy_mem(&cur, g_base + kPlacesGlobal, 8) || !cur || !copy_mem(whole, g_base + kPlacesGlobal + 8, 4)) return false;
    const int n = static_cast<int>(whole[0] | (whole[1] << 8));
    if (n <= 0 || n > 64) return false;
    if (cur == g_placesMine) return true;
    uint8_t* mine = alloc_mem(size_t(n) * kPlaceStride);
    if (!mine) return false;
    if (!copy_mem(mine, cur, size_t(n) * kPlaceStride)) {
        free_mem(mine);
        return false;
    }
    int places = 0, expanded = 0;
    for (int i = 0; i < n; i++) {
        uint8_t* row = mine + size_t(i) * kPlaceStride;
        uint32_t pid = 0;
        copy_mem(&pid, row, 4);
        uint8_t* pts = nullptr;
        uint8_t cw[4] = {};
        if (!copy_mem(&pts, row + kPlacePoints, 8) || !copy_mem(cw, row + kPlacePointCount, 4)) continue;
        const int c = cw[0] | (cw[1] << 8);
        if (!pts || c <= 0 || c > 64) continue;
        const int rawN = c * 0x40;
        uint8_t* raw = static_cast<uint8_t*>(alloc_mem(size_t(rawN)));
        if (!raw || !copy_mem(raw, pts, rawN)) {
            free_mem(raw);
            continue;
        }
        int spots = 0;
        uint8_t firstSpot[0x40];
        memset(firstSpot, 0, sizeof(firstSpot));
        std::vector<const uint8_t*> others;
        for (int j = 0; j < c; j++) {
            const uint8_t* p = raw + size_t(j) * 0x40;
            uint32_t name = 0;
            copy_mem(&name, p, 4);
            bool isSpot = false;
            for (int s = 0; s < 20; s++) if (name == spot_name(s)) { isSpot = true; break; }
            if (isSpot) {
                if (spots == 0) memcpy(firstSpot, p, 0x40);
                spots++;
            } else {
                others.push_back(p);
            }
        }
        if (spots == 0) {
            // Keep this row's original point count, but OWN its point buffer.  Previously we left the
            // row pointing at the game's old places table.  The game may free that table after we swap
            // our copy in (or on a later rebuild); then looking up this place returned a valid row with
            // a dangling 21-point array.  On the reporter's save the game looks up exactly such a row
            // (0x01C675FB, 21 points, no slotid_vehicle_* names) while the UI initialises, and hit
            // 0x80000003 at larp-image+0x2B2258F in the hash-table helper after reading freed data.
            // Copying the points into our own allocation keeps them alive as long as our table is in use.
            uint8_t* keep = raw;
            if (copy_mem(row + kPlacePoints, &keep, 8)) {
                logf("place row %d id=0x%08X kept points=%d spots=0 (owned copy)", i, pid, c);
            } else {
                free_mem(raw);
            }
            continue;
        }
        places++;
        // The "tower" place (0xE8E19F36, looked up by garage id 0x01C675FB) is scanned directly by
        // an unhooked game routine (0x2B243D0) during the save load.  That routine handled the original
        // 21 points (6 spots + 15 other points) but crashes with 0x80000003 at +0x2B2258F once this
        // row is expanded to 114 points.  The reporter's Chapter-5 crash is exactly this call.  Leave
        // this one non-base place at its original size; the 24 base-garage rows still get 99.
        if (pid == 0xE8E19F36) {
            uint8_t* keep = raw;
            if (copy_mem(row + kPlacePoints, &keep, 8))
                logf("place row %d id=0x%08X left at %d points (tower: game scans it directly; expanding crashes)", i, pid, c);
            else
                free_mem(raw);
            continue;
        }
        const int total = 99 + static_cast<int>(others.size());
        uint8_t* out = alloc_mem(size_t(total) * 0x40);
        if (!out) {
            free_mem(raw);
            continue;
        }
        // 99 spot points first, then the place's own non-spot points (sign, entrance, ...).
        for (int s = 0; s < 99; s++) {
            uint8_t* p = out + size_t(s) * 0x40;
            memcpy(p, firstSpot, 0x40);
            const uint32_t nm = spot_name(s);
            memcpy(p, &nm, 4);
        }
        for (size_t j = 0; j < others.size(); j++) memcpy(out + size_t(99 + j) * 0x40, others[j], 0x40);
        // The extra points use the first spot's position for now (all 99 cars would be placed at the same
        // spot when the player enters the garage; the capacity and registration count come from the list).
        if (!copy_mem(row + kPlacePoints, &out, 8)) {
            free_mem(out);
            free_mem(raw);
            continue;
        }
        const uint32_t w = static_cast<uint32_t>(total) | (static_cast<uint32_t>(total) << 16);
        copy_mem(row + kPlacePointCount, &w, 4);
        expanded++;
        free_mem(raw);
    }
    if (!expanded) {
        free_mem(mine);
        return false;
    }
    g_placesOrig = cur;
    memcpy(g_placesOrigWhole, whole, 4);
    g_placesOrigCount = static_cast<uint32_t>(n);
    g_placesMine = mine;
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(g_base + kPlacesGlobal), reinterpret_cast<LONG64>(mine));
    InterlockedExchange(reinterpret_cast<volatile LONG*>(g_base + kPlacesGlobal + 8),
                        static_cast<LONG>(static_cast<uint32_t>(n) | (static_cast<uint32_t>(n) << 16)));
    logf("places expanded: %d of %d rows now have 99 spot points", expanded, n);
    return true;
}

void restore_places_core() {
    if (!g_placesOrig || !g_placesMine) return;
    uint8_t* cur = nullptr;
    if (copy_mem(&cur, g_base + kPlacesGlobal, 8) && cur == g_placesMine) {
        InterlockedExchange(reinterpret_cast<volatile LONG*>(g_base + kPlacesGlobal + 8),
                            static_cast<LONG>(static_cast<uint32_t>(g_placesOrigCount) | (static_cast<uint32_t>(g_placesOrigCount) << 16)));
        InterlockedExchange64(reinterpret_cast<volatile LONG64*>(g_base + kPlacesGlobal), reinterpret_cast<LONG64>(g_placesOrig));
    }
    g_placesOrig = nullptr;
    g_placesMine = nullptr;
}

// hk_build / hk_free / hk_exit hold g_placesCs across the whole game call so the 150 ms worker can
// never swap or read the table while the game is rebuilding or freeing it (chapter transitions).
bool expand_places() {
    if (!g_placesCsReady) return expand_places_core();
    EnterCriticalSection(&g_placesCs);
    const bool r = expand_places_core();
    LeaveCriticalSection(&g_placesCs);
    return r;
}
void restore_places() {
    if (!g_placesCsReady) { restore_places_core(); return; }
    EnterCriticalSection(&g_placesCs);
    restore_places_core();
    LeaveCriticalSection(&g_placesCs);
}

using FourFn = void* (*)(void*, void*, void*, void*);
FourFn o_build = nullptr, o_free = nullptr, o_exit = nullptr;
void* hk_build(void* a, void* b, void* c, void* d) {
    if (g_placesCsReady) EnterCriticalSection(&g_placesCs);
    expand_places_core();
    void* r = o_build(a, b, c, d);
    if (g_placesCsReady) LeaveCriticalSection(&g_placesCs);
    return r;
}
void* hk_free(void* a, void* b, void* c, void* d) {
    if (g_placesCsReady) EnterCriticalSection(&g_placesCs);
    restore_places_core();
    void* r = o_free(a, b, c, d);
    if (g_placesCsReady) LeaveCriticalSection(&g_placesCs);
    return r;
}
void* hk_exit(void* a, void* b, void* c, void* d) {
    if (g_placesCsReady) EnterCriticalSection(&g_placesCs);
    restore_places_core();
    void* r = o_exit(a, b, c, d);
    if (g_placesCsReady) LeaveCriticalSection(&g_placesCs);
    return r;
}

bool expanded() {
    uint8_t *items = nullptr, *prices = nullptr;
    int ni = 0, np = 0;
    if (!get_table(kItems, items, ni) || !get_table(kPrices, prices, np)) return false;
    for (uint32_t item : kGarageItems) {
        const int i = find_row(items, ni, kItems.stride, item);
        if (i < 0) return false;
        uint8_t* layout = nullptr;
        if (!copy_mem(&layout, items + size_t(i) * kItems.stride + 8, 8) || !layout) return false;
        List l = {};
        if (!copy_mem(&l, layout + 0x18, sizeof(l)) || l.count < kSpots) return false;
        const int p = find_row(prices, np, kPrices.stride, item);
        if (p < 0) return false;
        uint8_t* entry = nullptr;
        if (!copy_mem(&entry, prices + size_t(p) * kPrices.stride + 0x20, 8) || !entry) return false;
        uint32_t cnt = 0;
        if (!copy_mem(&cnt, entry + 0x10, 4) || cnt < kSpots) return false;
    }
    return true;
}

bool apply_all() {
    uint8_t *items = nullptr, *prices = nullptr;
    int ni = 0, np = 0;
    if (!get_table(kItems, items, ni) || !get_table(kPrices, prices, np)) return false;
    int done = 0;
    for (uint32_t item : kGarageItems) {
        const int i = find_row(items, ni, kItems.stride, item);
        if (i < 0) {
            logf("garage item 0x%08X not found", item);
            continue;
        }
        uint8_t* layout = nullptr;
        if (!copy_mem(&layout, items + size_t(i) * kItems.stride + 8, 8) || !layout) continue;
        const bool lay = layout_slots(layout);
        const int p = find_row(prices, np, kPrices.stride, item);
        bool pr = false;
        if (p >= 0) {
            uint8_t* row = prices + size_t(p) * kPrices.stride;
            pr = price_slots(row, item);
        } else {
            logf("price row for 0x%08X not found", item);
        }
        if (lay) done++;
        logf("garage item 0x%08X: layout=%d price=%d", item, lay ? 1 : 0, pr ? 1 : 0);
    }
    if (done) {
        const bool cars = car_slots(items, ni, kItems.stride);
        logf("car layouts expanded=%d (%d kinds of cars fit)", cars ? 1 : 0, g_cars);
    }
    return done == kGarageKinds;
}

// ---- chunked garage-spot hooks ----

struct Part {
    alignas(16) uint8_t place[0x88];
    uint32_t id;
    const uint8_t* points;
    int count;
};
thread_local Part* t_part = nullptr;
constexpr int kPoints = 0x50, kPointCount = 0x58;

using FindPlaceFn = uint8_t* (*)(uint32_t);
using FreeSpotsFn = void (*)(uint32_t, uint32_t, uint32_t, void*);
using PickSpotFn = uint32_t (*)(uint32_t, uint32_t, void*);
using NoteTakenFn = uint32_t (*)(void*, void*, uint8_t*);
FindPlaceFn o_find = nullptr;
FreeSpotsFn o_spots = nullptr;
PickSpotFn o_pick = nullptr;
NoteTakenFn o_taken = nullptr;

uint8_t* hk_find(uint32_t id) {
    return t_part && t_part->id == id ? t_part->place : o_find(id);
}

template <class F>
bool each_part(uint32_t id, int most, F f) {
    if (t_part) return f();
    uint8_t* place = o_find(id);
    if (!place) return f();
    uint16_t n = 0;
    if (!copy_mem(&n, place + kPointCount, 2) || n <= most) return f();
    static uint32_t seen[64];
    static int seenN = 0;
    bool known = false;
    for (int i = 0; i < seenN; i++) if (seen[i] == id) { known = true; break; }
    if (!known && seenN < 64) {
        seen[seenN++] = id;
        logf("chunking garage id=0x%08X with %u spots", id, static_cast<unsigned>(n));
    }
    Part part;
    if (!copy_mem(part.place, place, sizeof(part.place))) return f();
    part.id = id;
    const uint8_t* points = nullptr;
    if (!copy_mem(&points, place + kPoints, 8) || !points) return f();
    bool all = true;
    for (int first = 0; first < n && all; first += most) {
        const int cnt = n - first < most ? n - first : most;
        uint8_t* ptr = const_cast<uint8_t*>(points) + size_t(first) * 0x40;
        memcpy(part.place + kPoints, &ptr, 8);
        uint16_t c = static_cast<uint16_t>(cnt);
        memcpy(part.place + kPointCount, &c, 2);
        part.points = points + size_t(first) * 0x40;
        part.count = cnt;
        t_part = &part;
        all = f();
        t_part = nullptr;
    }
    return all;
}

struct Each {
    void* self;
    void* code;
    void* rest[2];
};
struct Relay {
    Each* to;
    bool one;
    bool stopped;
};
uint32_t relay(Relay* r, void* spot) {
    uint32_t more = 0;
    auto show = [&] {
        if (r->to->self)
            more = reinterpret_cast<uint32_t (*)(void*, void*)>(r->to->code)(r->to->self, spot);
        else
            more = reinterpret_cast<uint32_t (*)(void*)>(r->to->code)(spot);
    };
    // The game calls the free-spots iterator with this callback when it wants the nearest free spot
    // for a car (see the kIsNearest address in ViceGarage's published research).  In that mode the
    // callback reads a float at self+8 and walks a candidate structure; feeding it all 100+ copies of
    // our first spot made the caller hit an internal assertion on saves with many stored cars
    // (0x80000003 at larp-image+0x2B2258F, the issue #1 Chapter-5 crash).  Show it one spot per
    // garage only, as ViceGarage does for its own 99-spot garages: reset the distance so this spot
    // wins, call the real callback, then mark it chosen.
    constexpr uint32_t kIsNearest = 0x2B24190;
    if (r->one && r->to->self) {
        // self+8 is a POINTER to the nearest-distance float (game code: rax=[rcx+8];
        // vmovss xmm1,[rax]; ... vmovss [rax],xmm0).  Writing FLT_MAX at self+8 itself
        // corrupts that pointer (crashed at larp-image+0x2B241A1 reading 0x6d7f7fffff
        // while registering a vehicle).  Read the pointer, then reset/write its float.
        float* nearest = nullptr;
        if (copy_mem(&nearest, static_cast<uint8_t*>(r->to->self) + 8, 8) && nearest != nullptr) {
            write_float(nearest, FLT_MAX);
            show();
            write_float(nearest, -1.0f);
        } else {
            show();
        }
    } else {
        show();
    }
    if (r->one || !(more & 0xFF)) r->stopped = true;
    return more;
}
void hk_spots(uint32_t id, uint32_t a, uint32_t b, void* each) {
    constexpr uint32_t kIsNearest = 0x2B24190;
    // Only our expanded garages (more than kMost points) use the one-spot nearest rule.
    // Vanilla small garages keep their normal behaviour (ViceGarage's oursFirst idea).
    uint16_t total = 0;
    uint8_t* place = o_find(id);
    const bool expandedGarage = place != nullptr && copy_mem(&total, place + kPointCount, 2) && total > kMost;
    Relay r{static_cast<Each*>(each), expandedGarage && static_cast<Each*>(each)->code == g_base + kIsNearest, false};
    each_part(id, r.one ? 1 : kRoom, [&] {
        Each mine = *r.to;
        mine.self = &r;
        mine.code = reinterpret_cast<void*>(&relay);
        o_spots(id, a, b, &mine);
        return !r.stopped;
    });
}
uint32_t hk_pick(uint32_t id, uint32_t forCar, void* out) {
    uint32_t found = 0;
    if (!(forCar & 0xFF)) return o_pick(id, forCar, out);
    each_part(id, kRoom, [&] { return !((found = o_pick(id, forCar, out)) & 0xFF); });
    return found;
}
uint32_t hk_taken(void* list, void* a, uint8_t* car) {
    if (t_part) {
        bool here = false;
        for (int i = 0; i < t_part->count; i++) {
            uint32_t spot = 0;
            if (copy_mem(&spot, t_part->points + size_t(i) * 0x40, 4) && spot == at<uint32_t>(car + 0x0C)) here = true;
        }
        if (!here) return 1;
    }
    return o_taken(list, a, car);
}

    bool untouched(const HookInfo& h) {
        uint8_t b[16] = {};
        return copy_mem(b, g_base + h.at, h.len) && checksum(b, h.len) == h.sum;
    }

    // v1.0.3: the kept / detailed stored-vehicle-state lists are capped at 50 entries.
    // Three immediate comparisons enforce it; raise them to 99 so a 99-car garage can be
    // persisted.  Bytes verified against larp-image-b99f876b... (build 0x6AF783D4):
    //   0x4AA2CBF  cmp ebp, 0x32 ; jge fail   (detailed state)
    //   0x4A98D55  cmp eax, 0x31 ; jle ok     (update kept state)
    //   0x4ABDC72  cmp eax, 0x31 ; jg  fail   (add stored state, full mask)
    struct CapPatch {
        uint32_t at;
        uint8_t was, now;
        const char* name;
    };
    constexpr CapPatch kCapPatches[] = {
        {0x4AA2CC1, 0x32, 0x78, "detailed stored-state cap 50->120"},
        {0x4A98D57, 0x31, 0x77, "update kept-state cap 50->120"},
        {0x4ABDC74, 0x31, 0x77, "add kept-state cap 50->120"},
    };
    bool install_cap_patches() {
        bool ok = true;
        for (const CapPatch& p : kCapPatches) {
            uint8_t cur = 0;
            if (!copy_mem(&cur, g_base + p.at, 1) || cur != p.was) {
                logf("cap patch %s: unexpected byte 0x%02X at +0x%X", p.name, static_cast<unsigned>(cur), p.at);
                ok = false;
                continue;
            }
            DWORD old = 0;
            if (!VirtualProtect(g_base + p.at, 1, PAGE_EXECUTE_READWRITE, &old)) {
                logf("cap patch %s: VirtualProtect failed (%lu)", p.name, GetLastError());
                ok = false;
                continue;
            }
            g_base[p.at] = p.now;
            FlushInstructionCache(GetCurrentProcess(), g_base + p.at, 1);
            DWORD old2 = 0;
            VirtualProtect(g_base + p.at, 1, old, &old2);
            logf("cap patch: %s at +0x%X 0x%02X->0x%02X", p.name, p.at, p.was, p.now);
        }
        return ok;
    }

    // ---- 40 -> 400 registered-car limit (found through ViceGarage 0.3.2) ----
    struct SizeNode {
        uint32_t name, size;
        SizeNode* next;
    };
    void (*o_make_car_room)() = nullptr;

    uint32_t* find_car_room_size() {
        uint8_t* sizes = nullptr;
        if (!copy_mem(&sizes, g_base + kSizes, 8) || !sizes) return nullptr;
        SizeNode** lists = nullptr;
        uint32_t n = 0;
        if (!copy_mem(&lists, sizes + 8, 8) || !lists || !copy_mem(&n, sizes + 0x10, 4) || !n) return nullptr;
        uint8_t* node = nullptr;
        if (!copy_mem(&node, reinterpret_cast<uint8_t*>(lists) + size_t(kCarRoomName % n) * 8, 8) || !node) return nullptr;
        for (int i = 0; i < 100000 && node; i++) {
            uint32_t nm = 0, sz = 0;
            uint8_t* next = nullptr;
            if (!copy_mem(&nm, node, 4) || !copy_mem(&sz, node + 4, 4) || !copy_mem(&next, node + 8, 8)) return nullptr;
            if (nm == kCarRoomName) return reinterpret_cast<uint32_t*>(node + 4);
            node = next;
        }
        return nullptr;
    }

        void hk_make_car_room() {
        constexpr uint32_t kWanted = 400;
        uint32_t* size = find_car_room_size();
        const uint32_t had = size ? *size : 0;
        if (size && had && had < kWanted) *size = kWanted;
        if (o_make_car_room) o_make_car_room();
        uint8_t* room = nullptr;
        uint32_t now = 0;
        if (copy_mem(&room, g_base + kCarRoom, 8) && room) copy_mem(&now, room + 0xC, 4);
            logf("car room: %u registered cars now, instead of %u (size entry %s)", now, had, size ? "found" : "MISSING");
        }

        bool (*o_cond_active)(uint32_t) = nullptr;
        bool hk_cond_active(uint32_t hash) {
            if (hash == kEmptyCardCondition) return false;  // no empty "我的载具" card -> no 0x22FA017
            return o_cond_active(hash);
        }

bool install_hooks() {
        if (!untouched(kFindPlace) || !untouched(kFreeSpots) || !untouched(kPickSpot) || !untouched(kNoteTaken) ||
            !untouched(kBuildList) || !untouched(kFreePlaces) || !untouched(kMakeCarRoom) || !untouched(kCondActive) ||
            g_base[kExitPlaces] == 0xE9) {
        logf("game code does not match the supported build (hook checksum mismatch); mod is off");
        return false;
    }
    const MH_STATUS s = MH_Initialize();
    if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) {
        logf("MinHook init failed: %d", static_cast<int>(s));
        return false;
    }
    struct H {
        const HookInfo* info;
        void* to;
        void** was;
    };
    H hs[] = {{&kFindPlace, reinterpret_cast<void*>(&hk_find), reinterpret_cast<void**>(&o_find)},
              {&kFreeSpots, reinterpret_cast<void*>(&hk_spots), reinterpret_cast<void**>(&o_spots)},
              {&kPickSpot, reinterpret_cast<void*>(&hk_pick), reinterpret_cast<void**>(&o_pick)},
                  {&kNoteTaken, reinterpret_cast<void*>(&hk_taken), reinterpret_cast<void**>(&o_taken)},
                  {&kBuildList, reinterpret_cast<void*>(&hk_build), reinterpret_cast<void**>(&o_build)},
                      {&kFreePlaces, reinterpret_cast<void*>(&hk_free), reinterpret_cast<void**>(&o_free)},
                      {&kMakeCarRoom, reinterpret_cast<void*>(&hk_make_car_room), reinterpret_cast<void**>(&o_make_car_room)},
                      {&kCondActive, reinterpret_cast<void*>(&hk_cond_active), reinterpret_cast<void**>(&o_cond_active)}};
    for (auto& h : hs) {
        MH_STATUS e = MH_CreateHook(g_base + h.info->at, h.to, h.was);
        if (e == MH_OK) e = MH_EnableHook(g_base + h.info->at);
        if (e != MH_OK) {
            logf("cannot hook %s: %s", h.info->name, MH_StatusToString(e));
            return false;
        }
            logf("hooked %s at +0x%X", h.info->name, h.info->at);
        }
        logf("empty-card filler: condition 0x%08X forced false (no _isEmpty card, avoids 0x22FA017)",
             kEmptyCardCondition);
            if (!o_exit) {
            if (MH_CreateHook(g_base + kExitPlaces, reinterpret_cast<void*>(&hk_exit), reinterpret_cast<void**>(&o_exit)) != MH_OK ||
                MH_EnableHook(g_base + kExitPlaces) != MH_OK) {
                logf("cannot hook exit places at +0x%X", kExitPlaces);
                return false;
            }
            logf("hooked exit places at +0x%X", kExitPlaces);
        }
        if (!install_cap_patches()) {
            logf("cap patches failed; mod is off");
            return false;
        }
        return true;
    }

    bool tables_ready() {
        uint8_t *items = nullptr, *prices = nullptr;
        int ni = 0, np = 0;
        return get_table(kItems, items, ni) && get_table(kPrices, prices, np) && ni >= 1000 && np >= 1000;
    }

DWORD WINAPI worker(void* module) {
    init_log();
    logf("worker thread started");
    while (!resolve_vicehook() && !g_failed) Sleep(50);
    if (!p_getGameBase) {
        logf("ViceHook.dll not found; mod off");
        g_failed = true;
        FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
        return 0;
    }
    for (int i = 0; i < 6000 && !g_base; i++) {
        g_base = static_cast<uint8_t*>(p_getGameBase());
        if (!g_base) Sleep(10);
    }
    if (!g_base) {
        logf("game base not available; mod off");
        g_failed = true;
        FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
        return 0;
    }
    uint32_t ver = 0;
    for (int i = 0; i < 3000; i++) {
        ver = p_getGameVersion ? p_getGameVersion() : 0;
        if (ver == kBuild) break;
        Sleep(10);
    }
    if (ver != kBuild) {
        logf("game version 0x%08X != 0x%08X; mod off", ver, kBuild);
        g_failed = true;
        FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
        return 0;
    }
    logf("game base=0x%p build=0x%08X ViceHook=0x%06X", g_base, ver, p_getHookVersion ? p_getHookVersion() : 0);
    InitializeCriticalSection(&g_placesCs);
    g_placesCsReady = true;
    g_hooked = install_hooks();
    if (!g_hooked) {
        g_failed = true;
        FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
        return 0;
    }
        bool loggedOnce = false;
        int lastNi = -1, lastNp = -1;
    DWORD lastCountLog = 0;
    DWORD lastRawLog = 0, lastApplyAttempt = 0;
    int lastApplyNi = -1, lastApplyNp = -1;
    for (;;) {
        if (!g_failed) {
            uint8_t* irows = nullptr;
            int ni = 0, np = 0;
            uint8_t* prows = nullptr;
            const bool gotI = get_table(kItems, irows, ni);
            const bool gotP = get_table(kPrices, prows, np);
                if (gotI && gotP) {
                    const DWORD now = GetTickCount();
                    if (ni != lastNi || np != lastNp || now - lastCountLog > 5000) {
                    logf("tables items=%d prices=%d", ni, np);
                    lastNi = ni;
                    lastNp = np;
                    lastCountLog = now;
                }
                if (!expanded()) {
                    // Retry at most once a second (or immediately when the real table counts change),
                    // instead of writing four log lines every 150 ms if a table entry cannot be expanded.
                    if (now - lastApplyAttempt > 1000 || ni != lastApplyNi || np != lastApplyNp) {
                        lastApplyAttempt = now;
                        lastApplyNi = ni;
                        lastApplyNp = np;
                        if (apply_all()) {
                            if (!g_applied) logf("all base garage layouts expanded to %d spots (items=%d prices=%d)", kSpots, ni, np);
                            g_applied = true;
                        }
                    }
                } else if (!g_applied) {
                    g_applied = true;
                }
                expand_places();
            } else {
                // Make table mismatches visible: before this, a count above the hard-coded nominal value
                // made get_table() return false silently and the log just stopped printing "tables ...".
                const DWORD now = GetTickCount();
                if (now - lastRawLog > 5000) {
                    lastRawLog = now;
                    const TableRaw ri = probe_table(kItems);
                    const TableRaw rp = probe_table(kPrices);
                    logf("tables not ready: items(global=%d rows=%d count=%u nominal=%d) prices(global=%d rows=%d count=%u nominal=%d)",
                         ri.globalOk ? 1 : 0, ri.rowsOk ? 1 : 0, ri.count, kItems.expect,
                         rp.globalOk ? 1 : 0, rp.rowsOk ? 1 : 0, rp.count, kPrices.expect);
                }
            }
        }
        Sleep(150);
    }
    return 0;
}

void init_log() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(g_module, path, MAX_PATH);
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) {
        slash[1] = 0;
    } else {
        path[0] = 0;
    }
    wcsncat_s(g_logPath, MAX_PATH, path, _TRUNCATE);
    wcsncat_s(g_logPath, MAX_PATH, L"AllGarages99.log", _TRUNCATE);
    InitializeCriticalSection(&g_logCs);
    g_logCsReady = true;
    // truncate on load
    HANDLE h = CreateFileW(g_logPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        HMODULE self = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&worker), &self))
            if (HANDLE t = CreateThread(nullptr, 0, worker, self, 0, nullptr))
                CloseHandle(t);
            else
                FreeLibrary(self);
    }
    return TRUE;
}
