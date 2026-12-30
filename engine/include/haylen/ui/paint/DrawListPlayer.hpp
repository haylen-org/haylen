#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/paint/DrawList.hpp"

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::text {
class FontFamily;
}

namespace haylen::ui {

// Replays the draw lists of the UI through the batch entry of the 2D renderer, each at its place among what the windows of the frame draw, with the transform and the tint of its node and inside the clip of its place. The segments of a frame live in storage that frames reuse, so a frame that replays what the frame before replayed allocates nothing.
class DrawListPlayer final {
  public:
    // The part of the list of a node a segment replays: all of it, what the node paints under its children, with the layers that draw before them, or what it paints over them.
    enum class Part : std::uint8_t {
        Whole,
        BeforeChildren,
        AfterChildren,
    };

    // A list and the layers of its node with what keeps them alive until the frame renders, the part of the list that replays, the transform from the coordinates it records in to UI coordinates, the tint of its colors, the clip of its place in the window, and the map of that clip to UI coordinates.
    struct Segment {
        std::shared_ptr<const void> owner{};
        const DrawList* list = nullptr;
        std::span<const DrawList> layers{};
        Part part = Part::Whole;
        math::Transform2D transform{};
        math::Color tint = math::Color::white();
        math::Rect2D placeClip{};
        math::Transform2D clipMap{};
    };

    // A text the frame drew, in UI coordinates.
    struct DrawnText {
        std::shared_ptr<text::FontFamily> family;
        std::string content;
        math::Vec2 origin;
        text::Style style;
        std::vector<text::ColorRun> colors;

        // The direction of the axes of the text on the screen, -1 along an axis that its segment mirrors, so its lines run from the origin toward the left or upward there.
        math::Vec2 axes{1.0F, 1.0F};
    };

    // A fade a list pushed, with its area in UI coordinates and its edges as they lie on the screen.
    struct DrawnFade {
        math::Rect2D area;
        graphics2d::Renderer2D::Fade edges;
    };

    // What the segments of the frame draw, in UI coordinates, in the order the renderer took them and then the segments that no window took, for tools and tests that read where the UI draws.
    struct Drawn {
        std::vector<graphics2d::Shape2D> shapes;

        // The boxes with the values their list gave them, which are those of a style that no single shape draws, such as a box with shadows or an outline.
        std::vector<graphics2d::DrawList2D::Box> boxes;
        std::vector<DrawnText> texts;
        std::vector<graphics2d::DrawList2D::Image> images;
        std::vector<graphics2d::DrawList2D::NineSlice> nineSlices;
        std::vector<graphics2d::DrawList2D::Polygon> polygons;
        std::vector<graphics2d::DrawList2D::Polyline> polylines;

        // The clips of the places of the segments and the clips their lists push.
        std::vector<math::Rect2D> clips;
        std::vector<DrawnFade> fades;

        // The color matrices of the filters that the lists push.
        std::vector<graphics2d::Filter2D::ColorMatrix> filters;
    };

    // Forgets the segments of the last frame, letting go of the lists they kept alive, and keeps their storage.
    void beginFrame() noexcept {
        segments.clear();
        takenOrder.clear();
    }

    // Keeps a segment for the frame and returns its index, which the draw command of its place in a window carries.
    [[nodiscard]] std::size_t add(const Segment& segment);

    [[nodiscard]] const Segment& getSegment(std::size_t index) const {
        return segments.at(index);
    }
    [[nodiscard]] std::span<const Segment> getSegments() const noexcept {
        return segments;
    }

    // Returns where a clip of the place of a segment lies in UI coordinates.
    [[nodiscard]] static math::Rect2D mapClip(const Segment& segment, const math::Rect2D& clip) noexcept;

    // Returns the area that the list of a segment and the layers of its node paint in UI coordinates, before any clip, and an empty rectangle for a segment that paints nothing.
    [[nodiscard]] static math::Rect2D getPainted(const Segment& segment);

    // Notes that the renderer reached a segment at its place among the meshes, whether or not its clip shows any of it.
    void take(std::size_t index);

    // Replays a segment inside the clip of its place, in UI coordinates.
    void play(graphics2d::Renderer2D& renderer, const Segment& segment, const math::Rect2D& clip) const;

    // Collects what the segments of the frame draw.
    [[nodiscard]] Drawn inspect() const;

  private:
    // The commands of a segment, from the first to the one before the end.
    struct Range {
        std::size_t first = 0;
        std::size_t end = 0;
    };

    // What a replay holds open in the renderer while it draws a segment.
    struct Replay {
        graphics2d::Renderer2D& renderer;
        const Segment& segment;
        math::Rect2D clip;
    };

    [[nodiscard]] static Range getRange(const Segment& segment) noexcept;

    // The highlight draws under what the list paints unless the list places it, and the other layers over it.
    [[nodiscard]] static bool drawsLayersBefore(const Segment& segment) noexcept;
    static void begin(Replay& replay);
    static void end(Replay& replay);
    static void playCommands(Replay& replay, const DrawList& list, Range range);
    static void playLayer(Replay& replay, PaintLayer layer);
    static void playMark(Replay& replay, const DrawList& list, const graphics2d::DrawList2D::Mark& mark);
    static void playNested(Replay& replay, const DrawList::Nested& nested);
    static void collect(const Segment& segment, const DrawList& list, Drawn& drawn);
    static void collect(const Segment& segment, const DrawList& list, Range range, Drawn& drawn);
    static void collectMark(const Segment& segment, const DrawList& list, const graphics2d::DrawList2D::Mark& mark, Drawn& drawn);
    static void collectDraw(const Segment& segment, const graphics2d::DrawList2D::Command& command, Drawn& drawn);
    [[nodiscard]] static graphics2d::Shape2D transformShape(const Segment& segment, const graphics2d::Shape2D& shape) noexcept;
    [[nodiscard]] static math::Rect2D transformRect(const math::Transform2D& transform, const math::Rect2D& rect) noexcept;
    [[nodiscard]] static graphics2d::Renderer2D::Fade transformFade(const math::Transform2D& transform, const graphics2d::Renderer2D::Fade& fade) noexcept;
    [[nodiscard]] static float getMagnitude(const math::Transform2D& transform) noexcept;

    static void collectSegment(const Segment& segment, Drawn& drawn);

    std::vector<Segment> segments;
    std::vector<std::size_t> takenOrder;
};

} // namespace haylen::ui
