// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `c9563b02230a3054b5f8dfdc61d15dc35067746c7f40cfe973efeb658a7a8644`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.GlyphSets`, whose object fills the table of the contract with the functions of the class.
class GlyphSetsProvider {
  public:
    virtual ~GlyphSetsProvider() = default;

    GlyphSetsProvider(const GlyphSetsProvider&) = delete;
    GlyphSetsProvider& operator=(const GlyphSetsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GlyphSetsClient getClient() noexcept {
        return GlyphSetsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GlyphSetsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GlyphSetsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] GlyphSetsClient getInner() const noexcept {
        return GlyphSetsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(GlyphSetClient set, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle set) = 0;
    [[nodiscard]] virtual std::string_view findGlyph(std::string_view binding, std::uint32_t gamepad) = 0;

  protected:
    GlyphSetsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject set, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlyphSetsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<GlyphSetClient>(set, GlyphSetsClient::kName, "add", "set");
            haylen::core::ContractArguments::requireOwner(owner, GlyphSetsClient::kName, "add", "owner");
            *result = static_cast<GlyphSetsProvider*>(self)->add(GlyphSetClient(set), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle set, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlyphSetsClient::kName, "remove", {}}, [&] { static_cast<GlyphSetsProvider*>(self)->remove(set); });
    }

    static HaylenResult findGlyphEntry(void* self, HaylenString binding, uint32_t gamepad, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlyphSetsClient::kName, "findGlyph", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GlyphSetsProvider*>(self)->findGlyph(haylen::core::ContractValues::fromC(binding), gamepad)); });
    }

    [[nodiscard]] static const HaylenInputGlyphSetsTable& getTable() noexcept {
        static constexpr HaylenInputGlyphSetsTable table{.add = &GlyphSetsProvider::addEntry, .remove = &GlyphSetsProvider::removeEntry, .findGlyph = &GlyphSetsProvider::findGlyphEntry};
        return table;
    }
};

} // namespace haylen::input
