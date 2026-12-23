#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/RoundedPolygon2D.hpp"

namespace haylen::math {

// The way from one outline to another. It matches the corners of both that point the same way and lie closest, those that point out before those that point in, keeping their order around the outline, and cuts the curves of both at the same shares of the way between matched corners, so every curve of one has a partner in the other and the outline of any progress is one curve for each pair.
class Morph2D final {
  public:
    // A curve of the first outline and the curve of the second one that it turns into.
    struct Pair {
        RoundedPolygon2D::Curve start{};
        RoundedPolygon2D::Curve finish{};

        // Returns the curve at a progress from 0, the start, to 1, the finish, where a progress past either end carries the way on.
        [[nodiscard]] RoundedPolygon2D::Curve at(float progress) const noexcept {
            return RoundedPolygon2D::Curve::lerp(start, finish, progress);
        }
    };

    // Replaces the pairs with those between the two outlines, which leaves none when either has no curve. The storage stays, so matching again allocates nothing once it has grown.
    void match(const RoundedPolygon2D::Outline& start, const RoundedPolygon2D::Outline& finish);

    // Replaces the pairs with those of an outline that every progress keeps as it is.
    void hold(const RoundedPolygon2D::Outline& outline);

    // Replaces the outline with the one of a progress between two matched outlines, whose corners are the pairs of corners that match.
    void trace(float progress, RoundedPolygon2D::Outline& outline) const;

    // The pairs, which follow each other around the outline.
    [[nodiscard]] const std::vector<Pair>& getPairs() const noexcept {
        return pairs;
    }

  private:
    // The share of the length of an outline at the end of each of `kSamples` steps of every curve.
    using Track = std::vector<float>;

    // Two corners that turn into each other: their shares of the length of their outlines, their vertices and whether both point out.
    struct Match {
        float start = 0.0F;
        float finish = 0.0F;
        Vec2 startVertex{};
        Vec2 finishVertex{};
        bool convex = true;
    };

    // Two corners that could turn into each other, with whether the first one points in and how far apart they lie.
    struct Candidate {
        bool concave = false;
        float distance = 0.0F;
        std::uint32_t start = 0;
        std::uint32_t finish = 0;
    };

    // The steps that measure the length of a curve.
    static constexpr std::size_t kSamples = 12;

    // Cuts closer than this share of an outline are one, and so are corners.
    static constexpr float kLeastShare = 1.0e-4F;

    static void measure(const RoundedPolygon2D::Outline& outline, Track& track);
    [[nodiscard]] static float getStart(const Track& track, std::size_t curve) noexcept;
    [[nodiscard]] static float getShare(const Track& track, const RoundedPolygon2D::Corner& corner) noexcept;

    // Returns the part of the outline between two shares of its length that lie on one of its curves.
    [[nodiscard]] static RoundedPolygon2D::Curve cut(const RoundedPolygon2D::Outline& outline, const Track& track, float from, float to) noexcept;
    [[nodiscard]] static float getParameter(const Track& track, std::size_t curve, float share) noexcept;

    // Returns the distance from one share to another forward around an outline, from 0 to below 1.
    [[nodiscard]] static float getForward(float from, float to) noexcept;

    void matchCorners(const RoundedPolygon2D::Outline& start, const RoundedPolygon2D::Outline& finish);
    void insert(const Match& match);

    // Turns the way around one outline from its first match into the way around the other one there, where the members name the shares of the outlines.
    [[nodiscard]] float translate(float way, float Match::* from, float Match::* to) const noexcept;
    void collectCuts();

    std::vector<Pair> pairs;
    Track startTrack;
    Track finishTrack;
    std::vector<Candidate> candidates;

    // The matches in their order from the first one around the outline, and the ways around from it where a curve of either outline ends.
    std::vector<Match> matches;
    std::vector<float> cuts;
};

} // namespace haylen::math
