// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `a34ac633636397d515e1a8851474c6b94eb56590e90d256becd59fdec1756d3b`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The input of the player, which the built-in plugin `haylen.input` provides: the devices that plugins add, such as a wheel, a pedal, a pen or a controller of a port, each with the controls that the paths of the input name, such as `<wheel>/steer`, and the filters that take input before the UI and the app read it, and the users of a local multiplayer app with the devices that each one holds.

// What a control of a device reports, which says how many numbers of its value it uses.
enum HaylenInputControlKind { HAYLEN_INPUT_CONTROL_KIND_BUTTON = 0, HAYLEN_INPUT_CONTROL_KIND_AXIS = 1, HAYLEN_INPUT_CONTROL_KIND_VECTOR2 = 2, HAYLEN_INPUT_CONTROL_KIND_VECTOR3 = 3 };

// The kind of an input of the player that a filter receives.
enum HaylenInputEventType { HAYLEN_INPUT_EVENT_TYPE_KEY_DOWN = 0, HAYLEN_INPUT_EVENT_TYPE_KEY_UP = 1, HAYLEN_INPUT_EVENT_TYPE_CHARACTER = 2, HAYLEN_INPUT_EVENT_TYPE_MOUSE_DOWN = 3, HAYLEN_INPUT_EVENT_TYPE_MOUSE_UP = 4, HAYLEN_INPUT_EVENT_TYPE_MOUSE_MOVE = 5, HAYLEN_INPUT_EVENT_TYPE_MOUSE_SCROLL = 6, HAYLEN_INPUT_EVENT_TYPE_MOUSE_ENTER = 7, HAYLEN_INPUT_EVENT_TYPE_MOUSE_LEAVE = 8, HAYLEN_INPUT_EVENT_TYPE_TOUCH_BEGAN = 9, HAYLEN_INPUT_EVENT_TYPE_TOUCH_MOVED = 10, HAYLEN_INPUT_EVENT_TYPE_TOUCH_ENDED = 11, HAYLEN_INPUT_EVENT_TYPE_TOUCH_CANCELLED = 12 };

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
    uint64_t touch;
    HaylenString display;
} HaylenInputFilterInput;

// The id of the type of `HaylenInputFilterInput`, the hash of `haylen.input.Filter.Input`.
static const uint64_t HAYLEN_INPUT_FILTER_INPUT_TYPE = 0x9A9966A4914ADAD0ULL;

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

#ifdef __cplusplus
}
#endif
