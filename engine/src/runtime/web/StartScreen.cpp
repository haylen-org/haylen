#include "runtime/web/StartScreen.hpp"

#include <emscripten/emscripten.h>

// clang-format off
EM_JS(int, haylen_js_show_start_progress, (double received, double total), {
    return Module.haylenRuntime.showStartProgress(received, total) ? 1 : 0;
});
// clang-format on

namespace haylen::platform::web {

bool StartScreen::showProgress(std::uint64_t receivedBytes, std::uint64_t totalBytes) noexcept {
    return haylen_js_show_start_progress(static_cast<double>(receivedBytes), static_cast<double>(totalBytes)) == 1;
}

} // namespace haylen::platform::web
