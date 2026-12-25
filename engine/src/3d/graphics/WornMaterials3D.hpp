#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/core/FunctionRef.hpp"

namespace haylen::graphics3d {

// Keeps a copy of each material that the instances of the worlds wear as it was in the last frame, so they go on with it while the pipelines that a change of the material picks compile.
class WornMaterials3D final {
  public:
    // A material that picks other pipelines than in the last frame, with the copy of it as it was then.
    struct Change {
        Material3D material;
        Material3D before;
    };

    // Gives a number that tells the pipelines that a material may pick from those of another one, whatever its mesh.
    using GetKey = core::FunctionRef<std::uint64_t(const Material3D&)>;

    void add(const Material3D& material, GetKey getKey);

    // The materials that pick other pipelines since the last call. A frame in which no material changed looks at none.
    [[nodiscard]] std::vector<Change> follow(GetKey getKey);

  private:
    struct Worn {
        Material3D::Weak material;
        Material3D copy;
        std::uint64_t key = 0;
        std::uint32_t version = 0;
    };

    std::unordered_map<std::uint32_t, Worn> worn;
    std::uint32_t followed = 0;
};

} // namespace haylen::graphics3d
