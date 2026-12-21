// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6b7c2f9c3029f5543e172ae42ae15c858c6b83dce57c28476db547a415110232`.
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
