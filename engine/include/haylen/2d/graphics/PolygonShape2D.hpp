#pragma once

#include <memory>
#include <optional>
#include <variant>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Path2D;
class PolygonTessellation2D;

// A rounded polygon, or the morph from one rounded polygon to another, that shapes, boxes and glass draw as, that a node of the UI takes as its form and that clips an image. The progress of a morph is read when it draws, so what holds the shape follows it without being built again. The shape keeps its triangles between draws, so one that draws again at the same sizes copies them, and one whose progress changes in every frame builds them again in the same storage.
class PolygonShape2D final {
  public:
    explicit PolygonShape2D(math::RoundedPolygon2D polygon);
    PolygonShape2D(math::RoundedPolygon2D from, math::RoundedPolygon2D to);

    // Makes the morph from what one shape shows to what another one shows, each its polygon or, between the ends of a morph, its outline at the present progress, so a change that starts in the middle of another one goes on from there.
    PolygonShape2D(const PolygonShape2D& from, const PolygonShape2D& to);
    ~PolygonShape2D();
    PolygonShape2D(const PolygonShape2D&) = delete;
    PolygonShape2D& operator=(const PolygonShape2D&) = delete;

    // Names the progress for tweens and inspectors.
    static void describe(core::TypeBuilder<PolygonShape2D>& type);

    [[nodiscard]] bool isMorph() const noexcept {
        return finish.has_value();
    }

    // Tells whether the shape shows the same as another one at every size, which two shapes of equal polygons do.
    [[nodiscard]] bool isSameForm(const PolygonShape2D& other) const;

    // How far the morph has come, from 0, the start, to 1, the finish. A progress past either end carries the way on, as a spring that swings past its goal does, and a shape that does not morph keeps its form at any progress.
    [[nodiscard]] float getProgress() const noexcept {
        return progress;
    }

    // Throws `std::invalid_argument` for a progress that is not finite.
    void setProgress(float value);

    // Tells whether a point lies inside the shape that fills the area.
    [[nodiscard]] bool contains(const math::Rect2D& area, math::Vec2 point) const;

    // Replaces the outlines with those of both ends in an area of the size, where a shape that does not morph leaves the outline of its finish as it is.
    void traceEnds(math::Vec2 size, math::RoundedPolygon2D::Outline& startOutline, math::RoundedPolygon2D::Outline& finishOutline) const;

    // Adds the outline of the shape that fills the area to a path, as one closed outline of curves. An area without a size, or one so thin for its length that the shape draws nothing in it, adds nothing. Throws `std::invalid_argument` for an area that is not finite.
    void trace(const math::Rect2D& area, Path2D& path) const;

    // The triangles that the renderer keeps for the shape between draws.
    [[nodiscard]] PolygonTessellation2D& getTessellation() const noexcept {
        return *tessellation;
    }

  private:
    // An end of the morph: a polygon, or the outline that another shape showed, in shares of the area it drew in last.
    using End = std::variant<math::RoundedPolygon2D, math::RoundedPolygon2D::Outline>;

    [[nodiscard]] End capture() const;
    [[nodiscard]] static bool isSameEnd(const End& first, const End& second);
    static void traceEnd(const End& end, math::Vec2 size, math::RoundedPolygon2D::Outline& outline);
    static void scale(math::RoundedPolygon2D::Outline& outline, math::Vec2 factor) noexcept;

    End start;
    std::optional<End> finish;
    float progress = 0.0F;
    std::unique_ptr<PolygonTessellation2D> tessellation;
};

} // namespace haylen::graphics2d
