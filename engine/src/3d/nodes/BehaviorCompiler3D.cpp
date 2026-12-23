#include "3d/nodes/BehaviorCompiler3D.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::nodes3d {

BehaviorCompiler3D::BehaviorCompiler3D(BehaviorGraphData3D description, const BehaviorOperations3D& registry) : graph(new BehaviorGraph3D()), operations(registry) {
    graph->data = std::move(description);
}

std::shared_ptr<const BehaviorGraph3D> BehaviorCompiler3D::compile() {
    const BehaviorGraphData3D& data = graph->data;
    if (!data.problem.empty()) {
        fail(data.problem);
    }

    if (data.nodes.size() > BehaviorGraph3D::kMaxNodes) {
        fail(std::format("The behavior graph holds {} nodes, and Haylen runs graphs of up to {}.", data.nodes.size(), BehaviorGraph3D::kMaxNodes));
    }

    checkEvents();
    checkDeclarations();
    for (std::size_t index = 0; index < data.nodes.size(); ++index) {
        addNode(index);
    }

    for (std::size_t index = 0; index < data.nodes.size(); ++index) {
        joinFlows(index);
    }

    // A player finds the nodes that hear an event in this order, and the nodes that hear one event keep the order of the graph.
    std::ranges::sort(graph->triggers, {}, [](const BehaviorGraph3D::Trigger& trigger) { return std::tuple(trigger.kind, trigger.index, trigger.node); });
    graph->data.nodes = {};
    return graph;
}

void BehaviorCompiler3D::checkEvents() const {
    std::set<std::string_view> ids;
    for (std::size_t index = 0; index < graph->data.events.size(); ++index) {
        const BehaviorGraphData3D::Event& event = graph->data.events[index];
        if (!event.id.empty() && !ids.insert(event.id).second) {
            fail(std::format("The behavior graph holds two events with the id \"{}\", which each need one of their own.", event.id));
        }

        if (std::ranges::find(event.sockets, "event", &BehaviorGraphData3D::Socket::id) != event.sockets.end()) {
            fail(std::format("The event {} of the behavior graph holds a value named \"event\", which is the reference that the graph gives every event.", index));
        }
    }
}

void BehaviorCompiler3D::checkDeclarations() const {
    std::set<std::string> keys;
    for (const BehaviorGraphData3D::Declaration& declaration : graph->data.declarations) {
        std::set<std::string> sockets;
        for (const BehaviorGraphData3D::Socket& socket : declaration.inputs) {
            sockets.insert(std::format("{}:{}", core::EnumNames<BehaviorValue3D::Type>::name(socket.value.value.type), socket.id));
        }

        std::string key = std::format("{}\n{}", declaration.extension, declaration.operation);
        for (const std::string& socket : sockets) {
            key += '\n';
            key += socket;
        }

        if (!keys.insert(std::move(key)).second) {
            fail(std::format("The behavior graph declares the operation \"{}\" twice with the same inputs.", declaration.operation));
        }

        if (declaration.extension.empty() && operations.find({}, declaration.operation) == nullptr) {
            fail(std::format("The behavior graph declares the operation \"{}\", which \"KHR_interactivity\" does not define, without the extension that defines it.", declaration.operation));
        }
    }
}

void BehaviorCompiler3D::addNode(std::size_t index) {
    const BehaviorGraphData3D::Node& source = graph->data.nodes[index];
    if (source.declaration >= graph->data.declarations.size()) {
        fail(std::format("The node {} of the behavior graph names the declaration {}, and the graph holds {}.", index, source.declaration, graph->data.declarations.size()));
    }

    const BehaviorGraphData3D::Declaration& declaration = graph->data.declarations[source.declaration];
    BehaviorSetup3D setup(graph->data, index);
    readTypes(setup);

    BehaviorGraph3D::Node node{.operation = declaration.operation};
    if (const BehaviorOperations3D::Factory* factory = operations.find(declaration.extension, declaration.operation)) {
        node.code = (*factory)(setup);
    }

    // An operation of an extension that nothing defines with the sockets that the file declares does nothing, while its outputs keep their first values.
    const bool matches = declaration.extension.empty() || (!setup.foreign && setup.declared.size() == declaration.inputs.size() && setup.outputs.size() == declaration.outputs.size());
    if (!node.code || !matches) {
        node.code = nullptr;
        setup.clear();
        addDeclared(setup, declaration);
    }

    node.pure = setup.entries.empty() && !setup.trigger;
    addInputs(setup, node);
    addOutputs(setup, node);
    if (setup.trigger) {
        BehaviorGraph3D::Trigger trigger = *setup.trigger;
        trigger.node = static_cast<std::uint32_t>(index);
        graph->triggers.push_back(trigger);
    }

    node.firstState = static_cast<std::uint32_t>(graph->stateSize);
    graph->stateSize += setup.stateSize;
    if (graph->stateSize > BehaviorGraph3D::kMaxValues) {
        fail(std::format("The nodes of the behavior graph keep more than the {} counters that Haylen gives a graph.", BehaviorGraph3D::kMaxValues));
    }

    graph->nodes.push_back(std::move(node));
    entryIds.push_back(std::move(setup.entries));
    flowIds.push_back(std::move(setup.flows));
}

