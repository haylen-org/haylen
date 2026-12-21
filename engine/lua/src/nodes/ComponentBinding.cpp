#include "nodes/ComponentBinding.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/PropertyJson.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

void ComponentBinding::install(lua_State* L) {
    if (luaL_getmetatable(L, lua::Type<haylen::nodes::Component>::kName) != LUA_TNIL) {
        lua_pop(L, 1);
        return;
    }

    lua_pop(L, 1);
    lua::ClassBuilder<haylen::nodes::Component>(L).function("get", &lua::Binding::native<&get>).function("set", &lua::Binding::native<&set>).function("save", &lua::Binding::native<&save>).function("remove", &lua::Binding::native<&remove>).property("type", &lua::Binding::native<&type>).property("node", &lua::Binding::native<&node>).property("valid", &lua::Binding::native<&valid>).meta("__eq", &lua::Userdata::equal<haylen::nodes::Component>).install();
}

void ComponentBinding::push(lua_State* L, const haylen::nodes::Component& component) {
    if (!component.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<haylen::nodes::Component>(L, component);
}

std::shared_ptr<const haylen::nodes::ComponentType> ComponentBinding::checkType(lua_State* L, int index) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, index);
    std::shared_ptr<const haylen::nodes::ComponentType> found = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes().find(name);
    if (!found) {
        luaL_error(L, "No component type is named \"%s\". Register it in the component types of the nodes plugin.", std::string(name).c_str());
    }

    return found;
}

const haylen::core::TypeDescriptor::Property& ComponentBinding::checkProperty(lua_State* L, const haylen::nodes::ComponentType& componentType, std::string_view name) {
    const haylen::core::TypeDescriptor::Property* property = componentType.getValues().findProperty(name);
    if (property == nullptr) {
        luaL_error(L, "The \"%s\" component has no property \"%s\".", std::string(componentType.getName()).c_str(), std::string(name).c_str());
    }

    return *property;
}

haylen::core::Json ComponentBinding::readOptions(lua_State* L, int index, const haylen::nodes::ComponentType& componentType) {
    haylen::core::Json options = haylen::core::Json::object();
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            luaL_error(L, "The options of a component are a table of its properties by name.");
        }

        const std::string key = lua::Stack::read<std::string>(L, -2);
        const haylen::core::TypeDescriptor::Property& property = checkProperty(L, componentType, key);
        options[key] = haylen::nodes::PropertyJson::write(property, lua::VariantConverter::readProperty(L, -1, property));
        lua_pop(L, 1);
    }

    return options;
}

int ComponentBinding::addType(lua_State* L) {
    ScriptedComponentType::Definition definition = readType(L, 1);
    lua_getfield(L, 1, "run");
    if (!lua_isfunction(L, -1)) {
        throw std::invalid_argument("The component type \"" + definition.name + "\" needs the function \"run\", which receives the nodes of its components once for each phase.");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, lua_gettop(L), 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::nodes::NodesPlugin& plugin = engine.getService<haylen::nodes::NodesPlugin>();
    const haylen::core::TypeDescriptor& values = ScriptedComponentType::describeValues(engine.getTypes(), definition);
    auto type = std::make_shared<ScriptedComponentType>(values, std::move(definition), plugin.getComponentTypes(), lua::Runtime::getMainThread(L), listener.function);
    lua::Owners::pushConnection(L, listener, plugin.addComponentType(std::move(type), listener.lifetime));
    return 1;
}

ScriptedComponentType::Definition ComponentBinding::readType(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kTypeFields});

    ScriptedComponentType::Definition definition;
    lua::Table::readField(L, index, "name", definition.name);
    const bool named = !definition.name.empty() && std::islower(static_cast<unsigned char>(definition.name.front())) != 0 && std::ranges::all_of(definition.name, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; });
    if (!named) {
        throw std::invalid_argument("A component type of Lua needs a \"name\" of letters and digits that starts with a lowercase letter, such as \"spinner\".");
    }

    std::vector<lua_Integer> dimensions{2, 3};
    lua::Table::readField(L, index, "dimensions", dimensions);
    for (const lua_Integer dimension : dimensions) {
        if (dimension != 2 && dimension != 3) {
            throw std::invalid_argument("The \"dimensions\" of the component type \"" + definition.name + "\" are 2, 3 or both.");
        }

        definition.dimensions.push_back(static_cast<haylen::nodes::Dimension>(dimension));
    }

    definition.phases = {ScriptedComponentType::Phase::Update};
    lua::Table::readField(L, index, "phases", definition.phases);
    if (definition.dimensions.empty() || definition.phases.empty()) {
        throw std::invalid_argument("The component type \"" + definition.name + "\" needs at least one dimension and one phase.");
    }

    lua_getfield(L, index, "properties");
    if (!lua_isnil(L, -1)) {
        definition.properties = readProperties(L, lua_gettop(L), definition.name);
    }

    lua_pop(L, 1);
    return definition;
}

