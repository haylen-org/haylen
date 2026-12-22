#include "runtime/openxr/Actions.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "gpu/openxr/Results.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/xr/Session.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

Actions::Actions(const Instance& instance, XrSession session) {
    for (std::size_t index = 0; index < hands.size(); ++index) {
        hands[index].path = instance.toPath(Profiles::kHands[index]);
    }

    makeActions(instance);
    suggest(instance);

    const XrActionSet attached = set.get();
    const XrSessionActionSetsAttachInfo attach{.type = XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO, .next = nullptr, .countActionSets = 1, .actionSets = &attached};
    gpu::openxr::Results::check(xrAttachSessionActionSets(session, &attach), "attach the actions of the controllers");

    for (Hand& hand : hands) {
        XrActionSpaceCreateInfo info{.type = XR_TYPE_ACTION_SPACE_CREATE_INFO, .next = nullptr, .action = find(Profiles::kGrip), .subactionPath = hand.path, .poseInActionSpace = Conversions::kIdentity};
        XrSpace grip = XR_NULL_HANDLE;
        gpu::openxr::Results::check(xrCreateActionSpace(session, &info, &grip), "make the space of a grip");
        hand.grip = Handle<XrSpace, &xrDestroySpace>(grip);

        info.action = find(Profiles::kAim);
        XrSpace aim = XR_NULL_HANDLE;
        gpu::openxr::Results::check(xrCreateActionSpace(session, &info, &aim), "make the space of an aim");
        hand.aim = Handle<XrSpace, &xrDestroySpace>(aim);
    }
}

// Every action reads both hands, so each source of input reads the actions of its own hand.
void Actions::makeActions(const Instance& instance) {
    XrActionSetCreateInfo setInfo{.type = XR_TYPE_ACTION_SET_CREATE_INFO, .next = nullptr, .actionSetName = {}, .localizedActionSetName = {}, .priority = 0};
    std::memcpy(setInfo.actionSetName, "haylen", sizeof("haylen"));
    std::memcpy(setInfo.localizedActionSetName, "Haylen", sizeof("Haylen"));
    XrActionSet made = XR_NULL_HANDLE;
    gpu::openxr::Results::check(xrCreateActionSet(instance.get(), &setInfo, &made), "make the actions of the controllers");
    set = Handle<XrActionSet, &xrDestroyActionSet>(made);

    const std::array paths{hands[0].path, hands[1].path};
    for (std::size_t index = 0; index < Profiles::kActions.size(); ++index) {
        const Profiles::Action& action = Profiles::kActions[index];
        XrActionCreateInfo info{.type = XR_TYPE_ACTION_CREATE_INFO, .next = nullptr, .actionName = {}, .actionType = action.type, .countSubactionPaths = static_cast<std::uint32_t>(paths.size()), .subactionPaths = paths.data(), .localizedActionName = {}};
        std::memcpy(info.actionName, action.name.data(), action.name.size());
        std::memcpy(info.localizedActionName, action.label.data(), action.label.size());
        gpu::openxr::Results::check(xrCreateAction(set.get(), &info, &actions[index]), "make the action \"" + std::string(action.name) + "\" of the controllers");
    }
}

void Actions::suggest(const Instance& instance) const {
    std::vector<XrActionSuggestedBinding> suggested;
    for (const Profiles::Profile& profile : Profiles::kProfiles) {
        suggested.clear();
        for (const Profiles::Binding& binding : profile.bindings) {
            const std::array chosen{binding.left, binding.right};
            for (std::size_t hand = 0; hand < chosen.size(); ++hand) {
                if (chosen[hand]) {
                    const std::string path = std::string(Profiles::kHands[hand]) + "/" + std::string(binding.path);
                    suggested.push_back({.action = find(binding.action), .binding = instance.toPath(path)});
                }
            }
        }

        const XrInteractionProfileSuggestedBinding info{
            .type = XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING,
            .next = nullptr,
            .interactionProfile = instance.toPath(profile.path),
            .countSuggestedBindings = static_cast<std::uint32_t>(suggested.size()),
            .suggestedBindings = suggested.data(),
        };
        gpu::openxr::Results::check(xrSuggestInteractionProfileBindings(instance.get(), &info), "take the bindings of the controllers \"" + std::string(profile.name) + "\"");
    }
}

