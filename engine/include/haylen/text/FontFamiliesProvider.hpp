// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `fb2acda406648963cc7eabb718b468450ea56c16b855ce17c6dafaaa35a79e8d`.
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
#include "haylen/text/FontFamiliesClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.FontFamilies`, whose object fills the table of the contract with the functions of the class.
class FontFamiliesProvider {
  public:
    virtual ~FontFamiliesProvider() = default;

    FontFamiliesProvider(const FontFamiliesProvider&) = delete;
    FontFamiliesProvider& operator=(const FontFamiliesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FontFamiliesClient getClient() noexcept {
        return FontFamiliesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FontFamiliesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FontFamiliesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FontFamiliesClient getInner() const noexcept {
        return FontFamiliesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, const FontFamiliesClient::Family& family, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle family) = 0;

  protected:
    FontFamiliesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, const HaylenTextFontFamiliesFamily* family, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FontFamiliesClient::kName, "add", {{family == nullptr ? nullptr : &family->header, HAYLEN_TEXT_FONT_FAMILIES_FAMILY_TYPE, "haylen.text.FontFamilies.Family"}}}, [&] {
            haylen::core::ContractChain::requireKnown(family->header.next, static_cast<FontFamiliesProvider*>(self)->getKnownChains(), FontFamiliesClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, FontFamiliesClient::kName, "add", "owner");
            *result = static_cast<FontFamiliesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), FontFamiliesClient::Family::fromC(*family), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle family, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FontFamiliesClient::kName, "remove", {}}, [&] { static_cast<FontFamiliesProvider*>(self)->remove(family); });
    }

    [[nodiscard]] static const HaylenTextFontFamiliesTable& getTable() noexcept {
        static constexpr HaylenTextFontFamiliesTable table{.add = &FontFamiliesProvider::addEntry, .remove = &FontFamiliesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
