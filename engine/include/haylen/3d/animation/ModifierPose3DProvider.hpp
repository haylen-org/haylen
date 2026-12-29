// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `df1b30fac60dcc6dfffed7264643b86f23c1246ff33d935cfda2f95ee2c02743`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/ModifierPose3DClient.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.ModifierPose3D`, whose object fills the table of the contract with the functions of the class.
class ModifierPose3DProvider {
  public:
    virtual ~ModifierPose3DProvider() = default;

    ModifierPose3DProvider(const ModifierPose3DProvider&) = delete;
    ModifierPose3DProvider& operator=(const ModifierPose3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ModifierPose3DClient getClient() noexcept {
        return ModifierPose3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ModifierPose3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ModifierPose3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual float getDeltaSeconds() noexcept = 0;
    [[nodiscard]] virtual Skeleton3DClient::Transform getWorld() noexcept = 0;
    [[nodiscard]] virtual Skeleton3DClient::Transform getTransform(std::uint64_t bone) = 0;
    virtual void setTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) = 0;
    [[nodiscard]] virtual Skeleton3DClient::Transform getModelTransform(std::uint64_t bone) = 0;
    virtual void setModelTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) = 0;
    virtual void rotateModel(std::uint64_t bone, haylen::math::Quat rotation) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getBoneAxis(std::uint64_t bone) = 0;
    [[nodiscard]] virtual Skeleton3DClient::Transform getTarget() noexcept = 0;
    [[nodiscard]] virtual Skeleton3DClient::Transform toSkeleton(const Skeleton3DClient::Transform& transform) = 0;
    [[nodiscard]] virtual ModifierPose3DClient::GroundHit castGround(const ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories) = 0;
    [[nodiscard]] virtual haylen::xr::TrackingClient::Hand readHand(haylen::xr::SessionClient::Handedness handedness, HaylenSink joints) = 0;
    virtual void readBody(HaylenSink joints) = 0;
    [[nodiscard]] virtual ModifierPose3DClient::TrackedFace readFace() = 0;

  protected:
    ModifierPose3DProvider() = default;

