// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `7c8b5893b4259ba725d20f1c550541e3717a824cb3486c0d21148cf4fba09df5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(GlyphSetClient set, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle set) = 0;

  protected:
    GlyphSetsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject set, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlyphSetsClient::kName, "add", {}}, [&] { *result = static_cast<GlyphSetsProvider*>(self)->add(GlyphSetClient(set), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle set, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlyphSetsClient::kName, "remove", {}}, [&] { static_cast<GlyphSetsProvider*>(self)->remove(set); });
    }

    [[nodiscard]] static const HaylenInputGlyphSetsTable& getTable() noexcept {
        static constexpr HaylenInputGlyphSetsTable table{.add = &GlyphSetsProvider::addEntry, .remove = &GlyphSetsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
