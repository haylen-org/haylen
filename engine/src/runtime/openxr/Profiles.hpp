#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/xr/SessionClient.hpp"

namespace haylen::platform::openxr {

// The actions that the engine reads of the controllers of OpenXR and the interaction profiles that it suggests them for, so every controller that a runtime knows maps to the buttons, triggers, sticks and touches of the standard mapping of XR controllers. Each profile binds the actions to the inputs of its controllers in each hand, which a runtime maps to the controllers that the person holds, and names the profile by the name that the input layouts of the engine take, such as `oculus-touch`.
class Profiles final {
  public:
    // An action of the action set of the engine, by its name in OpenXR, its name for people and its type.
    struct Action {
        std::string_view name;
        std::string_view label;
        XrActionType type;
    };

    // An input or an output of a controller that an action reads or drives, by its path under the hand, in the hands that have it.
    struct Binding {
        std::string_view action;
        std::string_view path;
        bool left;
        bool right;
    };

    // A control of the input devices of the hands, by its name in the layouts `xrLeftHand` and `xrRightHand`, and the action of the engine that reads it.
    struct Control {
        std::string_view name;
        std::string_view action;
    };

    // An interaction profile of OpenXR with the name of its controllers in the engine and the bindings of the actions to them.
    struct Profile {
        std::string_view path;
        std::string_view name;
        std::span<const Binding> bindings;
    };

    static constexpr std::string_view kGrip = "grip";
    static constexpr std::string_view kAim = "aim";
    static constexpr std::string_view kHaptic = "haptic";
    static constexpr std::string_view kTrigger = "trigger";
    static constexpr std::string_view kTriggerTouch = "trigger-touch";
    static constexpr std::string_view kSqueeze = "squeeze";
    static constexpr std::string_view kThumbstick = "thumbstick";
    static constexpr std::string_view kThumbstickClick = "thumbstick-click";
    static constexpr std::string_view kThumbstickTouch = "thumbstick-touch";
    static constexpr std::string_view kTouchpad = "touchpad";
    static constexpr std::string_view kTouchpadClick = "touchpad-click";
    static constexpr std::string_view kTouchpadTouch = "touchpad-touch";
    static constexpr std::string_view kPrimary = "primary";
    static constexpr std::string_view kPrimaryTouch = "primary-touch";
    static constexpr std::string_view kSecondary = "secondary";
    static constexpr std::string_view kSecondaryTouch = "secondary-touch";
    static constexpr std::string_view kMenu = "menu";

