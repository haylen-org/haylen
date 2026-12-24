// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `7be16a8774019e2c047cd27b78ff3d8a36d484f6f2e5caae1ca904d6993b4aa7`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The client of the interface `haylen.assets.Type`, which calls the table of its provider. How the assets of one type that a plugin adds load, such as the sets of the responses of the ears of a format that the engine does not read. The asset manager reads the file of each load on the I/O pool, after the content that is not on the device came down, and the type decodes it on a thread of the task pool into an asset, which the manager finalizes on the frame thread once the assets that it depends on loaded. The type stays valid while it is added.
class TypeClient final {
  public:
    // What the type is.
    struct Description {
        std::string_view name{};
        bool reloads{};
        std::string_view value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsTypeDescription toC(const Description& value) noexcept {
            HaylenAssetsTypeDescription result{};
            result.header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.reloads = value.reloads;
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenAssetsTypeDescription& value) noexcept {
            Description result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.reloads = value.reloads;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    // One extension of the files that load as the type when a load names no type.
    struct Extension {
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsTypeExtension toC(const Extension& value) noexcept {
            HaylenAssetsTypeExtension result{};
            result.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenAssetsTypeExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    // One option that the loads of the type take.
    struct Option {
        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsTypeOption toC(const Option& value) noexcept {
            HaylenAssetsTypeOption result{};
            result.header.type = HAYLEN_ASSETS_TYPE_OPTION_TYPE;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Option fromC(const HaylenAssetsTypeOption& value) noexcept {
            Option result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.assets.Type";

    TypeClient() = default;
    explicit TypeClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsTypeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->describe == nullptr) {
            return "the function \"describe\"";
        }
        if (table->listExtensions == nullptr) {
            return "the function \"listExtensions\"";
        }
        if (table->listOptions == nullptr) {
            return "the function \"listOptions\"";
        }
        if (table->decode == nullptr) {
            return "the function \"decode\"";
        }
        return {};
    }

    [[nodiscard]] TypeClient::Description describe() const noexcept {
        HaylenAssetsTypeDescription result{};
        table->describe(self, &result);
        return TypeClient::Description::fromC(result);
    }

    void listExtensions(HaylenSink extensions) const noexcept {
        table->listExtensions(self, extensions);
    }

    void listOptions(HaylenSink options) const noexcept {
        table->listOptions(self, options);
    }

    [[nodiscard]] AssetClient decode(haylen::io::PackageReaderClient file, const AssetClient::Request& request) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file.getObject());
        });
        // clang-format on
        const HaylenAssetsAssetRequest requestValue = AssetClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->decode(self, file.getObject(), &requestValue, &result, failure.getError());
        failure.check(code, kName, "decode");
        failure.require(result, kName, "decode");
        return AssetClient(result);
    }

  private:
    const HaylenAssetsTypeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets
