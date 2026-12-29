#include "gpu/LentWindowTransactions.hpp"

#include <cstdint>
#include <utility>

#include "haylen/core/ContractEnums.hpp"

namespace haylen::gpu {

LentWindowTransactions::~LentWindowTransactions() {
    if (listener) {
        transactions.listen(nullptr);
    }
}

WindowTransactions* LentWindowTransactions::find(WindowTransactionsClient transactions) noexcept {
    const auto* const lent = dynamic_cast<const LentWindowTransactions*>(WindowTransactionsProvider::findProvider(transactions.getObject()));
    return lent != nullptr ? &lent->transactions : nullptr;
}

bool LentWindowTransactions::isAvailable() {
    return transactions.isAvailable();
}

// The window lets go of the listener that it had before the listener ends.
void LentWindowTransactions::listen(WindowTransactionsListenerClient value) noexcept {
    std::unique_ptr<ContractWindowListener> next = value.isPresent() ? std::make_unique<ContractWindowListener>(value) : nullptr;
    transactions.listen(next.get());
    listener = std::move(next);
}

bool LentWindowTransactions::isCommitted() noexcept {
    return transactions.isCommitted();
}

void LentWindowTransactions::present(const WindowTransactionsClient::Frame& frame) {
    transactions.present({
        .id = frame.id,
        .buffer = reinterpret_cast<void*>(static_cast<std::uintptr_t>(frame.buffer)),
        .fence = frame.hasFence ? frame.fence : -1,
        .turns = frame.turns,
        .width = frame.width,
        .height = frame.height,
        .colorSpace = core::ContractEnums::check(frame.colorSpace, "color space"),
        .opaque = frame.opaque,
    });
}

bool LentWindowTransactions::preparePlainPresent() {
    return transactions.preparePlainPresent();
}

} // namespace haylen::gpu