void Actions::readProfiles(const Instance& instance, XrSession session) {
    for (Hand& hand : hands) {
        XrInteractionProfileState state{.type = XR_TYPE_INTERACTION_PROFILE_STATE, .next = nullptr, .interactionProfile = XR_NULL_PATH};
        gpu::openxr::Results::check(xrGetCurrentInteractionProfile(session, hand.path, &state), "tell which controllers the person holds");
        hand.profile = state.interactionProfile == XR_NULL_PATH ? std::string() : std::string(Profiles::findName(instance.toText(state.interactionProfile)));
    }
}

// A session without the focus gets no input, so its sources leave until the focus comes back.
void Actions::read(XrSession session, XrSpace space, XrTime time, bool focused) {
    sources.clear();
    aims = {};
    if (!focused) {
        return;
    }

    const XrActiveActionSet active{.actionSet = set.get(), .subactionPath = XR_NULL_PATH};
    const XrActionsSyncInfo sync{.type = XR_TYPE_ACTIONS_SYNC_INFO, .next = nullptr, .countActiveActionSets = 1, .activeActionSets = &active};
    gpu::openxr::Results::check(xrSyncActions(session, &sync), "read the controllers");

    for (std::size_t index = 0; index < hands.size(); ++index) {
        const Hand& hand = hands[index];
        if (hand.profile.empty()) {
            continue;
        }

        haylen::xr::SessionClient::InputSource source;
        source.id = index + 1;
        source.handedness = Profiles::kHandedness[index];
        source.targetRayMode = haylen::xr::SessionClient::TargetRayMode::TrackedPointer;
        source.aim = locate(hand.aim.get(), space, time);
        source.grip = locate(hand.grip.get(), space, time);
        source.hasGrip = source.grip.tracked;
        source.trigger = readFloat(session, Profiles::kTrigger, hand.path);
        source.squeeze = readFloat(session, Profiles::kSqueeze, hand.path);
        const XrVector2f thumbstick = readVector(session, Profiles::kThumbstick, hand.path);
        const XrVector2f touchpad = readVector(session, Profiles::kTouchpad, hand.path);
        source.thumbstick = {thumbstick.x, thumbstick.y};
        source.touchpad = {touchpad.x, touchpad.y};

        const auto bit = [&](std::string_view name, std::uint32_t value) { return readBoolean(session, name, hand.path) ? value : 0U; };
        source.buttons = (source.trigger > kPressed ? haylen::xr::Session::kTrigger : 0U) | (source.squeeze > kPressed ? haylen::xr::Session::kSqueeze : 0U);
        source.buttons |= bit(Profiles::kTouchpadClick, haylen::xr::Session::kTouchpad) | bit(Profiles::kThumbstickClick, haylen::xr::Session::kThumbstick);
        source.buttons |= bit(Profiles::kPrimary, haylen::xr::Session::kPrimary) | bit(Profiles::kSecondary, haylen::xr::Session::kSecondary) | bit(Profiles::kMenu, haylen::xr::Session::kMenu);
        source.touches = bit(Profiles::kTriggerTouch, haylen::xr::Session::kTrigger) | bit(Profiles::kTouchpadTouch, haylen::xr::Session::kTouchpad) | bit(Profiles::kThumbstickTouch, haylen::xr::Session::kThumbstick);
        source.touches |= bit(Profiles::kPrimaryTouch, haylen::xr::Session::kPrimary) | bit(Profiles::kSecondaryTouch, haylen::xr::Session::kSecondary);
        source.hand = false;
        aims[index] = source.aim;
        sources.push_back(source);
    }
}

std::string_view Actions::getProfile(std::uint32_t index) const {
    if (index >= sources.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of OpenXR has no source of input " + std::to_string(index) + ".");
    }

    return hands[sources[index].id - 1].profile;
}

