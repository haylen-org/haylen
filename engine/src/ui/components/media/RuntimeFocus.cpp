#include "ui/components/media/RuntimeFocus.hpp"

#include "haylen/platform/EmbeddedRuntime.hpp"

namespace haylen::ui {

RuntimeFocus::RuntimeFocus(const std::shared_ptr<platform::EmbeddedRuntime>& target) : runtime(target) {
    target->setFocused(true);
}

// An app that was destroyed has no input to lose.
RuntimeFocus::~RuntimeFocus() {
    if (const std::shared_ptr<platform::EmbeddedRuntime> target = runtime.lock(); target != nullptr && !target->isDestroyed()) {
        target->setFocused(false);
    }
}

bool RuntimeFocus::isFor(const platform::EmbeddedRuntime& target) const noexcept {
    return runtime.lock().get() == &target;
}

} // namespace haylen::ui
