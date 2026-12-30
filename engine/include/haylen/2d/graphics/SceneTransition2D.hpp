#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/scenes/Direction.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// The built-in scene transition effects. Each one draws the outgoing and incoming images over the visible area, and the direction tells where motion, wipes, waves and page turns go. Effects that show one scene at a time change the stack halfway, and effects that show both scenes change it at the start and let the outgoing scenes exit at the end.
class SceneTransition2D final : public core::TransitionEffect {
  public:
    enum class Kind : std::uint8_t {
        // Fades the outgoing scene to the color and the incoming one back from it.
        Fade,
        // Fades the outgoing scene into the incoming one.
        CrossFade,
        // The incoming scene moves in toward the direction and covers the outgoing one, which stays still.
        MoveIn,
        // The incoming scene slides in toward the direction while the outgoing one slides a third of the way and darkens, like a navigation stack.
        SlideIn,
        // Both scenes move together toward the direction, the incoming one pushing the outgoing one out.
        Push,
        // The outgoing scene shrinks away while the incoming one grows in.
        ShrinkGrow,
        // The outgoing scene turns around the vertical axis toward the direction, and the incoming one turns in on its back.
        FlipX,
        // The outgoing scene turns around the horizontal axis toward the direction, and the incoming one turns in on its back.
        FlipY,
        // A flip that moves away while it turns, around the vertical axis for horizontal directions and the horizontal axis otherwise.
        ZoomFlip,
        // The outgoing scene spins and shrinks away, and the incoming one spins and grows back.
        RotoZoom,
        // The outgoing scene shrinks and jumps out toward the direction, and the incoming one jumps in and grows.
        JumpZoom,
        // The outgoing scene splits into columns that slide up and down out of view, and the incoming one closes back from them.
        SplitColumns,
        // The outgoing scene splits into rows that slide left and right out of view, and the incoming one closes back from them.
        SplitRows,
        // The tiles of the outgoing scene turn off in random order and uncover the incoming one.
        TurnOffTiles,
        // The tiles of the outgoing scene shrink away in a wave that travels toward the direction.
        FadeTiles,
        // The outgoing scene curls away like a page turned toward the direction.
        PageTurn,
        // A hand sweeps clockwise from twelve o'clock and uncovers the incoming scene.
        RadialClockwise,
        // A hand sweeps counterclockwise from twelve o'clock and uncovers the incoming scene.
        RadialCounterclockwise,
        // An edge moves toward the direction and uncovers the incoming scene.
        Wipe,
        // The incoming scene grows out of the center.
        InOut,
        // The outgoing scene shrinks into the center and uncovers the incoming one.
        OutIn,
        // A circle closes on the outgoing scene to the color and opens on the incoming one.
        Iris,
        // The incoming scene appears in random order, a few pixels at a time.
        Dissolve,
        // The outgoing scene breaks into growing blocks and the incoming one comes back out of them.
        Pixelate,
    };

    // An effect of the kind that moves toward the direction of the options and passes through their color.
    SceneTransition2D(Kind value, const Options& look) noexcept : kind(value), options(look) {}

    [[nodiscard]] float getSwitchProgress() const noexcept override;
    [[nodiscard]] float getExitProgress() const noexcept override;
    // The images that move, scale, fade or show through a rectangle tell it. A scene that turns, spins, breaks into pieces, shows through another shape or lies behind the other one hides its native views.
    [[nodiscard]] std::optional<Placement> getPlacement(Image image, float progress) const override;
    // Draws through the 2D renderer of the engine.
    void render(core::Engine& engine, const Frames& frames, float progress) override;

    // A transition that fades through a color, the classic one.
    [[nodiscard]] static core::SceneManager::Transition fade(float seconds, math::Color color = math::Color::black());

  private:
    // A turn draws as a grid whose corners follow the perspective, fine enough that the image stays straight inside each cell.
    static constexpr int kTurnColumns = 48;
    static constexpr int kTurnRows = 12;
    static constexpr int kTileColumns = 16;
    static constexpr int kSplits = 3;

