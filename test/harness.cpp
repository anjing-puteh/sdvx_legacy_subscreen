// Test harness (not shipped): fakes the game's song wheel and music DB so the jump
// state machine, search and UI can run under Wine without soundvoltex.dll.
#define main_cpp_excluded
#include "../src/log.cpp"
#include "../src/search.cpp"
#ifdef _WIN32
#include "../src/spiceapi.cpp"
#endif
#include "../src/game.cpp"
#ifdef _WIN32
#include "../src/ifs.cpp"
#include "../src/jackets.cpp"
#include "../src/ui.cpp"
#include "../src/timing.cpp"
#include "../src/fps.cpp"
#endif
#include <cstdio>
#include <thread>

HMODULE g_self = GetModuleHandleW(nullptr);

using namespace game;

// ---- fake music DB ----------------------------------------------------------
struct FakeSong { int id; const wchar_t* title; const wchar_t* artist; const wchar_t* yomi; const char* ascii;
                  int lv[5]; int inf_ver; };
static const FakeSong kSongs[] = {
    {1, L"BLACK or WHITE?", L"Hommarju", L"ﾌﾞﾗｯｸｵｱﾎﾜｲﾄ", "black_or_white", {5, 12, 16, 0, 18}, 0},
    {2, L"Max Burning!!", L"BlackY", L"ﾏｯｸｽﾊﾞｰﾆﾝｸﾞ", "max_burning", {6, 13, 17, 19, 0}, 3},
    {3, L"混乱少女齲そふらんちゃん!!", L"Hommarju feat. 藍月なくる", L"ｺﾝﾗﾝｼｮｳｼﾞｮｿﾌﾗﾝﾁｬﾝ", "konran", {5, 12, 15, 18, 0}, 2},
    {4, L"Σmbry驩", L"Hommarju", L"ｴﾝﾌﾞﾘｵ", "embryo", {7, 14, 17, 0, 19}, 0},
    {5, L"VALLIS-NEUTRINO", L"YUC'e", L"ｳﾞｧﾘｽﾆｭｰﾄﾘﾉ", "vallis", {6, 12, 16, 18, 0}, 4},
    {6, L"XROSS INFINITY", L"Ryu☆", L"ｸﾛｽｲﾝﾌｨﾆﾃｨ", "xross", {5, 11, 15, 17, 0}, 5},
    {7, L"十六夜", L"かなで", L"ｲｻﾞﾖｲ", "izayoi", {4, 10, 14, 0, 16}, 0},
    {8, L"かなでのうた", L"かなで", L"ｶﾅﾃﾞﾉｳﾀ", "kanade_no_uta", {3, 9, 13, 0, 0}, 0},
    {9, L"Lachryma《Re:Queen’M》", L"Kanades", L"ﾗｸﾘﾏﾘｸｲｰﾝｴﾑ", "lachryma", {6, 12, 17, 0, 19}, 0},
    {10, L"龍と少女とデコヒーレンス", L"SOUND HOLIC", L"ﾘｭｳﾄｼｮｳｼﾞｮﾄﾃﾞｺﾋｰﾚﾝｽ", "ryuto", {5, 11, 15, 0, 17}, 0},
    {11, L"Caf齷 de Ra", L"Test Artist", L"ｶﾌｪﾃﾞﾗ", "cafe_de_ra", {2, 8, 12, 0, 0}, 0},
    {12, L"Locked Song", L"Nobody", L"ﾛｯｸﾄﾞｿﾝｸﾞ", "locked", {1, 5, 9, 0, 0}, 0},
    {13, L"Chakra", L"uma", L"ﾁｬｸﾗ", "chakra", {4, 11, 14, 0, 17}, 0},
    {14, L"グッバイ宣言", L"Chinozo", L"ｸﾞｯﾊﾞｲｾﾝｹﾞﾝ", "goodbye", {2, 12, 15, 0, 17}, 0},
    {15, L"パンダヒーロー", L"ハチ", L"ﾊﾟﾝﾀﾞﾋｰﾛｰ", "panda_hero", {2, 7, 10, 0, 15}, 0},
};
static std::vector<uint8_t> g_fake_db;      // fake CMusicInfoGameData
static std::vector<uint8_t> g_fake_entries; // entries

static uint8_t* fake_get_db() { return g_fake_db.data(); }

