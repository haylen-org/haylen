#include "nodes/ComponentScript.hpp"

#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes {

using haylen::core::TypeDescriptor;
using haylen::nodes::Component;
using haylen::nodes::Phase;

ComponentScript::ComponentScript(lua_State* mainThread, std::string typeName, std::vector<Phase> hookPhases, std::shared_ptr<lua::Owners::Function> hookTable) : main(mainThread), name(std::move(typeName)), phases(std::move(hookPhases)), hooks(std::move(hookTable)) {}

std::shared_ptr<ComponentScript> ComponentScript::read(lua_State* L, int index, const std::string& typeName, std::span<const PropertySlots::Property> properties, int owner) {
    const int top = lua_gettop(L);
    const lua::Options fields = lua::Options::unchecked(L, index);
    std::vector<Phase> hookPhases;
    bool given = false;
    lua_createtable(L, 0, static_cast<int>(kFields.size()) + 1);
    const int table = lua_gettop(L);
    for (const std::string_view field : kFields) {
        if (!fields.push(field.data())) {
            continue;
        }

        given = true;
        const bool grouped = field == "methods" || field == "events";
        if (lua_type(L, -1) != (grouped ? LUA_TTABLE : LUA_TFUNCTION)) {
            throw std::invalid_argument(std::format("The \"{}\" of the component type \"{}\" must be a {}.", field, typeName, grouped ? "table" : "function"));
        }

        if (field == "methods") {
            copyFunctions(L, field, typeName);
        } else if (grouped) {
            copyEvents(L, typeName);
        }

        if (const std::optional<Phase> phase = haylen::core::EnumNames<Phase>::fromName(field)) {
            hookPhases.push_back(*phase);
        }

        lua_setfield(L, table, field.data());
    }

    if (!given) {
        lua_settop(L, top);
        return std::make_shared<ComponentScript>(lua::Runtime::getMainThread(L), typeName, std::move(hookPhases), nullptr);
    }

    lua_getfield(L, table, "methods");
    const int methods = lua_gettop(L);
    checkNames(L, methods, typeName, properties);
    pushMetatable(L, methods);
    lua_setfield(L, table, kMetatable);

    // A type whose hooks name no phase starts its components in the update.
    if (hookPhases.empty()) {
        hookPhases.push_back(Phase::Update);
    }

    lua_pushvalue(L, table);
    lua_pushcclosure(L, &lua::Binding::native<&getHooks>, 1);
    auto holder = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), owner);
    lua_settop(L, top);
    return std::make_shared<ComponentScript>(lua::Runtime::getMainThread(L), typeName, std::move(hookPhases), std::move(holder));
}

void ComponentScript::copyFunctions(lua_State* L, std::string_view field, const std::string& typeName) {
    const int functions = lua_gettop(L);
    lua_newtable(L);
    lua_pushnil(L);
    while (lua_next(L, functions) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || !lua_isfunction(L, -1)) {
            throw std::invalid_argument(std::format("The \"{}\" of the component type \"{}\" are functions by their names.", field, typeName));
        }

        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, functions + 1);
    }

    lua_replace(L, functions);
}

void ComponentScript::copyEvents(lua_State* L, const std::string& typeName) {
    const int events = lua_gettop(L);
    lua_newtable(L);
    lua_pushnil(L);
    while (lua_next(L, events) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || !lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The \"events\" of the component type \"{}\" are tables of functions by the names of component types, or \"node\" for the node.", typeName));
        }

        copyFunctions(L, "events", typeName);
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, events + 1);
    }

    lua_replace(L, events);
}

void ComponentScript::checkNames(lua_State* L, int methods, const std::string& typeName, std::span<const PropertySlots::Property> properties) {
    for (const std::string_view field : kSelfFields) {
        if (holdsMethod(L, methods, field.data())) {
            throw std::invalid_argument(std::format("The method \"{}\" of the component type \"{}\" takes the name of a field of \"self\". Give it another name.", field, typeName));
        }
    }

    for (const PropertySlots::Property& property : properties) {
        const bool taken = property.name == kSelfFields[0] || property.name == kSelfFields[1] || holdsMethod(L, methods, property.name.c_str());
        if (taken) {
            throw std::invalid_argument(std::format("The property \"{}\" of the component type \"{}\" takes the name of a field or a method of \"self\". Give it another name.", property.name, typeName));
        }
    }
}

bool ComponentScript::holdsMethod(lua_State* L, int methods, const char* name) {
    if (!lua_istable(L, methods)) {
        return false;
    }

    const bool held = lua_getfield(L, methods, name) != LUA_TNIL;
    lua_pop(L, 1);
    return held;
}

