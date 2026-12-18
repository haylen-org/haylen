#include "haylen/ui/paint/WindowPaint.hpp"

#include <algorithm>

namespace haylen::ui {

void WindowPaint::beginFrame() noexcept {
    std::erase_if(windows, [](const Window& window) { return window.commands.empty(); });
    for (Window& window : windows) {
        window.commands.clear();
    }
}

void WindowPaint::record(const void* window, const Command& command) {
    auto found = std::ranges::find(windows, window, &Window::key);
    if (found == windows.end()) {
        found = windows.insert(windows.end(), Window{.key = window, .commands = {}});
    }

    found->commands.push_back(command);
}

std::span<const WindowPaint::Command> WindowPaint::find(const void* window) const noexcept {
    const auto found = std::ranges::find(windows, window, &Window::key);
    return found == windows.end() ? std::span<const Command>{} : std::span<const Command>(found->commands);
}

} // namespace haylen::ui
