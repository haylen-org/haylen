#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/RingBuffer.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadStick.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::input {

class Playback;
class VirtualInput;

// Maps named gameplay actions to devices in definition order. Buttons report edges, axes report [-1, 1] and vectors report a length up to 1.
class ActionMap final : public std::enable_shared_from_this<ActionMap> {
  public:
    static void describe(core::TypeBuilder<ActionMap>& type);

    // One physical or virtual input written as `key:w`, `mouse:left`, `button:south`, `axis:leftY-`, `stick:left`, `tilt:x+`, `stick:tilt`, `rotary:clockwise`, `virtual:attack`, `virtualStick:move` or the path of a control of a device of a plugin, such as `<wheel>/horn`, `<wheel>/steer+` for one direction of its first axis or `<wheel>/shifter` as a stick. The tilt reads how far a gamepad leans, as `Input::getGamepadTilt` measures it, one direction of one axis at a time or as a whole stick, and the rotary input reads the steps that the crown or the bezel of a watch turned one way in the frame, up to one. Its modifiers shape what it reads: the dead zone drops what stays under it, the outer dead zone takes what comes so near to the end as the whole push, and what lies between them stretches over the whole range, which the curve then raises to its power, so a curve above 1 is fine around the middle. The angular dead zone of a stick, in radians, takes a push that close to an axis as a push along that axis and stretches the directions between two axes, so none is lost. The scale multiplies the result and a stick turns the sign of its x or y axis.
    struct Binding {
        enum class Source : std::uint8_t {
            Key,
            MouseButton,
            GamepadButton,
            GamepadAxis,
            GamepadStick,
            Tilt,
            TiltStick,
            Rotary,
            VirtualButton,
            VirtualStick,
            Control,
        };

        // The word before the colon of a binding, which names the kind of input it reads.
        enum class Prefix : std::uint8_t {
            Key,
            Mouse,
            Button,
            Axis,
            Stick,
            Tilt,
            Rotary,
            Virtual,
            VirtualStick,
        };

        // The way of a `rotary:` binding, which `direction` holds as 1 for clockwise.
        enum class Turn : std::uint8_t {
            Clockwise,
            CounterClockwise,
        };

        // The stick of a `stick:` binding: one of the two sticks of a gamepad or the tilt of a gamepad as a whole stick.
        enum class Stick : std::uint8_t {
            Left,
            Right,
            Tilt,
        };

        Source source = Source::Key;
        Key key = Key::Unknown;
        MouseButton mouseButton = MouseButton::Left;
        GamepadButton gamepadButton = GamepadButton::South;
        GamepadAxis gamepadAxis = GamepadAxis::LeftX;
        float direction = 1.0F;
        GamepadStick gamepadStick = GamepadStick::Left;
        bool tiltY = false;
        bool directed = false;
        std::string name{};
        float deadZone = 0.0F;
        float outerDeadZone = 0.0F;
        float angularDeadZone = 0.0F;
        float curve = 1.0F;
        float scale = 1.0F;
        bool invertX = false;
        bool invertY = false;

        [[nodiscard]] static std::optional<Binding> parse(std::string_view text);

        // Returns the binding of a text, and throws `std::invalid_argument` with the forms of the bindings for a text that names none.
        [[nodiscard]] static Binding require(std::string_view text);
        [[nodiscard]] std::string toString() const;
        [[nodiscard]] bool hasModifiers() const noexcept {
            return deadZone != 0.0F || outerDeadZone != 0.0F || angularDeadZone != 0.0F || curve != 1.0F || scale != 1.0F || invertX || invertY;
        }
        [[nodiscard]] bool isStick() const noexcept;
        [[nodiscard]] float modify(float value) const noexcept;
        [[nodiscard]] math::Vec2 modify(math::Vec2 value) const noexcept;
        [[nodiscard]] bool operator==(const Binding&) const = default;

      private:
        [[nodiscard]] static std::string write(Prefix prefix, std::string_view value);

        // Returns the share of the whole range for how far a binding is pushed.
        [[nodiscard]] float shape(float magnitude) const noexcept;
        [[nodiscard]] math::Vec2 snapToAxes(math::Vec2 value) const noexcept;
    };