// The properties keep the order of their names, so the type of their values is the same however Lua orders the table.
std::vector<ScriptedComponentType::Property> ComponentBinding::readProperties(lua_State* L, int index, const std::string& type) {
    luaL_checktype(L, index, LUA_TTABLE);
    std::vector<ScriptedComponentType::Property> properties;
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::invalid_argument("The \"properties\" of the component type \"" + type + "\" map the names of the properties to their default values.");
        }

        haylen::core::Variant value = lua::VariantConverter::read(L, -1);
        if (value.getKind() == haylen::core::Variant::Kind::Integer) {
            value = haylen::core::Variant::fromNumber(static_cast<double>(value.getInteger()));
        }

        const haylen::core::Variant::Kind kind = value.getKind();
        if (kind == haylen::core::Variant::Kind::Null || kind == haylen::core::Variant::Kind::Object || kind == haylen::core::Variant::Kind::List || kind == haylen::core::Variant::Kind::Map) {
            throw std::invalid_argument("The property \"" + std::string(lua_tostring(L, -2)) + "\" of the component type \"" + type + "\" takes a boolean, a number, a string, a vector, a quaternion or a color as its default value.");
        }

        properties.push_back({.name = lua_tostring(L, -2), .defaultValue = std::move(value)});
        lua_pop(L, 1);
    }

    if (properties.size() > ScriptedComponentType::kMaxProperties) {
        throw std::invalid_argument("The component type \"" + type + "\" holds more properties than the 64 that a component type of Lua takes.");
    }

    std::ranges::sort(properties, {}, &ScriptedComponentType::Property::name);
    return properties;
}

int ComponentBinding::types(lua_State* L) {
    const auto& registered = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes().getTypes();
    lua_createtable(L, static_cast<int>(registered.size()), 0);
    for (std::size_t index = 0; index < registered.size(); ++index) {
        const haylen::nodes::ComponentType& componentType = *registered[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, componentType.getName());
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, std::vector<haylen::nodes::ComponentType::Phase>(componentType.getPhases().begin(), componentType.getPhases().end()));
        lua_setfield(L, -2, "phases");

        const std::span<const haylen::nodes::Dimension> dimensions = componentType.getDimensions();
        lua_createtable(L, static_cast<int>(dimensions.size()), 0);
        for (std::size_t slot = 0; slot < dimensions.size(); ++slot) {
            lua_pushinteger(L, static_cast<lua_Integer>(dimensions[slot]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(slot + 1));
        }

        lua_setfield(L, -2, "dimensions");

        lua_newtable(L);
        lua_Integer place = 0;
        for (const haylen::core::TypeDescriptor* owner = &componentType.getValues(); owner != nullptr; owner = owner->getBase()) {
            for (const haylen::core::TypeDescriptor::Property& property : owner->getProperties()) {
                lua_createtable(L, 0, 4);
                lua::Stack::push(L, property.getName());
                lua_setfield(L, -2, "name");
                lua::Stack::push(L, property.getKind());
                lua_setfield(L, -2, "kind");
                lua::Stack::push(L, property.getUnit());
                lua_setfield(L, -2, "unit");
                lua::Stack::push(L, property.getFlags().serialize);
                lua_setfield(L, -2, "saved");
                lua_rawseti(L, -2, ++place);
            }
        }

        lua_setfield(L, -2, "properties");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int ComponentBinding::addComponent(lua_State* L) {
    const haylen::nodes::Node& owner = NodeBinding::checkNode(L, 1);
    const std::shared_ptr<const haylen::nodes::ComponentType> componentType = checkType(L, 2);
    const haylen::core::Json options = readOptions(L, 3, *componentType);
    push(L, owner.addComponent(componentType, options));
    return 1;
}

int ComponentBinding::component(lua_State* L) {
    push(L, NodeBinding::checkNode(L, 1).findComponent(checkType(L, 2)));
    return 1;
}

int ComponentBinding::components(lua_State* L) {
    const std::vector<haylen::nodes::Component> held = NodeBinding::checkNode(L, 1).getComponents();
    lua_createtable(L, static_cast<int>(held.size()), 0);
    for (std::size_t index = 0; index < held.size(); ++index) {
        push(L, held[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int ComponentBinding::removeComponent(lua_State* L) {
    const haylen::nodes::Node& owner = NodeBinding::checkNode(L, 1);
    owner.getTree().getComponents().remove(owner, *checkType(L, 2));
    return 0;
}

int ComponentBinding::saveComponents(lua_State* L) {
    const haylen::nodes::Node& owner = NodeBinding::checkNode(L, 1);
    lua::JsonConverter::push(L, owner.getTree().getComponents().save(owner));
    return 1;
}

int ComponentBinding::loadComponents(lua_State* L) {
    const haylen::nodes::Node& owner = NodeBinding::checkNode(L, 1);
    const haylen::core::Json saved = lua::JsonConverter::read(L, 2);
    owner.getTree().getComponents().load(owner, saved.is_array() && saved.empty() ? haylen::core::Json::object() : saved, lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes());
    return 0;
}

int ComponentBinding::get(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::core::TypeDescriptor::Property& property = checkProperty(L, *component.getType(), name);
    lua::VariantConverter::pushProperty(L, property, component.get(name));
    return 1;
}

int ComponentBinding::set(lua_State* L) {
    haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::core::TypeDescriptor::Property& property = checkProperty(L, *component.getType(), name);
    component.set(name, lua::VariantConverter::readProperty(L, 3, property));
    return 0;
}

int ComponentBinding::save(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).save());
    return 1;
}

int ComponentBinding::remove(lua_State* L) {
    lua::Userdata::check<haylen::nodes::Component>(L, 1).remove();
    return 0;
}

int ComponentBinding::type(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).getType()->getName());
    return 1;
}

int ComponentBinding::node(lua_State* L) {
    NodeBinding::pushNode(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).getNode());
    return 1;
}

int ComponentBinding::valid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).isValid());
    return 1;
}

} // namespace haylen::lua::nodes
