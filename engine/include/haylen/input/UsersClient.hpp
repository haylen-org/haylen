// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `39cf8a77131a077478d9b41d7178acfbe20ebcd99ce0bb2ef42eb3338a113242`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Users`, which calls the table of its provider. The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again. Users and gamepads count from 1.
class UsersClient final {
  public:
    // The devices of a user.
    struct Pairing {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_USERS_PAIRING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Users.Pairing";

        bool keyboard{};
        bool mouse{};
        std::uint32_t gamepad{};
        bool virtualControls{};
        std::string_view virtualPrefix{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputUsersPairing toC(const Pairing& value) noexcept {
            HaylenInputUsersPairing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.keyboard = value.keyboard;
            result.mouse = value.mouse;
            result.gamepad = value.gamepad;
            result.virtualControls = value.virtualControls;
            result.virtualPrefix = haylen::core::ContractValues::toC(value.virtualPrefix);
            return result;
        }
        [[nodiscard]] static Pairing fromC(const HaylenInputUsersPairing& value) noexcept {
            Pairing result;
            result.keyboard = value.keyboard;
            result.mouse = value.mouse;
            result.gamepad = value.gamepad;
            result.virtualControls = value.virtualControls;
            result.virtualPrefix = haylen::core::ContractValues::fromC(value.virtualPrefix);
            result.next = value.header.next;
            return result;
        }
    };

    // The gamepad of a user disconnected, in the stage `haylen.stage.input` of the frame that it left.
    struct UserDeviceLost {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_USERS_USER_DEVICE_LOST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Users.UserDeviceLost";

        std::uint32_t user{};
        std::uint32_t gamepad{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputUsersUserDeviceLost toC(const UserDeviceLost& value) noexcept {
            HaylenInputUsersUserDeviceLost result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.user = value.user;
            result.gamepad = value.gamepad;
            return result;
        }
        [[nodiscard]] static UserDeviceLost fromC(const HaylenInputUsersUserDeviceLost& value) noexcept {
            UserDeviceLost result;
            result.user = value.user;
            result.gamepad = value.gamepad;
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "UserDeviceLost";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenInputUsersUserDeviceLost*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.user));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.gamepad));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"UserDeviceLost\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"UserDeviceLost\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"UserDeviceLost\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "user", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "gamepad", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const UserDeviceLost& published, std::string_view channel) {
            HaylenInputUsersUserDeviceLost form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    // A gamepad connected again where the gamepad of a lost user was, in the stage `haylen.stage.input` of the frame that it came back.
    struct UserDeviceRegained {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_USERS_USER_DEVICE_REGAINED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Users.UserDeviceRegained";

        std::uint32_t user{};
        std::uint32_t gamepad{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputUsersUserDeviceRegained toC(const UserDeviceRegained& value) noexcept {
            HaylenInputUsersUserDeviceRegained result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.user = value.user;
            result.gamepad = value.gamepad;
            return result;
        }
        [[nodiscard]] static UserDeviceRegained fromC(const HaylenInputUsersUserDeviceRegained& value) noexcept {
            UserDeviceRegained result;
            result.user = value.user;
            result.gamepad = value.gamepad;
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "UserDeviceRegained";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenInputUsersUserDeviceRegained*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.user));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.gamepad));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"UserDeviceRegained\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"UserDeviceRegained\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"UserDeviceRegained\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "user", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "gamepad", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const UserDeviceRegained& published, std::string_view channel) {
            HaylenInputUsersUserDeviceRegained form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.input.Users";

    UsersClient() = default;
    explicit UsersClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputUsersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    std::uint32_t add(const UsersClient::Pairing& pairing, HaylenOwner owner) const {
        const HaylenInputUsersPairing pairingValue = UsersClient::Pairing::toC(pairing);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &pairingValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void pair(std::uint32_t user, const UsersClient::Pairing& pairing) const {
        const HaylenInputUsersPairing pairingValue = UsersClient::Pairing::toC(pairing);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pair(self, user, &pairingValue, failure.getError());
        failure.check(code, kName, "pair");
    }

    void remove(std::uint32_t user) const noexcept {
        table->remove(self, user);
    }

    [[nodiscard]] std::uint32_t getGamepadUser(std::uint32_t gamepad) const noexcept {
        return table->getGamepadUser(self, gamepad);
    }

    [[nodiscard]] bool isLost(std::uint32_t user) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isLost(self, user, &result, failure.getError());
        failure.check(code, kName, "isLost");
        return result;
    }

  private:
    const HaylenInputUsersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
