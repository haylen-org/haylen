#include "ui/ComponentKindBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"
#include "ui/ScriptedComponent.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

int ComponentKindBinding::add(lua_State* L) {
    std::string name = luaL_checkstring(L, 1);
    const bool named = !name.empty() && std::islower(static_cast<unsigned char>(name.front())) != 0 && std::ranges::all_of(name, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; });
    if (!named) {
        throw std::invalid_argument("A component kind of Lua needs a name of letters and digits that starts with a lowercase letter, such as \"profileCard\".");
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kDefinitionFields});
    const PropertySlots::Owner owner{.noun = "component kind", .name = name};

    std::vector<PropertySlots::Property> properties;
    lua_getfield(L, 2, "properties");
    if (!lua_isnil(L, -1)) {
        properties = PropertySlots::read(L, lua_gettop(L), owner);
    }

    lua_pop(L, 1);

    haylen::ui::ComponentRegistry::Kind description;
    fields.read("parts", description.parts);
    fields.read("states", description.states);
    fields.read("events", description.events);
    fields.read("playerProperties", description.playerProperties);
    std::optional<haylen::core::Json> styleProperties;
    fields.read("styleProperties", styleProperties);
    description.styleProperties = haylen::ui::StyleProperty::readAll(styleProperties.value_or(haylen::core::Json()), name);
    description.styles = readStyles(fields, name);

    const int build = lua_getfield(L, 2, "build");
    const int paint = lua_getfield(L, 2, "paint");
    lua_pop(L, 2);
    if ((build != LUA_TNIL && build != LUA_TFUNCTION) || (paint != LUA_TNIL && paint != LUA_TFUNCTION) || (build == LUA_TNIL && paint == LUA_TNIL)) {
        throw std::invalid_argument("The component kind \"" + name + "\" needs the function \"build\", which returns the node table of the tree of a node from its properties, the function \"paint\", which records the drawings of a node into a list, or both.");
    }

    // A kind of the name is refused before its type registers, so a taken name leaves no type behind.
    haylen::ui::ComponentRegistry& components = UiBinding::getUi(L).getComponents();
    if (!components.canAdd(name)) {
        throw std::invalid_argument(haylen::ui::ComponentRegistry::describeTaken(name));
    }

    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (engine.getPhase() == haylen::core::Engine::Phase::Reload) {
        const haylen::ui::KindDescriptor* answering = components.findKind(name);
        requireSameNodes(engine, answering != nullptr && !answering->isBuiltIn() ? answering : nullptr, description, properties, name);
    }

    description.type = &PropertySlots::describe(engine.getTypes(), getTypeName(name), properties, owner);

    auto kind = std::make_shared<ScriptedComponent::Kind>(name, std::move(properties), lua::Runtime::getMainThread(L));
    kind->build = lua::Owners::readFunction(L, 2, "build", listener.owner);
    kind->paint = lua::Owners::readFunction(L, 2, "paint", listener.owner);
    description.create = [kind] { return std::make_unique<ScriptedComponent>(kind); };
    description.shared = kind;

    haylen::core::Connection connection = components.add(std::move(name), std::move(description), listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// The type registry keeps the properties of a kind for the whole run of the app, and the nodes that show keep the styles that name its parts, so a saved module that changes either restarts the app.
void ComponentKindBinding::requireSameNodes(haylen::core::Engine& engine, const haylen::ui::KindDescriptor* held, const haylen::ui::ComponentRegistry::Kind& description, std::span<const PropertySlots::Property> properties, const std::string& name) {
    if (PropertySlots::changes(engine.getTypes(), getTypeName(name), properties)) {
        engine.requestRestart();
        return;
    }

    if (held != nullptr && !held->declares(description.parts, description.states, description.styleProperties)) {
        engine.requestRestart();
        throw std::invalid_argument("The component kind \"" + name + "\" holds other parts, states or style properties than the nodes that show were made with. Restart the app to change them.");
    }
}

// The options `style` and `variants` are the styles of the kind in the form that kinds of plugins give them through the contract.
haylen::ui::Theme::KindStyles ComponentKindBinding::readStyles(const lua::Options& fields, std::string_view kind) {
    std::optional<haylen::core::Json> style;
    std::optional<haylen::core::Json> variants;
    fields.read("style", style);
    fields.read("variants", variants);
    haylen::core::Json styles;
    if (style) {
        styles["style"] = std::move(*style);
    }

    if (variants) {
        styles["variants"] = std::move(*variants);
    }

    return haylen::ui::Theme::KindStyles::fromJson(styles, kind);
}

std::string ComponentKindBinding::getTypeName(std::string_view kind) {
    std::string name(kind);
    name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
    return name;
}

} // namespace haylen::lua::ui
