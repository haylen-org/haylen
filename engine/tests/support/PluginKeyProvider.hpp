#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/content/KeyProvider.hpp"
#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/content/KeyProviderProvider.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::test {

// A plugin that gives the keys of a provider to the engine through `haylen.content.KeyProvider`, counting how often the engine lets it go.
class PluginKeyProvider final : public content::KeyProviderProvider {
  public:
    explicit PluginKeyProvider(std::shared_ptr<const content::KeyProvider> given) noexcept : keys(std::move(given)) {}

    void getKeyIds(HaylenSink ids) override {
        for (const content::KeyProvider::KeyId& id : keys->getKeyIds()) {
            const HaylenContentKeyProviderKeyId listed = content::KeyProviderClient::KeyId::toC({.id = std::as_bytes(std::span(id)), .next = nullptr});
            ids.write(ids.user, &listed);
        }
    }

    [[nodiscard]] bool getKey(std::span<const std::byte> id, varn_dataview* target) override {
        content::KeyProvider::Key key{};
        if (!keys->getKey(toKeyId(id), key)) {
            return false;
        }

        const varn::dataview::DataView view = varn::dataview::DataView::share(target);
        const std::span<std::uint8_t> memory(reinterpret_cast<std::uint8_t*>(view.data()), view.size());
        std::ranges::copy(std::span(key).first(std::min(key.size(), memory.size())), memory.begin());
        return true;
    }

    // The answer may come from another thread, which holds the callback of the engine until it calls it once.
    void requestKey(std::span<const std::byte> id, HaylenCallback done) override {
        auto callback = std::make_shared<core::ContractCallback>(done);
        // clang-format off
        keys->requestKey(toKeyId(id), [callback](bool given) {
            const HaylenContentKeyProviderAnswer answer = content::KeyProviderClient::Answer::toC({.given = given, .next = nullptr});
            callback->invoke(answer.header);
        });
        // clang-format on
    }

    void release() noexcept override {
        releases.fetch_add(1);
    }

    [[nodiscard]] int getReleases() const noexcept {
        return releases.load();
    }

  private:
    [[nodiscard]] static content::KeyProvider::KeyId toKeyId(std::span<const std::byte> id) {
        content::KeyProvider::KeyId converted{};
        if (id.size() != converted.size()) {
            throw std::invalid_argument("A key ID holds 32 bytes.");
        }

        std::ranges::transform(id, converted.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
        return converted;
    }

    std::shared_ptr<const content::KeyProvider> keys;
    std::atomic<int> releases{0};
};

} // namespace haylen::test
