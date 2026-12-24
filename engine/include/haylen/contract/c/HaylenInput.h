// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `d8b5fe250df5133335cb7e06a0f9b603e3ea6855b86248a7e87829194fbe0432`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The input of the player, which the built-in plugin `haylen.input` provides: the devices that plugins add, such as a wheel, a pedal, a pen or a controller of a port, each with the controls that the paths of the input name, such as `<wheel>/steer`, and the filters that take input before the UI and the app read it, the recognizers of gestures, the sets of the glyphs of the controls, and the users of a local multiplayer app with the devices that each one holds.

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

#ifdef __cplusplus
}
#endif