static void build_db() {
    size_t n = sizeof(kSongs) / sizeof(kSongs[0]);
    g_fake_entries.assign(n * ENTRY_SIZE, 0);
    auto put = [](uint8_t* dst, const wchar_t* w, size_t cap) {
        WideCharToMultiByte(932, 0, w, -1, (char*)dst, (int)cap - 1, nullptr, nullptr);
    };
    for (size_t i = 0; i < n; i++) {
        uint8_t* e = g_fake_entries.data() + i * ENTRY_SIZE;
        *(int*)e = kSongs[i].id;
        put(e + E_TITLE, kSongs[i].title, 0x100);
        put(e + E_ARTIST, kSongs[i].artist, 0x100);
        put(e + E_TITLE_YOMI, kSongs[i].yomi, 0x100);
        strcpy((char*)e + E_ASCII, kSongs[i].ascii);
        *(int*)(e + E_VERSION) = 5;
        *(int*)(e + E_BPM_MAX) = 14300 + 1000 * (int)(i % 4);
        *(int*)(e + E_BPM_MIN) = (i % 3 == 0) ? 7150 : 14300 + 1000 * (int)(i % 4);
        *(int*)(e + E_INF_VER) = kSongs[i].inf_ver ? kSongs[i].inf_ver - 1 : -1;
        for (int d = 0; d < 5; d++) {
            *(int*)(e + E_LEVELS + 4 * d) = kSongs[i].lv[d] ? kSongs[i].lv[d] - 1 : -1;
            put(e + E_ILLUSTRATOR + 0x100 * d, L"イラストレーター", 0x100);
            put(e + E_EFFECTOR + 0x100 * d, L"Effector Name", 0x100);
        }
    }
    g_fake_db.assign(0x78, 0);
    *(uint8_t**)(g_fake_db.data() + 0x08) = g_fake_entries.data();
    *(uint8_t**)(g_fake_db.data() + 0x10) = g_fake_entries.data() + g_fake_entries.size();
}

// ---- fake wheel ------------------------------------------------------------
static std::vector<uint8_t> g_fake_list(0x500);
static std::vector<uint8_t> g_panels;
static bool g_all_open = false;
static const uintptr_t STATE_REBUILD = 0x1234;

static void add_panel(std::vector<uint8_t>& v, int kind, const char* label, int id, int diff) {
    size_t o = v.size();
    v.resize(o + PANEL_SIZE, 0);
    uint8_t* p = v.data() + o;
    *(int*)p = kind;
    if (label) {
        strcpy((char*)p + PANEL_LABEL, label);
        *(uint64_t*)(p + PANEL_LABEL + 0x10) = strlen(label);
        *(uint64_t*)(p + PANEL_LABEL + 0x18) = 15;
    }
    *(int*)(p + PANEL_MUSIC_ID) = id;
    *(int*)(p + PANEL_DIFF) = diff;
}

static void rebuild(int keep_cursor_on_kind1_label_all) {
    std::vector<uint8_t> v;
    add_panel(v, 1, "ALL", 0, 0);
    if (g_all_open) {
        for (int id = 1; id <= 15; id++)
            if (id != 12) add_panel(v, 0, nullptr, id, 2);  // 12 stays locked
    }
    add_panel(v, 1, "EXIT TUNES", 0, 0);
    add_panel(v, 1, "Lv 17", 0, 0);
    add_panel(v, 0, nullptr, 2, 2);
    add_panel(v, 0, nullptr, 5, 2);
    add_panel(v, 0, nullptr, 6, 3);
    add_panel(v, 1, "Lv 18", 0, 0);
    g_panels = v;
    *(uint8_t**)(g_fake_list.data() + LIST_VEC_BEGIN) = g_panels.data();
    *(uint8_t**)(g_fake_list.data() + LIST_VEC_END) = g_panels.data() + g_panels.size();
    if (keep_cursor_on_kind1_label_all) *(int*)(g_fake_list.data() + LIST_CURSOR) = 0;
}

static int fake_cursor() { return *(int*)(g_fake_list.data() + LIST_CURSOR); }
static int fake_n() { return (int)(g_panels.size() / PANEL_SIZE); }

static uint8_t fake_move(void* list, int delta, uint32_t, uint32_t) {
    if (!delta) return 0;
    int n = fake_n();
    int c = ((fake_cursor() + delta) % n + n) % n;
    *(int*)((uint8_t*)list + LIST_CURSOR) = c;
    return 1;
}
static uint8_t fake_start() { return 0; }
static int g_user_knob = 0;  // what the real knob reports this frame
static int fake_knob(int, int, uint32_t) { return g_user_knob; }
static uint8_t fake_pred(void*) { return 0; }
static std::vector<uint8_t> g_fake_scene(0x200);
// fake play options + profile params
static int g_fake_po[16] = {90000000, 0, 0, 0, 0, 0, -5000, 0, 1};  // x0.9, draw +2, colours 0/1
static int g_fake_param[0x10 / 4 + 256];
static int* fake_player_setting() { return g_fake_po; }
static void* fake_param_data() { return (void*)1; }
static void* fake_param_find(void*, int type, int id) { return (type == 2 && id == 1) ? (void*)g_fake_param : nullptr; }
static std::vector<uint8_t> g_play_scene(0x40), g_play_speed(0x200), g_play_state(0xa00);
static int g_drawn_raw = 12345, g_play_updates = 0;
static void fake_set_draw(int raw) { g_drawn_raw = raw; }
static int fake_play_update(void*, void*) { g_play_updates++; return 0; }
static int g_fake_mode = 0;
static volatile bool g_demo_play = false;
static uint8_t fake_ars_allowed(int mode) { return mode >= 1 && mode <= 4; }
static int fake_play_mode() { return g_fake_mode; }
static int fake_param_get(void* p, int i) { return ((int*)p)[4 + i]; }
static void fake_param_set(void* p, int i, int v) { ((int*)p)[4 + i] = v; }

