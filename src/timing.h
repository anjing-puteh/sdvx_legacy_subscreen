#pragma once
// Local, per-card ms timing offsets (all versions). Kept in sdvx_legacy_subscreen_timing.ini next to the DLL, one section per game
// version; cards are stored only as a salted SHA-256 hash of their ID. Nothing here is
// written to the game's profile.
#include <cstddef>
#include <cstdint>
#include <string>

namespace timing {

struct Values {
    bool custom = false;  // use the ms offsets below (else the game's own timing)
    int audio_ms = 0;     // + = hits are judged later (the music is heard later)
    int draw_ms = 0;      // + = notes reach the line later
};
static const int kMinMs = -100, kMaxMs = 100;

// section: the game version's key (e.g. "heavenly_haven"). path: file (default: next to the DLL).
void init(const char* section, const std::wstring& path = L"");
bool ready();

// A card was read (game thread): switch to its saved values (or the guest values for a new card).
// name_before: the game's profile name at that moment, so a stale one isn't taken for this card.
void on_card(const uint8_t* uid, size_t n, const char* name_before = nullptr);
void use_guest();
bool card_active();
// UI thread, every tick. entry: the card entry screen ran since the last call (a new session
// starts there: guest unless a card was read just before). name: the game's profile name now.
// live_name: the game clears its profile copy between sessions (VW / HH), so an empty name
// means nobody is carded in.
void poll(bool entry, const char* name, bool live_name = false);
// The player's name (saved with the card's hash once the game has loaded the profile),
// "PLAYER" for a card whose name isn't known yet, "GUEST" without a card.
std::wstring label();

Values get();
void set(const Values& v);  // clamps and saves for the active card (or guest)
uint32_t revision();        // changes whenever the active values or card change

void test_clock(unsigned long long (*now)());  // tests only (nullptr = real clock)

std::string hash_uid(const uint8_t* uid, size_t n);  // 16 hex chars

} // namespace timing
