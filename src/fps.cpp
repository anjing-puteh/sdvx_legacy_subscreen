// 60 fps limiter: see fps.h.
//
// How it hooks: the game module's Direct3DCreate9(Ex) import is redirected (chaining whatever
// spice put there); on the IDirect3D9 that comes back, CreateDevice(Ex) is redirected; on the
// device, Present (and PresentEx, and the implicit swap chain's Present) are redirected. All
// of them are vtable slots of whatever object the game gets, so this works the same through
// spice's d3d9 wrapper, DXVK or plain d3d9.
//
// How it paces:
//  - First it measures how fast the game presents on its own (median of 120 frame times).
//    About 60 or less: the limiter stays out of the way (a 60 Hz screen behaves as before).
//  - Refresh close to a whole multiple of 60 (120, 180, 240 Hz): present on every Nth refresh,
//    timed from the moment the previous Present returned (= a refresh). The game then runs at
//    refresh / N (e.g. 119.88 / 2 = 59.94), exactly like on a 60 Hz screen, with no drift.
//  - Anything else (144, 165 Hz, or vsync off): a 60.000 Hz timer.
#include "fps.h"
#include <d3d9.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>
#include "log.h"

namespace fps {

// ---------------------------------------------------------------------------
// Limiter core
// ---------------------------------------------------------------------------
static Mode g_mode = Mode::Auto;
static std::atomic<int> g_state{0};
static int g_n = 1;
static double g_hz = 0;
static int64_t g_freq = 0;
static int64_t g_period = 0;    // ticks between presents (timer mode) or N refreshes (lock mode)
static int64_t g_refresh = 0;   // one refresh in ticks (lock mode)
static int64_t g_next = 0;      // timer mode: when the next present may go
static int64_t g_last_ret = 0;  // when the last Present returned
// lock mode: our best idea of when the refresh we last presented on happened. A Present returns
// at that refresh or a little after it (thread wake-up), never before, so the earliest
// consistent value is kept, which stops the late wake-ups from pushing the timing later.
static int64_t g_anchor = 0;
static std::vector<int64_t> g_samples;
static HANDLE g_timer = nullptr;
static bool g_logged = false;
static int g_idle_rounds = 0;
static int64_t g_check_t0 = 0;  // lock mode: start of the check that presents really wait for refreshes
static int g_check_n = 0;
static bool g_checked = false;
static int64_t g_first = 0;     // first Present seen: boot / loading frames right after it are irregular
int64_t g_settle_ticks = -1;    // how long to wait before measuring (-1 = 5 s; tests use 0)

static int64_t now_ticks() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

static void init_clock() {
    if (g_freq) return;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!g_timer) {  // older Windows: a 1 ms system timer for Sleep
        timeBeginPeriod(1);
    }
}

// Wait until the QPC time `until`: sleep most of it, spin the last ~1 ms.
static void wait_until(int64_t until) {
    for (;;) {
        int64_t left = until - now_ticks();
        if (left <= 0) return;
        double ms = left * 1000.0 / g_freq;
        if (ms > 2.0) {
            if (g_timer) {
                LARGE_INTEGER due;
                due.QuadPart = -(LONGLONG)((ms - 1.0) * 10000.0);  // 100 ns units, relative
                if (SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE)) {
                    WaitForSingleObject(g_timer, 100);
                    continue;
                }
            }
            Sleep((DWORD)(ms - 1.5));
        } else if (ms > 0.3) {
            Sleep(0);
        } else {
            YieldProcessor();
        }
    }
}

void reset(Mode mode) {
    g_mode = mode;
    g_state = 0;
    g_n = 1;
    g_hz = 0;
    g_period = g_refresh = g_next = g_last_ret = g_anchor = 0;
    g_samples.clear();
    g_logged = false;
    g_idle_rounds = 0;
    g_check_t0 = 0;
    g_check_n = 0;
    g_checked = false;
    g_first = 0;
    init_clock();
}

int state() { return g_state.load(); }
int lock_n() { return g_n; }
double measured_hz() { return g_hz; }

static void choose(int64_t median) {
    g_hz = median > 0 ? (double)g_freq / median : 1000.0;
    bool fast = g_hz > 61.5;
    if (g_mode == Mode::Off || (g_mode == Mode::Auto && !fast)) {
        g_state = 1;
        return;
    }
    int n = (int)std::lround(g_hz / 60.0);
    if (n >= 2 && g_hz < 250.0 && std::fabs(g_hz - n * 60.0) <= n * 60.0 * 0.02) {
        g_n = n;
        g_refresh = median;
        g_period = median * n;
        g_state = 3;
    } else {
        g_n = 1;
        g_period = g_freq / 60;  // 60.000 Hz
        g_next = 0;
        g_state = 2;
    }
}

