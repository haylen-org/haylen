// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `3bc79f69dc9ac829bf46e7403483073f3655c8e1638e082005b84839c58cd724`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/ai/MachineStateClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.MachineState`, whose object fills the table of the contract with the functions of the class.
class MachineStateProvider {
  public:
    virtual ~MachineStateProvider() = default;

    MachineStateProvider(const MachineStateProvider&) = delete;
    MachineStateProvider& operator=(const MachineStateProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MachineStateClient getClient() noexcept {
        return MachineStateClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MachineStateProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MachineStateProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void enter() = 0;
    virtual void update(float deltaSeconds) = 0;
    virtual void exit() = 0;

  protected:
    MachineStateProvider() = default;

  private:
    static HaylenResult enterEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MachineStateClient::kName, "enter", {}}, [&] { static_cast<MachineStateProvider*>(self)->enter(); });
    }

    static HaylenResult updateEntry(void* self, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MachineStateClient::kName, "update", {}}, [&] { static_cast<MachineStateProvider*>(self)->update(deltaSeconds); });
    }

    static HaylenResult exitEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MachineStateClient::kName, "exit", {}}, [&] { static_cast<MachineStateProvider*>(self)->exit(); });
    }

    [[nodiscard]] static const HaylenAiMachineStateTable& getTable() noexcept {
        static constexpr HaylenAiMachineStateTable table{.enter = &MachineStateProvider::enterEntry, .update = &MachineStateProvider::updateEntry, .exit = &MachineStateProvider::exitEntry};
        return table;
    }
};

} // namespace haylen::ai
