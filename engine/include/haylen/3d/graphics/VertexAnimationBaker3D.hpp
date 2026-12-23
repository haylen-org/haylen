#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"

namespace haylen::graphics3d {

class ModelShape3D;

// Bakes the clips of a model into a vertex animation: every mesh of the model joined into one, moved at each frame by the skeleton, the morph targets and the nodes that the clips animate, so a crowd of the model plays them in its vertex stage. It works on the CPU alone and takes long enough to belong on a worker or in the build of an app.
class VertexAnimationBaker3D final {
  public:
    // Bakes the meshes at and under the node of the name, with the place of that node at rest as the origin, or the whole model for an empty name, and the clips of the names, or every clip for none. A clip loops unless `heldClips` names it, whose last frame then holds. The tangents bake only when asked for, since a surface needs them only to read normal maps. The levels of detail simplify the first frame and move with every frame.
    struct Options {
        std::string node{};
        std::vector<std::string> clips{};
        std::vector<std::string> heldClips{};
        float framesPerSecond = 30.0F;
        bool tangents = false;
        std::optional<MeshTools3D::LodOptions> lods{};
    };

    // Throws `std::invalid_argument` with a sentence that names the file for a node or a clip that the model lacks, no clips, a node without meshes or a rate that is not a finite number above 0, and as `VertexAnimationData3D::fromFrames` and `MeshTools3D::generateLods` do.
    [[nodiscard]] static VertexAnimationData3D bake(const ModelData3D& model, const Options& options);

  private:
    // A track of a clip that moves a node, by the first of its numbers in a sample.
    struct NodeTrack {
        enum class Kind : std::uint8_t {
            Position,
            Rotation,
            Scale,
            Weights,
            Visible,
        };

        std::size_t node = 0;
        Kind kind = Kind::Position;
        std::size_t offset = 0;
        std::size_t count = 0;
    };

    VertexAnimationBaker3D(const ModelData3D& source, const Options& settings, ModelShape3D& parts);

    [[nodiscard]] VertexAnimationData3D run();
    [[nodiscard]] std::vector<std::shared_ptr<const animation3d::Clip3D>> pickClips() const;
    [[nodiscard]] std::size_t countFrames(const animation3d::Clip3D& clip, bool loop) const;
    [[nodiscard]] VertexAnimationData3D::Sequence bakeClip(const std::shared_ptr<const animation3d::Clip3D>& clip);
    [[nodiscard]] std::vector<NodeTrack> bindTracks(const animation3d::Clip3D& clip) const;

    // Moves the nodes, which are at rest, where the numbers of a sample of the clip place them.
    void move(std::span<const NodeTrack> tracks, std::span<const float> values);

    const ModelData3D& model;
    const Options& options;
    ModelShape3D& shape;

    // The joined mesh of the first frame, whose triangles, coordinates and colors every frame shares.
    std::optional<MeshData3D> joined;
    std::vector<std::optional<std::size_t>> materials;
};

} // namespace haylen::graphics3d
