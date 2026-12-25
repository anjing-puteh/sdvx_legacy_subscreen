// Game-side part: offsets for soundvoltex.dll (SDVX VIVID WAVE, build 2020-12-17),
// call-site patches, song database reader and the "jump to song" state machine.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#define SDVX_LS_VERSION "v0.25"
#define SDVX_LS_VERSION_W L"v0.25"

namespace game {

struct Song {
    int id = 0;
    std::wstring title;
    std::wstring artist;
    std::wstring title_yomi;
    std::wstring artist_yomi;
    std::wstring ascii;            // folder name, e.g. "max_burning"
    int version = 0;               // game version the song came from (1 = BOOTH ...)
    int inf_ver = 0;               // 4th chart name: 2 INF, 3 GRV, 4 HVN, 5 VVD
    int level[5] = {0, 0, 0, 0, 0};  // NOV ADV EXH INF/GRV/HVN/VVD MXM, 0 = no chart
    float bpm_min = 0, bpm_max = 0;  // 0 = unknown
    std::wstring illustrator[5];
    std::wstring effector[5];
    // normalized copies for searching (see search.h)
    std::wstring n_title, n_artist, n_yomi, n_ascii;
};

enum class JumpResult { None, Pending, Ok, NotFound, Timeout, Failed };

// Waits for soundvoltex.dll, checks the build, patches the two call sites.
// Returns false (and logs why) if the build doesn't match.
bool install();

// Song list (empty until the game has entered music select once).
bool songs_ready();
std::vector<Song> songs_copy();

// Ask the game thread to move the cursor to this song.
void request_jump(int music_id);
JumpResult jump_result(int* music_id_out = nullptr);
const wchar_t* jump_result_text(JumpResult r);

// True while the music select screen is calling our hook (seen within the last second),
// including while its option window (FX-L + FX-R) is open.
bool in_music_select();
int current_music_id();  // song under the cursor, -1 if none / unknown
// Charts of a song this player can select (bit 0 = NOV ...): 0 = the whole song is locked, -1 =
// not known (before track select).
int playable_charts(int music_id);
int lock_marked_charts(int music_id);  // of those, the ones the game shows with its own lock (VW / HH)
int playable_revision();  // changes when the answers above change
int current_difficulty();  // 0-4 for the song under the cursor, -1 if unknown

// The game's play options (the option windows on track select), in the game's own
// display units. Only valid while track select is running; changes are applied on the
// game thread on the next frame.
struct GameOptions {
    bool valid = false;
    bool supported = true;
    bool hs_only = false;  // INFINITE INFECTION / BOOTH: only the in-song hi-speed (START + knob)
    int hs_lo = 5, hs_hi = 80;  // hi-speed range x10
    bool in_play = false;  // during a song only hi-speed and the two timings can change
    bool ars_available = true;  // false in modes without ARS (e.g. light start)
    bool notes_available = true;  // false on GRAVITY WARS (no random/mirror option)
    int hispeed_x10 = 10;  // 5..80 = x0.5..x8.0
    int rate = 0;          // 0 EFFECTIVE, 1 EXCESSIVE
    int ars = 0;           // 0 off, 1 on (EXCESSIVE only)
    int notes = 0;         // 0 none, 1 mirror, 2 random, 3 mirror + random
    int el_pos = 0;        // 0 STANDARD, 1 UPPER, 2 UPPER+, 3 OFF, 4 LOWER
    int draw = 0;          // draw timing as shown in the game, -draw_range..draw_range
    int draw_range = 16;   // 16 on VIVID WAVE, 8 on HEAVENLY HAVEN / GRAVITY WARS
    int sound = 0;         // sound timing, -16..16
    bool sound_valid = false;
    int color_l = 0, color_r = 1;  // effect line colours 0..3
    int anchor = 0;  // speed anchor (BPM x hi-speed the speed is fixed to), 0 = off
};
// Anchor: 1 = fix the speed to the current song's BPM x hi-speed, 0 = off (what the game's
// button 6 does on the option window's hi-speed page). Track select only.
enum class Opt { HiSpeed, Rate, Ars, Notes, ElPos, Draw, Sound, ColorL, ColorR, Anchor };
GameOptions options();
void set_option(Opt o, int value);

// Ask the game thread to switch the song under the cursor to this chart (0-4), the same
// way the left knob does on track select. Ignored if that chart doesn't exist.
void request_difficulty(int slot);

// Judgement counts of the song being played (valid only while in_play).
struct PlayStats {
    bool valid = false;
    int critical = 0, nears = 0, errors = 0;  // ("near" is a macro in windows.h)
    int early = 0, late = 0;  // NEAR split by timing (counted by this mod)
    bool has_early_late = true;  // false on BOOTH (its NEAR judge gets no timing)
    int chain = 0, max_chain = 0;
    int score = 0;  // 0..10,000,000
    bool result = false;  // the song has ended: the result screen (final counts)
};
PlayStats play_stats();  // valid during a song and on the result screen after it
bool in_result();

// Local ms timing (timing.h): which control the Option screen shows for it.
enum class TimingKind { None, Toggle, Dropdown };  // Toggle: no game offsets; Dropdown: game / custom
TimingKind timing_kind();
// Short key of the game version this DLL is built for: vivid_wave, heavenly_haven, gravity_wars,
// infinite_infection or booth.
const char* build_key();
// True when line (laser) colours can be changed during a song (VW / HH / GW, when the hook
// that finds the game's copy of them is installed).
bool laser_colors_in_play();
// Session upkeep (UI thread, every tick): new session on the card entry screen, player name.
void session_poll();

// Short label of a chart slot: "NOV" "ADV" "EXH" "INF"/"GRV"/"HVN"/"VVD" "MXM".
const wchar_t* diff_label(int slot, int inf_ver);

} // namespace game
