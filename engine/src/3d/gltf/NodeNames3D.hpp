#pragma once

#include <algorithm>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string_view>

namespace haylen::gltf {

// Finds the node that a person names for a bake. A glTF file may give several nodes one name, which then names none of them.
class NodeNames3D final {
  public:
    NodeNames3D() = delete;

    // Returns the place of the node in the nodes of the file, each with its `name`. Throws `std::invalid_argument` with a sentence that names the file for a name that no node or several nodes have.
    template <typename Nodes> [[nodiscard]] static std::size_t find(const Nodes& nodes, std::string_view name, std::string_view file) {
        const auto named = [name](const auto& node) { return node.name == name; };
        const auto count = std::ranges::count_if(nodes, named);
        if (count == 0) {
            throw std::invalid_argument(std::format("The model \"{}\" has no node named \"{}\".", file, name));
        }

        if (count > 1) {
            throw std::invalid_argument(std::format("The model \"{}\" has {} nodes named \"{}\", so the name tells none of them. Rename the node in the source of the model, so no other node has its name.", file, count, name));
        }

        return static_cast<std::size_t>(std::ranges::find_if(nodes, named) - nodes.begin());
    }
};

} // namespace haylen::gltf
