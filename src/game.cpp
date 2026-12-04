#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
#include "game.h"
#include "log.h"
#include "search.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <map>
#include <mutex>

// 64-bit builds of the DLL support VIVID WAVE, 32-bit builds HEAVENLY HAVEN.
#if defined(_M_IX86) || defined(__i386__)
#define SDVX_HH 1
#define GSTD __stdcall
#define GFAST __fastcall
#else
#define SDVX_HH 0
#define GSTD
#define GFAST
#endif

namespace game {

#if !SDVX_HH
// ---------------------------------------------------------------------------
// VIVID WAVE (KFC-2020122200, 64-bit, soundvoltex.dll 2020-12-17). RVAs; see the project
// doc claude/sdvx-legacy-subscreen.md for where each one comes from.
// ---------------------------------------------------------------------------
static const uint32_t kTimeDateStamp = 0x5FDADBEA;
static const uint32_t kSizeOfImage = 0x1030000;

static const uint32_t RVA_CALL_MOVECURSOR = 0x5541a7;  // scene knob path: call MoveCursor
static const uint32_t RVA_MOVECURSOR = 0x433850;       // CMusicList::MoveCursor
static const uint32_t RVA_CALL_STARTPRESSED = 0x55344b;  // scene: call IsStartPressed
static const uint32_t RVA_STARTPRESSED = 0x40d800;
static const uint32_t RVA_CALL_KNOB = 0x553301;  // scene: r12d = KnobDelta(1, 0, accel)
static const uint32_t RVA_KNOB = 0x40d970;
static const uint32_t RVA_CALL_KNOB_L = 0x5532f1;  // scene: [rbp+0x50] = KnobDelta(0, 1, 0), the
                                                   // left knob = difficulty change
static const uint32_t RVA_SCENE_NO_DIFF = 0x54e2c0;  // scene predicate: left knob can't change chart
static const uint32_t RVA_CALL_OPTWIN = 0x54fc93;  // option-window handler (FX-L+FX-R), every frame
static const uint32_t RVA_OPTWIN_CHECK = 0x559340;  // the function called there (no arguments)
static const uint32_t RVA_OPT_REFRESH = 0x416460;   // (panel, item, 3): redraw one option-window item
static const size_t SCENE_OPT_STATE = 0x108;  // 1 = option window open and taking input
static const size_t SCENE_OPT_PANEL = 0x190;  // option window object; +0x60 = item on screen
static const size_t OPT_PANEL_ITEM = 0x60;
static const uint32_t RVA_JUDGE_NEAR = 0x5268e0;  // (judge, timing, lane): counts a NEAR
static const uint32_t RVA_CALL_NEAR_CHIP = 0x52076c, RVA_CALL_NEAR_LONG = 0x521163;
// judge/score object (cSGame2 + 8)
static const size_t J_SCORE = 0x60, J_CHAIN = 0x70, J_MAX_CHAIN = 0x74, J_CRITICAL = 0x78,
                    J_NEAR = 0x7c, J_ERROR = 0x80;
static const uint32_t RVA_SCENE_MODE_F = 0x54e440;   // scene predicates (pure reads of
static const uint32_t RVA_SCENE_MODE_11 = 0x54e3f0;  // the wheel's folder type) that send
static const uint32_t RVA_SCENE_MODE_12 = 0x54e3a0;  // the knob to other menus
static const uint32_t RVA_GET_MUSICDB = 0x4c2610;  // GetMusicInfoGameData()
static const uint32_t RVA_GET_PLAYER_SETTING = 0x5e5020;  // int* -> option struct
static const uint32_t RVA_GET_PARAM_DATA = 0x4c2630;      // profile params
static const uint32_t RVA_PARAM_FIND = 0x4d0f00;          // (data, type, id) -> param*
static const uint32_t RVA_PARAM_GET = 0x4d0f10;           // (param, index) -> int
static const uint32_t RVA_PARAM_SET = 0x4d0f20;           // (param, index, value)
static const uint32_t RVA_PLAY_VTABLE = 0x7011d0;  // cSGame2 (song play scene)
static const int PLAY_UPDATE_SLOT = 2;             // -> 0x52ead0, runs every frame in play
static const uint32_t RVA_PLAY_UPDATE = 0x52ead0;
static const uint32_t RVA_SET_DRAW_OFFSET = 0x525880;  // (raw) applies draw timing live
static const uint32_t RVA_ARS_ALLOWED = 0x5dd910;      // (mode) -> bool
static const uint32_t RVA_PLAY_MODE = 0x5dd940;        // current mode (light start = 0)
// cSGame2 fields
static const size_t PLAY_SPEED_OBJ = 0x08;   // -> +0x1e8 double: live hi-speed
static const size_t PLAY_SPEED = 0x1e8;
static const size_t PLAY_STATE_OBJ = 0x10;   // -> +0x954 draw / +0x98c sound shown on screen
static const size_t PLAY_DRAW_SHOWN = 0x954, PLAY_SOUND_SHOWN = 0x98c;
static const uint32_t RVA_LIST_STATE_IDLE = 0x431e50;
static const uint32_t RVA_GET_CURRENT_KEY = 0x433560;  // const SelectKey* (CMusicList*), pure read

static const uint8_t kMoveCursorPrologue[] = {0x40, 0x55, 0x57, 0x41, 0x54, 0x48, 0x8b, 0xec};
static const uint8_t kStartPrologue[] = {0xb9, 0x03, 0x00, 0x00, 0x00, 0xe9};
static const uint8_t kPlayerSettingBytes[] = {0x48, 0x83, 0xec, 0x28, 0xe8};
static const uint8_t kParamDataBytes[] = {0x48, 0x8b, 0x05, 0xf9, 0x42, 0x3c, 0x00, 0xc3};
static const uint8_t kParamFindBytes[] = {0xe9, 0xab, 0xf1, 0xff, 0xff};
static const uint8_t kParamGetBytes[] = {0xe9, 0xdb, 0xf3, 0xff, 0xff};
static const uint8_t kParamSetBytes[] = {0x48, 0x83, 0xec, 0x28, 0x45, 0x8b, 0xd8};
static const uint8_t kSetDrawBytes[] = {0xf2, 0x0f, 0x10, 0x05, 0xa0, 0x11, 0x36, 0x00};
static const uint8_t kArsAllowedBytes[] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x17, 0x01, 0x00};
static const uint8_t kPlayModeBytes[] = {0x8b, 0x05, 0x92, 0x94, 0x2a, 0x00, 0xc3};
static const uint8_t kPlayUpdateBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55, 0x56, 0x57};
static const uint8_t kKnobPrologue[] = {0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20};
static const uint8_t kCurKeyPrologue[] = {0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0xd1};
static const uint8_t kPredPrologue[] = {0x48, 0x83, 0xec, 0x28};
static const uint8_t kOptwinCheckBytes[] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x87, 0xb2, 0x07, 0x00};
static const uint8_t kOptRefreshBytes[] = {0x48, 0x8b, 0xc4, 0x55, 0x56, 0x57, 0x41, 0x54};
static const uint8_t kJudgeNearBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20};
static const uint8_t kNoDiffBytes[] = {0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0xd1};
static const uint8_t kGetDbBytes[] = {0x48, 0x8b, 0x05, 0x71, 0x42, 0x3c, 0x00, 0xc3};

// CMusicSelectScene
static const size_t SCENE_LIST = 0x168;
// CMusicList
static const size_t LIST_STATE_FN = 0x20;
static const size_t LIST_VEC_BEGIN = 0x2f0;
static const size_t LIST_VEC_END = 0x2f8;
static const size_t LIST_CURSOR = 0x308;
// PanelParameter
static const size_t PANEL_SIZE = 0xE0;
static const size_t PANEL_KIND = 0x00;  // 0 = song, 1 = folder
static const size_t PANEL_LABEL = 0x30;  // std::string (buf/ptr +0, size +0x10, cap +0x18)
static const size_t PANEL_MUSIC_ID = 0xC0;
static const size_t PANEL_DIFF = 0xC4;
// CMusicInfoGameData / MusicEntry
static const size_t DB_TABLE_BASE = 0x08;
static const size_t DB_TABLE_OVERRIDE = 0x30;
static const size_t ENTRY_SIZE = 0xFF8;
// Player option struct (CPlayerSettingGameData + 8), all ints in memory.
static const size_t PO_HISPEED = 0x00;   // x * 1e8, 0 = x1.0
static const size_t PO_LANESPEED = 0x04;  // BPM x hi-speed when the speed is fixed, else 0
static const size_t PO_RATE = 0x08;      // gauge_option
static const size_t PO_ARS = 0x0c;
static const size_t PO_NOTES = 0x10;     // bit 1 mirror, value 2/3 random
static const size_t PO_EL_POS = 0x14;
static const size_t PO_DRAW = 0x18;      // -2500 per displayed step, clamp +-40000
static const size_t PO_COLOR_L = 0x1c, PO_COLOR_R = 0x20;
static const int PARAM_TYPE = 2, PARAM_ID = 1, PARAM_SOUND_TIMING = 50;  // GetParam(1, 50)

static const size_t E_ID = 0x00, E_VERSION = 0x04, E_INF_VER = 0x08, E_LEVELS = 0x3c,
                    E_ASCII = 0x94, E_TITLE = 0xd4, E_ARTIST = 0x2d4, E_TITLE_YOMI = 0x3d4,
                    E_ARTIST_YOMI = 0x4d4, E_ILLUSTRATOR = 0x5d4, E_EFFECTOR = 0xad4,
                    E_BPM_MIN = 0x1c, E_BPM_MAX = 0x20;  // x100
// version, inf_ver and levels are stored as (xml value - 1), -1 when missing.

static const size_t E_ASCII_SZ = 0x40, E_TITLE_SZ = 0x100, E_ARTIST_SZ = 0x100, E_TITLE_YOMI_SZ = 0x100,
                    E_ARTIST_YOMI_SZ = 0x100, E_ILLUSTRATOR_SZ = 0x100, E_EFFECTOR_SZ = 0x100;
