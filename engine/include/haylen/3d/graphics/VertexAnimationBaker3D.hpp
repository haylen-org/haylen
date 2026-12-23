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
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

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
    // A mesh that a node shows, or one of its copies by its matrix in the space of the node.
    struct Part {
        std::size_t node = 0;
        std::size_t mesh = 0;
        std::optional<math::Mat4> copy{};
    };

    // The state of a node in the frame that bakes: its transform relative to its parent, its morph weights, whether its clip shows it, its matrix in the space of the model and whether it and every node above it show.
    struct NodeState {
        math::Transform3D transform{};
        std::vector<float> weights{};
        bool visible = true;
        math::Mat4 matrix{};
        bool shown = true;
    };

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

    VertexAnimationBaker3D(const ModelData3D& source, const Options& settings);

    [[nodiscard]] VertexAnimationData3D run();
    void collectParts(std::size_t node);
    [[nodiscard]] std::vector<std::shared_ptr<const animation3d::Clip3D>> pickClips() const;
    [[nodiscard]] std::size_t countFrames(const animation3d::Clip3D& clip, bool loop) const;
    [[nodiscard]] VertexAnimationData3D::Sequence bakeClip(const std::shared_ptr<const animation3d::Clip3D>& clip);
    [[nodiscard]] std::vector<NodeTrack> bindTracks(const animation3d::Clip3D& clip) const;

    // Puts every node at rest and then where the numbers of a sample of the clip move it.
    void rest();
    void move(std::span<const NodeTrack> tracks, std::span<const float> values);
    void placeAll();
    void place(std::size_t node, const math::Mat4& parent, bool shown);

    // Joins the parts where the nodes and the pose have them now.
    [[nodiscard]] MeshData3D join() const;
    [[nodiscard]] MeshData3D posePart(const Part& part) const;

    // Draws the triangles of the same material of the model through one slot, which costs one draw, and names the material of each slot.
    void joinSlots(MeshData3D& mesh);

    const ModelData3D& model;
    const Options& options;
    std::vector<Part> parts;
    std::vector<NodeState> states;
    std::optional<animation3d::Pose3D> pose;
    math::Vec3 origin{};

    // The joined mesh of the first frame, whose triangles, coordinates and colors every frame shares.
    std::optional<MeshData3D> joined;
    std::vector<std::optional<std::size_t>> materials;
};

} // namespace haylen::graphics3d
