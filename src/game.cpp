#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
#include "game.h"
#include "timing.h"
#include "log.h"
#include "search.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <map>
#include <mutex>

// 64-bit builds of the DLL support VIVID WAVE, 32-bit builds HEAVENLY HAVEN, 32-bit
// builds with SDVX_GW=1 GRAVITY WARS and with SDVX_II=1 INFINITE INFECTION. GW and II
// share HH's 32-bit code paths.
#if defined(_M_IX86) || defined(__i386__)
#define SDVX_HH 1
#ifndef SDVX_GW
#define SDVX_GW 0
#endif
#ifndef SDVX_II
#define SDVX_II 0
#endif
#ifndef SDVX_BT
#define SDVX_BT 0
#endif
#define GSTD __stdcall
#define GFAST __fastcall
#else
#define SDVX_HH 0
#define SDVX_GW 0
#define SDVX_II 0
#define SDVX_BT 0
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
[[maybe_unused]] static const char* kBuildKey = "vivid_wave";
// Player name (session label): CPlayerInfoGameData* [0x886948] (getter 0x4c2680), player block +8
// (filled from the game.sv5_load reply by 0x4ce2b0: result +0, code +0x22, name +0x33 [9]),
// cleared by ResetAllGameData. Entry: CCardEntryScene vtable, slot 16 = frame update.
static const uint32_t RVA_PLAYER_PTR = 0x886948, RVA_NAME_CHECK = 0x4ce2fb;
static const size_t PLAYER_NAME_OFF = 8 + 0x33;
static const bool kNameClearedOnReset = true;  // ResetAllGameData -> 0x4cec60 zeroes the name
static const uint8_t kNameCheck[] = {0x48, 0x8D, 0x46, 0x33};  // lea rax, [rsi+0x33]
static const uint32_t RVA_ENTRY_VTABLE = 0x6fa588, RVA_ENTRY_UPDATE = 0x4fa160;
static const TimingKind kTimingKind = TimingKind::Dropdown;
// Timing (local ms offsets), as HH: 0x53f6c0 works out the song frame [0x84d8bc] =
// (ms * 60 + 3500) / 1000 from the audio position [0x886c54] plus the game's sound timing
// (0x5e5040(1, 50) x [0x750fa8] = 4.17 ms a step), keeping the count smooth (+1 a frame
// unless it is 2+ frames off). Note drawing: total [0x886a30] = [0x886a20] + [0x886a28] +
// player draw [0x886a18] (raw / 10000; SetDrawOffset 0x525880).
// Chart state 0x5e0780(entry, chart) -> flags, as HH's (0x5e0730 / 0x5e1310 for the list builder).
static const uint32_t RVA_CHART_STATE = 0x5e0780;
static const uint8_t kChartStateBytes[] = {0x48, 0x83, 0xEC, 0x28, 0x44, 0x8B, 0xD2, 0x4C, 0x8B, 0xC9, 0x33, 0xD2,
                                           0x41, 0x8B, 0xCA, 0x44, 0x8D, 0x42, 0x05, 0xE8};
static const uint32_t RVA_FRAME_CONV = 0x53f6c0, RVA_FRAME_VAR = 0x84d8bc, RVA_AUDIO_MS = 0x886c54,
                      RVA_SOUND_PARAM_FN = 0x5e5040, RVA_SOUND_STEP = 0x750fa8;
static const uint32_t RVA_DRAW_BASE = 0x886a20, RVA_DRAW_T2 = 0x886a28, RVA_DRAW_PLAYER = 0x886a18,
                      RVA_DRAW_TOTAL = 0x886a30;
// Laser colours: at the song's start 0x526630 (called at 0x524a61, object in rcx) copies the
// two line colours into object+0x328 / +0x32c; the laser drawing (0x51d4b0) reads them from
// there every time, so writing them changes the colour during the song.
static const uint32_t RVA_CALL_LASER_COPY = 0x524a61, RVA_LASER_COPY = 0x526630;
static const size_t LASER_OBJ_COLOR = 0x328;
// CMusicList::ChangeDifficulty(list, +-1) -> al: next / previous existing chart (0x5e2a10),
// stores it and refreshes the panels (in a level-sorted folder it starts a list rebuild).
static const uint32_t RVA_CHANGE_DIFF = 0x433610;
static const uint8_t kChangeDiffBytes[] = {0x40, 0x53, 0x56, 0x48, 0x83, 0xEC, 0x28, 0x8B};
static const int kDiffCount = 5;
static const bool kVersionMinus1 = true, kHasInfVer = true;
static const bool kListStateIsBusy = false;  // RVA_LIST_STATE_IDLE names the idle state
#elif !SDVX_GW && !SDVX_II && !SDVX_BT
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
static const char* kBuildKey = "heavenly_haven";
// Player name: CPlayerInfoGameData* [0x81cd484] (stored at 0x1b1a46), block +8, name +0x33 (0x1c4120).
static const uint32_t RVA_PLAYER_PTR = 0x81cd484, RVA_PTR_SITE = 0x1b1a46, RVA_NAME_CHECK = 0x1c4165;
static const uint8_t kPtrOp[] = {0xA3}, kNameCheck[] = {0x8D, 0x4B, 0x33};
static const bool kNameClearedOnReset = true;  // same CPlayerInfoGameData as VW
static const size_t PLAYER_NAME_OFF = 8 + 0x33;
static const uint32_t RVA_ENTRY_VTABLE = 0x2df4f4, RVA_ENTRY_UPDATE = 0xff8b0;
static const TimingKind kTimingKind = TimingKind::Dropdown;
// Laser colours: 0x121e00 (called at 0x11efa1, object in ecx) copies them to +0x2b0 / +0x2b4
// at the song's start; the drawing reads them back through 0x1c210 (+0x2b0 + side*4).
static const uint32_t RVA_CALL_LASER_COPY = 0x11efa1, RVA_LASER_COPY = 0x121e00;
static const size_t LASER_OBJ_COLOR = 0x2b0;
// ChangeDifficulty: list in esi, push +-1, ret 4 -> al.
static const uint32_t RVA_CHANGE_DIFF = 0xa4580;
static const uint8_t kChangeDiffBytes[] = {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x85, 0xED, 0x0F};
// Timing (local ms offsets): the song clock is frames (60/s) worked out from the audio
// position in ms by 0x1368f0 ([0x375588] = (ms*60 + 3500) / 1000, ms at [0x3a1d78]).
// Note drawing adds a fractional frame offset: total [0x81cce38] = config drawadjtime
// [0x81cce20] + [0x81cce28] + player draw [0x81cce30] (raw / 10000; 0x1215e0 / 0x121630).
// Folder menu (FX-L tap; handler 0x15d520, scene in edi). Menu object [scene+0xe4]: folder groups
// per chart +0xbc[chart +0xf0] (0x34 each: folder ids +0x24, count +0x2c, chosen +0x30), group
// count +0xd0[chart], group under the cursor +0xe4, level +0xf4 (1 = groups, 2 = inside one).
// Closing the menu rebuilds the list (0x15cd10). Folder id 0 = ALL.
static const size_t SCENE_FOLDERS = 0xe4;
static const uint32_t RVA_FX_TAP = 0x87e4ee1, RVA_FX_TAP_TEST = 0x15c046;  // "FX-L was down" flag of the browse handler
static const uint32_t RVA_CALL_MENU_KNOB = 0x15d60b, RVA_CALL_MENU_KNOB_L = 0x15d5fb, RVA_CALL_MENU_KNOB_2 = 0x15d7f1;
static const uint32_t RVA_CALL_MENU_FX = 0x15d646, RVA_FX_PRESSED = 0x46b70;
// Chart state 0x17ddd0 (entry in edx, chart in ecx -> flags; 0x17df40, used by the list
// builder: not on the wheel when flags & 0x80000008). 2 / 4 = the game's lock icon (0x17df00 / 0x17df20).
static const uint32_t RVA_CHART_STATE = 0x17ddd0;
static const uint8_t kChartStateBytes[] = {0x6A, 0x05, 0x6A, 0x00, 0x8B, 0xC1, 0xE8};
static const uint32_t RVA_FRAME_CONV = 0x1368f0, RVA_FRAME_VAR = 0x375588, RVA_AUDIO_MS = 0x3a1d78;
static const uint32_t RVA_DRAW_BASE = 0x81cce20, RVA_DRAW_T2 = 0x81cce28, RVA_DRAW_PLAYER = 0x81cce30,
                      RVA_DRAW_TOTAL = 0x81cce38;
static const int kDiffCount = 5;
static const bool kVersionMinus1 = true, kHasInfVer = true;
static const bool kListStateIsBusy = false;
#elif SDVX_GW
// GRAVITY WARS (KFC-2016121200, 32-bit, soundvoltex.dll 2016-11-24). RVAs. Like HH, most
// game functions take register arguments and are called through thunks. GW has no option
// window and no option struct: play options live in an indexed settings store
// (get 0x15a120 / set 0x15a080, index in eax, value or default on the stack).
static const uint32_t kTimeDateStamp = 0x58365CD4;
static const uint32_t kSizeOfImage = 0xC48E000;

static const uint32_t RVA_CALL_MOVECURSOR = 0x13d700;  // browse handler 0x13d520: call MoveCursor
static const uint32_t RVA_MOVECURSOR = 0x9cd50;        // __stdcall (list, delta, skip)
static const uint32_t RVA_CALL_KNOB = 0x13d614;        // ebx = KnobDelta(1, 0, 1); scene in ebp
static const uint32_t RVA_CALL_KNOB_L = 0x13d604;      // edi = KnobDelta(0, 1, 0): difficulty
static const uint32_t RVA_KNOB = 0x41d60;              // cdecl (knob, arg2, accel)
static const uint32_t RVA_PRED_MENU = 0x13b660;        // () -> al: the knob drives a menu instead
static const uint32_t RVA_PRED_START = 0x41af0;        // () -> al: START pressed this frame
static const uint32_t RVA_PRED_OVERLAY = 0x75d30;      // ([scene+0xcc] in eax) -> al
static const uint32_t RVA_MODE_OBJ = 0xa30a0;          // ([scene+0xe4] in esi) -> eax
static const uint32_t RVA_MODE_OF = 0x159530;          // (ecx) -> eax; 4 = another list has the knob
static const size_t SCENE_OVERLAY = 0xcc, SCENE_MODE = 0xe4;
static const int kModeOtherList = 4;
static const uint32_t RVA_GET_MUSICDB = 0x17e710;      // cdecl () -> CMusicInfoGameData*
static const uint32_t RVA_SETTING_GET = 0x15a120;      // (index in eax, default on stack) -> eax
static const uint32_t RVA_SETTING_SET = 0x15a080;      // (index in eax, value on stack) -> al
static const uint32_t RVA_PLAY_VTABLE = 0x29b55c;      // cSGame2
static const int PLAY_UPDATE_SLOT = 2;                 // -> 0x119e90, __thiscall (scene)
static const uint32_t RVA_PLAY_UPDATE = 0x119e90;
static const uint32_t RVA_SET_DRAW_OFFSET = 0x1147c0;  // cdecl (raw), clamps +-20000
static const uint32_t RVA_JUDGE_NEAR = 0x114880;       // (judge in ecx, timing in eax, lane in edi)
static const uint32_t RVA_CALL_NEAR_CHIP = 0x10eac7, RVA_CALL_NEAR_LONG = 0x10f2d0;
static const uint32_t RVA_LIST_STATE_IDLE = 0x9d5c0;

static const uint8_t kMoveCursorPrologue[] = {0x8b, 0x54, 0x24, 0x08, 0x83, 0xec, 0x0c, 0x53, 0x55};
static const uint8_t kKnobPrologue[] = {0x8b, 0x44, 0x24, 0x04, 0x83, 0xe8, 0x00, 0x74, 0x34};
static const uint8_t kPredMenuBytes[] = {0xe8};  // call 0x16b0a0 (checked by target below)
static const uint8_t kPredStartBytes[] = {0x6a, 0x03, 0xe8};
static const uint8_t kPredOverlayBytes[] = {0x80, 0x78, 0x5a, 0x00, 0x75};
static const uint8_t kModeObjBytes[] = {0x8b, 0x86, 0xf8, 0x00, 0x00, 0x00, 0x57, 0x8b, 0x7e, 0x74};
static const uint8_t kModeOfBytes[] = {0x83, 0xc8, 0xff, 0x83, 0xf9, 0x1f};
static const uint8_t kSettingGetBytes[] = {0x83, 0xec, 0x0c, 0x53, 0x56, 0x8b, 0xf0, 0x33, 0xdb};
static const uint8_t kSettingSetBytes[] = {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x56, 0x8b, 0xf0};
static const uint8_t kPlayUpdateBytes[] = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xc0, 0x83, 0xec, 0x30, 0x53};
static const uint8_t kSetDrawBytes[] = {0x8b, 0x44, 0x24, 0x04, 0x3d, 0x20, 0x4e, 0x00, 0x00};
static const uint8_t kJudgeNearBytes[] = {0x80, 0xb9, 0x20, 0x02, 0x00, 0x00, 0x00, 0x75};

// The scene / CMusicList: a flat list of SelectKeys, like HH.
static const size_t SCENE_LIST = 0xdc;
static const size_t LIST_STATE_FN = 0x18;
static const size_t LIST_VEC_BEGIN = 0xa4;
static const size_t LIST_VEC_END = 0xa8;
static const size_t LIST_CURSOR = 0xb0;
static const size_t LIST_CUR_KEY = 0x8c;
static const size_t PANEL_SIZE = 8;
static const size_t PANEL_MUSIC_ID = 0;
static const size_t PANEL_DIFF = 4;

// CMusicInfoGameData: entries +4 (count +0x1008), id -> index [0x400] at +8; override
// array +0x1010 with its own index [0x400] at +0x1014 (GetByIndex 0x189430).
static const size_t DB_ENTRIES = 0x04, DB_COUNT = 0x1008, DB_OVR_ENTRIES = 0x1010, DB_OVR_INDEX = 0x1014;
static const int DB_MAX_ID = 0x400;
static const size_t ENTRY_SIZE = 0x440;

// HH's option struct layout, used here as a snapshot of the settings store; each field
// maps to a settings index (see kGwSettingIndex), -1 = no such option on GW.
static const size_t PO_HISPEED = 0x00, PO_LANESPEED = 0x04, PO_RATE = 0x08, PO_ARS = 0x0c, PO_NOTES = 0x10,
                    PO_EL_POS = 0x14, PO_DRAW = 0x18, PO_COLOR_L = 0x1c, PO_COLOR_R = 0x20;
static const int kGwSettingIndex[9] = {1, 0, 9, -1, -1, 4, 5, 2, 3};

static const size_t PLAY_SPEED_OBJ = 0x04;
static const size_t PLAY_SPEED = 0x1b0;
static const size_t PLAY_STATE_OBJ = 0x08;
static const size_t PLAY_DRAW_SHOWN = 0x7bc;  // (+0x76c) + 0x50, as 0x11a0ce
static const size_t J_SCORE = 0x40, J_CHAIN = 0x4c, J_MAX_CHAIN = 0x50, J_CRITICAL = 0x54,
                    J_NEAR = 0x58, J_ERROR = 0x5c;

// (parser 0x1884f0) 4 charts only: NOV ADV EXH INF, no MXM.
static const size_t E_ID = 0x00, E_VERSION = 0x04, E_INF_VER = 0x08, E_LEVELS = 0x38,
                    E_ASCII = 0x60, E_TITLE = 0xa0, E_TITLE_YOMI = 0x140, E_ARTIST = 0xe0,
                    E_ARTIST_YOMI = 0x180, E_ILLUSTRATOR = 0x1c0, E_EFFECTOR = 0x340,
                    E_BPM_MIN = 0x1c, E_BPM_MAX = 0x20;
static const size_t E_ASCII_SZ = 0x40, E_TITLE_SZ = 0x40, E_ARTIST_SZ = 0x60, E_TITLE_YOMI_SZ = 0x40,
                    E_ARTIST_YOMI_SZ = 0x40, E_ILLUSTRATOR_SZ = 0x60, E_EFFECTOR_SZ = 0x40;
