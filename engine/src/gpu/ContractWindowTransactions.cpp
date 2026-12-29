#include "gpu/ContractWindowTransactions.hpp"

#include <cstdint>
#include <utility>

namespace haylen::gpu {

ContractWindowTransactions::~ContractWindowTransactions() {
    if (listener) {
        client.listen({});
    }
}

bool ContractWindowTransactions::isAvailable() const {
    return client.isAvailable();
}

// The window lets go of the listener that it had before the listener ends.
void ContractWindowTransactions::listen(Listener* value) noexcept {
    std::unique_ptr<LentWindowListener> next = value != nullptr ? std::make_unique<LentWindowListener>(*value) : nullptr;
    client.listen(next ? next->getClient() : WindowTransactionsListenerClient());
    listener = std::move(next);
}

bool ContractWindowTransactions::isCommitted() const noexcept {
    return client.isCommitted();
}

void ContractWindowTransactions::present(const Frame& frame) {
    client.present({
        .id = frame.id,
        .buffer = reinterpret_cast<std::uintptr_t>(frame.buffer),
        .hasFence = frame.fence != -1,
        .fence = frame.fence,
        .turns = frame.turns,
        .width = frame.width,
        .height = frame.height,
        .colorSpace = frame.colorSpace,
        .opaque = frame.opaque,
    });
}

bool ContractWindowTransactions::preparePlainPresent() {
    return client.preparePlainPresent();
}

} // namespace haylen::gpu
