// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fd4fecc4c03f338b6433759d91bf7a9396491e23bcd371af2699269e066b971f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/GamepadsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Gamepads`, whose object fills the table of the contract with the functions of the class.
class GamepadsProvider {
  public:
    virtual ~GamepadsProvider() = default;

    GamepadsProvider(const GamepadsProvider&) = delete;
    GamepadsProvider& operator=(const GamepadsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GamepadsClient getClient() noexcept {
        return GamepadsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GamepadsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GamepadsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual GamepadsClient::Pads poll() noexcept = 0;
    virtual void setMotion(std::span<const bool> sensors) noexcept = 0;
    virtual void rumble(std::uint32_t slot, float low, float high, float seconds) noexcept = 0;

  protected:
    GamepadsProvider() = default;

  private:
    static void pollEntry(void* self, HaylenPlatformGamepadsPads* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GamepadsClient::kName, "poll", {}}, [&]() noexcept { *result = GamepadsClient::Pads::toC(static_cast<GamepadsProvider*>(self)->poll()); });
    }

    static void setMotionEntry(void* self, const bool* sensors, size_t sensorsCount) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GamepadsClient::kName, "setMotion", {}}, [&]() noexcept { static_cast<GamepadsProvider*>(self)->setMotion(sensorsCount == 0 ? std::span<const bool>() : std::span<const bool>(sensors, sensorsCount)); });
    }

    static void rumbleEntry(void* self, uint32_t slot, float low, float high, float seconds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GamepadsClient::kName, "rumble", {}}, [&]() noexcept { static_cast<GamepadsProvider*>(self)->rumble(slot, low, high, seconds); });
    }

    [[nodiscard]] static const HaylenPlatformGamepadsTable& getTable() noexcept {
        static constexpr HaylenPlatformGamepadsTable table{.poll = &GamepadsProvider::pollEntry, .setMotion = &GamepadsProvider::setMotionEntry, .rumble = &GamepadsProvider::rumbleEntry};
        return table;
    }
};

} // namespace haylen::platform