  private:
    static float getDeltaSecondsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getDeltaSeconds", {}}, [&]() noexcept { return static_cast<ModifierPose3DProvider*>(self)->getDeltaSeconds(); });
    }

    static void getWorldEntry(void* self, HaylenAnimation3DSkeleton3DTransform* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getWorld", {}}, [&]() noexcept { *result = Skeleton3DClient::Transform::toC(static_cast<ModifierPose3DProvider*>(self)->getWorld()); });
    }

    static HaylenResult getTransformEntry(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getTransform", {}}, [&] { *result = Skeleton3DClient::Transform::toC(static_cast<ModifierPose3DProvider*>(self)->getTransform(bone)); });
    }

    static HaylenResult setTransformEntry(void* self, uint64_t bone, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "setTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE, "haylen.animation3d.Skeleton3D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose3DProvider*>(self)->getKnownChains(), ModifierPose3DClient::kName, "setTransform");
            static_cast<ModifierPose3DProvider*>(self)->setTransform(bone, Skeleton3DClient::Transform::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult getModelTransformEntry(void* self, uint64_t bone, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getModelTransform", {}}, [&] { *result = Skeleton3DClient::Transform::toC(static_cast<ModifierPose3DProvider*>(self)->getModelTransform(bone)); });
    }

    static HaylenResult setModelTransformEntry(void* self, uint64_t bone, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "setModelTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE, "haylen.animation3d.Skeleton3D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose3DProvider*>(self)->getKnownChains(), ModifierPose3DClient::kName, "setModelTransform");
            static_cast<ModifierPose3DProvider*>(self)->setModelTransform(bone, Skeleton3DClient::Transform::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult rotateModelEntry(void* self, uint64_t bone, HaylenQuat rotation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "rotateModel", {}}, [&] { static_cast<ModifierPose3DProvider*>(self)->rotateModel(bone, haylen::core::ContractValues::fromC(rotation)); });
    }

    static HaylenResult getBoneAxisEntry(void* self, uint64_t bone, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getBoneAxis", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ModifierPose3DProvider*>(self)->getBoneAxis(bone)); });
    }

    static void getTargetEntry(void* self, HaylenAnimation3DSkeleton3DTransform* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "getTarget", {}}, [&]() noexcept { *result = Skeleton3DClient::Transform::toC(static_cast<ModifierPose3DProvider*>(self)->getTarget()); });
    }

    static HaylenResult toSkeletonEntry(void* self, const HaylenAnimation3DSkeleton3DTransform* transform, HaylenAnimation3DSkeleton3DTransform* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "toSkeleton", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE, "haylen.animation3d.Skeleton3D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose3DProvider*>(self)->getKnownChains(), ModifierPose3DClient::kName, "toSkeleton");
            *result = Skeleton3DClient::Transform::toC(static_cast<ModifierPose3DProvider*>(self)->toSkeleton(Skeleton3DClient::Transform::fromC(*transform)));
        });
        // clang-format on
    }

    static HaylenResult castGroundEntry(void* self, const HaylenAnimation3DModifierPose3DRay* ray, const HaylenString* categories, size_t categoriesCount, HaylenAnimation3DModifierPose3DGroundHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "castGround", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_ANIMATION3D_MODIFIER_POSE3D_RAY_TYPE, "haylen.animation3d.ModifierPose3D.Ray"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<ModifierPose3DProvider*>(self)->getKnownChains(), ModifierPose3DClient::kName, "castGround");
            *result = ModifierPose3DClient::GroundHit::toC(static_cast<ModifierPose3DProvider*>(self)->castGround(ModifierPose3DClient::Ray::fromC(*ray), categoriesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(categories, categoriesCount)));
        });
        // clang-format on
    }

    static HaylenResult readHandEntry(void* self, uint32_t handedness, HaylenSink joints, HaylenXrTrackingHand* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "readHand", {}}, [&] { *result = haylen::xr::TrackingClient::Hand::toC(static_cast<ModifierPose3DProvider*>(self)->readHand(static_cast<haylen::xr::SessionClient::Handedness>(handedness), joints)); });
    }

    static HaylenResult readBodyEntry(void* self, HaylenSink joints, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "readBody", {}}, [&] { static_cast<ModifierPose3DProvider*>(self)->readBody(joints); });
    }

    static HaylenResult readFaceEntry(void* self, HaylenAnimation3DModifierPose3DTrackedFace* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose3DClient::kName, "readFace", {}}, [&] { *result = ModifierPose3DClient::TrackedFace::toC(static_cast<ModifierPose3DProvider*>(self)->readFace()); });
    }

    [[nodiscard]] static const HaylenAnimation3DModifierPose3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DModifierPose3DTable table{.getDeltaSeconds = &ModifierPose3DProvider::getDeltaSecondsEntry, .getWorld = &ModifierPose3DProvider::getWorldEntry, .getTransform = &ModifierPose3DProvider::getTransformEntry, .setTransform = &ModifierPose3DProvider::setTransformEntry, .getModelTransform = &ModifierPose3DProvider::getModelTransformEntry, .setModelTransform = &ModifierPose3DProvider::setModelTransformEntry, .rotateModel = &ModifierPose3DProvider::rotateModelEntry, .getBoneAxis = &ModifierPose3DProvider::getBoneAxisEntry, .getTarget = &ModifierPose3DProvider::getTargetEntry, .toSkeleton = &ModifierPose3DProvider::toSkeletonEntry, .castGround = &ModifierPose3DProvider::castGroundEntry, .readHand = &ModifierPose3DProvider::readHandEntry, .readBody = &ModifierPose3DProvider::readBodyEntry, .readFace = &ModifierPose3DProvider::readFaceEntry};
        return table;
    }
};

} // namespace haylen::animation3d
