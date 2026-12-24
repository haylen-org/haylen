// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `5c65a61020b6298406d47ec3d88a78093b1a9245280517748b7ae00c88b4ccea`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/animation/ModifierPose3DClient.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.SkeletonModifier3D`, whose object fills the table of the contract with the functions of the class.
class SkeletonModifier3DProvider {
  public:
    virtual ~SkeletonModifier3DProvider() = default;

    SkeletonModifier3DProvider(const SkeletonModifier3DProvider&) = delete;
    SkeletonModifier3DProvider& operator=(const SkeletonModifier3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SkeletonModifier3DClient getClient() noexcept {
        return SkeletonModifier3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SkeletonModifier3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SkeletonModifier3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t create(const SkeletonModifier3DClient::Options& options) = 0;
    virtual void bind(std::uint64_t /*modifier*/, Skeleton3DClient /*skeleton*/) {}
    virtual void apply(std::uint64_t modifier, ModifierPose3DClient pose) = 0;
    [[nodiscard]] virtual bool isMoving(std::uint64_t /*modifier*/) noexcept {
        return false;
    }
    virtual void reset(std::uint64_t /*modifier*/) {}
    virtual void save(std::uint64_t /*modifier*/, HaylenSink /*values*/) {}
    virtual void restore(std::uint64_t /*modifier*/, std::span<const float> /*values*/) {}
    virtual void shiftOrigin(std::uint64_t /*modifier*/, haylen::math::DVec3 /*offset*/) {}
    virtual void destroy(std::uint64_t /*modifier*/) noexcept {}

  protected:
    SkeletonModifier3DProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenAnimation3DSkeletonModifier3DOptions* options, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_OPTIONS_TYPE, "haylen.animation3d.SkeletonModifier3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SkeletonModifier3DProvider*>(self)->getKnownChains(), SkeletonModifier3DClient::kName, "create");
            *result = static_cast<SkeletonModifier3DProvider*>(self)->create(SkeletonModifier3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult bindEntry(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "bind", {}}, [&] {
            haylen::core::ContractArguments::require(skeleton, SkeletonModifier3DClient::kName, "bind", "skeleton");
            static_cast<SkeletonModifier3DProvider*>(self)->bind(modifier, Skeleton3DClient(skeleton));
        });
        // clang-format on
    }

    static HaylenResult applyEntry(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "apply", {}}, [&] {
            haylen::core::ContractArguments::require(pose, SkeletonModifier3DClient::kName, "apply", "pose");
            static_cast<SkeletonModifier3DProvider*>(self)->apply(modifier, ModifierPose3DClient(pose));
        });
        // clang-format on
    }

    static bool isMovingEntry(void* self, uint64_t modifier) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "isMoving", {}}, [&]() noexcept { return static_cast<SkeletonModifier3DProvider*>(self)->isMoving(modifier); });
    }

    static HaylenResult resetEntry(void* self, uint64_t modifier, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "reset", {}}, [&] { static_cast<SkeletonModifier3DProvider*>(self)->reset(modifier); });
    }

    static HaylenResult saveEntry(void* self, uint64_t modifier, HaylenSink values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "save", {}}, [&] { static_cast<SkeletonModifier3DProvider*>(self)->save(modifier, values); });
    }

    static HaylenResult restoreEntry(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "restore", {}}, [&] { static_cast<SkeletonModifier3DProvider*>(self)->restore(modifier, valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    static HaylenResult shiftOriginEntry(void* self, uint64_t modifier, HaylenDVec3 offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "shiftOrigin", {}}, [&] { static_cast<SkeletonModifier3DProvider*>(self)->shiftOrigin(modifier, haylen::core::ContractValues::fromC(offset)); });
    }

    static void destroyEntry(void* self, uint64_t modifier) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SkeletonModifier3DClient::kName, "destroy", {}}, [&]() noexcept { static_cast<SkeletonModifier3DProvider*>(self)->destroy(modifier); });
    }

    [[nodiscard]] static const HaylenAnimation3DSkeletonModifier3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DSkeletonModifier3DTable table{.create = &SkeletonModifier3DProvider::createEntry, .bind = &SkeletonModifier3DProvider::bindEntry, .apply = &SkeletonModifier3DProvider::applyEntry, .isMoving = &SkeletonModifier3DProvider::isMovingEntry, .reset = &SkeletonModifier3DProvider::resetEntry, .save = &SkeletonModifier3DProvider::saveEntry, .restore = &SkeletonModifier3DProvider::restoreEntry, .shiftOrigin = &SkeletonModifier3DProvider::shiftOriginEntry, .destroy = &SkeletonModifier3DProvider::destroyEntry};
        return table;
    }
};

} // namespace haylen::animation3d
