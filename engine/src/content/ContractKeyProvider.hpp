#pragma once

#include <functional>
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
    // Takes each ID that the provider writes into the sink of a listing.
    static void collect(void* user, const void* item);

    KeyProviderClient client;
};

} // namespace haylen::content
