#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class RenderWorld3D;

// The debug drawing of 3D, which the drawers of the debug drawings that are on fill in meters for one view of a frame, and which code of the app fills for every view through `Renderer3D::getDebugDraw`. A view draws it over its image without light: lines that keep their thickness in points of the screen at every distance with an edge that fades over one pixel, each hidden behind the surfaces of the view while its depth test is on. Boxes, spheres, capsules, cylinders, arrows and circles draw as lines too, and the circles of `haylen.debug.DebugDraw`, which name no plane, face the camera of the view. Labels of text mark points in the world, which the renderer projects onto the screen, where they draw over every surface. The drawing keeps the storage of its lines and labels from frame to frame, so a frame that draws as many as the one before allocates nothing.
class DebugDraw3D final : public debug::DebugDrawProvider {
  public:
    // How a line or a shape draws: its thickness in points of the screen, whether the surfaces of the view hide it where they lie in front of it, and the seconds of real time that it stays in the drawing of `Renderer3D::getDebugDraw`, where 0 shows it in one frame. The drawing of a view fills again in every frame and reads no duration.
    struct Style {
        float thickness = 2.0F;
        bool depthTest = true;
        float duration = 0.0F;
    };

    // The size of a label in points of the screen and its duration, which has the meaning of that of a line.
    struct LabelStyle {
        float size = 14.0F;
        float duration = 0.0F;
    };

    // One line, with its ends in meters.
    struct Line {
        math::Vec3 from{};
        math::Vec3 to{};
        math::Color color{};
        Style style{};
    };

    // A label of text at a point in meters, whose text lies in the text of the drawing from its first byte.
    struct Label {
        math::Vec3 position{};
        math::Color color{};
        LabelStyle style{};
        std::size_t first = 0;
        std::size_t length = 0;
    };

    // The lines of each whole circle of a shape, the longest head of an arrow in meters, and the most lines and bytes of labels that one view draws in a frame, past which it leaves the rest out and the renderer logs it once.
    static constexpr int kCircleLines = 32;
    static constexpr float kArrowHead = 0.5F;
    static constexpr std::size_t kMaxLines = 1U << 20U;
    static constexpr std::size_t kMaxLabelBytes = 1U << 20U;

    // The colors of the axes `x`, `y` and `z`.
    static constexpr math::Color kAxisX{0.93F, 0.27F, 0.27F, 1.0F};
    static constexpr math::Color kAxisY{0.35F, 0.80F, 0.35F, 1.0F};
    static constexpr math::Color kAxisZ{0.30F, 0.50F, 1.0F, 1.0F};

    DebugDraw3D() = default;

    // Forgets the lines of the frame before and takes the right and up axes of the camera of the view, which the circles that name no plane lie in, and the world that the view shows.
    void begin(math::Vec3 cameraRight, math::Vec3 cameraUp, std::weak_ptr<RenderWorld3D> viewWorld = {}) noexcept;

    // Adds the lines and the labels of another drawing, such as those of `Renderer3D::getDebugDraw` to the drawing of each view.
    void append(const DebugDraw3D& other);

    // Forgets the lines and labels that show in one frame, once a frame drew them, and starts the time of the others that it drew first.
    void finishFrame() noexcept;

    // Takes the seconds from the duration of every line and label that a frame drew, forgets those whose time is over and returns whether there were any, so what the next frame draws changed.
    bool advance(float seconds) noexcept;

    // Moves the lines and labels to an origin moved by the offset, so what stays for a while keeps its place in the world. Throws `std::invalid_argument` for an offset that is not finite.
    void shiftOrigin(const math::DVec3& offset);

