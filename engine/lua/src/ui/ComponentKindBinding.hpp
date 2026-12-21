#pragma once

#include <array>
#include <string>
#include <string_view>

struct lua_State;

namespace haylen::lua::ui {

// Adds the component kinds of scripts with `ui.addComponent`, whose nodes take the properties that the kind declares and hold the tree that its function `build` makes from them.
class ComponentKindBinding final {
  public:
    // Adds the kind named at index 1 from the definition `{properties, build[, parts][, states]}` at index 2, with the options of an owner at index 3, and pushes the connection that removes it. The kind ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kDefinitionFields{"properties", "build", "paint", "parts", "states"};

    // The name of the registered type of the properties of a kind, its name with a capital first letter.
    [[nodiscard]] static std::string getTypeName(std::string_view kind);
};

} // namespace haylen::lua::ui
