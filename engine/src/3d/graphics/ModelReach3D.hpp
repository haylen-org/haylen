#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {
class Clip3D;
} // namespace haylen::animation3d

namespace haylen::graphics3d {

class Mesh3D;

// Measures the upright cylinder around the up axis of a model that holds its meshes whole at any turn, at rest and through every clip of the model, which it plays on the processor in steps.
class ModelReach3D final {
  public:
    // The radius of the cylinder and the heights of its ends over the origin of the model, in meters.
    struct Reach {
        float radius = 0.0F;
        float bottom = 0.0F;
        float top = 0.0F;
    };

    // Measures the scene that the file of the model shows, or nothing for a model without a mesh.
    [[nodiscard]] static std::optional<Reach> measure(const Model3D& model);

  private:
    static constexpr float kStepsPerSecond = 15.0F;
    static constexpr std::size_t kMaxSteps = 90;

    explicit ModelReach3D(const Model3D& measured);

    void rest();
    void playClip(const animation3d::Clip3D& clip);

    // The node that each track of the clip moves, or none for a track of something else.
    [[nodiscard]] std::vector<std::optional<std::size_t>> findTargets(const animation3d::Clip3D& clip) const;
    void readTrack(const animation3d::Track3D& track, std::size_t node, std::span<const float> value);
    void addPose();
    void addNode(std::size_t node, const math::Mat4& parent);
    void addMesh(std::size_t node);

    // A mesh without a skin reaches as far as both its sphere and its box do, where its targets move a vertex by up to `morphed` meters of the mesh.
    void addPlaced(const Mesh3D& mesh, float morphed, const math::Mat4& placement);
    void add(const Reach& part);
    [[nodiscard]] static Reach measureSphere(const math::Sphere3D& sphere) noexcept;

    const Model3D& model;
    std::vector<math::Transform3D> transforms;
    std::vector<math::Mat4> matrices;
    std::vector<std::vector<float>> weights;
    std::vector<math::Mat4> palette;
    std::optional<animation3d::Pose3D> pose;
    std::optional<Reach> reach;
};

} // namespace haylen::graphics3d
