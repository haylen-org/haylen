// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `2e3b8b2e5572c8874a945764bcf1665edce6c190eadcbad67e529ebfc1abc82d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/animation/ModifierPose2DClient.hpp"
#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.SkeletonModifier2D`, whose object fills the table of the contract with the functions of the class.
class SkeletonModifier2DProvider {
  public:
    virtual ~SkeletonModifier2DProvider() = default;

    SkeletonModifier2DProvider(const SkeletonModifier2DProvider&) = delete;
    SkeletonModifier2DProvider& operator=(const SkeletonModifier2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SkeletonModifier2DClient getClient() noexcept {
        return SkeletonModifier2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SkeletonModifier2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SkeletonModifier2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t create(const SkeletonModifier2DClient::Options& options) = 0;
    virtual void bind(std::uint64_t /*modifier*/, Skeleton2DClient /*skeleton*/) {}
    virtual void apply(std::uint64_t modifier, ModifierPose2DClient pose) = 0;
    [[nodiscard]] virtual bool isMoving(std::uint64_t /*modifier*/) noexcept {
        return false;
    }
    virtual void reset(std::uint64_t /*modifier*/) {}
    virtual void save(std::uint64_t /*modifier*/, HaylenSink /*values*/) {}
    virtual void restore(std::uint64_t /*modifier*/, std::span<const float> /*values*/) {}
    virtual void destroy(std::uint64_t /*modifier*/) noexcept {}

  protected:
    SkeletonModifier2DProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenAnimation2DSkeletonModifier2DOptions* options, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION2D_SKELETON_MODIFIER2D_OPTIONS_TYPE, "haylen.animation2d.SkeletonModifier2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SkeletonModifier2DProvider*>(self)->getKnownChains(), SkeletonModifier2DClient::kName, "create");
            *result = static_cast<SkeletonModifier2DProvider*>(self)->create(SkeletonModifier2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult bindEntry(void* self, uint64_t modifier, HaylenObject skeleton, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "bind", {}}, [&] {
            haylen::core::ContractArguments::require(skeleton, SkeletonModifier2DClient::kName, "bind", "skeleton");
            static_cast<SkeletonModifier2DProvider*>(self)->bind(modifier, Skeleton2DClient(skeleton));
        });
        // clang-format on
    }

    static HaylenResult applyEntry(void* self, uint64_t modifier, HaylenObject pose, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "apply", {}}, [&] {
            haylen::core::ContractArguments::require(pose, SkeletonModifier2DClient::kName, "apply", "pose");
            static_cast<SkeletonModifier2DProvider*>(self)->apply(modifier, ModifierPose2DClient(pose));
        });
        // clang-format on
    }

    static bool isMovingEntry(void* self, uint64_t modifier) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "isMoving", {}}, [&]() noexcept { return static_cast<SkeletonModifier2DProvider*>(self)->isMoving(modifier); });
    }

    static HaylenResult resetEntry(void* self, uint64_t modifier, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "reset", {}}, [&] { static_cast<SkeletonModifier2DProvider*>(self)->reset(modifier); });
    }

    static HaylenResult saveEntry(void* self, uint64_t modifier, HaylenSink values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "save", {}}, [&] { static_cast<SkeletonModifier2DProvider*>(self)->save(modifier, values); });
    }

    static HaylenResult restoreEntry(void* self, uint64_t modifier, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "restore", {}}, [&] { static_cast<SkeletonModifier2DProvider*>(self)->restore(modifier, valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    static void destroyEntry(void* self, uint64_t modifier) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SkeletonModifier2DClient::kName, "destroy", {}}, [&]() noexcept { static_cast<SkeletonModifier2DProvider*>(self)->destroy(modifier); });
    }

    [[nodiscard]] static const HaylenAnimation2DSkeletonModifier2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSkeletonModifier2DTable table{.create = &SkeletonModifier2DProvider::createEntry, .bind = &SkeletonModifier2DProvider::bindEntry, .apply = &SkeletonModifier2DProvider::applyEntry, .isMoving = &SkeletonModifier2DProvider::isMovingEntry, .reset = &SkeletonModifier2DProvider::resetEntry, .save = &SkeletonModifier2DProvider::saveEntry, .restore = &SkeletonModifier2DProvider::restoreEntry, .destroy = &SkeletonModifier2DProvider::destroyEntry};
        return table;
    }
};

} // namespace haylen::animation2d
