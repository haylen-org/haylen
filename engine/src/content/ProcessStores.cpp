#include "content/ProcessStores.hpp"

#include <algorithm>
#include <utility>

#include "content/ContractStoreFiles.hpp"

namespace haylen::content {

ProcessStores& ProcessStores::getShared() {
    static auto* const shared = std::make_unique<ProcessStores>().release();
    return *shared;
}

std::shared_ptr<const ProcessStores::Store> ProcessStores::add(StoreClient store) {
    auto added = std::make_shared<const Store>(store);
    const std::scoped_lock lock(mutex);
    stores.push_back(added);
    return added;
}

// The store leaves outside the lock, so its release never runs under it.
void ProcessStores::remove(const Store& store) {
    std::shared_ptr<const Store> removed;
    {
        const std::scoped_lock lock(mutex);
        const auto found = std::ranges::find_if(stores, [&store](const std::shared_ptr<const Store>& added) { return added.get() == &store; });
        if (found == stores.end()) {
            return;
        }

        removed = std::move(*found);
        stores.erase(found);
    }
}

std::unique_ptr<StoreFiles> ProcessStores::open(std::string_view identifier) const {
    std::shared_ptr<const Store> store;
    {
        const std::scoped_lock lock(mutex);
        if (stores.empty()) {
            return nullptr;
        }

        store = stores.back();
    }

    return ContractStoreFiles::open(store->getClient(), identifier);
}

} // namespace haylen::content