static const int DRAW_RANGE = 8;
static const bool kHasFolders = false;
static const char* kBuildName = "GRAVITY WARS (KFC-2016121200)";
static const char* kBuildKey = "gravity_wars";
// Player name: the game-load reply buffer [0x81455d8] + 0x80 (memset at each load, 0x1d10d0), name +0x11.
static const uint32_t RVA_PLAYER_PTR = 0x81455d8, RVA_PTR_SITE = 0x1d10d3, RVA_NAME_CHECK = 0x1d1171;
static const bool kNameClearedOnReset = false;  // the load reply stays until the next load
static const uint8_t kPtrOp[] = {0x8B, 0x35}, kNameCheck[] = {0x8D, 0x4E, 0x11};
static const size_t PLAYER_NAME_OFF = 0x80 + 0x11;
static const uint32_t RVA_ENTRY_VTABLE = 0x27656c, RVA_ENTRY_UPDATE = 0xe4cf0;
static const TimingKind kTimingKind = TimingKind::Dropdown;
// Laser colours: 0x114f40 (called at 0x11228e, object in esi) copies settings 2 / 3 to
// +0x2a8 / +0x2ac at the song's start; read back through 0x1c770 (+0x2a8 + side*4).
static const uint32_t RVA_CALL_LASER_COPY = 0x11228e, RVA_LASER_COPY = 0x114f40;
static const size_t LASER_OBJ_COLOR = 0x2a8;
// ChangeDifficulty: list in esi, push +-1, ret 4 -> al (as HH).
static const uint32_t RVA_CHANGE_DIFF = 0x9d140;
static const uint8_t kChangeDiffBytes[] = {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x85, 0xED, 0x0F};
// Timing: as HH. 0x1236e0: [0x2fa298] from ms [0x3174c0]. Draw total [0x8143d28] =
// [0x8143d10] (drawadjtime) + [0x8143d18] + player [0x8143d20] (0x114770 / 0x1147c0).
// Folder menu (FX-L / FX-R tap; handler 0x13dbd0, scene in ebp). Menu object [scene+0xe4]:
// folder under the cursor +0x74, ids +0x78, count +0xf8. Every step rebuilds the list (0x9cc80)
// with the sort order [scene+0xe8]+0x4c. Folder id 0 = ALL; order 3 = hit chart (shows only
// some songs), 0 = title. The order's label is the clip [scene+0xf0] (vtable +0x20 sets it).
static const size_t SCENE_FOLDERS = 0xe4, FOLDER_CUR = 0x74, FOLDER_IDS = 0x78, FOLDER_COUNT = 0xf8;
static const size_t SCENE_SORT = 0xe8, SORT_ORDER = 0x4c, SORT_MARKED = 0x50, SCENE_SORT_LABEL = 0xf0;
static const uint32_t RVA_STR_SORT_TITLE = 0x29eb18;  // "sel_title"
static const uint32_t RVA_FX_TAP = 0x8799d69, RVA_FX_TAP_TEST = 0x13d57a;
static const uint32_t RVA_CALL_MENU_KNOB = 0x13dd81, RVA_CALL_MENU_KNOB_L = 0, RVA_CALL_MENU_KNOB_2 = 0x13dc1d;
static const uint32_t RVA_CALL_MENU_FX = 0x13dd98, RVA_FX_PRESSED = 0x41bd0;
// "Is this chart on the wheel" (entry in eax, chart in esi -> al), used by the list builder.
static const uint32_t RVA_CHART_STATE = 0x158aa0;
static const uint8_t kChartStateBytes[] = {0x57, 0x8B, 0xF8, 0x6A, 0x04, 0x6A, 0x00, 0x8B, 0xC6, 0xE8};
static const uint32_t RVA_FRAME_CONV = 0x1236e0, RVA_FRAME_VAR = 0x2fa298, RVA_AUDIO_MS = 0x3174c0;
static const uint32_t RVA_DRAW_BASE = 0x8143d10, RVA_DRAW_T2 = 0x8143d18, RVA_DRAW_PLAYER = 0x8143d20,
                      RVA_DRAW_TOTAL = 0x8143d28;
static const int kDiffCount = 4;
static const bool kVersionMinus1 = true, kHasInfVer = true;
static const bool kListStateIsBusy = false;
#elif SDVX_II
// INFINITE INFECTION (KFC-2014102200, 32-bit, soundvoltex.dll 2014-10-15). RVAs. The track
// select works like GW's, but MoveCursor takes the list in eax, and there is no option
// storage the panel can use (hi-speed and rate style live in the profile; no other play
// options, no timing adjustment): the Option screen is off, the track card stays.
static const uint32_t kTimeDateStamp = 0x543E7D0C;
static const uint32_t kSizeOfImage = 0xA064000;

static const uint32_t RVA_CALL_MOVECURSOR = 0xa55f8;   // browse handler 0xa5420: call MoveCursor
static const uint32_t RVA_MOVECURSOR = 0x46dd0;        // (list in eax; delta, skip on the stack), ret 8
static const uint32_t RVA_CALL_KNOB = 0xa5523;         // edi = KnobDelta(1, 0, 1); scene in ebp
static const uint32_t RVA_CALL_KNOB_L = 0xa5513;       // esi = KnobDelta(0, 1, 0): difficulty
static const uint32_t RVA_KNOB = 0x200d0;              // cdecl (knob, arg2, accel)
static const uint32_t RVA_PRED_MENU = 0xa3a50;         // () -> al: a menu has the knob
static const uint32_t RVA_PRED_START = 0x1ff00;        // () -> al: START pressed this frame
static const uint32_t RVA_PRED_OVERLAY = 0x38ee0;      // ([scene+0xcc] in eax) -> al
static const uint32_t RVA_MODE_OF = 0x4a8d0;           // ([scene+0xe0] in eax) -> eax; 1 = the list at +0xdc has the knob
static const size_t SCENE_OVERLAY = 0xcc, SCENE_MODE = 0xe0;
static const int kModeOtherList = 1;
static const uint32_t RVA_GET_MUSICDB = 0xbfd00;       // cdecl () -> CMusicInfoGameData*
static const uint32_t RVA_PLAY_VTABLE = 0x14a11c;      // cSGame2
static const int PLAY_UPDATE_SLOT = 2;                 // -> 0x8ccd0, __thiscall (scene)
static const uint32_t RVA_PLAY_UPDATE = 0x8ccd0;
static const uint32_t RVA_JUDGE_NEAR = 0x89a20;        // (judge in eax, timing in ecx)
static const uint32_t RVA_CALL_NEAR_CHIP = 0x85052, RVA_CALL_NEAR_LONG = 0x85751;
static const uint32_t RVA_LIST_STATE_IDLE = 0xb1a20;   // here: the state in which MoveCursor refuses (0x4c930)

static const uint8_t kMoveCursorPrologue[] = {0x8b, 0x54, 0x24, 0x04, 0x83, 0xec, 0x0c, 0x57, 0x8b, 0xf8};
static const uint8_t kKnobPrologue[] = {0x8b, 0x44, 0x24, 0x04, 0x83, 0xe8, 0x00, 0x74, 0x34};
static const uint8_t kPredMenuBytes[] = {0xe8};
static const uint8_t kPredStartBytes[] = {0x6a, 0x03, 0xe8};
static const uint8_t kPredOverlayBytes[] = {0x80, 0x78, 0x5a, 0x00, 0x75};
static const uint8_t kModeOfBytes[] = {0x83, 0xec, 0x24, 0x56, 0x57, 0x8b, 0xf8, 0x8b, 0xb7, 0x98, 0x00, 0x00, 0x00};
static const uint8_t kPlayUpdateBytes[] = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x18, 0x53};
static const uint8_t kJudgeNearBytes[] = {0x80, 0xb8, 0x50, 0x01, 0x00, 0x00, 0x00, 0x75};

static const size_t SCENE_LIST = 0xd8;
static const size_t LIST_STATE_FN = 0x18;
static const size_t LIST_VEC_BEGIN = 0xa4;
static const size_t LIST_VEC_END = 0xa8;
static const size_t LIST_CURSOR = 0xb0;
static const size_t LIST_CUR_KEY = 0x8c;
static const size_t PANEL_SIZE = 8;
static const size_t PANEL_MUSIC_ID = 0;
static const size_t PANEL_DIFF = 4;

// Same container as GW (GetByIndex 0xc27d0), entries of 0x3bc.
static const size_t DB_ENTRIES = 0x04, DB_COUNT = 0x1008, DB_OVR_ENTRIES = 0x1010, DB_OVR_INDEX = 0x1014;
static const int DB_MAX_ID = 0x400;
static const size_t ENTRY_SIZE = 0x3bc;

// No option storage is used on II; these only keep the shared code compiling.
static const size_t PO_HISPEED = 0x00, PO_LANESPEED = 0x04, PO_RATE = 0x08, PO_ARS = 0x0c, PO_NOTES = 0x10,
                    PO_EL_POS = 0x14, PO_DRAW = 0x18, PO_COLOR_L = 0x1c, PO_COLOR_R = 0x20;
static const size_t PLAY_SPEED_OBJ = 0x04;  // judge object (score, counts)
static const size_t PLAY_SPEED = 0x1b0;     // unused on II
static const size_t PLAY_STATE_OBJ = 0x08;
static const size_t PLAY_DRAW_SHOWN = 0x7d0;  // unused on II
static const size_t J_SCORE = 0x44, J_CHAIN = 0x50, J_MAX_CHAIN = 0x54, J_CRITICAL = 0x58,
                    J_NEAR = 0x5c, J_ERROR = 0x60;

// (parser 0xc1b40) 4 charts, version stored as is (not minus 1), no inf_ver: the 4th
// chart is always INF.
static const size_t E_ID = 0x00, E_VERSION = 0x04, E_INF_VER = 0x00, E_LEVELS = 0x34,
                    E_ASCII = 0x5c, E_TITLE = 0x9c, E_TITLE_YOMI = 0x13c, E_ARTIST = 0xdc,
                    E_ARTIST_YOMI = 0x17c, E_ILLUSTRATOR = 0x1bc, E_EFFECTOR = 0x2bc,
                    E_BPM_MIN = 0x18, E_BPM_MAX = 0x1c;
static const size_t E_ASCII_SZ = 0x40, E_TITLE_SZ = 0x40, E_ARTIST_SZ = 0x60, E_TITLE_YOMI_SZ = 0x40,
                    E_ARTIST_YOMI_SZ = 0x40, E_ILLUSTRATOR_SZ = 0x40, E_EFFECTOR_SZ = 0x40;
static const int DRAW_RANGE = 8;
static const bool kHasFolders = false;
static const char* kBuildName = "INFINITE INFECTION (KFC-2014102200)";
static const char* kBuildKey = "infinite_infection";
// Player name: load reply [0x5bd42dc] + 0x80 (0xe5ac0), name +0x11.
static const uint32_t RVA_PLAYER_PTR = 0x5bd42dc, RVA_PTR_SITE = 0xe5bf3, RVA_NAME_CHECK = 0xe5c91;
static const bool kNameClearedOnReset = false;  // the load reply stays until the next load
static const uint8_t kPtrOp[] = {0x8B, 0x35}, kNameCheck[] = {0x8D, 0x4E, 0x11};
static const size_t PLAYER_NAME_OFF = 0x80 + 0x11;
static const uint32_t RVA_ENTRY_VTABLE = 0x133f5c, RVA_ENTRY_UPDATE = 0x7b4e0;
static const TimingKind kTimingKind = TimingKind::Toggle;
// ChangeDifficulty 0x47150: list in esi, push +-1, ret 4 -> al.
static const uint32_t RVA_CHANGE_DIFF = 0x47150;
static const uint8_t kChangeDiffBytes[] = {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x8B, 0xCE, 0xE8};
// Timing: 0x941f0: [0x171b24] from ms [0x189250] (as HH). Judging subtracts a fixed 3
// frames (0x84f1d); no player offsets. Draw total [0x5bd3000] (read by the note drawing
// 0x825e0 / 0x84590 as frame + total) = drawadjtime [0x5bd2ff0] + int [0x5bd2ff8] (0x89990/0x899b0).
// Folder tabs: an FX-L / FX-R tap steps the tab in the browse handler itself (0xa572a: 0x4a870,
// tabs object in edi, step in eax -> al) and the list is rebuilt in the same frame. Tabs object
// [scene+0xe0]: ids +0x74, count +0x94, current +0x98. Sort order [scene+0xe4]+0x4c, its label
// clip [scene+0xec]. Tab id 0 = ALL, order 3 = hit chart, 0 = title (as GW).
static const size_t SCENE_FOLDERS = 0xe0, FOLDER_CUR = 0x98, FOLDER_IDS = 0x74, FOLDER_COUNT = 0x94;
static const size_t SCENE_SORT = 0xe4, SORT_ORDER = 0x4c, SCENE_SORT_LABEL = 0xec;
static const uint32_t RVA_STR_SORT_TITLE = 0x14bf2c;  // the label the game uses for order 0 (0xa38b0)
static const uint32_t RVA_FX_TAP = 0x6397bc1, RVA_FX_TAP_TEST = 0xa5493;
static const uint32_t RVA_CALL_TAB_STEP = 0xa572a, RVA_TAB_STEP = 0x4a870;
// "Is this chart on the wheel" (entry in eax, chart in esi -> al), used by the list builder.
static const uint32_t RVA_CHART_STATE = 0xab5c0;
static const uint8_t kChartStateBytes[] = {0x57, 0x8B, 0xF8, 0x6A, 0x04, 0x6A, 0x00, 0x8B, 0xC6, 0xE8};
static const uint32_t RVA_FRAME_CONV = 0x941f0, RVA_FRAME_VAR = 0x171b24, RVA_AUDIO_MS = 0x189250;
static const uint32_t RVA_DRAW_BASE = 0x5bd2ff0, RVA_DRAW_INT = 0x5bd2ff8, RVA_DRAW_TOTAL = 0x5bd3000;
static const int kDiffCount = 4;
static const bool kVersionMinus1 = false, kHasInfVer = false;
static const bool kListStateIsBusy = true;
// In-song hi-speed (START + knob; play update 0x8cd69..0x8ce3a): a knob controller at
// scene+0x48 {+0xc min, +0x10 max, +0x18 value}, 256 = x1.0. Each frame the game copies
// value / 16 to judge+0xe8 (16 = x1.0; unless judge+0xee). With START held it raises max to 0x600
// (x6.0) and writes 0x60 to judge+0x18.
static const size_t HS_CTRL = 0x48, HS_JUDGE = 0xe8, HS_LOCK = 0xee, HS_JUDGE_CAP = 0x18;
static const int HS_CAP = 0x600, HS_CAP_J = 0x60;
#else
// BOOTH (32-bit, soundvoltex.dll 2013-04-25). RVAs. A different, older
// engine: music_db.xml has only kana readings (titles are images), the song table is a
// static array, and the track select is a wheel object with no MoveCursor call to borrow.
// The jump reuses the wheel's own "the other cabinet picked this song" path (matching
// play): on idle frames the wheel asks a queue (0x4b5e0) for a message {player, music id,
// flags}; for a message from this cabinet it puts the cursor on that song (0x46333..).
static const uint32_t kTimeDateStamp = 0x517913B7;
static const uint32_t kSizeOfImage = 0x919B000;

static const uint32_t RVA_CALL_MSG = 0x46342;          // wheel update 0x46110 (ebp = wheel), idle state 4
static const uint32_t RVA_MSG = 0x4b5e0;               // (queue in eax, buffer on the stack) -> al, ret 4
static const uint32_t RVA_SELF_ID = 0x6af70;           // __thiscall (ecx = [0x54327a8]) -> player id
static const uint32_t RVA_SELF_OBJ = 0x54327a8;
static const uint32_t RVA_DIFF_UP = 0x494b0;           // __stdcall (wheel): next chart (as BT)
static const uint32_t RVA_DIFF_DOWN = 0x49740;         // __stdcall (wheel): previous chart
// After the message has put the cursor on the song, the wheel always decides it (0x463e4..:
// "ms_decide" 0x491f0, then state 0xd 0x49aa0) - matching play starts both cabinets together.
// The panel only wants the cursor there: the call at 0x463df (0x447a0, the last step of the
// cursor placement) is patched so it can return to 0x4675e instead, where both decide
// branches join (ebp / esp as at 0x463e4; the code there uses only those).
static const uint32_t RVA_CALL_PLACED = 0x463df;       // call 0x447a0 (mov byte [eax+0x1ac], 1)
static const uint32_t RVA_PLACED_FN = 0x447a0;
static const uint32_t RVA_AFTER_DECIDE = 0x4675e;
static const uint32_t RVA_STEP_NEXT = 0x48d40;         // __stdcall (wheel): one knob step right
static const uint32_t RVA_STEP_PREV = 0x48fa0;         // __stdcall (wheel): one knob step left
static const uint32_t RVA_STR_SELECTED = 0xd55b8;      // "selected_music" (cursor animation)
static const uint32_t RVA_GET_MUSICDB = 0x4c270;       // cdecl () -> object {int on_wheel; int all; ...}
static const uint32_t RVA_TABLE_ALL = 0x52acb98;       // music_db.xml as loaded (0x4c2d0), [db+4] entries
static const uint32_t RVA_TABLE_WHEEL = 0x5128b98;     // the songs on the wheel (copied by 0x4dbf0), [db+0]
static const uint32_t RVA_PLAY_VTABLE = 0xd6f34;       // cSGame2
static const int PLAY_UPDATE_SLOT = 2;                 // -> 0x570c0, __thiscall (scene)
static const uint32_t RVA_PLAY_UPDATE = 0x570c0;
static const uint32_t RVA_LIST_STATE_IDLE = 0;         // unused

