#pragma once
// 60 fps limiter for BOOTH .. VIVID WAVE. These games run one game update per screen refresh
// and assume 60 of them per second; on a faster monitor everything frame-based runs too fast
// and some versions hang between the end of a song and the result screen. The limiter sits in
// front of the game's Direct3D Present and holds it to 60 updates per second.
#include <windows.h>
#include <cstdint>

namespace fps {

enum class Mode { Auto, On, Off };

// Hook the game module's Direct3DCreate9 / Direct3DCreate9Ex imports (safe from DllMain:
// only memory writes). Returns false if the imports aren't there.
bool hook_module(HMODULE game, Mode mode);
bool hooked();
// Log what happened so far (from a normal thread; DllMain can't log).
void log_state();

// --- limiter core (also used by the tests) ---
// Call right before / right after the game's Present.
void before_present();
void after_present();
// What the limiter is doing: 0 measuring, 1 idle (60 Hz screen), 2 timer 60.000 Hz,
// 3 locked to every Nth refresh.
int state();
int lock_n();
double measured_hz();  // the screen's refresh as measured from Present (0 until known)
void reset(Mode mode);  // tests

}  // namespace fps