    static constexpr std::array<Action, 17> kActions{{
        {kGrip, "Grip", XR_ACTION_TYPE_POSE_INPUT},
        {kAim, "Aim", XR_ACTION_TYPE_POSE_INPUT},
        {kHaptic, "Haptic", XR_ACTION_TYPE_VIBRATION_OUTPUT},
        {kTrigger, "Trigger", XR_ACTION_TYPE_FLOAT_INPUT},
        {kTriggerTouch, "Trigger touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kSqueeze, "Squeeze", XR_ACTION_TYPE_FLOAT_INPUT},
        {kThumbstick, "Thumbstick", XR_ACTION_TYPE_VECTOR2F_INPUT},
        {kThumbstickClick, "Thumbstick click", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kThumbstickTouch, "Thumbstick touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kTouchpad, "Touchpad", XR_ACTION_TYPE_VECTOR2F_INPUT},
        {kTouchpadClick, "Touchpad click", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kTouchpadTouch, "Touchpad touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kPrimary, "Primary button", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kPrimaryTouch, "Primary button touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kSecondary, "Secondary button", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kSecondaryTouch, "Secondary button touch", XR_ACTION_TYPE_BOOLEAN_INPUT},
        {kMenu, "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT},
    }};

    static constexpr std::array<Control, 14> kControls{{
        {"trigger", kTrigger},
        {"squeeze", kSqueeze},
        {"thumbstick", kThumbstick},
        {"touchpad", kTouchpad},
        {"thumbstickPress", kThumbstickClick},
        {"touchpadPress", kTouchpadClick},
        {"primary", kPrimary},
        {"secondary", kSecondary},
        {"menu", kMenu},
        {"triggerTouch", kTriggerTouch},
        {"thumbstickTouch", kThumbstickTouch},
        {"touchpadTouch", kTouchpadTouch},
        {"primaryTouch", kPrimaryTouch},
        {"secondaryTouch", kSecondaryTouch},
    }};

    static constexpr std::array<Binding, 5> kSimple{{
        {kGrip, "input/grip/pose", true, true},
        {kAim, "input/aim/pose", true, true},
        {kHaptic, "output/haptic", true, true},
        {kTrigger, "input/select/click", true, true},
        {kMenu, "input/menu/click", true, true},
    }};

    static constexpr std::array<Binding, 18> kTouch{{
        {kGrip, "input/grip/pose", true, true},
        {kAim, "input/aim/pose", true, true},
        {kHaptic, "output/haptic", true, true},
        {kTrigger, "input/trigger/value", true, true},
        {kTriggerTouch, "input/trigger/touch", true, true},
        {kSqueeze, "input/squeeze/value", true, true},
        {kThumbstick, "input/thumbstick", true, true},
        {kThumbstickClick, "input/thumbstick/click", true, true},
        {kThumbstickTouch, "input/thumbstick/touch", true, true},
        {kPrimary, "input/x/click", true, false},
        {kPrimaryTouch, "input/x/touch", true, false},
        {kSecondary, "input/y/click", true, false},
        {kSecondaryTouch, "input/y/touch", true, false},
        {kMenu, "input/menu/click", true, false},
        {kPrimary, "input/a/click", false, true},
        {kPrimaryTouch, "input/a/touch", false, true},
        {kSecondary, "input/b/click", false, true},
        {kSecondaryTouch, "input/b/touch", false, true},
    }};

    static constexpr std::array<Binding, 15> kIndex{{
        {kGrip, "input/grip/pose", true, true},
        {kAim, "input/aim/pose", true, true},
        {kHaptic, "output/haptic", true, true},
        {kTrigger, "input/trigger/value", true, true},
        {kTriggerTouch, "input/trigger/touch", true, true},
        {kSqueeze, "input/squeeze/value", true, true},
        {kThumbstick, "input/thumbstick", true, true},
        {kThumbstickClick, "input/thumbstick/click", true, true},
        {kThumbstickTouch, "input/thumbstick/touch", true, true},
        {kTouchpad, "input/trackpad", true, true},
        {kTouchpadTouch, "input/trackpad/touch", true, true},
        {kPrimary, "input/a/click", true, true},
        {kPrimaryTouch, "input/a/touch", true, true},
        {kSecondary, "input/b/click", true, true},
        {kSecondaryTouch, "input/b/touch", true, true},
    }};

    static constexpr std::array<Binding, 9> kVive{{
        {kGrip, "input/grip/pose", true, true},
        {kAim, "input/aim/pose", true, true},
        {kHaptic, "output/haptic", true, true},
        {kTrigger, "input/trigger/value", true, true},
        {kSqueeze, "input/squeeze/click", true, true},
        {kTouchpad, "input/trackpad", true, true},
        {kTouchpadClick, "input/trackpad/click", true, true},
        {kTouchpadTouch, "input/trackpad/touch", true, true},
        {kMenu, "input/menu/click", true, true},
    }};

    static constexpr std::array<Binding, 11> kMixedReality{{
        {kGrip, "input/grip/pose", true, true},
        {kAim, "input/aim/pose", true, true},
        {kHaptic, "output/haptic", true, true},
        {kTrigger, "input/trigger/value", true, true},
        {kSqueeze, "input/squeeze/click", true, true},
        {kThumbstick, "input/thumbstick", true, true},
        {kThumbstickClick, "input/thumbstick/click", true, true},
        {kTouchpad, "input/trackpad", true, true},
        {kTouchpadClick, "input/trackpad/click", true, true},
        {kTouchpadTouch, "input/trackpad/touch", true, true},
        {kMenu, "input/menu/click", true, true},
    }};

    static constexpr std::array<Profile, 5> kProfiles{{
        {"/interaction_profiles/khr/simple_controller", "generic-trigger", kSimple},
        {"/interaction_profiles/oculus/touch_controller", "oculus-touch", kTouch},
        {"/interaction_profiles/valve/index_controller", "valve-index", kIndex},
        {"/interaction_profiles/htc/vive_controller", "htc-vive", kVive},
        {"/interaction_profiles/microsoft/motion_controller", "microsoft-mixed-reality", kMixedReality},
    }};

    // The paths of the two hands, the left one first, whose order names the sources of input 1 and 2.
    static constexpr std::array<std::string_view, 2> kHands{"/user/hand/left", "/user/hand/right"};
    static constexpr std::array<haylen::xr::SessionClient::Handedness, 2> kHandedness{haylen::xr::SessionClient::Handedness::Left, haylen::xr::SessionClient::Handedness::Right};

    // The name of the controllers of an interaction profile, or the path itself for a profile that the engine suggests no bindings for.
    [[nodiscard]] static std::string_view findName(std::string_view path) noexcept;

    // The index of an action in `kActions`, or the count of actions for a name that is no action.
    [[nodiscard]] static std::size_t findAction(std::string_view name) noexcept;

    // The action of the engine that reads a control of the hands, or an empty name for a name that is no control.
    [[nodiscard]] static std::string_view findControlAction(std::string_view control) noexcept;
};

} // namespace haylen::platform::openxr
