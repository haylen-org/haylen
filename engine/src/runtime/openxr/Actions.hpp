#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "runtime/openxr/Handle.hpp"
#include "runtime/openxr/Instance.hpp"
#include "runtime/openxr/Profiles.hpp"

namespace haylen::platform::openxr {

// The action set of the engine in a session, with the actions of `Profiles` for both hands, the bindings that it suggests for every profile and the spaces of the grip and the aim of each hand. Each hand that holds a controller of a known profile is a source of input, 1 for the left one and 2 for the right one, whose buttons, triggers, sticks and touches follow the standard mapping of XR controllers. Beside it, the action set of the app holds one action for each action of the app that the request of the session binds to the controls of the hands, named for people by the name of the action of the app, with its bindings suggested for every profile that has their controls, so the screens of the runtime let the person move it to another button.
class Actions final {
  public:
    // Makes the action sets, suggests the bindings of every profile and attaches the sets to the session. Throws `std::runtime_error` with a sentence for a runtime that refuses them.
    Actions(const Instance& instance, XrSession session, std::span<const haylen::xr::RuntimeClient::ActionBinding> bindings);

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

    // The actions of the app, in the order of the request, with their states at the moment that the frame shows, at rest while the session has no focus.
    [[nodiscard]] std::uint32_t getAppActionCount() const noexcept {
        return static_cast<std::uint32_t>(appActions.size());
    }

    // Throws `core::ContractError` for an index that names no action of the app.
    [[nodiscard]] std::string_view getAppActionName(std::uint32_t index) const;
    [[nodiscard]] haylen::xr::SessionClient::ActionState getAppActionState(std::uint32_t index) const;

    // Runs the motor of the controller of a source of input. Throws `core::ContractError` for a source that the session does not have.
    void pulse(XrSession session, std::uint64_t input, float strength, float seconds) const;

  private:
    // What the engine reads of one hand.
    struct Hand {
        XrPath path = XR_NULL_PATH;
        Handle<XrSpace, &xrDestroySpace> grip;
        Handle<XrSpace, &xrDestroySpace> aim;
        std::string profile;

        // The id of the source of input that the controller in the hand is, 0 before the first one.
        std::uint64_t source = 0;

        // Where the runtime saw the grip and the aim last.
        haylen::xr::SessionClient::Pose gripPose;
        haylen::xr::SessionClient::Pose aimPose;
    };

    // An action of the app, which reads both hands as one.
    struct AppAction {
        std::string name;
        XrActionType type = XR_ACTION_TYPE_FLOAT_INPUT;
        XrAction action = XR_NULL_HANDLE;
        haylen::xr::SessionClient::ActionState state{};
    };

    // A binding of an action of the app to the input of the engine action that reads a control of one hand, which every profile with that input suggests.
    struct AppBinding {
        std::size_t action = 0;
        std::size_t hand = 0;
        std::string_view input;
        [[nodiscard]] bool operator==(const AppBinding&) const = default;
    };

    void makeActions(const Instance& instance);
    void makeAppActions(const Instance& instance, std::span<const haylen::xr::RuntimeClient::ActionBinding> bindings);
    void suggest(const Instance& instance) const;
    void readAppActions(XrSession session);
    [[nodiscard]] const AppAction& findAppAction(std::uint32_t index) const;
    [[nodiscard]] XrAction find(std::string_view name) const;
    [[nodiscard]] float readFloat(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] bool readBoolean(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] XrVector2f readVector(XrSession session, std::string_view name, XrPath hand) const;
    [[nodiscard]] static haylen::xr::SessionClient::Location locate(XrSpace target, XrSpace space, XrTime time, const haylen::xr::SessionClient::Pose& last);

    // A trigger and a squeeze are down past half their travel, as the standard mapping of XR controllers presses them.
    static constexpr float kPressed = 0.5F;

    Handle<XrActionSet, &xrDestroyActionSet> set;
    std::array<XrAction, Profiles::kActions.size()> actions{};
    Handle<XrActionSet, &xrDestroyActionSet> appSet;
    std::vector<AppAction> appActions;
    std::vector<AppBinding> appBindings;
    std::array<Hand, 2> hands;
    std::uint64_t lastSource = 0;
    std::vector<haylen::xr::SessionClient::InputSource> sources;
    std::array<haylen::xr::SessionClient::Location, 2> aims{};
};

} // namespace haylen::platform::openxr
