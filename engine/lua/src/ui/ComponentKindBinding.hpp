#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/Theme.hpp"
#include "runtime/PropertySlots.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua::ui {

// Adds the component kinds of scripts with `ui.addComponent`, whose nodes take the properties that the kind declares and hold the tree that its function `build` makes from them.
class ComponentKindBinding final {
  public:
    // Adds the kind named at index 1 from the definition `{properties, build, paint, parts, states, events, playerProperties, styleProperties, style, variants}` at index 2, with the options of an owner at index 3, and pushes the connection that removes it. The kind ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 10> kDefinitionFields{"properties", "build", "paint", "parts", "states", "events", "playerProperties", "styleProperties", "style", "variants"};

    // The name of the registered type of the properties of a kind, its name with a capital first letter.
    [[nodiscard]] static std::string getTypeName(std::string_view kind);

    // Asks for a restart of the app when a kind that a hot reload adds declares other properties, parts, states or style properties than the held kind of the name, and throws the reason unless `PropertySlots::describe` does.
    static void requireSameNodes(haylen::core::Engine& engine, const haylen::ui::KindDescriptor* held, const haylen::ui::ComponentRegistry::Kind& description, std::span<const PropertySlots::Property> properties, const std::string& name);

    // Reads the style of a kind and the styles of its variants, as the component styles of a theme read them.
    [[nodiscard]] static haylen::ui::Theme::KindStyles readStyles(const lua::Options& fields, std::string_view kind);
};

} // namespace haylen::lua::ui