void BehaviorCompiler3D::readTypes(BehaviorSetup3D& setup) const {
    const BehaviorGraphData3D::Node& source = graph->data.nodes[setup.place];
    if (source.inputs.size() > BehaviorGraph3D::kMaxSockets || source.flows.size() > BehaviorGraph3D::kMaxSockets) {
        setup.fail(std::format("holds more than {} inputs or output flows", BehaviorGraph3D::kMaxSockets));
    }

    for (const BehaviorGraphData3D::Input& input : source.inputs) {
        if (!input.node) {
            setup.types.push_back(input.value.value.type);
            continue;
        }

        if (*input.node >= setup.place) {
            setup.fail(std::format("takes its input \"{}\" from the node {}, and a node takes values only from the ones before it", input.id, *input.node));
        }

        const std::vector<std::string>& ids = outputIds[*input.node];
        const auto position = std::ranges::find(ids, input.socket);
        if (position == ids.end()) {
            setup.fail(std::format("takes its input \"{}\" from the output \"{}\" of the node {}, which has no such output", input.id, input.socket, *input.node));
        }

        const std::size_t output = graph->nodes[*input.node].firstOutput + static_cast<std::size_t>(position - ids.begin());
        const BehaviorValue3D::Type type = graph->values[output].value.type;
        if (input.type && *input.type != type) {
            setup.fail(std::format("gives its input \"{}\" the type \"{}\", and the output it takes has the type \"{}\"", input.id, core::EnumNames<BehaviorValue3D::Type>::name(*input.type), core::EnumNames<BehaviorValue3D::Type>::name(type)));
        }

        setup.types.push_back(type);
    }
}

void BehaviorCompiler3D::addInputs(const BehaviorSetup3D& setup, BehaviorGraph3D::Node& node) {
    node.firstInput = static_cast<std::uint32_t>(graph->inputs.size());
    node.inputCount = static_cast<std::uint32_t>(setup.declared.size());
    for (const std::size_t place : setup.declared) {
        const BehaviorGraphData3D::Input& input = graph->data.nodes[setup.place].inputs[place];
        if (!input.node) {
            graph->inputs.push_back({.value = addValue(input.value)});
            continue;
        }

        const std::vector<std::string>& ids = outputIds[*input.node];
        const auto output = static_cast<std::uint32_t>(std::ranges::find(ids, input.socket) - ids.begin());
        graph->inputs.push_back({.value = graph->nodes[*input.node].firstOutput + output, .node = static_cast<std::uint32_t>(*input.node)});
    }
}

void BehaviorCompiler3D::addOutputs(BehaviorSetup3D& setup, BehaviorGraph3D::Node& node) {
    node.firstOutput = static_cast<std::uint32_t>(graph->values.size());
    node.outputCount = static_cast<std::uint32_t>(setup.outputs.size());
    std::vector<std::string> ids;
    ids.reserve(setup.outputs.size());
    for (BehaviorSetup3D::Output& output : setup.outputs) {
        addValue(std::move(output.value));
        ids.push_back(std::move(output.id));
    }

    outputIds.push_back(std::move(ids));
}

// A flow that the operation does not know changes nothing, while its node still has to be one after its own.
void BehaviorCompiler3D::joinFlows(std::size_t index) {
    const std::vector<BehaviorGraphData3D::Flow>& sources = graph->data.nodes[index].flows;
    for (const BehaviorGraphData3D::Flow& source : sources) {
        if (source.node <= index || source.node >= graph->nodes.size()) {
            fail(std::format("The flow \"{}\" of the node {} of the behavior graph leads to the node {}, and a flow leads only to a node after its own.", source.id, index, source.node));
        }
    }

    BehaviorGraph3D::Node& node = graph->nodes[index];
    node.firstFlow = static_cast<std::uint32_t>(graph->flows.size());
    node.flowCount = static_cast<std::uint32_t>(flowIds[index].size());
    for (const std::string& id : flowIds[index]) {
        BehaviorGraph3D::Flow flow;
        const auto source = std::ranges::find(sources, id, &BehaviorGraphData3D::Flow::id);
        if (source != sources.end()) {
            const std::vector<std::string>& entries = entryIds[source->node];
            const auto entry = std::ranges::find(entries, source->socket);
            if (entry != entries.end()) {
                flow = {.node = static_cast<std::uint32_t>(source->node), .entry = static_cast<std::uint32_t>(entry - entries.begin())};
            }
        }

        graph->flows.push_back(flow);
    }
}

void BehaviorCompiler3D::addDeclared(BehaviorSetup3D& setup, const BehaviorGraphData3D::Declaration& declaration) {
    for (const BehaviorGraphData3D::Socket& socket : declaration.inputs) {
        setup.addInput(socket.id, socket.value.value.type);
    }

    for (const BehaviorGraphData3D::Socket& socket : declaration.outputs) {
        setup.addOutput(socket.id, socket.value.value.type);
    }
}

std::uint32_t BehaviorCompiler3D::addValue(BehaviorGraphData3D::Constant value) {
    if (graph->values.size() >= BehaviorGraph3D::kMaxValues) {
        fail(std::format("The behavior graph holds more than the {} values that Haylen gives the constants and the outputs of a graph.", BehaviorGraph3D::kMaxValues));
    }

    graph->values.push_back(std::move(value));
    return static_cast<std::uint32_t>(graph->values.size() - 1);
}

void BehaviorCompiler3D::fail(const std::string& problem) {
    throw std::invalid_argument(problem);
}

} // namespace haylen::nodes3d
