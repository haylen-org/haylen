#include "haylen/xr/Extensions.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/xr/ExtensionsClient.hpp"

namespace haylen::xr {

void Extensions::start(core::LifetimesClient lifetimes, std::function<void(HaylenHandle)> leaving) {
    registry.emplace(ExtensionsClient::kName, lifetimes);
    // clang-format off
    registry->setLeaving([this, leaving = std::move(leaving)](HaylenHandle handle) {
        std::erase(order, handle);
        leaving(handle);
    });
    // clang-format on
}

void Extensions::stop() noexcept {
    order.clear();
    registry.reset();
}

HaylenHandle Extensions::add(ExtensionClient extension, HaylenOwner owner) {
    if (!registry) {
        throw std::logic_error("The XR plugin has not started.");
    }

    const HaylenHandle handle = registry->add(extension, owner);
    order.push_back(handle);
    return handle;
}

void Extensions::remove(HaylenHandle extension) {
    if (!registry) {
        throw std::logic_error("The XR plugin has not started.");
    }

    registry->remove(extension);
}

std::vector<Extensions::Entry> Extensions::getOrder() const {
    std::vector<Entry> entries;
    entries.reserve(order.size());
    for (const HaylenHandle handle : order) {
        if (const std::optional<ExtensionClient> client = registry->find(handle)) {
            entries.push_back({.handle = handle, .client = *client});
        }
    }

    return entries;
}

} // namespace haylen::xr
