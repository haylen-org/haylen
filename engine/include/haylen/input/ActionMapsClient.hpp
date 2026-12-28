// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `61079a26b915544a94e82731342ecc58476b79b0d3ccdbe955918dc6a404ce9c`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The client of the service `haylen.input.ActionMaps`, which calls the table of its provider. The action maps of the app, which name its gameplay actions and bind each one to keys, buttons, axes, touch controls and the controls of devices: the default map, which the handle 0 names in every function, the maps that plugins make, and the maps of the users and of scripts. Every map reads its bindings once in the stage `haylen.stage.input`, before the frame updates, and moves what changed into the state of each fixed step. A map takes the documents of the app, as `input.loadActions` of Lua does.
class ActionMapsClient final {
  public:
    // The gamepads that a map reads.
    enum class Gamepads : std::uint32_t {
        Every,
        One,
        None,
    };

    // The devices whose bindings a map reads.
    struct Devices {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.Devices";

        bool keyboard{};
        bool mouse{};
        ActionMapsClient::Gamepads gamepads{};
        std::uint32_t gamepad{};
        bool virtualControls{};
        std::string_view virtualPrefix{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsDevices toC(const Devices& value) noexcept {
            HaylenInputActionMapsDevices result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.keyboard = value.keyboard;
            result.mouse = value.mouse;
            result.gamepads = static_cast<std::uint32_t>(value.gamepads);
            result.gamepad = value.gamepad;
            result.virtualControls = value.virtualControls;
            result.virtualPrefix = haylen::core::ContractValues::toC(value.virtualPrefix);
            return result;
        }
        [[nodiscard]] static Devices fromC(const HaylenInputActionMapsDevices& value) noexcept {
            Devices result;
            result.keyboard = value.keyboard;
            result.mouse = value.mouse;
            result.gamepads = static_cast<ActionMapsClient::Gamepads>(value.gamepads);
            result.gamepad = value.gamepad;
            result.virtualControls = value.virtualControls;
            result.virtualPrefix = haylen::core::ContractValues::fromC(value.virtualPrefix);
            result.next = value.header.next;
            return result;
        }
    };

    // A group of actions that turns on and off together.
    struct Context {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_CONTEXT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.Context";

        std::string_view name{};
        std::int32_t priority{};
        bool enabled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsContext toC(const Context& value) noexcept {
            HaylenInputActionMapsContext result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.priority = value.priority;
            result.enabled = value.enabled;
            return result;
        }
        [[nodiscard]] static Context fromC(const HaylenInputActionMapsContext& value) noexcept {
            Context result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.priority = value.priority;
            result.enabled = value.enabled;
            result.next = value.header.next;
            return result;
        }
    };

    // The back and the forward actions of a character that faces right, which the sequences read the other way round while it faces left.
    struct Directions {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_DIRECTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.Directions";

        std::string_view back{};
        std::string_view forward{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsDirections toC(const Directions& value) noexcept {
            HaylenInputActionMapsDirections result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.back = haylen::core::ContractValues::toC(value.back);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            return result;
        }
        [[nodiscard]] static Directions fromC(const HaylenInputActionMapsDirections& value) noexcept {
            Directions result;
            result.back = haylen::core::ContractValues::fromC(value.back);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.next = value.header.next;
            return result;
        }
    };

    // One action of a list.
    struct Name {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_NAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.Name";

        std::string_view action{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsName toC(const Name& value) noexcept {
            HaylenInputActionMapsName result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = haylen::core::ContractValues::toC(value.action);
            return result;
        }
        [[nodiscard]] static Name fromC(const HaylenInputActionMapsName& value) noexcept {
            Name result;
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.next = value.header.next;
            return result;
        }
    };

    // What an action reads now, in the frame and in the fixed step.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.State";

