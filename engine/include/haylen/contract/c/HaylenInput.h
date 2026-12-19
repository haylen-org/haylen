// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `d845cac50aae63702dab06e7089d73b48e5ee3d2958efcbd2ed5da4e855d6058`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The input of the player, which the built-in plugin `haylen.input` provides: the devices that plugins add, such as a wheel, a pedal, a pen or a controller of a port, each with the controls that the paths of the input name, such as `<wheel>/steer`.

// What a control of a device reports, which says how many numbers of its value it uses.
enum HaylenInputControlKind { HAYLEN_INPUT_CONTROL_KIND_BUTTON = 0, HAYLEN_INPUT_CONTROL_KIND_AXIS = 1, HAYLEN_INPUT_CONTROL_KIND_VECTOR2 = 2, HAYLEN_INPUT_CONTROL_KIND_VECTOR3 = 3 };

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

// A device that a plugin adds, which receives what the app sends it.
typedef struct HaylenInputDeviceTable {
    // Runs the motors of the device for a while, where both motors at 0 stop them.
    HaylenResult (*rumble)(void* self, float low, float high, float seconds, HaylenError* error);
} HaylenInputDeviceTable;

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

#ifdef __cplusplus
}
#endif
