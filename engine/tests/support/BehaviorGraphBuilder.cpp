#include "support/BehaviorGraphBuilder.hpp"

#include <format>
#include <utility>

#include "haylen/3d/nodes/BehaviorOperations3D.hpp"

namespace haylen::test {

void BehaviorGraphBuilder::declare(std::string_view operation, std::string_view extension, Sockets inputs, Sockets outputs) {
    nodes3d::BehaviorGraphData3D::Declaration declaration{.operation = std::string(operation), .extension = std::string(extension)};
    for (const auto& [id, type] : inputs) {
        declaration.inputs.push_back({.id = std::string(id), .value = {.value = nodes3d::BehaviorValue3D::getDefault(type)}});
    }

    for (const auto& [id, type] : outputs) {
        declaration.outputs.push_back({.id = std::string(id), .value = {.value = nodes3d::BehaviorValue3D::getDefault(type)}});
    }

    data.declarations.push_back(std::move(declaration));
}

std::size_t BehaviorGraphBuilder::add(std::string_view operation, std::string_view extension) {
    std::size_t declaration = 0;
    while (declaration < data.declarations.size() && (data.declarations[declaration].operation != operation || data.declarations[declaration].extension != extension)) {
        ++declaration;
    }

    if (declaration == data.declarations.size()) {
        data.declarations.push_back({.operation = std::string(operation), .extension = std::string(extension)});
    }

    data.nodes.push_back({.declaration = declaration});
    return data.nodes.size() - 1;
}

void BehaviorGraphBuilder::configure(std::size_t node, std::string_view id, const core::Json& value) {
    data.nodes.at(node).configuration[std::string(id)] = value.is_array() ? value : core::Json::array({value});
}

void BehaviorGraphBuilder::set(std::size_t node, std::string_view id, const nodes3d::BehaviorValue3D& value) {
    data.nodes.at(node).inputs.push_back({.id = std::string(id), .type = value.type, .value = {.value = value}});
}

void BehaviorGraphBuilder::refer(std::size_t node, std::string_view id, std::string_view pointer) {
    data.nodes.at(node).inputs.push_back({.id = std::string(id), .type = nodes3d::BehaviorValue3D::Type::Ref, .value = {.value = nodes3d::BehaviorValue3D::getDefault(nodes3d::BehaviorValue3D::Type::Ref), .pointer = std::string(pointer)}});
}

void BehaviorGraphBuilder::link(std::size_t node, std::string_view id, std::size_t source, std::string_view socket) {
    data.nodes.at(node).inputs.push_back({.id = std::string(id), .node = source, .socket = std::string(socket)});
}

void BehaviorGraphBuilder::flow(std::size_t node, std::string_view id, std::size_t target, std::string_view socket) {
    data.nodes.at(node).flows.push_back({.id = std::string(id), .node = target, .socket = std::string(socket)});
}

std::size_t BehaviorGraphBuilder::addReport(std::size_t source, std::string_view socket, nodes3d::BehaviorValue3D::Type type) {
    const std::size_t event = data.events.size();
    data.events.push_back({.id = std::format("report{}", event), .sockets = {{.id = "value", .value = {.value = nodes3d::BehaviorValue3D::getDefault(type)}}}});
    const std::size_t node = add("event/send");
    configure(node, "event", event);
    link(node, "value", source, socket);
    return node;
}

std::size_t BehaviorGraphBuilder::addMark() {
    const std::size_t event = data.events.size();
    data.events.push_back({.id = std::format("mark{}", event)});
    const std::size_t node = add("event/send");
    configure(node, "event", event);
    return node;
}

std::shared_ptr<const nodes3d::BehaviorGraph3D> BehaviorGraphBuilder::compile() const {
    const nodes3d::BehaviorOperations3D operations;
    return nodes3d::BehaviorGraph3D::compile(data, operations);
}

} // namespace haylen::test