// fake current key (music id under the cursor + chosen chart) and ChangeDifficulty
static int g_key[2] = {0, 2};
static int g_diff_changes = 0;
static const int* fake_cur_key(void*) {
    const uint8_t* p = g_panels.data() + *(int*)(g_fake_list.data() + LIST_CURSOR) * PANEL_SIZE;
    if (*(int*)p != 0) return nullptr;
    int id = *(int*)(p + PANEL_MUSIC_ID);
    if (g_key[0] != id) { g_key[0] = id; g_key[1] = *(int*)(p + PANEL_DIFF); }
    return g_key;
}
static void fake_change_difficulty(int delta) {
    const int* k = fake_cur_key(nullptr);
    if (!k) return;
    const FakeSong& fs = kSongs[k[0] - 1];
    for (int d = g_key[1] + (delta > 0 ? 1 : -1); d >= 0 && d <= 4; d += (delta > 0 ? 1 : -1))
        if (fs.lv[d]) { g_key[1] = d; g_diff_changes++; return; }
}
// fake option window
static uint8_t fake_optwin_check() { return 0; }
static int g_refresh_calls = 0, g_refresh_item = -1;
static void fake_opt_refresh(void*, int item, int mode) { if (mode == 3) { g_refresh_calls++; g_refresh_item = item; } }
static std::vector<uint8_t> g_fake_optpanel(0x100);
// fake NEAR judge: counts like the game (J_NEAR += 1)
static void fake_judge_near(void* j, int, int) { (*(int*)((uint8_t*)j + J_NEAR))++; }

static int g_rebuild_frames = 0;
static void frame() {
    uint8_t* l = g_fake_list.data();
    uintptr_t& state = *(uintptr_t*)(l + LIST_STATE_FN);
    if (state == STATE_REBUILD) {
        if (--g_rebuild_frames <= 0) {
            rebuild(1);
            state = g_base + RVA_LIST_STATE_IDLE;
        }
        return;
    }
    // Like the real scene: left knob (difficulty) and right knob read first, every frame...
    int knob_l = hk_knob_l(0, 1, 0, g_fake_scene.data());
    int knob = hk_knob(1, 0, 1, g_fake_scene.data());
    if (hk_start_pressed()) {
        const uint8_t* p = g_panels.data() + fake_cursor() * PANEL_SIZE;
        if (*(int*)p == 1) {
            printf("    [game] START on folder -> toggle\n");
            if (label_is(p, "ALL")) g_all_open = !g_all_open;
            state = STATE_REBUILD;
            g_rebuild_frames = 10;
        } else {
            printf("    [game] START on a SONG -> would start the song! (bug)\n");
        }
        return;
    }
    // ...and MoveCursor only when the knob value isn't 0 (test r12d, r12d at 0x554068).
    if (knob != 0) hk_move_cursor(l, knob, 0, 0);
    else if (knob_l != 0) fake_change_difficulty(knob_l);  // 0x554335: left knob -> ChangeDifficulty
}

static void run_until_done(const char* name, int id, JumpResult expect) {
    request_jump(id);
    JumpResult r = JumpResult::Pending;
    for (int i = 0; i < 400 && r == JumpResult::Pending; i++) {
        frame();
        Sleep(5);
        r = jump_result();
    }
    int c = fake_cursor();
    const uint8_t* p = g_panels.data() + c * PANEL_SIZE;
    printf("%s %-34s -> %ls (cursor %d: kind %d id %d)\n", r == expect ? "PASS" : "FAIL", name,
           jump_result_text(r), c, *(int*)p, *(int*)(p + PANEL_MUSIC_ID));
}