static const uint8_t kCallMsgBytes[] = {0xe8, 0x99, 0x52, 0x00, 0x00, 0x84, 0xc0};
static const uint8_t kMsgBytes[] = {0x83, 0xec, 0x08, 0x83, 0x78, 0x1c, 0x00, 0x56, 0x57};
static const uint8_t kSelfIdBytes[] = {0x8b, 0x81, 0x30, 0x05, 0x00, 0x00};
static const uint8_t kDiffStepBytes[] = {0x83, 0xec, 0x10, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x1c, 0x56};
static const uint8_t kPlacedBytes[] = {0x8d, 0x85, 0xf8, 0x05, 0x00, 0x00, 0xe8};  // lea eax, [ebp+0x5f8]; call
static const uint8_t kAfterDecideBytes[] = {0x8b, 0x95, 0xbc, 0x05, 0x00, 0x00};
static const uint8_t kStepBytes[] = {0x83, 0xec, 0x08, 0x53, 0x8b, 0x5c, 0x24, 0x10};
static const uint8_t kPlayUpdateBytes[] = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x10, 0x53};

// The wheel (0x7a8 bytes, made by 0x45760): +0xc count, +0x14 cursor slot, +0x18 [0x100]
// slot -> wheel index, +0x538 state (4 = idle), +0x5cc chart shown (0..2).
static const size_t W_COUNT = 0x0c /* shown */, W_TOTAL = 0x10 /* all */, W_SLOT = 0x14, W_MAP = 0x18, W_STATE = 0x538, W_DIFF = 0x5cc;
// What the knob code sets around a step (0x464ac..0x464f7): scroll speed (1 = one tick),
// "moved" flag, the cursor layer (its +8 is the afp layer) and the idle frame count that
// starts the song preview after a few frames (0x4679a).
static const size_t W_SPEED = 0x5c8, W_MOVED = 0x5d7, W_LAYER = 0x5bc, W_IDLE_FRAMES = 0x41c;

// Song entries, 0x1840 bytes: id 0, label 4, title_yomigana 0x104, artist_yomigana 0x204,
// ascii 0x304 (all [0x100]), bpm_max / bpm_min float 0x404 / 0x408, difnum int[3] 0x514
// (as in the xml), texture names (jacket/artist/illust/effect images) from 0xa34.
static const size_t ENTRY_SIZE = 0x1840;
static const size_t E_ID = 0x00, E_VERSION = 0x00, E_INF_VER = 0x00, E_LEVELS = 0x514,
                    E_ASCII = 0x304, E_TITLE = 0x104, E_TITLE_YOMI = 0x104, E_ARTIST = 0x204,
                    E_ARTIST_YOMI = 0x204, E_ILLUSTRATOR = 0, E_EFFECTOR = 0,
                    E_BPM_MIN = 0x408, E_BPM_MAX = 0x404;
static const size_t E_ASCII_SZ = 0x100, E_TITLE_SZ = 0x100, E_ARTIST_SZ = 0x100, E_TITLE_YOMI_SZ = 0x100,
                    E_ARTIST_YOMI_SZ = 0x100, E_ILLUSTRATOR_SZ = 0, E_EFFECTOR_SZ = 0;
static const size_t DB_ENTRIES = 0, DB_COUNT = 4, DB_OVR_ENTRIES = 0, DB_OVR_INDEX = 0;
static const int DB_MAX_ID = 0x400;

// Unused on BOOTH; they keep the shared code compiling.
static const size_t SCENE_LIST = 0, LIST_STATE_FN = 0, LIST_VEC_BEGIN = 0, LIST_VEC_END = 0, LIST_CURSOR = 0,
                    LIST_CUR_KEY = 0, PANEL_SIZE = 8, PANEL_MUSIC_ID = 0, PANEL_DIFF = 4;
static const size_t PO_HISPEED = 0x00, PO_LANESPEED = 0x04, PO_RATE = 0x08, PO_ARS = 0x0c, PO_NOTES = 0x10,
                    PO_EL_POS = 0x14, PO_DRAW = 0x18, PO_COLOR_L = 0x1c, PO_COLOR_R = 0x20;
static const size_t PLAY_SPEED_OBJ = 0x04;  // judge object
static const size_t PLAY_SPEED = 0, PLAY_STATE_OBJ = 0x08, PLAY_DRAW_SHOWN = 0;
// judge (0x55af0 / 0x55c70 / 0x55c90 / 0x55cd0): score +0x30, chain +0x38, max +0x3c,
// CRITICAL +0x40, NEAR +0x44, ERROR +0x48. NEAR gets no timing: no EARLY/LATE.
static const size_t J_SCORE = 0x30, J_CHAIN = 0x38, J_MAX_CHAIN = 0x3c, J_CRITICAL = 0x40,
                    J_NEAR = 0x44, J_ERROR = 0x48;
static const int DRAW_RANGE = 8;
static const bool kHasFolders = false;
static const char* kBuildName = "BOOTH (soundvoltex.dll 2013-04-25)";
static const char* kBuildKey = "booth";
// Player name: load reply [0x5433874] + 0x58 (0x890b0), name +0x11.
static const uint32_t RVA_PLAYER_PTR = 0x5433874, RVA_PTR_SITE = 0x89170, RVA_NAME_CHECK = 0x891c6;
static const bool kNameClearedOnReset = false;  // the load reply stays until the next load
static const uint8_t kPtrOp[] = {0x8B, 0x35}, kNameCheck[] = {0x8D, 0x46, 0x11};
static const size_t PLAYER_NAME_OFF = 0x58 + 0x11;
static const uint32_t RVA_ENTRY_VTABLE = 0xc65e4, RVA_ENTRY_UPDATE = 0x3c680;
static const TimingKind kTimingKind = TimingKind::Toggle;
// Timing: the song frame (judge+0x94) follows QueryPerformanceCounter since the song's
// start (0x55af0 reads it at 0x55b57 through 0x7dbc0). Judging subtracts a fixed 3 frames.
// The scroll position for the current frame is 0x53470 (edx = frame, esi = segment
// cache, ctx on the stack, ret 4 -> st0), called at 0x52878.
static const uint32_t RVA_CALL_QPC = 0x55b57, RVA_QPC = 0x7dbc0;
static const uint32_t RVA_CALL_SCROLL = 0x52878, RVA_SCROLL = 0x53470;
static const uint8_t kQpcBytes[] = {0x83, 0xec, 0x0c, 0x8d, 0x04, 0x24, 0x50, 0xff, 0x15};
static const uint8_t kScrollBytes[] = {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x8b, 0x83, 0xb4, 0x3b, 0x00, 0x00};
// In-song hi-speed (START + knob; play update 0x5716d..0x57233), as on II: controller at
// scene+0x14, value / 16 -> judge+0x7c (unless judge+0x82). START held raises max to 0x300
// (x3.0; 0x500 = x5.0 when the controller at scene+0x18 is at 0x20) and writes judge+0x18.
static const size_t HS_CTRL = 0x14, HS_JUDGE = 0x7c, HS_LOCK = 0x82, HS_JUDGE_CAP = 0x18;
static const int HS_CAP = 0x300, HS_CAP_J = 0x30;
static const int kDiffCount = 3;
static const bool kVersionMinus1 = false, kHasInfVer = false;
static const bool kListStateIsBusy = false;
#endif

#if SDVX_GW || SDVX_II || SDVX_BT
using MoveCursorFn = uint8_t(GSTD*)(void* list, int delta, uint32_t skip);
#else
using MoveCursorFn = uint8_t(GSTD*)(void* list, int delta, uint32_t skip, uint32_t force);
#endif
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
// GW: writes the snapshot returned by get_player_setting back to the game (else unset).
static void (*commit_player_setting)(int* po) = nullptr;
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
// Laser colours during a song (VW / HH / GW): the object the game copied them into.
static std::atomic<void*> g_laser_obj{nullptr};
static std::atomic<bool> g_laser_live{false};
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