    // What turns the bindings of a button action into its presses, such as `{"type": "hold", "seconds": 0.5}`, or a trigger that a plugin added, such as `{"type": "fighting.charge", "seconds": 0.8}`, whose seconds from 0 it reads as it likes. A press goes down with its bindings, a release presses the action for one frame as its bindings let go, a hold once its bindings stayed down for the seconds, a tap for one frame as its bindings let go within the seconds, a double tap at the second press within the seconds of the first, and a chord while its bindings and every action it names are down. A sequence has no bindings and presses its action for one fixed step, the step whose presses complete the actions it names in order, the first and the last of them within the seconds of steps and no other action that a sequence names pressed between them. Of the sequences that complete on one step, the one of the highest priority presses, the first one on a tie, and it takes the buffered presses of the actions it names.
    struct Trigger {
        enum class Type : std::uint8_t {
            Press,
            Release,
            Hold,
            Tap,
            DoubleTap,
            Chord,
            Sequence,
        };

        static constexpr std::size_t kMaxSequence = 16;

        Type type = Type::Press;
        float seconds = 0.0F;
        std::vector<std::string> actions{};
        int priority = 0;

        // The name of a trigger that a plugin added to `Triggers`, such as `fighting.charge`, which decides the presses in place of the type, and an empty text for the triggers of the engine.
        std::string name{};

        [[nodiscard]] static Trigger fromJson(const core::Json& json);
        [[nodiscard]] core::Json toJson() const;

        [[nodiscard]] bool operator==(const Trigger&) const = default;

      private:
        [[nodiscard]] static Trigger fromAddedJson(const core::Json& json, std::string name);
    };

    // One action of an action map document, such as `{"name": "jump", "type": "button", "bindings": ["key:space"], "buffer": 0.12}`. The buffer keeps a press available to `consumePress` for that many seconds of fixed steps after the step that first saw it. An action of a context reads its bindings only while its context is enabled and no enabled context of a higher priority binds the same control.
    struct Action {
        enum class Type : std::uint8_t {
            Button,
            Axis,
            Vector,
        };

        std::string name;
        Type type = Type::Button;
        std::vector<Binding> bindings{};
        std::vector<Binding> positive{};
        std::vector<Binding> negative{};
        std::vector<Binding> up{};
        std::vector<Binding> down{};
        std::vector<Binding> left{};
        std::vector<Binding> right{};
        float buffer = 0.0F;
        Trigger trigger{};
        std::string context{};

        // The keys of the binding lists in the document, in the order of `getLists`.
        static constexpr std::array<std::string_view, 7> kListKeys{"bindings", "positive", "negative", "up", "down", "left", "right"};

        [[nodiscard]] static Action fromJson(const core::Json& json);
        [[nodiscard]] core::Json toJson() const;
        [[nodiscard]] std::array<const std::vector<Binding>*, 7> getLists() const noexcept {
            return {&bindings, &positive, &negative, &up, &down, &left, &right};
        }

        [[nodiscard]] bool operator==(const Action&) const = default;

      private:
    };

    // The devices whose bindings a map reads: the keyboard, the mouse, every gamepad, one gamepad or none, and the virtual controls, whose names the prefix goes in front of, so `virtual:jump` reads the virtual button `p2.jump` in a map with the prefix `p2.`. The tilt bindings read the gamepads that the map reads.
    struct Devices {
        enum class Gamepads : std::uint8_t {
            Every,
            One,
            None,
        };

        bool keyboard = true;
        bool mouse = true;
        Gamepads gamepads = Gamepads::Every;
        std::size_t gamepad = 0;
        bool virtualControls = true;
        std::string virtualPrefix{};

        [[nodiscard]] bool operator==(const Devices&) const = default;
    };

    // The keys, gamepad buttons and gamepad axes the UI answers itself in the next frame: every key while a text field edits, and the bindings of the navigation actions it handles, such as `cancel` while a popup is open and the directions while a control has the focus. The buttons and axes are those of the gamepads the UI reads, so the press of a player whose gamepad the UI does not hear stays with the map of that player.
    struct Capture {
        bool keyboard = false;
        std::bitset<Controls::kKeyCount> keys{};
        std::bitset<Controls::kGamepadButtonCount> buttons{};
        std::bitset<Controls::kGamepadAxisCount> axes{};
        std::bitset<Input::kMaxGamepads> gamepads{};
    };

