// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `902480ebfd006a82367230285a32ad1165b1c8a3a2e61712a4bb875bac00dd1d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/IconsClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.Icons`, whose object fills the table of the contract with the functions of the class.
class IconsProvider {
  public:
    virtual ~IconsProvider() = default;

    IconsProvider(const IconsProvider&) = delete;
    IconsProvider& operator=(const IconsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] IconsClient getClient() noexcept {
        return IconsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static IconsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<IconsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] IconsClient getInner() const noexcept {
        return IconsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle icon) = 0;

  protected:
    IconsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, const HaylenTextIconsIcon* icon, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, IconsClient::kName, "add", {{icon == nullptr ? nullptr : &icon->header, HAYLEN_TEXT_ICONS_ICON_TYPE, "haylen.text.Icons.Icon"}}}, [&] {
            haylen::core::ContractChain::requireKnown(icon->header.next, static_cast<IconsProvider*>(self)->getKnownChains(), IconsClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, IconsClient::kName, "add", "owner");
            *result = static_cast<IconsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), IconsClient::Icon::fromC(*icon), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle icon, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, IconsClient::kName, "remove", {}}, [&] { static_cast<IconsProvider*>(self)->remove(icon); });
    }

    [[nodiscard]] static const HaylenTextIconsTable& getTable() noexcept {
        static constexpr HaylenTextIconsTable table{.add = &IconsProvider::addEntry, .remove = &IconsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