// song 12 locked, song 7's ADV locked, song 6's EXH with the game's own lock, 1259's rules skipped
static uint32_t fake_chart_flags(const uint8_t* en, int d) {
    int id = *(const int*)(en + E_ID);
    if (id == 12) return 0x80000000u;
    if (id == 7 && d == 1) return 8;
    if (id == 6 && d == 2) return 4;
    return 0x10;
}
static void lock_tests() {
    auto check = [](bool ok, const char* what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); };
    chart_flags = fake_chart_flags;
    chart_state = &vw_chart_state;
    for (int i = 0; i < 80; i++) { frame(); Sleep(1); }
    check(playable_charts(12) == 0 && (playable_charts(1) & 7) == 7, "vw locks: locked song, unlocked song");
    check(playable_charts(7) > 0 && !(playable_charts(7) & 2) && (playable_charts(6) & 4) && lock_marked_charts(6) == 4,
          "vw locks: one locked chart; the game's own lock is marked but selectable");
}

static void setup_fake_game() {
    g_base = 0x10000000;
    o_move = fake_move;
    o_start = fake_start;
    get_db = fake_get_db;
    o_knob = fake_knob;
    scene_mode_f = scene_mode_11 = scene_mode_12 = scene_no_diff = fake_pred;
    get_cur_key = fake_cur_key;
    o_optwin_check = fake_optwin_check;
    opt_refresh = fake_opt_refresh;
    o_judge_near = fake_judge_near;
    *(uint8_t**)(g_fake_scene.data() + SCENE_OPT_PANEL) = g_fake_optpanel.data();
    get_player_setting = fake_player_setting;
    get_param_data = fake_param_data;
    param_find = fake_param_find;
    param_get = fake_param_get;
    param_set = fake_param_set;
    g_fake_param[4 + 50] = -3;  // sound timing -3
    o_play_update = fake_play_update;
    set_draw_offset = fake_set_draw;
    ars_allowed = fake_ars_allowed;
    play_mode = fake_play_mode;
    *(uint8_t**)(g_play_scene.data() + PLAY_SPEED_OBJ) = g_play_speed.data();
    *(uint8_t**)(g_play_scene.data() + PLAY_STATE_OBJ) = g_play_state.data();
    *(uint8_t**)(g_fake_scene.data() + SCENE_LIST) = g_fake_list.data();
    build_db();
    rebuild(0);
    *(uintptr_t*)(g_fake_list.data() + LIST_STATE_FN) = g_base + RVA_LIST_STATE_IDLE;
    *(int*)(g_fake_list.data() + LIST_CURSOR) = 4;  // on "Lv 17" song 5
}

#ifdef _WIN32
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
    Sleep(900);  // let jackets load and the timer repaint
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

