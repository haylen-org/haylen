#include "gpu/MobilePage.hpp"

#include <emscripten/emscripten.h>

// The page side answers from its media queries, which a worker does not have.
// clang-format off
EM_JS(int, haylen_js_is_handheld, (), {
    return Module.haylenRuntime.page.isHandheld() ? 1 : 0;
});
// clang-format on

namespace haylen::gpu {

bool MobilePage::isShowing() noexcept {
    return haylen_js_is_handheld() != 0;
}

} // namespace haylen::gpu
