#include "haylen/input/ActionMaps.hpp"

#include <utility>

namespace haylen::input {

ActionMaps::ActionMaps() : defaultMap(std::make_shared<ActionMap>()) {}

std::shared_ptr<ActionMap> ActionMaps::create(const ActionMap::Devices& devices) {
    auto map = std::make_shared<ActionMap>();
    map->setDevices(devices);
    map->setCapture(capture);
    created.push_back(map);
    return map;
}

void ActionMaps::setCapture(const ActionMap::Capture& value) noexcept {
    capture = value;
    defaultMap->setCapture(value);

    for (const std::weak_ptr<ActionMap>& map : created) {
        if (const std::shared_ptr<ActionMap> live = map.lock()) {
            live->setCapture(value);
        }
    }
}

// A map that a trigger of a plugin creates while the maps update joins the next update.
void ActionMaps::update(const Input& input, const VirtualInput& virtualInput, bool blocked) {
    std::erase_if(created, [](const std::weak_ptr<ActionMap>& map) { return map.expired(); });
    const std::size_t count = created.size();
    defaultMap->update(input, virtualInput, blocked);

    for (std::size_t index = 0; index < count; ++index) {
        if (const std::shared_ptr<ActionMap> live = created[index].lock()) {
            live->update(input, virtualInput, blocked);
        }
    }
}

void ActionMaps::beginStep(float stepSeconds) noexcept {
    defaultMap->beginStep(stepSeconds);

    for (const std::weak_ptr<ActionMap>& map : created) {
        if (const std::shared_ptr<ActionMap> live = map.lock()) {
            live->beginStep(stepSeconds);
        }
    }
}

} // namespace haylen::input
