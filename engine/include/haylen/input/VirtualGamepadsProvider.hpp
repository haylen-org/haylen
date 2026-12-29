// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `404a9a254bb2ee1a7ed216c2c41b1ad3f06ac12e031a655f42009e252af3ab44`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.VirtualGamepads`, whose object fills the table of the contract with the functions of the class.
class VirtualGamepadsProvider {
  public:
    virtual ~VirtualGamepadsProvider() = default;

    VirtualGamepadsProvider(const VirtualGamepadsProvider&) = delete;
    VirtualGamepadsProvider& operator=(const VirtualGamepadsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VirtualGamepadsClient getClient() noexcept {
        return VirtualGamepadsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VirtualGamepadsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VirtualGamepadsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] VirtualGamepadsClient getInner() const noexcept {
        return VirtualGamepadsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(VirtualGamepadClient gamepad, const VirtualGamepadsClient::Description& description, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle gamepad) = 0;
    virtual void write(HaylenHandle gamepad, const VirtualGamepadsClient::State& state) = 0;
    [[nodiscard]] virtual std::uint32_t getGamepad(HaylenHandle gamepad) = 0;

  protected:
    VirtualGamepadsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject gamepad, const HaylenInputVirtualGamepadsDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VirtualGamepadsClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_INPUT_VIRTUAL_GAMEPADS_DESCRIPTION_TYPE, "haylen.input.VirtualGamepads.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<VirtualGamepadsProvider*>(self)->getKnownChains(), VirtualGamepadsClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<VirtualGamepadClient>(gamepad, VirtualGamepadsClient::kName, "add", "gamepad");
            haylen::core::ContractArguments::requireOwner(owner, VirtualGamepadsClient::kName, "add", "owner");
            *result = static_cast<VirtualGamepadsProvider*>(self)->add(VirtualGamepadClient(gamepad), VirtualGamepadsClient::Description::fromC(*description), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle gamepad, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VirtualGamepadsClient::kName, "remove", {}}, [&] { static_cast<VirtualGamepadsProvider*>(self)->remove(gamepad); });
    }

    static HaylenResult writeEntry(void* self, HaylenHandle gamepad, const HaylenInputVirtualGamepadsState* state, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, VirtualGamepadsClient::kName, "write", {{state == nullptr ? nullptr : &state->header, HAYLEN_INPUT_VIRTUAL_GAMEPADS_STATE_TYPE, "haylen.input.VirtualGamepads.State"}}}, [&] {
            haylen::core::ContractChain::requireKnown(state->header.next, static_cast<VirtualGamepadsProvider*>(self)->getKnownChains(), VirtualGamepadsClient::kName, "write");
            static_cast<VirtualGamepadsProvider*>(self)->write(gamepad, VirtualGamepadsClient::State::fromC(*state));
        });
        // clang-format on
    }

    static HaylenResult getGamepadEntry(void* self, HaylenHandle gamepad, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VirtualGamepadsClient::kName, "getGamepad", {}}, [&] { *result = static_cast<VirtualGamepadsProvider*>(self)->getGamepad(gamepad); });
    }

    [[nodiscard]] static const HaylenInputVirtualGamepadsTable& getTable() noexcept {
        static constexpr HaylenInputVirtualGamepadsTable table{.add = &VirtualGamepadsProvider::addEntry, .remove = &VirtualGamepadsProvider::removeEntry, .write = &VirtualGamepadsProvider::writeEntry, .getGamepad = &VirtualGamepadsProvider::getGamepadEntry};
        return table;
    }
};

} // namespace haylen::input
