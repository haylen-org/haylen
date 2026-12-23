#include "haylen/math/Morph2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <tuple>

#include "haylen/math/Vec2.hpp"

namespace haylen::math {

void Morph2D::match(const RoundedPolygon2D::Outline& start, const RoundedPolygon2D::Outline& finish) {
    pairs.clear();
    if (start.curves.empty() || finish.curves.empty()) {
        return;
    }

    measure(start, startTrack);
    measure(finish, finishTrack);
    matchCorners(start, finish);
    collectCuts();

    const Match& first = matches.front();
    for (std::size_t index = 0; index + 1 < cuts.size(); ++index) {
        const float from = cuts[index];
        const float to = cuts[index + 1];
        const RoundedPolygon2D::Curve before = cut(start, startTrack, first.start + from, first.start + to);
        const RoundedPolygon2D::Curve after = cut(finish, finishTrack, first.finish + translate(from, &Match::start, &Match::finish), first.finish + translate(to, &Match::start, &Match::finish));
        pairs.push_back({.start = before, .finish = after});
    }

    // Cuts that count as one leave a gap as small as the shares they skip, which closes at the end of the curve before it.
    for (std::size_t index = 0; index < pairs.size(); ++index) {
        Pair& next = pairs[(index + 1) % pairs.size()];
        next.start.start = pairs[index].start.end;
        next.finish.start = pairs[index].finish.end;
    }
}

void Morph2D::hold(const RoundedPolygon2D::Outline& outline) {
    pairs.clear();
    matches.clear();
    cuts.clear();
    for (const RoundedPolygon2D::Curve& curve : outline.curves) {
        pairs.push_back({.start = curve, .finish = curve});
    }
}

// The outline starts at the first match, and each other corner lies where a curve starts or on the one curve that its way falls on.
void Morph2D::trace(float progress, RoundedPolygon2D::Outline& outline) const {
    outline.curves.clear();
    outline.corners.clear();
    for (const Pair& pair : pairs) {
        outline.curves.push_back(pair.at(progress));
    }

    for (const Match& match : matches) {
        const float way = getForward(matches.front().start, match.start);
        const auto after = std::ranges::upper_bound(cuts, way + kLeastShare);
        const auto curve = static_cast<std::size_t>(std::max<std::ptrdiff_t>(after - cuts.begin(), 1) - 1);
        const bool sharp = way - cuts[curve] < kLeastShare;
        const Vec2 vertex = Vec2::lerp(match.startVertex, match.finishVertex, progress);
        outline.corners.push_back({.vertex = vertex, .first = static_cast<std::uint32_t>(curve), .count = sharp ? 0U : 1U, .convex = match.convex});
    }
}

void Morph2D::measure(const RoundedPolygon2D::Outline& outline, Track& track) {
    track.clear();
    float length = 0.0F;
    for (const RoundedPolygon2D::Curve& curve : outline.curves) {
        Vec2 previous = curve.start;
        for (std::size_t sample = 1; sample <= kSamples; ++sample) {
            const Vec2 point = curve.evaluate(static_cast<float>(sample) / static_cast<float>(kSamples));
            length += Vec2::distance(previous, point);
            previous = point;
            track.push_back(length);
        }
    }

    for (float& share : track) {
        share /= length;
    }
}

float Morph2D::getStart(const Track& track, std::size_t curve) noexcept {
    return curve == 0 ? 0.0F : track[curve * kSamples - 1];
}

// A corner lies in the middle of its curves, and a sharp one where the curve after it starts.
float Morph2D::getShare(const Track& track, const RoundedPolygon2D::Corner& corner) noexcept {
    const float start = getStart(track, corner.first);
    return (start + getStart(track, corner.first + corner.count)) * 0.5F;
}

float Morph2D::getParameter(const Track& track, std::size_t curve, float share) noexcept {
    float before = getStart(track, curve);
    for (std::size_t sample = 0; sample < kSamples; ++sample) {
        const float after = track[curve * kSamples + sample];
        if (share <= after) {
            const float part = after > before ? std::max(share - before, 0.0F) / (after - before) : 0.0F;
            return (static_cast<float>(sample) + part) / static_cast<float>(kSamples);
        }

        before = after;
    }

    return 1.0F;
}

// The middle of the part tells the curve it lies on, whose ends bound it.
RoundedPolygon2D::Curve Morph2D::cut(const RoundedPolygon2D::Outline& outline, const Track& track, float from, float to) noexcept {
    const float middle = (from + to) * 0.5F;
    const float turns = std::floor(middle);
    const auto sample = static_cast<std::size_t>(std::ranges::lower_bound(track, middle - turns) - track.begin());
    const std::size_t curve = std::min(sample / kSamples, outline.curves.size() - 1);
    return outline.curves[curve].cut(getParameter(track, curve, from - turns), getParameter(track, curve, to - turns));
}

float Morph2D::getForward(float from, float to) noexcept {
    const float way = to - from;
    return way - std::floor(way);
}

// The corners that point out match first, from the closest pair on, since they carry the form of an outline, and those that point in take the room that is left between them. Two outlines whose corners never turn alike, such as a polygon squeezed into a line, match by their closest corners, so the first candidate always exists and always matches.
void Morph2D::matchCorners(const RoundedPolygon2D::Outline& start, const RoundedPolygon2D::Outline& finish) {
    matches.clear();
    candidates.clear();
    Candidate closest{.distance = std::numeric_limits<float>::infinity()};
    for (std::uint32_t first = 0; first < start.corners.size(); ++first) {
        for (std::uint32_t second = 0; second < finish.corners.size(); ++second) {
            const bool concave = !start.corners[first].convex;
            const Candidate candidate{.concave = concave, .distance = Vec2::distanceSquared(start.corners[first].vertex, finish.corners[second].vertex), .start = first, .finish = second};
            if (candidate.distance < closest.distance) {
                closest = candidate;
            }

            if (concave != finish.corners[second].convex) {
                candidates.push_back(candidate);
            }
        }
    }

    if (candidates.empty()) {
        candidates.push_back(closest);
    }

    std::ranges::sort(candidates, {}, [](const Candidate& candidate) { return std::tuple(candidate.concave, candidate.distance, candidate.start, candidate.finish); });
    for (const Candidate& candidate : candidates) {
        const RoundedPolygon2D::Corner& from = start.corners[candidate.start];
        const RoundedPolygon2D::Corner& to = finish.corners[candidate.finish];
        insert({.start = getShare(startTrack, from), .finish = getShare(finishTrack, to), .startVertex = from.vertex, .finishVertex = to.vertex, .convex = from.convex || to.convex});
    }
}

// A match joins the others when it lies between its neighbors on both outlines, so no two of them cross and no corner matches twice.
void Morph2D::insert(const Match& match) {
    const auto place = std::ranges::lower_bound(matches, match.start, {}, &Match::start);
    if (!matches.empty()) {
        const Match& next = place == matches.end() ? matches.front() : *place;
        const Match& previous = place == matches.begin() ? matches.back() : *std::prev(place);
        const float finishSpan = getForward(previous.finish, match.finish);
        const float finishRest = getForward(match.finish, next.finish);
        const bool apart = std::min({getForward(previous.start, match.start), getForward(match.start, next.start), finishSpan, finishRest}) >= kLeastShare;
        const bool ordered = matches.size() == 1 || finishSpan < getForward(previous.finish, next.finish);
        if (!apart || !ordered) {
            return;
        }
    }

    matches.insert(place, match);
}

// The way between two matches of one outline stretches over the way between them on the other one, and a match alone spans the whole outline.
float Morph2D::translate(float way, float Match::* from, float Match::* to) const noexcept {
    float reached = 0.0F;
    float translated = 0.0F;
    for (std::size_t index = 0; index < matches.size(); ++index) {
        const Match& current = matches[index];
        const Match& next = matches[(index + 1) % matches.size()];
        const bool alone = matches.size() == 1;
        const float span = alone ? 1.0F : getForward(current.*from, next.*from);
        const float other = alone ? 1.0F : getForward(current.*to, next.*to);
        if (way <= reached + span || index + 1 == matches.size()) {
            return translated + (way - reached) / span * other;
        }

        reached += span;
        translated += other;
    }

    return translated;
}

void Morph2D::collectCuts() {
    const Match& first = matches.front();
    cuts.clear();
    cuts.push_back(0.0F);
    for (std::size_t end = kSamples - 1; end < startTrack.size(); end += kSamples) {
        cuts.push_back(getForward(first.start, startTrack[end]));
    }

    for (std::size_t end = kSamples - 1; end < finishTrack.size(); end += kSamples) {
        cuts.push_back(translate(getForward(first.finish, finishTrack[end]), &Match::finish, &Match::start));
    }

    std::ranges::sort(cuts);
    std::size_t kept = 1;
    for (std::size_t index = 1; index < cuts.size(); ++index) {
        if (cuts[index] - cuts[kept - 1] >= kLeastShare && 1.0F - cuts[index] >= kLeastShare) {
            cuts[kept++] = cuts[index];
        }
    }

    cuts.resize(kept);
    cuts.push_back(1.0F);
}

} // namespace haylen::math