static void run_ui_demo() {
    HWND h = find_panel();
    if (!h) { printf("no window\n"); return; }
    Sleep(1500);
    shot(h, L"Z:\\tmp\\shot_1_home.png");
    tap(h, 10 + 50, 10 + 50);  // tenkey popup
    shot(h, L"Z:\\tmp\\shot_2_home_tenkey.png");
    tap(h, 10 + 50, 10 + 50);  // close it
    tap(h, 634 + 119, 26 + 36);  // SONG SEARCH tab
    shot(h, L"Z:\\tmp\\shot_3_search_empty.png");
    // type "ka" on the ABC keyboard: K = row 3 col 7, A = row 3 col 0
    tap(h, (int)(436 + 7 * 103.5 + 46), 664 + 2 * 82 + 37);
    tap(h, (int)(436 + 0 * 103.5 + 46), 664 + 2 * 82 + 37);
    shot(h, L"Z:\\tmp\\shot_4_search_ka.png");
    tap(h, 1422 + 49, 664 + 3 * 82 + 37);  // あ (kana keyboard)
    tap(h, 1425 + 50, 654 + 37);            // backspace x2
    tap(h, 1425 + 50, 654 + 37);
    tap(h, (int)(578 + 6 * 83.7 + 40), 654 + 1 * 64 + 30);  // ち
    shot(h, L"Z:\\tmp\\shot_5_search_kana.png");
    tap(h, 1548 + 49, 548 + 41);  // hide keyboard
    shot(h, L"Z:\\tmp\\shot_6_search_list.png");
    tap(h, 876 + 300, 212 + 76);  // tap first result -> jump
    shot(h, L"Z:\\tmp\\shot_7_after_jump.png");
    tap(h, 382 + 119, 26 + 36);  // オプション tab = game options
    shot(h, L"Z:\\tmp\\shot_8_gameopt.png");
    {   // tap the first chart badge on the option screen's track card (NOV)
        const game::Song* s = ui::song_by_id(game::current_music_id());
        if (s) {
            auto bs = ui::card_badges(ui::card_rect(ui::SCR_GAMEOPT), *s);
            tap(h, (int)(bs[0].r.X + bs[0].r.Width / 2), (int)(bs[0].r.Y + bs[0].r.Height / 2));
            Sleep(400);
            printf("card tap: chart now %d\n", game::current_difficulty());
        }
    }
    shot(h, L"Z:\\tmp\\shot_8f_card_nov.png");
    tap(h, 640 + 100, 302 + 25);  // rate: open dropdown
    shot(h, L"Z:\\tmp\\shot_8a_dropdown_rate.png");
    tap(h, 760, 358 + 58 + 27);    // EXCESSIVE
    tap(h, 890 + 100, 302 + 25);   // ARS dropdown
    tap(h, 1000, 358 + 58 + 27);   // ON
    tap(h, 390 + 100, 302 + 25);   // mirror/random dropdown
    tap(h, 500, 358 + 58 + 27);    // MIRROR
    tap(h, 140 + 40, 462 + 25);    // line colour L dropdown
    shot(h, L"Z:\\tmp\\shot_8a2_dropdown_color.png");
    tap(h, 270, 518 + 58 + 27);    // PINK
    // drag the hi-speed slider to about x6.0
    PostMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1235 + 2 * 230, 700));
    Sleep(60);
    PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(1235 + 2 * 230, 420));
    Sleep(60);
    PostMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(1235 + 2 * 230, 420));
    Sleep(200);
    tap(h, 1235 + 56 + 24, 864 + 22);  // sound timing +1
    tap(h, 1695, 972 + 24);            // SET (speed anchor)
    shot(h, L"Z:\\tmp\\shot_8b_gameopt_changed.png");
    g_fake_mode = 0;  // light start: no ARS
    shot(h, L"Z:\\tmp\\shot_8d_lightstart.png");
    {   // judgement counts so far
        uint8_t* j = g_play_speed.data();
        *(int*)(j + J_CRITICAL) = 0; *(int*)(j + J_NEAR) = 0; *(int*)(j + J_ERROR) = 0;
    }
    g_demo_play = true;  // a song is playing
    Sleep(300);
    {
        uint8_t* j = g_play_speed.data();
        *(int*)(j + J_CRITICAL) = 812;
        *(int*)(j + J_ERROR) = 3;
        *(int*)(j + J_CHAIN) = 254;
        *(int*)(j + J_MAX_CHAIN) = 431;
        *(int*)(j + J_SCORE) = 9781234;
        for (int i = 0; i < 17; i++) hk_judge_near(j, i % 3 ? -4 : 5, 0);
    }
    tap(h, 1235 + 2 * 230 + 56 + 24, 864 + 22);  // hi-speed +0.1 during the song
    tap(h, 1235 + 1 * 230 + 56 + 24, 910 + 22);  // draw timing -1 during the song
    shot(h, L"Z:\\tmp\\shot_8e_playing.png");
    printf("play: live speed %.1f, draw raw %d\n", *(double*)(g_play_speed.data() + PLAY_SPEED), g_drawn_raw);
    g_demo_play = false;
    Sleep(1200);
    tap(h, 886 + 119, 26 + 36);  // MISC tab
    shot(h, L"Z:\\tmp\\shot_8c_misc.png");
    tap(h, 1014 + 150, 136 + 26);  // テーマ sub-tab
    tap(h, 160 + 1 * 242 + 116, 262 + 60);  // PINK preset
    shot(h, L"Z:\\tmp\\shot_9_theme_pink.png");
    tap(h, 160 + 0 * 242 + 116, 584 + 60);  // CUSTOM 1 (copies PINK)
    tap(h, 1180 + 0 * 345 + 160, 262 + 29);  // edit アクセント
    // drag the H slider from its start to about 210 degrees (blue)
    PostMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1250, 548 + 20));
    Sleep(80);
    for (int x = 1250; x <= 1590; x += 40) {
        PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x, 548 + 20));
        Sleep(40);
    }
    PostMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(1590, 548 + 20));
    Sleep(200);
    tap(h, 1180 + 1 * 345 + 160, 262 + 29);  // ハイライト
    tap(h, 1180 + 0 * 56 + 24, 820 + 24);    // white swatch
    shot(h, L"Z:\\tmp\\shot_10_theme_custom.png");
    tap(h, 634 + 119, 26 + 36);  // SONG SEARCH with the custom theme
    shot(h, L"Z:\\tmp\\shot_11_search_custom.png");
    tap(h, 130 + 119, 26 + 36);  // HOME
    shot(h, L"Z:\\tmp\\shot_12_home_custom.png");
}

