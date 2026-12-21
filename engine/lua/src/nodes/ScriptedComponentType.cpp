#include "nodes/ScriptedComponentType.hpp"

#include <cctype>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes {

using haylen::core::TypeDescriptor;
using haylen::core::Variant;

const std::array<std::size_t, ScriptedComponentType::kMaxProperties> ScriptedComponentType::kSlots = makeSlots();

ScriptedComponentType::ScriptedComponentType(const TypeDescriptor& valueType, Definition value, const haylen::nodes::ComponentTypes& types, lua_State* state, std::shared_ptr<lua::Owners::Function> function) : ComponentType(valueType), definition(std::move(value)), registry(types), main(state), script(std::move(function)) {}

std::array<std::size_t, ScriptedComponentType::kMaxProperties> ScriptedComponentType::makeSlots() noexcept {
    std::array<std::size_t, kMaxProperties> slots{};
    for (std::size_t slot = 0; slot < kMaxProperties; ++slot) {
        slots[slot] = slot;
    }

    return slots;
}

Variant ScriptedComponentType::readSlot(const void* context, const void* object) {
    return static_cast<const Variant*>(object)[*static_cast<const std::size_t*>(context)];
}

void ScriptedComponentType::writeSlot(const void* context, void* object, const Variant& value) {
    static_cast<Variant*>(object)[*static_cast<const std::size_t*>(context)] = value;
}

std::string ScriptedComponentType::getValuesName(std::string_view name) {
    std::string values(name);
    values.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(values.front())));
    return values + "Component";
}

bool ScriptedComponentType::isAnimated(Variant::Kind kind) noexcept {
    return kind == Variant::Kind::Number || kind == Variant::Kind::Vec2 || kind == Variant::Kind::Vec3 || kind == Variant::Kind::Vec4 || kind == Variant::Kind::Quat || kind == Variant::Kind::Color;
}

const TypeDescriptor& ScriptedComponentType::describeValues(haylen::core::TypeRegistry& registry, const Definition& definition) {
    const std::string name = getValuesName(definition.name);
    if (const TypeDescriptor* known = registry.find(name)) {
        const std::span<const TypeDescriptor::Property> properties = known->getProperties();
        bool same = known->getOrigin() == TypeDescriptor::Origin::Script && properties.size() == definition.properties.size();
        for (std::size_t index = 0; same && index < properties.size(); ++index) {
            same = properties[index].getName() == definition.properties[index].name && properties[index].getKind() == definition.properties[index].defaultValue.getKind();
        }

        if (!same) {
            throw std::invalid_argument("The component type \"" + definition.name + "\" holds other properties than the type of the name that the app added before, or its name belongs to a type of the engine. Restart the app to change the properties of a component type.");
        }

        return *known;
    }

    TypeDescriptor::Definition values{.name = name, .origin = TypeDescriptor::Origin::Script};
    for (std::size_t slot = 0; slot < definition.properties.size(); ++slot) {
        const Property& property = definition.properties[slot];
        const Variant::Kind kind = property.defaultValue.getKind();
        const TypeDescriptor::Property::Access access{.kind = kind, .reader = &readSlot, .writer = &writeSlot, .context = &kSlots[slot]};
        const TypeDescriptor::PropertyOptions options{.flags = {.serialize = true, .animate = isAnimated(kind), .inspect = true}};
        values.properties.emplace_back(property.name, access, options);
    }

    return registry.add(std::move(values));
}

std::unique_ptr<haylen::nodes::ComponentPool> ScriptedComponentType::createPool(haylen::nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

// A type that left the registry while the phase ran, such as by the script of another type, lets go of what its pools recorded.
void ScriptedComponentType::finishPhase(Phase phase, float seconds) const {
    std::vector<haylen::nodes::Node>& recorded = pending[static_cast<std::size_t>(phase)];
    if (recorded.empty()) {
        return;
    }

    running.swap(recorded);
    recorded.clear();
    if (registry.find(definition.name).get() != this) {
        running.clear();
        return;
    }

    try {
        lua::Runtime::protectedRun(main, [this, phase, seconds](lua_State* L) { callScript(L, phase, seconds); });
    } catch (const std::exception& exception) {
        lua::Runtime::reportError(main, exception);
    }

    running.clear();
}

void ScriptedComponentType::callScript(lua_State* L, Phase phase, float seconds) const {
    if (!script->push(L)) {
        return;
    }

    lua_createtable(L, static_cast<int>(running.size()), 0);
    for (std::size_t index = 0; index < running.size(); ++index) {
        NodeBinding::pushNode(L, running[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua::Stack::push(L, seconds);
    lua::Stack::push(L, phase);
    lua_call(L, 3, 0);
}

void ScriptedComponentType::Pool::add(const haylen::nodes::Node&) {
    for (const Property& property : owner.definition.properties) {
        values.push_back(property.defaultValue);
    }

    ++count;
}

void ScriptedComponentType::Pool::remove(std::size_t index) {
    const std::size_t stride = owner.definition.properties.size();
    const std::size_t last = count - 1;
    for (std::size_t slot = 0; index != last && slot < stride; ++slot) {
        values[(index * stride) + slot] = std::move(values[(last * stride) + slot]);
    }

    values.resize(last * stride);
    --count;
}

void* ScriptedComponentType::Pool::getValues(std::size_t index) noexcept {
    return values.data() + (index * owner.definition.properties.size());
}

const void* ScriptedComponentType::Pool::getValues(std::size_t index) const noexcept {
    return values.data() + (index * owner.definition.properties.size());
}

void ScriptedComponentType::Pool::run(Phase phase, const Batch& batch) {
    std::vector<haylen::nodes::Node>& recorded = owner.pending[static_cast<std::size_t>(phase)];
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        if (batch.active[index] != 0) {
            recorded.push_back(batch.nodes[index]);
        }
    }
}

} // namespace haylen::lua::nodes
