#pragma once

#include <memory>

#include "gpu/LentWindowListener.hpp"
#include "haylen/gpu/WindowTransactions.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"

namespace haylen::gpu {

// The transactions of a window that a plugin of any language gives a device of the engine through `haylen.gpu.WindowTransactions`, which last as long as the surface that holds them. The listener of the device leaves the window with them.
class ContractWindowTransactions final : public WindowTransactions {
  public:
    explicit ContractWindowTransactions(WindowTransactionsClient transactions) noexcept : client(transactions) {}
    ~ContractWindowTransactions() override;
    ContractWindowTransactions(const ContractWindowTransactions&) = delete;
    ContractWindowTransactions& operator=(const ContractWindowTransactions&) = delete;

    // Whether it reaches the same object of the plugin.
    [[nodiscard]] bool wraps(WindowTransactionsClient transactions) const noexcept {
        return client.getObject().self == transactions.getObject().self;
    }

    [[nodiscard]] bool isAvailable() const override;
    void listen(Listener* value) noexcept override;
    [[nodiscard]] bool isCommitted() const noexcept override;
    void present(const Frame& frame) override;
    [[nodiscard]] bool preparePlainPresent() override;

  private:
    WindowTransactionsClient client;
    std::unique_ptr<LentWindowListener> listener;
};

} // namespace haylen::gpu
