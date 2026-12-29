// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `2706b86deda803ff33f44d91242ca99e90d7b8e82e61a6f678d5efd5cf1a5e8e`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The input of the player, which the built-in plugin `haylen.input` provides: the devices that plugins add, such as a wheel, a pedal, a pen or a controller of a port, each with the controls that the paths of the input name, such as `<wheel>/steer`, and the filters that take input before the UI and the app read it, the recognizers of gestures, the sets of the glyphs of the controls, the action maps with the recordings of their steps, the settings of the input, and the users of a local multiplayer app with the devices that each one holds.

// What a control of a device reports, which says how many numbers of its value it uses.
enum HaylenInputControlKind { HAYLEN_INPUT_CONTROL_KIND_BUTTON = 0, HAYLEN_INPUT_CONTROL_KIND_AXIS = 1, HAYLEN_INPUT_CONTROL_KIND_VECTOR2 = 2, HAYLEN_INPUT_CONTROL_KIND_VECTOR3 = 3 };

// The kind of an input of the player that a filter receives.
enum HaylenInputEventType { HAYLEN_INPUT_EVENT_TYPE_KEY_DOWN = 0, HAYLEN_INPUT_EVENT_TYPE_KEY_UP = 1, HAYLEN_INPUT_EVENT_TYPE_CHARACTER = 2, HAYLEN_INPUT_EVENT_TYPE_MOUSE_DOWN = 3, HAYLEN_INPUT_EVENT_TYPE_MOUSE_UP = 4, HAYLEN_INPUT_EVENT_TYPE_MOUSE_MOVE = 5, HAYLEN_INPUT_EVENT_TYPE_MOUSE_SCROLL = 6, HAYLEN_INPUT_EVENT_TYPE_MOUSE_ENTER = 7, HAYLEN_INPUT_EVENT_TYPE_MOUSE_LEAVE = 8, HAYLEN_INPUT_EVENT_TYPE_TOUCH_BEGAN = 9, HAYLEN_INPUT_EVENT_TYPE_TOUCH_MOVED = 10, HAYLEN_INPUT_EVENT_TYPE_TOUCH_ENDED = 11, HAYLEN_INPUT_EVENT_TYPE_TOUCH_CANCELLED = 12, HAYLEN_INPUT_EVENT_TYPE_ROTARY = 13 };

// What a listener of an action map hears of an action.
enum HaylenInputActionEvent { HAYLEN_INPUT_ACTION_EVENT_PRESSED = 0, HAYLEN_INPUT_ACTION_EVENT_RELEASED = 1 };

// Where a finger is in its touch.
enum HaylenInputTouchPhase { HAYLEN_INPUT_TOUCH_PHASE_BEGAN = 0, HAYLEN_INPUT_TOUCH_PHASE_MOVED = 1, HAYLEN_INPUT_TOUCH_PHASE_STATIONARY = 2, HAYLEN_INPUT_TOUCH_PHASE_ENDED = 3, HAYLEN_INPUT_TOUCH_PHASE_CANCELLED = 4 };

// How a gamepad labels its face buttons, by their layout, which glyphs and prompts pick their pictures from, while bindings keep naming the buttons by their place.
enum HaylenInputGamepadLabels { HAYLEN_INPUT_GAMEPAD_LABELS_UNKNOWN = 0, HAYLEN_INPUT_GAMEPAD_LABELS_LETTERS = 1, HAYLEN_INPUT_GAMEPAD_LABELS_SWAPPED_LETTERS = 2, HAYLEN_INPUT_GAMEPAD_LABELS_SHAPES = 3 };

// The kind of device the player used last, which lets an app show matching prompts.
enum HaylenInputInputDevice { HAYLEN_INPUT_INPUT_DEVICE_KEYBOARD_MOUSE = 0, HAYLEN_INPUT_INPUT_DEVICE_TOUCH = 1, HAYLEN_INPUT_INPUT_DEVICE_GAMEPAD = 2 };

// One input of the player, with the positions in the units of the design of the app, or in the points of a display that a plugin provides.
typedef struct HaylenInputFilterInput {
    HaylenStruct header;
    uint32_t type;
    HaylenString key;
    bool repeat;
    bool shift;
    bool control;
    bool alt;
    bool super;
    uint32_t character;
    HaylenString button;
    HaylenVec2 position;
    HaylenVec2 delta;
    HaylenVec2 scroll;
    bool precise;
    float rotation;
    uint64_t touch;
    HaylenString display;
} HaylenInputFilterInput;

// The id of the type of `HaylenInputFilterInput`, the hash of `haylen.input.Filter.Input`.
static const uint64_t HAYLEN_INPUT_FILTER_INPUT_TYPE = 0x9A9966A4914ADAD0ULL;

// What the bindings of an action did in one update.
typedef struct HaylenInputTriggerFrame {
    HaylenStruct header;
    HaylenString action;
    bool bound;
    float boundSeconds;
    float frameSeconds;
    float seconds;
    double memory;
} HaylenInputTriggerFrame;

// The id of the type of `HaylenInputTriggerFrame`, the hash of `haylen.input.Trigger.Frame`.
static const uint64_t HAYLEN_INPUT_TRIGGER_FRAME_TYPE = 0xE0EBA772C16FC8CFULL;

// What the trigger decided.
typedef struct HaylenInputTriggerPress {
    HaylenStruct header;
    bool down;
    double memory;
} HaylenInputTriggerPress;

// The id of the type of `HaylenInputTriggerPress`, the hash of `haylen.input.Trigger.Press`.
static const uint64_t HAYLEN_INPUT_TRIGGER_PRESS_TYPE = 0xDC112DA75E7E11ADULL;

// What a source reads in a frame.
typedef struct HaylenInputActionSourceReading {
    HaylenStruct header;
    float value;
    HaylenVec2 vector;
} HaylenInputActionSourceReading;

