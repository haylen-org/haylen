#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/GizmoHandle.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {
class Input;
}

namespace haylen::graphics {

// The transform gizmo of an editor, which moves, rotates and scales a target through the handles around it: an arrow along each axis, a square on the plane of each two axes and a dot at the center that move it, a ring around each axis and a ring around the view that rotate it, and a handle along each axis and a cube at the center that scale it. The handles keep their size on the screen at any distance, the axes run along the world or along the target, moves snap to a grid and turns to angles, and an axis or a plane that the view sees from its end or its edge fades and leaves reach, so no angle of the view loses a drag. Every drag follows a ray of the world: the mouse and a finger grab the handles through the ray from the eye through their point, with a wider reach for a finger, a controller or a hand through its own ray, and the keys and gamepads pick a handle and steer a point of the screen from it, through `update` with the input that `readInput` gathers or through the methods it calls. A drawer of the view shows its pieces: `graphics3d::Gizmo3D` through the 3D renderer, and the inspector of the engine over the things of 2D that it picks. Plugins and components add handles of their own through `addHandle`, which the gizmo lays out, reaches and draws like its own.
class Gizmo final {
  public:
    // The axes of the handles: those of the world, or those of the target, turned by its rotation. Scaling always runs along the axes of the target.
    enum class Space : std::uint8_t {
        World,
        Local,
    };

    // Which axes the handles of a mode show, so a target that moves on the ground shows `x` and `z` alone.
    struct Axes {
        bool x = true;
        bool y = true;
        bool z = true;

        friend bool operator==(const Axes&, const Axes&) = default;
    };

    // Which modes the gizmo offers, so a target that only moves offers the move alone.
    struct Modes {
        bool move = true;
        bool rotate = true;
        bool scale = true;

        friend bool operator==(const Modes&, const Modes&) = default;
    };

    // The steps of the snapping: the meters of the grid of a move, the radians of a turn and the share of the scale, 0 for each kind that does not snap.
    struct Snap {
        float move = 0.0F;
        float rotate = 0.0F;
        float scale = 0.0F;
    };

    // The modes it offers and the one it shows, its space, the axes of each mode, whether the dot at the center moves the target across the view, the ring around the view turns it and the cube at the center scales it on every axis, its size and the reach of its handles in units of the destination for the mouse and for a finger, the steps of the snapping and whether it snaps, and the units of the destination per second that a stick held all the way moves a handle.
    struct Options {
        Modes modes{};
        GizmoMode mode = GizmoMode::Move;
        Space space = Space::World;
        Axes moveAxes{};
        Axes rotateAxes{};
        Axes scaleAxes{};
        bool viewMove = true;
        bool viewRotate = true;
        bool uniformScale = true;
        float size = 100.0F;
        float hitRadius = 8.0F;
        float touchHitRadius = 24.0F;
        Snap snap{};
        bool snapping = false;
        float steerSpeed = 300.0F;

        // Throws `std::invalid_argument` for no mode, a mode it does not offer, a size, a reach or a speed that is not a finite number above 0, or a step of snapping that is not a finite number of 0 or more.
        void check() const;
    };

    // The input of one frame: where the pointer is on the destination, or the ray of a pointer in the world, such as a controller or a hand, which takes the place of the point, whether it is down, where a press that began since the frame before went down, also once it ended again, so it drags too, whether it is a finger, whether it reported the point since the window last changed, as `input::Touch::reported` and `input::Input::isMouseReported` tell, the direction from -1 to 1 that the keys and sticks steer the picked handle along on the screen, a mode that a key asks for, and whether the person asks for the next mode, the other space or the next handle, or holds the key that turns the snapping the other way.
    struct Input {
        std::optional<math::Vec2> pointer{};
        std::optional<math::Ray3D> ray{};
        bool down = false;
        std::optional<math::Vec2> start{};
        bool touch = false;
        bool reported = true;
        math::Vec2 steer{};
        std::optional<GizmoMode> mode{};
        bool nextMode = false;
        bool toggleSpace = false;
        bool nextHandle = false;
        bool snap = false;
    };

    // The gamepad that steers.
    struct ReadOptions {
        std::size_t gamepad = 0;
    };

    // Throws as `Options::check` does.
    explicit Gizmo(const Options& options);
    ~Gizmo();

    Gizmo(const Gizmo&) = delete;
    Gizmo& operator=(const Gizmo&) = delete;

    // Gathers the input of the frame: the mouse or the first finger, unless the UI holds the pointer, W, E and R for the modes, T for the other space, Q for the next handle, either Control to snap the other way and the arrows to steer, and on the gamepad the left stick and the pad to steer, the north button for the next mode and the west button for the next handle.
    [[nodiscard]] static Input readInput(const input::Input& devices, const ReadOptions& options);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Takes the options and then ends a drag that runs, whose handle may change them again as it ends. Throws as `Options::check` does.
    void setOptions(const Options& value);

    [[nodiscard]] GizmoMode getMode() const noexcept {
        return options.mode;
    }

    // Shows the handles of a mode, which ends a drag that runs. Throws `std::invalid_argument` for a mode it does not offer.
    void setMode(GizmoMode value);

    // Shows the handles of the next mode it offers, after the last one around to the first.
    void nextMode();

    [[nodiscard]] Space getSpace() const noexcept {
        return options.space;
    }
    void setSpace(Space value);

    // Whether the handles snap, which the held key of `Input::snap` turns the other way while it is down.
    [[nodiscard]] bool isSnapping() const noexcept {
        return options.snapping != snapHeld;
    }

