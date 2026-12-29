// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `ea7d9003bf85116b0035089849218cb7b5033a2426659cc5e6b749e2f75334ab`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifiers2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.SkeletonModifiers2D`, whose object fills the table of the contract with the functions of the class.
class SkeletonModifiers2DProvider {
  public:
    virtual ~SkeletonModifiers2DProvider() = default;

    SkeletonModifiers2DProvider(const SkeletonModifiers2DProvider&) = delete;
    SkeletonModifiers2DProvider& operator=(const SkeletonModifiers2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SkeletonModifiers2DClient getClient() noexcept {
        return SkeletonModifiers2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SkeletonModifiers2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SkeletonModifiers2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SkeletonModifiers2DClient getInner() const noexcept {
        return SkeletonModifiers2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, SkeletonModifier2DClient modifier, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle modifier) = 0;

  protected:
    SkeletonModifiers2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject modifier, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifiers2DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<SkeletonModifier2DClient>(modifier, SkeletonModifiers2DClient::kName, "add", "modifier");
            haylen::core::ContractArguments::requireOwner(owner, SkeletonModifiers2DClient::kName, "add", "owner");
            *result = static_cast<SkeletonModifiers2DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), SkeletonModifier2DClient(modifier), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle modifier, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifiers2DClient::kName, "remove", {}}, [&] { static_cast<SkeletonModifiers2DProvider*>(self)->remove(modifier); });
    }

    [[nodiscard]] static const HaylenAnimation2DSkeletonModifiers2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSkeletonModifiers2DTable table{.add = &SkeletonModifiers2DProvider::addEntry, .remove = &SkeletonModifiers2DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::animation2d
