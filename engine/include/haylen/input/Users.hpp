#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/input/ActionMap.hpp"

namespace haylen::core {
class EventBus;
class TypeRegistry;
} // namespace haylen::core

namespace haylen::input {

class Input;

// The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Every user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again, and the bus tells of both. A user lasts until it is removed or its owner ends.
class Users final {
  public:
    static constexpr std::string_view kService = "haylen.input.Users";

    struct User {
        std::uint32_t id = 0;
        std::shared_ptr<ActionMap> actions;
        core::Lifetime owner;
        bool lost = false;
    };

    // The gamepad of a user disconnected. Users and gamepads count from one.
    struct UserDeviceLost {
        int user = 0;
        int gamepad = 0;

        static void describe(core::TypeBuilder<UserDeviceLost>& type) {
            type.name("UserDeviceLost").category(core::TypeDescriptor::Category::Event).field<&UserDeviceLost::user>("user").field<&UserDeviceLost::gamepad>("gamepad");
        }
    };

    // A gamepad connected again where the gamepad of a lost user was.
    struct UserDeviceRegained {
        int user = 0;
        int gamepad = 0;

        static void describe(core::TypeBuilder<UserDeviceRegained>& type) {
            type.name("UserDeviceRegained").category(core::TypeDescriptor::Category::Event).field<&UserDeviceRegained::user>("user").field<&UserDeviceRegained::gamepad>("gamepad");
        }
    };

    static void registerEvents(core::TypeRegistry& types);

    // Adds a user that reads its actions from the map, such as one that `ActionMaps::create` made, whose devices are its pairing. Throws `std::invalid_argument` for a pairing that reads every gamepad or holds a device that another user holds.
    const User& add(std::shared_ptr<ActionMap> actions, const Input& input, core::Lifetime owner);
    void pair(std::uint32_t id, const ActionMap::Devices& devices, const Input& input);
    void remove(std::uint32_t id) noexcept;

    [[nodiscard]] std::span<const User> getUsers() const noexcept {
        return users;
    }
    [[nodiscard]] const User* findUser(std::uint32_t id) const noexcept;
    [[nodiscard]] const User* findGamepadUser(std::size_t gamepad) const noexcept;

    // Lets go of the users whose owners ended and tells the bus of every user whose gamepad left or came back.
    void update(const Input& input, core::EventBus& events);

  private:
    void checkPairing(std::uint32_t id, const ActionMap::Devices& devices) const;
    [[nodiscard]] static bool isLost(const ActionMap::Devices& devices, const Input& input) noexcept;
    [[nodiscard]] User& require(std::uint32_t id);

    std::vector<User> users;
    std::uint32_t next = 1;
};

} // namespace haylen::input