// The id of the type of `HaylenInputActionSourceReading`, the hash of `haylen.input.ActionSource.Reading`.
static const uint64_t HAYLEN_INPUT_ACTION_SOURCE_READING_TYPE = 0x8D1CCEC632DAFE91ULL;

// A finger on the screen.
typedef struct HaylenInputRecognizerFinger {
    HaylenStruct header;
    uint64_t id;
    HaylenVec2 position;
    HaylenVec2 start;
    uint32_t phase;
    float duration;
    float travel;
} HaylenInputRecognizerFinger;

// The id of the type of `HaylenInputRecognizerFinger`, the hash of `haylen.input.Recognizer.Finger`.
static const uint64_t HAYLEN_INPUT_RECOGNIZER_FINGER_TYPE = 0x5FFF4EB74063DD49ULL;

// The input of a frame that a recognizer reads.
typedef struct HaylenInputRecognizerFrame {
    HaylenStruct header;
    float seconds;
    const HaylenInputRecognizerFinger* fingers;
    size_t fingersCount;
    bool mouseDown;
    HaylenVec2 mousePosition;
} HaylenInputRecognizerFrame;

// The id of the type of `HaylenInputRecognizerFrame`, the hash of `haylen.input.Recognizer.Frame`.
static const uint64_t HAYLEN_INPUT_RECOGNIZER_FRAME_TYPE = 0xD0A21BBA0BCCE41DULL;

// The control whose glyph a prompt shows.
typedef struct HaylenInputGlyphSetRequest {
    HaylenStruct header;
    HaylenString binding;
    uint32_t gamepad;
    uint32_t labels;
    HaylenString gamepadName;
} HaylenInputGlyphSetRequest;

// The id of the type of `HaylenInputGlyphSetRequest`, the hash of `haylen.input.GlyphSet.Request`.
static const uint64_t HAYLEN_INPUT_GLYPH_SET_REQUEST_TYPE = 0xCC5E2BEA1C291EE1ULL;

// A control of a device.
typedef struct HaylenInputDevicesControl {
    HaylenStruct header;
    HaylenString name;
    uint32_t kind;
} HaylenInputDevicesControl;

// The id of the type of `HaylenInputDevicesControl`, the hash of `haylen.input.Devices.Control`.
static const uint64_t HAYLEN_INPUT_DEVICES_CONTROL_TYPE = 0xF23677F987CAD8F8ULL;

// What a device is and the controls it has.
typedef struct HaylenInputDevicesDescription {
    HaylenStruct header;
    HaylenString layout;
    HaylenString name;
    const HaylenInputDevicesControl* controls;
    size_t controlsCount;
} HaylenInputDevicesDescription;

// The id of the type of `HaylenInputDevicesDescription`, the hash of `haylen.input.Devices.Description`.
static const uint64_t HAYLEN_INPUT_DEVICES_DESCRIPTION_TYPE = 0x64BBACB92229C11BULL;

// The value of one control of a device.
typedef struct HaylenInputDevicesValue {
    HaylenStruct header;
    uint32_t control;
    HaylenVec4 value;
} HaylenInputDevicesValue;

// The id of the type of `HaylenInputDevicesValue`, the hash of `haylen.input.Devices.Value`.
static const uint64_t HAYLEN_INPUT_DEVICES_VALUE_TYPE = 0xAB16A6BAD1F1BFECULL;

// The gamepads that a map reads.
enum HaylenInputActionMapsGamepads { HAYLEN_INPUT_ACTION_MAPS_GAMEPADS_EVERY = 0, HAYLEN_INPUT_ACTION_MAPS_GAMEPADS_ONE = 1, HAYLEN_INPUT_ACTION_MAPS_GAMEPADS_NONE = 2 };

// The devices whose bindings a map reads.
typedef struct HaylenInputActionMapsDevices {
    HaylenStruct header;
    bool keyboard;
    bool mouse;
    uint32_t gamepads;
    uint32_t gamepad;
    bool virtualControls;
    HaylenString virtualPrefix;
} HaylenInputActionMapsDevices;

// The id of the type of `HaylenInputActionMapsDevices`, the hash of `haylen.input.ActionMaps.Devices`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE = 0x111E1D03074CD31CULL;

// A group of actions that turns on and off together.
typedef struct HaylenInputActionMapsContext {
    HaylenStruct header;
    HaylenString name;
    int32_t priority;
    bool enabled;
} HaylenInputActionMapsContext;

// The id of the type of `HaylenInputActionMapsContext`, the hash of `haylen.input.ActionMaps.Context`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_CONTEXT_TYPE = 0x5788577C5F422D70ULL;

// The back and the forward actions of a character that faces right, which the sequences read the other way round while it faces left.
typedef struct HaylenInputActionMapsDirections {
    HaylenStruct header;
    HaylenString back;
    HaylenString forward;
} HaylenInputActionMapsDirections;

// The id of the type of `HaylenInputActionMapsDirections`, the hash of `haylen.input.ActionMaps.Directions`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_DIRECTIONS_TYPE = 0x669602A6D5E2EEA7ULL;

// One action of a list.
typedef struct HaylenInputActionMapsName {
    HaylenStruct header;
    HaylenString action;
} HaylenInputActionMapsName;

// The id of the type of `HaylenInputActionMapsName`, the hash of `haylen.input.ActionMaps.Name`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_NAME_TYPE = 0xF11197DE7362BD62ULL;

// What an action reads now, in the frame and in the fixed step.
typedef struct HaylenInputActionMapsState {
    HaylenStruct header;
    HaylenString action;
    bool down;
    bool pressed;
    bool released;
    float value;
    HaylenVec2 vector;
    bool stepDown;
    bool stepPressed;
    bool stepReleased;
} HaylenInputActionMapsState;

// The id of the type of `HaylenInputActionMapsState`, the hash of `haylen.input.ActionMaps.State`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_STATE_TYPE = 0x4FCC8ABBDA9C710AULL;

