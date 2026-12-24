#include "3d/graphics/BehaviorComponent3D.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

BehaviorComponent3D::BehaviorComponent3D(core::TypeRegistry& types, const Renderer3D& drawing, const nodes3d::BehaviorOperations3D& known) : ComponentType(types.add<Behavior>()), shared(std::make_shared<Shared>(Shared{.renderer = drawing, .operations = known})) {}

void BehaviorComponent3D::Behavior::describe(core::TypeBuilder<Behavior>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("BehaviorComponent3D");
    type.field<&Behavior::graph>("graph", {.flags = saved});
    type.field<&Behavior::paused>("paused", {.flags = saved});
}

void BehaviorComponent3D::setCopies(ModelCopies3D* value, ModelMedia3D* playing, const ModelInstancer3D::Types& kinds) {
    shared->copies = value;
    shared->media = playing;
    shared->types = kinds;
    if (value == nullptr) {
        shared->waiting.clear();
        hovered.clear();
    }
}

std::shared_ptr<BehaviorComponent3D::Behavior> BehaviorComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

std::shared_ptr<BehaviorComponent3D::Behavior> BehaviorComponent3D::prepare(const nodes::Component& component) {
    std::shared_ptr<Behavior> behavior = find(component);
    behavior->prepare();
    return behavior;
}

// A copy that holds another one hears nothing of its nodes, since each copy knows the nodes of its own file alone.
std::optional<BehaviorComponent3D::Owner> BehaviorComponent3D::findOwner(const std::shared_ptr<const nodes::ComponentType>& type, const nodes3d::Node3D& node) {
    for (nodes3d::Node3D holder = node; holder.isValid(); holder = holder.getParent()) {
        const nodes::Component component = holder.findComponent(type);
        if (!component.isValid()) {
            continue;
        }

        std::shared_ptr<Behavior> behavior = prepare(component);
        const std::optional<std::size_t> index = behavior->target ? behavior->target->getNodes().find(node) : std::nullopt;
        if (index) {
            return Owner{.behavior = std::move(behavior), .node = *index};
        }
    }

    return std::nullopt;
}

void BehaviorComponent3D::moveHover(std::int32_t controller, const std::shared_ptr<Behavior>& next) {
    const auto held = std::ranges::find(hovered, controller, &std::pair<std::int32_t, std::weak_ptr<Behavior>>::first);
    const std::shared_ptr<Behavior> last = held != hovered.end() ? held->second.lock() : nullptr;
    if (last && last != next && last->alive && last->player) {
        last->player->hover(controller, std::nullopt);
    }

    if (held != hovered.end()) {
        held->second = next;
    } else if (next) {
        hovered.emplace_back(controller, next);
    }
}

// The behaviors that wait are a copy, so an operation of a script that adds or removes behaviors changes the next frame.
void BehaviorComponent3D::runGraphs() {
    shared->running.clear();
    std::swap(shared->running, shared->waiting);
    core::FailureList failures;
    for (const Waiting& entry : shared->running) {
        if (!entry.behavior->alive) {
            continue;
        }

        try {
            entry.behavior->update(entry.deltaSeconds);
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    shared->running.clear();
    failures.raise();
}

core::Connection BehaviorComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Behavior3D behavior(component);
    static_cast<void>(behavior.getEvent(event));

    // One signal of the behavior tells every event, so a listener of one call leaves at its own event instead of the first one.
    const bool once = std::exchange(options.once, false);
    const auto connection = std::make_shared<core::Connection>();
    // clang-format off
    *connection = behavior.onEvent([slot = std::move(slot), id = std::string(event), once, connection](const Behavior3D::Event& fired) {
        if (fired.id != id) {
            return;
        }

        if (once) {
            connection->disconnect();
        }

        std::vector<std::pair<std::string, core::Variant>> fields;
        for (std::size_t index = 0; index < fired.sockets.size(); ++index) {
            fields.emplace_back(fired.sockets[index].id, fired.values[index].toVariant());
        }

        slot(core::Variant::fromMap(std::move(fields)));
    }, nodes::ComponentEvents::convert<const Behavior3D::Event&>(std::move(options)));
    // clang-format on
    return *connection;
}

std::unique_ptr<nodes::ComponentPool> BehaviorComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, shared);
}

std::shared_ptr<const nodes3d::BehaviorGraph3D> BehaviorComponent3D::Shared::compile(const std::shared_ptr<const gltf::GltfDocument3D>& objects, std::size_t index) {
    std::erase_if(compiled, [](const Compiled& entry) { return entry.graph.expired() || entry.objects.expired(); });
    for (const Compiled& entry : compiled) {
        if (entry.objects.lock() == objects && entry.index == index && entry.version == operations.getVersion()) {
            return entry.graph.lock();
        }
    }

    const nodes3d::BehaviorGraphData3D& data = objects->behaviors[index];
    if (!data.problem.empty()) {
        throw std::invalid_argument(data.problem);
    }

    std::shared_ptr<const nodes3d::BehaviorGraph3D> graph = nodes3d::BehaviorGraph3D::compile(data, operations);
    compiled.push_back({.objects = objects, .index = index, .version = operations.getVersion(), .graph = graph});
    return graph;
}

void BehaviorComponent3D::Behavior::prepare() {
    if (running) {
        return;
    }

    if (std::exchange(restarting, false)) {
        player.reset();
        index.reset();
    }

    prepareTarget();
    if (target) {
        preparePlayer();
    }
}

