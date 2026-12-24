#pragma once

#include <optional>
#include <string>

#include "NativeDemoScreen.hpp"
#include "NativeDemoStore.hpp"

namespace native_demo_plugin {

// What the desktop half of the plugin keeps from one app of the process to the next: the fake store and the fake account, the screen that shows, which stays over an app that restarts under it, and the error that stopped the last app, as JSON. The process part of the plugin holds it, and the engine part of each app reaches it on the frame thread.
struct NativeDemoMemory {
    NativeDemoStore store;
    NativeDemoScreen screen;
    std::optional<std::string> lastError;
};

} // namespace native_demo_plugin