static const int DRAW_RANGE = 16;  // +-16 steps of 2500
static const bool kHasFolders = true;
static const char* kBuildName = "VIVID WAVE (KFC-2020122200)";
#else
// HEAVENLY HAVEN (KFC-2019020600, 32-bit, soundvoltex.dll 2019-02-01). RVAs. Most game
// functions here use register arguments (LTCG), so they are called through small
// machine-code thunks built at install time (see "Thunks" below).
static const uint32_t kTimeDateStamp = 0x5C541C96;
static const uint32_t kSizeOfImage = 0x88B9000;

static const uint32_t RVA_CALL_MOVECURSOR = 0x15c4ca;  // browse handler 0x15bff0: call MoveCursor
static const uint32_t RVA_MOVECURSOR = 0xa4050;        // __stdcall (list, delta, skip, force)
static const uint32_t RVA_CALL_KNOB = 0x15c0e0;        // edi = KnobDelta(1, 0, 1); scene in ebp
static const uint32_t RVA_CALL_KNOB_L = 0x15c0d0;      // esi = KnobDelta(0, 1, 0): difficulty
static const uint32_t RVA_KNOB = 0x46d00;              // cdecl (knob, arg2, accel)
static const uint32_t RVA_CALL_OPTWIN = 0x15d970;      // option window handler 0x15d890: KnobDelta(3, 1, 0)
static const uint32_t RVA_SCENE_MODE_A = 0x15eec0;     // scene predicates, scene in eax:
static const uint32_t RVA_SCENE_MODE_B = 0x15ef00;     // the knob goes to the BLASTER GATE /
static const uint32_t RVA_SCENE_MODE_C = 0x15ef40;     // other lists when one is true
static const uint32_t RVA_GET_MUSICDB = 0x1b2360;      // cdecl () -> CMusicInfoGameData*
static const uint32_t RVA_GET_PLAYER_SETTING = 0x17f0e0;  // cdecl () -> int* option struct
static const uint32_t RVA_PLAY_VTABLE = 0x3079fc;      // cSGame2
static const int PLAY_UPDATE_SLOT = 2;                 // -> 0x1285d0, __thiscall (scene)
static const uint32_t RVA_PLAY_UPDATE = 0x1285d0;
static const uint32_t RVA_SET_DRAW_OFFSET = 0x121630;  // cdecl (raw), clamps +-20000
static const uint32_t RVA_ARS_ALLOWED = 0x17a460;      // (mode in esi) -> al
static const uint32_t RVA_PLAY_MODE = 0x17ab80;        // () -> eax
static const uint32_t RVA_JUDGE_NEAR = 0x1216f0;       // (judge in ecx, timing in eax, lane in edi)
static const uint32_t RVA_CALL_NEAR_CHIP = 0x11b351, RVA_CALL_NEAR_LONG = 0x11bbc9;
static const uint32_t RVA_LIST_STATE_IDLE = 0xa4a60;

static const uint8_t kMoveCursorPrologue[] = {0x8b, 0x54, 0x24, 0x08, 0x83, 0xec, 0x0c, 0x53};
static const uint8_t kKnobPrologue[] = {0x8b, 0x44, 0x24, 0x04, 0x83, 0xe8, 0x00, 0x74, 0x34};
static const uint8_t kPredABPrologue[] = {0x56, 0x8b, 0xb0, 0xe4, 0x00, 0x00, 0x00};
static const uint8_t kPredCPrologue[] = {0x8b, 0x80, 0xe4, 0x00, 0x00, 0x00};
static const uint8_t kGetDbBytes[] = {0xa1, 0x24, 0xd4, 0x1c, 0x18, 0xc3};  // + relocation: checked loosely
static const uint8_t kPlayerSettingBytes[] = {0xe8, 0xfb, 0x33, 0x03, 0x00, 0x83, 0xc0, 0x04, 0xc3};
static const uint8_t kPlayUpdateBytes[] = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x20, 0x53};
static const uint8_t kSetDrawBytes[] = {0x8b, 0x44, 0x24, 0x04, 0x3d, 0x20, 0x4e, 0x00, 0x00};
static const uint8_t kArsAllowedBytes[] = {0x53, 0x83, 0xfe, 0x04, 0x74, 0x09};
static const uint8_t kPlayModeBytes[] = {0xe8, 0xab, 0xfe, 0xff, 0xff, 0x83, 0xf8, 0x07};
static const uint8_t kJudgeNearBytes[] = {0x80, 0xb9, 0x20, 0x02, 0x00, 0x00, 0x00, 0x75};

// The scene / CMusicList: no folders on HH's wheel; it is a flat list of SelectKeys.
static const size_t SCENE_LIST = 0xd8;
static const size_t LIST_STATE_FN = 0x18;
static const size_t LIST_VEC_BEGIN = 0xa4;
static const size_t LIST_VEC_END = 0xa8;
static const size_t LIST_CURSOR = 0xc8;
static const size_t LIST_CUR_KEY = 0x8c;  // SelectKey {id, diff} of the song under the cursor
static const size_t PANEL_SIZE = 8;
static const size_t PANEL_MUSIC_ID = 0;
static const size_t PANEL_DIFF = 4;

// CMusicInfoGameData: entries array +4 (count +0x1808), id -> index [0x600] at +8;
// an override array at +0x1810 with its own index at +0x1814 (used when != -1).
static const size_t DB_ENTRIES = 0x04, DB_COUNT = 0x1808, DB_OVR_ENTRIES = 0x1810, DB_OVR_INDEX = 0x1814;
static const int DB_MAX_ID = 0x600;
static const size_t ENTRY_SIZE = 0x618;

static const size_t PO_HISPEED = 0x00;   // x * 1e8
static const size_t PO_LANESPEED = 0x04; // speed anchor (BPM x hi-speed), 0 = off
static const size_t PO_RATE = 0x08;
static const size_t PO_ARS = 0x0c;
static const size_t PO_NOTES = 0x10;
static const size_t PO_EL_POS = 0x14;
static const size_t PO_DRAW = 0x18;      // -2500 per displayed step, clamp +-20000
static const size_t PO_COLOR_L = 0x1c, PO_COLOR_R = 0x20;

// cSGame2: +4 = judge object (live hi-speed double at +0x1b0, counts); +8 -> +0x7d0 draw
// timing shown on screen (in steps).
static const size_t PLAY_SPEED_OBJ = 0x04;
static const size_t PLAY_SPEED = 0x1b0;
static const size_t PLAY_STATE_OBJ = 0x08;
static const size_t PLAY_DRAW_SHOWN = 0x7d0;
static const size_t J_SCORE = 0x40, J_CHAIN = 0x4c, J_MAX_CHAIN = 0x50, J_CRITICAL = 0x54,
                    J_NEAR = 0x58, J_ERROR = 0x5c;

static const size_t E_ID = 0x00, E_VERSION = 0x04, E_INF_VER = 0x08, E_LEVELS = 0x3c,
                    E_ASCII = 0x94, E_TITLE = 0xd4, E_TITLE_YOMI = 0x1b4, E_ARTIST = 0x154,
                    E_ARTIST_YOMI = 0x1f4, E_ILLUSTRATOR = 0x234, E_EFFECTOR = 0x4b4,
                    E_BPM_MIN = 0x1c, E_BPM_MAX = 0x20;
// (parser 0x1bff40: title_name 0xd4 [0x40], title_yomigana 0x1b4 [0x40], artist_name 0x154 [0x60],
// artist_yomigana 0x1f4 [0x40])
static const size_t E_ASCII_SZ = 0x40, E_TITLE_SZ = 0x40, E_ARTIST_SZ = 0x60, E_TITLE_YOMI_SZ = 0x40,
                    E_ARTIST_YOMI_SZ = 0x40, E_ILLUSTRATOR_SZ = 0x80, E_EFFECTOR_SZ = 0x40;
static const int DRAW_RANGE = 8;
static const bool kHasFolders = false;
static const char* kBuildName = "HEAVENLY HAVEN (KFC-2019020600)";
#endif

using MoveCursorFn = uint8_t(GSTD*)(void* list, int delta, uint32_t skip, uint32_t force);
using StartFn = uint8_t (*)();
using GetDbFn = uint8_t* (*)();
using KnobFn = int (*)(int knob, int arg2, uint32_t accel);
using ScenePredFn = uint8_t (*)(void* scene);
using CurKeyFn = const int* (*)(void* list);
using PlayerSettingFn = int* (*)();
using ParamDataFn = void* (*)();
using ParamFindFn = void* (*)(void* data, int type, int id);
using ParamGetFn = int (*)(void* param, int index);
using ParamSetFn = void (*)(void* param, int index, int value);
using PlayUpdateFn = int(GFAST*)(void* scene, void* unused_edx);
using SetDrawFn = void (*)(int raw);
using ArsAllowedFn = uint8_t (*)(int mode);
using PlayModeFn = int (*)();
using OptwinCheckFn = uint8_t (*)();
using OptRefreshFn = void (*)(void* panel, int item, int mode);
using JudgeNearFn = void (*)(void* judge, int timing, int lane);

static uintptr_t g_base = 0;
static MoveCursorFn o_move = nullptr;
#if !SDVX_HH
static StartFn o_start = nullptr;
#endif
static GetDbFn get_db = nullptr;
static KnobFn o_knob = nullptr;
static CurKeyFn get_cur_key = nullptr;
static PlayerSettingFn get_player_setting = nullptr;
#if !SDVX_HH
static ParamDataFn get_param_data = nullptr;
static ParamFindFn param_find = nullptr;
static ParamGetFn param_get = nullptr;
static ParamSetFn param_set = nullptr;
#endif
static PlayUpdateFn o_play_update = nullptr;
static SetDrawFn set_draw_offset = nullptr;
static ArsAllowedFn ars_allowed = nullptr;
static PlayModeFn play_mode = nullptr;
static std::atomic<ULONGLONG> g_play_seen{0};
static ScenePredFn scene_mode_f = nullptr, scene_mode_11 = nullptr, scene_mode_12 = nullptr;
static ScenePredFn scene_no_diff = nullptr;
#if !SDVX_HH
static OptwinCheckFn o_optwin_check = nullptr;
static OptRefreshFn opt_refresh = nullptr;
static JudgeNearFn o_judge_near = nullptr;
#endif
static std::atomic<ULONGLONG> g_optwin_seen{0};

