#include "haylen/nodes/ComponentStore.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/assets/AssetIds.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/VariantHash.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PropertyJson.hpp"

namespace haylen::nodes {

void ComponentStore::add(const Node& node, const std::shared_ptr<const ComponentType>& type, const core::Json& options) {
    NodeTree::checkThread();
    static_cast<void>(tree.check(node));
    if (!type) {
        throw std::invalid_argument("A component needs a type.");
    }

    if (!type->supports(tree.getDimension())) {
        throw std::invalid_argument("The \"" + std::string(type->getName()) + "\" component does not go on " + std::to_string(static_cast<int>(tree.getDimension())) + "D nodes.");
    }

    const std::string_view group = type->getGroup();
    for (const Pool& held : pools) {
        if (held.type != type && !group.empty() && held.type->getGroup() == group && indexOf(held, node) != kAbsent) {
            throw std::invalid_argument("The node \"" + node.getPath() + "\" holds a \"" + std::string(held.type->getName()) + "\" component, and a node holds one component of the group \"" + std::string(group) + "\".");
        }
    }

    if (findPool(*type) == nullptr) {
        pools.push_back({.type = type, .components = type->createPool(tree)});
    }

    if (indexOf(*findPool(*type), node) != kAbsent) {
        throw std::invalid_argument("The node \"" + node.getPath() + "\" holds a \"" + std::string(type->getName()) + "\" component already.");
    }

    // The store tracks the component before it takes its options, since the setters of a plugin may add and remove components of the same type meanwhile, and options that fail take it off again.
    if (!join(node, type, [&node](ComponentPool& made) { made.add(node); })) {
        throw std::invalid_argument("The \"" + std::string(type->getName()) + "\" component joined no node, since the plugin that makes it took away its type or its node, or gave the node one already, while it made it.");
    }

    try {
        writeOptions(node, *type, options);
        const Place made = locateNew(node, *type);
        made.pool.apply(made.index);
    } catch (...) {
        Pool* pool = findPool(*type);
        const std::uint32_t index = pool != nullptr && node.isValid() ? indexOf(*pool, node) : kAbsent;
        if (index != kAbsent) {
            removeAt(*pool, index);
            runEndings();
        }

        throw;
    }
}

void ComponentStore::remove(const Node& node, const ComponentType& type) {
    NodeTree::checkThread();
    static_cast<void>(tree.check(node));
    leave(node, type);

    Pool* pool = findPool(type);
    const std::uint32_t index = pool != nullptr && node.isValid() ? indexOf(*pool, node) : kAbsent;
    if (index != kAbsent) {
        removeAt(*pool, index);
        runEndings();
    }
}

void ComponentStore::leave(const Node& node, const ComponentType& type) {
    const Pool* pool = findPool(type);
    const std::uint32_t index = pool != nullptr && node.isValid() ? indexOf(*pool, node) : kAbsent;
    if (index != kAbsent) {
        pool->components->leave(index);
    }
}

// A component that leaves may add pools at the end or erase some, so the walk goes from the last pool down and passes none over.
void ComponentStore::leaveNode(const Node& node) {
    for (std::size_t place = pools.size(); place-- > 0;) {
        if (place < pools.size()) {
            leave(node, *pools[place].type);
        }
    }
}

void ComponentStore::removeType(const ComponentType& type) {
    NodeTree::checkThread();
    if (const Pool* held = findPool(type)) {
        for (const Node& node : std::vector<Node>(held->nodes)) {
            leave(node, type);
        }
    }

    Pool* pool = findPool(type);
    if (pool == nullptr) {
        return;
    }

    while (!pool->nodes.empty()) {
        removeAt(*pool, pool->nodes.size() - 1);
    }

    std::erase_if(pools, [&type](const Pool& held) { return held.type.get() == &type; });
    runEndings();
}

bool ComponentStore::has(const Node& node, const ComponentType& type) const {
    static_cast<void>(tree.check(node));
    const Pool* pool = findPool(type);
    return pool != nullptr && indexOf(*pool, node) != kAbsent;
}

core::Connection ComponentStore::listen(const Node& node, const ComponentType& type, std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options) {
    static_cast<void>(locate(node, type));
    ComponentEvents::require(type, event);
    std::vector<EventListeners>& held = findPool(type)->listeners[node.getIndex()];
    auto found = std::ranges::find(held, event, &EventListeners::event);
    if (found == held.end()) {
        found = held.insert(held.end(), {.event = std::string(event), .signal = std::make_shared<core::Signal<const core::Variant&>>()});
    }

    return found->signal->connect(std::move(slot), std::move(options));
}

void ComponentStore::emit(const Node& node, const ComponentType& type, std::string_view event, const core::Variant& value) {
    static_cast<void>(locate(node, type));
    ComponentEvents::require(type, event);
    const Pool& pool = *findPool(type);
    const auto held = pool.listeners.find(node.getIndex());
    if (held == pool.listeners.end()) {
        return;
    }

    const auto found = std::ranges::find(held->second, event, &EventListeners::event);
    if (found != held->second.end()) {
        const std::shared_ptr<core::Signal<const core::Variant&>> signal = found->signal;
        signal->emitToAll(value);
    }
}

ComponentStore::Place ComponentStore::locate(const Node& node, const ComponentType& type) {
    const Pool& pool = requirePool(node, type);
    const std::size_t index = place(pool, node);
    return {.pool = *pool.components, .index = index};
}

std::vector<std::shared_ptr<const ComponentType>> ComponentStore::getTypes(const Node& node) const {
    static_cast<void>(tree.check(node));
    std::vector<std::shared_ptr<const ComponentType>> types;
    for (const Pool& pool : pools) {
        if (indexOf(pool, node) != kAbsent) {
            types.push_back(pool.type);
        }
    }

    return types;
}

core::Variant ComponentStore::get(const Node& node, const ComponentType& type, std::string_view property) const {
    const Pool& pool = requirePool(node, type);
    const std::size_t index = place(pool, node);
    const core::TypeDescriptor& values = type.getValues();
    const core::TypeDescriptor::Property* found = values.findProperty(property);
    if (found == nullptr) {
        throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component has no property \"" + std::string(property) + "\"." + core::SimilarName::ask(property, values.getProperties(), &core::TypeDescriptor::Property::getName));
    }

