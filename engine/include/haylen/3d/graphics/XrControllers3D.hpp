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
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;
class XrRuntimeModels3D;

// The controllers and the rays of the sources of input of an XR session in a 3D world, whose rays tell their listeners what they point at and press, so an object of the world reacts to them, and reach the parts of the world that take pointers, such as the GUIs of a `GuiPanel3D`, as pens that hover, press with the trigger or the pinch of a hand, and scroll as they drag. A controller that a hand holds shows the model that the runtime draws for it where the runtime has one, a file of glTF that loads on the task pool and whose nodes move and hide as the runtime tells, and otherwise the model of a controller made for Haylen at its grip, whose trigger, squeeze, thumbstick and buttons move and light up with their state, and every source casts its ray from its aim into the pickable meshes of the world, which a beam shows up to the first mesh it meets, or up to its length, with a dot where it meets one. A tracked hand takes no model of a controller, and a source that points with the head or a finger on a screen shows only its dot. The meshes are unlit, cast no shadow, take the layers of the options and are not pickable, so the rays and the raycasts of the world never meet them. The camera places the space of the session in the world, as `Renderer3D::renderSession` does.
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

        // Throws `std::invalid_argument` for a length of the rays that is not finite or not above 0, or a color that is not finite.
        void check() const;
    };

    // The ray of a source of input in the frame, in the world, and the first pickable mesh that it meets within its length.
    struct Ray {
        std::uint64_t source = 0;
        math::Ray3D ray{};
        std::optional<RenderWorld3D::Hit> hit{};
    };

    // What a ray did in an update. It enters the pickable mesh that it starts to meet, moves while it meets the same mesh at another point, and leaves it as it meets another mesh, none or the source goes away. A press is the trigger or the squeeze of its source going down, which `button` names, on the mesh that the ray meets then, or on none, and its release names the same mesh, with the hit of the ray on it while the ray still meets it, so an object follows a press that slides off it. The `hit` of an enter, a move and a press is where the ray meets the mesh, with the coordinate of its texture in `uv`, and a leave has none.
    struct RayEvent {
        enum class Type : std::uint8_t {
            Enter,
            Move,
            Leave,
            Press,
            Release,
        };

        // The button of a press or a release.
        enum class Button : std::uint8_t {
            Trigger,
            Squeeze,
        };

        Type type = Type::Move;
        std::uint64_t source = 0;
        std::optional<Button> button{};
        math::Ray3D ray{};
        MeshInstance3D instance{};
        std::optional<RenderWorld3D::Hit> hit{};

        // Whether a part of the world took the press of the trigger, such as a button of a GUI on a panel, so the app does nothing else for it.
        bool taken = false;
    };

    using RaySignal = core::Signal<const RayEvent&>;

    // The radius of the beam and of the dot where a ray meets a mesh, in meters.
    static constexpr float kBeamRadius = 0.0015F;
    static constexpr float kDotRadius = 0.006F;

    // How far the trigger turns, the thumbstick tilts and the buttons sink when they are pressed all the way.
    static constexpr float kTriggerTurn = 0.35F;
    static constexpr float kThumbstickTilt = 0.35F;
    static constexpr float kButtonTravel = 0.0015F;

    // Throws as `Options::check` does.
    XrControllers3D(graphics::Device& device, core::JobSystem& jobs, const graphics::ImageDecoders& decoders, const Shaders3D& shaders, std::shared_ptr<RenderWorld3D> world, const Options& options);
    ~XrControllers3D();

    XrControllers3D(const XrControllers3D&) = delete;
    XrControllers3D& operator=(const XrControllers3D&) = delete;

    // Places the models, the beams and the dots of the sources of the frame of the session and casts their rays, and takes out those of the sources that left, or all of them while the session does not run. It asks a running session for the models of its runtime. The listeners of the rays hear the events of the update once it placed every source, in the order of the sources, and a source that left leaves its mesh and releases its buttons.
    void update(xr::Session& session, const Camera3D& camera);

    // Hears what the rays do from the next update on, until the owner of the options ends or the connection is disconnected.
    core::Connection onRay(RaySignal::Slot slot, RaySignal::Options connection = {});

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

    // The buttons of a source whose presses and releases the rays report, by their bits of `xr::Session` in the order of `RayEvent::Button`.
    static constexpr std::array<std::uint32_t, 2> kRayButtons{xr::Session::kTrigger, xr::Session::kSqueeze};

    // The instances of a source of input, which stay while the source stays, with the mesh that its ray meets and the mesh that each of its buttons pressed.
    struct Controller {
        std::uint64_t source = 0;
        std::array<MeshInstance3D, kParts> parts{};
        MeshInstance3D beam{};
        MeshInstance3D dot{};
        MeshInstance3D hovered{};
        std::optional<math::Vec3> hoveredPoint{};
        std::uint32_t buttons = 0;
        std::array<MeshInstance3D, kRayButtons.size()> pressed{};
        math::Ray3D ray{};
        bool seen = false;
    };

    // What the ray of a source does as a pointer of the world in an update.
    struct Aim {
        std::uint64_t source = 0;
        math::Ray3D ray{};
        bool wasDown = false;
        bool down = false;
        bool gone = false;
    };

    void prepare();
    void point();
    bool send(const Aim& aim, ui::PointerEvent::Kind kind, bool hovering) const;
    [[nodiscard]] Controller& findController(std::uint64_t source);
    void place(Controller& controller, const xr::Session::InputSource& source, const Camera3D& camera, const Ray& cast);
    void placeModel(Controller& controller, const xr::Session::InputSource& source, const math::Mat4& grip);
    void placeRay(Controller& controller, const xr::Session::InputSource& source, const Ray& cast);
    [[nodiscard]] bool isPartActive(Part part, const xr::Session::InputSource& source) const noexcept;
    void deliver();
    void trackRay(Controller& controller, const xr::Session::InputSource& source, const Ray& cast);
    void leaveRay(Controller& controller);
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
    std::unique_ptr<XrRuntimeModels3D> runtimeModels;
    std::vector<Controller> controllers;
    std::vector<Ray> rays;
    std::vector<Aim> aims;
    std::vector<RayEvent> events;
    std::vector<RayEvent> delivered;
    RaySignal listeners;
    bool delivering = false;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::XrControllers3D::RayEvent::Type> : EnumTable<haylen::graphics3d::XrControllers3D::RayEvent::Type> {
    static constexpr std::array<Entry, 5> kNames{{{"enter", Value::Enter}, {"move", Value::Move}, {"leave", Value::Leave}, {"press", Value::Press}, {"release", Value::Release}}};
};

template <> struct EnumNames<haylen::graphics3d::XrControllers3D::RayEvent::Button> : EnumTable<haylen::graphics3d::XrControllers3D::RayEvent::Button> {
    static constexpr std::array<Entry, 2> kNames{{{"trigger", Value::Trigger}, {"squeeze", Value::Squeeze}}};
};

} // namespace haylen::core
