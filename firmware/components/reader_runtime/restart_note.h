#pragma once

#include <string>

namespace pico_page::runtime {
/** Remembers, across a sudden restart, which screen was open and where it was last touched. */
void remember_input(int view, int x, int y);
/** After a crash or watchdog restart, appends one line to PicoPage/restarts.txt. Does nothing after a normal start. */
void record_sudden_restart(const std::string& card_root, const std::string& firmware);
}
