// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7bb66e8657d3c53a91c048877c894b61e071abca9acc97424ad67c208fbb2690`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/SystemFontsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SystemFonts`, whose object fills the table of the contract with the functions of the class.
class SystemFontsProvider {
  public:
    virtual ~SystemFontsProvider() = default;

    SystemFontsProvider(const SystemFontsProvider&) = delete;
    SystemFontsProvider& operator=(const SystemFontsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemFontsClient getClient() noexcept {
        return SystemFontsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemFontsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemFontsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SystemFontsClient getInner() const noexcept {
        return SystemFontsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SystemFontsClient::Face find(std::uint32_t codePoint) noexcept = 0;
    [[nodiscard]] virtual std::span<const std::byte> read(const SystemFontsClient::Face& face) = 0;

  protected:
    SystemFontsProvider() = default;

  private:
    HaylenObject inner{};

    static void findEntry(void* self, uint32_t codePoint, HaylenPlatformSystemFontsFace* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = SystemFontsClient::Face::toC(static_cast<SystemFontsProvider*>(self)->find(codePoint)); });
    }

    static HaylenResult readEntry(void* self, const HaylenPlatformSystemFontsFace* face, HaylenBytes* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Worker, SystemFontsClient::kName, "read", {{face == nullptr ? nullptr : &face->header, HAYLEN_PLATFORM_SYSTEM_FONTS_FACE_TYPE, "haylen.platform.SystemFonts.Face"}}}, [&] {
            haylen::core::ContractChain::requireKnown(face->header.next, static_cast<SystemFontsProvider*>(self)->getKnownChains(), SystemFontsClient::kName, "read");
            *result = haylen::core::ContractValues::toC(static_cast<SystemFontsProvider*>(self)->read(SystemFontsClient::Face::fromC(*face)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformSystemFontsTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemFontsTable table{.find = &SystemFontsProvider::findEntry, .read = &SystemFontsProvider::readEntry};
        return table;
    }
};

} // namespace haylen::platform
