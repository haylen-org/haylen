#include "platform/android/AndroidHandledMessages.hpp"

namespace haylen::platform {

void AndroidHandledMessages::markHandled() {
    {
        const std::scoped_lock lock(mutex);
        handled = taken;
    }

    handledChanged.notify_all();
}

void AndroidHandledMessages::waitHandled(std::uint64_t sequence) {
    std::unique_lock lock(mutex);
    handledChanged.wait(lock, [this, sequence] { return handled >= sequence; });
}

} // namespace haylen::platform