    return values.read(pool.components->getValues(index), *found);
}

// A value that the component cannot take with the rest of its values goes back to the value it had, so a refused write changes nothing.
void ComponentStore::set(const Node& node, const ComponentType& type, std::string_view property, const core::Variant& value) {
    NodeTree::checkThread();
    const Pool& pool = requirePool(node, type);
    const std::size_t index = place(pool, node);
    const core::TypeDescriptor& values = type.getValues();
    const core::TypeDescriptor::Property* found = values.findProperty(property);
    if (found == nullptr) {
        throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component has no property \"" + std::string(property) + "\"." + core::SimilarName::ask(property, values.getProperties(), &core::TypeDescriptor::Property::getName));
    }

    // The value passes the checks of the options of the component, so every way in refuses a value with the same sentence, such as the name of a value that an enum lacks.
    const core::Variant accepted = PropertyJson::read(type.getName(), *found, PropertyJson::write(*found, value));

    void* object = pool.components->getValues(index);
    const core::Variant previous = values.read(object, *found);
    values.write(object, *found, accepted);

    // The setter of a plugin may take the component away or move its place.
    const std::optional<Place> changed = findPlace(node, type);
    if (!changed) {
        return;
    }

    try {
        changed->pool.apply(changed->index);
    } catch (...) {
        values.write(changed->pool.getValues(changed->index), *found, previous);
        changed->pool.apply(changed->index);
        throw;
    }
}

core::Json ComponentStore::save(const Node& node) const {
    static_cast<void>(tree.check(node));
    core::Json saved = core::Json::object();
    for (const Pool& pool : pools) {
        if (indexOf(pool, node) != kAbsent) {
            saved[std::string(pool.type->getName())] = save(node, *pool.type);
        }
    }

    return saved;
}

// A new component starts from the defaults of its type, so the options that hold their default stay out of what a node saves.
core::Json ComponentStore::save(const Node& node, const ComponentType& type) const {
    return saveChanges(node, type, core::Json::object());
}

