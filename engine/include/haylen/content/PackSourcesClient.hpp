// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `d0b28dabb1f7a24c2c2912adced4f189f5b6e004161b817cf7e14c0554b4dc07`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/content/PackSourceClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The client of the service `haylen.content.PackSources`, which calls the table of its provider. The sources of packs that plugins add, which the content manager asks in turn for a pack that the device lacks before it downloads from the content server, so the native plugin of a store delivers its packs without the code that loads an asset knowing where it comes from.
class PackSourcesClient final {
  public:
    static constexpr std::string_view kName = "haylen.content.PackSources";

    PackSourcesClient() = default;
    explicit PackSourcesClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentPackSourcesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(PackSourceClient source, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, source.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle source) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, source, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenContentPackSourcesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
