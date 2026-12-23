#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {
class World;
}

namespace haylen::platform {
struct AccessibilityElement;
}

namespace haylen::ui {
class Context;
class LayoutContext;
class PaintContext;
class Painter;
class PropertyReader;
} // namespace haylen::ui

namespace haylen::graphics3d {

class Graphics3DPlugin;

// Shows a model of the package in 3D inside a GUI, such as a glTF file that a tool previews or a product that a store turns. The 3D renderer draws the model into a render target of the size of the view in pixels, lit by the sky, the ground and a sun, through a camera that an orbit control turns around the model, and the view shows the target as its picture over its background. A drag of the mouse or a finger turns the camera around the model and raises or lowers it, the wheel, the trackpad and two fingers that pinch zoom it, and the left and right keys turn it a step, while the first animation of the model, or the one that `animation` names, plays in a loop. The 3D graphics plugin registers the kind `modelView3d` in the UI and shows the files of the asset type `model3d` in file previews with it.
class ModelView3D final : public ui::Component {
  public:
    static constexpr std::string_view kKind = "modelView3d";

    // The camera goes from twice as far as the distance that frames the whole model to eight times nearer, and stays below a turn of `kMaxPitch` radians above or under the model.
    static constexpr float kMinZoom = 0.5F;
    static constexpr float kMaxZoom = 8.0F;
    static constexpr float kMaxPitch = 1.4F;

    // The largest side in pixels of the picture of a view, and the color behind the model by default.
    static constexpr int kMaxSide = 2048;
    static constexpr math::Color kBackground = math::Color::fromHex(0x2A2F38FFU);

    explicit ModelView3D(core::Engine& engine);
    ~ModelView3D() override;

    ModelView3D(const ModelView3D&) = delete;
    ModelView3D& operator=(const ModelView3D&) = delete;

    static void describe(ui::KindBuilder<ModelView3D>& builder);

    // The root node of the model in the tree of the view, which is invalid while the model loads and without a model, and the camera that draws it.
    [[nodiscard]] const nodes3d::Node3D& getRoot() const noexcept {
        return root;
    }
    [[nodiscard]] const Camera3D& getCamera() const noexcept {
        return camera;
    }

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(ui::FocusDirection direction) const noexcept override {
        return direction == ui::FocusDirection::Left || direction == ui::FocusDirection::Right;
    }
    [[nodiscard]] ui::GestureInterest getGestureInterest(const ui::PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(ui::Context& context, platform::AccessibilityElement& element) const override;
    void completeProperties(const ui::PropertyReader& reader) override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(ui::LayoutContext& layout, const ui::Constraints& constraints) override;
    void render(ui::Context& context, const math::Rect2D& bounds) override;
    void paint(ui::PaintContext& paintContext, ui::Painter& painter) override;

  private:
    // The size of a view without one of its own, the side of the model that the camera starts at, the field of view of the camera and the share of its view kept clear around the model.
    static constexpr float kNaturalSide = 240.0F;
    static constexpr math::Vec3 kStartSide{0.45F, 0.35F, 0.8F};
    static constexpr float kFieldOfView = 0.7F;
    static constexpr float kPadding = 0.05F;
    // The units of a drag that a key turns the camera by, about 15 degrees, and the units of the wheel that take a step of zoom, so about 120 units halve the distance.
    static constexpr float kKeyTurn = 52.0F;
    static constexpr float kWheelStep = 18.0F;

    // Starts loading the model of `model` into a world of its own, with the lights of the view, in place of the model before it.
    void show(ui::Context& context);
    // Places the model that finished loading in the world of the view. A model that failed stops the app with its reason.
    void place();
    void play();
    // Measures the sphere around the instances of the model once the render world placed them, which the camera frames.
    [[nodiscard]] bool frame();
    // Makes the orbit around the model for the aspect of the picture, keeping the turn and the zoom of the orbit before it.
    void orbit(float aspect);
    void release() noexcept;

    void followItem(ui::Context& context, const math::Rect2D& bounds, bool visible);
    [[nodiscard]] float takeWheelSteps(ui::Context& context, const math::Rect2D& bounds);
    [[nodiscard]] float takePinchSteps();
    [[nodiscard]] math::Vec2 takeDrag();
    // Moves the camera by the input of the frame and draws the model into the picture of the size of the view in pixels.
    void draw(ui::Context& context, const math::Rect2D& bounds, const CameraControl3D::Input& input);

    std::string model;
    std::optional<int> anisotropy;
    std::string animation;
    math::Color background = kBackground;
    ui::TextValue text;

    core::Engine& engine;
    Graphics3DPlugin& graphics;
    core::Connection stopping;

    // The model of the world, the world with its render world, the root of the model in it, the sphere around it once placed, and the clip that plays.
    std::string shown;
    std::optional<int> shownAnisotropy;
    std::optional<assets::Handle<Model3D>> loading;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<RenderWorld3D> renderWorld;
    nodes3d::Node3D root;
    std::optional<math::Sphere3D> framed;
    std::optional<std::string> played;

    // The picture that the model draws into, the camera that draws it and the orbit that moves the camera, made for the aspect of the picture with the distance that frames the model.
    graphics::RenderTarget target;
    Camera3D camera;
    std::optional<OrbitControl3D> control;
    float orbitAspect = 0.0F;
    float framingDistance = 0.0F;

    // Where the pointer that turns the camera was in the last frame, and the two fingers of a pinch.
    std::optional<math::Vec2> grabbed;
    std::optional<std::array<math::Vec2, 2>> pinched;
};

} // namespace haylen::graphics3d