core::Json ComponentStore::saveChanges(const Node& node, const ComponentType& type, const core::Json& base) const {
    const Pool& pool = requirePool(node, type);
    const void* object = pool.components->getValues(place(pool, node));
    const core::TypeDescriptor& values = type.getValues();
    core::Json saved = core::Json::object();
    // clang-format off
    visitOptions(values, [&](const core::TypeDescriptor::Property& property) {
        const core::Variant value = values.read(object, property);
        const auto held = base.find(property.getName());
        const bool given = held != base.end();
        const std::optional<core::Variant> before = given ? PropertyJson::read(type.getName(), property, *held) : property.getDefaultValue();
        if (before == value) {
            return;
        }

        if (!property.getFlags().asset || value.getKind() != core::Variant::Kind::String) {
            try {
                saved[property.getName()] = PropertyJson::write(property, value);
            } catch (const std::invalid_argument& error) {
                throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component of the node \"" + node.getPath() + "\" cannot be saved. " + error.what());
            }
            return;
        }

        // The path of an asset and its id name one asset, so a component that holds the other one of them did not change.
        const std::string reference = refer(value.getString());
        if (!given || reference != refer(before->getString())) {
            saved[property.getName()] = reference;
        }
    });
    // clang-format on
    return saved;
}

std::string ComponentStore::refer(std::string_view path) const {
    return assetIds != nullptr ? assetIds->refer(path) : std::string(path);
}

void ComponentStore::load(const Node& node, const core::Json& components, const ComponentTypes& registry) {
    static_cast<void>(tree.check(node));
    if (!components.is_object()) {
        throw std::invalid_argument("The components of a node are an object of the options of each component by the name of its type.");
    }

    std::vector<std::shared_ptr<const ComponentType>> types;
    for (const auto& [name, options] : components.items()) {
        std::shared_ptr<const ComponentType> type = registry.find(name);
        if (!type) {
            throw std::invalid_argument("No component type is named \"" + name + "\". Register it in the component types of the nodes plugin." + core::SimilarName::ask(name, registry.getTypes(), &ComponentType::getName));
        }

        types.push_back(std::move(type));
    }

    for (const std::shared_ptr<const ComponentType>& type : types) {
        add(node, type, components.at(std::string(type->getName())));
    }
}

// The phase hands out the arrays of each pool without a copy, so a pool reads them before it runs the code of a plugin, which may change the components of the tree.
void ComponentStore::run(Phase phase, float deltaSeconds) {
    const std::size_t count = pools.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (pools[index].type->runsIn(phase)) {
            run(pools[index], phase, deltaSeconds);
        }
    }
}

void ComponentStore::run(const ComponentType& type, Phase phase, float deltaSeconds) {
    if (Pool* pool = findPool(type)) {
        run(*pool, phase, deltaSeconds);
    }
}

void ComponentStore::gatherQuestions(const ComponentType& type, Phase phase, float deltaSeconds) {
    Pool* pool = findPool(type);
    if (pool != nullptr && !pool->nodes.empty()) {
        pool->components->gatherQuestions(phase, {.nodes = pool->nodes, .active = pool->active, .deltaSeconds = deltaSeconds});
    }
}

void ComponentStore::run(Pool& pool, Phase phase, float deltaSeconds) {
    if (!pool.nodes.empty()) {
        pool.components->run(phase, {.nodes = pool.nodes, .active = pool.active, .deltaSeconds = deltaSeconds});
    }
}

bool ComponentStore::isAnimating() const {
    return std::ranges::any_of(pools, [](const Pool& pool) { return !pool.nodes.empty() && pool.components->isAnimating(pool.active); });
}

std::size_t ComponentStore::size() const noexcept {
    std::size_t count = 0;
    for (const Pool& pool : pools) {
        count += pool.nodes.size();
    }

    return count;
}

std::size_t ComponentStore::count(const ComponentType& type) const noexcept {
    const Pool* pool = findPool(type);
    return pool != nullptr ? pool->nodes.size() : 0;
}

void ComponentStore::endLater(core::InplaceFunction<void()> ending) {
    endings.push_back(std::move(ending));
}

void ComponentStore::runEndings() noexcept {
    while (!endings.empty()) {
        core::InplaceFunction<void()> ending = std::move(endings.back());
        endings.pop_back();
        ending();
    }
}

void ComponentStore::clear() noexcept {
    pools.clear();
}

ComponentStore::Pool* ComponentStore::findPool(const ComponentType& type) noexcept {
    for (Pool& pool : pools) {
        if (pool.type.get() == &type) {
            return &pool;
        }
    }

    return nullptr;
}

