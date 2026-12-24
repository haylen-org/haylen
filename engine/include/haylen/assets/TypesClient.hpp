// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `533ccc713bcb77fbaac33d513dc73dc5401972a3602482ca2ea6a5a72873fc37`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/assets/ConverterClient.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::assets {

// The client of the service `haylen.assets.Types`, which calls the table of its provider. The asset types of the engine, which every load finds by its name or by the extension of its file, whose one registry holds the types of the engine, such as `texture` and `sound`, and the types that plugins add here under names that start with their ids, such as `audio-sofa.hrtfSet`, so the types of plugins load through the delivery of the content, the cache, the dependencies and the reloads of development as the types of the engine do.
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

    [[nodiscard]] HaylenHandle replace(TypeClient type, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, type.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "replace");
        return result;
    }

    [[nodiscard]] HaylenHandle addExtensions(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addExtensions(self, haylen::core::ContractValues::toC(type), extensions.data(), extensions.size(), owner, &result, failure.getError());
        failure.check(code, kName, "addExtensions");
        return result;
    }

    [[nodiscard]] HaylenHandle addConverter(std::string_view type, std::span<const HaylenString> extensions, ConverterClient converter, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addConverter(self, haylen::core::ContractValues::toC(type), extensions.data(), extensions.size(), converter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addConverter");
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
