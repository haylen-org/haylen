#include "runtime/windows/AccessibilityHosts.hpp"

#include <algorithm>

namespace haylen::platform::windows {

void AccessibilityHosts::add(std::uint64_t view, HWND window) {
    const std::scoped_lock lock(mutex);
    windows[view] = window;
}

void AccessibilityHosts::remove(std::uint64_t view) {
    const std::scoped_lock lock(mutex);
    windows.erase(view);
}

HWND AccessibilityHosts::find(std::uint64_t view) const {
    const std::scoped_lock lock(mutex);
    const auto found = windows.find(view);
    return found != windows.end() ? found->second : nullptr;
}

std::uint64_t AccessibilityHosts::findView(HWND window) const {
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find(windows, window, &std::unordered_map<std::uint64_t, HWND>::value_type::second);
    return found != windows.end() ? found->first : 0;
}

} // namespace haylen::platform::windows