const ComponentStore::Pool* ComponentStore::findPool(const ComponentType& type) const noexcept {
    for (const Pool& pool : pools) {
        if (pool.type.get() == &type) {
            return &pool;
        }
    }

    return nullptr;
}

const ComponentPool* ComponentStore::findComponents(const ComponentType& type) const noexcept {
    const Pool* pool = findPool(type);
    return pool != nullptr ? pool->components.get() : nullptr;
}

ComponentStore::Column ComponentStore::getColumn(std::size_t place) noexcept {
    Pool& pool = pools[place];
    return {.pool = *pool.components, .indices = pool.indices};
}

std::uint32_t ComponentStore::indexOf(const Pool& pool, const Node& node) noexcept {
    const std::uint32_t slot = node.getIndex();
    return slot < pool.indices.size() ? pool.indices[slot] : kAbsent;
}

std::size_t ComponentStore::place(const Pool& pool, const Node& node) const {
    static_cast<void>(tree.check(node));
    const std::uint32_t index = indexOf(pool, node);
    if (index == kAbsent) {
        throw std::invalid_argument("The node \"" + node.getPath() + "\" holds no \"" + std::string(pool.type->getName()) + "\" component.");
    }

    return index;
}

const ComponentStore::Pool& ComponentStore::requirePool(const Node& node, const ComponentType& type) const {
    const Pool* pool = findPool(type);
    if (pool == nullptr) {
        static_cast<void>(tree.check(node));
        throw std::invalid_argument("The node \"" + node.getPath() + "\" holds no \"" + std::string(type.getName()) + "\" component.");
    }

    return *pool;
}

void ComponentStore::track(Pool& pool, const Node& node) {
    const std::uint32_t slot = node.getIndex();
    if (slot >= pool.indices.size()) {
        pool.indices.resize(slot + 1, kAbsent);
    }

    pool.indices[slot] = static_cast<std::uint32_t>(pool.nodes.size());
    pool.nodes.push_back(node);
    pool.active.push_back(node.isWorldEnabled() ? 1 : 0);
}

// The last component takes the freed place in the pool and in the lists of the store alike.
void ComponentStore::removeAt(Pool& pool, std::size_t index) {
    const std::size_t last = pool.nodes.size() - 1;
    pool.components->remove(index);
    if (const auto held = pool.listeners.find(pool.nodes[index].getIndex()); held != pool.listeners.end()) {
        for (const EventListeners& listeners : held->second) {
            listeners.signal->clear();
        }

        pool.listeners.erase(held);
    }

    pool.indices[pool.nodes[index].getIndex()] = kAbsent;
    if (index != last) {
        pool.nodes[index] = pool.nodes[last];
        pool.active[index] = pool.active[last];
        pool.indices[pool.nodes[index].getIndex()] = static_cast<std::uint32_t>(index);
    }

    pool.nodes.pop_back();
    pool.active.pop_back();
}

template <typename Make> bool ComponentStore::join(const Node& node, const std::shared_ptr<const ComponentType>& type, Make&& make) {
    const std::shared_ptr<const ComponentType> held = type;
    const std::shared_ptr<ComponentPool> components = findPool(*held)->components;
    make(*components);

    Pool* pool = findPool(*held);
    if (pool == nullptr || pool->components != components) {
        return false;
    }

    if (!node.isValid() || indexOf(*pool, node) != kAbsent) {
        components->remove(pool->nodes.size());
        runEndings();
        return false;
    }

    track(*pool, node);
    return true;
}

std::optional<ComponentStore::Place> ComponentStore::findPlace(const Node& node, const ComponentType& type) {
    const Pool* pool = findPool(type);
    const std::uint32_t index = pool != nullptr && node.isValid() ? indexOf(*pool, node) : kAbsent;
    if (index == kAbsent) {
        return std::nullopt;
    }

    return Place{.pool = *pool->components, .index = index};
}

ComponentStore::Place ComponentStore::locateNew(const Node& node, const ComponentType& type) {
    const std::optional<Place> made = findPlace(node, type);
    if (!made) {
        throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component left its node while it took its options, since a setter of its type removed it.");
    }

    return *made;
}

