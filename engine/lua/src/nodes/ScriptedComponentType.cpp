#include "nodes/ScriptedComponentType.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes {

using haylen::core::TypeDescriptor;

ScriptedComponentType::ScriptedComponentType(const TypeDescriptor& valueType, Definition value, const haylen::nodes::ComponentTypes& types, lua_State* state, std::shared_ptr<lua::Owners::Function> function, std::shared_ptr<const ComponentScript> hooks) : ComponentType(valueType), definition(std::move(value)), registry(types), main(state), batchFunction(std::move(function)), script(std::move(hooks)) {}

std::string ScriptedComponentType::getValuesName(std::string_view name) {
    std::string values(name);
    values.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(values.front())));
    return values + "Component";
}

const TypeDescriptor& ScriptedComponentType::describeValues(haylen::core::TypeRegistry& registry, const Definition& definition) {
    return PropertySlots::describe(registry, getValuesName(definition.name), definition.properties, {.noun = "component type", .name = definition.name});
}

std::unique_ptr<haylen::nodes::ComponentPool> ScriptedComponentType::createPool(haylen::nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

// A type that left the registry while the phase ran, such as by the script of another type, lets go of what its pools recorded.
void ScriptedComponentType::finishPhase(haylen::nodes::Phase phase, float seconds) const {
    for (const std::shared_ptr<ComponentScript::Instance>& instance : std::exchange(dropped, {})) {
        script->release(*instance);
    }

    std::swap(running, pending[static_cast<std::size_t>(phase)]);
    pending[static_cast<std::size_t>(phase)].clear();
    const std::shared_ptr<const ComponentType> self = registry.find(definition.name);
    if (self.get() == this && !running.nodes.empty()) {
        lua::Runtime::runReporting(main, [this, phase, seconds] { lua::Runtime::protectedRun(main, [this, phase, seconds](lua_State* L) { callBatch(L, phase, seconds); }); });
    }

    if (self.get() == this && !running.instances.empty()) {
        script->run(phase, seconds, running.instances, self);
    }

    running.clear();
}

bool ScriptedComponentType::isBatchPhase(haylen::nodes::Phase phase) const noexcept {
    return std::ranges::find(definition.batchPhases, phase) != definition.batchPhases.end();
}

void ScriptedComponentType::pushSelf(lua_State* L, const haylen::nodes::Component& component) {
    const ComponentScript::Instance* instance = nullptr;
    if (dynamic_cast<const ScriptedComponentType*>(component.getType().get()) != nullptr) {
        const haylen::nodes::ComponentStore::Place place = component.getNode().getTree().getComponents().locate(component.getNode(), *component.getType());
        instance = static_cast<const Pool&>(place.pool).findInstance(place.index);
    }

    if (instance == nullptr || !instance->self.isValid()) {
        lua_pushnil(L);
        return;
    }

    instance->self.push(L);
}

void ScriptedComponentType::callBatch(lua_State* L, haylen::nodes::Phase phase, float seconds) const {
    if (!batchFunction->push(L)) {
        return;
    }

    lua_createtable(L, static_cast<int>(running.nodes.size()), 0);
    for (std::size_t index = 0; index < running.nodes.size(); ++index) {
        NodeBinding::pushNode(L, running.nodes[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua::Stack::push(L, seconds);
    lua::Stack::push(L, phase);
    lua_call(L, 3, 0);
}

// The phase that runs may still hold the scripts of a tree that went.
ScriptedComponentType::Pool::~Pool() {
    for (const std::shared_ptr<ComponentScript::Instance>& instance : instances) {
        instance->state = ComponentScript::State::Ended;
    }
}

void ScriptedComponentType::Pool::add(const haylen::nodes::Node& node) {
    for (const PropertySlots::Property& property : owner.definition.properties) {
        values.push_back(property.defaultValue);
    }

    if (owner.script) {
        instances.push_back(std::make_shared<ComponentScript::Instance>(ComponentScript::Instance{.node = node}));
    }

    ++count;
}

void ScriptedComponentType::Pool::leave(std::size_t index) {
    if (owner.script) {
        const std::shared_ptr<const ComponentScript> held = owner.script;
        held->stop(std::shared_ptr<ComponentScript::Instance>(instances[index]));
    }
}

void ScriptedComponentType::Pool::remove(std::size_t index) {
    const std::size_t stride = owner.definition.properties.size();
    const std::size_t last = count - 1;
    for (std::size_t slot = 0; index != last && slot < stride; ++slot) {
        values[(index * stride) + slot] = std::move(values[(last * stride) + slot]);
    }

    values.resize(last * stride);
    if (owner.script) {
        if (std::exchange(instances[index]->state, ComponentScript::State::Ended) == ComponentScript::State::Running) {
            owner.dropped.push_back(instances[index]);
        }

        std::swap(instances[index], instances[last]);
        instances.pop_back();
    }

    --count;
}

void* ScriptedComponentType::Pool::getValues(std::size_t index) noexcept {
    return values.data() + (index * owner.definition.properties.size());
}

const void* ScriptedComponentType::Pool::getValues(std::size_t index) const noexcept {
    return values.data() + (index * owner.definition.properties.size());
}

void ScriptedComponentType::Pool::run(haylen::nodes::Phase phase, const Batch& batch) {
    Recorded& recorded = owner.pending[static_cast<std::size_t>(phase)];
    const bool batched = owner.isBatchPhase(phase);
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        if (batch.active[index] == 0) {
            continue;
        }

        if (batched) {
            recorded.nodes.push_back(batch.nodes[index]);
        }

        if (owner.script) {
            recorded.instances.push_back(instances[index]);
        }
    }
}

} // namespace haylen::lua::nodes