    // A group of actions that the app turns on and off together, such as the actions of driving, whose priority decides which context reads a control that several contexts bind. Actions without a context read their bindings at the priority 0 and are always enabled.
    struct Context {
        std::string name;
        int priority = 0;
        bool enabled = true;

        [[nodiscard]] bool operator==(const Context&) const = default;
    };

    // The back and the forward actions of a character that faces right, which the sequences read the other way round while it faces left, such as `{"back": "left", "forward": "right"}` in the document.
    struct Directions {
        std::string back;
        std::string forward;

        [[nodiscard]] bool operator==(const Directions&) const = default;
    };

    // An action that went down or up in an update, with what it read then, so an axis tells its side and a vector its direction as it is pressed, while a release reads what is left under the press threshold.
    struct Edge {
        ActionEvent event = ActionEvent::Pressed;
        std::string action;
        float value = 0.0F;
        math::Vec2 vector{};
    };

    using Listener = std::function<void(const Edge& edge)>;

    // What an action reads now, in the frame and in the fixed step, whose name lasts until the map changes.
    struct Reading {
        std::string_view action;
        bool down = false;
        bool pressed = false;
        bool released = false;
        float value = 0.0F;
        math::Vec2 vector{};
        bool stepDown = false;
        bool stepPressed = false;
        bool stepReleased = false;
    };

    void load(const core::Json& document);
    [[nodiscard]] core::Json save() const;

    // Calls the listener for every action that goes down in a frame, as `isPressed` tells it, or up, as `isReleased` does, in the order of the actions, until the owner ends. The listeners run once every action map updated, so a listener may change this map and any other. An action whose context turns off, or whose input is blocked or let go as the app loses the focus, goes up in the next update and tells its release, while an action that is replaced or removed while it is down tells none. A press that a filter or the UI took is no event, and the sequences and the actions that a recording plays press in fixed steps alone, which `isStepPressed` tells.
    core::Connection on(ActionEvent event, Listener listener, core::Lifetime owner);

    // Tells the listeners what the last update changed and returns the failure of each one that failed, which `ActionMaps` does after it updated every map.
    [[nodiscard]] std::vector<std::exception_ptr> notify();
    // Drops every listener.
    void removeListeners() noexcept;

    // Throws `std::invalid_argument` for directions without both names or with the same action twice.
    void setDirections(std::optional<Directions> value);
    [[nodiscard]] const std::optional<Directions>& getDirections() const noexcept {
        return directions;
    }
    // A negative facing turns the character left, which swaps the back and the forward actions of the sequences.
    void setFacing(int value) noexcept {
        facing = value < 0 ? -1 : 1;
    }
    [[nodiscard]] int getFacing() const noexcept {
        return facing;
    }
    // A frozen map keeps the age of its buffered presses, as the hit stop of a fighting game does, except the presses of actions without a buffer, which last their one step.
    void setFrozen(bool value) noexcept {
        frozen = value;
    }
    [[nodiscard]] bool isFrozen() const noexcept {
        return frozen;
    }

    // Plays the masks of a player of a recording in place of the bindings of the actions named like its buttons. Each fixed step takes the mask of the current step of the playback, so the step state, the buffered presses and the sequences of those actions replay exactly, while their bindings read as up. The app advances the playback after its steps. Throws `std::invalid_argument` for a player that the recording does not have.
    void play(std::shared_ptr<const Playback> value, std::size_t player);
    // Gives the played actions back to their bindings, which wait until they let go.
    void stop() noexcept;
    [[nodiscard]] bool isPlaying() const noexcept {
        return playback != nullptr;
    }

    // Adds a context or changes the one with the same name. An action whose control a change takes or gives back reads as up until its bindings let go. Throws `std::invalid_argument` for a context without a name.
    void setContext(Context value);
    // Throws `std::invalid_argument` while an action belongs to the context.
    void removeContext(std::string_view name);
    [[nodiscard]] std::span<const Context> getContexts() const noexcept {
        return contexts;
    }

    void define(Action action);
    void remove(std::string_view name);
    void clear() noexcept;
    [[nodiscard]] const Action* findAction(std::string_view name) const noexcept;
    [[nodiscard]] std::vector<std::string> getNames() const;
    [[nodiscard]] std::size_t size() const noexcept {
        return actions.size();
    }