int wmain(int argc, wchar_t** argv) {
#else
#include <clocale>
int main(int argc, char**) {
    setlocale(LC_ALL, "C.UTF-8");
    const wchar_t* argv[] = {L"", L""};
#endif
    log_init(L"harness.log");
    setup_fake_game();

    // search tests
    frame();  // copies the DB
    songs_ready();
    auto songs = songs_copy();
    auto show = [&](const wchar_t* q) {
        auto r = search::run(songs, q, 5);
        printf("search %-12ls kana=%-10ls ->", q, search::romaji_to_kana(q).c_str());
        for (int i : r) printf(" [%d]", songs[i].id);
        printf("\n");
    };
    for (int i : {2, 3, 10}) printf("title: %ls / %ls\n", songs[i].title.c_str(), songs[i].artist.c_str());
    show(L"kanade");
    show(L"izayoi");
    show(L"max");
    show(L"embryo");
    show(L"konran");
    show(L"cafe");
    show(L"ryuuto");
    show(L"10");
    show(L"vallis");
    show(L"homm");

#ifdef _WIN32
    if (argc > 1 && wcscmp(argv[1], L"ui") == 0) {
        ui::Config cfg;
        cfg.monitor = L"1";
        cfg.music_dir = L"Z:\\tmp\\fakemusic";
        cfg.tenkey_visible = false;
        cfg.ini_path = L"Z:\\tmp\\demo.ini";
        DeleteFileW(cfg.ini_path.c_str());
        ui::start(cfg);
        g_fake_mode = 2;  // a mode with ARS
        *(double*)(g_play_speed.data() + PLAY_SPEED) = 2.5;
        std::thread([] {
            for (;;) {
                if (g_demo_play) hk_play_update(g_play_scene.data(), nullptr);
                else frame();
                Sleep(16);
            }
        }).detach();
        run_ui_demo();
        return 0;
    }
#endif

    run_until_done("song already on the wheel", 6, JumpResult::Ok);
    run_until_done("song only in closed ALL folder", 9, JumpResult::Ok);
    run_until_done("song in open ALL", 3, JumpResult::Ok);
    run_until_done("locked song (not in ALL)", 12, JumpResult::NotFound);
    run_until_done("unknown id", 9999, JumpResult::NotFound);
    // play options: read
    {
        frame();
        GameOptions o = options();
        bool ok = o.valid && o.hispeed_x10 == 9 && o.draw == 2 && o.sound == -3 && o.sound_valid &&
                  o.color_l == 0 && o.color_r == 1;
        printf("%s options read (hs x%.1f draw %+d sound %+d)\n", ok ? "PASS" : "FAIL", o.hispeed_x10 / 10.0,
               o.draw, o.sound);
        set_option(Opt::HiSpeed, 75);
        set_option(Opt::Draw, -4);
        set_option(Opt::Sound, 16);
        set_option(Opt::Notes, 3);
        set_option(Opt::ElPos, 4);
        set_option(Opt::ColorR, 3);
        set_option(Opt::Rate, 1);
        set_option(Opt::Ars, 1);
        set_option(Opt::Draw, 99);  // clamped to +16
        frame();
        o = options();
        ok = g_fake_po[0] == 750000000 && g_fake_po[6] == -40000 && g_fake_param[4 + 50] == 16 &&
             g_fake_po[4] == 3 && g_fake_po[5] == 4 && g_fake_po[8] == 3 && g_fake_po[2] == 1 && g_fake_po[3] == 1 &&
             o.hispeed_x10 == 75 && o.draw == 16 && o.sound == 16;
        printf("%s options write (raw hs %d draw %d sound %d)\n", ok ? "PASS" : "FAIL", g_fake_po[0], g_fake_po[6],
               g_fake_param[4 + 50]);
        set_option(Opt::Draw, -4);
        frame();
        printf("%s draw timing -4 stored as %d (game shows -raw/2500)\n", g_fake_po[6] == 10000 ? "PASS" : "FAIL",
               g_fake_po[6]);
    }
    // ARS availability follows the game's mode check
    {
        g_fake_mode = 0;  // light start
        frame();
        bool a0 = options().ars_available;
        g_fake_mode = 2;
        frame();
        bool a2 = options().ars_available;
        printf("%s ARS hidden in light start (mode 0: %d, mode 2: %d)\n", (!a0 && a2) ? "PASS" : "FAIL", a0, a2);
    }
    // in-song adjustment
    {
        *(double*)(g_play_speed.data() + PLAY_SPEED) = 2.5;
        hk_play_update(g_play_scene.data(), nullptr);
        GameOptions o = options();
        bool ok = o.in_play && o.hispeed_x10 == 25 && g_play_updates == 1;
        printf("%s play: live speed read (x%.1f, in_play %d)\n", ok ? "PASS" : "FAIL", o.hispeed_x10 / 10.0, o.in_play);
        set_option(Opt::HiSpeed, 33);
        set_option(Opt::Draw, 3);
        set_option(Opt::Sound, -5);
        set_option(Opt::Notes, 1);  // must be ignored during a song
        int notes_before = g_fake_po[4];
        hk_play_update(g_play_scene.data(), nullptr);
        double live = *(double*)(g_play_speed.data() + PLAY_SPEED);
        ok = live == 3.3 && g_fake_po[0] == 330000000 && g_drawn_raw == -7500 && g_fake_po[6] == -7500 &&
             *(int*)(g_play_state.data() + PLAY_DRAW_SHOWN) == 3 && g_fake_param[4 + 50] == -5 &&
             *(int*)(g_play_state.data() + PLAY_SOUND_SHOWN) == -5 && g_fake_po[4] == notes_before;
        printf("%s play: speed %.1f, draw raw %d (shown %d), sound %d (shown %d), mirror untouched\n",
               ok ? "PASS" : "FAIL", live, g_drawn_raw, *(int*)(g_play_state.data() + PLAY_DRAW_SHOWN),
               g_fake_param[4 + 50], *(int*)(g_play_state.data() + PLAY_SOUND_SHOWN));
        g_play_seen = 0;  // back to track select
    }
    // Difficulty change from the panel (cursor on song 5: NOV ADV EXH GRV, no MXM)
    {
        auto run = [](int slot) {
            request_difficulty(slot);
            for (int i = 0; i < 30; i++) { frame(); Sleep(2); }
        };
        int c5 = 0;
        for (int i = 0; i < fake_n(); i++)
            if (*(int*)(g_panels.data() + i * PANEL_SIZE) == 0 &&
                *(int*)(g_panels.data() + i * PANEL_SIZE + PANEL_MUSIC_ID) == 5) c5 = i;
        *(int*)(g_fake_list.data() + LIST_CURSOR) = c5;  // song 5
        frame();
        run(0);
        bool ok0 = g_key[0] == 5 && g_key[1] == 0 && current_difficulty() == 0;
        run(3);
        bool ok3 = g_key[1] == 3;
        int changes = g_diff_changes;
        run(4);  // no MXM chart: must give up, not loop
        bool ok4 = g_key[1] == 3 && g_diff_changes == changes;
        printf("%s difficulty from the panel (NOV %d, GRV %d, missing MXM ignored %d)\n",
               (ok0 && ok3 && ok4) ? "PASS" : "FAIL", ok0, ok3, ok4);
        g_user_knob = 0;
        int c = fake_cursor();
        request_difficulty(1);
        g_user_knob = 1; frame(); g_user_knob = 0;  // user turns the wheel: request dropped
        for (int i = 0; i < 10; i++) frame();
        printf("%s difficulty request dropped when the user moves (cursor %d -> %d, chart %d)\n",
               g_key[1] != 1 ? "PASS" : "FAIL", c, fake_cursor(), g_key[1]);
        *(int*)(g_fake_list.data() + LIST_CURSOR) = c5;  // stay on song 5 (BPM 143)
        frame();
        // direct chart change: the steps between are the game's ChangeDifficulty in the same
        // frame, the last one is the game's own knob tick (SE, info, preview once)
        static int silent = 0;
        static void* seen_list = nullptr;
        struct F {
            static uint8_t cd(void* list, int delta) {
                silent++; seen_list = list;
                int before = g_diff_changes;
                fake_change_difficulty(delta);
                g_diff_changes = before;  // count only the game's ticks there
                return 1;
            }
        };
        request_difficulty(3);  // start on GRV (the cursor round trip above reset the chart)
        for (int i = 0; i < 30; i++) { frame(); Sleep(2); }
        change_diff = &F::cd;
        int ticks = g_diff_changes;
        request_difficulty(0);
        frame();
        bool d0 = g_key[1] == 0 && silent == 2 && g_diff_changes == ticks + 1 && seen_list == g_fake_list.data();
        for (int i = 0; i < 5; i++) frame();
        d0 = d0 && g_key[1] == 0 && silent == 2 && g_diff_changes == ticks + 1;
        printf("%s direct chart change: GRV -> NOV in one frame (2 direct steps + 1 game tick: %d)\n",
               d0 ? "PASS" : "FAIL", d0);
        request_difficulty(1);
        frame();
        bool d1 = g_key[1] == 1 && silent == 2 && g_diff_changes == ticks + 2;
        request_difficulty(3);
        frame();
        bool d3 = g_key[1] == 3 && silent == 3 && g_diff_changes == ticks + 3;
        printf("%s direct chart change: next chart only the game tick (%d), ADV -> GRV in one frame (%d)\n",
               (d1 && d3) ? "PASS" : "FAIL", d1, d3);
        change_diff = nullptr;
    }
    // Option window open (FX-L + FX-R): the browse handler doesn't run, ours still syncs
    {
        g_last_seen = 0;
        *(int*)(g_fake_scene.data() + SCENE_OPT_STATE) = 1;
        *(int*)(g_fake_optpanel.data() + OPT_PANEL_ITEM) = 6;  // timing page on screen
        hk_optwin(nullptr, nullptr, nullptr, g_fake_scene.data());
        bool valid = in_music_select() && options().valid;
        set_option(Opt::HiSpeed, 40);
        set_option(Opt::Draw, 5);
        hk_optwin(nullptr, nullptr, nullptr, g_fake_scene.data());
        bool ok = valid && g_fake_po[0] == 400000000 && g_fake_po[6] == -12500 && g_refresh_calls == 1 &&
                  g_refresh_item == 6;
        g_fake_po[6] = -2500;  // the player turns draw timing to +1 in the game's window
        hk_optwin(nullptr, nullptr, nullptr, g_fake_scene.data());
        ok = ok && options().draw == 1 && g_refresh_calls == 1;  // no redraw when nothing came from us
        printf("%s option window: panel -> game (hs %d, draw %d, redraw item %d) and game -> panel (draw %+d)\n",
               ok ? "PASS" : "FAIL", g_fake_po[0], g_fake_po[6], g_refresh_item, options().draw);
        // BPM-fixed speed: +4 follows the new hi-speed (song 5: BPM 143)
        g_fake_po[1] = 1000;
        set_option(Opt::HiSpeed, 20);
        hk_optwin(nullptr, nullptr, nullptr, g_fake_scene.data());
        printf("%s fixed-BPM speed kept in step (%d, want 286)\n", g_fake_po[1] == 286 ? "PASS" : "FAIL", g_fake_po[1]);
        g_fake_po[1] = 0;
        *(int*)(g_fake_scene.data() + SCENE_OPT_STATE) = 0;
        g_optwin_seen = 0;
        frame();
    }
    // Speed anchor (SET): fix to BPM x hi-speed, hi-speed then follows it; SET again releases
    {
        g_fake_po[0] = 250000000;  // x2.5
        g_fake_po[1] = 0;
        set_option(Opt::Anchor, 1);
        frame();
        bool set = g_fake_po[1] == 357 && options().anchor == 357 && options().hispeed_x10 == 25;
        set_option(Opt::Anchor, 0);
        frame();
        printf("%s speed anchor set (%s, 143 x 2.5 = 357) and released (%d)\n", set && g_fake_po[1] == 0 ? "PASS" : "FAIL",
               set ? "ok" : "wrong", g_fake_po[1]);
    }
    // Judgement counts during a song
    {
        uint8_t* j = g_play_speed.data();
        *(int*)(j + J_CRITICAL) = 0; *(int*)(j + J_NEAR) = 0; *(int*)(j + J_ERROR) = 0;
        hk_play_update(g_play_scene.data(), nullptr);  // new song: counts start at 0
        *(int*)(j + J_CRITICAL) = 120;
        *(int*)(j + J_ERROR) = 2;
        *(int*)(j + J_CHAIN) = 37;
        *(int*)(j + J_MAX_CHAIN) = 80;
        *(int*)(j + J_SCORE) = 9876543;
        hk_judge_near(j, -4, 1);  // early
        hk_judge_near(j, -6, 2);  // early
        hk_judge_near(j, 5, 3);   // late
        hk_play_update(g_play_scene.data(), nullptr);
        PlayStats st = play_stats();
        bool ok = st.valid && st.critical == 120 && st.nears == 3 && st.early == 2 && st.late == 1 && st.errors == 2 &&
                  st.chain == 37 && st.max_chain == 80 && st.score == 9876543;
        printf("%s play stats (C %d N %d [E %d L %d] E %d chain %d/%d score %d)\n", ok ? "PASS" : "FAIL",
               st.critical, st.nears, st.early, st.late, st.errors, st.chain, st.max_chain, st.score);
        g_play_seen = 0;
        printf("%s stats hidden off a song (%d)\n", !play_stats().valid ? "PASS" : "FAIL", play_stats().valid);
        frame();
    }
    // A failed jump must not leave the cursor moved by the fake tick.
    int before = fake_cursor();
    run_until_done("cursor unchanged after not-found", 12, JumpResult::NotFound);
    printf("%s fake tick didn't move the cursor (%d -> %d)\n",
           fake_cursor() == before ? "PASS" : "FAIL", before, fake_cursor());
    // Real knob turns still work when nothing is pending.
    g_user_knob = 1; frame(); g_user_knob = 0; frame();
    printf("%s real knob turn moves the cursor (%d -> %d)\n",
           fake_cursor() == before + 1 ? "PASS" : "FAIL", before, fake_cursor());
    lock_tests();
#include "vw_timing_tests.inc"
    return 0;
}
