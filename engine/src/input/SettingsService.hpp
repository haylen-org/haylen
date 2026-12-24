#pragma once

#include <map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/input/InputDevice.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/SettingsClient.hpp"
#include "haylen/input/SettingsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class Input;
class PointerEmulation;
} // namespace haylen::input

namespace haylen::input {

// The provider of `haylen.input.Settings`, which adds the settings that plugins change to those of the input of the player, until they are removed or their owners end.
class SettingsService final : public input::SettingsProvider {
  public:
    SettingsService(input::Input& target, const input::PointerEmulation& pointers) noexcept : input(target), emulation(pointers) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the settings and which knows whether the gestures of the engine run, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(const input::SettingsClient::Values& values, HaylenOwner owner) override;
    void remove(HaylenHandle values) override;
    [[nodiscard]] input::SettingsClient::Values getValues() noexcept override;
    [[nodiscard]] input::InputDevice getLastDevice() noexcept override;

  private:
    [[nodiscard]] static input::Settings read(const input::SettingsClient::Values& values) noexcept;

    input::Input& input;
    const input::PointerEmulation& emulation;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::input
