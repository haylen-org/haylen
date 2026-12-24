// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `a75dd1d9a39c9f8fde3a3a0f14dcbe894a24daa7aac4266568b3c543d42eb1fc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.Skeleton3D`, whose object fills the table of the contract with the functions of the class.
class Skeleton3DProvider {
  public:
    virtual ~Skeleton3DProvider() = default;

    Skeleton3DProvider(const Skeleton3DProvider&) = delete;
    Skeleton3DProvider& operator=(const Skeleton3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Skeleton3DClient getClient() noexcept {
        return Skeleton3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Skeleton3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Skeleton3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t getBoneCount() noexcept = 0;
    [[nodiscard]] virtual Skeleton3DClient::Bone getBone(std::uint64_t bone) = 0;
    [[nodiscard]] virtual std::uint64_t findBone(std::string_view name) = 0;

  protected:
    Skeleton3DProvider() = default;

  private:
    static uint64_t getBoneCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Skeleton3DClient::kName, "getBoneCount", {}}, [&]() noexcept { return static_cast<Skeleton3DProvider*>(self)->getBoneCount(); });
    }

    static HaylenResult getBoneEntry(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DBone* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeleton3DClient::kName, "getBone", {}}, [&] { *result = Skeleton3DClient::Bone::toC(static_cast<Skeleton3DProvider*>(self)->getBone(bone)); });
    }

    static HaylenResult findBoneEntry(void* self, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeleton3DClient::kName, "findBone", {}}, [&] { *result = static_cast<Skeleton3DProvider*>(self)->findBone(haylen::core::ContractValues::fromC(name)); });
    }

    [[nodiscard]] static const HaylenAnimation3DSkeleton3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DSkeleton3DTable table{.getBoneCount = &Skeleton3DProvider::getBoneCountEntry, .getBone = &Skeleton3DProvider::getBoneEntry, .findBone = &Skeleton3DProvider::findBoneEntry};
        return table;
    }
};

} // namespace haylen::animation3d
