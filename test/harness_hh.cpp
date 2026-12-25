// HEAVENLY HAVEN test harness (not shipped). Build with i686-w64-mingw32 and run under
// 32-bit Wine. Fakes HH's data layouts and, for the hook stubs and register thunks,
// small pieces of machine code with the same calling conventions as the real game
// functions, then patches them with the DLL's own patch code.
#define main_cpp_excluded
#include "../src/log.cpp"
#include "../src/search.cpp"
#include "../src/spiceapi.cpp"
#include "../src/game.cpp"
#include "../src/ifs.cpp"
#include "../src/jackets.cpp"
#include "../src/ui.cpp"
#include "../src/timing.cpp"
#include "../src/fps.cpp"
#include <cstdio>
#include <thread>

#if !SDVX_HH
#error build this harness as 32-bit
#endif

HMODULE g_self = GetModuleHandleW(nullptr);
using namespace game;

static int g_pass = 0, g_fail = 0;
static void check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    (ok ? g_pass : g_fail)++;
}

// ---- fake music DB in HH layout ----------------------------------------------
struct FakeSong { int id; const wchar_t* title; const wchar_t* artist; const char* ascii; int lv[5]; int inf_ver; };
static const FakeSong kSongs[] = {
    {1, L"BLACK or WHITE?", L"Hommarju", "black_or_white", {5, 12, 16, 0, 18}, 0},
    {2, L"Max Burning!!", L"BlackY", "max_burning", {6, 13, 17, 19, 0}, 3},
    {3, L"混乱少女齲そふらんちゃん!!", L"Hommarju feat. 藍月なくる", "konran", {5, 12, 15, 18, 0}, 2},
    {4, L"Σmbry驩", L"Hommarju", "embryo", {7, 14, 17, 0, 19}, 0},
    {5, L"VALLIS-NEUTRINO", L"YUC'e", "vallis", {6, 12, 16, 18, 0}, 4},
    {13, L"Chakra", L"uma", "chakra", {4, 11, 14, 0, 17}, 0},
    {20, L"Hidden Song", L"Nobody", "hidden", {1, 5, 9, 0, 0}, 0},
};
static const int kN = sizeof(kSongs) / sizeof(kSongs[0]);
static std::vector<uint8_t> g_db(0x3040), g_entries, g_ovr;

static void put(uint8_t* dst, const wchar_t* w, size_t cap) {
    WideCharToMultiByte(932, 0, w, -1, (char*)dst, (int)cap - 1, nullptr, nullptr);
}
static void build_db() {
    g_entries.assign(kN * ENTRY_SIZE, 0);
    for (int i = 0; i < kN; i++) {
        uint8_t* e = g_entries.data() + i * ENTRY_SIZE;
        *(int*)(e + E_ID) = kSongs[i].id;
        put(e + E_TITLE, kSongs[i].title, E_TITLE_SZ);
        put(e + E_ARTIST, kSongs[i].artist, E_ARTIST_SZ);
        put(e + E_TITLE_YOMI, L"ﾖﾐｶﾞﾅ", E_TITLE_YOMI_SZ);
        strcpy((char*)e + E_ASCII, kSongs[i].ascii);
        *(int*)(e + E_VERSION) = 3;
        *(int*)(e + E_BPM_MAX) = 14300;
        *(int*)(e + E_BPM_MIN) = 7200;
        *(int*)(e + E_INF_VER) = kSongs[i].inf_ver ? kSongs[i].inf_ver - 1 : -1;
        for (int d = 0; d < 5; d++) {
            *(int*)(e + E_LEVELS + 4 * d) = kSongs[i].lv[d] ? kSongs[i].lv[d] - 1 : -1;
            put(e + E_ILLUSTRATOR + E_ILLUSTRATOR_SZ * d, L"イラストレーター", E_ILLUSTRATOR_SZ);
            put(e + E_EFFECTOR + E_EFFECTOR_SZ * d, L"Effector Name", E_EFFECTOR_SZ);
        }
    }
    // override: song 4 gets a corrected title
    g_ovr.assign(ENTRY_SIZE, 0);
    memcpy(g_ovr.data(), g_entries.data() + 3 * ENTRY_SIZE, ENTRY_SIZE);
    put(g_ovr.data() + E_TITLE, L"Σmbry驩 (fixed)", E_TITLE_SZ);
    uint8_t* db = g_db.data();
    *(uint8_t**)(db + DB_ENTRIES) = g_entries.data();
    *(int*)(db + DB_COUNT) = kN;
    *(uint8_t**)(db + DB_OVR_ENTRIES) = g_ovr.data();
    for (int i = 0; i < DB_MAX_ID; i++) ((int*)(db + DB_OVR_INDEX))[i] = -1;
    ((int*)(db + DB_OVR_INDEX))[4] = 0;
}
static uint8_t* fake_get_db() { return g_db.data(); }