void before_present() {
    switch (g_state.load()) {
        case 2: {  // timer
            int64_t t = now_ticks();
            if (!g_next || t - g_next > g_period * 4) g_next = t;  // start / after a long stall
            if (t < g_next) wait_until(g_next);
            int64_t base = std::max(g_next, now_ticks() - g_period);  // no catching up in bursts
            g_next = base + g_period;
            break;
        }
        case 3: {  // every Nth refresh: wait until half a refresh before it, Present then waits for it
            if (g_anchor) {
                int64_t until = g_anchor + g_period - g_refresh / 2;
                if (until - now_ticks() < g_period) wait_until(until);
            }
            break;
        }
        default:
            break;
    }
}

void after_present() {
    int64_t t = now_ticks();
    int st = g_state.load();
    if (!g_first) g_first = t;
    bool settled = t - g_first >= (g_settle_ticks < 0 ? g_freq * 5 : g_settle_ticks);
    if ((st == 0 || st == 1) && settled) {  // measure (again every ~2 s while idle, the screen may change)
        if (g_last_ret) g_samples.push_back(t - g_last_ret);
        if (g_samples.size() >= 120) {
            std::vector<int64_t> s = g_samples;
            std::nth_element(s.begin(), s.begin() + s.size() / 2, s.end());
            int64_t med = s[s.size() / 2];
            g_samples.clear();
            int before = st;
            choose(med);
            if (g_state.load() != before || !g_logged) {
                g_logged = false;  // log_state() reports it
            }
            if (g_state.load() == 1) g_idle_rounds++;
        }
    }
    if (g_state.load() == 3 && !g_checked) {
        // If Present doesn't actually wait for the refresh (vsync off, a game that just happened
        // to run near 120 fps), presenting 1.5 refreshes apart would run too fast: check the
        // real rate over the first 2 s and fall back to the timer if it's off.
        if (!g_check_t0) g_check_t0 = t;
        else if (++g_check_n >= 120) {
            double rate = (double)g_check_n * g_freq / (t - g_check_t0), want = g_hz / g_n;
            g_checked = true;
            if (std::fabs(rate - want) > want * 0.03) {
                g_period = g_freq / 60;
                g_next = 0;
                g_n = 1;
                g_state = 2;
                g_logged = false;
                logf("fps limiter: presents don't follow the refresh (%.2f/s); using the 60.000 Hz timer", rate);
            }
        }
    }
    if (g_state.load() == 3) {
        int64_t predicted = g_anchor + g_period;
        if (g_anchor && t - predicted > -g_refresh / 2 && t - predicted < g_refresh / 2)
            g_anchor = std::min(t, predicted + g_refresh / 64);  // on time: follow the grid
        else
            g_anchor = t;  // first frame, a missed refresh or a stall: start again from here
    }
    g_last_ret = t;
}

// ---------------------------------------------------------------------------
// Direct3D hooks
// ---------------------------------------------------------------------------
using Create9Fn = IDirect3D9*(WINAPI*)(UINT);
using Create9ExFn = HRESULT(WINAPI*)(UINT, IDirect3D9Ex**);
using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
                                                   D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
using CreateDeviceExFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9Ex*, UINT, D3DDEVTYPE, HWND, DWORD,
                                                     D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*,
                                                     IDirect3DDevice9Ex**);
using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using PresentExFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9Ex*, const RECT*, const RECT*, HWND,
                                                const RGNDATA*, DWORD);
using GetSwapChainFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, IDirect3DSwapChain9**);
using ScPresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND,
                                                const RGNDATA*, DWORD);

static Create9Fn o_create9 = nullptr;
static Create9ExFn o_create9ex = nullptr;
static CreateDeviceFn o_create_device = nullptr;
static CreateDeviceExFn o_create_device_ex = nullptr;
static PresentFn o_present = nullptr;
static PresentExFn o_present_ex = nullptr;
static ScPresentFn o_sc_present = nullptr;
static std::atomic<bool> g_hooked{false};
static std::atomic<int> g_devices{0};
// Which Present the game uses: the first one seen paces, so a frame is never paced twice.
enum Src { SRC_NONE, SRC_DEVICE, SRC_DEVICE_EX, SRC_SWAPCHAIN };
static std::atomic<int> g_src{SRC_NONE};
static thread_local int t_depth = 0;  // a wrapper's Present calling another hooked Present

static bool patch_slot(void* obj, int slot, void* hook, void** orig) {
    void** vt = *(void***)obj;
    if (vt[slot] == hook) return true;  // same class, already done
    DWORD old;
    if (!VirtualProtect(&vt[slot], sizeof(void*), PAGE_READWRITE, &old)) return false;
    if (!*orig) *orig = vt[slot];
    vt[slot] = hook;
    VirtualProtect(&vt[slot], sizeof(void*), old, &old);
    return true;
}

static bool paces(int src) {
    if (t_depth > 0) return false;
    int expected = SRC_NONE;
    if (g_src.compare_exchange_strong(expected, src)) return true;
    return expected == src;
}

static HRESULT STDMETHODCALLTYPE hk_present(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND w,
                                            const RGNDATA* r) {
    bool p = paces(SRC_DEVICE);
    if (p) before_present();
    t_depth++;
    HRESULT hr = o_present(d, a, b, w, r);
    t_depth--;
    if (p) after_present();
    return hr;
}