// What a listener of a map hears.
typedef struct HaylenInputActionMapsEdge {
    HaylenStruct header;
    HaylenHandle map;
    uint32_t event;
    HaylenString action;
    float value;
    HaylenVec2 vector;
} HaylenInputActionMapsEdge;

// The id of the type of `HaylenInputActionMapsEdge`, the hash of `haylen.input.ActionMaps.Edge`.
static const uint64_t HAYLEN_INPUT_ACTION_MAPS_EDGE_TYPE = 0xF584A7081279C700ULL;

// What a new recording keeps.
typedef struct HaylenInputRecordingsOptions {
    HaylenStruct header;
    const HaylenString* buttons;
    size_t buttonsCount;
    uint32_t players;
    HaylenString data;
} HaylenInputRecordingsOptions;

// The id of the type of `HaylenInputRecordingsOptions`, the hash of `haylen.input.Recordings.Options`.
static const uint64_t HAYLEN_INPUT_RECORDINGS_OPTIONS_TYPE = 0x11F9D87D818E0934ULL;

// What closes a step.
typedef struct HaylenInputRecordingsStep {
    HaylenStruct header;
    bool hashed;
    uint32_t hash;
} HaylenInputRecordingsStep;

// The id of the type of `HaylenInputRecordingsStep`, the hash of `haylen.input.Recordings.Step`.
static const uint64_t HAYLEN_INPUT_RECORDINGS_STEP_TYPE = 0x66D77F3B7D195B18ULL;

// What a recording holds.
typedef struct HaylenInputRecordingsDescription {
    HaylenStruct header;
    uint32_t players;
    uint32_t buttons;
    uint32_t steps;
    HaylenString data;
} HaylenInputRecordingsDescription;

// The id of the type of `HaylenInputRecordingsDescription`, the hash of `haylen.input.Recordings.Description`.
static const uint64_t HAYLEN_INPUT_RECORDINGS_DESCRIPTION_TYPE = 0x77AE52D11863BB1CULL;

// One button of a recording.
typedef struct HaylenInputRecordingsButton {
    HaylenStruct header;
    HaylenString name;
} HaylenInputRecordingsButton;

// The id of the type of `HaylenInputRecordingsButton`, the hash of `haylen.input.Recordings.Button`.
static const uint64_t HAYLEN_INPUT_RECORDINGS_BUTTON_TYPE = 0xB57CE747C0A0D142ULL;

// How a playback starts.
typedef struct HaylenInputPlaybacksOptions {
    HaylenStruct header;
    uint32_t step;
} HaylenInputPlaybacksOptions;

// The id of the type of `HaylenInputPlaybacksOptions`, the hash of `haylen.input.Playbacks.Options`.
static const uint64_t HAYLEN_INPUT_PLAYBACKS_OPTIONS_TYPE = 0x9A45AC79867B9CAEULL;

// Where a playback stands.
typedef struct HaylenInputPlaybacksState {
    HaylenStruct header;
    uint32_t step;
    uint32_t steps;
    bool finished;
    bool hashed;
    uint32_t hash;
} HaylenInputPlaybacksState;

// The id of the type of `HaylenInputPlaybacksState`, the hash of `haylen.input.Playbacks.State`.
static const uint64_t HAYLEN_INPUT_PLAYBACKS_STATE_TYPE = 0x21208B46F831E625ULL;

// The devices of a user.
typedef struct HaylenInputUsersPairing {
    HaylenStruct header;
    bool keyboard;
    bool mouse;
    uint32_t gamepad;
    bool virtualControls;
    HaylenString virtualPrefix;
} HaylenInputUsersPairing;

// The id of the type of `HaylenInputUsersPairing`, the hash of `haylen.input.Users.Pairing`.
static const uint64_t HAYLEN_INPUT_USERS_PAIRING_TYPE = 0xEB11A410981E313EULL;

// The gamepad of a user disconnected, in the stage `haylen.stage.input` of the frame that it left.
typedef struct HaylenInputUsersUserDeviceLost {
    HaylenStruct header;
    uint32_t user;
    uint32_t gamepad;
} HaylenInputUsersUserDeviceLost;

// The id of the type of `HaylenInputUsersUserDeviceLost`, the hash of `haylen.input.Users.UserDeviceLost`.
static const uint64_t HAYLEN_INPUT_USERS_USER_DEVICE_LOST_TYPE = 0x86691D4BF151EBF1ULL;

// The name of the type of `HaylenInputUsersUserDeviceLost` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_INPUT_USERS_USER_DEVICE_LOST_NAME[] = "UserDeviceLost";

// A gamepad connected again where the gamepad of a lost user was, in the stage `haylen.stage.input` of the frame that it came back.
typedef struct HaylenInputUsersUserDeviceRegained {
    HaylenStruct header;
    uint32_t user;
    uint32_t gamepad;
} HaylenInputUsersUserDeviceRegained;

// The id of the type of `HaylenInputUsersUserDeviceRegained`, the hash of `haylen.input.Users.UserDeviceRegained`.
static const uint64_t HAYLEN_INPUT_USERS_USER_DEVICE_REGAINED_TYPE = 0xA0553A4C1014257CULL;

// The name of the type of `HaylenInputUsersUserDeviceRegained` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_INPUT_USERS_USER_DEVICE_REGAINED_NAME[] = "UserDeviceRegained";

// What a source stands in for.
typedef struct HaylenInputActionSourcesDescription {
    HaylenStruct header;
    HaylenString action;
    const HaylenString* layouts;
    size_t layoutsCount;
} HaylenInputActionSourcesDescription;

// The id of the type of `HaylenInputActionSourcesDescription`, the hash of `haylen.input.ActionSources.Description`.
static const uint64_t HAYLEN_INPUT_ACTION_SOURCES_DESCRIPTION_TYPE = 0x30D99C5787BFD990ULL;