void ComponentScript::pushMetatable(lua_State* L, int methods) {
    lua_createtable(L, 0, 2);
    lua_pushvalue(L, methods);
    lua_pushcclosure(L, &lua::Binding::native<&readMember>, 1);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, &lua::Binding::native<&writeMember>);
    lua_setfield(L, -2, "__newindex");
}

int ComponentScript::getHooks(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    return 1;
}

bool ComponentScript::pushHooks(lua_State* L) const {
    if (hooks == nullptr || !hooks->push(L)) {
        return false;
    }

    lua_call(L, 0, 1);
    return true;
}

// Only the instance whose `start` runs can fail before it counts as started, so its script ends with the error.
void ComponentScript::run(Phase phase, float seconds, std::span<const std::shared_ptr<Instance>> instances, const std::shared_ptr<const haylen::nodes::ComponentType>& type) const {
    std::shared_ptr<Instance> starting;
    try {
        lua::Runtime::protectedRun(main, [&](lua_State* L) { callPhase(L, phase, seconds, instances, type, starting); });
    } catch (const std::exception& exception) {
        lua::Runtime::reportError(main, exception);
        if (starting) {
            starting->state = State::Failed;
            release(*starting);
        }
    }
}

// A hook may end any component of the phase, turn nodes off and remove the type, so the state of each one is read right before its call.
void ComponentScript::callPhase(lua_State* L, Phase phase, float seconds, std::span<const std::shared_ptr<Instance>> instances, const std::shared_ptr<const haylen::nodes::ComponentType>& type, std::shared_ptr<Instance>& starting) const {
    if (!pushHooks(L)) {
        return;
    }

    const int table = lua_gettop(L);
    lua::Stack::push(L, phase);
    const bool called = lua_rawget(L, table) == LUA_TFUNCTION;
    const int hook = lua_gettop(L);
    // clang-format off
    const auto rests = [](const Instance& instance) {
        return instance.state == State::Ended || instance.state == State::Failed || !instance.node.isWorldEnabled();
    };
    // clang-format on

    for (const std::shared_ptr<Instance>& instance : instances) {
        if (instance->revision != revision) {
            refresh(L, table, *instance);
        }

        if (rests(*instance)) {
            continue;
        }

        if (instance->state == State::Waiting) {
            starting = instance;
            start(L, table, *instance, type);
            starting.reset();
        }

        if (!called || rests(*instance)) {
            continue;
        }

        lua_pushvalue(L, hook);
        instance->self.push(L);
        lua::Stack::push(L, seconds);
        lua_call(L, 2, 0);
    }
}

void ComponentScript::start(lua_State* L, int table, Instance& instance, const std::shared_ptr<const haylen::nodes::ComponentType>& type) const {
    const int top = lua_gettop(L);
    lua_createtable(L, 0, 4);
    const int self = lua_gettop(L);
    NodeBinding::pushNode(L, instance.node);
    lua_setfield(L, self, "node");
    ComponentBinding::push(L, Component(instance.node, type));
    lua_setfield(L, self, "component");
    lua_getfield(L, table, kMetatable);
    lua_setmetatable(L, self);
    instance.self = lua::Reference(L, self);
    instance.state = State::Running;

    connect(L, table, instance);
    if (lua_getfield(L, table, "start") == LUA_TFUNCTION) {
        lua_pushvalue(L, self);
        lua_call(L, 1, 0);
    }

    lua_settop(L, top);
}

// A component that another hook ends keeps its state, and the revision counts from here on, so a handler that cannot connect raises its error once.
void ComponentScript::refresh(lua_State* L, int table, Instance& instance) const {
    instance.revision = revision;
    if (instance.state == State::Failed) {
        instance.state = State::Waiting;
    }

    if (instance.state != State::Running) {
        return;
    }

    instance.self.push(L);
    lua_getfield(L, table, kMetatable);
    lua_setmetatable(L, -2);
    lua_pop(L, 1);
    disconnect(L, instance);
    connect(L, table, instance);
}

void ComponentScript::pushSelf(lua_State* L, Instance& instance) const {
    if (!instance.self.isValid()) {
        lua_pushnil(L);
        return;
    }

    const int top = lua_gettop(L);
    if (instance.revision != revision && pushHooks(L)) {
        refresh(L, lua_gettop(L), instance);
    }

    lua_settop(L, top);
    instance.self.push(L);
}

void ComponentScript::disconnect(lua_State* L, Instance& instance) {
    if (!instance.listeners.isValid()) {
        return;
    }

    instance.listeners.push(L);
    lua::Owners::release(L, lua_gettop(L));
    lua_pop(L, 1);
    instance.listeners.reset();
}

