// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `859e7806257e6d35a4ee8fcff742cd727148004c4158e3dcd6e6f809928797de`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Worlds2D`, whose object fills the table of the contract with the functions of the class.
class Worlds2DProvider {
  public:
    virtual ~Worlds2DProvider() = default;

    Worlds2DProvider(const Worlds2DProvider&) = delete;
    Worlds2DProvider& operator=(const Worlds2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Worlds2DClient getClient() noexcept {
        return Worlds2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Worlds2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Worlds2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listWorlds(HaylenSink worlds) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) = 0;
    virtual void removeStepHook(HaylenHandle hook) = 0;
    [[nodiscard]] virtual HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) = 0;
    virtual void removeHelper(HaylenHandle helper) = 0;

  protected:
    Worlds2DProvider() = default;

  private:
    static void listWorldsEntry(void* self, HaylenSink worlds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "listWorlds", {}}, [&]() noexcept { static_cast<Worlds2DProvider*>(self)->listWorlds(worlds); });
    }

    static HaylenResult addStepHookEntry(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "addStepHook", {}}, [&] { *result = static_cast<Worlds2DProvider*>(self)->addStepHook(world, static_cast<Worlds2DClient::StepPhase>(phase), StepHook2DClient(hook), owner); });
    }

    static HaylenResult removeStepHookEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "removeStepHook", {}}, [&] { static_cast<Worlds2DProvider*>(self)->removeStepHook(hook); });
    }

    static HaylenResult addHelperEntry(void* self, HaylenHandle world, HaylenObject helper, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "addHelper", {}}, [&] { *result = static_cast<Worlds2DProvider*>(self)->addHelper(world, WorldHelper2DClient(helper), owner); });
    }

    static HaylenResult removeHelperEntry(void* self, HaylenHandle helper, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "removeHelper", {}}, [&] { static_cast<Worlds2DProvider*>(self)->removeHelper(helper); });
    }

    [[nodiscard]] static const HaylenPhysics2DWorlds2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DWorlds2DTable table{.listWorlds = &Worlds2DProvider::listWorldsEntry, .addStepHook = &Worlds2DProvider::addStepHookEntry, .removeStepHook = &Worlds2DProvider::removeStepHookEntry, .addHelper = &Worlds2DProvider::addHelperEntry, .removeHelper = &Worlds2DProvider::removeHelperEntry};
        return table;
    }
};

} // namespace haylen::physics2d