    // Throws `std::invalid_argument` for one gamepad at an index from `Input::kMaxGamepads` on.
    void setDevices(Devices value);
    [[nodiscard]] const Devices& getDevices() const noexcept {
        return devices;
    }
    [[nodiscard]] bool readsGamepad(std::size_t index) const noexcept;
    [[nodiscard]] float getPressThreshold() const noexcept {
        return pressThreshold;
    }
    // Takes a threshold above 0 and up to 1 and throws `std::invalid_argument` for any other value.
    void setPressThreshold(float value);
    // Blocked input, such as during a scene change or while the app is halted, reads every action as up. An action still down when input returns stays up until its bindings let go, so a key held across a scene change never reads as a second press. The triggers measure time by the seconds of the frame of the input.
    void update(const Input& input, const VirtualInput& virtualInput, bool blocked);

    // A key or gamepad button pressed while the UI captures it stays with the UI until it is released, and every binding reads it as up meanwhile, and so does a mouse button pressed while the UI owns the pointer. A press the game took stays with the game the same way, also when the pointer passes over the UI. An axis is pressed while it leans past the press threshold, and a captured axis also holds the stick it belongs to.
    void setCapture(const Capture& value) noexcept {
        capture = value;
    }
    [[nodiscard]] bool isKeyCaptured(Key key) const noexcept;
    [[nodiscard]] bool isMouseButtonCaptured(MouseButton button) const noexcept;
    [[nodiscard]] bool isGamepadButtonCaptured(std::size_t index, GamepadButton button) const noexcept;
    [[nodiscard]] bool isGamepadAxisCaptured(std::size_t index, GamepadAxis axis) const noexcept;

    [[nodiscard]] bool isDown(std::string_view name) const noexcept;
    // Whether the action went down or up in this update. Both hold for an action whose key or button was let go and pressed again since the last one, which stays down.
    [[nodiscard]] bool isPressed(std::string_view name) const noexcept;
    [[nodiscard]] bool isReleased(std::string_view name) const noexcept;
    [[nodiscard]] float getValue(std::string_view name) const noexcept;
    [[nodiscard]] math::Vec2 getVector(std::string_view name) const noexcept;

    // Reads everything of an action at once. A name that the map does not have reads as up, as the functions above read it, and `readAt` takes the place of an action in the order they were defined and throws `std::out_of_range` past the last.
    [[nodiscard]] Reading read(std::string_view name) const noexcept;
    [[nodiscard]] Reading readAt(std::size_t index) const;

    // Moves the edges that arrived since the previous fixed step into the step state, which the engine does at the start of every fixed step, and types the sequences. A press reaches exactly one step, the first one after it, and a release that arrived together with its press reaches the step after that one. Buffered presses age by the seconds of the step.
    void beginStep(float stepSeconds) noexcept;
    [[nodiscard]] bool isStepPressed(std::string_view name) const noexcept;
    [[nodiscard]] bool isStepReleased(std::string_view name) const noexcept;
    // Whether the action is down in this step, or was pressed since the previous one, so a tap shorter than a step still holds it for one step.
    [[nodiscard]] bool isStepDown(std::string_view name) const noexcept;

    // Returns `true` once for each press, from the frame of the press until the end of the first fixed step after it and for the buffer of the action beyond that step, and takes the press so nothing reads it again.
    bool consumePress(std::string_view name) noexcept;

  private:
    // Seconds that the age of a buffered press may pass its buffer by, so a buffer that is a whole number of steps keeps its last step despite rounding.
    static constexpr float kBufferTolerance = 1.0e-4F;
    static constexpr std::size_t kNoAction = std::numeric_limits<std::size_t>::max();

    // How a binding holds its action in an update: not at all, since the update before, newly, again after it let go since then, or for a tap that is over already.
    enum class Grip : std::uint8_t {
        None,
        Held,
        Fresh,
        Again,
        Passed,
    };

    // A press of an action that a sequence names, at the time of its fixed step.
    struct Press {
        std::size_t action = 0;
        double time = 0.0;
    };

