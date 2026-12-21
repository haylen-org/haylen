#include "content/ProcessKeyProviders.hpp"

#include <algorithm>
#include <utility>

#include "haylen/content/CompositeKeyProvider.hpp"

namespace haylen::content {

const std::shared_ptr<ProcessKeyProviders>& ProcessKeyProviders::getShared() {
    static const auto* shared = new std::shared_ptr<ProcessKeyProviders>(std::make_shared<ProcessKeyProviders>());
    return *shared;
}

void ProcessKeyProviders::add(std::shared_ptr<const KeyProvider> provider) {
    const std::scoped_lock lock(mutex);
    providers.push_back(std::move(provider));
}

// The provider leaves outside the lock, so its release never runs under it.
void ProcessKeyProviders::remove(const KeyProvider& provider) {
    std::shared_ptr<const KeyProvider> removed;
    {
        const std::scoped_lock lock(mutex);
        const auto found = std::ranges::find_if(providers, [&provider](const std::shared_ptr<const KeyProvider>& added) { return added.get() == &provider; });
        if (found == providers.end()) {
            return;
        }

        removed = std::move(*found);
        providers.erase(found);
    }
}

std::shared_ptr<const CompositeKeyProvider> ProcessKeyProviders::getCurrent() const {
    const std::scoped_lock lock(mutex);
    return std::make_shared<const CompositeKeyProvider>(providers);
}

std::vector<KeyProvider::KeyId> ProcessKeyProviders::getKeyIds() const {
    return getCurrent()->getKeyIds();
}

bool ProcessKeyProviders::getKey(const KeyId& id, Key& target) const {
    return getCurrent()->getKey(id, target);
}

void ProcessKeyProviders::requestKey(const KeyId& id, std::function<void(bool)> done) const {
    getCurrent()->requestKey(id, std::move(done));
}

} // namespace haylen::content