        std::string_view action{};
        bool down{};
        bool pressed{};
        bool released{};
        float value{};
        haylen::math::Vec2 vector{};
        bool stepDown{};
        bool stepPressed{};
        bool stepReleased{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsState toC(const State& value) noexcept {
            HaylenInputActionMapsState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = haylen::core::ContractValues::toC(value.action);
            result.down = value.down;
            result.pressed = value.pressed;
            result.released = value.released;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::toC(value.vector);
            result.stepDown = value.stepDown;
            result.stepPressed = value.stepPressed;
            result.stepReleased = value.stepReleased;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenInputActionMapsState& value) noexcept {
            State result;
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.down = value.down;
            result.pressed = value.pressed;
            result.released = value.released;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::fromC(value.vector);
            result.stepDown = value.stepDown;
            result.stepPressed = value.stepPressed;
            result.stepReleased = value.stepReleased;
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of a map hears.
    struct Edge {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_MAPS_EDGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionMaps.Edge";

        HaylenHandle map{};
        ActionEvent event{};
        std::string_view action{};
        float value{};
        haylen::math::Vec2 vector{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionMapsEdge toC(const Edge& value) noexcept {
            HaylenInputActionMapsEdge result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.map = value.map;
            result.event = static_cast<std::uint32_t>(value.event);
            result.action = haylen::core::ContractValues::toC(value.action);
            result.value = value.value;
            result.vector = haylen::core::ContractValues::toC(value.vector);
            return result;
        }
        [[nodiscard]] static Edge fromC(const HaylenInputActionMapsEdge& value) noexcept {
            Edge result;
            result.map = value.map;
            result.event = static_cast<ActionEvent>(value.event);
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.value = value.value;
            result.vector = haylen::core::ContractValues::fromC(value.vector);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.ActionMaps";

    ActionMapsClient() = default;
    explicit ActionMapsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputActionMapsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const ActionMapsClient::Devices& options) const {
        const HaylenInputActionMapsDevices optionsValue = ActionMapsClient::Devices::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle fromUser(std::uint32_t user, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromUser(self, user, owner, &result, failure.getError());
        failure.check(code, kName, "fromUser");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, map, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    void release(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, map, failure.getError());
        failure.check(code, kName, "release");
    }

    void setDevices(HaylenHandle map, const ActionMapsClient::Devices& devices) const {
        const HaylenInputActionMapsDevices devicesValue = ActionMapsClient::Devices::toC(devices);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDevices(self, map, &devicesValue, failure.getError());
        failure.check(code, kName, "setDevices");
    }

    [[nodiscard]] ActionMapsClient::Devices getDevices(HaylenHandle map) const {
        HaylenInputActionMapsDevices result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDevices(self, map, &result, failure.getError());
        failure.check(code, kName, "getDevices");
        return ActionMapsClient::Devices::fromC(result);
    }

    void load(HaylenHandle map, const haylen::core::Variant& document) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, map, haylen::core::ContractValues::toC(document), failure.getError());
        failure.check(code, kName, "load");
    }

    void loadFile(HaylenHandle map, std::string_view path) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->loadFile(self, map, haylen::core::ContractValues::toC(path), failure.getError());
        failure.check(code, kName, "loadFile");
    }

    [[nodiscard]] haylen::core::Variant save(HaylenHandle map) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, map, &result, failure.getError());
        failure.check(code, kName, "save");
        return haylen::core::ContractValues::fromC(result);
    }

    void define(HaylenHandle map, const haylen::core::Variant& action) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->define(self, map, haylen::core::ContractValues::toC(action), failure.getError());
        failure.check(code, kName, "define");
    }

    [[nodiscard]] haylen::core::Variant getDefinition(HaylenHandle map, std::string_view action) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDefinition(self, map, haylen::core::ContractValues::toC(action), &result, failure.getError());
        failure.check(code, kName, "getDefinition");
        return haylen::core::ContractValues::fromC(result);
    }

