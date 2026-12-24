#include "haylen/ui/layout/LayoutEnvironment.hpp"

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

LayoutEnvironment LayoutEnvironment::read(const Context& context) noexcept {
    const Backend& backend = context.getBackend();
    return {.display = backend.getDisplayRect(), .safe = backend.getSafeRect(), .density = backend.getDensity(), .revision = context.getLayoutRevision()};
}

} // namespace haylen::ui
