#include "haylen/input/ActionMaps.hpp"

#include <utility>

#include "haylen/core/FailureList.hpp"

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

// A listener may create a map, which has nothing to tell yet, and may let go of one, which tells its listeners nothing more.
std::vector<std::exception_ptr> ActionMaps::notify() {
    core::FailureList failures;
    failures.add(defaultMap->notify());
    const std::size_t count = created.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (const std::shared_ptr<ActionMap> live = created[index].lock()) {
            failures.add(live->notify());
        }
    }

    return failures.take();
}

void ActionMaps::removeListeners() noexcept {
    defaultMap->removeListeners();
    for (const std::weak_ptr<ActionMap>& map : created) {
        if (const std::shared_ptr<ActionMap> live = map.lock()) {
            live->removeListeners();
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
