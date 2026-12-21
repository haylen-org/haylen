#pragma once

#include <cstdint>

#include "haylen/input/DeviceProvider.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The input device of a source of input of a session, which runs the rumble that the app asks the device for through the motor of the source.
class InputDevice final : public input::DeviceProvider {
  public:
    InputDevice(const SessionClient& owner, std::uint64_t source) noexcept : session(owner), id(source) {}

    [[nodiscard]] std::uint64_t getSource() const noexcept {
        return id;
    }

    void rumble(float low, float high, float seconds) override;

  private:
    const SessionClient& session;
    std::uint64_t id;
};

} // namespace haylen::xr
