#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::graphics3d {

// The root of a copy of a model by the key of its tree and its own key in that tree, as the tracks of an animator name it, so the copies of a scene and of a view beside it never take each other's place.
struct ModelRoot3D final {
    struct Hash {
        [[nodiscard]] std::size_t operator()(const ModelRoot3D& root) const noexcept {
            core::Fnv1a<std::uint64_t> hash;
            hash.mix(root.tree);
            hash.mix(root.node);
            return static_cast<std::size_t>(hash.getValue());
        }
    };

    [[nodiscard]] static ModelRoot3D of(const nodes3d::Node3D& node) {
        return {.tree = node.getTree().getKey(), .node = node.getKey()};
    }

    std::uint64_t tree = 0;
    std::uint64_t node = 0;

    [[nodiscard]] friend bool operator==(const ModelRoot3D&, const ModelRoot3D&) = default;
};

} // namespace haylen::graphics3d