// The model of a copy keeps its handle when hot reload reads its file again and takes other objects, so the target of the old ones goes with its graph.
void BehaviorComponent3D::Behavior::prepareTarget() {
    if (target && shared->copies != nullptr && target->getModel().getObjects() == objects) {
        return;
    }

    player.reset();
    target.reset();
    objects.reset();
    index.reset();
    const std::optional<ModelCopies3D::Placed> copy = shared->copies != nullptr ? shared->copies->findPlaced(node) : std::nullopt;
    if (!copy || !copy->model.getObjects()) {
        if (!reported) {
            report(std::format("The node \"{}\" holds a behavior and is no root of a copy of a model with behavior graphs. Place the model with \"model:instantiate\", which adds the component to each copy of such a model.", node.getName()));
        }

        return;
    }

    objects = copy->model.getObjects();
    target = std::make_unique<ModelBehaviorTarget3D>(*copy, node, shared->types, *shared->copies, *shared->media, shared->renderer);
}

void BehaviorComponent3D::Behavior::preparePlayer() {
    const Model3D& model = target->getModel();
    const std::span<const std::string> names = model.getBehaviors();
    const auto named = std::ranges::find(names, graph);
    const std::size_t wanted = graph.empty() ? model.getBehavior() : static_cast<std::size_t>(named - names.begin());
    if (index == wanted) {
        return;
    }

    player.reset();
    index = wanted;
    problem.clear();
    reported = false;
    if (wanted == names.size()) {
        report(std::format("The model \"{}\" has no behavior graph \"{}\". Pick one of the names of its \"behaviors\".", model.getFile(), graph));
        return;
    }

    // Each copy draws random numbers of its own, the same ones in every run of the app that starts its graphs in the same order.
    nodes3d::BehaviorPlayer3D::Options options;
    options.seed *= ++shared->startCount;
    try {
        player = std::make_unique<nodes3d::BehaviorPlayer3D>(shared->compile(objects, wanted), *target, options);
    } catch (const std::invalid_argument& error) {
        report(std::format("The behavior graph \"{}\" of \"{}\" does not run. {}", names[wanted], model.getFile(), error.what()));
    } catch (const std::exception& error) {
        problem = std::format("The behavior graph \"{}\" of \"{}\" does not run. {}", names[wanted], model.getFile(), core::ExceptionText::describe(error));
        reported = true;
        throw;
    }
}

void BehaviorComponent3D::Behavior::update(float deltaSeconds) {
    prepare();
    if (!player) {
        return;
    }

    running = true;
    try {
        player->update(static_cast<double>(deltaSeconds));
        deliver();
    } catch (...) {
        running = false;
        target->clearSent();
        throw;
    }

    running = false;
    target->clearSent();
    if (!player->getProblem().empty() && !reported) {
        report(std::format("The behavior graph \"{}\" of \"{}\" stopped. {}", target->getModel().getBehaviors()[*index], target->getModel().getFile(), player->getProblem()));
    }
}

// An event without an id is one that the graph sends to itself alone.
void BehaviorComponent3D::Behavior::deliver() {
    const std::vector<nodes3d::BehaviorGraphData3D::Event>& events = player->getGraph().getData().events;
    for (const ModelBehaviorTarget3D::Sent& sent : target->getSent()) {
        const nodes3d::BehaviorGraphData3D::Event& event = events[sent.event];
        if (!event.id.empty() && alive) {
            eventFired.emit({.id = event.id, .sockets = event.sockets, .values = target->getValues(sent)});
        }
    }
}

void BehaviorComponent3D::Behavior::report(std::string value) {
    problem = std::move(value);
    reported = true;
    core::Log::warning("{}", problem);
}

void BehaviorComponent3D::Behavior::requireTarget() const {
    if (!target) {
        throw std::logic_error(problem);
    }
}

nodes3d::BehaviorPlayer3D& BehaviorComponent3D::Behavior::requirePlayer() const {
    if (!player) {
        throw std::logic_error(problem);
    }

    return *player;
}

std::size_t BehaviorComponent3D::Behavior::getVariable(std::string_view name) const {
    const std::optional<std::size_t> found = requirePlayer().getGraph().findVariable(name);
    if (!found) {
        throw std::invalid_argument(std::format("The behavior graph \"{}\" has no variable \"{}\". Pick one of the names of its variables.", target->getModel().getBehaviors()[*index], name));
    }

    return *found;
}

nodes3d::BehaviorTarget3D::Property BehaviorComponent3D::Behavior::getProperty(std::string_view pointer) const {
    const std::optional<nodes3d::BehaviorTarget3D::Property> found = requirePlayer().findProperty(pointer);
    if (!found) {
        throw std::invalid_argument(std::format("The pointer \"{}\" names no property of the model \"{}\".", pointer, target->getModel().getFile()));
    }

    return *found;
}

BehaviorComponent3D::Pool::~Pool() {
    for (const std::shared_ptr<Behavior>& behavior : behaviors) {
        behavior->alive = false;
    }
}

void BehaviorComponent3D::Pool::add(const nodes::Node& node) {
    auto behavior = std::make_shared<Behavior>();
    behavior->shared = shared;
    behavior->node = nodes3d::Node3D::from(node);
    behaviors.push_back(std::move(behavior));
}

void BehaviorComponent3D::Pool::remove(std::size_t index) {
    behaviors[index]->alive = false;
    behaviors[index] = std::move(behaviors.back());
    behaviors.pop_back();
}

void BehaviorComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < behaviors.size(); ++index) {
        if (batch.active[index] != 0 && !behaviors[index]->paused) {
            shared->waiting.push_back({.behavior = behaviors[index], .deltaSeconds = batch.deltaSeconds});
        }
    }
}

// A behavior that has not started yet moves with its first update.
bool BehaviorComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < behaviors.size(); ++index) {
        const Behavior& behavior = *behaviors[index];
        const bool moving = behavior.player ? behavior.player->isMoving() : !behavior.reported;
        if (active[index] != 0 && !behavior.paused && moving) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::graphics3d