    // The corners of the unit square, which every edge of a wipe crosses.
    static constexpr std::array<math::Vec2, 4> kSquare{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{0.0F, 1.0F}};

    // The captured scenes hold premultiplied colors, because they render over the clear color, which a transparent window keeps transparent.
    static const DrawOrder2D& kCapturedOrder;

    // Returns the steps toward the direction on each axis, from -1 to 1.
    [[nodiscard]] static math::Vec2 getSteps(scenes::Direction direction) noexcept;
    [[nodiscard]] static bool isVertical(scenes::Direction direction) noexcept;

    // Returns the part of the area that a rectangle of the unit square covers.
    [[nodiscard]] static math::Rect2D getPlace(const math::Rect2D& area, const math::Rect2D& part) noexcept;

    // Returns the part of the texture, in pixels, that a rectangle of the unit square covers.
    [[nodiscard]] static math::Rect2D getSource(const graphics::Texture& texture, const math::Rect2D& part) noexcept;

    // Returns a random number from 0 to 1 that only depends on the index.
    [[nodiscard]] static float getHash(int index) noexcept;

    // Draws a part of the texture, a rectangle of the unit square, over the target rectangle.
    static void drawImage(Renderer2D& renderer, const graphics::Texture& texture, const math::Rect2D& target, math::Color tint = math::Color::white(), const math::Rect2D& part = {0.0F, 0.0F, 1.0F, 1.0F});

    // Draws the whole texture over the area scaled and turned around the pivot, a point of the unit square.
    static void drawTransformed(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, math::Vec2 pivot, float scale, float rotation);
    void drawTurn(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, float angle, bool vertical, float scale);

    // Draws the part of the texture where the dot product of the normal with a point of the unit square stays below the limit.
    void drawRegion(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, math::Vec2 normal, float limit);

    void drawGrid(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, float progress, bool wave);
    void drawSplit(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress, bool columns);
    // Returns the place of a scene that jumps out or in, in the size of the area.
    [[nodiscard]] math::Rect2D getJumpPlace(float progress) const noexcept;

    // Returns the part of the unit square that an edge which moves toward the direction left behind, and the rest of the square before the edge. The direction runs along one axis.
    [[nodiscard]] static math::Rect2D getPassed(math::Vec2 steps, float progress) noexcept;
    [[nodiscard]] static math::Rect2D getAhead(math::Vec2 steps, float progress) noexcept;
    void drawJump(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress) const;
    void drawMotion(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress) const;
    void drawBlend(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress, ImageBlend2D::Pattern pattern) const;

    Kind kind;
    Options options;

    // The pieces of the frame, which keep their memory while the transition plays.
    std::vector<MeshVertex2D> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<SpriteInstance2D> pieces;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::SceneTransition2D::Kind> : EnumTable<haylen::graphics2d::SceneTransition2D::Kind> {
    static constexpr std::array<Entry, 24> kNames{{
        {"fade", Value::Fade}, {"crossFade", Value::CrossFade}, {"moveIn", Value::MoveIn}, {"slideIn", Value::SlideIn}, {"push", Value::Push}, {"shrinkGrow", Value::ShrinkGrow}, {"flipX", Value::FlipX}, {"flipY", Value::FlipY}, {"zoomFlip", Value::ZoomFlip}, {"rotoZoom", Value::RotoZoom}, {"jumpZoom", Value::JumpZoom}, {"splitColumns", Value::SplitColumns}, {"splitRows", Value::SplitRows}, {"turnOffTiles", Value::TurnOffTiles}, {"fadeTiles", Value::FadeTiles}, {"pageTurn", Value::PageTurn}, {"radialClockwise", Value::RadialClockwise}, {"radialCounterclockwise", Value::RadialCounterclockwise}, {"wipe", Value::Wipe}, {"inOut", Value::InOut}, {"outIn", Value::OutIn}, {"iris", Value::Iris}, {"dissolve", Value::Dissolve}, {"pixelate", Value::Pixelate},
    }};
};

} // namespace haylen::core
