#pragma once

#include <array>
#include <string_view>

#include "haylen/ui/accessibility/DrawnElements.hpp"

struct lua_State;

namespace haylen::lua::ui {

// Describes to screen readers the elements of what a node draws itself through `gui:describeElements`, such as the pieces of a game in a play area, read from one list of tables in one pass.
class DrawnElementsBinding final {
  public:
    // Reads `gui:describeElements(id, elements)`, which returns nothing.
    static int describe(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 14> kFields{"id", "parent", "bounds", "role", "roleDescription", "label", "value", "hint", "disabled", "checked", "selected", "expanded", "busy", "actions"};

    static void readField(lua_State* L, std::string_view key, haylen::ui::DrawnElements::Element& element);
    static void readState(lua_State* L, std::string_view key, haylen::platform::AccessibilityElement::State state, haylen::ui::DrawnElements::Element& element);
    static void readActions(lua_State* L, haylen::ui::DrawnElements::Element& element);
};

} // namespace haylen::lua::ui