// ---------------------------------------------------------------------------
// Song database
// ---------------------------------------------------------------------------
struct RawSong {
    int id;
    char ascii[0x40];
    char title[0x100];
    char artist[0x100];
    char title_yomi[0x100];
    char artist_yomi[0x100];
    int version;
    int inf_ver;
    int bpm_min, bpm_max;
    int levels[5];
    char illustrator[5][0x100];
    char effector[5][0x100];
};

static std::mutex g_db_mutex;
static std::vector<RawSong> g_raw;
static std::atomic<bool> g_raw_ready{false};
static std::vector<Song> g_songs;
static std::map<int, int> g_bpm_max;  // game thread only: id -> bpm_max x100
static std::atomic<bool> g_songs_ready{false};

static void copy_field(char* dst, const uint8_t* src, size_t n) {
    memcpy(dst, src, n);
    dst[n - 1] = 0;
}

static RawSong read_entry(const uint8_t* en) {
    RawSong r;
    r.id = *(const int*)(en + E_ID);
    copy_field(r.ascii, en + E_ASCII, E_ASCII_SZ);
    copy_field(r.title, en + E_TITLE, E_TITLE_SZ);
    copy_field(r.artist, en + E_ARTIST, E_ARTIST_SZ);
    copy_field(r.title_yomi, en + E_TITLE_YOMI, E_TITLE_YOMI_SZ);
    copy_field(r.artist_yomi, en + E_ARTIST_YOMI, E_ARTIST_YOMI_SZ);
    r.version = *(const int*)(en + E_VERSION);
    r.inf_ver = *(const int*)(en + E_INF_VER);
    r.bpm_min = *(const int*)(en + E_BPM_MIN);
    r.bpm_max = *(const int*)(en + E_BPM_MAX);
    for (int d = 0; d < 5; d++) {
        r.levels[d] = *(const int*)(en + E_LEVELS + 4 * d);
        copy_field(r.illustrator[d], en + E_ILLUSTRATOR + E_ILLUSTRATOR_SZ * d, E_ILLUSTRATOR_SZ);
        copy_field(r.effector[d], en + E_EFFECTOR + E_EFFECTOR_SZ * d, E_EFFECTOR_SZ);
    }
    return r;
}

#if !SDVX_HH
static bool read_table(const uint8_t* db, size_t off, std::map<int, RawSong>& out) {
    const uint8_t* b = *(const uint8_t* const*)(db + off);
    const uint8_t* e = *(const uint8_t* const*)(db + off + 8);
    if (!b || !e || e < b) return b == e;
    size_t bytes = (size_t)(e - b);
    if (bytes % ENTRY_SIZE) return false;
    size_t n = bytes / ENTRY_SIZE;
    if (n > 20000) return false;
    for (size_t i = 0; i < n; i++) {
        RawSong r = read_entry(b + i * ENTRY_SIZE);
        if (r.id <= 0) continue;
        out[r.id] = r;  // the override table is read second and wins
    }
    return true;
}

static bool read_db(const uint8_t* db, std::map<int, RawSong>& out) {
    return read_table(db, DB_TABLE_BASE, out) && read_table(db, DB_TABLE_OVERRIDE, out);
}
#else
// Like the game's GetByIndex (0x1c1040): an entry is replaced by the override array's
// entry for the same id when that index isn't -1.
static bool read_db(const uint8_t* db, std::map<int, RawSong>& out) {
    const uint8_t* entries = *(const uint8_t* const*)(db + DB_ENTRIES);
    int n = *(const int*)(db + DB_COUNT);
    if (!entries || n <= 0 || n > 20000) return n == 0;
    const uint8_t* ovr = *(const uint8_t* const*)(db + DB_OVR_ENTRIES);
    const int* ovr_index = (const int*)(db + DB_OVR_INDEX);
    for (int i = 0; i < n; i++) {
        const uint8_t* en = entries + (size_t)i * ENTRY_SIZE;
        int id = *(const int*)(en + E_ID);
        if (ovr && id >= 0 && id < DB_MAX_ID && ovr_index[id] != -1) en = ovr + (size_t)ovr_index[id] * ENTRY_SIZE;
        RawSong r = read_entry(en);
        if (r.id <= 0) continue;
        out[r.id] = r;
    }
    return true;
}
#endif

// Game thread, from the MoveCursor hook (the DB is loaded by then).
static void copy_db_once() {
    if (g_raw_ready.load()) return;
    uint8_t* db = get_db();
    if (!db) return;
    std::map<int, RawSong> m;
    if (!read_db(db, m)) {
        logf("music db: unexpected table layout, song list disabled");
        g_raw_ready = true;
        return;
    }
    {
        std::lock_guard<std::mutex> lk(g_db_mutex);
        g_raw.clear();
        for (auto& kv : m) g_raw.push_back(kv.second);
    }
    for (auto& kv : m) g_bpm_max[kv.first] = kv.second.bpm_max;
    logf("music db: copied %zu songs", m.size());
    g_raw_ready = true;
}

// Some kanji in SDVX's music_db stand in for accented letters / symbols.
// Users can add or fix pairs in sdvx_legacy_subscreen_chars.txt ("驩=Ø", one per line, UTF-8).
static std::map<wchar_t, std::wstring> char_table() {
    std::map<wchar_t, std::wstring> t = {
        {L'驩', L"Ø"}, {L'齲', L"♥"}, {L'齶', L"♡"}, {L'騫', L"á"}, {L'曦', L"à"},
        {L'頽', L"ä"}, {L'罇', L"ê"}, {L'齷', L"é"}, {L'彜', L"ū"}, {L'雋', L"Ǜ"},
        {L'鬻', L"♃"}, {L'鬥', L"Ã"}, {L'鬆', L"Ý"}, {L'瞿', L"Ω"}, {L'龕', L"€"},
        {L'黻', L"*"}, {L'躔', L"★"}, {L'疉', L"Ö"}, {L'鑒', L"₩"}, {L'盥', L"⚙"},
        {L'煢', L"ø"}, {L'闃', L"Ā"}, {L'蔕', L"ũ"}, {L'饌', L"²"}, {L'鑈', L"♦"},
    };
    std::wstring chars_path = module_dir() + L"sdvx_legacy_subscreen_chars.txt";
    FILE* f = _wfopen(chars_path.c_str(), L"rb");
    if (!f) return t;
    std::string all;
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, got);
    fclose(f);
    size_t pos = 0;
    while (pos < all.size()) {
        size_t nl = all.find('\n', pos);
        std::string line = all.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? all.size() : nl + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        int n = MultiByteToWideChar(CP_UTF8, 0, line.c_str(), (int)line.size(), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, line.c_str(), (int)line.size(), &w[0], n);
        if (!w.empty() && w[0] == 0xFEFF) w.erase(0, 1);
        size_t eq = w.find(L'=');
        if (eq == 1 && w.size() > 2) t[w[0]] = w.substr(2);
    }
    return t;
}

