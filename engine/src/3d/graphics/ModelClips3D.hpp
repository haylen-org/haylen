#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/ModelAccessors3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelMaterials3D.hpp"
#include "3d/graphics/ModelPlan3D.hpp"
#include "3d/graphics/ModelScene3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/gltf/GltfAnimation3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"

namespace haylen::graphics3d {

// Finds what the tracks of the clips of the exported animators move in the document of an export, as the animators find it in the tree, so the frame thread only lists the channels and a worker writes their keys.
class ModelClips3D final {
  public:
    // The aspect is the width of the view over its height, which gives the width of an orthographic camera.
    ModelClips3D(ModelPlan3D& target, const ModelScene3D& nodes, const ModelMaterials3D& surfaces, ModelCopies3D& models, float viewAspect) noexcept : plan(target), scene(nodes), materials(surfaces), copies(models), aspect(viewAspect) {}

    // Lists the clips of every exported animator, where animators that share a clip share its animation in the document. A track that finds nothing in the file stays out, which the plan tells.
    void add();

    // Writes the keys of a clip of the plan as an animation of its document.
    static void write(ModelPlan3D& plan, const ModelPlan3D::Clip& clip, ModelAccessors3D& accessors);

  private:
    // The keys in a second of a track of Bezier curves, which glTF lacks.
    static constexpr float kCurveKeys = 60.0F;

    // What makes one sampler: a track, what scales its numbers and how many of them the property takes.
    using SamplerKey = std::tuple<std::size_t, std::array<float, 4>, std::size_t>;

    // Returns whether the file holds what the track moves.
    [[nodiscard]] bool addTrack(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track);
    [[nodiscard]] bool addTransform(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track, gltf::GltfAnimation3D::Path path);
    [[nodiscard]] bool addFlag(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track);
    [[nodiscard]] bool addCamera(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track, std::string_view property);
    [[nodiscard]] bool addLight(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track, std::string_view property);
    [[nodiscard]] bool addMaterial(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track);

    void addNodeChannel(ModelPlan3D::Clip& clip, std::size_t track, std::size_t node, gltf::GltfAnimation3D::Path path);
    void addPointer(ModelPlan3D::Clip& clip, std::size_t track, std::string pointer, const std::array<float, 4>& scale = {1.0F, 1.0F, 1.0F, 1.0F}, std::size_t components = 0);
    void addChannel(ModelPlan3D::Clip& clip, ModelPlan3D::Channel channel, std::string target);

    // The place of the first node of the name from the node down, as an animator finds the node of a track.
    [[nodiscard]] std::optional<std::size_t> findNode(const nodes3d::Node3D& root, std::string_view name) const;

    [[nodiscard]] static std::size_t writeSampler(const animation3d::Track3D& source, const ModelPlan3D::Channel& channel, float duration, ModelAccessors3D& accessors, gltf::GltfAnimation3D& animation, std::map<std::vector<float>, std::size_t>& times);

    ModelPlan3D& plan;
    const ModelScene3D& scene;
    const ModelMaterials3D& materials;
    ModelCopies3D& copies;
    float aspect = 1.0F;

    // The clips of the plan by the clip that they hold, and the properties that each one moves already.
    std::map<const animation3d::Clip3D*, std::size_t> places;
    std::vector<std::set<std::string>> targets;
};

} // namespace haylen::graphics3d