[[maybe_unused]] static RawSong read_entry(const uint8_t* en) {
    RawSong r;
    r.id = *(const int*)(en + E_ID);
    copy_field(r.ascii, en + E_ASCII, E_ASCII_SZ);
    copy_field(r.title, en + E_TITLE, E_TITLE_SZ);
    copy_field(r.artist, en + E_ARTIST, E_ARTIST_SZ);
    copy_field(r.title_yomi, en + E_TITLE_YOMI, E_TITLE_YOMI_SZ);
    copy_field(r.artist_yomi, en + E_ARTIST_YOMI, E_ARTIST_YOMI_SZ);
    r.version = *(const int*)(en + E_VERSION) - (kVersionMinus1 ? 0 : 1);
    r.inf_ver = kHasInfVer ? *(const int*)(en + E_INF_VER) : -1;
    r.bpm_min = *(const int*)(en + E_BPM_MIN);
    r.bpm_max = *(const int*)(en + E_BPM_MAX);
    for (int d = 0; d < 5; d++) {
        r.levels[d] = -1;
        r.illustrator[d][0] = r.effector[d][0] = 0;
        if (d >= kDiffCount) continue;  // GW: no MXM slot (the next field is the price)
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
#elif SDVX_BT
// BOOTH: the static table as music_db.xml was loaded. bpm are floats, difnum as written.
static bool read_db(const uint8_t* db, std::map<int, RawSong>& out) {
    const uint8_t* entries = (const uint8_t*)(g_base + RVA_TABLE_ALL);
    int n = *(const int*)(db + DB_COUNT);
    if (n < 0 || n > 0x400) return false;
    for (int i = 0; i < n; i++) {
        const uint8_t* en = entries + (size_t)i * ENTRY_SIZE;
        RawSong r{};
        r.id = *(const int*)(en + E_ID);
        if (r.id <= 0) continue;
        copy_field(r.ascii, en + E_ASCII, sizeof(r.ascii));
        copy_field(r.title, en + E_TITLE_YOMI, sizeof(r.title));
        copy_field(r.title_yomi, en + E_TITLE_YOMI, sizeof(r.title_yomi));
        copy_field(r.artist, en + E_ARTIST_YOMI, sizeof(r.artist));
        copy_field(r.artist_yomi, en + E_ARTIST_YOMI, sizeof(r.artist_yomi));
        r.version = 0;  // shown as 1
        r.inf_ver = -1;
        r.bpm_max = (int)(*(const float*)(en + E_BPM_MAX) * 100.0f + 0.5f);
        r.bpm_min = (int)(*(const float*)(en + E_BPM_MIN) * 100.0f + 0.5f);
        for (int d = 0; d < 5; d++) {
            int lv = d < kDiffCount ? *(const int*)(en + E_LEVELS + 4 * d) : 0;
            r.levels[d] = lv > 0 ? lv - 1 : -1;
        }
        out[r.id] = r;
    }
    return true;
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

#if SDVX_BT
// Half-width katakana (and ASCII) to the full-width forms, for display.
static std::wstring full_width(const std::wstring& w) {
    if (w.empty()) return w;
    int n = LCMapStringEx(L"ja-JP", LCMAP_FULLWIDTH | LCMAP_KATAKANA, w.c_str(), (int)w.size(), nullptr, 0, nullptr,
                          nullptr, 0);
    if (n <= 0) return w;
    std::wstring o(n, L'\0');
    LCMapStringEx(L"ja-JP", LCMAP_FULLWIDTH | LCMAP_KATAKANA, w.c_str(), (int)w.size(), &o[0], n, nullptr, nullptr, 0);
    return o;
}
#endif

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
#if SDVX_BT
        s.title = full_width(s.title);  // BOOTH has no title text, only the reading
        s.artist = full_width(s.artist);
#endif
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
    bool at = *(uintptr_t*)(v.list + LIST_STATE_FN) == g_base + RVA_LIST_STATE_IDLE;
    return kListStateIsBusy ? !at : at;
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
enum class Phase { Idle, Find, PressStart, WaitOpen, FolderMenu, FolderDone };

static std::mutex g_jump_mutex;
static Phase g_phase = Phase::Idle;
static int g_target = 0;
static ULONGLONG g_t0 = 0, g_phase_t = 0;
static int g_tries = 0;
[[maybe_unused]] static int g_menu_step = 0;          // folder menu: 0 not turned yet, 1 turned this frame, 2 done, close it
static bool g_folders_live = false;  // the folder hooks are installed (HH / GW / II)
static JumpResult g_result = JumpResult::None;
static int g_result_id = 0;

static std::atomic<ULONGLONG> g_last_seen{0};
#if SDVX_HH
static uint8_t* volatile g_stub_scene = nullptr;  // written by the call-site stubs
#endif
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
    // on the way to the ALL folder for another song: go on, with the new target
    if (g_phase != Phase::FolderMenu && g_phase != Phase::FolderDone) g_phase = Phase::Find;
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
            return kHasFolders || g_folders_live ? L"Not available (locked or hidden)"
                               : L"Not in the list (locked, or hidden by the sort/filter)";
        case JumpResult::Timeout: return L"Timed out (open the music select screen)";
        case JumpResult::Failed: return L"Could not open the ALL folder";
    }
    return L"";
}

// Charts the player can select, per song id.
[[maybe_unused]] static const int kPlayableMax = 0x800;
static std::atomic<uint8_t> g_playable[kPlayableMax];
static std::atomic<bool> g_playable_known{false};
static std::atomic<int> g_playable_rev{0};
int playable_charts(int id) {
    if (!g_playable_known.load() || id <= 0 || id >= kPlayableMax) return -1;
    return g_playable[id].load();
}
int playable_revision() { return g_playable_rev.load(); }
static std::atomic<uint8_t> g_marked[kPlayableMax];  // charts on the wheel that the game itself shows with a lock
int lock_marked_charts(int id) {
    if (!g_playable_known.load() || id <= 0 || id >= kPlayableMax) return 0;
    return g_marked[id].load();
}
[[maybe_unused]] static std::atomic<int> g_playable_gen{0};  // new session: a check under way is thrown away

static ULONGLONG select_seen() { return std::max(g_last_seen.load(), g_optwin_seen.load()); }
bool in_music_select() { return GetTickCount64() - select_seen() < 1000; }
static bool in_play();
// On track select: the song under the cursor. During a song: the song that was picked.
int current_music_id() { return (in_music_select() || in_play() || in_result()) ? g_cur_id.load() : -1; }
int current_difficulty() { return (in_music_select() || in_play() || in_result()) ? g_cur_diff.load() : -1; }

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
static std::atomic<ULONGLONG> g_entry_seen{0};  // last frame of the card entry screen (session_poll)
// After a song, until track select (or a new session's entry screen) comes back: the result
// screen and what follows it. The track card keeps the last song's counts.
bool in_result() {
    ULONGLONG p = g_play_seen.load();
    return p && !in_play() && p >= select_seen() && p > g_entry_seen.load() && !in_music_select() &&
           GetTickCount64() - p < 15 * 60 * 1000;
}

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
        case Opt::ColorL:
        case Opt::ColorR: {
            if (!g_laser_live.load()) return;
            int side = o == Opt::ColorR ? 1 : 0, nv = clampi(v, 0, 3);
            int& cur = po[(side ? PO_COLOR_R : PO_COLOR_L) / 4];
#if SDVX_BT || SDVX_II
            (void)cur; (void)nv;
            return;
#else
            // only touch the object if it still holds the colour the game copied in
            auto* obj = (uint8_t*)g_laser_obj.load();
            int* live = obj ? (int*)(obj + LASER_OBJ_COLOR + side * 4) : nullptr;
            if (live && *live == cur) *live = nv;
            else logf("play: laser colour %d will apply from the next song", side);
            cur = nv;
            break;
#endif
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
#if SDVX_GW
    o.ars_available = false;  // GRAVITY WARS has no ARS and no random/mirror option
    o.notes_available = false;
#endif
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
#if SDVX_BT
    st.has_early_late = false;
#endif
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
    st.result = in_result();
    if (!(in_play() && g_play_seen.load() >= select_seen()) && !st.result) st.valid = false;
    return st;
}

#if SDVX_II || SDVX_BT
// The in-song hi-speed knob controller (START + knob), game thread.
static void hs_play(uint8_t* scene) {
    uint8_t* ctrl = *(uint8_t**)(scene + HS_CTRL);
    uint8_t* j = *(uint8_t**)(scene + PLAY_SPEED_OBJ);
    std::vector<std::pair<Opt, int>> q;
    {
        std::lock_guard<std::mutex> lk(g_opt_mutex);
        q.swap(g_opt_queue);
    }
    if (!ctrl || !j) return;
    int& lo = *(int*)(ctrl + 0xc);
    int& hi = *(int*)(ctrl + 0x10);
    int& val = *(int*)(ctrl + 0x18);
    for (auto& e : q) {
        if (e.first != Opt::HiSpeed) continue;
        if (hi < HS_CAP) {  // as the game does when START is first held
            *(int*)(j + HS_JUDGE_CAP) = HS_CAP_J;
            hi = HS_CAP;
        }
        int v = (e.second * 256 + 5) / 10;  // x10 -> controller units (256 = x1.0; judge gets /16)
        val = clampi(v, lo, hi);
        if (!*(uint8_t*)(j + HS_LOCK)) *(int*)(j + HS_JUDGE) = val / 16;
    }
    GameOptions o;
    o.valid = true;
    o.in_play = true;
    o.hs_only = true;
    o.hs_lo = std::max(1, (lo * 10 + 255) / 256);
    o.hs_hi = std::max(o.hs_lo + 1, (std::max(hi, HS_CAP) * 10) / 256);
    o.hispeed_x10 = (*(int*)(j + HS_JUDGE) * 10) / 16;  // as the game shows it (0x8d36a / 0x57593)
    std::lock_guard<std::mutex> lk(g_opt_mutex);
    g_opts = o;
}
#endif

// ---------------------------------------------------------------------------
// Local ms timing (32-bit builds). Both values are latched when a song starts, except the
// draw offset, which follows the panel during the song. Nothing is written to the profile.
//   clock:  the song clock runs audio_ms behind the music (hits are judged later);
//   draw:   notes are drawn at clock + (audio_ms - draw_ms), i.e. draw_ms behind the music.
// ---------------------------------------------------------------------------
static std::atomic<int> g_lat_audio{0};
static std::atomic<bool> g_lat_custom{false};
static std::atomic<bool> g_timing_live{false};  // the clock hook is installed
[[maybe_unused]] static bool g_draw_written = false;
bool laser_colors_in_play() { return g_laser_live.load(); }
// Hidden when the clock hook couldn't be installed.
const char* build_key() { return kBuildKey; }
TimingKind timing_kind() {
    if (!g_timing_live) return TimingKind::None;
    return kTimingKind;
}
#if SDVX_BT
static volatile double g_bt_draw_adj = 0;  // frames, used by the scroll hook
#endif

// The clock shift in ms, only while a song is running.
[[maybe_unused]] static int clock_shift_ms() { return GetTickCount64() - g_play_seen.load() < 500 ? g_lat_audio.load() : 0; }

static void timing_play(bool new_song) {
    if (!g_timing_live.load()) return;  // the clock hook isn't installed: leave the game's draw offset alone
    if (new_song) {
        timing::Values v = timing::ready() ? timing::get() : timing::Values();
        g_lat_custom = v.custom && g_timing_live.load();
        g_lat_audio = g_lat_custom.load() ? v.audio_ms : 0;
        if (g_lat_custom.load()) logf("timing: song start, audio %+d ms, draw %+d ms", v.audio_ms, v.draw_ms);
    }
    bool custom = g_lat_custom.load();
    int draw = custom ? timing::get().draw_ms : 0;
    double adj = (g_lat_audio.load() - draw) * 60.0 / 1000.0;  // frames
#if SDVX_BT
    g_bt_draw_adj = custom ? adj : 0.0;
#elif SDVX_II
    double& total = *(double*)(g_base + RVA_DRAW_TOTAL);
    double base = *(double*)(g_base + RVA_DRAW_BASE) + *(int*)(g_base + RVA_DRAW_INT);
    if (custom) {
        total = base + adj;
        g_draw_written = true;
    } else if (g_draw_written) {
        total = base;
        g_draw_written = false;
    }
#else
    // HH / GW: in custom mode the player's own draw setting is left out (not changed).
    double& total = *(double*)(g_base + RVA_DRAW_TOTAL);
    double base = *(double*)(g_base + RVA_DRAW_BASE) + *(double*)(g_base + RVA_DRAW_T2);
    if (custom) {
        total = base + adj;
        g_draw_written = true;
    } else if (g_draw_written) {
        total = base + *(double*)(g_base + RVA_DRAW_PLAYER);
        g_draw_written = false;
    }
#endif
}

// Called every frame during a song (game thread), before the game's own update.
static int GFAST hk_play_update(void* scene, void* edx) {
    ULONGLONG now = GetTickCount64();
    bool new_song = now - g_play_seen.load() > 1000;
    g_play_seen = now;
    timing_play(new_song);
    read_stats(scene);
    int* po = get_player_setting ? get_player_setting() : nullptr;
    if (po) {
        std::vector<std::pair<Opt, int>> q;
        {
            std::lock_guard<std::mutex> lk(g_opt_mutex);
            q.swap(g_opt_queue);
        }
        for (auto& e : q) apply_option_play((uint8_t*)scene, po, e.first, e.second);
        if (!q.empty() && commit_player_setting) commit_player_setting(po);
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
#if SDVX_II || SDVX_BT
    hs_play((uint8_t*)scene);
#endif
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
    if (!q.empty() && commit_player_setting) commit_player_setting(po);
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
#if SDVX_II || SDVX_BT
    // only the in-song hi-speed (START + knob in the game)
    o.hs_only = true;
    if (!play) {
        o.valid = false;
        o.hs_lo = 5;
        o.hs_hi = SDVX_II ? 60 : 30;
    }
#endif
    return o;
}

void set_option(Opt o, int value) {
    std::lock_guard<std::mutex> lk(g_opt_mutex);
    g_opt_queue.emplace_back(o, value);
    // show the new value right away; the next frame confirms it
    switch (o) {
        case Opt::HiSpeed: g_opts.hispeed_x10 = clampi(value, g_opts.hs_only ? g_opts.hs_lo : 5, g_opts.hs_only ? g_opts.hs_hi : 80); break;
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

#if !SDVX_BT
// ---- locked songs and charts (VW / HH / GW / II) --------------------------------------------
// Asks the function the wheel's own list builder uses, for every chart, a few songs per frame
// on track select, about once a second. chart_state: bit 0 = on the wheel, bit 1 = on the
// wheel with the game's lock icon (VW / HH: the player can still select it).
static int (*chart_state)(const uint8_t* entry, int slot) = nullptr;
static const uint8_t* g_entry_of[kPlayableMax];

#if !SDVX_HH
static void collect_entries(const uint8_t* db) {
    for (size_t off : {DB_TABLE_BASE, DB_TABLE_OVERRIDE}) {  // the override table wins
        const uint8_t* b = *(const uint8_t* const*)(db + off);
        const uint8_t* e = *(const uint8_t* const*)(db + off + 8);
        if (!b || !e || e <= b || (size_t)(e - b) % ENTRY_SIZE) continue;
        for (; b < e; b += ENTRY_SIZE) {
            int id = *(const int*)(b + E_ID);
            if (id > 0 && id < kPlayableMax) g_entry_of[id] = b;
        }
    }
}
#else
static void collect_entries(const uint8_t* db) {
    const uint8_t* entries = *(const uint8_t* const*)(db + DB_ENTRIES);
    int n = *(const int*)(db + DB_COUNT);
    const uint8_t* ovr = *(const uint8_t* const*)(db + DB_OVR_ENTRIES);
    const int* ovr_index = (const int*)(db + DB_OVR_INDEX);
    if (!entries || n <= 0 || n > 20000) return;
    for (int i = 0; i < n; i++) {
        const uint8_t* en = entries + (size_t)i * ENTRY_SIZE;
        int id = *(const int*)(en + E_ID);
        if (id <= 0 || id >= DB_MAX_ID) continue;  // the game's status table ends there
        if (ovr && ovr_index[id] != -1) en = ovr + (size_t)ovr_index[id] * ENTRY_SIZE;
        g_entry_of[id] = en;
    }
}
#endif

static void note_playable(void* list) {
    static int next = 0, gen = -1;
    static ULONGLONG done_at = 0;
    static uint8_t mask[kPlayableMax], mark[kPlayableMax];
    if (!chart_state || !g_raw_ready.load()) return;
    if (gen != g_playable_gen.load()) next = 0;
    if (next == 0) {
        if (g_playable_known.load() && GetTickCount64() - done_at < 1000) return;
        const uint8_t* db = get_db();
        if (!db) return;
        gen = g_playable_gen.load();
        memset(g_entry_of, 0, sizeof(g_entry_of));
        memset(mask, 0, sizeof(mask));
        memset(mark, 0, sizeof(mark));
        collect_entries(db);
        next = 1;
    }
    for (int left = 60; next < kPlayableMax && left > 0; next++) {
        const uint8_t* en = g_entry_of[next];
        if (!en) continue;
        left--;
        for (int d = 0; d < kDiffCount; d++) {
            if (*(const int*)(en + E_LEVELS + 4 * d) < 0) continue;  // no such chart
            int st = chart_state(en, d);
            if (st & 1) mask[next] |= (uint8_t)(1 << d);
            if ((st & 3) == 3) mark[next] |= (uint8_t)(1 << d);
        }
#if !SDVX_HH
        // AUTOMATION PARADISE and song 1438 have rules of their own: never shown as locked
        if (next == 1259 || next == 1438) { mask[next] = 0x1f; mark[next] = 0; }
#endif
    }
    if (next < kPlayableMax) return;
    next = 0;
    done_at = GetTickCount64();
    // whatever is on the wheel right now can be selected, whatever the check said
    ListView v;
    if (list && view_list(list, v))
        for (int i = 0; i < v.n; i++) {
            const uint8_t* p = panel(v, i);
            int id = kind(p) == 0 ? music_id(p) : 0, d = diff(p);
            if (id > 0 && id < kPlayableMax && d >= 0 && d < kDiffCount) mask[id] |= (uint8_t)(1 << d);
        }
    int songs = 0;
    for (int i = 1; i < kPlayableMax; i++) songs += mask[i] != 0;
    if (!songs) return;  // makes no sense: show nothing as locked
    bool changed = !g_playable_known.load();
    for (int i = 0; i < kPlayableMax; i++) {
        if (g_playable[i].exchange(mask[i]) != mask[i]) changed = true;
        if (g_marked[i].exchange(mark[i]) != mark[i]) changed = true;
    }
    g_playable_known = true;
    if (changed) g_playable_rev++;
}
#endif

#if SDVX_HH && !SDVX_BT
// ---- going to the ALL folder (HH / GW / II) -------------------------------------------------
// A jump first makes sure the ALL folder is open. It uses the game's own controls: the browse
// handler is told FX-L was tapped (its "was down" flag), then HH / GW turn the knob to ALL in
// the folder menu that opens and close it again, and II steps its folder tab by the right
// amount. The game rebuilds the list itself, and the normal jump goes on from there.
struct FolderView {
    bool ok = false;
    int cur_id = -1;   // the open folder (0 = ALL)
    int steps = 0;     // knob ticks / tab steps from it to ALL
    bool has_all = false;
};
static FolderView view_folders(uint8_t* scene) {
    FolderView f;
    uint8_t* m = scene ? *(uint8_t**)(scene + SCENE_FOLDERS) : nullptr;
    if (!m) return f;
#if !SDVX_GW && !SDVX_II
    int chart = *(int*)(m + 0xf0), group = *(int*)(m + 0xe4);
    if (chart < 0 || chart > 4) return f;
    uint8_t* groups = *(uint8_t**)(m + 0xbc + 4 * chart);
    int n = *(int*)(m + 0xd0 + 4 * chart);
    if (!groups || n <= 0 || n > 64 || group < 0 || group >= n) return f;
    f.ok = true;
    for (int i = 0; i < n; i++) {
        uint8_t* g = groups + i * 0x34;
        const int* ids = *(const int**)(g + 0x24);
        int cnt = *(int*)(g + 0x2c), sel = *(int*)(g + 0x30);
        if (!ids || cnt <= 0 || cnt > 256) continue;
        if (i == group && sel >= 0 && sel < cnt) f.cur_id = ids[sel];
        for (int k = 0; k < cnt && !f.has_all; k++)
            if (ids[k] == 0) { f.has_all = true; f.steps = i - group; }
    }
#else
    int n = *(int*)(m + FOLDER_COUNT), cur = *(int*)(m + FOLDER_CUR);
    const int* ids = (const int*)(m + FOLDER_IDS);
    if (n <= 0 || n > (int)((FOLDER_COUNT - FOLDER_IDS) / 4) || cur >= n) return f;
    f.ok = true;
    if (cur >= 0) f.cur_id = ids[cur];
    for (int i = 0; i < n && !f.has_all; i++)
        if (ids[i] == 0) { f.has_all = true; f.steps = i - std::max(cur, 0); }
#endif
    return f;
}

#if SDVX_GW || SDVX_II
// The hit chart order lists only some songs.
static bool sort_hides_songs(uint8_t* scene) {
    uint8_t* s = *(uint8_t**)(scene + SCENE_SORT);
    return s && *(int*)(s + SORT_ORDER) == 3;
}
static void sort_by_title(uint8_t* scene) {
    uint8_t* s = *(uint8_t**)(scene + SCENE_SORT);
    if (!s) return;
    *(int*)(s + SORT_ORDER) = 0;
#if SDVX_GW
    *(int*)(s + SORT_MARKED) = 0;
#endif
    // the label on screen, as the game does after its sort menu
    void* clip = *(void**)(scene + SCENE_SORT_LABEL);
    if (!clip) return;
    using SetLabelFn = int(__thiscall*)(void* clip, const char* label, int frame);
    (*(SetLabelFn**)clip)[0x20 / 4](clip, (const char*)(g_base + RVA_STR_SORT_TITLE), -1);
    logf("jump %d: hit chart order changed to title", g_target);
}
#else
static bool sort_hides_songs(uint8_t*) { return false; }
#endif

// Browse handler, every frame. True while the jump is busy with the folders (the knob must
// read 0 then: the game looks at FX taps only when no knob turns).
static bool folder_step(uint8_t* scene, void* list) {
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (!g_folders_live || g_phase == Phase::Idle) return false;
    if (GetTickCount64() - g_t0 > kTimeoutMs) {
        finish(JumpResult::Timeout);
        return false;
    }
    if (g_phase == Phase::FolderDone) g_phase = Phase::Find;
    if (g_phase == Phase::Find) {
        FolderView f = view_folders(scene);
        if (!f.ok || !f.has_all) return false;  // e.g. a mode without folders: only what's on the wheel
        if (f.cur_id == 0) {
            if (!sort_hides_songs(scene)) return false;
            ListView v;
            if (!view_list(list, v) || !list_idle(v) || find_song(v, g_target) >= 0) return false;
        }
        if (++g_tries > 2) {
            finish(JumpResult::Failed);
            return false;
        }
        logf("jump %d: going to the ALL folder (from folder %d)", g_target, f.cur_id);
        g_phase = Phase::FolderMenu;
        g_menu_step = 0;
    }
    if (g_phase != Phase::FolderMenu) return false;
    *(uint8_t*)(g_base + RVA_FX_TAP) = 1;
    return true;
}

#if SDVX_II
using TabStepFn = uint8_t(__cdecl*)(void* tabs, int step);
static TabStepFn o_tab_step = nullptr;
// The browse handler's tab step, after an FX tap (ours or the player's).
static uint8_t __cdecl hk_tab_step(void* tabs, int step) {
    uint8_t* scene = g_stub_scene;
    {
        std::lock_guard<std::mutex> lk(g_jump_mutex);
        if (g_phase == Phase::FolderMenu && scene) {
            FolderView f = view_folders(scene);
            g_phase = Phase::FolderDone;
            if (f.ok && f.has_all) {
                if (sort_hides_songs(scene)) sort_by_title(scene);
                if (f.steps == 0) return 1;  // already on ALL: only have the list rebuilt
                step = f.steps;
            }
        }
    }
    return o_tab_step(tabs, step);
}
#else
using FxPressedFn = uint8_t(__cdecl*)();
static FxPressedFn o_fx_pressed = nullptr;
// The folder menu's knob while it takes input.
static int hk_menu_knob(int knob, int arg2, uint32_t accel) {
    int r = o_knob(knob, arg2, accel);
    uint8_t* scene = g_stub_scene;
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (g_phase != Phase::FolderMenu || !scene) return r;
    g_last_seen = GetTickCount64();
    if (g_menu_step == 0) {
        FolderView f = view_folders(scene);
        int steps = f.ok && f.has_all ? f.steps : 0;
#if SDVX_GW
        if (f.ok && f.has_all && sort_hides_songs(scene)) {
            sort_by_title(scene);
            // already on ALL: a full turn, so that the list is rebuilt
            if (steps == 0) steps = *(int*)(*(uint8_t**)(scene + SCENE_FOLDERS) + FOLDER_COUNT);
        }
#else
        uint8_t* m = *(uint8_t**)(scene + SCENE_FOLDERS);
        if (!f.ok || !f.has_all || *(int*)(m + 0xf4) != 1) {
            steps = 0;  // inside a group (the player opened it): close and try again
        } else {        // ALL inside its group, then the group itself
            uint8_t* g = *(uint8_t**)(m + 0xbc + 4 * *(int*)(m + 0xf0)) + (*(int*)(m + 0xe4) + steps) * 0x34;
            const int* ids = *(const int**)(g + 0x24);
            for (int k = 0; k < *(int*)(g + 0x2c); k++)
                if (ids[k] == 0) { *(int*)(g + 0x30) = k; break; }
        }
#endif
        if (steps) {
            g_menu_step = 1;
            return steps;
        }
    }
    g_menu_step = 2;
    return 0;
}
// Its other knob reads (left knob, while the list is changing): the player's turns are ignored
// while a jump is working in the menu.
static int hk_menu_knob_quiet(int knob, int arg2, uint32_t accel) {
    int r = o_knob(knob, arg2, accel);
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    return g_phase == Phase::FolderMenu ? 0 : r;
}
// "FX-L or FX-R pressed" closes the menu. START closes it too, but is never faked here.
static uint8_t __cdecl hk_menu_fx() {
    uint8_t r = o_fx_pressed();
    std::lock_guard<std::mutex> lk(g_jump_mutex);
    if (g_phase != Phase::FolderMenu || g_menu_step != 2) return r;
    g_phase = Phase::FolderDone;
    return 1;
}
#endif
#endif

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
#if !SDVX_BT
    note_playable(list);
#endif
#if SDVX_HH && !SDVX_BT
    if (folder_step(scene, list)) return 0;
#endif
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

// Before the game's MoveCursor: replaces the delta while a jump is pending.
static int move_delta(void* list, int delta, uint32_t& skip) {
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
    if (d != delta) skip = 0;
    return d;
}

#if SDVX_GW || SDVX_II || SDVX_BT
[[maybe_unused]] static uint8_t GSTD hk_move_cursor(void* list, int delta, uint32_t skip) {
    delta = move_delta(list, delta, skip);
    uint8_t r = o_move(list, delta, skip);
    update_cur_id(list);
    return r;
}
#else
static uint8_t GSTD hk_move_cursor(void* list, int delta, uint32_t skip, uint32_t force) {
    delta = move_delta(list, delta, skip);
    uint8_t r = o_move(list, delta, skip, force);
    update_cur_id(list);
    return r;
}
#endif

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

// The game's chart change (list, +-1) -> moved; set when the code matches (BOOTH: none,
// it has its own step functions). Used to make the in-between steps in one frame.
using ChangeDiffFn = uint8_t(GSTD*)(void* list, int delta);
[[maybe_unused]] static ChangeDiffFn change_diff = nullptr;

// How many of the song's charts lie between `from` (excluded) and `to` (included).
[[maybe_unused]] static int charts_between(int id, int from, int to) {
    std::lock_guard<std::mutex> lk(g_db_mutex);
    for (const Song& sg : g_songs) {
        if (sg.id != id) continue;
        int n = 0, step = to > from ? 1 : -1;
        for (int d = from + step; d != to + step; d += step)
            if (d >= 0 && d < 5 && sg.level[d] > 0) n++;
        return n;
    }
    return 0;  // not known: no shortcut
}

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
    int sign = g_diff_target > key[1] ? 1 : -1;
    // The steps before the last one are made right here, in this frame, with the game's own
    // chart change; the last one goes through the game as a knob tick, so it plays the
    // sound, refreshes the jacket / info and restarts the preview once, for the chart tapped.
    if (change_diff) {
        int n = charts_between(g_diff_id, key[1], g_diff_target);
        for (int i = 0; i < n - 1; i++) {
            if (!view_list(list, v) || !list_idle(v)) break;  // e.g. a level folder rebuilding
            if (!change_diff(list, sign)) break;
            key = get_cur_key(list);
            if (!key || key[1] == g_diff_target) {  // fewer charts than counted: step back one
                if (key && view_list(list, v) && list_idle(v)) change_diff(list, -sign);
                break;
            }
        }
        key = get_cur_key(list);
        if (!key || key[0] != g_diff_id) { g_diff_target = -1; return r; }
        if (key[1] == g_diff_target) { g_diff_target = -1; return r; }
        sign = g_diff_target > key[1] ? 1 : -1;
        if (!view_list(list, v) || !list_idle(v)) return r;  // the game's own step comes next frame
    }
    g_diff_ticks++;
    return sign;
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
#if !SDVX_GW && !SDVX_II && !SDVX_BT
static int hk_optwin_knob(int knob, int arg2, int accel) {
    int r = o_knob(knob, arg2, (uint32_t)accel);
    uint8_t* scene = g_stub_scene;
    if (!scene) return r;
    g_optwin_seen = GetTickCount64();
    if (void* list = *(void**)(scene + SCENE_LIST)) update_cur_id(list);
    sync_options();
    return r;
}
#endif
[[maybe_unused]] static int hk_knob_hh(int knob, int arg2, int accel) { return hk_knob(knob, arg2, (uint32_t)accel, g_stub_scene); }
[[maybe_unused]] static int hk_knob_l_hh(int knob, int arg2, int accel) { return hk_knob_l(knob, arg2, (uint32_t)accel, g_stub_scene); }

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

// ---- local ms timing / card hooks (every build) ------------------------------------
// The card reader: every version reads a card's ID through libacio's
// ac_io_icca_get_uid_felica(unit, uid[8]) (cdecl, -> al); spice2x provides it.
using GetUidFn = bool(__cdecl*)(int unit, uint8_t* uid);
static GetUidFn o_get_uid = nullptr;
// ---------------------------------------------------------------------------
// Session: whose timings / which name. The player name comes from the game's copy of the
// profile reply (read only); a new session starts when the card entry scene runs.
// ---------------------------------------------------------------------------
static uintptr_t g_name_ptr = 0;  // address of the pointer to the object holding the name
static volatile LONG g_entry_flag = 0;

static bool readable(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof(mi)) || mi.State != MEM_COMMIT) return false;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    return (uintptr_t)p + n <= (uintptr_t)mi.BaseAddress + mi.RegionSize;
}

// The 8-character profile name as the game stored it ("" when none / not loaded).
static void read_player_name(char out[10]) {
    out[0] = 0;
    if (!g_name_ptr || !readable((void*)g_name_ptr, sizeof(void*))) return;
    const char* p = *(const char**)g_name_ptr;
    if (!p) return;
    p += PLAYER_NAME_OFF;
    if (!readable(p, 9)) return;
    memcpy(out, p, 9);
    out[9] = 0;
    for (int i = 0; i < 9 && out[i]; i++)
        if ((uint8_t)out[i] < 0x20) { out[i] = 0; break; }
}

void session_poll() {
    char name[10];
    read_player_name(name);
    bool entry = InterlockedExchange(&g_entry_flag, 0) != 0;
    if (entry) {
        g_entry_seen = GetTickCount64();
        g_playable_gen++;
        if (g_playable_known.exchange(false)) g_playable_rev++;  // another player: unknown until track select
    }
    timing::poll(entry, name, kNameClearedOnReset);
}

static bool __cdecl hk_get_uid(int unit, uint8_t* uid) {
    bool r = o_get_uid(unit, uid);
    if (r && uid) {
        char name[10];
        read_player_name(name);  // what is there before this card's profile arrives
        timing::on_card(uid, 8, name);
    }
    return r;
}

// Stub for the entry scene's frame update: sets g_entry_flag, then jumps to the game's
// function with every register and the stack untouched.
static void* make_entry_stub(uintptr_t target) {
#if defined(_M_IX86) || defined(__i386__)
    auto* t = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!t) return nullptr;
    t[0] = 0xC7; t[1] = 0x05;  // mov dword [g_entry_flag], 1
    *(uint32_t*)(t + 2) = (uint32_t)(uintptr_t)&g_entry_flag;
    *(uint32_t*)(t + 6) = 1;
    t[10] = 0xE9;  // jmp target
    *(int32_t*)(t + 11) = (int32_t)(target - ((uintptr_t)t + 15));
#else
    auto* t = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!t) return nullptr;
    size_t i = 0;
    t[i++] = 0x48; t[i++] = 0xB8;  // mov rax, &g_entry_flag
    *(uint64_t*)(t + i) = (uint64_t)&g_entry_flag; i += 8;
    t[i++] = 0xC7; t[i++] = 0x00;  // mov dword [rax], 1
    *(uint32_t*)(t + i) = 1; i += 4;
    t[i++] = 0x48; t[i++] = 0xB8;  // mov rax, target
    *(uint64_t*)(t + i) = target; i += 8;
    t[i++] = 0xFF; t[i++] = 0xE0;  // jmp rax
#endif
    return t;
}

