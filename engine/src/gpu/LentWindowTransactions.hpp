#pragma once

#include <memory>

#include "gpu/ContractWindowListener.hpp"
#include "haylen/gpu/WindowTransactions.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"
#include "haylen/gpu/WindowTransactionsProvider.hpp"

namespace haylen::gpu {

// The transactions of the window of the platform lent through `haylen.gpu.WindowTransactions` to a device of a plugin, which last as long as the surface that holds them. The listener of the plugin leaves the window with them.
class LentWindowTransactions final : public WindowTransactionsProvider {
  public:
    explicit LentWindowTransactions(WindowTransactions& lent) noexcept : transactions(lent) {}
    ~LentWindowTransactions() override;
    LentWindowTransactions(const LentWindowTransactions&) = delete;
    LentWindowTransactions& operator=(const LentWindowTransactions&) = delete;

    // The transactions of the platform behind lent ones, or null for those of another implementation.
    [[nodiscard]] static WindowTransactions* find(WindowTransactionsClient transactions) noexcept;

    [[nodiscard]] bool isAvailable() override;
    void listen(WindowTransactionsListenerClient value) noexcept override;
    [[nodiscard]] bool isCommitted() noexcept override;
    void present(const WindowTransactionsClient::Frame& frame) override;
    [[nodiscard]] bool preparePlainPresent() override;

  private:
    WindowTransactions& transactions;
    std::unique_ptr<ContractWindowListener> listener;
};

} // namespace haylen::gpu
