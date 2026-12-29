// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `2b74e0ca620470a5ff12adc83c36bc4e5dec012cd2bd3848028e0903516d8448`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/animation/ModifierPose2DClient.hpp"
#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.ModifierPose2D`, whose object fills the table of the contract with the functions of the class.
class ModifierPose2DProvider {
  public:
    virtual ~ModifierPose2DProvider() = default;

    ModifierPose2DProvider(const ModifierPose2DProvider&) = delete;
    ModifierPose2DProvider& operator=(const ModifierPose2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ModifierPose2DClient getClient() noexcept {
        return ModifierPose2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ModifierPose2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ModifierPose2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual float getDeltaSeconds() noexcept = 0;
    [[nodiscard]] virtual Skeleton2DClient::Transform getWorld() noexcept = 0;
    [[nodiscard]] virtual Skeleton2DClient::Transform getTransform(std::uint64_t bone) = 0;
    virtual void setTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) = 0;
    [[nodiscard]] virtual Skeleton2DClient::Transform getModelTransform(std::uint64_t bone) = 0;
    virtual void setModelTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) = 0;
    virtual void rotateModel(std::uint64_t bone, float radians) = 0;
    [[nodiscard]] virtual Skeleton2DClient::Transform getTarget() noexcept = 0;
    [[nodiscard]] virtual Skeleton2DClient::Transform toSkeleton(const Skeleton2DClient::Transform& transform) = 0;

  protected:
    ModifierPose2DProvider() = default;

  private:
    static float getDeltaSecondsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "getDeltaSeconds", {}}, [&]() noexcept { return static_cast<ModifierPose2DProvider*>(self)->getDeltaSeconds(); });
    }

    static void getWorldEntry(void* self, HaylenAnimation2DSkeleton2DTransform* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "getWorld", {}}, [&]() noexcept { *result = Skeleton2DClient::Transform::toC(static_cast<ModifierPose2DProvider*>(self)->getWorld()); });
    }

    static HaylenResult getTransformEntry(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "getTransform", {}}, [&] { *result = Skeleton2DClient::Transform::toC(static_cast<ModifierPose2DProvider*>(self)->getTransform(bone)); });
    }

    static HaylenResult setTransformEntry(void* self, uint64_t bone, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "setTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE, "haylen.animation2d.Skeleton2D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose2DProvider*>(self)->getKnownChains(), ModifierPose2DClient::kName, "setTransform");
            static_cast<ModifierPose2DProvider*>(self)->setTransform(bone, Skeleton2DClient::Transform::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult getModelTransformEntry(void* self, uint64_t bone, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "getModelTransform", {}}, [&] { *result = Skeleton2DClient::Transform::toC(static_cast<ModifierPose2DProvider*>(self)->getModelTransform(bone)); });
    }

    static HaylenResult setModelTransformEntry(void* self, uint64_t bone, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "setModelTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE, "haylen.animation2d.Skeleton2D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose2DProvider*>(self)->getKnownChains(), ModifierPose2DClient::kName, "setModelTransform");
            static_cast<ModifierPose2DProvider*>(self)->setModelTransform(bone, Skeleton2DClient::Transform::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult rotateModelEntry(void* self, uint64_t bone, float radians, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "rotateModel", {}}, [&] { static_cast<ModifierPose2DProvider*>(self)->rotateModel(bone, radians); });
    }

    static void getTargetEntry(void* self, HaylenAnimation2DSkeleton2DTransform* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "getTarget", {}}, [&]() noexcept { *result = Skeleton2DClient::Transform::toC(static_cast<ModifierPose2DProvider*>(self)->getTarget()); });
    }

    static HaylenResult toSkeletonEntry(void* self, const HaylenAnimation2DSkeleton2DTransform* transform, HaylenAnimation2DSkeleton2DTransform* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModifierPose2DClient::kName, "toSkeleton", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE, "haylen.animation2d.Skeleton2D.Transform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<ModifierPose2DProvider*>(self)->getKnownChains(), ModifierPose2DClient::kName, "toSkeleton");
            *result = Skeleton2DClient::Transform::toC(static_cast<ModifierPose2DProvider*>(self)->toSkeleton(Skeleton2DClient::Transform::fromC(*transform)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAnimation2DModifierPose2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DModifierPose2DTable table{.getDeltaSeconds = &ModifierPose2DProvider::getDeltaSecondsEntry, .getWorld = &ModifierPose2DProvider::getWorldEntry, .getTransform = &ModifierPose2DProvider::getTransformEntry, .setTransform = &ModifierPose2DProvider::setTransformEntry, .getModelTransform = &ModifierPose2DProvider::getModelTransformEntry, .setModelTransform = &ModifierPose2DProvider::setModelTransformEntry, .rotateModel = &ModifierPose2DProvider::rotateModelEntry, .getTarget = &ModifierPose2DProvider::getTargetEntry, .toSkeleton = &ModifierPose2DProvider::toSkeletonEntry};
        return table;
    }
};

} // namespace haylen::animation2d
