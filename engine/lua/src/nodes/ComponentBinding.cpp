#include "nodes/ComponentBinding.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/PropertyJson.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

namespace haylen::lua::nodes {

void ComponentBinding::install(lua_State* L) {
    if (luaL_getmetatable(L, lua::Type<haylen::nodes::Component>::kName) != LUA_TNIL) {
        lua_pop(L, 1);
        return;
    }

    lua_pop(L, 1);
    lua::ClassBuilder<haylen::nodes::Component>(L).function("get", &lua::Binding::native<&get>).function("set", &lua::Binding::native<&set>).function("save", &lua::Binding::native<&save>).function("remove", &lua::Binding::native<&remove>).function("on", &lua::Binding::native<&on>).function("emit", &lua::Binding::native<&emit>).property("type", &lua::Binding::native<&type>).property("node", &lua::Binding::native<&node>).property("instance", &lua::Binding::native<&instance>).property("valid", &lua::Binding::native<&valid>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::nodes::Component>>).install();
}

void ComponentBinding::push(lua_State* L, const haylen::nodes::Component& component) {
    if (!component.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<haylen::nodes::Component>(L, component);
}

std::shared_ptr<const haylen::nodes::ComponentType> ComponentBinding::findType(lua_State* L, int index) {
    return lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes().find(lua::Stack::read<std::string_view>(L, index));
}

std::shared_ptr<const haylen::nodes::ComponentType> ComponentBinding::checkType(lua_State* L, int index) {
    std::shared_ptr<const haylen::nodes::ComponentType> found = findType(L, index);
    if (!found) {
        const std::string_view name = lua::Stack::read<std::string_view>(L, index);
        const haylen::nodes::ComponentTypes& known = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes();
        throw std::runtime_error(std::format("No component type is named \"{}\". Register it in the component types of the nodes plugin.{}", name, haylen::core::SimilarName::ask(name, known.getTypes(), &haylen::nodes::ComponentType::getName)));
    }

    return found;
}

const haylen::core::TypeDescriptor::Property& ComponentBinding::checkProperty(const haylen::nodes::ComponentType& componentType, std::string_view name) {
    const haylen::core::TypeDescriptor::Property* property = componentType.getValues().findProperty(name);
    if (property == nullptr) {
        throw std::runtime_error(std::format("The \"{}\" component has no property \"{}\".{}", componentType.getName(), name, haylen::core::SimilarName::ask(name, componentType.getValues().getProperties(), &haylen::core::TypeDescriptor::Property::getName)));
    }

    return *property;
}

haylen::core::Json ComponentBinding::readOptions(lua_State* L, int index, const haylen::nodes::ComponentType& componentType) {
    haylen::core::Json options = haylen::core::Json::object();
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("The options of a component are a table of its properties by name.");
        }

        const std::string key = lua::Stack::read<std::string>(L, -2);
        const haylen::core::TypeDescriptor::Property& property = checkProperty(componentType, key);
        options[key] = haylen::nodes::PropertyJson::write(property, lua::VariantConverter::readProperty(L, -1, property));
        lua_pop(L, 1);
    }

    return options;
}

int ComponentBinding::addType(lua_State* L) {
    lua_settop(L, 2);
    ScriptedComponentType::Definition definition = readType(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    std::shared_ptr<ComponentScript> script = ComponentScript::read(L, 1, definition.name, definition.properties, listener.owner);
    std::shared_ptr<lua::Owners::Function> batch = lua::Owners::readFunction(L, 1, "run", listener.owner);
    if (!batch && script->isEmpty()) {
        throw std::invalid_argument("The component type \"" + definition.name + "\" needs a function to call: \"run\", which receives the nodes of its components once for each phase, or a hook that each component runs, such as \"start\" or \"update\".");
    }

    setPhases(definition, batch != nullptr, *script);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::nodes::NodesPlugin& plugin = engine.getService<haylen::nodes::NodesPlugin>();

    // The type registry keeps the properties of a type for the whole run of the app, so a saved module that changes them restarts it.
    if (engine.getPhase() == haylen::core::Engine::Phase::Reload && ScriptedComponentType::changesValues(engine.getTypes(), definition)) {
        engine.requestRestart();
    }

    const haylen::core::TypeDescriptor& values = ScriptedComponentType::describeValues(engine.getTypes(), definition);
    auto type = std::make_shared<ScriptedComponentType>(values, std::move(definition), plugin.getComponentTypes(), lua::Runtime::getMainThread(L), std::move(batch), std::move(script));
    lua::Owners::pushConnection(L, listener, plugin.addComponentType(std::move(type), listener.lifetime));
    return 1;
}

ScriptedComponentType::Definition ComponentBinding::readType(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kTypeFields, ComponentScript::kFields});

    ScriptedComponentType::Definition definition;
    fields.read("name", definition.name);
    const bool named = !definition.name.empty() && std::islower(static_cast<unsigned char>(definition.name.front())) != 0 && std::ranges::all_of(definition.name, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0; });
    if (!named) {
        throw std::invalid_argument("A component type of Lua needs a \"name\" of letters and digits that starts with a lowercase letter, such as \"spinner\".");
    }

    std::vector<lua_Integer> dimensions{2, 3};
    fields.read("dimensions", dimensions);
    for (const lua_Integer dimension : dimensions) {
        if (dimension != 2 && dimension != 3) {
            throw std::invalid_argument("The \"dimensions\" of the component type \"" + definition.name + "\" are 2, 3 or both.");
        }

        definition.dimensions.push_back(static_cast<haylen::nodes::Dimension>(dimension));
    }

    fields.read("emits", definition.events);
    fields.read("phases", definition.batchPhases);
    if (definition.dimensions.empty()) {
        throw std::invalid_argument("The component type \"" + definition.name + "\" needs at least one dimension.");
    }

    lua_getfield(L, index, "properties");
    if (!lua_isnil(L, -1)) {
        definition.properties = PropertySlots::read(L, lua_gettop(L), {.noun = "component type", .name = definition.name});
    }

    lua_pop(L, 1);
    return definition;
}

