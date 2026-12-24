// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `c1c61e7cf9549e8f603eb790c3a904ca28da9c25ed7f7b08df95d4d5236a0c87`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.Skeleton2D`, whose object fills the table of the contract with the functions of the class.
class Skeleton2DProvider {
  public:
    virtual ~Skeleton2DProvider() = default;

    Skeleton2DProvider(const Skeleton2DProvider&) = delete;
    Skeleton2DProvider& operator=(const Skeleton2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Skeleton2DClient getClient() noexcept {
        return Skeleton2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Skeleton2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Skeleton2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t getBoneCount() noexcept = 0;
    [[nodiscard]] virtual Skeleton2DClient::Bone getBone(std::uint64_t bone) = 0;
    [[nodiscard]] virtual std::uint64_t findBone(std::string_view name) = 0;

  protected:
    Skeleton2DProvider() = default;

  private:
    static uint64_t getBoneCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Skeleton2DClient::kName, "getBoneCount", {}}, [&]() noexcept { return static_cast<Skeleton2DProvider*>(self)->getBoneCount(); });
    }

    static HaylenResult getBoneEntry(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DBone* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeleton2DClient::kName, "getBone", {}}, [&] { *result = Skeleton2DClient::Bone::toC(static_cast<Skeleton2DProvider*>(self)->getBone(bone)); });
    }

    static HaylenResult findBoneEntry(void* self, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeleton2DClient::kName, "findBone", {}}, [&] { *result = static_cast<Skeleton2DProvider*>(self)->findBone(haylen::core::ContractValues::fromC(name)); });
    }

    [[nodiscard]] static const HaylenAnimation2DSkeleton2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSkeleton2DTable table{.getBoneCount = &Skeleton2DProvider::getBoneCountEntry, .getBone = &Skeleton2DProvider::getBoneEntry, .findBone = &Skeleton2DProvider::findBoneEntry};
        return table;
    }
};

} // namespace haylen::animation2d
