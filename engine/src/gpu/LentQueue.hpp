#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"
#include "haylen/gpu/GraphicsQueueProvider.hpp"

namespace haylen::gpu {

// A queue of the engine lent through `haylen.gpu.GraphicsQueue` to a device of a plugin for one call, whose works stay on the queue after it.
class LentQueue final : public GraphicsQueueProvider {
  public:
    explicit LentQueue(core::SerialQueue& lent) noexcept : queue(lent) {}

    // The queue of the engine behind a lent one, or null for no queue. Throws `core::ContractError` for a queue of another implementation, since a device of the engine posts works that only its own queues run.
    [[nodiscard]] static core::SerialQueue* find(GraphicsQueueClient queue);

    void post(HaylenCallback work) override;

  private:
    core::SerialQueue& queue;
    std::atomic<std::uint64_t> posted = 0;
};

} // namespace haylen::gpu