void ComponentBinding::setPhases(ScriptedComponentType::Definition& definition, bool batched, const ComponentScript& script) {
    if (!batched && !definition.batchPhases.empty()) {
        throw std::invalid_argument("The \"phases\" of the component type \"" + definition.name + "\" call its function \"run\", which it lacks. A hook runs in the phase that it is named after.");
    }

    if (batched && definition.batchPhases.empty()) {
        definition.batchPhases.push_back(haylen::nodes::Phase::Update);
    }

    definition.phases = definition.batchPhases;
    for (const haylen::nodes::Phase phase : script.getPhases()) {
        if (std::ranges::find(definition.phases, phase) == definition.phases.end()) {
            definition.phases.push_back(phase);
        }
    }
}

int ComponentBinding::types(lua_State* L) {
    const auto& registered = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes().getTypes();
    lua_createtable(L, static_cast<int>(registered.size()), 0);
    for (std::size_t index = 0; index < registered.size(); ++index) {
        const haylen::nodes::ComponentType& componentType = *registered[index];
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, componentType.getKey());
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, std::vector<std::string>(componentType.getEvents().begin(), componentType.getEvents().end()));
        lua_setfield(L, -2, "events");
        lua::Stack::push(L, std::vector<haylen::nodes::Phase>(componentType.getPhases().begin(), componentType.getPhases().end()));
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
    const haylen::nodes::Node& owner = NodeBinding::checkNode(L, 1);
    const std::shared_ptr<const haylen::nodes::ComponentType> componentType = findType(L, 2);
    push(L, componentType ? owner.findComponent(componentType) : haylen::nodes::Component{});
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
    if (const std::shared_ptr<const haylen::nodes::ComponentType> componentType = findType(L, 2)) {
        owner.getTree().getComponents().remove(owner, *componentType);
    }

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
    const haylen::core::TypeDescriptor::Property& property = checkProperty(*component.getType(), name);
    lua::VariantConverter::pushProperty(L, property, component.get(name));
    return 1;
}

int ComponentBinding::set(lua_State* L) {
    haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::core::TypeDescriptor::Property& property = checkProperty(*component.getType(), name);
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

int ComponentBinding::on(lua_State* L) {
    lua_settop(L, 4);
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    if (component.getType()->isBuiltIn() && ComponentEvents::push(L, 1, std::string(component.getType()->getName()))) {
        const int source = lua_gettop(L);
        lua_getfield(L, source, "on");
        for (const int argument : {source, 2, 3, 4}) {
            lua_pushvalue(L, argument);
        }

        lua_call(L, 4, 1);
        return 1;
    }

    const auto event = lua::Stack::read<std::string>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function](const haylen::core::Variant& value) {
        lua::Runtime::runReporting(main, [main, &function, &value] {
            lua::Runtime::protectedRun(main, [&function, &value](lua_State* state) {
                if (function->push(state)) {
                    lua::VariantConverter::push(state, value);
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
    lua::Owners::pushConnection(L, listener, component.on(event, std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

int ComponentBinding::emit(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    if (dynamic_cast<const ScriptedComponentType*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument(std::format("The component type \"{}\" tells its events by itself. Call \"emit\" on a component of a type that \"nodes.addComponentType\" added.", component.getType()->getName()));
    }

    lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().emit(component, lua::Stack::read<std::string_view>(L, 2), lua::VariantConverter::read(L, 3));
    return 0;
}

int ComponentBinding::type(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).getType()->getKey());
    return 1;
}

int ComponentBinding::node(lua_State* L) {
    NodeBinding::pushNode(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).getNode());
    return 1;
}

int ComponentBinding::instance(lua_State* L) {
    ScriptedComponentType::pushSelf(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

int ComponentBinding::valid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::nodes::Component>(L, 1).isValid());
    return 1;
}

} // namespace haylen::lua::nodes
