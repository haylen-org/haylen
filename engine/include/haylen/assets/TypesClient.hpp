// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `3a6eae9e7a9290480fc1dda8842bda550b6fee9f3b530ee9a564e9baf8bcca63`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/assets/TypeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::assets {

// The client of the service `haylen.assets.Types`, which calls the table of its provider. The asset types of the engine, which every load finds by its name or by the extension of its file, whose one registry holds the types of the engine, such as `texture` and `sound`, and the types that plugins add here under names that start with their ids, such as `sofa.hrtfSet`, so the types of plugins load through the delivery of the content, the cache, the dependencies and the reloads of development as the types of the engine do.
class TypesClient final {
  public:
    static constexpr std::string_view kName = "haylen.assets.Types";

    TypesClient() = default;
    explicit TypesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsTypesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(TypeClient type, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, type.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle type) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, type, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenAssetsTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets
