#pragma once

#include <functional>
#include <utility>
#include <vector>

#include "haylen/content/KeyProvider.hpp"
#include "haylen/content/KeyProviderClient.hpp"

namespace haylen::content {

// A provider of content keys that a plugin of any language gives through `haylen.content.KeyProvider`. It releases the provider of the plugin as it ends.
class ContractKeyProvider final : public KeyProvider {
  public:
    explicit ContractKeyProvider(KeyProviderClient keys) noexcept : client(keys) {}
    ~ContractKeyProvider() override;

    ContractKeyProvider(const ContractKeyProvider&) = delete;
    ContractKeyProvider& operator=(const ContractKeyProvider&) = delete;

    [[nodiscard]] std::vector<KeyId> getKeyIds() const override;
    [[nodiscard]] bool getKey(const KeyId& id, Key& target) const override;
    void requestKey(const KeyId& id, std::function<void(bool)> done) const override;

  private:
    // A request that waits for the answer of the provider, which gives no key once the provider let go of its callback without one.
    class Request final {
      public:
        explicit Request(std::function<void(bool)> callback) noexcept : done(std::move(callback)) {}
        ~Request();

        Request(const Request&) = delete;
        Request& operator=(const Request&) = delete;

        void answer(bool given);

      private:
        std::function<void(bool)> done;
    };

    // Takes each ID that the provider writes into the sink of a listing.
    static void collect(void* user, const void* item);

    KeyProviderClient client;
};

} // namespace haylen::content
