# SDVX Legacy Subscreen v0.11.1

A touch panel for SOUND VOLTEX VIVID WAVE and HEAVENLY HAVEN under spice2x, styled after the cabinet's subscreen. Search for a song and tap it: the game's song cursor moves to that song, with the normal preview. There is also a 10-key popup.

**Supported game builds** (one DLL each, in `dist\`):

| Game | Datecode | Game DLL | Use | Start with |
|---|---|---|---|---|
| VIVID WAVE | KFC-2020122200 | 64-bit | `dist\vivid_wave\sdvx_legacy_subscreen.dll` | `spice64.exe` |
| HEAVENLY HAVEN | KFC-2019020600 | 32-bit | `dist\heavenly_haven\sdvx_legacy_subscreen.dll` | `spice.exe` |

A 64-bit DLL can't load into a 32-bit game (and the other way round), so use the one that matches. On any other build the DLL refuses to patch the game and only logs a message; the panel still opens.

## Install
1. Copy the DLL for your game and `sdvx_legacy_subscreen.ini` into one folder.
2. Start the game with it. For the 10-key, also start the SpiceAPI:
   - VIVID WAVE: `spice64.exe -k C:\path\to\sdvx_legacy_subscreen.dll -api 1337`
   - HEAVENLY HAVEN: `spice.exe -k C:\path\to\sdvx_legacy_subscreen.dll -api 1337`
   (Add `-apipass <pw>` if you like, and put the same password in the ini.)
3. The panel opens on the first monitor that isn't your main one. Ctrl+Alt+S hides it and shows it again.
4. Enter track select once. That's when the song list loads.

## Screens
- **Top bar:**
  - The grid button (top left) opens and closes the 10-key popup.
  - HOME, オプション (game options), 楽曲検索 (Song search) and MISC (panel settings and themes) switch screens.
  - STATUS on the right shows TRACK SELECT on the song select screen and PLAYING during a song.
- **HOME:** two big buttons, オプション (game options) and 楽曲検索.
- **楽曲検索 (Song search):**
  - **Left:** the track card: the song under the game's cursor right now, with jacket, title, artist, effector, illustrator and its charts (the selected one is filled in). Tap another chart to switch the game to it.
  - **Right:** search results with jacket, title, artist and levels. Drag to scroll. Tap a song to move the game cursor to it; the gold frame marks the song under the cursor.
  - **Search bar:** shows the result count (件). The ∨ / ∧ button next to it hides or shows the keyboard; with the keyboard hidden, the list uses the full height.
  - **Keyboard:** あ switches to the kana keyboard (with 小 ゛ ゜ ー like the cabinet); ABC switches back.
  - **What it matches:**
    - Romaji is matched against the kana readings: `kanade` finds かなで.
    - Kana typed directly is matched against titles and readings.
    - You can also search by artist, the song folder name, or the song ID.
- **オプション (Option): the game's play options**, as on track select.
  - Tap a tile to open a dropdown list and pick a value (tap outside to close):
    - 判定表示位置 (early/late position): STANDARD / UPPER / UPPER+ / OFF / LOWER.
    - ランダム・ミラー: OFF / MIRROR / RANDOM / MIRROR+RANDOM.
    - レートスタイル: EFFECTIVE / EXCESSIVE.
    - ARS: only when EXCESSIVE. Hidden in LIGHT START, where the game doesn't allow ARS.
    - ラインカラー L / R: BLUE / PINK / GREEN / YELLOW.
  - The three sliders on the right are 判定タイミング(音) (sound timing, -16..+16), 判定タイミング(描画) (draw timing, -16..+16) and ハイスピード (x0.5..x8.0). Drag them or use ▲ ▼.
  - **SET** (under hi-speed, track select only) sets or releases the speed anchor, the same as the game's own button on the hi-speed page: the speed is fixed to this song's BPM × hi-speed (shown as ANCHOR next to it), and the hi-speed then follows each song's BPM.
  - **During a song** (STATUS: PLAYING) the three sliders still work and take effect immediately. The tiles are locked until the song ends, as in the game.
  - **Game's own option window (FX-L + FX-R):** the panel stays live while it is open. Changes from the panel show in the window, and changes made in the window show on the panel.
  - **Track card** under the tiles:
    - On track select it shows the song under the cursor. Tap a chart (NOV / ADV / EXH / INF... / MXM) to switch to it; the game does the same as turning the left knob.
    - During a song it shows the jacket, title and artist, plus the chart being played and live counts: CRITICAL, NEAR (split into EARLY / LATE), ERROR, CHAIN and SCORE.
  - "BPM × ハイスピード" shows the speed for the selected song.
  - Changes go straight into the game's own option data, and the game saves them with your profile at the end of the credit like any other option change.
- **MISC:** the panel's own settings, in two sub-tabs.
  - **パネル設定:** saved to the ini right away:
    - 10-key side and whether it's open at start;
    - which keyboard comes first (ABC/かな);
    - SpiceAPI status, with a RECONNECT button;
    - whether the jacket folder was found.
- **10-key popup:** 7-8-9 / 4-5-6 / 1-2-3 (numpad order), 0, 00 and 訂正, sent through SpiceAPI. Each key is held for at least 80 ms.

## SpiceAPI
The panel connects by itself and retries every 3 s while spice isn't reachable. While connected, it checks the connection every 5 s, so the status on the Option screen and on the 10-key is accurate.

## HEAVENLY HAVEN differences
- **Song search:** HH's track select has no folders; the wheel is one list shaped by the sort and narrow-down settings. A song that isn't in that list (locked, or filtered out) shows "Not in the list"; change the game's sort/filter and tap it again.
- **Options:** the same tiles as on VIVID WAVE. Draw timing goes from -8 to +8. HH has no sound timing option, so that slider shows 非対応.
- **During a song:** hi-speed and draw timing can be changed from the panel; CRITICAL / NEAR (EARLY / LATE) / ERROR / CHAIN / SCORE are shown on the track card.
- **Jackets:** read from HH's `.ifs` archives in `data\graphics\jk\` (`jk_VVV_NNNN_D_b.ifs`; `_s` and plain ones are used too). The panel finds the folder next to the game's `modules` folder; if yours is elsewhere, set `[paths] music=` to the `jk` folder.

## Jackets
On VIVID WAVE they are read from the game's own files: `contents\data\music\NNNN_name\jk_NNNN_D(_b).png`. The panel finds the folder next to the game's `modules` folder. If yours is elsewhere, set `[paths] music=` in the ini.

## Settings (`sdvx_legacy_subscreen.ini`)
| Key | Meaning |
|---|---|
| `[panel] monitor` | `auto`, `window` (small movable window; drag the top bar), or a monitor number |
| `[panel] tenkey` | 1 = 10-key popup open at start |
| `[panel] tenkey_side` | `left` or `right` |
| `[panel] keyboard` | `abc` or `kana` |
| `[paths] music` | song folder, if it isn't found automatically |
| `[api] host/port/password` | SpiceAPI connection for the 10-key. `port=0` turns it off |
| `[api] keypad_unit` | Keypad number in SpiceAPI (0) |
| `[theme] active` | `lime` `pink` `cyan` `orange` `purple` `red` `gold` `mono`, or `custom1`..`custom3` |
| `[theme] custom1..3` | 8 colours `#RRGGBB,...` (order in the ini comments); you can also edit them by hand |

Some kanji in SDVX's music_db stand in for accented letters and symbols (驩 = Ø, 齲 = ♥, 齷 = é, ...). A built-in table fixes the common ones for display. Add or fix pairs in `sdvx_legacy_subscreen_chars.txt` next to the DLL: UTF-8, one `漢=X` per line.

## Log
`sdvx_legacy_subscreen.log` next to the DLL. It records the build check, the hooks, the song count, the jacket folder, each jump and SpiceAPI connection changes.

## How it works
The DLL rewrites three `call` instructions in soundvoltex.dll, after checking the bytes first:
- the track select's knob read. The game only moves the cursor on frames where the knob turned, so while a jump is pending this reports one knob tick (only when the song wheel itself would get it). The same hook reads the song and difficulty under the cursor every frame;
- the knob path's call to `CMusicList::MoveCursor`, so a jump replaces the knob's step count for one frame;
- its `IsStartPressed` call, used only to open the ALL folder.

For in-song changes it also swaps one entry in the play scene's vtable (its per-frame update), so changes are written on the game's own thread.

v0.7 adds four more call patches, each checked separately; if one doesn't match, only that feature is turned off and the log says which:
- the track select's left-knob read (chart change from the panel);
- a call at the top of the option window's handler (sync while FX-L + FX-R is open);
- the two calls that count a NEAR (to split them into EARLY / LATE; the game itself doesn't keep that count).

On HEAVENLY HAVEN the same hooks sit at HH's equivalent call sites (the track select's two knob reads and its MoveCursor call, the option window's knob read, the two NEAR calls, the play scene's update). HH's game functions mostly take their arguments in registers, so the DLL builds small machine-code stubs for those calls. There are no folders, so there is no START hook.

Everything else (scroll sound, info panel, preview) is the game's own code. Details and offsets: project doc `claude/sdvx-legacy-subscreen.md`.

## Changes
- **v0.11.1:** HEAVENLY HAVEN: fixed artist showing the title's reading (and artist search); jackets prefer the `_b` archive at every size and try the next file if one can't be read.
- **v0.11:** HEAVENLY HAVEN jackets: the panel reads the `.ifs` archives in `data\graphics\jk` (KBin manifest, avslz texture, argb8888rev).
- **v0.10:** HEAVENLY HAVEN (KFC-2019020600) support with a separate 32-bit DLL: song search and jump, chart change, Option screen (draw timing +-8, no sound timing), option window sync, in-song hi-speed and draw timing, judgement counts. `dist\` now has `vivid_wave\` and `heavenly_haven\` folders.
- **v0.9.1:** 10-key in numpad order (7-8-9 on top).
- **v0.9:** renamed from SDVX Song Search. The files are now `sdvx_legacy_subscreen.dll` / `.ini` / `.log` / `_chars.txt`. On first start, an old `sdvx_song_search.ini` (and `_chars.txt`) next to the DLL is copied to the new name, so your settings and themes carry over.
- **v0.8:** cleaner sliders (no default-position lines, smaller ▲ ▼ under each bar); SET button for the speed anchor.
- **v0.7:** the panel stays in sync while the game's option window (FX-L + FX-R) is open, both ways; track card on the Option screen (tap a chart to switch to it); live CRITICAL / NEAR (EARLY / LATE) / ERROR / CHAIN / SCORE during a song; a hi-speed change also updates the BPM-fixed speed if that is on.
- **v0.6:** hi-speed, sound timing and draw timing can be changed during a song; ARS is hidden in LIGHT START; option tiles open dropdown lists instead of cycling.
- **v0.5:** オプション now holds the game's play options (hi-speed, sound/draw timing, rate style + ARS, mirror/random, line colours, early/late position). The old panel settings and themes moved to the new MISC tab.
- **v0.4:** themes: 8 presets plus 3 editable custom themes (on-panel colour editor), saved in the ini.
- **v0.3:**
  - new look styled after the cabinet subscreen: HOME / Option / Song search;
  - current-song card and jackets read from the game files;
  - levels and effector/illustrator credits;
  - kana keyboard and hideable keyboard;
  - 10-key popup from the top-left button;
  - SpiceAPI auto-reconnect.
- **v0.2:** fixed: tapping a song did nothing and timed out unless the knob was turned.
- v0.1: first version.

## Build
- Windows: `build.bat` builds both DLLs (finds Visual Studio by itself; needs the "Desktop development with C++" workload). Not needed to use the mod: `dist\` already has both.
- Linux (mingw-w64, x86_64 and i686): `sh build.sh`
- `test/harness_hh.cpp` (32-bit, run under Wine) tests the HEAVENLY HAVEN layouts and runs the real call stubs and register thunks against small pieces of fake game code with the same calling conventions.
- `test/harness.cpp` fakes the song wheel and the DB:
  - On Linux (`g++ -Itest/shim test/harness.cpp -licuuc`) it tests the search and the jump logic.
  - Built for Windows and run with `ui`, it opens the panel with demo songs and saves screenshots.