void Actions::pulse(XrSession session, std::uint64_t input, float strength, float seconds) const {
    if (!(strength >= 0.0F && strength <= 1.0F) || !(seconds >= 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A pulse of a source of input of OpenXR needs a strength from 0 to 1 and seconds of 0 or more.");
    }

    const auto found = std::ranges::find(sources, input, &haylen::xr::SessionClient::InputSource::id);
    if (found == sources.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no source of input " + std::to_string(input) + ".");
    }

    const XrHapticActionInfo info{.type = XR_TYPE_HAPTIC_ACTION_INFO, .next = nullptr, .action = find(Profiles::kHaptic), .subactionPath = hands[input - 1].path};
    if (strength == 0.0F) {
        gpu::openxr::Results::check(xrStopHapticFeedback(session, &info), "stop the motor of a controller");
        return;
    }

    const XrHapticVibration vibration{.type = XR_TYPE_HAPTIC_VIBRATION, .next = nullptr, .duration = Conversions::toDuration(seconds), .frequency = XR_FREQUENCY_UNSPECIFIED, .amplitude = strength};
    gpu::openxr::Results::check(xrApplyHapticFeedback(session, &info, reinterpret_cast<const XrHapticBaseHeader*>(&vibration)), "run the motor of a controller");
}

XrAction Actions::find(std::string_view name) const {
    return actions[Profiles::findAction(name)];
}

float Actions::readFloat(XrSession session, std::string_view name, XrPath hand) const {
    const XrActionStateGetInfo info{.type = XR_TYPE_ACTION_STATE_GET_INFO, .next = nullptr, .action = find(name), .subactionPath = hand};
    XrActionStateFloat state{.type = XR_TYPE_ACTION_STATE_FLOAT, .next = nullptr, .currentState = 0.0F, .changedSinceLastSync = XR_FALSE, .lastChangeTime = 0, .isActive = XR_FALSE};
    gpu::openxr::Results::check(xrGetActionStateFloat(session, &info, &state), "read a trigger of a controller");
    return state.isActive == XR_TRUE ? state.currentState : 0.0F;
}

bool Actions::readBoolean(XrSession session, std::string_view name, XrPath hand) const {
    const XrActionStateGetInfo info{.type = XR_TYPE_ACTION_STATE_GET_INFO, .next = nullptr, .action = find(name), .subactionPath = hand};
    XrActionStateBoolean state{.type = XR_TYPE_ACTION_STATE_BOOLEAN, .next = nullptr, .currentState = XR_FALSE, .changedSinceLastSync = XR_FALSE, .lastChangeTime = 0, .isActive = XR_FALSE};
    gpu::openxr::Results::check(xrGetActionStateBoolean(session, &info, &state), "read a button of a controller");
    return state.isActive == XR_TRUE && state.currentState == XR_TRUE;
}

XrVector2f Actions::readVector(XrSession session, std::string_view name, XrPath hand) const {
    const XrActionStateGetInfo info{.type = XR_TYPE_ACTION_STATE_GET_INFO, .next = nullptr, .action = find(name), .subactionPath = hand};
    XrActionStateVector2f state{.type = XR_TYPE_ACTION_STATE_VECTOR2F, .next = nullptr, .currentState = {.x = 0.0F, .y = 0.0F}, .changedSinceLastSync = XR_FALSE, .lastChangeTime = 0, .isActive = XR_FALSE};
    gpu::openxr::Results::check(xrGetActionStateVector2f(session, &info, &state), "read a stick of a controller");
    return state.isActive == XR_TRUE ? state.currentState : XrVector2f{};
}

haylen::xr::SessionClient::Location Actions::locate(XrSpace target, XrSpace space, XrTime time) {
    XrSpaceLocation location{.type = XR_TYPE_SPACE_LOCATION, .next = nullptr, .locationFlags = 0, .pose = Conversions::kIdentity};
    gpu::openxr::Results::check(xrLocateSpace(target, space, time, &location), "locate a controller");
    return Conversions::toLocation(location.locationFlags, location.pose);
}

} // namespace haylen::platform::openxr