static void install_session_hooks(uintptr_t base) {
#if defined(_M_IX86) || defined(__i386__)
    // the pointer is found through an instruction that uses it, so a different build is refused
    uintptr_t site = base + RVA_PTR_SITE;
    if (!memcmp((void*)site, kPtrOp, sizeof(kPtrOp)) &&
        *(uint32_t*)(site + sizeof(kPtrOp)) == (uint32_t)(base + RVA_PLAYER_PTR) &&
        !memcmp((void*)(base + RVA_NAME_CHECK), kNameCheck, sizeof(kNameCheck)))
        g_name_ptr = base + RVA_PLAYER_PTR;
#else
    // getter 0x4c2680: mov rax, [rip+x]; ret
    const uint8_t* gt = (const uint8_t*)(base + 0x4c2680);
    if (gt[0] == 0x48 && gt[1] == 0x8B && gt[2] == 0x05 && gt[7] == 0xC3 &&
        (uintptr_t)(gt + 7) + *(const int32_t*)(gt + 3) == base + RVA_PLAYER_PTR &&
        !memcmp((void*)(base + RVA_NAME_CHECK), kNameCheck, sizeof(kNameCheck)))
        g_name_ptr = base + RVA_PLAYER_PTR;
#endif
    logf(g_name_ptr ? "player name: found" : "player name: profile layout doesn't match (names not shown)");
    uintptr_t slot = base + RVA_ENTRY_VTABLE + 16 * sizeof(void*);
    if (*(uintptr_t*)slot == base + RVA_ENTRY_UPDATE) {
        void* stub = make_entry_stub(base + RVA_ENTRY_UPDATE);
        DWORD old;
        if (stub && VirtualProtect((void*)slot, sizeof(void*), PAGE_READWRITE, &old)) {
            *(uintptr_t*)slot = (uintptr_t)stub;
            VirtualProtect((void*)slot, sizeof(void*), old, &old);
            logf("card entry scene hooked (sessions)");
            return;
        }
    }
    logf("card entry scene doesn't match; the last card stays until another card is read");
}
// Points one import of `mod` at `hook`; returns the old target.
static void* hook_import(HMODULE mod, const char* dll, const char* fn, void* hook) {
    auto* base = (uint8_t*)mod;
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((const char*)(base + d->Name), dll) != 0 || !d->OriginalFirstThunk) continue;
        auto* names = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk);
        auto* slots = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* ibn = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((const char*)ibn->Name, fn) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&slots->u1.Function, sizeof(void*), PAGE_READWRITE, &old)) return nullptr;
            void* prev = (void*)slots->u1.Function;
            slots->u1.Function = (uintptr_t)hook;
            VirtualProtect(&slots->u1.Function, sizeof(void*), old, &old);
            return prev;
        }
    }
    return nullptr;
}
static void install_card_hook(HMODULE mod) {
    timing::init(kBuildKey);
    install_session_hooks((uintptr_t)mod);
    void* prev = hook_import(mod, "libacio.dll", "ac_io_icca_get_uid_felica", (void*)&hk_get_uid);
    if (prev) {
        o_get_uid = (GetUidFn)prev;
        logf("card reader hooked (timings per card)");
    } else {
        logf("card reader import not found; timings are shared (guest)");
    }
}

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

// ---- VIVID WAVE: local ms timing and laser colours ----------------------------------------
// Replaces the song clock step 0x53f6c0 (same arithmetic). With custom timing on, the ms
// offset replaces the game's sound timing; otherwise the game's own is used, as before.
using SoundParamFn = int (*)(int, int);
static void hk_frame_conv_vw() {
    int* fv = (int*)(g_base + RVA_FRAME_VAR);
    int cur = *fv;
    if (cur < 0) return;
    int audio = *(int*)(g_base + RVA_AUDIO_MS);
    bool custom = g_lat_custom.load() && GetTickCount64() - g_play_seen.load() < 500;
    int ms;
    if (custom) {
        ms = audio - g_lat_audio.load();
    } else {
        int step = ((SoundParamFn)(g_base + RVA_SOUND_PARAM_FN))(1, 0x32);
        ms = (int)((float)step * *(float*)(g_base + RVA_SOUND_STEP)) + audio;
    }
    int v = ms * 60 + 3500;
    int t = v / 1000;
    if (cur > 0x3c && v < 0xee48) {  // as the game: keep counting through a restart of the audio clock
        *fv = cur + 1;
        return;
    }
    int nf = t < 0 ? 0 : t;
    if (std::abs(nf - cur - 1) < 2) nf = cur + 1;  // as the game: step by one unless 2+ frames off
    *fv = nf;
}
static uintptr_t rip_target(uintptr_t ins, int len, int disp_at) { return ins + len + *(int32_t*)(ins + disp_at); }
static void install_timing_hooks_vw() {
    uintptr_t f = g_base + RVA_FRAME_CONV;
    static const uint8_t head[] = {0x48, 0x83, 0xEC, 0x28, 0x83, 0x3D};
    bool ok = !memcmp((void*)f, head, sizeof(head)) && rip_target(f + 4, 7, 2) == g_base + RVA_FRAME_VAR &&
              *(uint8_t*)(f + 0x19) == 0xE8 && call_target(f + 0x19) == g_base + RVA_SOUND_PARAM_FN &&
              *(uint32_t*)(f + 0x2a) == 0x05590FF3 && rip_target(f + 0x2a, 8, 4) == g_base + RVA_SOUND_STEP &&
              *(uint16_t*)(f + 0x36) == 0x0D03 && rip_target(f + 0x36, 6, 2) == g_base + RVA_AUDIO_MS &&
              *(uint32_t*)(f + 0x49) == 0xdac;
    DWORD old;
    if (ok && VirtualProtect((void*)f, 12, PAGE_EXECUTE_READWRITE, &old)) {
        uint8_t j[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};  // mov rax, hook; jmp rax
        *(uint64_t*)(j + 2) = (uint64_t)(uintptr_t)&hk_frame_conv_vw;
        memcpy((void*)f, j, 12);
        VirtualProtect((void*)f, 12, old, &old);
        FlushInstructionCache(GetCurrentProcess(), (void*)f, 12);
        g_timing_live = true;
        logf("ms timing enabled");
    } else {
        logf("song clock code doesn't match; ms timing disabled");
    }
}
using LaserCopyFn = void (*)(void* obj);
static LaserCopyFn o_laser_copy = nullptr;
static void hk_laser_copy(void* obj) {
    g_laser_obj = obj;
    o_laser_copy(obj);
}
static void install_laser_hook_vw() {
    uintptr_t site = g_base + RVA_CALL_LASER_COPY, fn = g_base + RVA_LASER_COPY;
    static const uint8_t body[] = {0x48, 0x83, 0xEC, 0x28, 0xE8};
    if (*(uint8_t*)site == 0xE8 && call_target(site) == fn && !memcmp((void*)fn, body, sizeof(body)) &&
        *(uint32_t*)(fn + 14) == (uint32_t)LASER_OBJ_COLOR) {
        o_laser_copy = (LaserCopyFn)fn;
        if (patch_call(site, (void*)&hk_laser_copy)) {
            g_laser_live = true;
            logf("laser colours during a song enabled");
        }
    } else {
        logf("laser colour code doesn't match; laser colours change from the next song");
    }
}

