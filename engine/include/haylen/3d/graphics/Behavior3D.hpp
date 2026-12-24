#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

// Handle to the `behavior3d` component on the root of a copy of a model, which `Graphics3DPlugin::getBehaviorType` names. It runs one behavior graph of `KHR_interactivity` of the file in that copy alone, from the first update of the node on: the one that the file names, or the one that the app picks. The app sends events to the graph and hears those that the graph sends, reads and sets its variables, hands it what the person selects and hovers, and reads and sets the object model of the file by its pointers. The properties `graph` and `paused` of the component are the ones of this handle. Every method throws `std::logic_error` once the node is gone and for a node that is no root of a copy of a model with behavior graphs, and `std::invalid_argument` once it holds no behavior.
class Behavior3D final {
  public:
    // An event that the graph sent to the app: its id in the file, and its sockets with their values in the same order, which hold while the listeners run.
    struct Event {
        std::string_view id{};
        std::span<const nodes3d::BehaviorGraphData3D::Socket> sockets{};
        std::span<const nodes3d::BehaviorValue3D> values{};
    };

    // The value that the app gives a socket of an event by its id.
    struct Argument {
        std::string_view id{};
        nodes3d::BehaviorValue3D value{};
    };

    // Which pointer presses or hovers, such as the number of a finger or of a hand of XR, with the point that it hit and the start of its ray in the world when it has them.
    struct Pointer {
        std::int32_t controller = 0;
        std::optional<math::Vec3> point{};
        std::optional<math::Vec3> origin{};
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Behavior3D(nodes::Component behavior);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }
    [[nodiscard]] Model3D getModel() const;

    // The name of the graph that runs, one of `Model3D::getBehaviors`. Picking another one leaves the model as the graph before left it and starts the new graph in the next update. Throws `std::invalid_argument` for a name that the file lacks.
    [[nodiscard]] const std::string& getGraph() const;
    void setGraph(std::string_view name) const;

    // Runs the graph again from its start in the next update, on the model as it is.
    void restart() const;

    [[nodiscard]] bool isPaused() const;
    void setPaused(bool value) const;

    // Why the graph does not run, such as a rule of the extension that the file breaks, a node that holds no copy of a model or a loop that never ends, or empty while it runs.
    [[nodiscard]] std::string getProblem() const;

    // The seconds that the graph ran.
    [[nodiscard]] double getTime() const;

    // The events and the variables of the graph as the file describes them, none for a graph with a problem.
    [[nodiscard]] std::span<const nodes3d::BehaviorGraphData3D::Event> getEvents() const;
    [[nodiscard]] std::span<const nodes3d::BehaviorGraphData3D::Variable> getVariables() const;

    // The event of the graph with the id. Throws `std::invalid_argument` for an id that no event of the graph has and `std::logic_error` with the reason for a graph that does not run.
    [[nodiscard]] const nodes3d::BehaviorGraphData3D::Event& getEvent(std::string_view id) const;

    // Sends an event to the graph for its next update, where a socket without an argument takes its value of the file. Throws `std::invalid_argument` for an event or a socket that the graph lacks, and for a value of another type, and `std::logic_error` once `BehaviorPlayer3D::kMaxWaiting` events wait for a graph that rests.
    void emit(std::string_view event, std::span<const Argument> arguments = {}) const;

    // Calls the slot with every event that the graph sends, after the update that sent it.
    core::Connection onEvent(core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options = {}) const;

    // Throw `std::invalid_argument` for a variable that the graph lacks and for a value of another type.
    [[nodiscard]] nodes3d::BehaviorValue3D getVariable(std::string_view name) const;
    void setVariable(std::string_view name, const nodes3d::BehaviorValue3D& value) const;

    // A property of the object model of the file by its pointer, such as `/nodes/3/translation` or `/materials/0/pbrMetallicRoughness/baseColorFactor`, as this copy shows it. Throw `std::invalid_argument` for a pointer that names nothing of the model, and for setting a property that nothing sets or that takes values of another type.
    [[nodiscard]] nodes3d::BehaviorValue3D getProperty(std::string_view pointer) const;
    void setProperty(std::string_view pointer, const nodes3d::BehaviorValue3D& value) const;

    // Hands the graph a press on a node of the copy and the node that a pointer is over, or an invalid node once the pointer left the copy, which it hears in its next update. They return whether the node takes it: a node that the file or the graph made no target of selection or hover, and one that is no node of the file, does not. `Graphics3DPlugin::selectNode` and `hoverNode` find the node under a ray.
    bool select(const nodes3d::Node3D& node, const Pointer& pointer) const;
    bool hover(const nodes3d::Node3D& node, const Pointer& pointer) const;

  private:
    nodes::Component component;
};

} // namespace haylen::graphics3d
