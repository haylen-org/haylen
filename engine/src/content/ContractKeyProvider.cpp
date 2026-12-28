#include "content/ContractKeyProvider.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Log.hpp"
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

ContractKeyProvider::Request::~Request() {
    platform::BoundaryGuard::run(__func__, [this] { answer(false); });
}

void ContractKeyProvider::Request::answer(bool given) {
    if (done) {
        std::exchange(done, nullptr)(given);
    }
}

// A provider that fails the request gives no key, so the release asks the next one.
void ContractKeyProvider::requestKey(const KeyId& id, std::function<void(bool)> done) const {
    const auto request = std::make_shared<Request>(std::move(done));
    try {
        client.requestKey(std::as_bytes(std::span(id)), core::ContractCallback::make<KeyProviderClient::Answer>([request](const KeyProviderClient::Answer& answer) { request->answer(answer.given); }));
    } catch (const core::ContractError& refusal) {
        core::Log::warning("A provider of content keys could not ask for the key of the content: {}", refusal.what());
        request->answer(false);
    }
}

void ContractKeyProvider::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const KeyProviderClient::KeyId listed = core::ContractStruct::read<KeyProviderClient::KeyId>(item);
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
