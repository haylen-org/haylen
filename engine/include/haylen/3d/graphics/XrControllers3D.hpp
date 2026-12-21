#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The controllers and the rays of the sources of input of an XR session in a 3D world. A controller that a hand holds shows the model of a controller made for Haylen at its grip, whose trigger, squeeze, thumbstick and buttons move and light up with their state, and every source casts its ray from its aim into the pickable meshes of the world, which a beam shows up to the first mesh it meets, or up to its length, with a dot where it meets one. A tracked hand takes no model of a controller, and a source that points with the head or a finger on a screen shows only its dot. The meshes are unlit, cast no shadow, take the layers of the options and are not pickable, so the rays and the raycasts of the world never meet them. The camera places the space of the session in the world, as `Renderer3D::renderSession` does.
class XrControllers3D final {
  public:
    struct Options {
        bool models = true;
        bool beams = true;
        float rayLength = 5.0F;
        std::uint32_t rayLayers = 0xFFFFFFFFU;
        std::uint32_t layers = 0xFFFFFFFFU;
        math::Color color{.r = 0.16F, .g = 0.17F, .b = 0.2F, .a = 1.0F};
        math::Color activeColor{.r = 0.33F, .g = 0.67F, .b = 1.0F, .a = 1.0F};
        math::Color beamColor{.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.6F};

        // Throws `std::invalid_argument` for a length of the rays that is not finite or not above 0.
        void check() const;
    };

    // The ray of a source of input in the frame, in the world, and the first pickable mesh that it meets within its length.
    struct Ray {
        std::uint64_t source = 0;
        math::Ray3D ray{};
        std::optional<RenderWorld3D::Hit> hit{};
    };

    // The radius of the beam and of the dot where a ray meets a mesh, in meters.
    static constexpr float kBeamRadius = 0.0015F;
    static constexpr float kDotRadius = 0.006F;

    // How far the trigger turns, the thumbstick tilts and the buttons sink when they are pressed all the way.
    static constexpr float kTriggerTurn = 0.35F;
    static constexpr float kThumbstickTilt = 0.35F;
    static constexpr float kButtonTravel = 0.0015F;

    // Throws as `Options::check` does.
    XrControllers3D(graphics::Device& device, std::shared_ptr<RenderWorld3D> world, const Options& options);
    ~XrControllers3D();

    XrControllers3D(const XrControllers3D&) = delete;
    XrControllers3D& operator=(const XrControllers3D&) = delete;

    // Places the models, the beams and the dots of the sources of the frame of the session and casts their rays, and takes out those of the sources that left, or all of them while the session does not run.
    void update(const xr::Session& session, const Camera3D& camera);

    // The rays of the sources of the last update, in the order of the sources of the session.
    [[nodiscard]] std::span<const Ray> getRays() const noexcept {
        return rays;
    }

    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getWorld() const noexcept {
        return world;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Takes the options from the next update on.
    void setOptions(const Options& value);

  private:
    // The parts of the model of a controller, each a mesh of its own that moves with its control.
    enum class Part : std::uint8_t {
        Body,
        Ring,
        Trigger,
        Squeeze,
        Thumbstick,
        Primary,
        Secondary,
        Menu,
    };

    static constexpr std::size_t kParts = 8;

    // Where a part of the model stands in the space of the grip, with the controls of the source in their state, for the hand of the source.
    [[nodiscard]] static math::Mat4 getPartTransform(Part part, const xr::Session::InputSource& source);

    // The instances of a source of input, which stay while the source stays.
    struct Controller {
        std::uint64_t source = 0;
        std::array<MeshInstance3D, kParts> parts{};
        MeshInstance3D beam{};
        MeshInstance3D dot{};
        bool seen = false;
    };

    void prepare();
    [[nodiscard]] Controller& findController(std::uint64_t source);
    void place(Controller& controller, const xr::Session::InputSource& source, const Camera3D& camera, const Ray& cast);
    void placeModel(Controller& controller, const xr::Session::InputSource& source, const math::Mat4& grip);
    void placeRay(Controller& controller, const xr::Session::InputSource& source, const Ray& cast);
    [[nodiscard]] bool isPartActive(Part part, const xr::Session::InputSource& source) const noexcept;
    void removeController(const Controller& controller);
    void removeInstance(MeshInstance3D instance);

    graphics::Device& device;
    std::shared_ptr<RenderWorld3D> world;
    Options options;
    std::array<Mesh3D, kParts> meshes{};
    Mesh3D beamMesh{};
    Mesh3D dotMesh{};
    Material3D material{};
    Material3D beamMaterial{};
    std::vector<Controller> controllers;
    std::vector<Ray> rays;
};

} // namespace haylen::graphics3d
