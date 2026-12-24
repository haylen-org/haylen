#pragma once

#include <cstddef>
#include <exception>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Users.hpp"

namespace haylen::input {

class Input;
class VirtualInput;

// Holds the default action map of the app and the maps it creates for its players, such as one map per seat of a local multiplayer game, each reading its own devices, with the users that pair the players with their devices. Every live map updates once per frame and at the start of every fixed step, and takes the presses the UI captures. A created map lives while something holds it, and the container forgets it at the next update after the last holder lets go.
class ActionMaps final {
  public:
    static constexpr std::string_view kService = "haylen.input.ActionMaps";

    ActionMaps();

    [[nodiscard]] const std::shared_ptr<ActionMap>& getDefault() const noexcept {
        return defaultMap;
    }
    [[nodiscard]] std::shared_ptr<ActionMap> create(const ActionMap::Devices& devices);

    [[nodiscard]] Users& getUsers() noexcept {
        return users;
    }
    [[nodiscard]] const Users& getUsers() const noexcept {
        return users;
    }

    // Counts the default map and the created maps that were alive at the last update.
    [[nodiscard]] std::size_t size() const noexcept {
        return created.size() + 1;
    }

    void setCapture(const ActionMap::Capture& value) noexcept;
    void update(const Input& input, const VirtualInput& virtualInput, bool blocked);
    // Tells the listeners of every map what the last update changed, which the input plugin does once every map updated, and returns the failure of each listener that failed.
    [[nodiscard]] std::vector<std::exception_ptr> notify();
    // Drops the listeners of every map, which the engine does before its plugins go, so nothing that the scripts of the app added outlives their runtime.
    void removeListeners() noexcept;
    void beginStep(float stepSeconds) noexcept;

  private:
    std::shared_ptr<ActionMap> defaultMap;
    std::vector<std::weak_ptr<ActionMap>> created;
    ActionMap::Capture capture;
    Users users;
};

} // namespace haylen::input