static std::wstring sjis(const char* s, const std::map<wchar_t, std::wstring>& tbl) {
    int n = MultiByteToWideChar(932, 0, s, -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring w(n - 1, L'\0');
    MultiByteToWideChar(932, 0, s, -1, &w[0], n);
    std::wstring out;
    for (wchar_t c : w) {
        auto it = tbl.find(c);
        if (it != tbl.end()) out += it->second;
        else out.push_back(c);
    }
    return out;
}

// UI thread: turn the raw copy into display + search strings (once).
bool songs_ready() {
    if (g_songs_ready.load()) return true;
    if (!g_raw_ready.load()) return false;
    std::vector<RawSong> raw;
    {
        std::lock_guard<std::mutex> lk(g_db_mutex);
        raw = g_raw;
    }
    auto tbl = char_table();
    std::vector<Song> songs;
    songs.reserve(raw.size());
    for (const auto& r : raw) {
        Song s;
        s.id = r.id;
        s.title = sjis(r.title, tbl);
        s.artist = sjis(r.artist, tbl);
        s.title_yomi = sjis(r.title_yomi, tbl);
        s.artist_yomi = sjis(r.artist_yomi, tbl);
        s.ascii = sjis(r.ascii, tbl);
        s.version = r.version >= 0 ? r.version + 1 : 0;
        s.inf_ver = r.inf_ver >= 0 ? r.inf_ver + 1 : 0;
        s.bpm_min = r.bpm_min > 0 ? r.bpm_min / 100.0f : 0;
        s.bpm_max = r.bpm_max > 0 ? r.bpm_max / 100.0f : 0;
        for (int d = 0; d < 5; d++) {
            s.level[d] = (r.levels[d] >= 0 && r.levels[d] < 50) ? r.levels[d] + 1 : 0;
            s.illustrator[d] = sjis(r.illustrator[d], tbl);
            s.effector[d] = sjis(r.effector[d], tbl);
        }
        s.n_title = search::normalize(s.title);
        s.n_artist = search::normalize(s.artist + L" " + s.artist_yomi);
        s.n_yomi = search::normalize(s.title_yomi);
        s.n_ascii = search::normalize(s.ascii);
        songs.push_back(std::move(s));
    }
    {
        std::lock_guard<std::mutex> lk(g_db_mutex);
        g_songs = std::move(songs);
    }
    g_songs_ready = true;
    logf("song list ready (%zu songs)", g_songs.size());
    return true;
}

std::vector<Song> songs_copy() {
    std::lock_guard<std::mutex> lk(g_db_mutex);
    return g_songs;
}

// ---------------------------------------------------------------------------
// Panel list helpers (game thread only)
// ---------------------------------------------------------------------------
struct ListView {
    uint8_t* list = nullptr;
    uint8_t* b = nullptr;
    int n = 0;
    int cur = -1;
};

static bool view_list(void* list, ListView& v) {
    uint8_t* l = (uint8_t*)list;
    uint8_t* b = *(uint8_t**)(l + LIST_VEC_BEGIN);
    uint8_t* e = *(uint8_t**)(l + LIST_VEC_END);
    if (!b || !e || e < b || ((size_t)(e - b)) % PANEL_SIZE) return false;
    size_t n = (size_t)(e - b) / PANEL_SIZE;
    if (n == 0 || n > 50000) return false;
    v.list = l;
    v.b = b;
    v.n = (int)n;
    v.cur = *(int*)(l + LIST_CURSOR);
    return true;
}

static uint8_t* panel(const ListView& v, int i) { return v.b + (size_t)i * PANEL_SIZE; }
static int music_id(const uint8_t* p) { return *(const int*)(p + PANEL_MUSIC_ID); }
static int diff(const uint8_t* p) { return *(const int*)(p + PANEL_DIFF); }
#if SDVX_HH
static int kind(const uint8_t*) { return 0; }  // every entry is a song
static bool label_is(const uint8_t*, const char*) { return false; }
#else
static int kind(const uint8_t* p) { return *(const int*)(p + PANEL_KIND); }

static bool label_is(const uint8_t* p, const char* want) {
    const uint8_t* s = p + PANEL_LABEL;
    uint64_t size = *(const uint64_t*)(s + 0x10);
    uint64_t cap = *(const uint64_t*)(s + 0x18);
    if (size != strlen(want) || size > 64) return false;
    const char* data = cap >= 16 ? *(const char* const*)s : (const char*)s;
    return data && memcmp(data, want, size) == 0;
}
#endif

static bool list_idle(const ListView& v) {
    return *(uintptr_t*)(v.list + LIST_STATE_FN) == g_base + RVA_LIST_STATE_IDLE;
}

static int find_song(const ListView& v, int id) {
    int want_diff = -1;
    if (v.cur >= 0 && v.cur < v.n && kind(panel(v, v.cur)) == 0) want_diff = diff(panel(v, v.cur));
    int first = -1;
    for (int i = 0; i < v.n; i++) {
        const uint8_t* p = panel(v, i);
        if (kind(p) != 0 || music_id(p) != id) continue;
        if (want_diff < 0 || diff(p) == want_diff) return i;
        if (first < 0) first = i;
    }
    return first;
}

static int find_all_folder(const ListView& v) {
    for (int i = 0; i < v.n; i++) {
        const uint8_t* p = panel(v, i);
        if (kind(p) == 1 && label_is(p, "ALL")) return i;
    }
    return -1;
}

static bool folder_open(const ListView& v, int i) {
    return i + 1 < v.n && kind(panel(v, i + 1)) == 0;
}

static int shortest_delta(int cur, int target, int n) {
    if (cur < 0) cur = 0;
    int d = target - cur;
    if (d > n / 2) d -= n;
    if (d < -n / 2) d += n;
    return d;
}

// ---------------------------------------------------------------------------
// Jump state machine
// ---------------------------------------------------------------------------
enum class Phase { Idle, Find, PressStart, WaitOpen };

static std::mutex g_jump_mutex;
static Phase g_phase = Phase::Idle;
static int g_target = 0;
static ULONGLONG g_t0 = 0, g_phase_t = 0;
static int g_tries = 0;
static JumpResult g_result = JumpResult::None;
static int g_result_id = 0;

static std::atomic<ULONGLONG> g_last_seen{0};
static std::atomic<void*> g_list{nullptr};
static std::atomic<int> g_cur_id{-1};
static std::atomic<int> g_cur_diff{-1};

static const ULONGLONG kTimeoutMs = 10000;

static void finish(JumpResult r) {
    g_phase = Phase::Idle;
    g_result = r;
    logf("jump %d: %ls", g_target, jump_result_text(r));
}

void request_jump(int id) {
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    g_phase = Phase::Find;
    g_target = id;
    g_t0 = g_phase_t = GetTickCount64();
    g_tries = 0;
    g_result = JumpResult::Pending;
    g_result_id = id;
    logf("jump %d requested", id);
}

JumpResult jump_result(int* id) {
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (g_phase != Phase::Idle && GetTickCount64() - g_t0 > kTimeoutMs) finish(JumpResult::Timeout);
    if (id) *id = g_result_id;
    return g_result;
}

const wchar_t* jump_result_text(JumpResult r) {
    switch (r) {
        case JumpResult::None: return L"";
        case JumpResult::Pending: return L"Moving...";
        case JumpResult::Ok: return L"Selected";
        case JumpResult::NotFound:
            return kHasFolders ? L"Not available (locked or hidden)"
                               : L"Not in the list (locked, or hidden by the sort/filter)";
        case JumpResult::Timeout: return L"Timed out (open the music select screen)";
        case JumpResult::Failed: return L"Could not open the ALL folder";
    }
    return L"";
}

static ULONGLONG select_seen() { return std::max(g_last_seen.load(), g_optwin_seen.load()); }
bool in_music_select() { return GetTickCount64() - select_seen() < 1000; }
static bool in_play();
// On track select: the song under the cursor. During a song: the song that was picked.
int current_music_id() { return (in_music_select() || in_play()) ? g_cur_id.load() : -1; }
int current_difficulty() { return (in_music_select() || in_play()) ? g_cur_diff.load() : -1; }

const wchar_t* diff_label(int slot, int inf_ver) {
    switch (slot) {
        case 0: return L"NOV";
        case 1: return L"ADV";
        case 2: return L"EXH";
        case 4: return L"MXM";
    }
    switch (inf_ver) {
        case 3: return L"GRV";
        case 4: return L"HVN";
        case 5: return L"VVD";
    }
    return L"INF";
}

// Decides what the knob should do this frame while a jump is pending.
// Called with g_jump_mutex held. Returns the delta to use.
static int plan_jump(const ListView& v, int user_delta) {
    ULONGLONG now = GetTickCount64();
    if (now - g_t0 > kTimeoutMs) {
        finish(JumpResult::Timeout);
        return user_delta;
    }
    int si = find_song(v, g_target);
    if (si >= 0) {
        finish(JumpResult::Ok);
        return shortest_delta(v.cur, si, v.n);
    }
    int ai = find_all_folder(v);
    if (ai < 0) {
        finish(JumpResult::NotFound);
        return user_delta;
    }
    if (folder_open(v, ai)) {
        // ALL is open and the song isn't in it.
        finish(JumpResult::NotFound);
        return user_delta;
    }
    if (g_phase == Phase::WaitOpen && now - g_phase_t < 1500) return 0;  // still opening
    if (g_phase == Phase::WaitOpen || (g_phase == Phase::PressStart && v.cur == ai &&
                                       now - g_phase_t > 1000)) {
        if (++g_tries > 3) {
            finish(JumpResult::Failed);
            return user_delta;
        }
        g_phase_t = now;
    }
    if (g_phase != Phase::PressStart) {
        g_phase = Phase::PressStart;
        g_phase_t = now;
    }
    return v.cur == ai ? 0 : shortest_delta(v.cur, ai, v.n);
}

// ---------------------------------------------------------------------------
// Play options
// ---------------------------------------------------------------------------
static std::mutex g_opt_mutex;
static GameOptions g_opts;
static std::vector<std::pair<Opt, int>> g_opt_queue;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

#if !SDVX_HH
static void* sound_param() {
    if (!get_param_data) return nullptr;
    void* data = get_param_data();
    return data ? param_find(data, PARAM_TYPE, PARAM_ID) : nullptr;
}
#endif

static bool in_play() { return GetTickCount64() - g_play_seen.load() < 1000; }

// Game thread, during a song: only speed and timings, through the same paths as the
// game's own in-play adjustment (0x52ead0).
static void apply_option_play(uint8_t* scene, int* po, Opt o, int v) {
    uint8_t* speed_obj = *(uint8_t**)(scene + PLAY_SPEED_OBJ);
    uint8_t* state = *(uint8_t**)(scene + PLAY_STATE_OBJ);
    switch (o) {
        case Opt::HiSpeed: {
            double hs = clampi(v, 5, 80) / 10.0;
            if (speed_obj) *(double*)(speed_obj + PLAY_SPEED) = hs;
            po[PO_HISPEED / 4] = (int)(hs * 100000000.0);
            break;
        }
        case Opt::Draw: {
            int raw = -clampi(v, -DRAW_RANGE, DRAW_RANGE) * 2500;
            set_draw_offset(raw);
            po[PO_DRAW / 4] = raw;
            if (state) *(int*)(state + PLAY_DRAW_SHOWN) = clampi(v, -DRAW_RANGE, DRAW_RANGE);
            break;
        }
#if !SDVX_HH
        case Opt::Sound:
            if (void* p = sound_param()) {
                param_set(p, PARAM_SOUND_TIMING, clampi(v, -16, 16));
                if (state) *(int*)(state + PLAY_SOUND_SHOWN) = clampi(v, -16, 16);
            }
            break;
#endif
        default:
            return;  // not changeable during a song
    }
    logf("play: option %d set to %d", (int)o, v);
}

// Game thread only.
static void apply_option(int* po, Opt o, int v) {
    switch (o) {
        case Opt::HiSpeed: {
            po[PO_HISPEED / 4] = clampi(v, 5, 80) * 10000000;
            // If the speed is fixed to the song's BPM (+4 != 0), the game recomputes the
            // hi-speed from it; keep both in step, as its own option window does.
            auto it = g_bpm_max.find(g_cur_id.load());
            if (po[PO_LANESPEED / 4] != 0 && it != g_bpm_max.end() && it->second >= 100)
                po[PO_LANESPEED / 4] = (int)((it->second / 100) * (clampi(v, 5, 80) / 10.0));
            break;
        }
        case Opt::Rate: po[PO_RATE / 4] = clampi(v, 0, 1); break;
        case Opt::Ars: po[PO_ARS / 4] = clampi(v, 0, 1); break;
        case Opt::Notes: po[PO_NOTES / 4] = clampi(v, 0, 3); break;
        case Opt::ElPos: po[PO_EL_POS / 4] = clampi(v, 0, 4); break;
        case Opt::Draw: po[PO_DRAW / 4] = -clampi(v, -DRAW_RANGE, DRAW_RANGE) * 2500; break;
        case Opt::ColorL: po[PO_COLOR_L / 4] = clampi(v, 0, 3); break;
        case Opt::ColorR: po[PO_COLOR_R / 4] = clampi(v, 0, 3); break;
        case Opt::Sound:
#if !SDVX_HH
            if (void* p = sound_param()) param_set(p, PARAM_SOUND_TIMING, clampi(v, -16, 16));
#endif
            break;
        case Opt::Anchor: {
            // as at 0x550358: lanespeed = (int)(bpm * hi-speed), or 0 to release it
            auto it = g_bpm_max.find(g_cur_id.load());
            if (!v) {
                po[PO_LANESPEED / 4] = 0;
            } else if (it != g_bpm_max.end() && it->second >= 100) {
                int hs = po[PO_HISPEED / 4];
                double x = hs == 0 ? 1.0 : hs / 100000000.0;
                po[PO_LANESPEED / 4] = (int)((double)(unsigned)(it->second / 100) * x);
            }
            break;
        }
    }
    logf("option %d set to %d", (int)o, v);
}

static void read_options(const int* po, GameOptions& o) {
    int hs = po[PO_HISPEED / 4];
    o.hispeed_x10 = hs == 0 ? 10 : clampi((int)((hs + 5000000LL) / 10000000), 5, 80);
    o.anchor = po[PO_LANESPEED / 4];
    if (o.anchor > 0) {  // speed fixed: the game derives the hi-speed from the song's BPM
        auto it = g_bpm_max.find(g_cur_id.load());
        if (it != g_bpm_max.end() && it->second >= 100) {
            double x = (o.anchor + 0.01) / (it->second / 100);
            o.hispeed_x10 = clampi((int)(x * 10 + 0.5), 5, 80);
        }
    }
    o.rate = po[PO_RATE / 4];
    o.ars = po[PO_ARS / 4];
    o.notes = po[PO_NOTES / 4];
    o.el_pos = po[PO_EL_POS / 4];
    int d = po[PO_DRAW / 4];
    o.draw = -(d >= 0 ? (d + 1250) / 2500 : (d - 1250) / 2500);
    o.color_l = po[PO_COLOR_L / 4];
    o.color_r = po[PO_COLOR_R / 4];
    o.draw_range = DRAW_RANGE;
#if !SDVX_HH
    void* p = sound_param();
    o.sound_valid = p != nullptr;
    o.sound = p ? param_get(p, PARAM_SOUND_TIMING) : 0;
#else
    o.sound_valid = false;  // HEAVENLY HAVEN has no sound timing option
    o.sound = 0;
#endif
    o.ars_available = (ars_allowed && play_mode) ? ars_allowed(play_mode()) != 0 : true;
    o.valid = true;
}

// ---------------------------------------------------------------------------
// Judgement counts during a song
// ---------------------------------------------------------------------------
static std::mutex g_stats_mutex;
static PlayStats g_stats;
static std::atomic<void*> g_judge{nullptr};
static std::atomic<int> g_early{0}, g_late{0};
static std::atomic<int> g_near_seen{0};  // HH: NEAR count after the last counted call

// The game counts a NEAR here (two call sites: chips and long-note starts). timing is
// the hit time minus the note time, so negative = EARLY (the game's own EARLY/LATE
// indicator uses the same sign).
#if !SDVX_HH
static void hk_judge_near(void* judge, int timing, int lane) {
    int before = judge ? *(int*)((uint8_t*)judge + J_NEAR) : 0;
    o_judge_near(judge, timing, lane);
    if (judge && *(int*)((uint8_t*)judge + J_NEAR) > before) {
        if (timing < 0) g_early++;
        else if (timing > 0) g_late++;
    }
}
#endif

static void read_stats(void* scene) {
    uint8_t* j = *(uint8_t**)((uint8_t*)scene + PLAY_SPEED_OBJ);
    if (!j) return;
    PlayStats st;
    st.critical = *(int*)(j + J_CRITICAL);
    st.nears = *(int*)(j + J_NEAR);
    st.errors = *(int*)(j + J_ERROR);
    // new song (or retry): start the EARLY/LATE split again
    if (g_judge.exchange(j) != j || (st.critical == 0 && st.nears == 0 && st.errors == 0)) {
        g_early = 0;
        g_late = 0;
        g_near_seen = st.nears;
    }
    st.early = g_early.load();
    st.late = g_late.load();
    st.chain = *(int*)(j + J_CHAIN);
    st.max_chain = *(int*)(j + J_MAX_CHAIN);
    st.score = clampi(*(int*)(j + J_SCORE), 0, 10000000);
    st.valid = true;
    std::lock_guard<std::mutex> lk(g_stats_mutex);
    g_stats = st;
}

PlayStats play_stats() {
    PlayStats st;
    {
        std::lock_guard<std::mutex> lk(g_stats_mutex);
        st = g_stats;
    }
    if (!(in_play() && g_play_seen.load() >= select_seen())) st.valid = false;
    return st;
}

// Called every frame during a song (game thread), before the game's own update.
static int GFAST hk_play_update(void* scene, void* edx) {
    g_play_seen = GetTickCount64();
    read_stats(scene);
    int* po = get_player_setting ? get_player_setting() : nullptr;
    if (po) {
        std::vector<std::pair<Opt, int>> q;
        {
            std::lock_guard<std::mutex> lk(g_opt_mutex);
            q.swap(g_opt_queue);
        }
        for (auto& e : q) apply_option_play((uint8_t*)scene, po, e.first, e.second);
        GameOptions o;
        read_options(po, o);
        uint8_t* speed_obj = *(uint8_t**)((uint8_t*)scene + PLAY_SPEED_OBJ);
        if (speed_obj) {
            double hs = *(double*)(speed_obj + PLAY_SPEED);
            o.hispeed_x10 = clampi((int)(hs * 10 + 0.5), 5, 80);
        }
        o.in_play = true;
        std::lock_guard<std::mutex> lk(g_opt_mutex);
        g_opts = o;
    }
    return o_play_update(scene, edx);
}

// Called every frame on track select (game thread). Returns true if a change was applied.
static bool sync_options() {
    if (!get_player_setting) return false;
    int* po = get_player_setting();
    if (!po) return false;
    std::vector<std::pair<Opt, int>> q;
    {
        std::lock_guard<std::mutex> lk(g_opt_mutex);
        q.swap(g_opt_queue);
    }
    for (auto& e : q) apply_option(po, e.first, e.second);
    GameOptions o;
    read_options(po, o);
    std::lock_guard<std::mutex> lk(g_opt_mutex);
    g_opts = o;
    return !q.empty();
}

GameOptions options() {
    std::lock_guard<std::mutex> lk(g_opt_mutex);
    GameOptions o = g_opts;
    // Right after a scene change both may have been seen within the last second;
    // whichever ran most recently is the current one.
    bool play = in_play() && g_play_seen.load() >= select_seen();
    if (!in_music_select() && !play) o.valid = false;
    o.in_play = play;
    return o;
}

void set_option(Opt o, int value) {
    std::lock_guard<std::mutex> lk(g_opt_mutex);
    g_opt_queue.emplace_back(o, value);
    // show the new value right away; the next frame confirms it
    switch (o) {
        case Opt::HiSpeed: g_opts.hispeed_x10 = clampi(value, 5, 80); break;
        case Opt::Rate: g_opts.rate = clampi(value, 0, 1); break;
        case Opt::Ars: g_opts.ars = clampi(value, 0, 1); break;
        case Opt::Notes: g_opts.notes = clampi(value, 0, 3); break;
        case Opt::ElPos: g_opts.el_pos = clampi(value, 0, 4); break;
        case Opt::Draw: g_opts.draw = clampi(value, -DRAW_RANGE, DRAW_RANGE); break;
        case Opt::Sound: g_opts.sound = clampi(value, -16, 16); break;
        case Opt::ColorL: g_opts.color_l = clampi(value, 0, 3); break;
        case Opt::ColorR: g_opts.color_r = clampi(value, 0, 3); break;
        case Opt::Anchor: if (!value) g_opts.anchor = 0; break;
    }
}

// True when the knob value this frame is our fake tick (the knob was really still).
static bool g_fake_tick = false;

static void update_cur_id(void* list) {
    ListView v;
    if (view_list(list, v) && v.cur >= 0 && v.cur < v.n && kind(panel(v, v.cur)) == 0) {
        const uint8_t* p = panel(v, v.cur);
        int id = music_id(p), d = diff(p);
        // The current key follows difficulty changes (BT-A/B/C/D); the panel may not.
        const int* key = get_cur_key ? get_cur_key(list) : nullptr;
        if (key && key[0] == id && key[1] >= 0 && key[1] <= 4) d = key[1];
        g_cur_id = id;
        g_cur_diff = (d >= 0 && d <= 4) ? d : -1;
    } else {
        g_cur_id = -1;
        g_cur_diff = -1;
    }
}

// The scene only calls MoveCursor on frames where the knob moved, so while a jump is
// pending this reports one knob tick to send the scene down its normal MoveCursor path
// (hk_move_cursor then replaces the delta). Runs every frame on the music select screen.
// The stub passes the scene (rdi at the call site) as the 4th argument.
static int hk_knob(int knob, int arg2, uint32_t accel, uint8_t* scene) {
    int r = o_knob(knob, arg2, accel);
    g_fake_tick = false;
    if (!scene) return r;
    void* list = *(void**)(scene + SCENE_LIST);
    if (!list) return r;
    g_last_seen = GetTickCount64();
    g_list = list;
    copy_db_once();
    update_cur_id(list);
    sync_options();
    if (r != 0) return r;
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (g_phase == Phase::Idle) return r;
    // Same checks the scene makes before handing the knob to the wheel.
    if (scene_mode_f(scene) || scene_mode_11(scene) || scene_mode_12(scene)) return r;
    ListView v;
    if (!view_list(list, v) || !list_idle(v)) return r;
    g_fake_tick = true;
    return 1;
}

static uint8_t GSTD hk_move_cursor(void* list, int delta, uint32_t skip, uint32_t force) {
    g_last_seen = GetTickCount64();
    g_list = list;
    copy_db_once();
    bool fake = g_fake_tick;
    g_fake_tick = false;
    int user_delta = fake ? 0 : delta;

    ListView v;
    bool ok = view_list(list, v);
    int d = user_delta;
    {
        std::lock_guard<std::mutex> lk(g_jump_mutex);
        if (g_phase != Phase::Idle && ok) d = plan_jump(v, user_delta);
    }
    if (d != delta) {
        delta = d;
        skip = 0;
    }
    uint8_t r = o_move(list, delta, skip, force);
    update_cur_id(list);
    return r;
}

#if !SDVX_HH
static uint8_t hk_start_pressed() {
    uint8_t r = o_start();
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (g_phase != Phase::PressStart) return r;
    // Only press START for the user if we're on the same, live list and the cursor is
    // on the closed ALL folder (START on a song would start the song!).
    if (GetTickCount64() - g_last_seen.load() > 200) return r;
    void* list = g_list.load();
    ListView v;
    if (!list || !view_list(list, v) || v.cur < 0 || v.cur >= v.n) return r;
    const uint8_t* p = panel(v, v.cur);
    if (kind(p) != 1 || !label_is(p, "ALL") || folder_open(v, v.cur) || !list_idle(v)) return r;
    g_phase = Phase::WaitOpen;
    g_phase_t = GetTickCount64();
    logf("jump %d: opening ALL folder", g_target);
    return 1;
}
#endif

// ---------------------------------------------------------------------------
// Difficulty change from the panel: fake left-knob ticks until the chart matches.
// ---------------------------------------------------------------------------
static std::mutex g_diff_mutex;
static int g_diff_target = -1, g_diff_id = -1, g_diff_ticks = 0;
static ULONGLONG g_diff_t0 = 0;

void request_difficulty(int slot) {
    if (slot < 0 || slot > 4) return;
    std::lock_guard<std::mutex> lk(g_diff_mutex);
    g_diff_target = slot;
    g_diff_id = g_cur_id.load();
    g_diff_ticks = 0;
    g_diff_t0 = GetTickCount64();
    logf("difficulty %d requested for %d", slot, g_diff_id);
}

// The left knob read on track select (game thread). The stub passes the scene.
static int hk_knob_l(int knob, int arg2, uint32_t accel, uint8_t* scene) {
    int r = o_knob(knob, arg2, accel);
    std::lock_guard<std::mutex> lk(g_diff_mutex);
    if (g_diff_target < 0) return r;
    if (r != 0 || GetTickCount64() - g_diff_t0 > 2000 || g_diff_ticks > 8) {  // user took over / gave up
        g_diff_target = -1;
        return r;
    }
    if (!scene) return r;
    void* list = *(void**)(scene + SCENE_LIST);
    const int* key = (list && get_cur_key) ? get_cur_key(list) : nullptr;
    if (!key || key[0] != g_diff_id) {  // the cursor moved to another song
        g_diff_target = -1;
        return r;
    }
    if (key[1] == g_diff_target) {
        g_diff_target = -1;
        return r;
    }
    {
        std::lock_guard<std::mutex> lj(g_jump_mutex);
        if (g_phase != Phase::Idle) return r;  // a song jump goes first
    }
    // Same checks the scene makes before handing the left knob to ChangeDifficulty.
    if (scene_mode_f(scene) || scene_mode_11(scene) || scene_mode_12(scene) || scene_no_diff(scene)) return r;
    ListView v;
    if (!view_list(list, v) || !list_idle(v)) return r;
    g_diff_ticks++;
    return g_diff_target > key[1] ? 1 : -1;
}

// ---------------------------------------------------------------------------
// The track select's option window (FX-L + FX-R). While it is open the scene runs this
// handler instead of the browse handler, so the knob hook above doesn't run.
// ---------------------------------------------------------------------------
#if !SDVX_HH
static uint8_t hk_optwin(void*, void*, void*, uint8_t* scene) {
    uint8_t r = o_optwin_check();
    if (!scene) return r;
    g_optwin_seen = GetTickCount64();
    if (void* list = *(void**)(scene + SCENE_LIST)) update_cur_id(list);
    if (sync_options() && opt_refresh && *(int*)(scene + SCENE_OPT_STATE) == 1) {
        // redraw the item on screen so a change from the panel shows in the window too
        if (void* panel = *(void**)(scene + SCENE_OPT_PANEL)) {
            int item = *(int*)((uint8_t*)panel + OPT_PANEL_ITEM);
            if (item >= 0 && item < 12) opt_refresh(panel, item, 3);
        }
    }
    return r;
}
#else
// HH's option window handler (0x15d890) reads the knob every frame it is open (scene in
// ebp at the call). Its items read the option struct directly, so nothing to redraw.
static uint8_t* volatile g_stub_scene = nullptr;  // written by the call-site stubs
static int hk_optwin_knob(int knob, int arg2, int accel) {
    int r = o_knob(knob, arg2, (uint32_t)accel);
    uint8_t* scene = g_stub_scene;
    if (!scene) return r;
    g_optwin_seen = GetTickCount64();
    if (void* list = *(void**)(scene + SCENE_LIST)) update_cur_id(list);
    sync_options();
    return r;
}
static int hk_knob_hh(int knob, int arg2, int accel) { return hk_knob(knob, arg2, (uint32_t)accel, g_stub_scene); }
static int hk_knob_l_hh(int knob, int arg2, int accel) { return hk_knob_l(knob, arg2, (uint32_t)accel, g_stub_scene); }

// NEAR counter (0x1216f0) takes the judge object in ecx and the timing in eax; the stub
// saves both, calls it and then calls this.
static void* volatile g_near_judge = nullptr;
static volatile int g_near_timing = 0;
static void after_near() {
    uint8_t* j = (uint8_t*)g_near_judge;
    if (!j) return;
    int n = *(int*)(j + J_NEAR);
    if (n > g_near_seen.load()) {  // this call counted a NEAR
        if (g_near_timing < 0) g_early++;
        else if (g_near_timing > 0) g_late++;
    }
    g_near_seen = n;
}
#endif

#if !SDVX_HH
// ---------------------------------------------------------------------------
// Patching (VIVID WAVE, 64-bit)
// ---------------------------------------------------------------------------
static void* alloc_near(uintptr_t addr, size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity;
    uintptr_t start = (addr & ~(gran - 1));
    for (uintptr_t off = gran; off < 0x70000000; off += gran) {
        for (int dir = -1; dir <= 1; dir += 2) {
            uintptr_t a = dir < 0 ? start - off : start + off;
            void* p = VirtualAlloc((void*)a, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return p;
        }
    }
    return nullptr;
}

static uint8_t* g_stubs = nullptr;
static int g_stub_count = 0;

// Writes "jmp [rip+0]; dq target" near the module and returns its address.
static uint8_t* make_stub(void* target) {
    uint8_t* s = g_stubs + g_stub_count++ * 32;
    s[0] = 0xFF;
    s[1] = 0x25;
    *(uint32_t*)(s + 2) = 0;
    *(uint64_t*)(s + 6) = (uint64_t)target;
    return s;
}

// Same, but first "mov r9, rdi" so the hook gets the caller's rdi as its 4th argument.
static uint8_t* make_stub_rdi(void* target) {
    uint8_t* s = g_stubs + g_stub_count++ * 32;
    s[0] = 0x49;
    s[1] = 0x89;
    s[2] = 0xF9;  // mov r9, rdi
    s[3] = 0xFF;
    s[4] = 0x25;
    *(uint32_t*)(s + 5) = 0;
    *(uint64_t*)(s + 9) = (uint64_t)target;
    return s;
}

static uintptr_t call_target(uintptr_t site) {
    return site + 5 + *(int32_t*)(site + 1);
}

static bool patch_call(uintptr_t site, void* hook, bool pass_rdi = false) {
    uint8_t* stub = pass_rdi ? make_stub_rdi(hook) : make_stub(hook);
    int64_t rel = (int64_t)(uintptr_t)stub - (int64_t)(site + 5);
    if (rel > INT32_MAX || rel < INT32_MIN) return false;
    DWORD old;
    if (!VirtualProtect((void*)site, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    *(int32_t*)(site + 1) = (int32_t)rel;
    VirtualProtect((void*)site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)site, 5);
    return true;
}

bool install() {
    HMODULE mod = nullptr;
    for (int i = 0; i < 1200 && !mod; i++) {  // up to 2 minutes
        mod = GetModuleHandleW(L"soundvoltex.dll");
        if (!mod) Sleep(100);
    }
    if (!mod) {
        logf("soundvoltex.dll not found in this process; hooks not installed");
        return false;
    }
    g_base = (uintptr_t)mod;
    auto* dos = (IMAGE_DOS_HEADER*)g_base;
    auto* nt = (IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    logf("soundvoltex.dll at %p, timestamp %08lx, size %lx", (void*)g_base,
         (unsigned long)nt->FileHeader.TimeDateStamp, (unsigned long)nt->OptionalHeader.SizeOfImage);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp ||
        nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        logf("unsupported soundvoltex.dll build (this 64-bit DLL is for %s); hooks not installed", kBuildName);
        return false;
    }
    uintptr_t site_move = g_base + RVA_CALL_MOVECURSOR;
    uintptr_t site_start = g_base + RVA_CALL_STARTPRESSED;
    uintptr_t site_knob = g_base + RVA_CALL_KNOB;
    bool bytes_ok = *(uint8_t*)site_move == 0xE8 && *(uint8_t*)site_start == 0xE8 &&
                    *(uint8_t*)site_knob == 0xE8 &&
                    call_target(site_knob) == g_base + RVA_KNOB &&
                    !memcmp((void*)(g_base + RVA_KNOB), kKnobPrologue, sizeof(kKnobPrologue)) &&
                    !memcmp((void*)(g_base + RVA_SCENE_MODE_F), kPredPrologue, sizeof(kPredPrologue)) &&
                    !memcmp((void*)(g_base + RVA_GET_CURRENT_KEY), kCurKeyPrologue, sizeof(kCurKeyPrologue)) &&
                    !memcmp((void*)(g_base + RVA_SCENE_MODE_11), kPredPrologue, sizeof(kPredPrologue)) &&
                    !memcmp((void*)(g_base + RVA_SCENE_MODE_12), kPredPrologue, sizeof(kPredPrologue)) &&
                    call_target(site_move) == g_base + RVA_MOVECURSOR &&
                    call_target(site_start) == g_base + RVA_STARTPRESSED &&
                    !memcmp((void*)(g_base + RVA_MOVECURSOR), kMoveCursorPrologue,
                            sizeof(kMoveCursorPrologue)) &&
                    !memcmp((void*)(g_base + RVA_STARTPRESSED), kStartPrologue,
                            sizeof(kStartPrologue)) &&
                    !memcmp((void*)(g_base + RVA_GET_MUSICDB), kGetDbBytes, sizeof(kGetDbBytes));
    if (!bytes_ok) {
        logf("code bytes don't match (patched or different build?); hooks not installed");
        return false;
    }
    o_move = (MoveCursorFn)(g_base + RVA_MOVECURSOR);
    o_start = (StartFn)(g_base + RVA_STARTPRESSED);
    get_db = (GetDbFn)(g_base + RVA_GET_MUSICDB);
    o_knob = (KnobFn)(g_base + RVA_KNOB);
    get_cur_key = (CurKeyFn)(g_base + RVA_GET_CURRENT_KEY);
    // Play options: optional. If these bytes differ, the song search still works.
    if (!memcmp((void*)(g_base + RVA_GET_PLAYER_SETTING), kPlayerSettingBytes, sizeof(kPlayerSettingBytes)) &&
        !memcmp((void*)(g_base + RVA_GET_PARAM_DATA), kParamDataBytes, sizeof(kParamDataBytes)) &&
        !memcmp((void*)(g_base + RVA_PARAM_FIND), kParamFindBytes, sizeof(kParamFindBytes)) &&
        !memcmp((void*)(g_base + RVA_PARAM_GET), kParamGetBytes, sizeof(kParamGetBytes)) &&
        !memcmp((void*)(g_base + RVA_PARAM_SET), kParamSetBytes, sizeof(kParamSetBytes))) {
        get_player_setting = (PlayerSettingFn)(g_base + RVA_GET_PLAYER_SETTING);
        get_param_data = (ParamDataFn)(g_base + RVA_GET_PARAM_DATA);
        param_find = (ParamFindFn)(g_base + RVA_PARAM_FIND);
        param_get = (ParamGetFn)(g_base + RVA_PARAM_GET);
        param_set = (ParamSetFn)(g_base + RVA_PARAM_SET);
        if (!memcmp((void*)(g_base + RVA_ARS_ALLOWED), kArsAllowedBytes, sizeof(kArsAllowedBytes)) &&
            !memcmp((void*)(g_base + RVA_PLAY_MODE), kPlayModeBytes, sizeof(kPlayModeBytes))) {
            ars_allowed = (ArsAllowedFn)(g_base + RVA_ARS_ALLOWED);
            play_mode = (PlayModeFn)(g_base + RVA_PLAY_MODE);
        }
    } else {
        logf("play option functions don't match; the Option screen is disabled");
    }
    scene_mode_f = (ScenePredFn)(g_base + RVA_SCENE_MODE_F);
    scene_mode_11 = (ScenePredFn)(g_base + RVA_SCENE_MODE_11);
    scene_mode_12 = (ScenePredFn)(g_base + RVA_SCENE_MODE_12);

    g_stubs = (uint8_t*)alloc_near(g_base, 4096);
    if (!g_stubs) {
        logf("could not allocate stub memory near the module");
        return false;
    }
    if (!patch_call(site_move, (void*)&hk_move_cursor) ||
        !patch_call(site_start, (void*)&hk_start_pressed) ||
        !patch_call(site_knob, (void*)&hk_knob, true)) {
        logf("patching failed");
        return false;
    }
    // Difficulty change from the panel (left knob read on track select).
    uintptr_t site_knob_l = g_base + RVA_CALL_KNOB_L;
    if (*(uint8_t*)site_knob_l == 0xE8 && call_target(site_knob_l) == g_base + RVA_KNOB &&
        !memcmp((void*)(g_base + RVA_SCENE_NO_DIFF), kNoDiffBytes, sizeof(kNoDiffBytes))) {
        scene_no_diff = (ScenePredFn)(g_base + RVA_SCENE_NO_DIFF);
        if (patch_call(site_knob_l, (void*)&hk_knob_l, true)) logf("difficulty change enabled");
    } else {
        logf("left knob call doesn't match; difficulty change disabled");
    }
    // Option window (FX-L + FX-R): keep options in sync while it is open.
    uintptr_t site_optwin = g_base + RVA_CALL_OPTWIN;
    if (get_player_setting && *(uint8_t*)site_optwin == 0xE8 &&
        call_target(site_optwin) == g_base + RVA_OPTWIN_CHECK &&
        !memcmp((void*)(g_base + RVA_OPTWIN_CHECK), kOptwinCheckBytes, sizeof(kOptwinCheckBytes))) {
        o_optwin_check = (OptwinCheckFn)(g_base + RVA_OPTWIN_CHECK);
        if (!memcmp((void*)(g_base + RVA_OPT_REFRESH), kOptRefreshBytes, sizeof(kOptRefreshBytes)))
            opt_refresh = (OptRefreshFn)(g_base + RVA_OPT_REFRESH);
        if (patch_call(site_optwin, (void*)&hk_optwin, true)) logf("option window sync enabled");
    } else {
        logf("option window call doesn't match; option window sync disabled");
    }
    // NEAR early/late split.
    uintptr_t site_n1 = g_base + RVA_CALL_NEAR_CHIP, site_n2 = g_base + RVA_CALL_NEAR_LONG;
    if (*(uint8_t*)site_n1 == 0xE8 && *(uint8_t*)site_n2 == 0xE8 &&
        call_target(site_n1) == g_base + RVA_JUDGE_NEAR && call_target(site_n2) == g_base + RVA_JUDGE_NEAR &&
        !memcmp((void*)(g_base + RVA_JUDGE_NEAR), kJudgeNearBytes, sizeof(kJudgeNearBytes))) {
        o_judge_near = (JudgeNearFn)(g_base + RVA_JUDGE_NEAR);
        if (patch_call(site_n1, (void*)&hk_judge_near) && patch_call(site_n2, (void*)&hk_judge_near))
            logf("early/late count enabled");
    } else {
        logf("near judge calls don't match; early/late count disabled");
    }
    // In-song adjustment: swap the play scene's update in its vtable.
    uintptr_t slot = g_base + RVA_PLAY_VTABLE + PLAY_UPDATE_SLOT * 8;
    if (get_player_setting &&
        *(uintptr_t*)slot == g_base + RVA_PLAY_UPDATE &&
        !memcmp((void*)(g_base + RVA_PLAY_UPDATE), kPlayUpdateBytes, sizeof(kPlayUpdateBytes)) &&
        !memcmp((void*)(g_base + RVA_SET_DRAW_OFFSET), kSetDrawBytes, sizeof(kSetDrawBytes))) {
        o_play_update = (PlayUpdateFn)(g_base + RVA_PLAY_UPDATE);
        set_draw_offset = (SetDrawFn)(g_base + RVA_SET_DRAW_OFFSET);
        DWORD old;
        if (VirtualProtect((void*)slot, 8, PAGE_READWRITE, &old)) {
            *(uintptr_t*)slot = (uintptr_t)&hk_play_update;
            VirtualProtect((void*)slot, 8, old, &old);
            logf("in-song adjustment enabled");
        }
    } else {
        logf("play scene doesn't match; in-song adjustment disabled");
    }
    logf("hooks installed");
    return true;
}

#else
// ---------------------------------------------------------------------------
// Patching (HEAVENLY HAVEN, 32-bit)
// ---------------------------------------------------------------------------
static uint8_t* g_code = nullptr;  // executable page for stubs and thunks
static size_t g_code_used = 0;

static uint8_t* code_alloc(size_t n) {
    if (!g_code) g_code = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!g_code || g_code_used + n > 4096) return nullptr;
    uint8_t* p = g_code + g_code_used;
    g_code_used += (n + 15) & ~(size_t)15;
    return p;
}

static void put_rel32(uint8_t* at, uintptr_t target) {  // at = address of the E8/E9 opcode
    *(int32_t*)(at + 1) = (int32_t)(target - ((uintptr_t)at + 5));
}

static uintptr_t call_target(uintptr_t site) { return site + 5 + *(int32_t*)(site + 1); }

static bool patch_call_to(uintptr_t site, uint8_t* stub) {
    DWORD old;
    if (!VirtualProtect((void*)site, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    put_rel32((uint8_t*)site, (uintptr_t)stub);
    VirtualProtect((void*)site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)site, 5);
    return true;
}

// "mov [g_stub_scene], ebp; jmp hook": the hook gets the scene the handler keeps in ebp.
static bool patch_call_ebp(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(16);
    if (!s) return false;
    s[0] = 0x89;
    s[1] = 0x2D;  // mov [imm32], ebp
    *(uint32_t*)(s + 2) = (uint32_t)(uintptr_t)&g_stub_scene;
    s[6] = 0xE9;  // jmp rel32
    put_rel32(s + 6, (uintptr_t)hook);
    return patch_call_to(site, s);
}

static bool patch_call_plain(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(8);
    if (!s) return false;
    s[0] = 0xE9;
    put_rel32(s, (uintptr_t)hook);
    return patch_call_to(site, s);
}

// cdecl uint8_t (void* arg) -> calls fn with arg in eax (or esi), saving every register
// a register-convention game function might not preserve.
static void* make_reg_thunk(uintptr_t fn, bool in_esi) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t pre[] = {0x53, 0x56, 0x57, 0x55};  // push ebx, esi, edi, ebp
    memcpy(t, pre, 4);
    t[4] = 0x8B;
    t[5] = in_esi ? 0x74 : 0x44;  // mov esi/eax, [esp+0x14]
    t[6] = 0x24;
    t[7] = 0x14;
    t[8] = 0xE8;
    put_rel32(t + 8, fn);
    const uint8_t post[] = {0x5D, 0x5F, 0x5E, 0x5B, 0xC3};  // pop ebp, edi, esi, ebx; ret
    memcpy(t + 13, post, 5);
    return t;
}

// The NEAR counter takes its arguments in registers: save judge (ecx) and timing (eax),
// call it, then call after_near() with every register preserved.
static bool patch_near_call(uintptr_t site, uintptr_t fn) {
    uint8_t* s = code_alloc(32);
    if (!s) return false;
    size_t i = 0;
    s[i++] = 0x89; s[i++] = 0x0D;  // mov [g_near_judge], ecx
    *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)&g_near_judge; i += 4;
    s[i++] = 0xA3;                 // mov [g_near_timing], eax
    *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)&g_near_timing; i += 4;
    s[i] = 0xE8; put_rel32(s + i, fn); i += 5;                         // call 0x1216f0
    s[i++] = 0x60;                                                     // pushad
    s[i] = 0xE8; put_rel32(s + i, (uintptr_t)&after_near); i += 5;     // call after_near
    s[i++] = 0x61;                                                     // popad
    s[i++] = 0xC3;                                                     // ret
    return patch_call_to(site, s);
}

