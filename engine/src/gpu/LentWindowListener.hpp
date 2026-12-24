#pragma once

#include <cstdint>

#include "haylen/gpu/WindowTransactions.hpp"
#include "haylen/gpu/WindowTransactionsListenerProvider.hpp"

namespace haylen::gpu {

// The listener of a device of the engine lent through `haylen.gpu.WindowTransactionsListener` to the transactions of a plugin.
class LentWindowListener final : public WindowTransactionsListenerProvider {
  public:
    explicit LentWindowListener(WindowTransactions::Listener& lent) noexcept : listener(lent) {}

    void released(std::uint32_t id, std::int32_t fence) noexcept override {
        listener.released(id, fence);
    }

    void committed() noexcept override {
        listener.committed();
    }

  private:
    WindowTransactions::Listener& listener;
};

} // namespace haylen::gpu
