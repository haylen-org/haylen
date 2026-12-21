#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"

namespace haylen::ui {

// The actions that move the UI focus, press the focused control, go back, open context menus, move the focus between a play area and the controls and page through collections: `uiAccept`, `uiCancel`, `uiLeft`, `uiRight`, `uiUp`, `uiDown`, `uiMenu`, `uiFocus`, `uiPagePrevious`, `uiPageNext`, `uiFirst` and `uiLast`. An app remaps one by defining an action with its name in its action map, and the others keep their built-in bindings.
class NavigationInput final {
  public:
    enum class Action : std::uint8_t {
        Accept,
        Cancel,
        Left,
        Right,
        Up,
        Down,
        Menu,
        Focus,
        PagePrevious,
        PageNext,
        First,
        Last,
    };

    static constexpr std::size_t kActionCount = 12;

    // The actions by the names that action maps give them, which an app defines to remap one.
    class ActionNames final : public core::EnumTable<Action, ActionNames> {
      public:
        static constexpr std::array<Entry, kActionCount> kNames{{{"uiAccept", Value::Accept}, {"uiCancel", Value::Cancel}, {"uiLeft", Value::Left}, {"uiRight", Value::Right}, {"uiUp", Value::Up}, {"uiDown", Value::Down}, {"uiMenu", Value::Menu}, {"uiFocus", Value::Focus}, {"uiPagePrevious", Value::PagePrevious}, {"uiPageNext", Value::PageNext}, {"uiFirst", Value::First}, {"uiLast", Value::Last}}};
    };

    NavigationInput();

    // Reads every action with the bindings the app map gives it when it defines it and with the built-in bindings otherwise, from the gamepads that the app map reads. The UI reads the presses it captures from the app map itself, and blocked input, such as during a scene transition, holds every action up until it is released, like the actions of the app map. While a play area has the focus, the presses of the directions, accept and menu belong to the game, so they read as up until they are released, even once the focus moved to a control. The keys that `taken` marks, which nodes of the GUIs took, press no action while they are down.
    void update(const input::ActionMap& actions, const input::Input& devices, const input::VirtualInput& virtualInput, const std::bitset<input::Controls::kKeyCount>& taken, bool blocked, bool playing);

    // The bindings an action reads, remapped by the app or built in.
    [[nodiscard]] const std::vector<input::ActionMap::Binding>& getBindings(Action action) const;

    // Whether the UI hears the gamepad at the index, which is a gamepad that the default map of the app reads.
    [[nodiscard]] bool readsGamepad(std::size_t index) const noexcept {
        return resolved.readsGamepad(index);
    }

    [[nodiscard]] bool isDown(Action action) const noexcept {
        return down[static_cast<std::size_t>(action)];
    }
    [[nodiscard]] bool isPressed(Action action) const noexcept {
        return down[static_cast<std::size_t>(action)] && !wasDown[static_cast<std::size_t>(action)];
    }

  private:
    input::ActionMap defaults;
    input::ActionMap resolved;
    std::array<bool, kActionCount> down{};
    std::array<bool, kActionCount> wasDown{};
    std::array<bool, kActionCount> held{};
};

} // namespace haylen::ui
