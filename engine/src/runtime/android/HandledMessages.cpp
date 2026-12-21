#include "runtime/android/HandledMessages.hpp"

namespace haylen::platform::android {

void HandledMessages::markHandled() {
    {
        const std::scoped_lock lock(mutex);
        handled = taken;
    }

    handledChanged.notify_all();
}

void HandledMessages::waitHandled(std::uint64_t sequence) {
    std::unique_lock lock(mutex);
    handledChanged.wait(lock, [this, sequence] { return handled >= sequence; });
}

} // namespace haylen::platform::android