static HRESULT STDMETHODCALLTYPE hk_present_ex(IDirect3DDevice9Ex* d, const RECT* a, const RECT* b, HWND w,
                                               const RGNDATA* r, DWORD f) {
    bool p = paces(SRC_DEVICE_EX);
    if (p) before_present();
    t_depth++;
    HRESULT hr = o_present_ex(d, a, b, w, r, f);
    t_depth--;
    if (p) after_present();
    return hr;
}

static HRESULT STDMETHODCALLTYPE hk_sc_present(IDirect3DSwapChain9* s, const RECT* a, const RECT* b, HWND w,
                                               const RGNDATA* r, DWORD f) {
    bool p = paces(SRC_SWAPCHAIN);
    if (p) before_present();
    t_depth++;
    HRESULT hr = o_sc_present(s, a, b, w, r, f);
    t_depth--;
    if (p) after_present();
    return hr;
}

static void hook_device(IDirect3DDevice9* dev) {
    if (!dev) return;
    patch_slot(dev, 17, (void*)&hk_present, (void**)&o_present);  // IDirect3DDevice9::Present
    IDirect3DSwapChain9* sc = nullptr;
    auto get_sc = (GetSwapChainFn)(*(void***)dev)[14];  // GetSwapChain
    if (SUCCEEDED(get_sc(dev, 0, &sc)) && sc) {
        patch_slot(sc, 3, (void*)&hk_sc_present, (void**)&o_sc_present);  // IDirect3DSwapChain9::Present
        sc->Release();
    }
    g_devices++;
}

static HRESULT STDMETHODCALLTYPE hk_create_device(IDirect3D9* d3d, UINT ad, D3DDEVTYPE type, HWND w, DWORD fl,
                                                  D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** out) {
    HRESULT hr = o_create_device(d3d, ad, type, w, fl, pp, out);
    if (SUCCEEDED(hr) && out) hook_device(*out);
    return hr;
}

static HRESULT STDMETHODCALLTYPE hk_create_device_ex(IDirect3D9Ex* d3d, UINT ad, D3DDEVTYPE type, HWND w,
                                                     DWORD fl, D3DPRESENT_PARAMETERS* pp, D3DDISPLAYMODEEX* m,
                                                     IDirect3DDevice9Ex** out) {
    HRESULT hr = o_create_device_ex(d3d, ad, type, w, fl, pp, m, out);
    if (SUCCEEDED(hr) && out && *out) {
        hook_device(*out);
        patch_slot(*out, 121, (void*)&hk_present_ex, (void**)&o_present_ex);  // IDirect3DDevice9Ex::PresentEx
    }
    return hr;
}

static IDirect3D9* WINAPI hk_create9(UINT sdk) {
    IDirect3D9* d = o_create9(sdk);
    if (d) patch_slot(d, 16, (void*)&hk_create_device, (void**)&o_create_device);  // CreateDevice
    return d;
}

static HRESULT WINAPI hk_create9ex(UINT sdk, IDirect3D9Ex** out) {
    HRESULT hr = o_create9ex(sdk, out);
    if (SUCCEEDED(hr) && out && *out) {
        patch_slot(*out, 16, (void*)&hk_create_device, (void**)&o_create_device);
        patch_slot(*out, 20, (void*)&hk_create_device_ex, (void**)&o_create_device_ex);  // CreateDeviceEx
    }
    return hr;
}

static void* iat_hook(HMODULE mod, const char* dll, const char* fn, void* hook) {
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
            if ((void*)slots->u1.Function == hook) return nullptr;  // already hooked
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

bool hook_module(HMODULE game, Mode mode) {
    if (!game || g_hooked.load()) return g_hooked.load();
    reset(mode);
    if (mode == Mode::Off) return false;
    void* p = iat_hook(game, "d3d9.dll", "Direct3DCreate9", (void*)&hk_create9);
    if (p) o_create9 = (Create9Fn)p;
    void* q = iat_hook(game, "d3d9.dll", "Direct3DCreate9Ex", (void*)&hk_create9ex);
    if (q) o_create9ex = (Create9ExFn)q;
    g_hooked = p || q;
    return g_hooked.load();
}

bool hooked() { return g_hooked.load(); }

void log_state() {
    if (g_mode == Mode::Off) {
        if (!g_logged) logf("fps limiter: off (ini)");
        g_logged = true;
        return;
    }
    if (g_logged) return;
    int st = g_state.load();
    if (!g_hooked.load()) {
        logf("fps limiter: d3d9 import not found, not active");
    } else if (!g_devices.load()) {
        return;  // no device yet: report later
    } else if (st == 0) {
        return;  // still measuring
    } else if (st == 1) {
        if (g_idle_rounds > 1) return;  // already said so
        logf("fps limiter: screen ~%.2f Hz, not needed", g_hz);
    } else if (st == 2) {
        logf("fps limiter: screen ~%.2f Hz -> 60.000 Hz timer", g_hz);
    } else {
        logf("fps limiter: screen ~%.2f Hz -> every %d refreshes (%.2f updates/s)", g_hz, g_n, g_hz / g_n);
    }
    g_logged = true;
}

}  // namespace fps