    // The position, rotation and scale of the target, which the handles change and the app applies to what it edits. Throws `std::invalid_argument` for a transform that is not finite or a scale of 0 on an axis.
    [[nodiscard]] const math::Transform3D& getTransform() const noexcept {
        return transform;
    }
    void setTransform(const math::Transform3D& value);

    // Adds a handle of a plugin or a component, which shows in every frame after the handles of the gizmo while its opacity is above 0. Throws `std::invalid_argument` for no handle or a name that another handle takes.
    void addHandle(std::shared_ptr<GizmoHandle> handle);

    // Removes a handle that `addHandle` added, ending its drag, and returns whether it was there.
    bool removeHandle(const GizmoHandle& handle);

    [[nodiscard]] GizmoHandle::Context getContext(const GizmoView& view) const;

    // The handle within reach of a ray, the nearest when several are, with the wider reach of a finger for a touch. A point of the destination stands for the ray from the eye through it.
    [[nodiscard]] GizmoHandle* hit(const GizmoView& view, const math::Ray3D& ray, bool touch) const;
    [[nodiscard]] GizmoHandle* hit(const GizmoView& view, math::Vec2 point, bool touch) const;

    // Shows the handle under a ray as hovered, or none without one.
    void hover(const GizmoView& view, const std::optional<math::Ray3D>& ray, bool touch);

    // Starts a drag of the handle within reach of a press, and returns whether one was, so a press elsewhere goes to the app, such as to turn its camera.
    bool press(const GizmoView& view, const math::Ray3D& ray, bool touch);
    bool press(const GizmoView& view, math::Vec2 point, bool touch);

    // Follows the drag of a press to a ray, and returns whether the handle changed what it changes. A drag of points leaves everything where it is once the window changed under the pointer, which a point that was not reported or another area of the view tells, and from the next point that the pointer reports the handle ends its drag and starts it again.
    bool drag(const GizmoView& view, const math::Ray3D& ray);
    bool drag(const GizmoView& view, math::Vec2 point, bool reported = true);

    // Ends the drag of a press or of the keys and sticks. The gizmo holds nothing once the handle hears its end, so a handle may change the gizmo or remove itself there.
    void release();

    // Picks the next handle that shows for the keys and sticks, or the one before it for a negative step.
    void focusNext(const GizmoView& view, int step);

    // Moves the picked handle by a travel in units of the destination, as a pointer would from its grab point, starting a drag of the keys and sticks the first time and again from its grab point once the area of the view changes, and returns whether the handle changed what it changes. The drag ends with `release`.
    bool steer(const GizmoView& view, math::Vec2 travel);

    // Follows the input of a frame of the time in seconds in the view, then lays the gizmo out, and returns whether a handle changed what it changes.
    bool update(const GizmoView& view, const Input& input, float deltaTime);

    // Lays the handles out in the view into the pieces that a drawer shows.
    void layout(const GizmoView& view);
    [[nodiscard]] std::span<const GizmoPiece> getPieces() const noexcept {
        return pieces;
    }

    [[nodiscard]] GizmoHandle* getHeld() const noexcept {
        return held.get();
    }
    [[nodiscard]] GizmoHandle* getHovered() const noexcept {
        return hovered;
    }
    [[nodiscard]] GizmoHandle* getFocus() const noexcept;
    [[nodiscard]] bool isDragging() const noexcept {
        return held != nullptr;
    }
    [[nodiscard]] bool isSteering() const noexcept {
        return steering;
    }

    // The handles in the order they lay out, the handles of the gizmo first.
    [[nodiscard]] std::span<const std::shared_ptr<GizmoHandle>> getHandles() const noexcept {
        return *handles;
    }

  private:
    using Handles = std::vector<std::shared_ptr<GizmoHandle>>;

    // The handle within reach of a ray that still belongs to the gizmo after every handle told its distance.
    [[nodiscard]] std::shared_ptr<GizmoHandle> find(const GizmoView& view, const math::Ray3D& ray, bool touch) const;

    // The ray of the input of a frame: its own ray, or the ray from the eye through its point.
    [[nodiscard]] static std::optional<math::Ray3D> getRay(const GizmoView& view, const Input& input);

    [[nodiscard]] bool isOffered(GizmoMode value) const noexcept;

    // Starts the drag of a handle with a ray.
    void hold(const std::shared_ptr<GizmoHandle>& handle, const GizmoView& view, const math::Ray3D& ray, bool steered);

    // Ends the drag that runs and starts it again with a ray of the view, from where the target is.
    void holdAgain(const GizmoView& view, const math::Ray3D& ray);

    // Ends a drag that runs and leaves the hover and the focus on the handles that remain.
    void cancel();

    Options options;
    math::Transform3D transform{};
    // A handle may add and remove handles while the gizmo goes through them, so a change makes a new list and whatever goes through the old one keeps it.
    std::shared_ptr<const Handles> handles;
    std::vector<GizmoPiece> pieces;
    std::shared_ptr<GizmoHandle> held;
    GizmoHandle* hovered = nullptr;
    std::size_t focus = 0;
    math::Rect2D heldArea{};
    math::Vec2 heldPoint{};
    bool heldAway = false;
    math::Vec2 steerPoint{};
    bool steering = false;
    bool focusShown = false;
    bool pointerDown = false;
    bool snapHeld = false;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::Gizmo::Space> : EnumTable<haylen::graphics::Gizmo::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"world", Value::World}, {"local", Value::Local}}};
};

} // namespace haylen::core
