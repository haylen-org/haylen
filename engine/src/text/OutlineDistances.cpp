#include "text/OutlineDistances.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <ranges>

namespace haylen::text {

// The edges of each contour start with its last one, the order in which edges at the same distance win.
OutlineDistances::OutlineDistances(const msdfgen::Shape& outline, int spreadPixels) : spread(spreadPixels) {
    constexpr double kFar = std::numeric_limits<double>::max();
    const auto count = static_cast<std::size_t>(outline.edgeCount());
    edges.reserve(count);
    contours.reserve(outline.contours.size());
    for (const msdfgen::Contour& contour : outline.contours) {
        const std::size_t first = edges.size();
        for (std::size_t index = 0; index < contour.edges.size(); ++index) {
            const msdfgen::EdgeSegment* segment = index == 0 ? contour.edges.back() : contour.edges[index - 1];
            msdfgen::Shape::Bounds box{kFar, kFar, -kFar, -kFar};
            segment->bound(box.l, box.b, box.r, box.t);
            edges.push_back({.segment = segment, .box = {box.l - kSlack, box.b - kSlack, box.r + kSlack, box.t + kSlack}});
        }

        contours.push_back({.first = first, .last = edges.size(), .winding = contour.winding()});
        contours.back().crossing = count > kComparedEdges || mayCrossItself(contours.back());
    }

    every.resize(edges.size());
    std::iota(every.begin(), every.end(), std::size_t{0});
    overlaps = mayOverlap();
    if (!overlaps) {
        contours.assign(1, {.first = 0, .last = edges.size()});
    }
}

std::span<const std::size_t> OutlineDistances::getOwn(const Contour& contour) const {
    return std::span(every).subspan(contour.first, contour.last - contour.first);
}

// Contours that never cross either stand apart or lie one inside the other, which any point of the inner one tells.
bool OutlineDistances::mayOverlap() {
    for (std::size_t first = 0; first < contours.size(); ++first) {
        for (std::size_t second = first + 1; second < contours.size(); ++second) {
            Contour& a = contours[first];
            Contour& b = contours[second];
            if (a.winding == b.winding && (a.crossing || b.crossing || mayCross(a, b) || holds(a, b) || holds(b, a))) {
                return true;
            }
        }
    }

    return false;
}

bool OutlineDistances::holds(Contour& contour, const Contour& other) {
    measure(contour, edges[other.first].segment->point(0.0), getOwn(contour));
    return contour.winding > 0 ? contour.distance.distance >= 0.0 : contour.distance.distance <= 0.0;
}

bool OutlineDistances::mayCross(const Contour& contour, const Contour& other) const {
    for (std::size_t first = contour.first; first < contour.last; ++first) {
        for (std::size_t second = other.first; second < other.last; ++second) {
            if (mayCross(edges[first], edges[second])) {
                return true;
            }
        }
    }

    return false;
}

// Edges that follow each other meet at their shared end, and every other pair of edges stands apart in an outline that never crosses itself.
bool OutlineDistances::mayCrossItself(const Contour& contour) const {
    for (std::size_t first = contour.first; first < contour.last; ++first) {
        const std::size_t end = first == contour.first ? contour.last - 1 : contour.last;
        for (std::size_t second = first + 2; second < end; ++second) {
            if (mayCross(edges[first], edges[second])) {
                return true;
            }
        }
    }

    return false;
}

bool OutlineDistances::mayCross(const Edge& first, const Edge& second) {
    const msdfgen::Shape::Bounds& a = first.box;
    const msdfgen::Shape::Bounds& b = second.box;
    if (a.l >= b.r || b.l >= a.r || a.b >= b.t || b.b >= a.t) {
        return false;
    }

    return !isApart(*first.segment, *second.segment) && !isApart(*second.segment, *first.segment);
}

bool OutlineDistances::isApart(const msdfgen::EdgeSegment& first, const msdfgen::EdgeSegment& second) {
    const std::span ends(first.controlPoints(), static_cast<std::size_t>(first.type()) + 1);
    const std::span others(second.controlPoints(), static_cast<std::size_t>(second.type()) + 1);
    const msdfgen::Vector2 normal = (ends.back() - ends.front()).getOrthogonal();
    const auto across = [&normal](const msdfgen::Point2& point) { return msdfgen::dotProduct(point, normal); };
    const auto [low, high] = std::ranges::minmax(ends | std::views::transform(across));
    const auto [otherLow, otherHigh] = std::ranges::minmax(others | std::views::transform(across));
    return otherLow > high || otherHigh < low;
}

double OutlineDistances::getSquaredDistance(const msdfgen::Shape::Bounds& box, const msdfgen::Point2& point) noexcept {
    const double acrossX = std::max({box.l - point.x, 0.0, point.x - box.r});
    const double acrossY = std::max({box.b - point.y, 0.0, point.y - box.t});
    return (acrossX * acrossX) + (acrossY * acrossY);
}

// The edge that won last measures first, so its distance rules out most of the others by their boxes. The edge that comes first wins where two measure the same.
void OutlineDistances::measure(Contour& contour, const msdfgen::Point2& point, std::span<const std::size_t> near) {
    double parameter = 0.0;
    double limit = std::numeric_limits<double>::max();
    const std::size_t expected = contour.nearest;
    contour.distance = {};
    if (expected != kNone) {
        contour.distance = edges[expected].segment->signedDistance(point, parameter);
        limit = contour.distance.distance * contour.distance.distance;
    }

    for (const std::size_t index : near) {
        if (index == expected || getSquaredDistance(edges[index].box, point) > limit) {
            continue;
        }

        const msdfgen::SignedDistance distance = edges[index].segment->signedDistance(point, parameter);
        const bool tied = std::fabs(distance.distance) == std::fabs(contour.distance.distance) && distance.dot == contour.distance.dot;
        if (distance < contour.distance || (tied && index < contour.nearest)) {
            contour.distance = distance;
            contour.nearest = index;
            limit = distance.distance * distance.distance;
        }
    }
}

// A pixel lies at most the reach from the middle of its tile, so its nearest edge lies at most twice the reach farther from the middle than the nearest edge of the middle.
bool OutlineDistances::enterTile(const msdfgen::Point2& middle, double reach) {
    candidates.clear();
    bool inside = false;
    bool insideHole = false;
    bool near = false;
    for (Contour& contour : contours) {
        measure(contour, middle, getOwn(contour));
        const double distance = contour.distance.distance;
        contour.distant = !contour.crossing && std::fabs(distance) - reach > spread;
        near = near || !contour.distant;
        if (std::fabs(distance) + reach > spread) {
            inside = inside || (contour.winding > 0 && distance >= -reach);
            insideHole = insideHole || (contour.winding < 0 && distance <= reach);
        }
    }

    if (!near) {
        return false;
    }

    // How far a contour lies past the spread matters only between a contour that holds a pixel and a hole that holds it too.
    const bool ordered = inside && insideHole;
    for (Contour& contour : contours) {
        contour.distant = contour.distant && !ordered;
        contour.firstNear = candidates.size();
        if (!contour.distant) {
            const double farthest = std::fabs(contour.distance.distance) + (2.0 * reach) + kSlack;
            for (std::size_t index = contour.first; index < contour.last; ++index) {
                if (getSquaredDistance(edges[index].box, middle) <= farthest * farthest) {
                    candidates.push_back(index);
                }
            }
        }

        contour.lastNear = candidates.size();
    }

    return true;
}

// The distance of a pixel where contours overlap is the one to the edge of their union. A contour that winds forward fills its inside and one that winds backward is a hole, and a distance is positive on the filled side of its contour.
double OutlineDistances::combine() const {
    msdfgen::SignedDistance nearest;
    msdfgen::SignedDistance inner;
    msdfgen::SignedDistance outer;
    for (const Contour& contour : contours) {
        const msdfgen::SignedDistance& distance = contour.distance;
        nearest = distance < nearest ? distance : nearest;
        if (contour.winding > 0 && distance.distance >= 0.0 && distance < inner) {
            inner = distance;
        }
        if (contour.winding < 0 && distance.distance <= 0.0 && distance < outer) {
            outer = distance;
        }
    }

    int winding = 0;
    double combined = 0.0;
    if (inner.distance >= 0.0 && std::fabs(inner.distance) <= std::fabs(outer.distance)) {
        winding = 1;
        combined = inner.distance;
        for (const Contour& contour : contours) {
            const double distance = contour.distance.distance;
            if (contour.winding > 0 && std::fabs(distance) < std::fabs(outer.distance) && distance > combined) {
                combined = distance;
            }
        }
    } else if (outer.distance <= 0.0 && std::fabs(outer.distance) < std::fabs(inner.distance)) {
        winding = -1;
        combined = outer.distance;
        for (const Contour& contour : contours) {
            const double distance = contour.distance.distance;
            if (contour.winding < 0 && std::fabs(distance) < std::fabs(inner.distance) && distance < combined) {
                combined = distance;
            }
        }
    } else {
        return nearest.distance;
    }

    for (const Contour& contour : contours) {
        const double distance = contour.distance.distance;
        if (contour.winding != winding && distance * combined >= 0.0 && std::fabs(distance) < std::fabs(combined)) {
            combined = distance;
        }
    }

    return combined;
}

double OutlineDistances::measure(const msdfgen::Point2& point) {
    for (Contour& contour : contours) {
        measure(contour, point, getOwn(contour));
    }

    return overlaps ? combine() : contours.front().distance.distance;
}

void OutlineDistances::write(std::span<float> samples, int width, int height, int offsetX, int offsetY) {
    const double share = 1.0 / (spread * 2.0);
    for (int top = 0; top < height; top += kTile) {
        const int bottom = std::min(top + kTile, height);
        for (int left = 0; left < width; left += kTile) {
            const int right = std::min(left + kTile, width);
            const msdfgen::Point2 middle(offsetX + ((left + right) * 0.5), offsetY + ((top + bottom) * 0.5));
            const bool near = enterTile(middle, std::hypot(right - left - 1, bottom - top - 1) * 0.5);
            for (int y = top; y < bottom; ++y) {
                for (int x = left; x < right; ++x) {
                    float& sample = samples[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(x)];
                    if (!near) {
                        sample = 0.0F;
                        continue;
                    }

                    const msdfgen::Point2 point(x + 0.5 + offsetX, y + 0.5 + offsetY);
                    for (Contour& contour : contours) {
                        if (!contour.distant) {
                            const std::span<const std::size_t> own = std::span(candidates).subspan(contour.firstNear, contour.lastNear - contour.firstNear);
                            measure(contour, point, own);
                        }
                    }

                    sample = static_cast<float>(share * ((overlaps ? combine() : contours.front().distance.distance) + spread));
                }
            }
        }
    }

    correctSides(samples, width, height, offsetX, offsetY);
}

void OutlineDistances::correctSides(std::span<float> samples, int width, int height, int offsetX, int offsetY) const {
    msdfgen::Scanline line;
    for (int y = 0; y < height; ++y) {
        const double row = y + 0.5 + offsetY;
        std::vector<msdfgen::Scanline::Intersection> crossings;
        for (const Edge& edge : edges) {
            if (row < edge.box.b || row > edge.box.t) {
                continue;
            }

            std::array<double, 3> places{};
            std::array<int, 3> directions{};
            const auto count = static_cast<std::size_t>(edge.segment->scanlineIntersections(places.data(), directions.data(), row));
            for (std::size_t index = 0; index < count; ++index) {
                crossings.push_back({places[index], directions[index]});
            }
        }

        line.setIntersections(std::move(crossings));
        for (int x = 0; x < width; ++x) {
            float& sample = samples[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(x)];
            if ((sample > 0.5F) != line.filled(x + 0.5 + offsetX, msdfgen::FILL_NONZERO)) {
                sample = 1.0F - sample;
            }
        }
    }
}

} // namespace haylen::text
