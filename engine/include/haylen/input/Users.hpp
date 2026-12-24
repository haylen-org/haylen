#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/input/ActionMap.hpp"

namespace haylen::input {

class Input;

// The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Every user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again, and the bus tells of both. A user lasts until it is removed or its owner ends.
class Users final {
  public:
    // The devices of a user, who starts with none, so a user holds only what the app names. The gamepad counts from 0.
    struct Pairing {
        bool keyboard = false;
        bool mouse = false;
        std::optional<std::size_t> gamepad{};
        bool virtualControls = false;
        std::string virtualPrefix{};
    };

    struct User {
        std::uint32_t id = 0;
        std::shared_ptr<ActionMap> actions;
        core::Lifetime owner;
        bool lost = false;
    };

    // Registers the events of the users, `UserDeviceLost` and `UserDeviceRegained` of `UsersClient`, and takes the bus that publishes them.
    void start(const core::TypesClient& types, core::EventsClient value);

    // Adds a user that reads the devices of its pairing through the map, such as one that `ActionMaps::create` made. Throws `std::invalid_argument` for a pairing that holds a device that another user holds.
    const User& add(std::shared_ptr<ActionMap> actions, const Pairing& pairing, const Input& input, core::Lifetime owner);
    void pair(std::uint32_t id, const Pairing& pairing, const Input& input);
    void remove(std::uint32_t id) noexcept;

    [[nodiscard]] std::span<const User> getUsers() const noexcept {
        return users;
    }

    // A user whose owner ended is found no more and holds no device, also before the next update lets go of it.
    [[nodiscard]] const User* findUser(std::uint32_t id) const noexcept;
    [[nodiscard]] const User* findGamepadUser(std::size_t gamepad) const noexcept;

    // Lets go of the users whose owners ended and tells the bus of every user whose gamepad left or came back.
    void update(const Input& input);

  private:
    void checkPairing(std::uint32_t id, const Pairing& pairing) const;
    [[nodiscard]] static ActionMap::Devices toDevices(const Pairing& pairing);
    [[nodiscard]] static bool isLost(const ActionMap::Devices& devices, const Input& input) noexcept;
    [[nodiscard]] User& require(std::uint32_t id);

    std::vector<User> users;

    // The users that an update walks, since a listener of its events may add and remove users.
    std::vector<std::uint32_t> updated;
    std::uint32_t next = 1;
    core::EventsClient events;
    std::uint32_t lostType = 0;
    std::uint32_t regainedType = 0;
};

} // namespace haylen::input