static uint8_t no_pred(void*) { return 0; }
static const int* hh_cur_key(void* list) { return (const int*)((uint8_t*)list + LIST_CUR_KEY); }
static uint8_t (*ars_allowed_thunk)(void*) = nullptr;
static uint8_t hh_ars_allowed(int mode) { return ars_allowed_thunk((void*)(intptr_t)mode); }

static bool same(uintptr_t a, const uint8_t* b, size_t n) { return !memcmp((void*)a, b, n); }

bool install() {
    HMODULE mod = nullptr;
    for (int i = 0; i < 1200 && !mod; i++) {  // up to 2 minutes
        mod = GetModuleHandleW(L"soundvoltex.dll");
        if (!mod) Sleep(100);
    }
    if (!mod) {
        logf("soundvoltex.dll not found in this process; hooks not installed");
        return false;
    }
    g_base = (uintptr_t)mod;
    auto* dos = (IMAGE_DOS_HEADER*)g_base;
    auto* nt = (IMAGE_NT_HEADERS32*)(g_base + dos->e_lfanew);
    logf("soundvoltex.dll at %p, timestamp %08lx, size %lx", (void*)g_base,
         (unsigned long)nt->FileHeader.TimeDateStamp, (unsigned long)nt->OptionalHeader.SizeOfImage);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        logf("unsupported soundvoltex.dll build (this 32-bit DLL is for %s)", kBuildName);
        return false;
    }
    uintptr_t B = g_base;
    uintptr_t site_move = B + RVA_CALL_MOVECURSOR, site_knob = B + RVA_CALL_KNOB;
    uintptr_t getdb = B + RVA_GET_MUSICDB;
    bool bytes_ok = *(uint8_t*)site_move == 0xE8 && *(uint8_t*)site_knob == 0xE8 &&
                    call_target(site_move) == B + RVA_MOVECURSOR && call_target(site_knob) == B + RVA_KNOB &&
                    same(B + RVA_MOVECURSOR, kMoveCursorPrologue, sizeof(kMoveCursorPrologue)) &&
                    same(B + RVA_KNOB, kKnobPrologue, sizeof(kKnobPrologue)) &&
                    same(B + RVA_SCENE_MODE_A, kPredABPrologue, sizeof(kPredABPrologue)) &&
                    same(B + RVA_SCENE_MODE_B, kPredABPrologue, sizeof(kPredABPrologue)) &&
                    same(B + RVA_SCENE_MODE_C, kPredCPrologue, sizeof(kPredCPrologue)) &&
                    *(uint8_t*)getdb == 0xA1 && *(uint8_t*)(getdb + 5) == 0xC3;  // mov eax, [global]; ret
    if (!bytes_ok) {
        logf("code bytes don't match (patched or different build?); hooks not installed");
        return false;
    }
    o_move = (MoveCursorFn)(B + RVA_MOVECURSOR);
    get_db = (GetDbFn)getdb;
    o_knob = (KnobFn)(B + RVA_KNOB);
    get_cur_key = &hh_cur_key;
    scene_mode_f = (ScenePredFn)make_reg_thunk(B + RVA_SCENE_MODE_A, false);
    scene_mode_11 = (ScenePredFn)make_reg_thunk(B + RVA_SCENE_MODE_B, false);
    scene_mode_12 = (ScenePredFn)make_reg_thunk(B + RVA_SCENE_MODE_C, false);
    scene_no_diff = &no_pred;
    if (!scene_mode_f || !scene_mode_11 || !scene_mode_12) {
        logf("could not allocate thunk memory");
        return false;
    }
    if (same(B + RVA_GET_PLAYER_SETTING, kPlayerSettingBytes, sizeof(kPlayerSettingBytes))) {
        get_player_setting = (PlayerSettingFn)(B + RVA_GET_PLAYER_SETTING);
        if (same(B + RVA_ARS_ALLOWED, kArsAllowedBytes, sizeof(kArsAllowedBytes)) &&
            same(B + RVA_PLAY_MODE, kPlayModeBytes, sizeof(kPlayModeBytes))) {
            ars_allowed_thunk = (uint8_t(*)(void*))make_reg_thunk(B + RVA_ARS_ALLOWED, true);
            if (ars_allowed_thunk) {
                ars_allowed = &hh_ars_allowed;
                play_mode = (PlayModeFn)(B + RVA_PLAY_MODE);
            }
        }
    } else {
        logf("play option functions don't match; the Option screen is disabled");
    }
    if (!patch_call_plain(site_move, (void*)&hk_move_cursor) || !patch_call_ebp(site_knob, (void*)&hk_knob_hh)) {
        logf("patching failed");
        return false;
    }
    uintptr_t site_knob_l = B + RVA_CALL_KNOB_L;
    if (*(uint8_t*)site_knob_l == 0xE8 && call_target(site_knob_l) == B + RVA_KNOB &&
        patch_call_ebp(site_knob_l, (void*)&hk_knob_l_hh))
        logf("difficulty change enabled");
    else
        logf("left knob call doesn't match; difficulty change disabled");
    uintptr_t site_optwin = B + RVA_CALL_OPTWIN;
    if (get_player_setting && *(uint8_t*)site_optwin == 0xE8 && call_target(site_optwin) == B + RVA_KNOB &&
        patch_call_ebp(site_optwin, (void*)&hk_optwin_knob))
        logf("option window sync enabled");
    else
        logf("option window call doesn't match; option window sync disabled");
    uintptr_t site_n1 = B + RVA_CALL_NEAR_CHIP, site_n2 = B + RVA_CALL_NEAR_LONG;
    if (*(uint8_t*)site_n1 == 0xE8 && *(uint8_t*)site_n2 == 0xE8 && call_target(site_n1) == B + RVA_JUDGE_NEAR &&
        call_target(site_n2) == B + RVA_JUDGE_NEAR && same(B + RVA_JUDGE_NEAR, kJudgeNearBytes, sizeof(kJudgeNearBytes)) &&
        patch_near_call(site_n1, B + RVA_JUDGE_NEAR) && patch_near_call(site_n2, B + RVA_JUDGE_NEAR))
        logf("early/late count enabled");
    else
        logf("near judge calls don't match; early/late count disabled");
    uintptr_t slot = B + RVA_PLAY_VTABLE + PLAY_UPDATE_SLOT * 4;
    if (get_player_setting && *(uintptr_t*)slot == B + RVA_PLAY_UPDATE &&
        same(B + RVA_PLAY_UPDATE, kPlayUpdateBytes, sizeof(kPlayUpdateBytes)) &&
        same(B + RVA_SET_DRAW_OFFSET, kSetDrawBytes, sizeof(kSetDrawBytes))) {
        o_play_update = (PlayUpdateFn)(B + RVA_PLAY_UPDATE);
        set_draw_offset = (SetDrawFn)(B + RVA_SET_DRAW_OFFSET);
        DWORD old;
        if (VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old)) {
            *(uintptr_t*)slot = (uintptr_t)&hk_play_update;
            VirtualProtect((void*)slot, 4, old, &old);
            logf("in-song adjustment enabled");
        }
    } else {
        logf("play scene doesn't match; in-song adjustment disabled");
    }
    logf("hooks installed (%s)", kBuildName);
    return true;
}

#endif

} // namespace game
