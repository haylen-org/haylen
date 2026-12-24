// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `273fb6a47893bf0658dc0eda9f2d417279fdde074bb9860cca65cf063e4d2031`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::assets {

// The client of the service `haylen.assets.Assets`, which calls the table of its provider. The loads of assets of every type by their paths relative to the content folder, which share the cache, the delivery of the content and the reloads of development with the loads of scripts and of the engine, so a plugin holds an asset that a script loaded as the same asset.
class AssetsClient final {
  public:
    // How a load in the background ended.
    struct Loaded {
        HaylenHandle asset{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsLoaded toC(const Loaded& value) noexcept {
            HaylenAssetsAssetsLoaded result{};
            result.header.type = HAYLEN_ASSETS_ASSETS_LOADED_TYPE;
            result.header.next = value.next;
            result.asset = value.asset;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Loaded fromC(const HaylenAssetsAssetsLoaded& value) noexcept {
            Loaded result;
            result.asset = value.asset;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.assets.Assets";

    AssetsClient() = default;
    explicit AssetsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsAssetsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle load(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(options), owner, &result, failure.getError());
        failure.check(code, kName, "load");
        return result;
    }

    void preload(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner, HaylenCallback loaded) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->preload(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(options), owner, loaded, failure.getError());
        failure.check(code, kName, "preload");
    }

    [[nodiscard]] HaylenHandle decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const haylen::core::Variant& options, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(options), owner, &result, failure.getError());
        failure.check(code, kName, "decode");
        return result;
    }

    void release(HaylenHandle asset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, asset, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] HaylenInstance getValue(HaylenHandle asset) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValue(self, asset, &result, failure.getError());
        failure.check(code, kName, "getValue");
        return result;
    }

  private:
    const HaylenAssetsAssetsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets
