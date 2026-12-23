#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// The models of the controllers that the runtime of an XR session draws, for `XrControllers3D`. It asks the session for them with the extensions of glTF that the engine reads, loads the file of each model on the task pool and draws its meshes at the root of the model, moving and hiding the nodes that the runtime moves and hides in each frame, a hidden node with every node under it. A model whose file does not load stays out with a warning, so its controller shows the model of Haylen.
class XrRuntimeModels3D final {
  public:
    XrRuntimeModels3D(graphics::Device& graphics, core::JobSystem& jobs, const graphics::ImageDecoders& decoders, const Shaders3D& shaders, std::shared_ptr<RenderWorld3D> target);
    ~XrRuntimeModels3D();

    XrRuntimeModels3D(const XrRuntimeModels3D&) = delete;
    XrRuntimeModels3D& operator=(const XrRuntimeModels3D&) = delete;

    // Places the models of the frame of the session, shown where `shown` lets them, with the layers of the controllers, and takes out those that the runtime no longer offers.
    void update(xr::Session& session, const Camera3D& camera, bool shown, std::uint32_t layers);

    // Whether a model of the hand loaded, which then takes the place of the model of Haylen.
    [[nodiscard]] bool hasModel(xr::Session::Handedness handedness) const noexcept;

    // Takes every model out of the world.
    void clear();

  private:
    enum class Load : std::uint8_t {
        Loading,
        Loaded,
        Failed,
    };

    // A model of the runtime: its file once it loaded, an instance for each node with a mesh, the place of each node among the nodes that the runtime moves, and the matrices of the nodes in the space of the model and the joints of each skin by their nodes, which every frame reuses.
    struct Entry {
        std::uint64_t id = 0;
        xr::Session::Handedness handedness = xr::Session::Handedness::None;
        Load load = Load::Loading;
        std::vector<std::string> names;
        Model3D model{};
        std::vector<std::size_t> meshNodes;
        std::vector<MeshInstance3D> instances;
        std::vector<std::optional<std::size_t>> moved;
        std::vector<math::Mat4> matrices;
        std::vector<bool> visible;
        std::vector<std::vector<std::size_t>> joints;
        bool seen = false;
    };

    void start(xr::Session& session, const xr::Session::Model& model);
    void finish(std::uint64_t id, const Model3D& model);
    void place(Entry& entry, const xr::Session::Model& model, const Camera3D& camera, bool shown);
    void placeNode(Entry& entry, const xr::Session::Model& model, std::size_t node, const math::Mat4& parent, bool parentVisible);
    void removeInstances(Entry& entry);
    [[nodiscard]] Entry* find(std::uint64_t id) noexcept;

    graphics::Device& device;
    core::JobSystem& jobs;
    const graphics::ImageDecoders& imageDecoders;
    const Shaders3D& packages;
    std::shared_ptr<RenderWorld3D> world;
    std::vector<Entry> entries;
    std::vector<math::Mat4> palette;
    std::uint32_t layers = 0xFFFFFFFFU;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