void ComponentStore::writeOptions(const Node& node, const ComponentType& type, const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("The options of the \"" + std::string(type.getName()) + "\" component are an object of the values of its properties by their names.");
    }

    const core::TypeDescriptor& values = type.getValues();
    for (const auto& [key, value] : options.items()) {
        const core::TypeDescriptor::Property* property = values.findProperty(key);
        if (property == nullptr || !property->getFlags().serialize) {
            throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component has no option \"" + key + "\"." + core::SimilarName::ask(key, values.getProperties(), [](const core::TypeDescriptor::Property& known) { return known.getFlags().serialize ? std::string_view(known.getName()) : std::string_view(); }));
        }

        const Place made = locateNew(node, type);
        values.write(made.pool.getValues(made.index), *property, PropertyJson::read(type.getName(), *property, value));
    }
}

void ComponentStore::saveState(State& state) const {
    state.pools.resize(pools.size());
    state.members.clear();
    state.values.clear();
    for (std::size_t place = 0; place < pools.size(); ++place) {
        const Pool& pool = pools[place];
        State::Pool& saved = state.pools[place];
        if (saved.type != pool.type) {
            saved.type = pool.type;
        }

        const core::TypeDescriptor& values = pool.type->getValues();
        for (std::size_t member = 0; member < pool.nodes.size(); ++member) {
            state.members.push_back(pool.nodes[member].getIndex());
            const void* object = pool.components->getValues(member);
            visitOptions(values, [&](const core::TypeDescriptor::Property& property) { state.values.push_back(values.read(object, property)); });
        }

        saved.membersEnd = state.members.size();
        saved.valuesEnd = state.values.size();
    }
}

// The pools take the types and the order of the step, so the pools run their components in the same order as on a machine that never went back. The tree restored its nodes before, so every node of the step holds its slot and the components of the nodes that went went with them.
void ComponentStore::restoreState(const State& state) {
    for (std::size_t place = pools.size(); place-- > 0;) {
        Pool& pool = pools[place];
        if (std::ranges::any_of(state.pools, [&pool](const State::Pool& saved) { return saved.type == pool.type; })) {
            continue;
        }

        while (!pool.nodes.empty()) {
            removeAt(pool, pool.nodes.size() - 1);
        }

        pools.erase(pools.begin() + static_cast<std::ptrdiff_t>(place));
    }

    for (std::size_t place = 0; place < state.pools.size(); ++place) {
        const std::shared_ptr<const ComponentType>& type = state.pools[place].type;
        const auto first = pools.begin() + static_cast<std::ptrdiff_t>(place);
        const auto found = std::find_if(first, pools.end(), [&type](const Pool& pool) { return pool.type == type; });
        if (found == pools.end()) {
            pools.insert(first, Pool{.type = type, .components = type->createPool(tree)});
        } else if (found != first) {
            std::rotate(first, found, found + 1);
        }
    }

    const std::span<const std::uint32_t> members = state.members;
    const std::span<const core::Variant> values = state.values;
    std::size_t firstMember = 0;
    std::size_t firstValue = 0;
    for (std::size_t place = 0; place < state.pools.size(); ++place) {
        const State::Pool& saved = state.pools[place];
        restorePool(place, members.subspan(firstMember, saved.membersEnd - firstMember), values.subspan(firstValue, saved.valuesEnd - firstValue));
        firstMember = saved.membersEnd;
        firstValue = saved.valuesEnd;
    }

    for (Pool& pool : pools) {
        for (std::size_t member = 0; member < pool.nodes.size(); ++member) {
            pool.active[member] = tree.isEnabledAt(static_cast<std::int32_t>(pool.nodes[member].getIndex())) ? 1 : 0;
        }
    }
}

