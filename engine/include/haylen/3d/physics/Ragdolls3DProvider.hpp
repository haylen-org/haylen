// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `515c4e9f64a41528ac3a00c745bdcac2f462bd29b87af7cae5b5aa49ed1bf12e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Ragdolls3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Ragdolls3D`, whose object fills the table of the contract with the functions of the class.
class Ragdolls3DProvider {
  public:
    virtual ~Ragdolls3DProvider() = default;

    Ragdolls3DProvider(const Ragdolls3DProvider&) = delete;
    Ragdolls3DProvider& operator=(const Ragdolls3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Ragdolls3DClient getClient() noexcept {
        return Ragdolls3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Ragdolls3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Ragdolls3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Ragdolls3DClient getInner() const noexcept {
        return Ragdolls3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Ragdolls3DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls3DClient::Options& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle ragdoll) = 0;
    virtual void listRagdolls(HaylenHandle world, HaylenSink ragdolls) = 0;
    [[nodiscard]] virtual HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual std::uint64_t getPartCount(HaylenHandle world, HaylenHandle ragdoll) = 0;
    [[nodiscard]] virtual Ragdolls3DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index) = 0;
    virtual void getBones(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones) = 0;
    virtual void setPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement) = 0;
    virtual void moveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement, float seconds) = 0;
    virtual void driveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) = 0;
    [[nodiscard]] virtual BodyTransform3D readPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) = 0;
    [[nodiscard]] virtual bool isKinematic(HaylenHandle world, HaylenHandle ragdoll) = 0;
    virtual void makeKinematic(HaylenHandle world, HaylenHandle ragdoll) = 0;
    virtual void makeDynamic(HaylenHandle world, HaylenHandle ragdoll) = 0;
    [[nodiscard]] virtual float getMotorStrength(HaylenHandle world, HaylenHandle ragdoll) = 0;
    virtual void setMotorStrength(HaylenHandle world, HaylenHandle ragdoll, float strength) = 0;
    virtual void joinAnimator(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) = 0;
    [[nodiscard]] virtual Ragdolls3DClient::RagdollOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Ragdolls3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics3DRagdolls3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = Ragdolls3DClient::Options::toC(static_cast<Ragdolls3DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DRagdolls3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_RAGDOLLS3D_OPTIONS_TYPE, "haylen.physics3d.Ragdolls3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Ragdolls3DProvider*>(self)->getKnownChains(), Ragdolls3DClient::kName, "add");
            *result = static_cast<Ragdolls3DProvider*>(self)->add(world, owner, Ragdolls3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "remove", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->remove(world, ragdoll); });
    }

    static HaylenResult listRagdollsEntry(void* self, HaylenHandle world, HaylenSink ragdolls, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "listRagdolls", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->listRagdolls(world, ragdolls); });
    }

    static HaylenResult findOfBodyEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "findOfBody", {}}, [&] { *result = static_cast<Ragdolls3DProvider*>(self)->findOfBody(world, body); });
    }

    static HaylenResult getPartCountEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getPartCount", {}}, [&] { *result = static_cast<Ragdolls3DProvider*>(self)->getPartCount(world, ragdoll); });
    }

    static HaylenResult getPartEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t index, HaylenPhysics3DRagdolls3DPartState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getPart", {}}, [&] { *result = Ragdolls3DClient::PartState::toC(static_cast<Ragdolls3DProvider*>(self)->getPart(world, ragdoll, index)); });
    }

    static HaylenResult getBonesEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getBones", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->getBones(world, ragdoll, bones); });
    }

    static HaylenResult setPoseEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const HaylenPhysics3DBodyTransform3D* placement, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "setPose", {{placement == nullptr ? nullptr : &placement->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(placement->header.next, static_cast<Ragdolls3DProvider*>(self)->getKnownChains(), Ragdolls3DClient::kName, "setPose");
            static_cast<Ragdolls3DProvider*>(self)->setPose(world, ragdoll, values, BodyTransform3D::fromC(*placement));
        });
        // clang-format on
    }

    static HaylenResult moveToPoseEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const HaylenPhysics3DBodyTransform3D* placement, float seconds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "moveToPose", {{placement == nullptr ? nullptr : &placement->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(placement->header.next, static_cast<Ragdolls3DProvider*>(self)->getKnownChains(), Ragdolls3DClient::kName, "moveToPose");
            static_cast<Ragdolls3DProvider*>(self)->moveToPose(world, ragdoll, values, BodyTransform3D::fromC(*placement), seconds);
        });
        // clang-format on
    }

    static HaylenResult driveToPoseEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "driveToPose", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->driveToPose(world, ragdoll, values); });
    }

    static HaylenResult readPoseEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, HaylenPhysics3DBodyTransform3D* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "readPose", {}}, [&] { *result = BodyTransform3D::toC(static_cast<Ragdolls3DProvider*>(self)->readPose(world, ragdoll, values)); });
    }

    static HaylenResult isKinematicEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "isKinematic", {}}, [&] { *result = static_cast<Ragdolls3DProvider*>(self)->isKinematic(world, ragdoll); });
    }

    static HaylenResult makeKinematicEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "makeKinematic", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->makeKinematic(world, ragdoll); });
    }

    static HaylenResult makeDynamicEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "makeDynamic", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->makeDynamic(world, ragdoll); });
    }

    static HaylenResult getMotorStrengthEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getMotorStrength", {}}, [&] { *result = static_cast<Ragdolls3DProvider*>(self)->getMotorStrength(world, ragdoll); });
    }

    static HaylenResult setMotorStrengthEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, float strength, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "setMotorStrength", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->setMotorStrength(world, ragdoll, strength); });
    }

    static HaylenResult joinAnimatorEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t tree, uint64_t node, HaylenString name, float weight, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "joinAnimator", {}}, [&] { static_cast<Ragdolls3DProvider*>(self)->joinAnimator(world, ragdoll, tree, node, haylen::core::ContractValues::fromC(name), weight); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Ragdolls3DProvider*>(self)->getInstance(world, ragdoll); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics3DRagdolls3DRagdollOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls3DClient::kName, "fromInstance", {}}, [&] { *result = Ragdolls3DClient::RagdollOfWorld::toC(static_cast<Ragdolls3DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics3DRagdolls3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DRagdolls3DTable table{.getDefaultOptions = &Ragdolls3DProvider::getDefaultOptionsEntry, .add = &Ragdolls3DProvider::addEntry, .remove = &Ragdolls3DProvider::removeEntry, .listRagdolls = &Ragdolls3DProvider::listRagdollsEntry, .findOfBody = &Ragdolls3DProvider::findOfBodyEntry, .getPartCount = &Ragdolls3DProvider::getPartCountEntry, .getPart = &Ragdolls3DProvider::getPartEntry, .getBones = &Ragdolls3DProvider::getBonesEntry, .setPose = &Ragdolls3DProvider::setPoseEntry, .moveToPose = &Ragdolls3DProvider::moveToPoseEntry, .driveToPose = &Ragdolls3DProvider::driveToPoseEntry, .readPose = &Ragdolls3DProvider::readPoseEntry, .isKinematic = &Ragdolls3DProvider::isKinematicEntry, .makeKinematic = &Ragdolls3DProvider::makeKinematicEntry, .makeDynamic = &Ragdolls3DProvider::makeDynamicEntry, .getMotorStrength = &Ragdolls3DProvider::getMotorStrengthEntry, .setMotorStrength = &Ragdolls3DProvider::setMotorStrengthEntry, .joinAnimator = &Ragdolls3DProvider::joinAnimatorEntry, .getInstance = &Ragdolls3DProvider::getInstanceEntry, .fromInstance = &Ragdolls3DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics3d
