#include "haylen/ui/Screen.hpp"

#include <algorithm>

namespace haylen::ui {

void Screen::appear(core::Engine&) {}

void Screen::appeared(core::Engine&) {}

void Screen::disappear(core::Engine&) {}

void Screen::disappeared(core::Engine&) {}

void Screen::update(core::Engine&, float) {}

void Screen::render(core::Engine&) {}

bool Screen::back(core::Engine&) {
    return false;
}

void Screen::remove(core::Engine&) {}

void Screen::placed(core::Engine&) {}

} // namespace haylen::ui