static uint32_t (*chart_flags)(const uint8_t* entry, int slot) = nullptr;
static int vw_chart_state(const uint8_t* entry, int slot) {
    uint32_t f = chart_flags(entry, slot);
    return f & 0x80000008u ? 0 : f & 6 ? 3 : 1;
}
static void install_chart_state_vw() {
    if (!memcmp((void*)(g_base + RVA_CHART_STATE), kChartStateBytes, sizeof(kChartStateBytes))) {
        chart_flags = (uint32_t(*)(const uint8_t*, int))(g_base + RVA_CHART_STATE);
        chart_state = &vw_chart_state;
    }
    logf(chart_state ? "locked songs enabled" : "chart check doesn't match; locked songs aren't marked");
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
        if (patch_call(site_knob_l, (void*)&hk_knob_l, true)) {
            logf("difficulty change enabled");
            if (!memcmp((void*)(g_base + RVA_CHANGE_DIFF), kChangeDiffBytes, sizeof(kChangeDiffBytes)))
                change_diff = (ChangeDiffFn)(g_base + RVA_CHANGE_DIFF);
            logf(change_diff ? "difficulty jumps directly" : "chart change doesn't match; difficulty steps one per frame");
        }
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
    install_chart_state_vw();
    install_card_hook(mod);
    install_timing_hooks_vw();
    if (o_play_update) install_laser_hook_vw();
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
// (HH's folder menu keeps the scene in edi instead.)
[[maybe_unused]] static bool patch_call_ebp(uintptr_t site, void* hook, bool scene_in_edi = false) {
    uint8_t* s = code_alloc(16);
    if (!s) return false;
    s[0] = 0x89;
    s[1] = scene_in_edi ? 0x3D : 0x2D;  // mov [imm32], edi / ebp
    *(uint32_t*)(s + 2) = (uint32_t)(uintptr_t)&g_stub_scene;
    s[6] = 0xE9;  // jmp rel32
    put_rel32(s + 6, (uintptr_t)hook);
    return patch_call_to(site, s);
}

[[maybe_unused]] static bool patch_call_plain(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(8);
    if (!s) return false;
    s[0] = 0xE9;
    put_rel32(s, (uintptr_t)hook);
    return patch_call_to(site, s);
}

// cdecl uint8_t (void* arg) -> calls fn with arg in eax (or esi), saving every register
// a register-convention game function might not preserve.
[[maybe_unused]] static void* make_reg_thunk(uintptr_t fn, bool in_esi) {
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

// stdcall (list, delta) -> calls fn with the list in esi and delta pushed (fn does ret 4),
// saving the registers a register-convention game function might not preserve.
[[maybe_unused]] static void* make_list_delta_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t a[] = {0x53, 0x56, 0x57, 0x55,         // push ebx, esi, edi, ebp
                         0x8B, 0x74, 0x24, 0x14,         // mov esi, [esp+0x14]  (list)
                         0xFF, 0x74, 0x24, 0x18,         // push [esp+0x18]      (delta)
                         0xE8, 0, 0, 0, 0,               // call fn
                         0x5D, 0x5F, 0x5E, 0x5B,         // pop ebp, edi, esi, ebx
                         0xC2, 0x08, 0x00};              // ret 8
    memcpy(t, a, sizeof(a));
    put_rel32(t + 12, fn);
    return t;
}

// The NEAR counter takes its arguments in registers: save judge (ecx) and timing (eax),
// call it, then call after_near() with every register preserved.
// judge_in_eax (II): the judge object is in eax and the timing in ecx instead.
[[maybe_unused]] static bool patch_near_call(uintptr_t site, uintptr_t fn, bool judge_in_eax = false) {
    uint8_t* s = code_alloc(32);
    if (!s) return false;
    size_t i = 0;
    s[i++] = 0x89; s[i++] = 0x0D;  // mov [g_near_judge / g_near_timing], ecx
    *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)(judge_in_eax ? (void*)&g_near_timing : (void*)&g_near_judge); i += 4;
    s[i++] = 0xA3;                 // mov [g_near_timing / g_near_judge], eax
    *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)(judge_in_eax ? (void*)&g_near_judge : (void*)&g_near_timing); i += 4;
    s[i] = 0xE8; put_rel32(s + i, fn); i += 5;                         // call 0x1216f0
    s[i++] = 0x60;                                                     // pushad
    s[i] = 0xE8; put_rel32(s + i, (uintptr_t)&after_near); i += 5;     // call after_near
    s[i++] = 0x61;                                                     // popad
    s[i++] = 0xC3;                                                     // ret
    return patch_call_to(site, s);
}

#if SDVX_II
// (tabs, step) cdecl <-> the game's (tabs in edi, step in eax).
static void* make_tab_step_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t a[] = {0x53, 0x56, 0x57, 0x55,                      // push ebx, esi, edi, ebp
                         0x8B, 0x7C, 0x24, 0x14, 0x8B, 0x44, 0x24, 0x18,  // mov edi, [esp+0x14]; mov eax, [esp+0x18]
                         0xE8, 0, 0, 0, 0,                            // call fn
                         0x5D, 0x5F, 0x5E, 0x5B, 0xC3};               // pop ebp, edi, esi, ebx; ret
    memcpy(t, a, sizeof(a));
    put_rel32(t + 12, fn);
    return t;
}
static bool patch_tab_step(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(16);
    if (!s) return false;
    const uint8_t a[] = {0x50, 0x57, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x08, 0xC3};  // push eax; push edi; call hook; add esp, 8; ret
    memcpy(s, a, sizeof(a));
    put_rel32(s + 2, (uintptr_t)hook);
    return patch_call_to(site, s);
}
#endif
#if !SDVX_BT
// Needs everything to match: a jump then goes through the ALL folder. Otherwise it only finds
// songs in the open folder, as before.
static void install_folder_hooks() {
    uintptr_t B = g_base, t = B + RVA_FX_TAP_TEST;
    // cmp byte ptr [flag], 0 / al (II)
#if SDVX_II
    bool ok = *(uint8_t*)t == 0x38 && *(uint8_t*)(t + 1) == 0x05 && *(uint32_t*)(t + 2) == B + RVA_FX_TAP;
    uintptr_t site = B + RVA_CALL_TAB_STEP;
    static const uint8_t kTab[] = {0x85, 0xC0, 0x75, 0x03, 0x32, 0xC0, 0xC3, 0x8B, 0x8F, 0x94, 0x00, 0x00, 0x00};
    static const uint8_t kArg[] = {0x8B, 0xBD, 0xE0, 0x00, 0x00, 0x00};  // 0xa5710: mov edi, [ebp+0xe0]
    ok = ok && *(uint8_t*)site == 0xE8 && call_target(site) == B + RVA_TAB_STEP &&
         !memcmp((void*)(B + RVA_TAB_STEP), kTab, sizeof(kTab)) && !memcmp((void*)(B + 0xa5710), kArg, sizeof(kArg)) &&
         !memcmp((void*)(B + RVA_STR_SORT_TITLE), "sel_title", 9);
    if (ok) {
        o_tab_step = (TabStepFn)make_tab_step_thunk(B + RVA_TAB_STEP);
        ok = o_tab_step && patch_tab_step(site, (void*)&hk_tab_step);
    }
#else
    bool ok = *(uint8_t*)t == 0x80 && *(uint8_t*)(t + 1) == 0x3D && *(uint32_t*)(t + 2) == B + RVA_FX_TAP &&
              *(uint8_t*)(t + 6) == 0;
    const uint32_t knobs[] = {RVA_CALL_MENU_KNOB, RVA_CALL_MENU_KNOB_L, RVA_CALL_MENU_KNOB_2};
    for (uint32_t k : knobs)
        if (k) ok = ok && *(uint8_t*)(B + k) == 0xE8 && call_target(B + k) == B + RVA_KNOB;
    static const uint8_t kFx[] = {0x6A, 0x08, 0xE8};
    ok = ok && *(uint8_t*)(B + RVA_CALL_MENU_FX) == 0xE8 && call_target(B + RVA_CALL_MENU_FX) == B + RVA_FX_PRESSED &&
         !memcmp((void*)(B + RVA_FX_PRESSED), kFx, sizeof(kFx));
#if SDVX_GW
    const bool in_edi = false;
    ok = ok && !memcmp((void*)(B + RVA_STR_SORT_TITLE), "sel_title", 10);
#else
    const bool in_edi = true;
#endif
    if (ok) {
        o_fx_pressed = (FxPressedFn)(B + RVA_FX_PRESSED);
        ok = patch_call_ebp(B + RVA_CALL_MENU_KNOB, (void*)&hk_menu_knob, in_edi) &&
             patch_call_plain(B + RVA_CALL_MENU_KNOB_2, (void*)&hk_menu_knob_quiet) &&
             (!RVA_CALL_MENU_KNOB_L || patch_call_plain(B + RVA_CALL_MENU_KNOB_L, (void*)&hk_menu_knob_quiet)) &&
             patch_call_plain(B + RVA_CALL_MENU_FX, (void*)&hk_menu_fx);
    }
#endif
    g_folders_live = ok;
    logf(ok ? "song jump goes through the ALL folder" : "folder code doesn't match; song jump stays in the open folder");
}
#endif

#if !SDVX_BT
static int (*chart_state_raw)(const uint8_t* entry, int slot) = nullptr;
static int hh_chart_state(const uint8_t* entry, int slot) {
#if SDVX_GW || SDVX_II
    return (uint8_t)chart_state_raw(entry, slot) ? 1 : 0;
#else
    uint32_t f = (uint32_t)chart_state_raw(entry, slot);
    return f & 0x80000008u ? 0 : f & 6 ? 3 : 1;
#endif
}
static void* make_chart_state_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
#if SDVX_GW || SDVX_II
    const uint8_t arg[] = {0x8B, 0x44, 0x24, 0x14, 0x8B, 0x74, 0x24, 0x18};  // mov eax, [esp+0x14]; mov esi, [esp+0x18]
#else
    const uint8_t arg[] = {0x8B, 0x54, 0x24, 0x14, 0x8B, 0x4C, 0x24, 0x18};  // mov edx, [esp+0x14]; mov ecx, [esp+0x18]
#endif
    const uint8_t pre[] = {0x53, 0x56, 0x57, 0x55}, post[] = {0x5D, 0x5F, 0x5E, 0x5B, 0xC3};
    memcpy(t, pre, 4);
    memcpy(t + 4, arg, 8);
    t[12] = 0xE8;
    put_rel32(t + 12, fn);
    memcpy(t + 17, post, 5);
    return t;
}
static void install_chart_state() {
    if (!memcmp((void*)(g_base + RVA_CHART_STATE), kChartStateBytes, sizeof(kChartStateBytes))) {
        chart_state_raw = (int (*)(const uint8_t*, int))make_chart_state_thunk(g_base + RVA_CHART_STATE);
        if (chart_state_raw) chart_state = &hh_chart_state;
    }
    logf(chart_state ? "locked songs enabled" : "chart check doesn't match; locked songs aren't marked");
}
#endif

[[maybe_unused]] static uint8_t no_pred(void*) { return 0; }
[[maybe_unused]] static const int* hh_cur_key(void* list) { return (const int*)((uint8_t*)list + LIST_CUR_KEY); }
static bool same(uintptr_t a, const uint8_t* b, size_t n) { return !memcmp((void*)a, b, n); }


// ---- laser colours during a song (HH / GW) ----------------------------------------------
#if !SDVX_II && !SDVX_BT
[[maybe_unused]] static void GFAST hk_laser_copy_hh(void* obj) {  // HH: object in ecx, plain ret
    g_laser_obj = obj;
    ((void(GFAST*)(void*))(g_base + RVA_LASER_COPY))(obj);
}
static void install_laser_hook() {
    uintptr_t site = g_base + RVA_CALL_LASER_COPY, fn = g_base + RVA_LASER_COPY;
    bool ok = o_play_update && *(uint8_t*)site == 0xE8 && call_target(site) == fn;
#if SDVX_GW
    // 0x114f40: push ecx; push 0; mov eax, 2; call get; add esp, 4; mov [esi+0x2a8], eax ...
    static const uint8_t body[] = {0x51, 0x6A, 0x00, 0xB8, 0x02, 0x00, 0x00, 0x00, 0xE8};
    ok = ok && same(fn, body, sizeof(body)) && *(uint16_t*)(fn + 0x10) == 0x8689 && *(uint32_t*)(fn + 0x12) == LASER_OBJ_COLOR;
    uint8_t* stub = ok ? code_alloc(16) : nullptr;  // mov [g_laser_obj], esi; jmp 0x114f40
    if (stub) {
        stub[0] = 0x89; stub[1] = 0x35;
        *(uint32_t*)(stub + 2) = (uint32_t)(uintptr_t)&g_laser_obj;
        stub[6] = 0xE9;
        put_rel32(stub + 6, fn);
        ok = patch_call_to(site, stub);
    } else {
        ok = false;
    }
#else
    // 0x121e00: call GetPlayerSetting; mov eax, [eax+0x1c]; mov [ecx+0x2b0], eax ...
    ok = ok && *(uint8_t*)fn == 0xE8 && *(uint16_t*)(fn + 8) == 0x8189 && *(uint32_t*)(fn + 10) == LASER_OBJ_COLOR &&
         patch_call_plain(site, (void*)&hk_laser_copy_hh);
#endif
    if (ok) {
        g_laser_live = true;
        logf("laser colours during a song enabled");
    } else {
        logf("laser colour code doesn't match; laser colours change from the next song");
    }
}
#else
static void install_laser_hook() {}  // no line colours on this version
#endif
#if !SDVX_BT
// Replaces the game's audio ms -> song frame step (same arithmetic, minus the shift).
static void hk_frame_conv() {
    int* fv = (int*)(g_base + RVA_FRAME_VAR);
    int cur = *fv;
    if (cur < 0) return;
    long long v = (long long)(*(int*)(g_base + RVA_AUDIO_MS) - clock_shift_ms()) * 60 + 3500;
    int t = v < 0 ? 0 : (int)(v / 1000);
    if (cur > 0x3c && t <= 0x3c) {  // as the game: keep counting through a restart of the audio clock
        *fv = cur + 1;
        return;
    }
    *fv = t;
}
static void install_timing_hooks() {
    uintptr_t f = g_base + RVA_FRAME_CONV;
    bool ok = *(uint8_t*)f == 0x8B && *(uint8_t*)(f + 1) == 0x0D && *(uint32_t*)(f + 2) == g_base + RVA_FRAME_VAR &&
              *(uint8_t*)(f + 0xa) == 0xA1 && *(uint32_t*)(f + 0xb) == g_base + RVA_AUDIO_MS;
    DWORD old;
    if (ok && VirtualProtect((void*)f, 5, PAGE_EXECUTE_READWRITE, &old)) {
        *(uint8_t*)f = 0xE9;
        put_rel32((uint8_t*)f, (uintptr_t)&hk_frame_conv);
        VirtualProtect((void*)f, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), (void*)f, 5);
        g_timing_live = true;
        logf("ms timing enabled");
    } else {
        logf("song clock code doesn't match; ms timing disabled");
    }
}
#else
static LARGE_INTEGER g_qpf;
static uint64_t hk_bt_now() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (uint64_t)(c.QuadPart - (long long)clock_shift_ms() * g_qpf.QuadPart / 1000);
}
using ScrollFn = double(__cdecl*)(void* ctx, int frame, int* seg);  // through the thunk below
static ScrollFn o_scroll = nullptr;
static double __cdecl hk_scroll(void* ctx, int frame, int* seg) {
    double adj = g_bt_draw_adj;
    if (adj == 0.0) return o_scroll(ctx, frame, seg);
    double f = frame + adj;
    int f0 = (int)std::floor(f);
    double fr = f - f0;
    double p0 = o_scroll(ctx, f0, seg);
    if (fr < 1e-6) return p0;
    double p1 = o_scroll(ctx, f0 + 1, seg);
    return p0 + (p1 - p0) * fr;
}
static void install_timing_hooks() {
    uintptr_t B = g_base, qs = B + RVA_CALL_QPC, ss = B + RVA_CALL_SCROLL;
    QueryPerformanceFrequency(&g_qpf);
    bool ok = *(uint8_t*)qs == 0xE8 && call_target(qs) == B + RVA_QPC && same(B + RVA_QPC, kQpcBytes, sizeof(kQpcBytes)) &&
              *(uint8_t*)ss == 0xE8 && call_target(ss) == B + RVA_SCROLL &&
              same(B + RVA_SCROLL, kScrollBytes, sizeof(kScrollBytes));
    // scroll call stub: "push esi; push edx; push [esp+0xc] (ctx); call hk_scroll; add esp, 0xc; ret 4"
    uint8_t* stub = ok ? code_alloc(32) : nullptr;
    // thunk: "push esi; mov edx, [esp+0xc]; mov esi, [esp+0x10]; push [esp+8]; call 0x53470; pop esi; ret"
    uint8_t* th = ok ? code_alloc(32) : nullptr;
    if (stub && th) {
        const uint8_t a[] = {0x56, 0x52, 0xFF, 0x74, 0x24, 0x0C, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C, 0xC2, 0x04, 0x00};
        memcpy(stub, a, sizeof(a));
        put_rel32(stub + 6, (uintptr_t)&hk_scroll);
        const uint8_t t[] = {0x56, 0x8B, 0x54, 0x24, 0x0C, 0x8B, 0x74, 0x24, 0x10, 0xFF, 0x74, 0x24, 0x08,
                             0xE8, 0, 0, 0, 0, 0x5E, 0xC3};
        memcpy(th, t, sizeof(t));
        put_rel32(th + 13, B + RVA_SCROLL);
        o_scroll = (ScrollFn)th;
        if (patch_call_plain(qs, (void*)&hk_bt_now) && patch_call_to(ss, stub)) {
            g_timing_live = true;
            logf("ms timing enabled");
            return;
        }
    }
    logf("song clock code doesn't match; ms timing disabled");
}
#endif