// A recognized gesture.
typedef struct HaylenInputRecognizersGesture {
    HaylenStruct header;
    HaylenString type;
    HaylenVec2 position;
    HaylenVec2 delta;
    float scale;
    float rotation;
} HaylenInputRecognizersGesture;

// The id of the type of `HaylenInputRecognizersGesture`, the hash of `haylen.input.Recognizers.Gesture`.
static const uint64_t HAYLEN_INPUT_RECOGNIZERS_GESTURE_TYPE = 0x94B01C1443CCAE0AULL;

// How the gamepads of a maker, or of one product of it, label their face buttons.
typedef struct HaylenInputGamepadMappingsMapping {
    HaylenStruct header;
    uint32_t vendor;
    uint32_t product;
    uint32_t labels;
} HaylenInputGamepadMappingsMapping;

// The id of the type of `HaylenInputGamepadMappingsMapping`, the hash of `haylen.input.GamepadMappings.Mapping`.
static const uint64_t HAYLEN_INPUT_GAMEPAD_MAPPINGS_MAPPING_TYPE = 0xC4E4AE6E49732240ULL;

// What a virtual gamepad is.
typedef struct HaylenInputVirtualGamepadsDescription {
    HaylenStruct header;
    HaylenString name;
    uint32_t labels;
} HaylenInputVirtualGamepadsDescription;

// The id of the type of `HaylenInputVirtualGamepadsDescription`, the hash of `haylen.input.VirtualGamepads.Description`.
static const uint64_t HAYLEN_INPUT_VIRTUAL_GAMEPADS_DESCRIPTION_TYPE = 0x9F6D24D7E723EBD7ULL;

// The buttons and axes of a virtual gamepad.
typedef struct HaylenInputVirtualGamepadsState {
    HaylenStruct header;
    const bool* buttons;
    size_t buttonsCount;
    const float* axes;
    size_t axesCount;
} HaylenInputVirtualGamepadsState;

// The id of the type of `HaylenInputVirtualGamepadsState`, the hash of `haylen.input.VirtualGamepads.State`.
static const uint64_t HAYLEN_INPUT_VIRTUAL_GAMEPADS_STATE_TYPE = 0x61B413083A61CA94ULL;

// The settings of the gestures of the engine, each beside whether it is set.
typedef struct HaylenInputSettingsGestures {
    HaylenStruct header;
    bool hasTapMaxDuration;
    float tapMaxDuration;
    bool hasTapMaxMovement;
    float tapMaxMovement;
    bool hasDoubleTapInterval;
    float doubleTapInterval;
    bool hasDoubleTapDistance;
    float doubleTapDistance;
    bool hasDoubleClickInterval;
    float doubleClickInterval;
    bool hasDoubleClickDistance;
    float doubleClickDistance;
    bool hasLongPressDuration;
    float longPressDuration;
    bool hasSwipeMinDistance;
    float swipeMinDistance;
    bool hasSwipeMaxDuration;
    float swipeMaxDuration;
    bool hasMouse;
    bool mouse;
} HaylenInputSettingsGestures;

// The id of the type of `HaylenInputSettingsGestures`, the hash of `haylen.input.Settings.Gestures`.
static const uint64_t HAYLEN_INPUT_SETTINGS_GESTURES_TYPE = 0x29BCA19E6CCC36B9ULL;

// Settings of the input, each beside whether it is set.
typedef struct HaylenInputSettingsValues {
    HaylenStruct header;
    bool hasGamepadDeadzone;
    float gamepadDeadzone;
    bool hasScrollSpeed;
    float scrollSpeed;
    bool hasMouseAsTouch;
    bool mouseAsTouch;
    bool hasTouchAsMouse;
    bool touchAsMouse;
    HaylenInputSettingsGestures gestures;
} HaylenInputSettingsValues;

// The id of the type of `HaylenInputSettingsValues`, the hash of `haylen.input.Settings.Values`.
static const uint64_t HAYLEN_INPUT_SETTINGS_VALUES_TYPE = 0x8193D12E9D195947ULL;

// A device that a plugin adds, which receives what the app sends it.
typedef struct HaylenInputDeviceTable {
    // Runs the motors of the device for a while, where both motors at 0 stop them.
    HaylenResult (*rumble)(void* self, float low, float high, float seconds, HaylenError* error);
} HaylenInputDeviceTable;

// A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself.
typedef struct HaylenInputFilterTable {
    // Hears one input and answers whether the filter takes it. A filter that takes a key, a mouse button or a finger as it goes down keeps it, so the moves and the release of that press reach that filter alone.
    HaylenResult (*filter)(void* self, const HaylenInputFilterInput* input, bool* result, HaylenError* error);
} HaylenInputFilterTable;

// A trigger that a plugin implements, which decides in each update whether the bindings of an action press it. The map keeps one number for each action between the updates, which the trigger reads and writes, so a trigger keeps no state of its own.
typedef struct HaylenInputTriggerTable {
    // Decides whether the bindings of an action press it in an update.
    HaylenResult (*press)(void* self, const HaylenInputTriggerFrame* frame, HaylenInputTriggerPress* result, HaylenError* error);
} HaylenInputTriggerTable;

// A source of an action that a plugin implements, which the input reads once in each frame before the action maps update.
typedef struct HaylenInputActionSourceTable {
    // Reads the action for the frame.
    HaylenResult (*read)(void* self, HaylenInputActionSourceReading* result, HaylenError* error);
} HaylenInputActionSourceTable;