// ---- fake wheel (flat SelectKey list) ------------------------------------------
static std::vector<uint8_t> g_wlist(0x200), g_scene(0x200);
static std::vector<int> g_keys;  // id, diff pairs
static void set_wheel(std::initializer_list<int> ids) {
    g_keys.clear();
    for (int id : ids) { g_keys.push_back(id); g_keys.push_back(2); }
    *(int**)(g_wlist.data() + LIST_VEC_BEGIN) = g_keys.data();
    *(int**)(g_wlist.data() + LIST_VEC_END) = g_keys.data() + g_keys.size();
}
static int cursor() { return *(int*)(g_wlist.data() + LIST_CURSOR); }
static void sync_key() {
    int c = cursor();
    *(int*)(g_wlist.data() + LIST_CUR_KEY) = g_keys[c * 2];
    *(int*)(g_wlist.data() + LIST_CUR_KEY + 4) = g_keys[c * 2 + 1];
}

// ---- fake game code (register conventions) ----------------------------------------
static uint8_t* g_fake_code;
static size_t g_fake_used;
static uint8_t* emit(const std::vector<uint8_t>& b) {
    uint8_t* p = g_fake_code + g_fake_used;
    memcpy(p, b.data(), b.size());
    g_fake_used += (b.size() + 15) & ~15u;
    return p;
}
static std::vector<uint8_t> imm(uint32_t v) { return {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; }
static void cat(std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { a.insert(a.end(), b.begin(), b.end()); }

static int g_user_knob_r = 0, g_user_knob_l = 0, g_user_knob_opt = 0;
static int fake_knob(int knob, int, int) { return knob == 1 ? g_user_knob_r : knob == 0 ? g_user_knob_l : g_user_knob_opt; }
static int g_moves = 0;
static uint8_t __stdcall fake_move(void* list, int delta, uint32_t, uint32_t) {
    if (!delta) return 0;
    int n = (int)g_keys.size() / 2;
    int c = ((cursor() + delta) % n + n) % n;
    *(int*)((uint8_t*)list + LIST_CURSOR) = c;
    sync_key();
    g_moves++;
    return 1;
}
static void fake_change_difficulty(int delta) {
    int id = *(int*)(g_wlist.data() + LIST_CUR_KEY);
    int& d = *(int*)(g_wlist.data() + LIST_CUR_KEY + 4);
    for (const auto& s : kSongs) {
        if (s.id != id) continue;
        for (int x = d + (delta > 0 ? 1 : -1); x >= 0 && x <= 4; x += (delta > 0 ? 1 : -1))
            if (s.lv[x]) { d = x; return; }
    }
}

// "browse handler": ebp = scene; reads left then right knob through call sites that
// point at fake_knob, then MoveCursor through its own call site.
static uint8_t *g_browse, *g_site_l, *g_site_r, *g_move_frag, *g_site_move, *g_optwin, *g_site_opt;
static int g_res_l, g_res_r;
static void build_fake_code() {
    g_fake_code = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    // browse(scene): push ebp; mov ebp,[esp+8]; push 0; push 1; push 0; call knob; add esp,12;
    // mov [g_res_l],eax; push 1; push 0; push 1; call knob; add esp,12; mov [g_res_r],eax;
    // xor ebp,ebp (clobber, like real code might); pop ebp; ret
    std::vector<uint8_t> b = {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x6A, 0x00, 0x6A, 0x01, 0x6A, 0x00};
    size_t at_l = b.size();
    cat(b, {0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0xA3});
    cat(b, imm((uint32_t)(uintptr_t)&g_res_l));
    cat(b, {0x6A, 0x01, 0x6A, 0x00, 0x6A, 0x01});
    size_t at_r = b.size();
    cat(b, {0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0xA3});
    cat(b, imm((uint32_t)(uintptr_t)&g_res_r));
    cat(b, {0x5D, 0xC3});
    g_browse = emit(b);
    g_site_l = g_browse + at_l;
    g_site_r = g_browse + at_r;
    put_rel32(g_site_l, (uintptr_t)&fake_knob);
    put_rel32(g_site_r, (uintptr_t)&fake_knob);
    // move(list, delta): push 0; push 0; push [esp+0x10] (delta); push [esp+0x10] (list); call move; ret
    std::vector<uint8_t> m = {0x6A, 0x00, 0x6A, 0x00, 0xFF, 0x74, 0x24, 0x10, 0xFF, 0x74, 0x24, 0x10};
    size_t at_m = m.size();
    cat(m, {0xE8, 0, 0, 0, 0, 0xC3});
    g_move_frag = emit(m);
    g_site_move = g_move_frag + at_m;
    put_rel32(g_site_move, (uintptr_t)&fake_move);
    // option window(scene): push ebp; mov ebp,[esp+8]; push 0; push 1; push 3; call knob; add esp,12; pop ebp; ret
    std::vector<uint8_t> o = {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x6A, 0x00, 0x6A, 0x01, 0x6A, 0x03};
    size_t at_o = o.size();
    cat(o, {0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0x5D, 0xC3});
    g_optwin = emit(o);
    g_site_opt = g_optwin + at_o;
    put_rel32(g_site_opt, (uintptr_t)&fake_knob);
}
static void browse_frame() {
    ((void(*)(void*))g_browse)(g_scene.data());
    if (g_res_r != 0) ((uint8_t(*)(void*, int))g_move_frag)(g_wlist.data(), g_res_r);
    else if (g_res_l != 0) fake_change_difficulty(g_res_l);
}

static int play_updates = 0;
static int GFAST fake_play_update(void*, void*) { play_updates++; return 0; }
static int g_fake_po[16] = {250000000, 0, 0, 0, 0, 0, -5000, 0, 1};

static HWND find_panel() {
    for (int i = 0; i < 100; i++) {
        HWND h = FindWindowW(L"SdvxLegacySubscreenPanel", nullptr);
        if (h) return h;
        Sleep(100);
    }
    return nullptr;
}
static void tap(HWND h, int x, int y) {
    PostMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    Sleep(60);
    PostMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    Sleep(250);
}
static int png_clsid(CLSID* clsid) {
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    std::vector<BYTE> buf(size);
    auto* info = (Gdiplus::ImageCodecInfo*)buf.data();
    Gdiplus::GetImageEncoders(n, size, info);
    for (UINT i = 0; i < n; i++)
        if (wcscmp(info[i].MimeType, L"image/png") == 0) { *clsid = info[i].Clsid; return 1; }
    return 0;
}

static void shot(HWND h, const wchar_t* name) {
    Sleep(900);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    Sleep(300);
    RECT r;
    GetClientRect(h, &r);
    HDC wdc = GetDC(h);
    HDC mdc = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, r.right, r.bottom);
    SelectObject(mdc, bmp);
    BitBlt(mdc, 0, 0, r.right, r.bottom, wdc, 0, 0, SRCCOPY);
    Gdiplus::Bitmap out(bmp, nullptr);
    CLSID c;
    if (png_clsid(&c)) out.Save(name, &c, nullptr);
    DeleteDC(mdc);
    DeleteObject(bmp);
    ReleaseDC(h, wdc);
    printf("shot %ls\n", name);
}
static volatile bool g_ui_play = false;

#include "style_shots.inc"

// ---- folders (see folder_tests.inc) ---------------------------------------------------------
namespace ft {
static std::vector<int> g_all, g_lv, g_hit;
static int g_opened = 0, g_start_presses = 0;
static bool g_label_ok = false, g_no_all = false;
static uint8_t* g_img;  // stands in for the game's data that is reached through g_base
static uintptr_t g_old_base;
static void* g_label_vt[16];
static void** g_label_obj = g_label_vt;
static int __thiscall fake_set_label(void*, const char* s, int f) { (void)s; (void)f; return 0; }
static void wheel_from(const std::vector<int>& ids) {
    g_keys.clear();
    for (int id : ids) { g_keys.push_back(id); g_keys.push_back(2); }
    *(int**)(g_wlist.data() + LIST_VEC_BEGIN) = g_keys.data();
    *(int**)(g_wlist.data() + LIST_VEC_END) = g_keys.data() + g_keys.size();
    *(int*)(g_wlist.data() + LIST_CURSOR) = 0;
    sync_key();
}
static uint8_t& tap_flag() { return *(uint8_t*)(g_base + RVA_FX_TAP); }
static void init_common(const std::vector<int>& a, const std::vector<int>& l, const std::vector<int>& h) {
    g_all = a; g_lv = l; g_hit = h;
    g_old_base = g_base;
    g_img = (uint8_t*)VirtualAlloc(nullptr, RVA_FX_TAP + 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    g_base = (uintptr_t)g_img;
    *(uintptr_t*)(g_wlist.data() + LIST_STATE_FN) = kListStateIsBusy ? 0 : g_base + RVA_LIST_STATE_IDLE;
    g_label_vt[8] = (void*)&fake_set_label;
}
static void done() {
    g_base = g_old_base;
    *(uintptr_t*)(g_wlist.data() + LIST_STATE_FN) = kListStateIsBusy ? 0 : g_base + RVA_LIST_STATE_IDLE;
}
static const bool kHasSort = false;
static const int kLevel = 9;
static std::vector<uint8_t> g_menu(0x200), g_groups(4 * 0x34);
static int g_ids0[] = {7, 8}, g_ids1[] = {30, 0}, g_ids2[] = {5, 9, 11}, g_ids3[] = {40};
static bool g_menu_open = false;
static int g_sub = 0, g_wait = 0;
static int& M(size_t o) { return *(int*)(g_menu.data() + o); }
static uint8_t* grp(int i) { return g_groups.data() + i * 0x34; }
static int folder_id() { uint8_t* g = grp(M(0xe4)); return (*(int**)(g + 0x24))[*(int*)(g + 0x30)]; }
static bool menu_open() { return g_menu_open; }
static int sort() { return 0; }
static void set_sort(int) {}
static void rebuild() { wheel_from(folder_id() ? g_lv : g_all); }
static void apply_offer() {
    g_ids1[1] = g_no_all ? 31 : 0;
    int* ids[] = {g_ids0, g_ids1, g_ids2, g_ids3};
    int n[] = {2, 2, 3, 1};
    for (int i = 0; i < 4; i++) { *(int**)(grp(i) + 0x24) = ids[i]; *(int*)(grp(i) + 0x2c) = n[i]; }
    M(0xf0) = 2;
    *(uint8_t**)(g_menu.data() + 0xbc + 8) = g_groups.data();
    M(0xd0 + 8) = 4;
}
static void open(int id) {
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < *(int*)(grp(i) + 0x2c); k++)
            if ((*(int**)(grp(i) + 0x24))[k] == id) { M(0xe4) = i; *(int*)(grp(i) + 0x30) = k; }
    rebuild();
}
static uint8_t *g_menu_frag, *g_site_mk, *g_site_ml, *g_quiet_frag, *g_site_mq, *g_fx_frag, *g_site_fx;
static int g_ml_res;
static uint8_t __cdecl fake_fx() { return 0; }
static void init(const std::vector<int>& a, const std::vector<int>& l, const std::vector<int>& h) {
    init_common(a, l, h);
    *(uint8_t**)(g_scene.data() + SCENE_FOLDERS) = g_menu.data();
    apply_offer();
    // menu(scene): edi = scene; left knob(0, 1, 0), right knob(1, 1, 0) (0x15d5f5..)
    std::vector<uint8_t> m = {0x57, 0x8B, 0x7C, 0x24, 0x08, 0x6A, 0x00, 0x6A, 0x01, 0x6A, 0x00};
    size_t al = m.size();
    cat(m, {0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0xA3});
    cat(m, imm((uint32_t)(uintptr_t)&g_ml_res));
    cat(m, {0x6A, 0x00, 0x6A, 0x01, 0x6A, 0x01});
    size_t ar = m.size();
    cat(m, {0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0x5F, 0xC3});
    g_menu_frag = emit(m); g_site_ml = g_menu_frag + al; g_site_mk = g_menu_frag + ar;
    put_rel32(g_site_ml, (uintptr_t)&fake_knob); put_rel32(g_site_mk, (uintptr_t)&fake_knob);
    std::vector<uint8_t> q = {0x6A, 0x00, 0x6A, 0x01, 0x6A, 0x01, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0xC3};
    g_quiet_frag = emit(q); g_site_mq = g_quiet_frag + 6; put_rel32(g_site_mq, (uintptr_t)&fake_knob);
    g_fx_frag = emit({0xE8, 0, 0, 0, 0, 0xC3}); g_site_fx = g_fx_frag; put_rel32(g_site_fx, (uintptr_t)&fake_fx);
}
static bool hook_sites() {
    o_fx_pressed = &fake_fx;
    return patch_call_ebp((uintptr_t)g_site_mk, (void*)&hk_menu_knob, true) &&
           patch_call_plain((uintptr_t)g_site_ml, (void*)&hk_menu_knob_quiet) &&
           patch_call_plain((uintptr_t)g_site_mq, (void*)&hk_menu_knob_quiet) &&
           patch_call_plain((uintptr_t)g_site_fx, (void*)&hk_menu_fx);
}
static void frame() {
    if (g_menu_open) {  // 0x15d520
        if (g_sub == 0) { if (++g_wait > 3) { g_sub = 1; M(0xf4) = 1; } return; }
        if (g_sub == 2) {
            int k = ((int(*)())g_quiet_frag)();
            if (k) { M(0xe4) = ((M(0xe4) + k) % 4 + 4) % 4; return; }
            if (++g_wait > 3) g_sub = 1;
            return;
        }
        int k = ((int(*)(void*))g_menu_frag)(g_scene.data());
        if (((uint8_t(*)())g_fx_frag)()) { g_menu_open = false; g_wait = 0; M(0xf4) = 0; rebuild(); return; }  // 0x15cd10
        if (g_ml_res > 0) { M(0xf4) = 2; return; }
        if (k) { M(0xe4) = ((M(0xe4) + k) % 4 + 4) % 4; g_sub = 2; g_wait = 0; }
        return;
    }
    bool tapped = tap_flag() != 0;
    tap_flag() = 0;
    browse_frame();
    if (g_res_r == 0 && g_res_l == 0 && tapped) { g_menu_open = true; g_sub = 0; g_wait = 0; g_opened++; tap_flag() = 0; }
}
}  // namespace ft

int main(int argc, char** argv) {
    log_init(L"harness_hh.log");
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("HH harness (%s)\n", kBuildName);
    g_base = 0x10000000;
    build_db();
    build_fake_code();
    get_db = fake_get_db;
    o_knob = (KnobFn)&fake_knob;
    o_move = &fake_move;
    get_cur_key = &hh_cur_key;
    get_player_setting = []() -> int* { return g_fake_po; };
    *(uint8_t**)(g_scene.data() + SCENE_LIST) = g_wlist.data();
    *(uintptr_t*)(g_wlist.data() + LIST_STATE_FN) = g_base + RVA_LIST_STATE_IDLE;

    // register-convention scene predicate: scene in eax, returns byte [eax+0x10];
    // also clobbers ebx/esi/edi, which the thunk must restore.
    uint8_t* pred = emit({0x31, 0xDB, 0x31, 0xF6, 0x31, 0xFF, 0x8A, 0x40, 0x10, 0xC3});
    scene_mode_f = (ScenePredFn)make_reg_thunk((uintptr_t)pred, false);
    scene_mode_11 = scene_mode_12 = scene_mode_f;
    scene_no_diff = &no_pred;
    check(scene_mode_f(g_scene.data()) == 0, "register thunk: predicate false");
    g_scene[0x10] = 1;
    check(scene_mode_f(g_scene.data()) == 1, "register thunk: predicate true (eax argument, registers kept)");
    g_scene[0x10] = 0;
    // ARS: mode in esi
    uint8_t* ars = emit({0x83, 0xFE, 0x01, 0x0F, 0x94, 0xC0, 0xC3});  // cmp esi,1; sete al; ret
    ars_allowed_thunk = (uint8_t(*)(void*))make_reg_thunk((uintptr_t)ars, true);
    ars_allowed = &hh_ars_allowed;
    check(hh_ars_allowed(1) == 1 && hh_ars_allowed(0) == 0, "register thunk: ARS mode in esi");

    // patch the fake call sites with the real patch code
    bool patched = patch_call_plain((uintptr_t)g_site_move, (void*)&hk_move_cursor) &&
                   patch_call_ebp((uintptr_t)g_site_r, (void*)&hk_knob_hh) &&
                   patch_call_ebp((uintptr_t)g_site_l, (void*)&hk_knob_l_hh) &&
                   patch_call_ebp((uintptr_t)g_site_opt, (void*)&hk_optwin_knob);
    check(patched, "call sites patched");

    // DB copy + song list
    set_wheel({1, 2, 3, 4, 5, 13});
    *(int*)(g_wlist.data() + LIST_CURSOR) = 0;
    sync_key();
    browse_frame();
    check(in_music_select(), "browse handler seen through the ebp stub");
    check(songs_ready(), "song list built");
    auto songs = songs_copy();
    const Song* s4 = nullptr; const Song* s3 = nullptr;
    for (auto& s : songs) { if (s.id == 4) s4 = &s; if (s.id == 3) s3 = &s; }
    check(songs.size() == (size_t)kN, "all songs copied");
    check(s4 && s4->title.find(L"(fixed)") != std::wstring::npos, "override entry wins");
    check(s3 && s3->artist == L"Hommarju feat. 藍月なくる" && s3->title.find(L"♥") != std::wstring::npos,
          "HH string sizes and stand-in kanji");
    check(s3 && s3->level[3] == 18 && s3->inf_ver == 2 && s3->illustrator[2] == L"イラストレーター",
          "levels, inf_ver and credits");

    // jump on the wheel
    auto jump = [](int id) {
        request_jump(id);
        JumpResult r = JumpResult::Pending;
        for (int i = 0; i < 100 && r == JumpResult::Pending; i++) { browse_frame(); Sleep(2); r = jump_result(); }
        return r;
    };
    check(jump(13) == JumpResult::Ok && *(int*)(g_wlist.data() + LIST_CUR_KEY) == 13, "jump to song 13 (wrap-around)");
    check(jump(2) == JumpResult::Ok && *(int*)(g_wlist.data() + LIST_CUR_KEY) == 2, "jump to song 2");
    int moves = g_moves;
    check(jump(20) == JumpResult::NotFound && g_moves == moves, "song not on the wheel: NotFound, cursor untouched");
    g_scene[0x10] = 1;  // another list has the knob
    request_jump(5);
    for (int i = 0; i < 5; i++) browse_frame();
    check(*(int*)(g_wlist.data() + LIST_CUR_KEY) == 2, "no fake tick while another list has the knob");
    g_scene[0x10] = 0;
    for (int i = 0; i < 20; i++) browse_frame();
    check(*(int*)(g_wlist.data() + LIST_CUR_KEY) == 5 && jump_result() == JumpResult::Ok, "jump resumes when it is free");

    // difficulty change (song 5: NOV ADV EXH HVN)
    request_difficulty(0);
    for (int i = 0; i < 20; i++) { browse_frame(); Sleep(2); }
    check(*(int*)(g_wlist.data() + LIST_CUR_KEY + 4) == 0 && current_difficulty() == 0, "difficulty NOV from the panel");
    request_difficulty(3);
    for (int i = 0; i < 20; i++) { browse_frame(); Sleep(2); }
    check(*(int*)(g_wlist.data() + LIST_CUR_KEY + 4) == 3, "difficulty HVN from the panel");
#include "diff_direct_tests.inc"

    // options (draw range +-8, no sound timing)
    GameOptions o = options();
    check(o.valid && o.hispeed_x10 == 25 && o.draw == 2 && o.draw_range == 8 && !o.sound_valid && o.color_r == 1,
          "options read (x2.5, draw +2, range 8, no sound timing)");
    set_option(Opt::Draw, 12);
    set_option(Opt::HiSpeed, 31);
    set_option(Opt::Notes, 3);
    browse_frame();
    check(g_fake_po[6] == -20000 && g_fake_po[0] == 310000000 && g_fake_po[4] == 3, "options written (draw clamped to +8)");
    // option window open: only its handler runs
    g_last_seen = 0;
    g_fake_po[5] = 2;  // the player changes E/L position in the game's window
    ((void(*)(void*))g_optwin)(g_scene.data());
    check(in_music_select() && options().valid && options().el_pos == 2, "option window keeps the panel live (game -> panel)");
    set_option(Opt::Rate, 1);
    ((void(*)(void*))g_optwin)(g_scene.data());
    check(g_fake_po[2] == 1, "option window: panel -> game");

    // play scene: speed, draw, stats, NEAR early/late through the register stub
    static std::vector<uint8_t> scene(0x40), judge(0x300), state(0x800);
    *(uint8_t**)(scene.data() + PLAY_SPEED_OBJ) = judge.data();
    *(uint8_t**)(scene.data() + PLAY_STATE_OBJ) = state.data();
    *(double*)(judge.data() + PLAY_SPEED) = 3.1;
    o_play_update = &fake_play_update;
    static int drawn = 0;
    set_draw_offset = [](int raw) { drawn = raw; };
    hk_play_update(scene.data(), nullptr);
    set_option(Opt::HiSpeed, 45);
    set_option(Opt::Draw, -3);
    hk_play_update(scene.data(), nullptr);
    check(play_updates == 2 && *(double*)(judge.data() + PLAY_SPEED) == 4.5 && g_fake_po[0] == 450000000,
          "in-song hi-speed (live double + option)");
    check(drawn == 7500 && g_fake_po[6] == 7500 && *(int*)(state.data() + PLAY_DRAW_SHOWN) == -3, "in-song draw timing");
    // near: judge in ecx, timing in eax, function increments [ecx+0x58]
    uint8_t* near_fn = emit({0xFF, 0x41, (uint8_t)J_NEAR, 0x31, 0xC0, 0xC3});  // inc [ecx+0x58]; xor eax,eax; ret
    // call site fragment: mov ecx,[esp+4]; mov eax,[esp+8]; call near; ret
    std::vector<uint8_t> nf = {0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x44, 0x24, 0x08, 0xE8, 0, 0, 0, 0, 0xC3};
    uint8_t* frag = emit(nf);
    put_rel32(frag + 8, (uintptr_t)near_fn);
    check(patch_near_call((uintptr_t)(frag + 8), (uintptr_t)near_fn), "near call site patched");
    *(int*)(judge.data() + J_CRITICAL) = 0;
    *(int*)(judge.data() + J_NEAR) = 0;
    *(int*)(judge.data() + J_ERROR) = 0;
    hk_play_update(scene.data(), nullptr);  // new song
    *(int*)(judge.data() + J_CRITICAL) = 300;
    *(int*)(judge.data() + J_ERROR) = 4;
    *(int*)(judge.data() + J_CHAIN) = 12;
    *(int*)(judge.data() + J_MAX_CHAIN) = 99;
    *(int*)(judge.data() + J_SCORE) = 9654321;
    auto near_call = (void(*)(void*, int))frag;
    near_call(judge.data(), -5);
    near_call(judge.data(), -3);
    near_call(judge.data(), 6);
    hk_play_update(scene.data(), nullptr);
    PlayStats st = play_stats();
    printf("    stats: C %d N %d (E %d L %d) E %d chain %d/%d score %d\n", st.critical, st.nears, st.early, st.late,
           st.errors, st.chain, st.max_chain, st.score);
    check(st.valid && st.critical == 300 && st.nears == 3 && st.early == 2 && st.late == 1 && st.errors == 4 &&
              st.chain == 12 && st.max_chain == 99 && st.score == 9654321,
          "play stats with EARLY/LATE through the register stub");
#include "folder_tests.inc"
#include "lock_tests.inc"
#include "timing_tests.inc"
    printf("%d passed, %d failed\n", g_pass, g_fail);

    if (argc > 1 && !strcmp(argv[1], "ui")) {
        g_play_seen = 0;
        g_fake_po[0] = 250000000;
        g_fake_po[1] = 358;  // speed anchor (BPM 143 x2.5)
        g_fake_po[6] = -5000;
        ui::Config cfg;
        cfg.monitor = L"1";
        cfg.tenkey_visible = false;
        cfg.ini_path = L"Z:\\tmp\\hh_demo.ini";
        cfg.music_dir = L"Z:\\tmp\\hhjk";  // folder with jk_001_0001_1_b.ifs / _2_b.ifs
        DeleteFileW(cfg.ini_path.c_str());
        {  // demo: a card with custom timings
            static const uint8_t demo_uid[8] = {0xE0, 0x04, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
            static std::vector<uint8_t> prof(0x400);
            static uint8_t* prof_ptr = prof.data();
            g_name_ptr = (uintptr_t)&prof_ptr;
            timing::on_card(demo_uid, 8, "");
            memcpy(prof.data() + PLAYER_NAME_OFF, "RIKU*SV", 7);  // the profile arrives
            timing::Values v;
            v.custom = true;
            v.audio_ms = -12;
            v.draw_ms = 8;
            timing::set(v);
        }
        ui::start(cfg);
        static std::vector<uint8_t>* ps = &scene;
        std::thread([] {
            for (;;) {
                if (g_ui_play) hk_play_update(ps->data(), nullptr);
                else browse_frame();
                Sleep(16);
            }
        }).detach();
        HWND h = find_panel();
        if (!h) { printf("no window\n"); return 1; }
        Sleep(1000);
        request_jump(1);
        Sleep(500);
        request_difficulty(1);  // ADV: its own jacket (chart 2)
        Sleep(500);
        {   // list-size and card-size jackets for song 1036 (charts 1, 2, 3, 5 present)
            bool small = false, big = false, mxm = false;
            for (int i = 0; i < 60 && !(small && big && mxm); i++) {
                small = small || jackets::get(1036, L"", 0, 108);
                big = big || jackets::get(1036, L"", 2, 310);
                mxm = mxm || jackets::get(1036, L"", 4, 310);
                Sleep(50);
            }
            printf("%s jackets for 1036: list %d card %d MXM %d\n", small && big && mxm ? "PASS" : "FAIL", small, big, mxm);
        }
        tap(h, 382 + 119, 26 + 36);  // オプション
        shot(h, L"Z:\\tmp\\hh_shot_option.png");
        tap(h, 634 + 119, 26 + 36);  // 楽曲検索
        shot(h, L"Z:\\tmp\\hh_shot_search.png");
        if (argc > 2 && !strcmp(argv[2], "styles")) { style_shots(h, L"hh"); return 0; }
        tap(h, 382 + 119, 26 + 36);
        g_ui_play = true;
        shot(h, L"Z:\\tmp\\hh_shot_playing.png");
        if (argc > 2 && !strcmp(argv[2], "styles")) style_shots(h, L"hh");
        return 0;
    }

    return g_fail ? 1 : 0;
}
