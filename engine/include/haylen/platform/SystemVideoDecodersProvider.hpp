// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `043e0e45bef9fc750a2fe136fc3a519450115dd4f52da312ef02581d16b0fdaa`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SystemVideoDecoders`, whose object fills the table of the contract with the functions of the class.
class SystemVideoDecodersProvider {
  public:
    virtual ~SystemVideoDecodersProvider() = default;

    SystemVideoDecodersProvider(const SystemVideoDecodersProvider&) = delete;
    SystemVideoDecodersProvider& operator=(const SystemVideoDecodersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemVideoDecodersClient getClient() noexcept {
        return SystemVideoDecodersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemVideoDecodersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemVideoDecodersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SystemVideoDecodersClient getInner() const noexcept {
        return SystemVideoDecodersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) = 0;

  protected:
    SystemVideoDecodersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, SystemVideoDecodersClient::kName, "open", "file");
            handed.pass();
            *result = static_cast<SystemVideoDecodersProvider*>(self)->open(haylen::io::PackageReaderClient(file), haylen::core::ContractValues::fromC(path)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformSystemVideoDecodersTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemVideoDecodersTable table{.open = &SystemVideoDecodersProvider::openEntry};
        return table;
    }
};

} // namespace haylen::platform
