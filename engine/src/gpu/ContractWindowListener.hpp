#pragma once

#include <cstdint>

#include "haylen/gpu/WindowTransactions.hpp"
#include "haylen/gpu/WindowTransactionsListenerClient.hpp"

namespace haylen::gpu {

// The listener that a device of a plugin sets on the transactions of the window through `haylen.gpu.WindowTransactionsListener`, which any thread of the platform tells.
class ContractWindowListener final : public WindowTransactions::Listener {
  public:
    explicit ContractWindowListener(WindowTransactionsListenerClient listener) noexcept : client(listener) {}

    void released(std::uint32_t id, int fence) noexcept override {
        client.released(id, fence);
    }

    void committed() noexcept override {
        client.committed();
    }

  private:
    WindowTransactionsListenerClient client;
};

} // namespace haylen::gpu
