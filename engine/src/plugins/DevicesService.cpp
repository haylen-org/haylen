#include "plugins/DevicesService.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/ControlPath.hpp"
#include "haylen/input/Input.hpp"

namespace haylen::plugins {

// The devices whose owner ended leave like the removed ones, the devices that came join with every control at 0, and every device takes the values that its plugin wrote last.
void DevicesService::update() {
    for (auto entry = devices.begin(); entry != devices.end();) {
        if (!entry->second.owner.isEnded()) {
            ++entry;
            continue;
        }

        leaving.push_back(entry->first);
        entry = devices.erase(entry);
    }

    for (const HaylenHandle id : leaving) {
        input.removeDevice(id);
    }

    for (auto& [id, entry] : devices) {
        if (entry.arriving) {
            input.addDevice(std::move(*entry.arriving));
            entry.arriving.reset();
        }
    }

    const std::scoped_lock lock(mutex);
    for (const HaylenHandle id : leaving) {
        written.erase(id);
    }

    leaving.clear();
    for (const auto& [id, values] : written) {
        input.updateDevice(id, values);
    }
}

HaylenHandle DevicesService::add(input::DeviceClient device, const input::DevicesClient::Description& description, HaylenOwner owner) {
    if (!device.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" adds no device without the object that implements it.", input::DevicesClient::kName));
    }

    const HaylenHandle id = next;
    input::DeviceState state = describe(id, description);
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::size_t count = state.controls.size();
    devices.emplace(id, Entry{.client = device, .owner = lifetime, .arriving = std::move(state)});
    ++next;

    const std::scoped_lock lock(mutex);
    written.emplace(id, std::vector<math::Vec4>(count));
    return id;
}

void DevicesService::remove(HaylenHandle device) {
    (void)require(device);
    devices.erase(device);
    leaving.push_back(device);

    const std::scoped_lock lock(mutex);
    written.erase(device);
}

// The threads of plugins write here, so the values wait under the lock until the next stage `haylen.stage.input` brings them into the input.
void DevicesService::write(HaylenHandle device, std::span<const HaylenInputDevicesValue> values) {
    const std::scoped_lock lock(mutex);
    const auto found = written.find(device);
    if (found == written.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The device {} was removed or its owner ended.", device));
    }

    std::vector<math::Vec4>& controls = found->second;
    for (const HaylenInputDevicesValue& value : values) {
        if (value.control >= controls.size()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The device {} has {} controls, so it has no control {}.", device, controls.size(), value.control));
        }

        const math::Vec4 number = core::ContractValues::fromC(value.value);
        if (!number.isFinite()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The value of the control {} of the device {} is not a finite number.", value.control, device));
        }

        controls[value.control] = number;
    }
}

void DevicesService::rumble(HaylenHandle device, float low, float high, float seconds) {
    const Entry& entry = require(device);
    if (!(low >= 0.0F && low <= 1.0F) || !(high >= 0.0F && high <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The motors of a rumble run from 0 to 1.");
    }

    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A rumble lasts a positive number of seconds.");
    }

    entry.client.rumble(low, high, seconds);
}

// A layout and the names of its controls are words in camel case, so every path of the input names them, and no two controls of a device share a name.
input::DeviceState DevicesService::describe(HaylenHandle id, const input::DevicesClient::Description& description) {
    if (!input::ControlPath::isName(description.layout)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The layout \"{}\" of a device is no word in camel case, such as \"wheel\".", description.layout));
    }

    if (description.controls.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The device \"{}\" of the layout \"{}\" has no control.", description.name, description.layout));
    }

    input::DeviceState state{.id = id, .layout = std::string(description.layout), .name = std::string(description.name), .controls = {}, .values = {}, .previousValues = {}};
    for (const HaylenInputDevicesControl& control : description.controls) {
        const input::DevicesClient::Control read = input::DevicesClient::Control::fromC(control);
        if (!input::ControlPath::isName(read.name)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The control \"{}\" of the layout \"{}\" is no word in camel case, such as \"steer\".", read.name, description.layout));
        }

        if (!isKnown(read.kind)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The control \"{}\" of the layout \"{}\" has a kind that the input does not know.", read.name, description.layout));
        }

        for (const input::DeviceState::Control& earlier : state.controls) {
            if (earlier.name == read.name) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The layout \"{}\" names the control \"{}\" twice.", description.layout, read.name));
            }
        }

        state.controls.push_back({.name = std::string(read.name), .kind = read.kind});
    }

    return state;
}

// A plugin of another language hands the kind as a number, which names a kind only within the names of the kinds.
bool DevicesService::isKnown(input::ControlKind kind) noexcept {
    const auto& names = core::EnumNames<input::ControlKind>::kNames;
    return std::ranges::find(names, kind, &std::pair<std::string_view, input::ControlKind>::second) != names.end();
}

DevicesService::Entry& DevicesService::require(HaylenHandle device) {
    const auto found = devices.find(device);
    if (found == devices.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The device {} was removed or its owner ended.", device));
    }

    return found->second;
}

} // namespace haylen::plugins