// A recognizer of gestures that a plugin implements, which reads the fingers and the mouse of each frame and emits the gestures it recognizes through `haylen.input.Recognizers`.
typedef struct HaylenInputRecognizerTable {
    // Reads the input of a frame in the stage `haylen.stage.input` and emits the gestures that it recognizes in that frame.
    HaylenResult (*update)(void* self, const HaylenInputRecognizerFrame* frame, HaylenError* error);
    // Drops what the recognizer tracks without recognizing it, when the window loses the focus or the app leaves the foreground.
    HaylenResult (*cancel)(void* self, HaylenError* error);
} HaylenInputRecognizerTable;

// A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions.
typedef struct HaylenInputGlyphSetTable {
    // Returns the picture of a control.
    HaylenResult (*find)(void* self, const HaylenInputGlyphSetRequest* request, HaylenString* result, HaylenError* error);
} HaylenInputGlyphSetTable;

// A virtual gamepad that a plugin adds, which receives the rumbles that the app sends it.
typedef struct HaylenInputVirtualGamepadTable {
    // Runs the motors of the gamepad for a while, where both motors at 0 stop them.
    HaylenResult (*rumble)(void* self, float low, float high, float seconds, HaylenError* error);
} HaylenInputVirtualGamepadTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputDevicesTable`.
static const char HAYLEN_INPUT_DEVICES_SERVICE[] = "haylen.input.Devices";

// The devices that plugins add under a layout, which the paths of the input name, such as `wheel` in `<wheel>/steer`. A plugin writes the values of the controls of its device from any thread, and the app reads them from the next stage `haylen.stage.input` on.
typedef struct HaylenInputDevicesTable {
    // Adds a device under an owner, whose end removes it, and the app reads it from the next stage `haylen.stage.input` on with every control at 0.
    HaylenResult (*add)(void* self, HaylenObject device, const HaylenInputDevicesDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a device, which the app stops reading from the next stage `haylen.stage.input` on.
    HaylenResult (*remove)(void* self, HaylenHandle device, HaylenError* error);
    // Writes the values of controls of a device, which the app reads from the next stage `haylen.stage.input` on, while the controls that the call leaves out keep their values.
    HaylenResult (*write)(void* self, HaylenHandle device, const HaylenInputDevicesValue* values, size_t valuesCount, HaylenError* error);
    // Runs the motors of a device for a while, where both motors at 0 stop them.
    HaylenResult (*rumble)(void* self, HaylenHandle device, float low, float high, float seconds, HaylenError* error);
} HaylenInputDevicesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputFiltersTable`.
static const char HAYLEN_INPUT_FILTERS_SERVICE[] = "haylen.input.Filters";

