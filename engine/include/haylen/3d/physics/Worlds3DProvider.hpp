// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `1e0c4335a89dcb5d4cd020642404b9bbea0f572d93b58d9c413cbdbcee17c2d6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Worlds3D`, whose object fills the table of the contract with the functions of the class.
class Worlds3DProvider {
  public:
    virtual ~Worlds3DProvider() = default;

    Worlds3DProvider(const Worlds3DProvider&) = delete;
    Worlds3DProvider& operator=(const Worlds3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Worlds3DClient getClient() noexcept {
        return Worlds3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Worlds3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Worlds3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listWorlds(HaylenSink worlds) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) = 0;
    virtual void removeStepHook(HaylenHandle hook) = 0;

  protected:
    Worlds3DProvider() = default;

  private:
    static void listWorldsEntry(void* self, HaylenSink worlds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "listWorlds", {}}, [&]() noexcept { static_cast<Worlds3DProvider*>(self)->listWorlds(worlds); });
    }

    static HaylenResult addStepHookEntry(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "addStepHook", {}}, [&] { *result = static_cast<Worlds3DProvider*>(self)->addStepHook(world, static_cast<Worlds3DClient::StepPhase>(phase), StepHook3DClient(hook), owner); });
    }

    static HaylenResult removeStepHookEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "removeStepHook", {}}, [&] { static_cast<Worlds3DProvider*>(self)->removeStepHook(hook); });
    }

    [[nodiscard]] static const HaylenPhysics3DWorlds3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DWorlds3DTable table{.listWorlds = &Worlds3DProvider::listWorldsEntry, .addStepHook = &Worlds3DProvider::addStepHookEntry, .removeStepHook = &Worlds3DProvider::removeStepHookEntry};
        return table;
    }
};

} // namespace haylen::physics3d
