#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/xr/SessionClient.hpp"
#include "runtime/openxr/Handle.hpp"
#include "runtime/openxr/Instance.hpp"
#include "runtime/openxr/Profiles.hpp"

namespace haylen::platform::openxr {

// The action set of the engine in a session, with the actions of `Profiles` for both hands, the bindings that it suggests for every profile and the spaces of the grip and the aim of each hand. Each hand that holds a controller of a known profile is a source of input, 1 for the left one and 2 for the right one, whose buttons, triggers, sticks and touches follow the standard mapping of XR controllers.
class Actions final {
  public:
    // Makes the action set, suggests the bindings of every profile and attaches the set to the session. Throws `std::runtime_error` with a sentence for a runtime that refuses them.
    Actions(const Instance& instance, XrSession session);

    // Reads the actions at the moment that the frame shows, in the space of the session, which the runtime gives only while the session has the focus.
    void read(XrSession session, XrSpace space, XrTime time, bool focused);

    // Reads which profile each hand holds, as the runtime tells when the person picks up or puts down a controller.
    void readProfiles(const Instance& instance, XrSession session);

    [[nodiscard]] std::span<const haylen::xr::SessionClient::InputSource> getSources() const noexcept {
        return sources;
    }

    [[nodiscard]] std::string_view getProfile(std::uint32_t index) const;

    // The aim of each hand, the left one first, which the hands of hand tracking take.
    [[nodiscard]] const std::array<haylen::xr::SessionClient::Location, 2>& getAims() const noexcept {
        return aims;
    }

    // Runs the motor of the controller of a source of input. Throws `core::ContractError` for a source that the session does not have.
    void pulse(XrSession session, std::uint64_t input, float strength, float seconds) const;

  private:
    // What the engine reads of one hand.
    struct Hand {
        XrPath path = XR_NULL_PATH;
        Handle<XrSpace, &xrDestroySpace> grip;
        Handle<XrSpace, &xrDestroySpace> aim;
        std::string profile;
    };

    void makeActions(const Instance& instance);
    void suggest(const Instance& instance) const;
    [[nodiscard]] XrAction find(std::string_view name) const;
    [[nodiscard]] float readFloat(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] bool readBoolean(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] XrVector2f readVector(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] static haylen::xr::SessionClient::Location locate(XrSpace target, XrSpace space, XrTime time);

    // A trigger and a squeeze are down past half their travel, as the standard mapping of XR controllers presses them.
    static constexpr float kPressed = 0.5F;

    Handle<XrActionSet, &xrDestroyActionSet> set;
    std::array<XrAction, Profiles::kActions.size()> actions{};
    std::array<Hand, 2> hands;
    std::vector<haylen::xr::SessionClient::InputSource> sources;
    std::array<haylen::xr::SessionClient::Location, 2> aims{};
};

} // namespace haylen::platform::openxr
