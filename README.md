# SDVX Legacy Subscreen v0.15

A touch panel for SOUND VOLTEX VIVID WAVE, HEAVENLY HAVEN, GRAVITY WARS, II INFINITE INFECTION and BOOTH under spice2x, styled after the cabinet's subscreen. Search for a song and tap it: the game's song cursor moves to that song, with the normal preview. There is also a 10-key popup.

**Supported game builds** (one DLL each, in `dist\`):

| Game | Datecode | Game DLL | Use | Start with |
|---|---|---|---|---|
| VIVID WAVE | KFC-2020122200 | 64-bit | `dist\vivid_wave\sdvx_legacy_subscreen.dll` | `spice64.exe` |
| HEAVENLY HAVEN | KFC-2019020600 | 32-bit | `dist\heavenly_haven\sdvx_legacy_subscreen.dll` | `spice.exe` |
| GRAVITY WARS | KFC-2016121200 | 32-bit | `dist\gravity_wars\sdvx_legacy_subscreen.dll` | `spice.exe` |
| II INFINITE INFECTION | KFC-2014102200 | 32-bit | `dist\infinite_infection\sdvx_legacy_subscreen.dll` | `spice.exe` |
| BOOTH | KFC-2013052900 | 32-bit | `dist\booth\sdvx_legacy_subscreen.dll` | `spice.exe` |

A 64-bit DLL can't load into a 32-bit game (and the other way round), and each 32-bit DLL only patches its own game, so use the one that matches. On any other build the DLL refuses to patch the game and only logs a message; the panel still opens.

## Install
1. Copy the DLL for your game and `sdvx_legacy_subscreen.ini` into one folder.
2. Start the game with it. For the 10-key, also start the SpiceAPI:
   - VIVID WAVE: `spice64.exe -k C:\path\to\sdvx_legacy_subscreen.dll -api 1337`
   - HEAVENLY HAVEN / GRAVITY WARS / INFINITE INFECTION / BOOTH: `spice.exe -k C:\path\to\sdvx_legacy_subscreen.dll -api 1337`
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
    - On track select it shows the song under the cursor. Tap a chart (NOV / ADV / EXH / INF... / MXM) to switch to it. Since v0.19 the cursor goes straight to the tapped chart in one frame: the charts in between are passed with the game's own chart-change function, and only the last step goes through the game as a left-knob tick, so you hear one scroll sound and the info panel and preview update once.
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

## GRAVITY WARS differences
- **Song search, chart change, jackets, 10-key, judgement counts:** as on HEAVENLY HAVEN (flat wheel, `.ifs` jackets in `data\graphics\jk\`). GW has four charts (NOV / ADV / EXH / INF or GRV), so there is no MXM.
- **Options:** GW has no option window (FX-L + FX-R) and keeps its options in a settings store, which the panel reads and writes. Available: hi-speed (and SET / BPM × hi-speed), rate style, E-L position, line colours, and draw timing (-8 to +8: the same value GW changes with its own in-song timing buttons). Random / mirror, ARS and sound timing don't exist on GW: their tiles are hidden, and the sound timing slider shows 非対応.
- **During a song:** hi-speed and draw timing, as on HH.

## INFINITE INFECTION differences
- **Works:** song search and jump, chart change (NOV / ADV / EXH / INF), 10-key, `.ifs` jackets, and the track card during a song with CRITICAL / NEAR (EARLY / LATE as counted by the panel) / ERROR / CHAIN / SCORE.
- **Option screen:** during a song, the hi-speed slider (x0.5 to x6.0). It drives the same knob controller as the game's START + knob, in the same steps. II has no line colours, E-L position, random or ARS, so those aren't shown. Custom ms timing: see below.

## BOOTH differences
- **Song names:** BOOTH's `music_db.xml` has no title or artist text (the game shows them as images), only the kana readings and the ascii name. The panel shows the readings in full-width katakana and searches them (kana, romaji) and the ascii name.
- **Jump:** BOOTH's track select has no MoveCursor call to borrow. The panel uses the wheel's own path for "the matched cabinet picked this song": on idle frames it hands the wheel a selection from this cabinet. Songs not on the wheel (locked) are reported as not in the list.
- **Charts:** NOV / ADV / EXH, changed with the game's own chart-step functions.
- **During a song:** CRITICAL / NEAR / ERROR / CHAIN / SCORE. BOOTH's NEAR has no timing, so there is no EARLY / LATE.
- **Option screen:** during a song, the hi-speed slider, as on INFINITE INFECTION. The range is x0.5 to x3.0, the game's normal cap. If the game has raised its cap to x5.0, the slider goes up to x5.0.
- **Jackets:** BOOTH's jacket images are textures named `jk_001_NNNN_D`; where its archives live hasn't been checked. If no `jk_*.ifs` is found, the panel shows placeholders.

## UI styles (v0.17)
MISC → スタイル・テーマ has a **UIスタイル** list. The style changes the panel's shapes, fonts, textures and background; the layout and every button stay where they are.

| Style | Look |
|---|---|
| 自動 (default) | the style of the game version this DLL is for |
| BOOTH | digital wireframe corridor with light beams, chrome tabs and keys, glowing knob-cap buttons |
| II infinite infection | silver honeycomb, purple-framed white panels, slanted pink tabs |
| III GRAVITY WARS | black with gold / orange circuit lines and a centre diamond, cut-corner panels, bar-meter sliders |
| IV HEAVENLY HAVEN | sky blue with rings and holographic arcs, frosted white panels, round sliders |
| V VIVID WAVE | white with pink / cyan stripe bands, charcoal panels, black-outlined pop buttons, hexagon badges |
| EXCEED GEAR | gunmetal with cyan neon tubes, honeycomb-textured panels, hexagon buttons |
| NABLA | the original panel design (v0.16 and earlier) |

**Colours** stay separate: カラーテーマ → **スタイル既定の色** uses the style's own two colours (the default); a preset or CUSTOM 1–3 repaints whichever style is chosen. Saved in the ini as `[panel] style=auto|booth|ii|gw|hh|vw|eg|nabla` and `[theme] active=style|<preset>|customN`. An ini from an older version keeps its theme (e.g. `lime`) and gets the auto style.

The gear icon's centre is now see-through in every style.

## Custom timing (ms) — all versions
The panel can shift the song's timing in milliseconds, per card, saved only on this PC.

- **Where:** Option screen. VIVID WAVE, HH and GW have a **タイミング** dropdown: ゲーム設定 (the game's own timing settings) or カスタム (ms). II and BOOTH have no timing setting of their own, so they get a **カスタムタイミング** ON / OFF switch. The dropdown / switch can only be changed on track select, not during a song.
- **Sliders:** with custom timing on, the two left sliders become 音タイミング (ms) and 描画タイミング (ms), from -100 to +100 ms.
  - 音タイミング moves the judgement against the music. + means you can hit later.
  - 描画タイミング moves where the notes are drawn. + means the notes arrive at the line later.
- **When it applies:** the sound offset is taken at the start of each song and kept until it ends, so a change made mid-song applies from the next song. The draw offset applies at once.
- **Judging is still in frames:** these games judge at 60 fps, so one hit is judged to the nearest 16.7 ms. The ms offset moves the whole frame grid against the audio, so the average lines up to the ms.
- **Per card:** the panel reads the card from the reader (the same call the game uses) and keeps separate values for each card. The header shows `CARD xxxxxx` or `GUEST`. Tap **GUEST** to use the guest values without a card. A new card starts from the guest values.
- **Saved locally only:** `sdvx_legacy_subscreen_timing.ini` next to the DLL, one section per game. The card number is never written: each card is stored as a one-way hash (SHA-256 of the card ID with a fixed prefix, first 16 hex digits). Nothing here is written to the game's own settings, so nothing is sent to the server. With custom timing off, HH and GW use their own timing setting unchanged.
- VIVID WAVE (v0.18): with カスタム (ms) the ms sound offset replaces the game's sound timing in its song clock (0x53f6c0) and the ms draw offset replaces your draw setting; with ゲーム設定 everything is the game's own, unchanged.

## During a song
- Hi-speed and timing can be changed during a song (ms timing: the draw offset applies at once, the sound offset from the next song).
- **Line (laser) colours** can be changed during a song on VIVID WAVE, HEAVENLY HAVEN and GRAVITY WARS (v0.18): the game copies the two colours into its play object when a song starts and draws the lasers from that copy, so the panel writes both the setting and the copy. If the copy doesn't hold the colour the panel expects, only the setting changes (from the next song). II and BOOTH have no line colour setting.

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
| `[panel] style` | `auto` (default), `booth` `ii` `gw` `hh` `vw` `eg` `nabla` |
| `[theme] active` | `style` (the style's own colours, default), `lime` `pink` `cyan` `orange` `purple` `red` `gold` `mono`, or `custom1`..`custom3` |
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
- the track select's left-knob read (chart change from the panel). The in-between charts are stepped with the game's ChangeDifficulty (VW 0x433610, HH 0xa4580, GW 0x9d140, II 0x47150; byte-checked, otherwise one chart per frame as before), the last one is the knob tick. BOOTH takes all its chart steps (0x494b0 / 0x49740) in one frame;
- a call at the top of the option window's handler (sync while FX-L + FX-R is open);
- the two calls that count a NEAR (to split them into EARLY / LATE; the game itself doesn't keep that count).

On HEAVENLY HAVEN the same hooks sit at HH's equivalent call sites (the track select's two knob reads and its MoveCursor call, the option window's knob read, the two NEAR calls, the play scene's update). HH's game functions mostly take their arguments in registers, so the DLL builds small machine-code stubs for those calls. There are no folders, so there is no START hook. GRAVITY WARS uses the same stubs at its own call sites; it has no option window, so that hook isn't there, and options go through the game's settings get/set functions.

v0.16 adds, on the 32-bit builds:
- an import hook on `ac_io_icca_get_uid_felica` (libacio) to see which card is on the reader;
- a detour on the function that turns the audio position into the 60 fps song frame (HH, GW, II), or on BOOTH's song clock (QueryPerformanceCounter call) and note-scroll call, to apply the ms offsets. Both are byte-checked; if one doesn't match, custom timing is turned off and the log says so.

Everything else (scroll sound, info panel, preview) is the game's own code. Details and offsets: project doc `claude/sdvx-legacy-subscreen.md`.

## Changes
- **v0.25:** locked songs and charts are marked on every version, not only BOOTH: a song the player can't select has a dark cover and a lock in the search list and can't be tapped; a single locked chart is dimmed on its badge. The panel asks the game's own check, the one its song wheel uses. On VIVID WAVE and HEAVENLY HAVEN, charts that the wheel shows with a lock are dimmed too but can still be selected.
- **v0.24:** song search on HEAVENLY HAVEN, GRAVITY WARS and II now goes to the game's ALL folder first, so a song that isn't in the open folder can be picked too. The DLL uses the game's own folder menu (you see it open and close for a moment); START is never pressed for you. On GRAVITY WARS and II the hit chart order, which hides songs, is changed to title order when the song needs it. If the game's folder code doesn't match, the jump stays in the open folder as before (see the log). VIVID WAVE is unchanged. BOOTH: songs the current player hasn't unlocked have a dark cover and a lock in the search list and can't be tapped; a single locked chart is dimmed on its badge. A song hidden only by the sort order can be picked (the wheel goes back to showing every song).
- **v0.23.3:** BOOTH: picking a song from the search points to it and doesn't start it.
- **v0.23.2:** BOOTH: jackets are read in small pieces from the `psd_jacketXX.bin` files, which fixes a crash when memory ran out.
- **v0.23.1:** BOOTH style: the ▲▼ buttons under the timing / hi-speed sliders are smaller and sit lower, clear of the slider frames.
- **v0.23 (BOOTH):** Jackets: read from the game's texture packs `data\graphics\psd_jacket00..09.bin` (TXP2: avslz-compressed 2048x2048 B,G,R,A atlases of 324x324 jackets named `jk_001_NNNN_C`, found through the packs' name tables); the last two decoded atlases are kept. Chart tap fix: v0.19 called the game's chart step up to three times in one frame; each call starts the chart-change animation and saves the state to return to, so the second call saved the animation state itself and the wheel never became idle again (no input, panel stopped following the game). Now one call per change, started from the chart next to the tapped one so it still lands on it at once. FPS limiter: measures the screen 5 s after the first frame (boot loading made it read ~73 Hz on a 120 Hz screen).
- **v0.22:** 60 fps limiter (all five versions). These games run one update per screen refresh and expect 60 Hz; on a faster screen menus run too fast and BOOTH–HH can hang between the end of a song and the result screen. The DLL now sits in front of the game's Direct3D Present (through its `Direct3DCreate9(Ex)` import, so it works with spice's d3d9 wrapper or DXVK) and, when it measures a screen faster than ~61.5 Hz, holds the game to 60 updates/s: on 120 / 180 / 240 Hz it presents on every 2nd / 3rd / 4th refresh (smooth, no drift; 119.88 Hz gives 59.94 like a 59.94 Hz screen), otherwise (144, 165 Hz, vsync off) it uses a 60.000 Hz timer. A 60 Hz screen is left alone. `[graphics] fps_limit=auto|on|off` in the ini; the log says what it picked ("fps limiter: ...").
- **v0.21:** Player name: shown whenever the game has loaded a profile this session, even if the card read and the entry screen came in an unexpected order (the last card read is attached to it). VW / HH: the game clears its profile copy between sessions, so the name itself decides carded vs GUEST. EARLY is magenta, LATE cyan. The track card keeps the last song's counts on the result screen (STATUS: RESULT) until track select comes back.
- **v0.20.1:** Fix: dropdown lists only opened while a card was active (v0.20 regression).
- **v0.20:** The header of the オプション tab shows the player's name instead of "CARD xxxxxx": the name is read (read only) from the game's copy of the profile once it has loaded after the card is read, and saved locally next to the card's hash (`name_<hash>` in `sdvx_legacy_subscreen_timing.ini`). GUEST is shown only when nobody carded in; a new session starts when the game's card entry screen runs (CCardEntryScene), so the previous player's name and timings don't carry over to a guest. The GUEST button is gone. Speed anchor: a marker with the anchored value beside the hi-speed bar instead of "ANCHOR n" text. VIVID WAVE style: new colourful vector background; slider values smaller, with a black outline.
- **v0.19:** Tapping a chart on the track card jumps straight to it in one frame on all versions (one scroll sound, one info / preview refresh), instead of one knob tick per chart. If the game's chart function doesn't match, the old one-tick-per-frame stepping is used.
- **v0.18:** Custom ms timing on VIVID WAVE too (dropdown: ゲーム設定 / カスタム (ms)). Line colours can be changed during a song on VIVID WAVE, HEAVENLY HAVEN and GRAVITY WARS.
- **v0.17:** UI styles: BOOTH, II, GRAVITY WARS, HEAVENLY HAVEN, VIVID WAVE, EXCEED GEAR and NABLA (the original look), chosen in MISC (auto = the game version). Theme colours apply on top of any style; new "スタイル既定の色" theme. See-through gear centre. Timing: the draw-offset update now does nothing unless the clock hook is installed.
- **v0.16:** Custom ms timing (sound and draw, -100 to +100 ms) on HEAVENLY HAVEN, GRAVITY WARS, INFINITE INFECTION and BOOTH, saved per card (hashed) in `sdvx_legacy_subscreen_timing.ini`. HH/GW: dropdown between the game's timing and custom; II/BOOTH: ON / OFF switch.
- **v0.15:** In-song hi-speed on INFINITE INFECTION and BOOTH. The panel sets the game's START + knob hi-speed controller.
- **v0.14:** SOUND VOLTEX BOOTH support (`dist\booth\`): search on the kana readings and ascii names, song jump through the wheel's matching-selection path, chart change, judgement counts.
- **v0.13:** II INFINITE INFECTION (KFC-2014102200) support with its own 32-bit DLL (`dist\infinite_infection\`): song search and jump, chart change, judgement counts, `.ifs` jackets; no Option screen on II.
- **v0.12:** GRAVITY WARS (KFC-2016121200) support with its own 32-bit DLL (`dist\gravity_wars\`): song search and jump, chart change (4 charts), Option screen (no random/mirror, ARS or sound timing on GW), in-song hi-speed and draw timing, judgement counts, `.ifs` jackets.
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
- Windows: `build.bat` builds all five DLLs (finds Visual Studio by itself; needs the "Desktop development with C++" workload). Not needed to use the mod: `dist\` already has them.
- Linux (mingw-w64, x86_64 and i686): `sh build.sh`
- `test/harness_gw.cpp` (32-bit, build with `-DSDVX_GW=1`, run under Wine) does the same for GRAVITY WARS, including the settings-store thunks.
- `test/harness_bt.cpp` (32-bit, `-DSDVX_BT=1`) does the same for BOOTH: static tables, the wheel and its message-queue call.
- `test/harness_ii.cpp` (32-bit, `-DSDVX_II=1`) does the same for INFINITE INFECTION, including the MoveCursor stub for the list-in-eax call.
- `test/vw_timing_tests.inc` (VIVID WAVE clock step, draw total, laser colours) runs at the end of `harness.cpp`; `timing_tests.inc` also checks laser colours on HH / GW.
- `ui styles` as the harness arguments (hh, ii, bt) saves screenshots of every style to `Z:\tmp\styles\` (`test/style_shots.inc`).
- All four 32-bit harnesses include `test/timing_tests.inc`: card hashing and the timing file, the clock shift, the draw offset, and BOOTH's clock and scroll.
- `test/harness_hh.cpp` (32-bit, run under Wine) tests the HEAVENLY HAVEN layouts and runs the real call stubs and register thunks against small pieces of fake game code with the same calling conventions.
- `test/harness.cpp` fakes the song wheel and the DB:
  - On Linux (`g++ -Itest/shim test/harness.cpp -licuuc`) it tests the search and the jump logic.
  - Built for Windows and run with `ui`, it opens the panel with demo songs and saves screenshots.
