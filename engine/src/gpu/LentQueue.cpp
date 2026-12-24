#include "gpu/LentQueue.hpp"

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::gpu {

core::SerialQueue* LentQueue::find(GraphicsQueueClient queue) {
    if (!queue.isPresent()) {
        return nullptr;
    }

    const auto* const lent = dynamic_cast<const LentQueue*>(GraphicsQueueProvider::findProvider(queue.getObject()));
    if (lent == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A GPU device of the engine compiles and writes files on the queues of the engine alone. Hand it the queue that the call received.");
    }

    return &lent->queue;
}

// The work holds the callback, so the callback is released on the worker right after it ran.
void LentQueue::post(HaylenCallback work) {
    const std::uint64_t order = ++posted;
    // clang-format off
    static_cast<void>(queue.post([callback = core::ContractCallback(work), order] {
        const HaylenGpuGraphicsQueueRun arguments = GraphicsQueueClient::Run::toC({.order = order});
        callback.invoke(arguments.header);
    }));
    // clang-format on
}

} // namespace haylen::gpu