void ComponentScript::connect(lua_State* L, int table, Instance& instance) const {
    const int top = lua_gettop(L);
    if (lua_getfield(L, table, "events") != LUA_TTABLE) {
        lua_settop(L, top);
        return;
    }

    const int events = lua_gettop(L);
    instance.self.push(L);
    const int self = lua_gettop(L);
    lua_createtable(L, 0, 1);
    lua_newtable(L);
    instance.listeners = lua::Reference(L, -1);
    lua_setfield(L, -2, "owner");
    const int options = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, events) != 0) {
        const int handlers = lua_gettop(L);
        const std::string source = lua::Stack::read<std::string>(L, handlers - 1);
        pushSource(L, instance.node, source);
        const int object = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, handlers) != 0) {
            const int handler = lua_gettop(L);
            lua_getfield(L, object, "on");
            lua_pushvalue(L, object);
            lua_pushvalue(L, handler - 1);
            lua_pushvalue(L, handler);
            lua_pushvalue(L, self);
            lua_pushcclosure(L, &lua::Binding::native<&callHandler>, 2);
            lua_pushvalue(L, options);
            lua_call(L, 4, 0);
            lua_settop(L, handler - 1);
        }

        lua_settop(L, handlers - 1);
    }

    lua_settop(L, top);
}

void ComponentScript::pushSource(lua_State* L, const haylen::nodes::Node& node, const std::string& source) const {
    if (source == kNodeEvents) {
        NodeBinding::pushNode(L, node);
        return;
    }

    lua::Stack::push(L, source);
    const std::shared_ptr<const haylen::nodes::ComponentType> sourceType = ComponentBinding::checkType(L, -1);
    const Component component = node.findComponent(sourceType);
    if (!component.isValid()) {
        throw std::invalid_argument(std::format("The component \"{}\" of the node \"{}\" hears the events of a \"{}\" component, which the node lacks. Add it before the \"{}\" component starts.", name, node.getPath(), source, name));
    }

    ComponentBinding::push(L, component);
    ComponentEvents::push(L, -1, source);
}

void ComponentScript::stop(const std::shared_ptr<Instance>& instance) const {
    const bool started = std::exchange(instance->state, State::Ended) == State::Running;
    if (!started) {
        return;
    }

    // clang-format off
    lua::Runtime::runReporting(main, [this, &instance] {
        lua::Runtime::protectedRun(main, [this, &instance](lua_State* L) {
            if (!pushHooks(L)) {
                return;
            }

            const int table = lua_gettop(L);
            if (lua_getfield(L, table, "stop") == LUA_TFUNCTION) {
                instance->self.push(L);
                lua_getfield(L, table, kMetatable);
                lua_setmetatable(L, -2);
                lua_call(L, 1, 0);
            }
        });
    });
    // clang-format on
    release(*instance);
}

void ComponentScript::release(Instance& instance) const {
    if (!instance.self.isValid()) {
        return;
    }

    // clang-format off
    lua::Runtime::runReporting(main, [this, &instance] {
        lua::Runtime::protectedRun(main, [&instance](lua_State* L) {
            disconnect(L, instance);
            instance.self.push(L);
            lua::Owners::release(L, lua_gettop(L));
        });
    });
    // clang-format on
    instance.self.reset();
}

int ComponentScript::callHandler(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_insert(L, 2);
    lua_call(L, lua_gettop(L) - 1, 0);
    return 0;
}

const TypeDescriptor::Property* ComponentScript::findProperty(lua_State* L, Component*& component) {
    lua_pushliteral(L, "component");
    lua_rawget(L, 1);
    component = lua::Userdata::test<Component>(L, -1);
    lua_pop(L, 1);
    if (component == nullptr || lua_type(L, 2) != LUA_TSTRING) {
        return nullptr;
    }

    return component->getType()->getValues().findProperty(lua::Stack::read<std::string_view>(L, 2));
}

int ComponentScript::readMember(lua_State* L) {
    if (lua_istable(L, lua_upvalueindex(1))) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
            return 1;
        }
    }

    Component* component = nullptr;
    const TypeDescriptor::Property* property = findProperty(L, component);
    if (property == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua::VariantConverter::pushProperty(L, *property, component->get(property->getName()));
    return 1;
}

int ComponentScript::writeMember(lua_State* L) {
    Component* component = nullptr;
    if (const TypeDescriptor::Property* property = findProperty(L, component)) {
        component->set(property->getName(), lua::VariantConverter::readProperty(L, 3, *property));
        return 0;
    }

    lua_rawset(L, 1);
    return 0;
}

} // namespace haylen::lua::nodes
