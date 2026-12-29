// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `953e42398647a580d41ff9ab40ae065eb18a6d8e16b38aa0c00d5751ceee0fcd`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/Ragdolls2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Ragdolls2D`, whose object fills the table of the contract with the functions of the class.
class Ragdolls2DProvider {
  public:
    virtual ~Ragdolls2DProvider() = default;

    Ragdolls2DProvider(const Ragdolls2DProvider&) = delete;
    Ragdolls2DProvider& operator=(const Ragdolls2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Ragdolls2DClient getClient() noexcept {
        return Ragdolls2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Ragdolls2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Ragdolls2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Ragdolls2DClient getInner() const noexcept {
        return Ragdolls2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Ragdolls2DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls2DClient::Options& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle ragdoll) = 0;
    virtual void listRagdolls(HaylenHandle world, HaylenSink ragdolls) = 0;
    [[nodiscard]] virtual HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual Ragdolls2DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, Ragdolls2DClient::Part part) = 0;
    [[nodiscard]] virtual float getMass(HaylenHandle world, HaylenHandle ragdoll) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) = 0;
    [[nodiscard]] virtual Ragdolls2DClient::RagdollOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Ragdolls2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics2DRagdolls2DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = Ragdolls2DClient::Options::toC(static_cast<Ragdolls2DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DRagdolls2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_RAGDOLLS2D_OPTIONS_TYPE, "haylen.physics2d.Ragdolls2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Ragdolls2DProvider*>(self)->getKnownChains(), Ragdolls2DClient::kName, "add");
            *result = static_cast<Ragdolls2DProvider*>(self)->add(world, owner, Ragdolls2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "remove", {}}, [&] { static_cast<Ragdolls2DProvider*>(self)->remove(world, ragdoll); });
    }

    static HaylenResult listRagdollsEntry(void* self, HaylenHandle world, HaylenSink ragdolls, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "listRagdolls", {}}, [&] { static_cast<Ragdolls2DProvider*>(self)->listRagdolls(world, ragdolls); });
    }

    static HaylenResult findOfBodyEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "findOfBody", {}}, [&] { *result = static_cast<Ragdolls2DProvider*>(self)->findOfBody(world, body); });
    }

    static HaylenResult getPartEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, uint32_t part, HaylenPhysics2DRagdolls2DPartState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "getPart", {}}, [&] { *result = Ragdolls2DClient::PartState::toC(static_cast<Ragdolls2DProvider*>(self)->getPart(world, ragdoll, static_cast<Ragdolls2DClient::Part>(part))); });
    }

    static HaylenResult getMassEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "getMass", {}}, [&] { *result = static_cast<Ragdolls2DProvider*>(self)->getMass(world, ragdoll); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Ragdolls2DProvider*>(self)->getInstance(world, ragdoll); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics2DRagdolls2DRagdollOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Ragdolls2DClient::kName, "fromInstance", {}}, [&] { *result = Ragdolls2DClient::RagdollOfWorld::toC(static_cast<Ragdolls2DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics2DRagdolls2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DRagdolls2DTable table{.getDefaultOptions = &Ragdolls2DProvider::getDefaultOptionsEntry, .add = &Ragdolls2DProvider::addEntry, .remove = &Ragdolls2DProvider::removeEntry, .listRagdolls = &Ragdolls2DProvider::listRagdollsEntry, .findOfBody = &Ragdolls2DProvider::findOfBodyEntry, .getPart = &Ragdolls2DProvider::getPartEntry, .getMass = &Ragdolls2DProvider::getMassEntry, .getInstance = &Ragdolls2DProvider::getInstanceEntry, .fromInstance = &Ragdolls2DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics2d
