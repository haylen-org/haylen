// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `dba64e42ebfeba2d93bb0b6ada87047994931eb4a8b90f60e75f42d7ba34f755`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The client of the interface `haylen.assets.Asset`, which calls the table of its provider. One asset that a type of a plugin decoded from a file. The manager finalizes it once on the frame thread before any load hands it out, keeps it in the cache while something holds it and lets it go once with `release`, on whatever thread its last holder lets go, and no call reaches it after that.
class AssetClient final {
  public:
    // An asset that the asset needs before it is finalized, such as an image that its file names.
    struct Dependency {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSET_DEPENDENCY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Asset.Dependency";

        std::string_view type{};
        std::string_view path{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetDependency toC(const Dependency& value) noexcept {
            HaylenAssetsAssetDependency result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.path = haylen::core::ContractValues::toC(value.path);
            return result;
        }
        [[nodiscard]] static Dependency fromC(const HaylenAssetsAssetDependency& value) noexcept {
            Dependency result;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.next = value.header.next;
            return result;
        }
    };

    // What one load of an asset asks for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSET_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Asset.Request";

        std::string_view path{};
        haylen::core::Variant options{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetRequest toC(const Request& value) {
            HaylenAssetsAssetRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.options = haylen::core::ContractValues::toC(value.options);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenAssetsAssetRequest& value) {
            Request result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.options = haylen::core::ContractValues::fromC(value.options);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.assets.Asset";

    AssetClient() = default;
    explicit AssetClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsAssetTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getValue == nullptr) {
            return "the function \"getValue\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void listDependencies(HaylenSink dependencies) const {
        if (table->listDependencies == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listDependencies(self, dependencies, failure.getError());
        failure.check(code, kName, "listDependencies");
    }

    void finalize() const {
        if (table->finalize == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->finalize(self, failure.getError());
        failure.check(code, kName, "finalize");
    }

    void reload(haylen::io::PackageReaderClient file, const AssetClient::Request& request) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file.getObject());
        });
        // clang-format on
        if (table->reload == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The asset does not reload.");
        }
        const HaylenAssetsAssetRequest requestValue = AssetClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->reload(self, file.getObject(), &requestValue, failure.getError());
        failure.check(code, kName, "reload");
    }

    [[nodiscard]] HaylenInstance getValue() const noexcept {
        return table->getValue(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAssetsAssetTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets
