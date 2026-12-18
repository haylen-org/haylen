#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"

namespace haylen::port {

// A service of the plugin contract that the runtime of a platform provides for a capability it has, such as `haylen.platform.BackgroundAudio`, with the provider that answers it, which the plugin of the runtime keeps as long as the process lives.
struct Provision {
    std::string_view service;
    HaylenObject object{};
    std::shared_ptr<void> provider;

    // The provision of a provider of the contract, whose client names the service.
    template <typename T> [[nodiscard]] static Provision of(std::shared_ptr<T> value) {
        const HaylenObject object = value->getObject();
        return {.service = decltype(value->getClient())::kName, .object = object, .provider = std::move(value)};
    }
};

} // namespace haylen::port