    struct State {
        Action action;
        bool down = false;
        bool pressed = false;
        bool released = false;
        bool held = false;
        float value = 0.0F;
        math::Vec2 vector{};
        bool pendingPress = false;
        bool pendingRelease = false;
        bool releaseAfterPress = false;
        bool stepDown = false;
        bool stepPressed = false;
        bool stepReleased = false;
        bool buffered = false;
        bool bufferStepped = false;
        float bufferAge = 0.0F;
        bool bound = false;
        // Whether every control that held the action in the last update was let go before it, so the next press is a new one.
        bool passed = false;
        float boundSeconds = 0.0F;
        bool tapped = false;
        float sinceTap = 0.0F;
        bool doubled = false;
        // The number that a trigger of a plugin keeps for the action between the updates.
        double triggerMemory = 0.0;
        bool enabled = true;
        bool settling = false;
        // Whether a sequence names the action, and whether a recording plays it.
        bool sequenced = false;
        bool played = false;
        // The actions that the steps of a sequence name, by their place in the map, `kNoAction` for a name that the map does not have.
        std::vector<std::size_t> steps{};
        // One flag for each binding of the lists of the action, in the order of `Action::getLists`, set for a binding whose control an enabled context of a higher priority binds.
        std::vector<std::uint8_t> shadowed{};
    };

    // Keeps the actions that went down or up in this update for `notify`, in storage that the next update reuses.
    void collectEdges();
    void addEdge(const State& state, ActionEvent event);
    void updateAction(State& state, const Input& input, const VirtualInput& virtualInput, bool blocked);

