#include "content/ContractKeyProvider.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::content {

ContractKeyProvider::~ContractKeyProvider() {
    client.release();
}

std::vector<KeyProvider::KeyId> ContractKeyProvider::getKeyIds() const {
    std::vector<KeyId> ids;
    client.getKeyIds(HaylenSink{.write = &ContractKeyProvider::collect, .user = &ids});
    return ids;
}

// The view lends the memory of the target for the one call, so the provider writes the key straight into it.
bool ContractKeyProvider::getKey(const KeyId& id, Key& target) const {
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(target.data(), target.size(), {});
    return client.getKey(std::as_bytes(std::span(id)), view.handle());
}

void ContractKeyProvider::requestKey(const KeyId& id, std::function<void(bool)> done) const {
    // clang-format off
    client.requestKey(std::as_bytes(std::span(id)), core::ContractCallback::make<KeyProviderClient::Answer>([done = std::move(done)](const KeyProviderClient::Answer& answer) {
        done(answer.given);
    }));
    // clang-format on
}

void ContractKeyProvider::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const KeyProviderClient::KeyId listed = KeyProviderClient::KeyId::fromC(*static_cast<const HaylenContentKeyProviderKeyId*>(item));
        KeyId id{};
        if (listed.id.size() != id.size()) {
            throw std::invalid_argument(std::format("A provider of content keys of a plugin listed a key ID of {} bytes, and a key ID holds {}.", listed.id.size(), id.size()));
        }

        std::ranges::transform(listed.id, id.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
        static_cast<std::vector<KeyId>*>(user)->push_back(id);
    });
    // clang-format on
}

} // namespace haylen::content
