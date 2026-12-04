// Minimal SpiceAPI client (TCP, optional RC4 password) used for the tenkey.
#pragma once
#include <string>

namespace spiceapi {

void start(const std::string& host, int port, const std::string& password, int keypad_unit);
void key_down(char key);  // '0'-'9', 'A' (00), 'D' (decimal)
void key_up();
bool enabled();
bool connected();
void reconnect();  // drop and reconnect now (Options screen button)

} // namespace spiceapi
