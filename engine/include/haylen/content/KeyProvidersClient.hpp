// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `e1f18885b776b3af42c321af7bcec1c6daaa5a63789f309f00573e2fa23558e3`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The client of the service `haylen.content.KeyProviders`, which calls the table of its provider. The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release.
class KeyProvidersClient final {
  public:
    static constexpr std::string_view kName = "haylen.content.KeyProviders";

    KeyProvidersClient() = default;
    explicit KeyProvidersClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentKeyProvidersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(KeyProviderClient provider, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, provider.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle provider) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, provider, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenContentKeyProvidersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