    // The world that the view shows, so a drawer draws only what lies in it, or null once the world is gone and for the drawing of every view.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> getWorld() const noexcept {
        return world.lock();
    }

    void drawLine(math::Vec3 from, math::Vec3 to, math::Color color, const Style& style) noexcept;

    // The twelve edges of a box along the axes of the world, or of a box of the half sizes turned by the rotation around its center.
    void drawBox(const math::Box3D& box, math::Color color, const Style& style) noexcept;
    void drawBox(math::Vec3 center, math::Vec3 halfExtents, const math::Quat& rotation, math::Color color, const Style& style) noexcept;

    // The twelve edges of a box whose corners go through a matrix, such as the box of a mesh through the transform of its instance, or the cube of clip space through the inverse of a view projection, which gives the volume that the projection sees.
    void drawBox(const math::Box3D& box, const math::Mat4& transform, math::Color color, const Style& style) noexcept;

    // Three circles around the center in the planes of the axes of the world.
    void drawSphere(math::Vec3 center, float radius, math::Color color, const Style& style) noexcept;

    // The circle in the plane through the center that faces the normal, which needs no length of one.
    void drawCircle(math::Vec3 center, math::Vec3 normal, float radius, math::Color color, const Style& style) noexcept;

    // A capsule or a cylinder between the centers of its ends: the circles of its ends, four lines along its side and, for a capsule, the half circles of its caps.
    void drawCapsule(math::Vec3 from, math::Vec3 to, float radius, math::Color color, const Style& style) noexcept;
    void drawCylinder(math::Vec3 from, math::Vec3 to, float radius, math::Color color, const Style& style) noexcept;

    // The cone of the directions within a half angle in radians, from 0 to pi, around a direction, which needs no length of one: four lines from its tip to its rim, where the sphere of the length in meters around the tip ends it, such as the light of a spot.
    void drawCone(math::Vec3 tip, math::Vec3 direction, float halfAngle, float length, math::Color color, const Style& style) noexcept;

    // A line with a head of four lines at its end, a fifth of its length long and at most `kArrowHead` meters.
    void drawArrow(math::Vec3 from, math::Vec3 to, math::Color color, const Style& style) noexcept;

    // The lines from each point to the next, and from the last to the first of a closed line of three points or more.
    void drawPolyline(std::span<const math::Vec3> points, bool closed, math::Color color, const Style& style) noexcept;

    // The axes of a placement as three arrows of the length in meters, whatever the scale of the matrix: `x` red, `y` green and `z` blue.
    void drawAxes(const math::Mat4& transform, float length, const Style& style) noexcept;

    // A square in the plane through the center that faces the normal, `size` meters on each side and split into `divisions` cells along each side. Its sides follow the axes of the world where the normal lies along one of them.
    void drawGrid(math::Vec3 center, math::Vec3 normal, float size, int divisions, math::Color color, const Style& style) noexcept;

    // Rings around the center at even distances up to the radius, in the plane that faces the normal, split into sectors by lines from the center to the last ring.
    void drawPolarGrid(math::Vec3 center, math::Vec3 normal, float radius, int rings, int sectors, math::Color color, const Style& style) noexcept;

    // The part of a plane around a point of it: a square of `size` meters on each side with its diagonals, and an arrow along the normal of a quarter of the side.
    void drawPlane(math::Vec3 center, math::Vec3 normal, float size, math::Color color, const Style& style) noexcept;

    // A label of the text above the point.
    void drawText(math::Vec3 position, std::string_view content, math::Color color, const LabelStyle& style) noexcept;

    [[nodiscard]] std::span<const Line> getLines() const noexcept {
        return lines;
    }

    [[nodiscard]] std::span<const Label> getLabels() const noexcept {
        return labels;
    }

    [[nodiscard]] std::string_view getText(const Label& label) const noexcept {
        return std::string_view(text).substr(label.first, label.length);
    }

    // Whether the drawing left lines or labels out past `kMaxLines` or `kMaxLabelBytes` since it began.
    [[nodiscard]] bool isFull() const noexcept {
        return full;
    }

    // The face of `haylen.debug.DebugDraw`, whose thicknesses are in points of the screen and whose lines take the state of the depth test that the last call set.
    [[nodiscard]] debug::DrawingDestination getDestination() noexcept override;
    [[nodiscard]] float getUnitSize() noexcept override;
    void drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept override;
    void drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept override;
    void drawCircle(math::Vec3 center, float radius, math::Color color) noexcept override;
    void drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept override;
    void drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept override;
    // A label of the text above the point, of the size in points of the screen.
    void drawText(math::Vec3 position, std::string_view content, float size, math::Color color) noexcept override;
    void setDepthTest(bool enabled) noexcept override;

    // Two axes of a length of one across a direction that needs no length of one, or across the axis `y` for a direction without a length.
    [[nodiscard]] static std::pair<math::Vec3, math::Vec3> getAcross(math::Vec3 direction) noexcept;

  private:
    // The corners of a box count its far side along each axis in the bits of their index, so two corners share an edge when their indices differ in one bit.
    using Corners = std::array<math::Vec3, 8>;
    void drawEdges(const Corners& corners, math::Color color, const Style& style) noexcept;

    // Draws the part of a circle from one angle to the other in the plane of two axes of a length of one, in `kCircleLines` lines for a whole turn.
    void drawArcLines(math::Vec3 center, math::Vec3 first, math::Vec3 second, float radius, float startAngle, float endAngle, math::Color color, const Style& style) noexcept;
    void drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color) noexcept;
    void drawRound(math::Vec3 from, math::Vec3 to, float radius, bool caps, math::Color color, const Style& style) noexcept;

    // Forgets those of the first lines and labels that have no time left, keeping the texts of the others, and returns whether there were any.
    bool removeEnded(std::size_t lineCount, std::size_t labelCount) noexcept;

    std::vector<Line> lines;
    std::vector<Label> labels;
    std::string text;

    // The lines and labels that a frame drew, which come first and whose time passes.
    std::size_t shownLines = 0;
    std::size_t shownLabels = 0;
    math::Vec3 right = math::Vec3::right();
    math::Vec3 up = math::Vec3::up();
    std::weak_ptr<RenderWorld3D> world;
    bool depthTest = true;
    bool full = false;
};

} // namespace haylen::graphics3d