// The components that match the step from the start of the pool stay, and the pool adds the others again in the order of the step, each from the defaults of its type. A component takes its values again only where they differ, and takes them through `apply` then.
void ComponentStore::restorePool(std::size_t place, std::span<const std::uint32_t> members, std::span<const core::Variant> saved) {
    const std::shared_ptr<const ComponentType> type = pools[place].type;
    Pool& held = pools[place];
    std::size_t kept = 0;
    while (kept < held.nodes.size() && kept < members.size() && held.nodes[kept].getIndex() == members[kept]) {
        ++kept;
    }

    while (held.nodes.size() > kept) {
        removeAt(held, held.nodes.size() - 1);
    }

    for (std::size_t member = kept; member < members.size(); ++member) {
        const Node node = tree.handle(static_cast<std::int32_t>(members[member]));
        static_cast<void>(join(node, type, [&node](ComponentPool& made) { made.add(node); }));
        static_cast<void>(requireRestored(place, *type, member + 1));
    }

    const core::TypeDescriptor& values = type->getValues();
    std::size_t next = 0;
    for (std::size_t member = 0; member < members.size(); ++member) {
        void* object = requireRestored(place, *type, members.size()).components->getValues(member);
        bool changed = member >= kept;
        // clang-format off
        visitOptions(values, [&](const core::TypeDescriptor::Property& property) {
            const core::Variant& value = saved[next];
            ++next;
            if (values.read(object, property) != value) {
                values.write(object, property, value);
                static_cast<void>(requireRestored(place, *type, members.size()));
                changed = true;
            }
        });
        // clang-format on

        if (changed) {
            pools[place].components->apply(member);
        }
    }
}

ComponentStore::Pool& ComponentStore::requireRestored(std::size_t place, const ComponentType& type, std::size_t count) {
    if (place >= pools.size() || pools[place].type.get() != &type || pools[place].nodes.size() != count) {
        throw std::logic_error("The \"" + std::string(type.getName()) + "\" components of a tree could not go back to a step, since the plugin that makes them added or took away components while it made or changed one.");
    }

    return pools[place];
}

bool ComponentStore::isWhole(const State& state) {
    std::size_t firstMember = 0;
    std::size_t firstValue = 0;
    for (const State::Pool& saved : state.pools) {
        if (!saved.type || saved.membersEnd < firstMember || saved.valuesEnd < firstValue || saved.membersEnd > state.members.size() || saved.valuesEnd > state.values.size()) {
            return false;
        }

        std::size_t options = 0;
        visitOptions(saved.type->getValues(), [&options](const core::TypeDescriptor::Property&) { ++options; });
        if (saved.valuesEnd - firstValue != (saved.membersEnd - firstMember) * options) {
            return false;
        }

        firstMember = saved.membersEnd;
        firstValue = saved.valuesEnd;
    }

    return firstMember == state.members.size() && firstValue == state.values.size();
}

void ComponentStore::mixState(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(static_cast<std::uint64_t>(pools.size()));
    for (const Pool& pool : pools) {
        const std::string_view name = pool.type->getName();
        hash.mix(static_cast<std::uint64_t>(name.size()));
        hash.mix(name);
        hash.mix(static_cast<std::uint64_t>(pool.nodes.size()));

        const core::TypeDescriptor& values = pool.type->getValues();
        for (std::size_t member = 0; member < pool.nodes.size(); ++member) {
            hash.mix(static_cast<std::uint64_t>(pool.nodes[member].getIndex()));
            const void* object = pool.components->getValues(member);
            visitOptions(values, [&](const core::TypeDescriptor::Property& property) { core::VariantHash::mix(hash, values.read(object, property)); });
        }
    }
}

void ComponentStore::removeNode(const Node& node) {
    for (Pool& pool : pools) {
        const std::uint32_t index = indexOf(pool, node);
        if (index != kAbsent) {
            removeAt(pool, index);
        }
    }
}

void ComponentStore::copyNode(const Node& source, const Node& copy) {
    std::size_t count = pools.size();
    std::size_t index = 0;
    while (index < count && source.isValid() && copy.isValid()) {
        const std::shared_ptr<const ComponentType> type = pools[index].type;
        const std::uint32_t found = indexOf(pools[index], source);
        if (found != kAbsent) {
            // A component whose type the plugin takes away while it makes the copy leaves the clone without it.
            static_cast<void>(join(copy, type, [found, &copy](ComponentPool& made) { made.copy(found, copy); }));
        }

        const bool stays = index < pools.size() && pools[index].type == type;
        index += stays ? 1 : 0;
        count = std::min(count - (stays ? 0 : 1), pools.size());
    }
}

void ComponentStore::setActive(const Node& node, bool value) {
    for (Pool& pool : pools) {
        const std::uint32_t index = indexOf(pool, node);
        if (index != kAbsent) {
            pool.active[index] = value ? 1 : 0;
        }
    }
}

} // namespace haylen::nodes