#if SDVX_BT
// ---- BOOTH -------------------------------------------------------------------------------
using MsgFn = uint8_t(GSTD*)(uint8_t* buf);  // through the thunk below (queue in eax)
using SelfIdFn = int(GFAST*)(void* obj, void* edx);
using DiffStepFn = void(GSTD*)(void* wheel);
static MsgFn o_msg = nullptr;
static SelfIdFn self_id = nullptr;
static DiffStepFn diff_up = nullptr, diff_down = nullptr;
static void* volatile g_msg_queue = nullptr;
static ULONGLONG g_bt_sent = 0;
static DiffStepFn step_next = nullptr, step_prev = nullptr;
using McOpFn = int(__cdecl*)(int layer, int op, const char* label);
static McOpFn afp_mc_op = nullptr;
// Set with our message; the stub at 0x463df reads and clears it and then skips the decide.
static volatile uint8_t g_bt_skip_decide = 0;

static const uint8_t* bt_wheel_table(int* n) {
    uint8_t* db = get_db ? get_db() : nullptr;
    *n = db ? *(const int*)db : 0;
    if (*n < 0 || *n > 0x400) *n = 0;
    return (const uint8_t*)(g_base + RVA_TABLE_WHEEL);
}
static int bt_wheel_index(int id) {
    int n;
    const uint8_t* t = bt_wheel_table(&n);
    for (int i = 0; i < n; i++)
        if (*(const int*)(t + (size_t)i * ENTRY_SIZE) == id) return i;
    return -1;
}
// Which charts this player can play: the wheel table is the full table without the locked
// songs, and with level 0 for locked charts (built again by the game at every login).
static void bt_note_playable() {
    static ULONGLONG last = 0;
    ULONGLONG now = GetTickCount64();
    if (g_playable_known.load() && now - last < 500) return;
    last = now;
    int n;
    const uint8_t* t = bt_wheel_table(&n);
    if (n <= 0) return;
    static uint8_t mask[kPlayableMax];
    memset(mask, 0, sizeof(mask));
    for (int i = 0; i < n; i++) {
        const uint8_t* en = t + (size_t)i * ENTRY_SIZE;
        int id = *(const int*)(en + E_ID);
        if (id <= 0 || id >= kPlayableMax) continue;
        for (int d = 0; d < kDiffCount; d++)
            if (*(const int*)(en + E_LEVELS + 4 * d) > 0) mask[id] |= (uint8_t)(1 << d);
    }
    bool changed = !g_playable_known.load();
    for (int i = 0; i < kPlayableMax; i++)
        if (g_playable[i].exchange(mask[i]) != mask[i]) changed = true;
    g_playable_known = true;
    if (changed) g_playable_rev++;
}
static void bt_update_cur(uint8_t* wheel) {
    int n, cnt = *(int*)(wheel + W_COUNT), slot = *(int*)(wheel + W_SLOT);
    const uint8_t* t = bt_wheel_table(&n);
    int idx = (cnt > 0) ? *(int*)(wheel + W_MAP + 4 * (slot & 0xff)) : -1;
    if (idx >= 0 && idx < n) {
        g_cur_id = *(const int*)(t + (size_t)idx * ENTRY_SIZE);
        int d = *(int*)(wheel + W_DIFF);
        g_cur_diff = (d >= 0 && d < kDiffCount) ? d : -1;
    } else {
        g_cur_id = -1;
        g_cur_diff = -1;
    }
}

// The song id at a wheel slot (wrapping), or -1.
static int bt_id_at(uint8_t* wheel, int slot) {
    int n, cnt = std::min(*(int*)(wheel + W_COUNT), 0x100);
    const uint8_t* t = bt_wheel_table(&n);
    if (cnt <= 0) return -1;
    int idx = *(int*)(wheel + W_MAP + 4 * (((slot % cnt) + cnt) % cnt));
    return (idx >= 0 && idx < n) ? *(const int*)(t + (size_t)idx * ENTRY_SIZE) : -1;
}
static int bt_slot_of(uint8_t* wheel, int id) {
    int cnt = std::min(*(int*)(wheel + W_COUNT), 0x100);
    for (int s = 0; s < cnt; s++)
        if (bt_id_at(wheel, s) == id) return s;
    return -1;
}
// One step of the knob, made the way the knob code makes it (0x464ac / 0x464c1): the wheel
// scrolls, then refreshes the title, jacket and charts and restarts the preview.
static void bt_step(uint8_t* wheel, bool next) {
    *(int*)(wheel + W_SPEED) = 1;
    *(uint8_t*)(wheel + W_MOVED) = 0;
    (next ? step_next : step_prev)(wheel);
    if (afp_mc_op) {
        if (uint8_t* layer = *(uint8_t**)(wheel + W_LAYER))
            afp_mc_op(*(int*)(layer + 8), 0xf09, (const char*)(g_base + RVA_STR_SELECTED));
    }
    *(int*)(wheel + W_IDLE_FRAMES) = 0;
}

// "This cabinet picked song id": the wheel puts the cursor on it.
static void bt_message(uint8_t* buf, const uint8_t* wheel, int id) {
    void* obj = *(void**)(g_base + RVA_SELF_OBJ);
    int self = obj ? self_id(obj, nullptr) : 0;
    *(int16_t*)(buf + 0) = (int16_t)self;
    *(int16_t*)(buf + 2) = (int16_t)id;
    buf[4] = (uint8_t)(*(const int*)(wheel + W_DIFF) & 0x0f);  // keep the chart, no partner marks
}

// Every idle frame of the track select (game thread). buf is the message buffer of the
// wheel update; returning 1 with {this cabinet, song, chart shown} in it makes the wheel
// put the cursor on that song, like a selection from a matched cabinet. The decide that
// follows it is skipped (g_bt_skip_decide), and the cursor is put on the song next to the
// target first, so the last move is a normal knob step that refreshes everything.
static uint8_t GSTD hk_msg(uint8_t* buf) {
    g_bt_skip_decide = 0;  // only ever for the message returned below, in this frame
    uint8_t* wheel = g_stub_scene;
    ULONGLONG now = GetTickCount64();
    g_last_seen = now;
    copy_db_once();
    bt_note_playable();
    if (wheel) bt_update_cur(wheel);
    if (wheel && *(int*)(wheel + W_STATE) == 4) {
        std::unique_lock<std::mutex> lk(g_jump_mutex);
        if (g_phase != Phase::Idle) {
            if (now - g_t0 > kTimeoutMs) {
                finish(JumpResult::Timeout);
            } else if (g_cur_id.load() == g_target) {
                finish(JumpResult::Ok);
            } else {
                bool playable = bt_wheel_index(g_target) >= 0;
                int slot = playable ? bt_slot_of(wheel, g_target) : -1;
                int prev = slot < 0 ? -1 : bt_id_at(wheel, slot - 1);
                int next = slot < 0 ? -1 : bt_id_at(wheel, slot + 1);
                int cur = g_cur_id.load();
                int total = *(int*)(wheel + W_TOTAL);
                if (playable && slot < 0 && cur > 0 && total > *(int*)(wheel + W_COUNT) && total <= 0x100) {
                    // Hidden by the sort order (e.g. hit chart). The game goes back to its first
                    // order for a message, so send one for the song already under the cursor;
                    // the jump goes on from there, with every song on the wheel.
                    if (now - g_bt_sent > 300) {
                        logf("jump %d: hidden by the sort order; showing all songs", g_target);
                        *(int*)(wheel + W_COUNT) = total;
                        bt_message(buf, wheel, cur);
                        g_bt_sent = now;
                        g_bt_skip_decide = 1;
                        return 1;
                    }
                } else if (slot < 0) {
                    finish(JumpResult::NotFound);
                } else if (cur >= 0 && cur == prev) {
                    bt_step(wheel, true);  // next to it: a normal step onto it
                    g_bt_sent = now;
                } else if (cur >= 0 && cur == next) {
                    bt_step(wheel, false);
                    g_bt_sent = now;
                } else if (now - g_bt_sent > 300) {
                    int to = prev > 0 ? prev : g_target;  // the song before it (or itself if alone)
                    bt_message(buf, wheel, to);
                    g_bt_sent = now;
                    g_bt_skip_decide = 1;
                    return 1;
                }
            }
        }
        lk.unlock();
        std::lock_guard<std::mutex> ld(g_diff_mutex);
        if (g_diff_target >= 0) {
            int cur = *(int*)(wheel + W_DIFF);
            if (g_cur_id.load() != g_diff_id || cur == g_diff_target || g_diff_ticks > 6 || now - g_diff_t0 > 2000 ||
                g_diff_target >= kDiffCount) {
                g_diff_target = -1;
            } else {
                // One call per change: each call starts the chart-change animation (substate 9)
                // and saves the current substate to return to; a second call in the same frame
                // would save "9" and leave the wheel stuck in it (no input, no idle) - v0.19.
                // To land on the tapped chart with that one call, the step function is started
                // from the chart next to it: it looks for the next existing chart from
                // [wheel+0x5cc] (0x4b160 / 0x4b1a0), which is then the target itself.
                bool up = g_diff_target > cur;
                int from = up ? g_diff_target - 1 : g_diff_target + 1;
                if (from != cur && from >= 0 && from < kDiffCount) *(int*)(wheel + W_DIFF) = from;
                (up ? diff_up : diff_down)(wheel);
                if (*(int*)(wheel + W_DIFF) == from && from != cur) *(int*)(wheel + W_DIFF) = cur;  // didn't move
                g_diff_ticks++;
                bt_update_cur(wheel);
            }
        }
    }
    return o_msg(buf);
}

// "mov [g_stub_scene], ebp; mov [g_msg_queue], eax; jmp hook"
static bool patch_call_msg(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(16);
    if (!s) return false;
    s[0] = 0x89;
    s[1] = 0x2D;
    *(uint32_t*)(s + 2) = (uint32_t)(uintptr_t)&g_stub_scene;
    s[6] = 0xA3;
    *(uint32_t*)(s + 7) = (uint32_t)(uintptr_t)&g_msg_queue;
    s[11] = 0xE9;
    put_rel32(s + 11, (uintptr_t)hook);
    return patch_call_to(site, s);
}
// stdcall (buf): "mov eax, [g_msg_queue]; jmp 0x4b5e0" (it pops buf itself)
static void* make_msg_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(16);
    if (!t) return nullptr;
    t[0] = 0xA1;
    *(uint32_t*)(t + 1) = (uint32_t)(uintptr_t)&g_msg_queue;
    t[5] = 0xE9;
    put_rel32(t + 5, fn);
    return t;
}

// Replaces "call 0x447a0" at 0x463df:
//   call 0x447a0; cmp byte [flag], 0; je done; mov byte [flag], 0; mov dword [esp], after; done: ret
static bool patch_skip_decide(uintptr_t site, uintptr_t fn, uintptr_t after, volatile uint8_t* flag) {
    uint8_t* s = code_alloc(32);
    if (!s) return false;
    size_t i = 0;
    s[i] = 0xE8; put_rel32(s + i, fn); i += 5;
    s[i++] = 0x80; s[i++] = 0x3D; *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)flag; i += 4; s[i++] = 0x00;
    s[i++] = 0x74; s[i++] = 0x0E;
    s[i++] = 0xC6; s[i++] = 0x05; *(uint32_t*)(s + i) = (uint32_t)(uintptr_t)flag; i += 4; s[i++] = 0x00;
    s[i++] = 0xC7; s[i++] = 0x04; s[i++] = 0x24; *(uint32_t*)(s + i) = (uint32_t)after; i += 4;
    s[i++] = 0xC3;
    return patch_call_to(site, s);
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
    auto* nt = (IMAGE_NT_HEADERS32*)(g_base + dos->e_lfanew);
    logf("soundvoltex.dll at %p, timestamp %08lx, size %lx", (void*)g_base,
         (unsigned long)nt->FileHeader.TimeDateStamp, (unsigned long)nt->OptionalHeader.SizeOfImage);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        logf("unsupported soundvoltex.dll build (this DLL is for %s)", kBuildName);
        return false;
    }
    uintptr_t B = g_base;
    uintptr_t site = B + RVA_CALL_MSG, getdb = B + RVA_GET_MUSICDB;
    bool bytes_ok = same(site, kCallMsgBytes, sizeof(kCallMsgBytes)) && call_target(site) == B + RVA_MSG &&
                    same(B + RVA_MSG, kMsgBytes, sizeof(kMsgBytes)) &&
                    same(B + RVA_SELF_ID, kSelfIdBytes, sizeof(kSelfIdBytes)) &&
                    same(B + RVA_DIFF_UP, kDiffStepBytes, sizeof(kDiffStepBytes)) &&
                    same(B + RVA_DIFF_DOWN, kDiffStepBytes, sizeof(kDiffStepBytes)) &&
                    same(B + RVA_CALL_PLACED - 6, kPlacedBytes, sizeof(kPlacedBytes)) &&
                    call_target(B + RVA_CALL_PLACED) == B + RVA_PLACED_FN &&
                    same(B + RVA_AFTER_DECIDE, kAfterDecideBytes, sizeof(kAfterDecideBytes)) &&
                    same(B + RVA_STEP_NEXT, kStepBytes, sizeof(kStepBytes)) &&
                    same(B + RVA_STEP_PREV, kStepBytes, sizeof(kStepBytes)) &&
                    *(uint8_t*)getdb == 0xA1 && *(uint8_t*)(getdb + 5) == 0xC3;  // mov eax, [global]; ret
    if (!bytes_ok) {
        logf("code bytes don't match (patched or different build?); hooks not installed");
        return false;
    }
    get_db = (GetDbFn)getdb;
    self_id = (SelfIdFn)(B + RVA_SELF_ID);
    diff_up = (DiffStepFn)(B + RVA_DIFF_UP);
    diff_down = (DiffStepFn)(B + RVA_DIFF_DOWN);
    step_next = (DiffStepFn)(B + RVA_STEP_NEXT);
    step_prev = (DiffStepFn)(B + RVA_STEP_PREV);
    if (HMODULE afp = GetModuleHandleW(L"libafp-win32.dll")) afp_mc_op = (McOpFn)GetProcAddress(afp, "afp_mc_op");
    o_msg = (MsgFn)make_msg_thunk(B + RVA_MSG);
    // the decide skip first: without it the jump message would start the song
    if (!patch_skip_decide(B + RVA_CALL_PLACED, B + RVA_PLACED_FN, B + RVA_AFTER_DECIDE, &g_bt_skip_decide) ||
        !o_msg || !patch_call_msg(site, (void*)&hk_msg)) {
        logf("patching failed");
        return false;
    }
    logf("song jump and chart change enabled");
    uintptr_t slot = B + RVA_PLAY_VTABLE + PLAY_UPDATE_SLOT * 4;
    if (*(uintptr_t*)slot == B + RVA_PLAY_UPDATE && same(B + RVA_PLAY_UPDATE, kPlayUpdateBytes, sizeof(kPlayUpdateBytes))) {
        o_play_update = (PlayUpdateFn)(B + RVA_PLAY_UPDATE);
        DWORD old;
        if (VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old)) {
            *(uintptr_t*)slot = (uintptr_t)&hk_play_update;
            VirtualProtect((void*)slot, 4, old, &old);
            logf("judgement counts enabled");
        }
    } else {
        logf("play scene doesn't match; judgement counts disabled");
    }
    install_card_hook(mod);
    install_timing_hooks();
    install_laser_hook();
    logf("hooks installed (%s; no play options on this version)", kBuildName);
    return true;
}
#elif SDVX_GW || SDVX_II
// ---- GRAVITY WARS (and INFINITE INFECTION) --------------------------------------------------------
// The scene checks these before it hands the right knob to MoveCursor or the left knob to
// ChangeDifficulty (0x13d61e .. 0x13d6a7); a true one means the knob drives something else.
static uint8_t (*pred_menu)(void*) = nullptr;     // 0x13b660 ()
static uint8_t (*pred_start)(void*) = nullptr;    // 0x41af0 ()
static uint8_t (*pred_overlay)(void*) = nullptr;  // 0x75d30 (eax)
static int (*mode_of_scene)(void*) = nullptr;     // 0x159530(0xa30a0(esi))
static uint8_t gw_pred_menu(void* scene) { return pred_menu(scene) || pred_start(scene); }
static uint8_t gw_pred_overlay(void* scene) {
    void* ovl = *(void**)((uint8_t*)scene + SCENE_OVERLAY);
    return ovl && pred_overlay(ovl);
}
static uint8_t gw_pred_mode(void* scene) {
    void* m = *(void**)((uint8_t*)scene + SCENE_MODE);
    return m && mode_of_scene(m) == kModeOtherList;
}

