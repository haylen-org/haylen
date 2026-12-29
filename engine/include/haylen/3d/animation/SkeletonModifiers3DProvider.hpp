// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `6e684fd88d20a2f505a454bad54774d090ac4760902b6b7071c982220ea7fc27`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.SkeletonModifiers3D`, whose object fills the table of the contract with the functions of the class.
class SkeletonModifiers3DProvider {
  public:
    virtual ~SkeletonModifiers3DProvider() = default;

    SkeletonModifiers3DProvider(const SkeletonModifiers3DProvider&) = delete;
    SkeletonModifiers3DProvider& operator=(const SkeletonModifiers3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SkeletonModifiers3DClient getClient() noexcept {
        return SkeletonModifiers3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SkeletonModifiers3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SkeletonModifiers3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SkeletonModifiers3DClient getInner() const noexcept {
        return SkeletonModifiers3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, SkeletonModifier3DClient modifier, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle modifier) = 0;

  protected:
    SkeletonModifiers3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject modifier, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifiers3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<SkeletonModifier3DClient>(modifier, SkeletonModifiers3DClient::kName, "add", "modifier");
            haylen::core::ContractArguments::requireOwner(owner, SkeletonModifiers3DClient::kName, "add", "owner");
            *result = static_cast<SkeletonModifiers3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), SkeletonModifier3DClient(modifier), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle modifier, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifiers3DClient::kName, "remove", {}}, [&] { static_cast<SkeletonModifiers3DProvider*>(self)->remove(modifier); });
    }

    [[nodiscard]] static const HaylenAnimation3DSkeletonModifiers3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DSkeletonModifiers3DTable table{.add = &SkeletonModifiers3DProvider::addEntry, .remove = &SkeletonModifiers3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::animation3d
