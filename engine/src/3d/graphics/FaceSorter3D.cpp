#include "3d/graphics/FaceSorter3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

#include "haylen/3d/graphics/SvgExport3D.hpp"

namespace haylen::graphics3d {

std::vector<ViewFace3D> FaceSorter3D::sort(std::vector<ViewFace3D> faces) const {
    const float tolerance = getTolerance(faces);
    std::size_t count = faces.size();
    std::vector<ViewFace3D> ordered;
    ordered.reserve(count);
    std::vector<Part> waiting;
    waiting.push_back({.faces = std::move(faces)});
    while (!waiting.empty()) {
        Part part = std::move(waiting.back());
        waiting.pop_back();
        if (part.sorted || part.faces.size() < 2) {
            std::ranges::move(part.faces, std::back_inserter(ordered));
            continue;
        }

        const std::optional<math::Plane3D> middle = part.faces.size() > kFewFaces ? findMiddle(part.faces) : std::nullopt;
        const math::Plane3D plane = middle ? *middle : choosePlane(part.faces, tolerance);
        std::array<std::vector<ViewFace3D>, 3> sides;
        auto& [on, front, back] = sides;
        for (ViewFace3D& face : part.faces) {
            switch (face.getSide(plane, tolerance)) {
            case ViewFace3D::Side::On:
                on.push_back(std::move(face));
                break;
            case ViewFace3D::Side::Front:
                front.push_back(std::move(face));
                break;
            case ViewFace3D::Side::Back:
                back.push_back(std::move(face));
                break;
            case ViewFace3D::Side::Across:
                face.split(plane, tolerance, front.emplace_back(), back.emplace_back());
                SvgExport3D::checkFaces(++count);
                break;
            }
        }

        // A face too thin for the plane of its own corners to hold them parts nothing, so the faces left with it keep their order.
        if (on.empty() && (front.empty() || back.empty())) {
            waiting.push_back({.faces = std::move(front.empty() ? back : front), .sorted = true});
            continue;
        }

        // The last part to wait goes on first, so the side of the plane that the camera does not see leads.
        const bool ahead = seesFront(plane);
        waiting.push_back({.faces = std::move(ahead ? front : back)});
        waiting.push_back({.faces = std::move(on), .sorted = true});
        waiting.push_back({.faces = std::move(ahead ? back : front)});
    }

    return ordered;
}

float FaceSorter3D::getTolerance(const std::vector<ViewFace3D>& faces) noexcept {
    float farthest = 0.0F;
    for (const ViewFace3D& face : faces) {
        for (const ViewFace3D::Corner& corner : face.corners) {
            farthest = std::max({farthest, std::abs(corner.point.x), std::abs(corner.point.y), std::abs(corner.point.z)});
        }
    }

    return farthest * kThickness;
}

std::optional<math::Plane3D> FaceSorter3D::findMiddle(const std::vector<ViewFace3D>& faces) {
    constexpr float kFar = std::numeric_limits<float>::max();
    math::Vec3 lowest{kFar, kFar, kFar};
    math::Vec3 highest = -lowest;
    for (const ViewFace3D& face : faces) {
        lowest = math::Vec3::min(lowest, face.corners.front().point);
        highest = math::Vec3::max(highest, face.corners.front().point);
    }

    const math::Vec3 size = highest - lowest;
    const float longest = std::max({size.x, size.y, size.z});
    const math::Vec3 axis = size.x == longest ? math::Vec3::right() : size.y == longest ? math::Vec3::up() : math::Vec3{0.0F, 0.0F, 1.0F};
    std::vector<float> places;
    places.reserve(faces.size());
    for (const ViewFace3D& face : faces) {
        places.push_back(math::Vec3::dot(axis, face.corners.front().point));
    }

    const auto half = places.begin() + static_cast<std::ptrdiff_t>(places.size() / 2);
    std::ranges::nth_element(places, half);
    const math::Plane3D plane{.normal = axis, .distance = *half};

    // A plane that leaves every face on one side parts nothing.
    std::size_t front = 0;
    std::size_t back = 0;
    for (const ViewFace3D& face : faces) {
        const ViewFace3D::Side side = face.getSide(plane, 0.0F);
        front += side == ViewFace3D::Side::Front || side == ViewFace3D::Side::Across ? 1U : 0U;
        back += side == ViewFace3D::Side::Back || side == ViewFace3D::Side::Across ? 1U : 0U;
    }

    const std::size_t most = faces.size() - faces.size() / 8;
    return front <= most && back <= most ? std::optional(plane) : std::nullopt;
}

math::Plane3D FaceSorter3D::choosePlane(const std::vector<ViewFace3D>& faces, float tolerance) noexcept {
    std::size_t best = 0;
    std::size_t lowest = std::numeric_limits<std::size_t>::max();
    const std::size_t count = std::min(kCandidates, faces.size());
    for (std::size_t candidate = 0; candidate < count; ++candidate) {
        const std::size_t place = candidate * faces.size() / count;
        std::size_t front = 0;
        std::size_t back = 0;
        std::size_t across = 0;
        for (const ViewFace3D& face : faces) {
            const ViewFace3D::Side side = face.getSide(faces[place].plane, tolerance);
            front += side == ViewFace3D::Side::Front ? 1U : 0U;
            back += side == ViewFace3D::Side::Back ? 1U : 0U;
            across += side == ViewFace3D::Side::Across ? 1U : 0U;
        }

        const std::size_t cost = across * 8 + (front > back ? front - back : back - front);
        if (cost < lowest) {
            lowest = cost;
            best = place;
        }
    }

    return faces[best].plane;
}

bool FaceSorter3D::seesFront(const math::Plane3D& plane) const noexcept {
    return flat ? plane.normal.z > 0.0F : plane.distance < 0.0F;
}

} // namespace haylen::graphics3d