// "push ebx/esi/edi/ebp; mov esi, [esp+0x14]; call 0xa30a0; mov ecx, eax; call 0x159530;
// pop ...; ret"
[[maybe_unused]] static void* make_mode_thunk(uintptr_t obj_fn, uintptr_t mode_fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t pre[] = {0x53, 0x56, 0x57, 0x55, 0x8B, 0x74, 0x24, 0x14};
    memcpy(t, pre, 8);
    t[8] = 0xE8;
    put_rel32(t + 8, obj_fn);
    t[13] = 0x8B;
    t[14] = 0xC8;  // mov ecx, eax
    t[15] = 0xE8;
    put_rel32(t + 15, mode_fn);
    const uint8_t post[] = {0x5D, 0x5F, 0x5E, 0x5B, 0xC3};
    memcpy(t + 20, post, 5);
    return t;
}

#if SDVX_GW
// cdecl int (int index, int value): "mov eax, index; push value; call fn; add esp, 4",
// with ebx/esi/edi/ebp saved.
static void* make_setting_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t pre[] = {0x53, 0x56, 0x57, 0x55,         // push ebx, esi, edi, ebp
                           0x8B, 0x44, 0x24, 0x14,         // mov eax, [esp+0x14] (index)
                           0xFF, 0x74, 0x24, 0x18};        // push dword [esp+0x18] (value)
    memcpy(t, pre, 12);
    t[12] = 0xE8;
    put_rel32(t + 12, fn);
    const uint8_t post[] = {0x83, 0xC4, 0x04, 0x5D, 0x5F, 0x5E, 0x5B, 0xC3};
    memcpy(t + 17, post, 8);
    return t;
}
static int (*setting_get)(int index, int def) = nullptr;
static int (*setting_set)(int index, int value) = nullptr;

// The settings store seen through HH's option struct layout (game thread only).
static int g_po[9], g_po_read[9];
static int* gw_player_setting() {
    for (int i = 0; i < 9; i++) {
        int idx = kGwSettingIndex[i];
        g_po[i] = idx >= 0 ? setting_get(idx, 0) : 0;
        g_po_read[i] = g_po[i];
    }
    return g_po;
}
static void gw_commit(int* po) {
    for (int i = 0; i < 9; i++) {
        int idx = kGwSettingIndex[i];
        if (idx >= 0 && po[i] != g_po_read[i]) {
            setting_set(idx, po[i]);
            g_po_read[i] = po[i];
        }
    }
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
    auto* nt = (IMAGE_NT_HEADERS32*)(g_base + dos->e_lfanew);
    logf("soundvoltex.dll at %p, timestamp %08lx, size %lx", (void*)g_base,
         (unsigned long)nt->FileHeader.TimeDateStamp, (unsigned long)nt->OptionalHeader.SizeOfImage);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        logf("unsupported soundvoltex.dll build (this DLL is for %s)", kBuildName);
        return false;
    }
    uintptr_t B = g_base;
    uintptr_t site_move = B + RVA_CALL_MOVECURSOR, site_knob = B + RVA_CALL_KNOB;
    uintptr_t getdb = B + RVA_GET_MUSICDB;
    bool bytes_ok = *(uint8_t*)site_move == 0xE8 && *(uint8_t*)site_knob == 0xE8 &&
                    call_target(site_move) == B + RVA_MOVECURSOR && call_target(site_knob) == B + RVA_KNOB &&
                    same(B + RVA_MOVECURSOR, kMoveCursorPrologue, sizeof(kMoveCursorPrologue)) &&
                    same(B + RVA_KNOB, kKnobPrologue, sizeof(kKnobPrologue)) &&
                    same(B + RVA_PRED_MENU, kPredMenuBytes, sizeof(kPredMenuBytes)) &&
                    same(B + RVA_PRED_START, kPredStartBytes, sizeof(kPredStartBytes)) &&
                    same(B + RVA_PRED_OVERLAY, kPredOverlayBytes, sizeof(kPredOverlayBytes)) &&
                    same(B + RVA_MODE_OBJ, kModeObjBytes, sizeof(kModeObjBytes)) &&
                    same(B + RVA_MODE_OF, kModeOfBytes, sizeof(kModeOfBytes)) &&
                    *(uint8_t*)getdb == 0xA1 && *(uint8_t*)(getdb + 5) == 0xC3;  // mov eax, [global]; ret
    if (!bytes_ok) {
        logf("code bytes don't match (patched or different build?); hooks not installed");
        return false;
    }
    o_move = (MoveCursorFn)(B + RVA_MOVECURSOR);
    get_db = (GetDbFn)getdb;
    o_knob = (KnobFn)(B + RVA_KNOB);
    get_cur_key = &hh_cur_key;
    pred_menu = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_MENU, false);
    pred_start = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_START, false);
    pred_overlay = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_OVERLAY, false);
    mode_of_scene = (int (*)(void*))make_mode_thunk(B + RVA_MODE_OBJ, B + RVA_MODE_OF);
    if (!pred_menu || !pred_start || !pred_overlay || !mode_of_scene) {
        logf("could not allocate thunk memory");
        return false;
    }
    scene_mode_f = &gw_pred_menu;
    scene_mode_11 = &gw_pred_overlay;
    scene_mode_12 = &gw_pred_mode;
    scene_no_diff = &no_pred;
    if (same(B + RVA_SETTING_GET, kSettingGetBytes, sizeof(kSettingGetBytes)) &&
        same(B + RVA_SETTING_SET, kSettingSetBytes, sizeof(kSettingSetBytes))) {
        setting_get = (int (*)(int, int))make_setting_thunk(B + RVA_SETTING_GET);
        setting_set = (int (*)(int, int))make_setting_thunk(B + RVA_SETTING_SET);
    }
    if (setting_get && setting_set) {
        get_player_setting = &gw_player_setting;
        commit_player_setting = &gw_commit;
    } else {
        logf("settings functions don't match; the Option screen is disabled");
    }
    if (!patch_call_plain(site_move, (void*)&hk_move_cursor) || !patch_call_ebp(site_knob, (void*)&hk_knob_hh)) {
        logf("patching failed");
        return false;
    }
    uintptr_t site_knob_l = B + RVA_CALL_KNOB_L;
    if (*(uint8_t*)site_knob_l == 0xE8 && call_target(site_knob_l) == B + RVA_KNOB &&
        patch_call_ebp(site_knob_l, (void*)&hk_knob_l_hh)) {
        logf("difficulty change enabled");
        if (!memcmp((void*)(B + RVA_CHANGE_DIFF), kChangeDiffBytes, sizeof(kChangeDiffBytes)))
            change_diff = (ChangeDiffFn)make_list_delta_thunk(B + RVA_CHANGE_DIFF);
        logf(change_diff ? "difficulty jumps directly" : "chart change doesn't match; difficulty steps one per frame");
    } else
        logf("left knob call doesn't match; difficulty change disabled");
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
    install_folder_hooks();
    install_chart_state();
    install_card_hook(mod);
    install_timing_hooks();
    install_laser_hook();
    logf("hooks installed (%s)", kBuildName);
    return true;
}
#else  // SDVX_II
// MoveCursor takes the list in eax: the call-site stub turns the call into
// hk_move_cursor(list, delta, skip) (stdcall), and o_move calls the game's function back
// the same way.
static bool patch_move_eax(uintptr_t site, void* hook) {
    uint8_t* s = code_alloc(16);
    if (!s) return false;
    const uint8_t b[] = {0x59, 0x50, 0x51};  // pop ecx (return address); push eax (list); push ecx
    memcpy(s, b, 3);
    s[3] = 0xE9;
    put_rel32(s + 3, (uintptr_t)hook);  // jmp hook (ret 0xc pops list + the caller's 2 args)
    return patch_call_to(site, s);
}
static void* make_move_eax_thunk(uintptr_t fn) {
    uint8_t* t = code_alloc(32);
    if (!t) return nullptr;
    const uint8_t pre[] = {0x8B, 0x44, 0x24, 0x04,   // mov eax, [esp+4] (list)
                           0xFF, 0x74, 0x24, 0x0C,   // push [esp+0xc] (skip)
                           0xFF, 0x74, 0x24, 0x0C};  // push [esp+0xc] (delta)
    memcpy(t, pre, 12);
    t[12] = 0xE8;
    put_rel32(t + 12, fn);  // call MoveCursor (ret 8)
    t[17] = 0xC2; t[18] = 0x0C; t[19] = 0x00;  // ret 0xc
    return t;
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
    auto* nt = (IMAGE_NT_HEADERS32*)(g_base + dos->e_lfanew);
    logf("soundvoltex.dll at %p, timestamp %08lx, size %lx", (void*)g_base,
         (unsigned long)nt->FileHeader.TimeDateStamp, (unsigned long)nt->OptionalHeader.SizeOfImage);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        logf("unsupported soundvoltex.dll build (this DLL is for %s)", kBuildName);
        return false;
    }
    uintptr_t B = g_base;
    uintptr_t site_move = B + RVA_CALL_MOVECURSOR, site_knob = B + RVA_CALL_KNOB;
    uintptr_t getdb = B + RVA_GET_MUSICDB;
    bool bytes_ok = *(uint8_t*)site_move == 0xE8 && *(uint8_t*)site_knob == 0xE8 &&
                    call_target(site_move) == B + RVA_MOVECURSOR && call_target(site_knob) == B + RVA_KNOB &&
                    same(B + RVA_MOVECURSOR, kMoveCursorPrologue, sizeof(kMoveCursorPrologue)) &&
                    same(B + RVA_KNOB, kKnobPrologue, sizeof(kKnobPrologue)) &&
                    same(B + RVA_PRED_MENU, kPredMenuBytes, sizeof(kPredMenuBytes)) &&
                    same(B + RVA_PRED_START, kPredStartBytes, sizeof(kPredStartBytes)) &&
                    same(B + RVA_PRED_OVERLAY, kPredOverlayBytes, sizeof(kPredOverlayBytes)) &&
                    same(B + RVA_MODE_OF, kModeOfBytes, sizeof(kModeOfBytes)) &&
                    *(uint8_t*)getdb == 0xA1 && *(uint8_t*)(getdb + 5) == 0xC3;  // mov eax, [global]; ret
    if (!bytes_ok) {
        logf("code bytes don't match (patched or different build?); hooks not installed");
        return false;
    }
    o_move = (MoveCursorFn)make_move_eax_thunk(B + RVA_MOVECURSOR);
    get_db = (GetDbFn)getdb;
    o_knob = (KnobFn)(B + RVA_KNOB);
    get_cur_key = &hh_cur_key;
    pred_menu = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_MENU, false);
    pred_start = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_START, false);
    pred_overlay = (uint8_t(*)(void*))make_reg_thunk(B + RVA_PRED_OVERLAY, false);
    mode_of_scene = (int (*)(void*))make_reg_thunk(B + RVA_MODE_OF, false);
    if (!o_move || !pred_menu || !pred_start || !pred_overlay || !mode_of_scene) {
        logf("could not allocate thunk memory");
        return false;
    }
    scene_mode_f = &gw_pred_menu;
    scene_mode_11 = &gw_pred_overlay;
    scene_mode_12 = &gw_pred_mode;
    scene_no_diff = &no_pred;
    if (!patch_move_eax(site_move, (void*)&hk_move_cursor) || !patch_call_ebp(site_knob, (void*)&hk_knob_hh)) {
        logf("patching failed");
        return false;
    }
    uintptr_t site_knob_l = B + RVA_CALL_KNOB_L;
    if (*(uint8_t*)site_knob_l == 0xE8 && call_target(site_knob_l) == B + RVA_KNOB &&
        patch_call_ebp(site_knob_l, (void*)&hk_knob_l_hh)) {
        logf("difficulty change enabled");
        if (!memcmp((void*)(B + RVA_CHANGE_DIFF), kChangeDiffBytes, sizeof(kChangeDiffBytes)))
            change_diff = (ChangeDiffFn)make_list_delta_thunk(B + RVA_CHANGE_DIFF);
        logf(change_diff ? "difficulty jumps directly" : "chart change doesn't match; difficulty steps one per frame");
    } else
        logf("left knob call doesn't match; difficulty change disabled");
    uintptr_t site_n1 = B + RVA_CALL_NEAR_CHIP, site_n2 = B + RVA_CALL_NEAR_LONG;
    if (*(uint8_t*)site_n1 == 0xE8 && *(uint8_t*)site_n2 == 0xE8 && call_target(site_n1) == B + RVA_JUDGE_NEAR &&
        call_target(site_n2) == B + RVA_JUDGE_NEAR && same(B + RVA_JUDGE_NEAR, kJudgeNearBytes, sizeof(kJudgeNearBytes)) &&
        patch_near_call(site_n1, B + RVA_JUDGE_NEAR, true) && patch_near_call(site_n2, B + RVA_JUDGE_NEAR, true))
        logf("early/late count enabled");
    else
        logf("near judge calls don't match; early/late count disabled");
    // The play scene hook only reads the judgement counts here (no options to apply).
    uintptr_t slot = B + RVA_PLAY_VTABLE + PLAY_UPDATE_SLOT * 4;
    if (*(uintptr_t*)slot == B + RVA_PLAY_UPDATE && same(B + RVA_PLAY_UPDATE, kPlayUpdateBytes, sizeof(kPlayUpdateBytes))) {
        o_play_update = (PlayUpdateFn)(B + RVA_PLAY_UPDATE);
        DWORD old;
        if (VirtualProtect((void*)slot, 4, PAGE_READWRITE, &old)) {
            *(uintptr_t*)slot = (uintptr_t)&hk_play_update;
            VirtualProtect((void*)slot, 4, old, &old);
            logf("judgement counts enabled");
        }
    } else {
        logf("play scene doesn't match; judgement counts disabled");
    }
    install_folder_hooks();
    install_chart_state();
    install_card_hook(mod);
    install_timing_hooks();
    install_laser_hook();
    logf("hooks installed (%s; no play options on this version)", kBuildName);
    return true;
}
#endif  // SDVX_GW / SDVX_II
#else
static uint8_t (*ars_allowed_thunk)(void*) = nullptr;
static uint8_t hh_ars_allowed(int mode) { return ars_allowed_thunk((void*)(intptr_t)mode); }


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
        patch_call_ebp(site_knob_l, (void*)&hk_knob_l_hh)) {
        logf("difficulty change enabled");
        if (!memcmp((void*)(B + RVA_CHANGE_DIFF), kChangeDiffBytes, sizeof(kChangeDiffBytes)))
            change_diff = (ChangeDiffFn)make_list_delta_thunk(B + RVA_CHANGE_DIFF);
        logf(change_diff ? "difficulty jumps directly" : "chart change doesn't match; difficulty steps one per frame");
    } else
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
    install_folder_hooks();
    install_chart_state();
    install_card_hook(mod);
    install_timing_hooks();
    install_laser_hook();
    logf("hooks installed (%s)", kBuildName);
    return true;
}

#endif  // SDVX_GW
#endif

} // namespace game
