#include "haylen/3d/graphics/Behavior3D.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/graphics/BehaviorComponent3D.hpp"
#include "3d/graphics/ModelBehaviorTarget3D.hpp"
#include "3d/graphics/ModelNodes3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

Behavior3D::Behavior3D(nodes::Component behavior) : component(std::move(behavior)) {
    if (dynamic_cast<const BehaviorComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A behavior handle needs a \"behavior3d\" component.");
    }
}

Model3D Behavior3D::getModel() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    behavior->requireTarget();
    return behavior->target->getModel();
}

const std::string& Behavior3D::getGraph() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    behavior->requireTarget();
    const Model3D& model = behavior->target->getModel();
    return behavior->graph.empty() ? model.getBehaviors()[model.getBehavior()] : behavior->graph;
}

void Behavior3D::setGraph(std::string_view name) const {
    const Model3D model = getModel();
    if (std::ranges::find(model.getBehaviors(), name) == model.getBehaviors().end()) {
        throw std::invalid_argument(std::format("The model \"{}\" has no behavior graph \"{}\". Pick one of the names of its \"behaviors\".", model.getFile(), name));
    }

    BehaviorComponent3D::find(component)->graph = name;
}

void Behavior3D::restart() const {
    BehaviorComponent3D::find(component)->restarting = true;
}

bool Behavior3D::isPaused() const {
    return BehaviorComponent3D::find(component)->paused;
}

void Behavior3D::setPaused(bool value) const {
    BehaviorComponent3D::find(component)->paused = value;
}

std::string Behavior3D::getProblem() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->problem;
}

double Behavior3D::getTime() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->player ? behavior->player->getTime() : 0.0;
}

std::span<const nodes3d::BehaviorGraphData3D::Event> Behavior3D::getEvents() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->player ? std::span(behavior->player->getGraph().getData().events) : std::span<const nodes3d::BehaviorGraphData3D::Event>();
}

std::span<const nodes3d::BehaviorGraphData3D::Variable> Behavior3D::getVariables() const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->player ? std::span(behavior->player->getGraph().getData().variables) : std::span<const nodes3d::BehaviorGraphData3D::Variable>();
}

const nodes3d::BehaviorGraphData3D::Event& Behavior3D::getEvent(std::string_view id) const {
    const std::span<const nodes3d::BehaviorGraphData3D::Event> events = getEvents();
    const auto found = std::ranges::find(events, id, &nodes3d::BehaviorGraphData3D::Event::id);
    if (!id.empty() && found != events.end()) {
        return *found;
    }

    if (const std::string problem = getProblem(); !problem.empty()) {
        throw std::logic_error(problem);
    }

    throw std::invalid_argument(std::format("The behavior graph has no event \"{}\". Pick the \"id\" of one of the \"events\" of the behavior.", id));
}

void Behavior3D::emit(std::string_view event, std::span<const Argument> arguments) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    nodes3d::BehaviorPlayer3D& player = behavior->requirePlayer();
    const std::optional<std::size_t> index = player.getGraph().findEvent(event);
    if (!index) {
        throw std::invalid_argument(std::format("The behavior graph \"{}\" has no event \"{}\". Pick one of the ids of its events.", getGraph(), event));
    }

    const std::vector<nodes3d::BehaviorGraphData3D::Socket>& sockets = player.getGraph().getData().events[*index].sockets;
    const std::span<const nodes3d::BehaviorValue3D> first = player.getEventValues(*index);
    std::vector<nodes3d::BehaviorValue3D> values(first.begin(), first.end());
    for (const Argument& argument : arguments) {
        const auto socket = std::ranges::find(sockets, argument.id, &nodes3d::BehaviorGraphData3D::Socket::id);
        if (socket == sockets.end()) {
            throw std::invalid_argument(std::format("The event \"{}\" of the behavior graph \"{}\" has no value \"{}\".", event, getGraph(), argument.id));
        }

        values[static_cast<std::size_t>(socket - sockets.begin())] = argument.value;
    }

    player.emit(*index, values);
}

core::Connection Behavior3D::onEvent(core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options) const {
    return BehaviorComponent3D::find(component)->eventFired.connect(std::move(slot), std::move(options));
}

nodes3d::BehaviorValue3D Behavior3D::getVariable(std::string_view name) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->requirePlayer().getVariable(behavior->getVariable(name));
}

void Behavior3D::setVariable(std::string_view name, const nodes3d::BehaviorValue3D& value) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    behavior->requirePlayer().setVariable(behavior->getVariable(name), value);
}

nodes3d::BehaviorValue3D Behavior3D::getProperty(std::string_view pointer) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    return behavior->requirePlayer().getProperty(behavior->getProperty(pointer));
}

void Behavior3D::setProperty(std::string_view pointer, const nodes3d::BehaviorValue3D& value) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    const nodes3d::BehaviorTarget3D::Property property = behavior->getProperty(pointer);
    if (!property.writable) {
        throw std::invalid_argument(std::format("The property \"{}\" of the model \"{}\" only reads.", pointer, behavior->target->getModel().getFile()));
    }

    if (value.type != property.type) {
        throw std::invalid_argument(std::format("The property \"{}\" of the model \"{}\" needs a value of the type \"{}\".", pointer, behavior->target->getModel().getFile(), core::EnumNames<nodes3d::BehaviorValue3D::Type>::name(property.type)));
    }

    behavior->requirePlayer().setProperty(property, value);
}

bool Behavior3D::select(const nodes3d::Node3D& node, const Pointer& pointer) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    const std::optional<std::size_t> index = behavior->player ? behavior->target->getNodes().find(node) : std::nullopt;
    if (!index || !behavior->target->getNodes().canReceive(*index, ModelNodes3D::Action::Select)) {
        return false;
    }

    nodes3d::BehaviorPlayer3D::Selection selection{.node = *index, .controller = pointer.controller};
    if (pointer.point) {
        selection.point = behavior->target->toCopy(*pointer.point);
    }

    if (pointer.origin) {
        selection.origin = behavior->target->toCopy(*pointer.origin);
    }

    behavior->player->select(selection);
    return true;
}

bool Behavior3D::hover(const nodes3d::Node3D& node, const Pointer& pointer) const {
    const std::shared_ptr<BehaviorComponent3D::Behavior> behavior = BehaviorComponent3D::prepare(component);
    if (!behavior->player) {
        return false;
    }

    std::optional<std::size_t> index = behavior->target->getNodes().find(node);
    if (index && !behavior->target->getNodes().canReceive(*index, ModelNodes3D::Action::Hover)) {
        index.reset();
    }

    behavior->player->hover(pointer.controller, index);
    return index.has_value();
}

} // namespace haylen::graphics3d