    // How the bindings of an action hold it together. A binding that holds it since before keeps the action whatever the others do, so a remote that reports one press as a key and as a button of its gamepad presses once.
    [[nodiscard]] Grip readGrip(const State& state, const ActionSources::Source* source, const Input& input, const VirtualInput& virtualInput) const noexcept;
    [[nodiscard]] Grip getGrip(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept;
    [[nodiscard]] static Grip toGrip(bool wentDown, bool wentUp, bool down) noexcept;
    [[nodiscard]] static Grip join(Grip left, Grip right) noexcept;
    [[nodiscard]] bool applyTrigger(State& state, bool bound, bool again, const Input& input) const;
    void trackStepEdges(State& state, bool blocked) noexcept;
    void playStep() noexcept;
    void typeSequences() noexcept;
    [[nodiscard]] bool completes(const State& sequence) const noexcept;
    [[nodiscard]] std::size_t resolveStep(std::size_t action) const noexcept;
    void refreshSequences();
    [[nodiscard]] std::size_t findIndex(std::string_view name) const noexcept;
    [[nodiscard]] static Directions readDirections(const core::Json& entry);
    void refreshContexts();
    void requireContext(const Action& action) const;
    [[nodiscard]] const Context* findContext(std::string_view name) const noexcept;
    [[nodiscard]] int getPriority(const Action& action) const noexcept;
    [[nodiscard]] bool isEnabled(const Action& action) const noexcept;
    [[nodiscard]] bool isTaken(const Binding& binding, int priority) const noexcept;
    [[nodiscard]] static bool overlaps(const Binding& first, const Binding& second) noexcept;
    [[nodiscard]] static std::optional<GamepadStick> getStickOfAxis(GamepadAxis axis) noexcept;
    [[nodiscard]] static Context readContext(const core::Json& entry);

    // Lua hands an empty table over as an empty object, which reads as an empty list.
    [[nodiscard]] static bool isList(const core::Json& value) noexcept;
    [[nodiscard]] static std::vector<Binding> parseBindings(const core::Json& action, const char* field);
    [[nodiscard]] static Binding parseBinding(const core::Json& entry);
    [[nodiscard]] static float readModifier(const core::Json& entry, const char* key, float fallback, float lowest, float highest);
    static void saveModifier(core::Json& entry, const char* key, float value, float fallback);
    [[nodiscard]] static core::Json saveBindings(const std::vector<Binding>& list);

    // Rejects binding lists the type of the action never reads, so a misplaced binding never goes unnoticed.
    static void validate(const Action& action);

    [[nodiscard]] float getBindingValue(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept;
    [[nodiscard]] math::Vec2 getBindingVector(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept;
    [[nodiscard]] math::Vec2 getTilt(const Input& input) const noexcept;
    [[nodiscard]] static math::Vec4 getControl(const Binding& binding, const Input& input) noexcept;
    [[nodiscard]] float getStrongest(const std::vector<Binding>& list, const std::uint8_t* shadowed, const ActionSources::Source* source, const Input& input, const VirtualInput& virtualInput) const noexcept;
    [[nodiscard]] static bool isStoodIn(const Binding& binding, const ActionSources::Source* source) noexcept;
    [[nodiscard]] std::string_view getVirtualName(const Binding& binding) const noexcept;
    [[nodiscard]] const State* find(std::string_view name) const noexcept;
    [[nodiscard]] static Reading toReading(const State& state) noexcept;
    [[nodiscard]] bool isStickCaptured(std::size_t index, GamepadStick stick) const noexcept;
    void holdCaptured(const Input& input) noexcept;

    std::vector<State> actions;
    core::Signal<const Edge&> pressed;
    core::Signal<const Edge&> released;
    std::vector<Edge> edges;
    std::size_t edgeCount = 0;
    std::vector<Context> contexts;
    std::optional<Directions> directions;
    std::size_t backAction = kNoAction;
    std::size_t forwardAction = kNoAction;
    int facing = 1;
    bool frozen = false;
    core::RingBuffer<Press> presses{Trigger::kMaxSequence};
    double stepTime = 0.0;
    std::shared_ptr<const Playback> playback;
    std::size_t playedPlayer = 0;
    // The actions named like the buttons of the recording that plays, by their place in the map.
    std::vector<std::size_t> playedActions;
    std::uint32_t playedMask = 0;
    Devices devices;
    mutable std::string virtualName;
    float pressThreshold = 0.5F;
    Capture capture;
    std::bitset<Controls::kKeyCount> capturedKeys;
    std::bitset<Controls::kMouseButtonCount> capturedMouseButtons;
    std::array<std::bitset<Controls::kGamepadButtonCount>, Input::kMaxGamepads> capturedButtons;
    std::array<std::bitset<Controls::kGamepadAxisCount>, Input::kMaxGamepads> capturedAxes;
    std::array<std::bitset<Controls::kGamepadAxisCount>, Input::kMaxGamepads> leaningAxes;
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::ActionMap::Binding::Prefix> : EnumTable<haylen::input::ActionMap::Binding::Prefix> {
    static constexpr std::array<Entry, 9> kNames{{
        {"key", Value::Key},
        {"mouse", Value::Mouse},
        {"button", Value::Button},
        {"axis", Value::Axis},
        {"stick", Value::Stick},
        {"tilt", Value::Tilt},
        {"rotary", Value::Rotary},
        {"virtual", Value::Virtual},
        {"virtualStick", Value::VirtualStick},
    }};
};

template <> struct EnumNames<haylen::input::ActionMap::Binding::Turn> : EnumTable<haylen::input::ActionMap::Binding::Turn> {
    static constexpr std::array<Entry, 2> kNames{{{"clockwise", Value::Clockwise}, {"counterClockwise", Value::CounterClockwise}}};
};

template <> struct EnumNames<haylen::input::ActionMap::Binding::Stick> : EnumTable<haylen::input::ActionMap::Binding::Stick> {
    static constexpr std::array<Entry, 3> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"tilt", Value::Tilt}}};
};

template <> struct EnumNames<haylen::input::ActionMap::Trigger::Type> : EnumTable<haylen::input::ActionMap::Trigger::Type> {
    static constexpr std::array<Entry, 7> kNames{{{"press", Value::Press}, {"release", Value::Release}, {"hold", Value::Hold}, {"tap", Value::Tap}, {"doubleTap", Value::DoubleTap}, {"chord", Value::Chord}, {"sequence", Value::Sequence}}};
};

template <> struct EnumNames<haylen::input::ActionMap::Devices::Gamepads> : EnumTable<haylen::input::ActionMap::Devices::Gamepads> {
    static constexpr std::array<Entry, 3> kNames{{{"every", Value::Every}, {"one", Value::One}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::input::ActionMap::Action::Type> : EnumTable<haylen::input::ActionMap::Action::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"button", Value::Button}, {"axis", Value::Axis}, {"vector", Value::Vector}}};
};

} // namespace haylen::core