// The filters that plugins add, which hear the input of the player as it arrives, in the order they were added, before the input, the UI and the app read it, such as a plugin that turns the keys of a remote into commands of its own. The edits of native text fields reach their fields, and gamepads and the devices of plugins are read as state, so filters never receive them.
typedef struct HaylenInputFiltersTable {
    // Adds a filter under an owner, whose end removes it, after the filters that are already there.
    HaylenResult (*add)(void* self, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a filter. The presses it took stay away from the app until they are released.
    HaylenResult (*remove)(void* self, HaylenHandle filter, HaylenError* error);
} HaylenInputFiltersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputActionMapsTable`.
static const char HAYLEN_INPUT_ACTION_MAPS_SERVICE[] = "haylen.input.ActionMaps";

// The action maps of the app, which name its gameplay actions and bind each one to keys, buttons, axes, touch controls and the controls of devices: the default map, which the handle 0 names in every function, the maps that plugins make, and the maps of the users and of scripts. Every map reads its bindings once in the stage `haylen.stage.input`, before the frame updates, and moves what changed into the state of each fixed step. A map takes the documents of the app, as `input.loadActions` of Lua does.
typedef struct HaylenInputActionMapsTable {
    // Makes a map without actions, which lives until it is released or its owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenInputActionMapsDevices* options, HaylenHandle* result, HaylenError* error);
    // Shares the map of a user of `haylen.input.Users`, whose devices follow the pairing of the user.
    HaylenResult (*fromUser)(void* self, uint32_t user, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Takes a map that a script or another plugin hands over as an object of the registered type `ActionMap`, and shares it.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns a map as an object of the registered type `ActionMap`, which reaches a script as the map itself.
    HaylenResult (*getInstance)(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error);
    // Lets go of a map. A map that `create` made reads its bindings no more once nothing else holds it, such as a script. It fails with `invalid` for the default map, which belongs to the app.
    HaylenResult (*release)(void* self, HaylenHandle map, HaylenError* error);
    // Changes the devices that a map reads. The map of a user takes its devices from `pair` of `haylen.input.Users` instead, which keeps two users from one device.
    HaylenResult (*setDevices)(void* self, HaylenHandle map, const HaylenInputActionMapsDevices* devices, HaylenError* error);
    // Returns the devices that a map reads.
    HaylenResult (*getDevices)(void* self, HaylenHandle map, HaylenInputActionMapsDevices* result, HaylenError* error);
    // Replaces the actions, the contexts and the directions of a map with a document, and changes nothing when the document is not valid.
    HaylenResult (*load)(void* self, HaylenHandle map, HaylenVariant document, HaylenError* error);
    // Replaces the actions, the contexts and the directions of a map with the document of a JSON file. It fails with `failed` for a file that does not load and with `invalid` for a document that is not valid.
    HaylenResult (*loadFile)(void* self, HaylenHandle map, HaylenString path, HaylenError* error);
    // Returns the document of a map, which `load` takes back.
    HaylenResult (*save)(void* self, HaylenHandle map, HaylenVariant* result, HaylenError* error);
    // Adds an action to a map, or replaces the action with its name in its place, which reads as up until its next press.
    HaylenResult (*define)(void* self, HaylenHandle map, HaylenVariant action, HaylenError* error);
    // Returns an action of a map as a document holds it.
    HaylenResult (*getDefinition)(void* self, HaylenHandle map, HaylenString action, HaylenVariant* result, HaylenError* error);
    // Removes an action from a map. A name that the map does not have changes nothing.
    HaylenResult (*remove)(void* self, HaylenHandle map, HaylenString action, HaylenError* error);
    // Removes the actions, the contexts and the directions of a map.
    HaylenResult (*clear)(void* self, HaylenHandle map, HaylenError* error);
    // Writes the names of the actions of a map into the sink, in the order they were defined.
    HaylenResult (*getNames)(void* self, HaylenHandle map, HaylenSink names, HaylenError* error);
    // Adds a context to a map, or changes the one with its name. An action whose control the change takes or gives back reads as up until its bindings let go.
    HaylenResult (*setContext)(void* self, HaylenHandle map, const HaylenInputActionMapsContext* context, HaylenError* error);
    // Removes a context from a map. It fails with `invalid` while an action belongs to the context, and a name that the map does not have changes nothing.
    HaylenResult (*removeContext)(void* self, HaylenHandle map, HaylenString name, HaylenError* error);
    // Writes the contexts of a map into the sink, in the order they were added.
    HaylenResult (*getContexts)(void* self, HaylenHandle map, HaylenSink contexts, HaylenError* error);
    // Names the back and the forward actions that the sequences of a map read the other way round while its character faces left. It fails with `invalid` for one name alone and for one action twice.
    HaylenResult (*setDirections)(void* self, HaylenHandle map, const HaylenInputActionMapsDirections* directions, HaylenError* error);
    // Returns the directions of a map.
    HaylenResult (*getDirections)(void* self, HaylenHandle map, HaylenInputActionMapsDirections* result, HaylenError* error);
    // Turns the character of a map, which swaps the back and the forward actions of its sequences while it faces left.
    HaylenResult (*setFacing)(void* self, HaylenHandle map, int32_t facing, HaylenError* error);
    // Returns the side that the character of a map faces.
    HaylenResult (*getFacing)(void* self, HaylenHandle map, int32_t* result, HaylenError* error);
    // Keeps the age of the buffered presses of a map until `thaw`, as the hit stop of a fighting game does.
    HaylenResult (*freeze)(void* self, HaylenHandle map, HaylenError* error);
    // Lets the buffered presses of a frozen map age again.
    HaylenResult (*thaw)(void* self, HaylenHandle map, HaylenError* error);
    // Returns whether a map is frozen.
    HaylenResult (*isFrozen)(void* self, HaylenHandle map, bool* result, HaylenError* error);
    // Sets the value from which every action of a map counts as down.
    HaylenResult (*setPressThreshold)(void* self, HaylenHandle map, float threshold, HaylenError* error);
    // Returns the value from which every action of a map counts as down.
    HaylenResult (*getPressThreshold)(void* self, HaylenHandle map, float* result, HaylenError* error);
    // Returns what an action of a map reads now. A name that the map does not have reads as up.
    HaylenResult (*getAction)(void* self, HaylenHandle map, HaylenString action, HaylenInputActionMapsState* result, HaylenError* error);
    // Writes the state of every action of a map into the sink in one call that allocates nothing, in the order they were defined.
    HaylenResult (*readActions)(void* self, HaylenHandle map, HaylenSink states, HaylenError* error);
    // Returns the actions of a list that are down in this fixed step as one number, for plugins that record the input of a step or send it to other players. It fails with `invalid` for more than 32 actions.
    HaylenResult (*readStepButtons)(void* self, HaylenHandle map, const HaylenString* actions, size_t actionsCount, uint32_t* result, HaylenError* error);
    // Takes the press of an action, which answers once for each press, from the frame of the press until the end of the first fixed step after it and for the `buffer` of the action beyond that step.
    HaylenResult (*consumePress)(void* self, HaylenHandle map, HaylenString action, bool* result, HaylenError* error);
    // Plays the masks of a player of a playback of `haylen.input.Playbacks` into a map in place of the bindings of the actions that the recording names, which press in the fixed steps alone. It fails with `invalid` for a player that the recording does not have and with `stale` for a playback that was released.
    HaylenResult (*play)(void* self, HaylenHandle map, HaylenHandle playback, uint32_t player, HaylenError* error);
    // Stops the playback of a map, whose bindings read the devices again. A map that plays nothing changes nothing.
    HaylenResult (*stop)(void* self, HaylenHandle map, HaylenError* error);
    // Calls a listener for every action of a map that goes down or up, until the map is gone or the owner ends. The listeners run in the stage `haylen.stage.input` once every map updated, so a listener may change this map and any other. An action whose context turns off, or that is let go as the app loses the focus, tells its release in the next update.
    HaylenResult (*listen)(void* self, HaylenHandle map, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
} HaylenInputActionMapsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputRecordingsTable`.
static const char HAYLEN_INPUT_RECORDINGS_SERVICE[] = "haylen.input.Recordings";

// The input of a run on every fixed step, which plugins record and bring back, such as the replays of a match: one number for each player on each step, whose bit `n` is the button `n` of the recording, with data of the app and an optional hash of its state on each step that tells where a replay goes another way. The function `readStepButtons` of `haylen.input.ActionMaps` reads such a number from a map, and `haylen.input.Playbacks` hands the steps back.
typedef struct HaylenInputRecordingsTable {
    // Makes an empty recording for the app at its fixed rate, which lives until it is released or its owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenInputRecordingsOptions* options, HaylenHandle* result, HaylenError* error);
    // Reads a recording from the bytes that `save` returned. It fails with `invalid` for bytes that are no recording and for a recording of another app or of another fixed rate, whose steps would go another way.
    HaylenResult (*load)(void* self, HaylenBytes bytes, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets go of a recording. A playback of it goes on.
    HaylenResult (*release)(void* self, HaylenHandle recording, HaylenError* error);
    // Returns what a recording holds.
    HaylenResult (*describe)(void* self, HaylenHandle recording, HaylenInputRecordingsDescription* result, HaylenError* error);
    // Writes the buttons of a recording into the sink, in the order of their bits.
    HaylenResult (*getButtons)(void* self, HaylenHandle recording, HaylenSink buttons, HaylenError* error);
    // Sets the buttons of a player for the step that `advance` closes, which are up until they are set. It fails with `invalid` for a player or a bit that the recording does not have.
    HaylenResult (*write)(void* self, HaylenHandle recording, uint32_t player, uint32_t buttons, HaylenError* error);
    // Closes the step with the buttons that were written for it.
    HaylenResult (*advance)(void* self, HaylenHandle recording, const HaylenInputRecordingsStep* step, HaylenError* error);
    // Returns a recording as bytes for a file or a server, which `load` takes back. The bytes last until the next call of the service.
    HaylenResult (*save)(void* self, HaylenHandle recording, HaylenBytes* result, HaylenError* error);
} HaylenInputRecordingsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputPlaybacksTable`.
static const char HAYLEN_INPUT_PLAYBACKS_SERVICE[] = "haylen.input.Playbacks";

// The playbacks of the recordings of `haylen.input.Recordings`, which hand the steps of a run back one at a time in place of the devices, for replays and automated playtests. The function `play` of `haylen.input.ActionMaps` plays one into an action map, so its actions press again as they did.
typedef struct HaylenInputPlaybacksTable {
    // Makes a playback of a recording, which lives until it is released or its owner ends. Several playbacks play one recording, each at its own step.
    HaylenResult (*create)(void* self, HaylenHandle recording, HaylenOwner owner, const HaylenInputPlaybacksOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a playback. An action map that plays it goes on until `stop` of `haylen.input.ActionMaps`.
    HaylenResult (*release)(void* self, HaylenHandle playback, HaylenError* error);
    // Returns where a playback stands.
    HaylenResult (*getState)(void* self, HaylenHandle playback, HaylenInputPlaybacksState* result, HaylenError* error);
    // Returns the buttons of a player that are down on the current step, 0 once the playback finished. It fails with `invalid` for a player that the recording does not have.
    HaylenResult (*getMask)(void* self, HaylenHandle playback, uint32_t player, uint32_t* result, HaylenError* error);
    // Moves a playback to the next step, which the app does at the end of each fixed step. A finished playback stays at its end.
    HaylenResult (*advance)(void* self, HaylenHandle playback, HaylenError* error);
    // Moves a playback to a step, from 0 to the count of its steps. It fails with `invalid` for any other step.
    HaylenResult (*seek)(void* self, HaylenHandle playback, uint32_t step, HaylenError* error);
} HaylenInputPlaybacksTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputUsersTable`.
static const char HAYLEN_INPUT_USERS_SERVICE[] = "haylen.input.Users";

// The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again. Users and gamepads count from 1.
typedef struct HaylenInputUsersTable {
    // Adds a user paired with its devices under an owner, whose end removes it.
    HaylenResult (*add)(void* self, const HaylenInputUsersPairing* pairing, HaylenOwner owner, uint32_t* result, HaylenError* error);
    // Pairs a user with other devices, which its action map reads from the next update of the actions on.
    HaylenResult (*pair)(void* self, uint32_t user, const HaylenInputUsersPairing* pairing, HaylenError* error);
    // Removes a user, which lets go of its devices. A user that is gone already changes nothing.
    void (*remove)(void* self, uint32_t user);
    // Returns the user paired with a gamepad.
    uint32_t (*getGamepadUser)(void* self, uint32_t gamepad);
    // Tells whether the gamepad of a user is disconnected.
    HaylenResult (*isLost)(void* self, uint32_t user, bool* result, HaylenError* error);
} HaylenInputUsersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputTriggersTable`.
static const char HAYLEN_INPUT_TRIGGERS_SERVICE[] = "haylen.input.Triggers";

// The triggers that plugins add, which turn the bindings of a button action into its presses next to the triggers of the engine, such as a charge that presses once the bindings stayed down and then let go. An action of an action map names an added trigger by its name in the `type` of its `trigger`, such as `{"type": "fighting.charge", "seconds": 0.8}`, and the map asks the trigger in each update while the action reads.
typedef struct HaylenInputTriggersTable {
    // Adds a trigger under a name of the id of its plugin and a word, such as `fighting.charge`, under an owner whose end removes it. Fails with `invalid` for a name without the id of a plugin in front and for a name that another trigger takes.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject trigger, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a trigger. An action that names it fails at its next update with a sentence that names the trigger.
    HaylenResult (*remove)(void* self, HaylenHandle trigger, HaylenError* error);
} HaylenInputTriggersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputActionSourcesTable`.
static const char HAYLEN_INPUT_ACTION_SOURCES_SERVICE[] = "haylen.input.ActionSources";

// The sources of actions that plugins add, which stand in for the bindings of an action to the controls of some layouts of devices, such as the action set of an XR runtime, whose screens let a person move an action to another button. While a source is there, every action map reads the action from it in place of those bindings, and its other bindings, such as keys, still read. The first source of an action answers while several are there.
typedef struct HaylenInputActionSourcesTable {
    // Adds a source of an action under an owner, whose end removes it. Fails with `invalid` for an empty name of an action or a source without layouts.
    HaylenResult (*add)(void* self, const HaylenInputActionSourcesDescription* description, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source, whose action reads its bindings again from the next update on.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
} HaylenInputActionSourcesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputRecognizersTable`.
static const char HAYLEN_INPUT_RECOGNIZERS_SERVICE[] = "haylen.input.Recognizers";

// The recognizers of gestures that plugins add, which run in each frame after the recognizer of the taps, double taps, long presses, swipes and pinches of the engine, and whose gestures the app reads in that frame next to those of the engine. Each recognizer names the types of the gestures that it emits, which no other recognizer names.
typedef struct HaylenInputRecognizersTable {
    // Adds a recognizer under an owner, whose end removes it, after the recognizers that are already there. It runs from the next frame on.
    HaylenResult (*add)(void* self, HaylenObject recognizer, const HaylenString* types, size_t typesCount, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a recognizer, which runs no more from the next frame on.
    HaylenResult (*remove)(void* self, HaylenHandle recognizer, HaylenError* error);
    // Adds a gesture to the gestures of the frame that the recognizers update now, or of the next frame outside of an update, such as for a gesture that a native view of the plugin recognized.
    HaylenResult (*emit)(void* self, HaylenHandle recognizer, const HaylenInputRecognizersGesture* gesture, HaylenError* error);
    // Calls a listener for every gesture, those of the engine and those of the recognizers of plugins alike, until the owner ends. The listeners run in the stage `haylen.stage.input` of the frame that recognized the gesture, once every recognizer ran. A failure of a listener shows on the error screen and keeps no other listener from hearing the gesture.
    HaylenResult (*listen)(void* self, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
} HaylenInputRecognizersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputGamepadMappingsTable`.
static const char HAYLEN_INPUT_GAMEPAD_MAPPINGS_SERVICE[] = "haylen.input.GamepadMappings";

// The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one, such as a controller of a small maker. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports. A system that reports no USB ids of its gamepads, such as the GameController framework of Apple platforms, keeps its own labels.
typedef struct HaylenInputGamepadMappingsTable {
    // Adds a mapping under an owner, whose end removes it, before the mappings that are already there. Fails with `invalid` for a vendor or a product outside its range.
    HaylenResult (*add)(void* self, const HaylenInputGamepadMappingsMapping* mapping, HaylenOwner owner, uint32_t* result, HaylenError* error);
    // Removes a mapping. A mapping that is gone already changes nothing.
    void (*remove)(void* self, uint32_t mapping);
} HaylenInputGamepadMappingsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputGlyphSetsTable`.
static const char HAYLEN_INPUT_GLYPH_SETS_SERVICE[] = "haylen.input.GlyphSets";

// The sets of glyphs that plugins and the app add. A prompt asks the sets for the glyph of a control from the set added last to the first, and the first set that has one answers.
typedef struct HaylenInputGlyphSetsTable {
    // Adds a set of glyphs under an owner, whose end removes it, before the sets that are already there.
    HaylenResult (*add)(void* self, HaylenObject set, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a set of glyphs.
    HaylenResult (*remove)(void* self, HaylenHandle set, HaylenError* error);
    // Returns the picture of a control for a prompt that the plugin draws itself, from the sets of the app and of every plugin, with the labels and the name of the gamepad that the prompt names.
    HaylenResult (*findGlyph)(void* self, HaylenString binding, uint32_t gamepad, HaylenString* result, HaylenError* error);
} HaylenInputGlyphSetsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputVirtualGamepadsTable`.
static const char HAYLEN_INPUT_VIRTUAL_GAMEPADS_SERVICE[] = "haylen.input.VirtualGamepads";

// The virtual gamepads that plugins and the app add, which the app reads as any gamepad of `haylen.input`, such as the controller of a remote control over the network or of a tutorial that plays by itself. Each one takes the first gamepad that no gamepad of the platform and no other virtual gamepad holds, from the next stage `haylen.stage.input` on, and keeps it while it stays, and its plugin writes its buttons and axes from any thread.
typedef struct HaylenInputVirtualGamepadsTable {
    // Adds a virtual gamepad under an owner, whose end removes it, and the app reads it from the next stage `haylen.stage.input` on with every button up and every axis at 0.
    HaylenResult (*add)(void* self, HaylenObject gamepad, const HaylenInputVirtualGamepadsDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a virtual gamepad, which the app reads as a gamepad that left from the next stage `haylen.stage.input` on.
    HaylenResult (*remove)(void* self, HaylenHandle gamepad, HaylenError* error);
    // Writes the buttons and axes of a virtual gamepad, which the app reads from the next stage `haylen.stage.input` on.
    HaylenResult (*write)(void* self, HaylenHandle gamepad, const HaylenInputVirtualGamepadsState* state, HaylenError* error);
    // Returns the gamepad of `haylen.input` that a virtual gamepad is.
    HaylenResult (*getGamepad)(void* self, HaylenHandle gamepad, uint32_t* result, HaylenError* error);
} HaylenInputVirtualGamepadsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenInputSettingsTable`.
static const char HAYLEN_INPUT_SETTINGS_SERVICE[] = "haylen.input.Settings";

// The settings of the input, which the app sets for itself and the plugins change while they need them, such as a drawing tool that takes shorter swipes or a game controller with worn sticks that needs a larger dead zone. For each setting the value added last that lasts answers, and the value of the app answers again once none lasts. A setting that the app sets meanwhile becomes the value of the app and answers once the last one that covers it ends.
typedef struct HaylenInputSettingsTable {
    // Adds values for the settings that are set, over those of the app and of earlier calls, until the owner ends or they are removed. They act at once, while a press that is down keeps the device it started as. The call fails with `invalid` for a number outside the range of its setting, and with `unsupported` for a setting of the gestures in an app that removes the plugin `haylen.input.gestures`, and then changes nothing.
    HaylenResult (*add)(void* self, const HaylenInputSettingsValues* values, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes values before their owner ends, so the settings they covered take the values before them again.
    HaylenResult (*remove)(void* self, HaylenHandle values, HaylenError* error);
    // Returns the values that act now, whoever set them. Every setting is set, besides those of the gestures in an app that removes the plugin `haylen.input.gestures`.
    void (*getValues)(void* self, HaylenInputSettingsValues* result);
    // Returns the kind of device that the player used last, for prompts that name its controls. Moving the mouse alone does not change it, and neither does a key, a button or a stick that stays held.
    uint32_t (*getLastDevice)(void* self);
} HaylenInputSettingsTable;

#ifdef __cplusplus
}
#endif