    void remove(HaylenHandle map, std::string_view action) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, map, haylen::core::ContractValues::toC(action), failure.getError());
        failure.check(code, kName, "remove");
    }

    void clear(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, map, failure.getError());
        failure.check(code, kName, "clear");
    }

    void getNames(HaylenHandle map, HaylenSink names) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNames(self, map, names, failure.getError());
        failure.check(code, kName, "getNames");
    }

    void setContext(HaylenHandle map, const ActionMapsClient::Context& context) const {
        const HaylenInputActionMapsContext contextValue = ActionMapsClient::Context::toC(context);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setContext(self, map, &contextValue, failure.getError());
        failure.check(code, kName, "setContext");
    }

    void removeContext(HaylenHandle map, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeContext(self, map, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "removeContext");
    }

    void getContexts(HaylenHandle map, HaylenSink contexts) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getContexts(self, map, contexts, failure.getError());
        failure.check(code, kName, "getContexts");
    }

    void setDirections(HaylenHandle map, const ActionMapsClient::Directions& directions) const {
        const HaylenInputActionMapsDirections directionsValue = ActionMapsClient::Directions::toC(directions);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDirections(self, map, &directionsValue, failure.getError());
        failure.check(code, kName, "setDirections");
    }

    [[nodiscard]] ActionMapsClient::Directions getDirections(HaylenHandle map) const {
        HaylenInputActionMapsDirections result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDirections(self, map, &result, failure.getError());
        failure.check(code, kName, "getDirections");
        return ActionMapsClient::Directions::fromC(result);
    }

    void setFacing(HaylenHandle map, std::int32_t facing) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFacing(self, map, facing, failure.getError());
        failure.check(code, kName, "setFacing");
    }

    [[nodiscard]] std::int32_t getFacing(HaylenHandle map) const {
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFacing(self, map, &result, failure.getError());
        failure.check(code, kName, "getFacing");
        return result;
    }

    void freeze(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->freeze(self, map, failure.getError());
        failure.check(code, kName, "freeze");
    }

    void thaw(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->thaw(self, map, failure.getError());
        failure.check(code, kName, "thaw");
    }

    [[nodiscard]] bool isFrozen(HaylenHandle map) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isFrozen(self, map, &result, failure.getError());
        failure.check(code, kName, "isFrozen");
        return result;
    }

    void setPressThreshold(HaylenHandle map, float threshold) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPressThreshold(self, map, threshold, failure.getError());
        failure.check(code, kName, "setPressThreshold");
    }

    [[nodiscard]] float getPressThreshold(HaylenHandle map) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPressThreshold(self, map, &result, failure.getError());
        failure.check(code, kName, "getPressThreshold");
        return result;
    }

    [[nodiscard]] ActionMapsClient::State getAction(HaylenHandle map, std::string_view action) const {
        HaylenInputActionMapsState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAction(self, map, haylen::core::ContractValues::toC(action), &result, failure.getError());
        failure.check(code, kName, "getAction");
        return ActionMapsClient::State::fromC(result);
    }

    void readActions(HaylenHandle map, HaylenSink states) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readActions(self, map, states, failure.getError());
        failure.check(code, kName, "readActions");
    }

    [[nodiscard]] std::uint32_t readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readStepButtons(self, map, actions.data(), actions.size(), &result, failure.getError());
        failure.check(code, kName, "readStepButtons");
        return result;
    }

    [[nodiscard]] bool consumePress(HaylenHandle map, std::string_view action) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->consumePress(self, map, haylen::core::ContractValues::toC(action), &result, failure.getError());
        failure.check(code, kName, "consumePress");
        return result;
    }

    void play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, map, playback, player, failure.getError());
        failure.check(code, kName, "play");
    }

    void stop(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, map, failure.getError());
        failure.check(code, kName, "stop");
    }

    void listen(HaylenHandle map, ActionEvent event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, map, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

  private:
    const HaylenInputActionMapsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::ActionMapsClient::Gamepads> : EnumTable<haylen::input::ActionMapsClient::Gamepads> {
    static constexpr std::array<Entry, 3> kNames{{{"every", Value::Every}, {"one", Value::One}, {"none", Value::None}}};
};

} // namespace haylen::core
