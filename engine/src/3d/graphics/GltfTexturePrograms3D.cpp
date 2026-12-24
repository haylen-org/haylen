#include "3d/graphics/GltfTexturePrograms3D.hpp"

#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <string>

namespace haylen::graphics3d {

GltfTexturePrograms3D::GltfTexturePrograms3D(const gltf::GltfDocument3D& document) {
    if (document.extensions.is_object() && document.extensions.contains(kExtension)) {
        extension = document.extensions[kExtension];
    }
}

std::optional<std::size_t> GltfTexturePrograms3D::findGraph(const gltf::GltfMaterial3D::TextureInfo& info) {
    if (!info.extensions.is_object()) {
        return std::nullopt;
    }

    const auto link = info.extensions.find(kExtension);
    if (link == info.extensions.end() || !link->is_object()) {
        return std::nullopt;
    }

    // A place that is no number names no graph of the file.
    const auto index = link->find("index");
    return index != link->end() && index->is_number_unsigned() ? index->get<std::size_t>() : std::numeric_limits<std::size_t>::max();
}

// The output comes by its name, or by its place in the list form of the draft.
GltfTexturePrograms3D::Output GltfTexturePrograms3D::readOutput(const gltf::GltfMaterial3D::TextureInfo& info) {
    Output output{.graph = findGraph(info).value_or(std::numeric_limits<std::size_t>::max())};
    const procedural3d::TextureGraph3D& graph = readGraph(output.graph);
    const core::Json& link = info.extensions[kExtension];
    const auto wanted = link.find("output");
    if (wanted == link.end()) {
        return output;
    }

    if (wanted->is_string()) {
        output.name = wanted->get<std::string>();
    } else if (wanted->is_number_unsigned() && wanted->get<std::size_t>() < graph.outputs.size()) {
        output.name = graph.outputs[wanted->get<std::size_t>()].name;
    }

    return output;
}

const GltfTexturePrograms3D::Program& GltfTexturePrograms3D::compile(const Output& output) {
    if (const auto found = programs.find(output); found != programs.end()) {
        return found->second;
    }

    if (!definitions) {
        definitions = procedural3d::TextureGraphParser3D::readDefinitions(extension);
    }

    return programs.emplace(output, Program::compile(readGraph(output.graph), output.name, *definitions)).first->second;
}

std::string GltfTexturePrograms3D::describe(std::size_t graph) const {
    const auto found = graphs.find(graph);
    return found == graphs.end() || found->second.name.empty() ? std::format("{}", graph) : std::format("{} \"{}\"", graph, found->second.name);
}

const procedural3d::TextureGraph3D& GltfTexturePrograms3D::readGraph(std::size_t graph) {
    if (const auto found = graphs.find(graph); found != graphs.end()) {
        return found->second;
    }

    return graphs.emplace(graph, procedural3d::TextureGraphParser3D::readGraph(extension, graph)).first->second;
}

} // namespace haylen::graphics3d
