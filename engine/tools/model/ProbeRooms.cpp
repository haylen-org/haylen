#include "model/ProbeRooms.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

#include "3d/gltf/NodeNames3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "model/LightSampling.hpp"
#include "model/LightTracer.hpp"
#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

std::vector<ProbeRooms::Room> ProbeRooms::find(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const BakeScene& scene, std::span<const std::string> names) {
    if (names.empty()) {
        const math::Box3D& box = scene.getSurfaces().getBox();
        Frame frame{.low = {box.min.x, box.min.y, box.min.z}, .high = {box.max.x, box.max.y, box.max.z}};
        grow(frame);
        return {makeRoom("", frame, findEye(scene, frame))};
    }

    std::vector<Room> rooms;
    for (const std::string& name : names) {
        Frame frame = frameNode(document, model, still, name);
        const std::array<float, 3> eye = findEye(scene, frame);
        fit(scene, frame, eye);
        rooms.push_back(makeRoom(name, frame, eye));
        rooms.back().blendDistance = kRoomBlend;
    }

    return rooms;
}

ProbeRooms::Frame ProbeRooms::frameNode(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const std::string& name) {
    const std::size_t node = gltf::NodeNames3D::find(document.nodes, name, document.file);
    if (!still.isStill(node)) {
        throw std::invalid_argument(std::format("The room \"{}\" of the glTF file \"{}\" moves while the app runs or stands outside the scene of the file, so no light bakes in it. Name a node that stands still in \"--room\".", name, document.file));
    }

    math::Quat rotation;
    try {
        rotation = math::Transform3D::fromMatrix(still.getMatrix(node)).rotation;
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument(std::format("The room \"{}\" of the glTF file \"{}\" is scaled to nothing along an axis, so no box stands around it. Give it a scale above 0 along every axis.", name, document.file));
    }

    std::optional<Frame> frame;
    collect(model, still, node, math::Mat4::compose({}, rotation.getInverse(), {1.0F, 1.0F, 1.0F}), frame);
    if (!frame) {
        throw std::invalid_argument(std::format("The room \"{}\" of the glTF file \"{}\" holds no mesh that stands still. Name the node that holds the walls of the room in \"--room\".", name, document.file));
    }

    frame->rotation = rotation;
    grow(*frame);
    return *frame;
}

void ProbeRooms::collect(const graphics3d::ModelData3D& model, const StillNodes& still, std::size_t node, const math::Mat4& toFrame, std::optional<Frame>& frame) {
    const graphics3d::ModelData3D::Node& source = model.nodes[node];
    if (!still.isStill(node)) {
        return;
    }

    if (source.mesh) {
        const math::Mat4 matrix = toFrame * still.getMatrix(node);
        const std::vector<math::Mat4> copies = source.copies.empty() ? std::vector{math::Mat4::identity()} : source.copies;
        for (const math::Mat4& copy : copies) {
            const math::Mat4 place = matrix * copy;
            for (const math::Vec3& position : model.meshes[*source.mesh].data.positions) {
                const math::Vec3 point = place.apply(position);
                const std::array<float, 3> values{point.x, point.y, point.z};
                if (!frame) {
                    frame = Frame{.low = values, .high = values};
                }

                for (std::size_t axis = 0; axis < values.size(); ++axis) {
                    frame->low[axis] = std::min(frame->low[axis], values[axis]);
                    frame->high[axis] = std::max(frame->high[axis], values[axis]);
                }
            }
        }
    }

    for (const std::size_t child : source.children) {
        collect(model, still, child, toFrame, frame);
    }
}

// A floor without a ceiling grows along the axis of the box that runs most nearly up.
void ProbeRooms::grow(Frame& frame) noexcept {
    const math::Vec3 up = frame.rotation.getInverse().rotate(math::Vec3::up());
    const std::array<float, 3> rises{up.x, up.y, up.z};
    std::size_t upright = 0;
    for (std::size_t axis = 1; axis < rises.size(); ++axis) {
        upright = std::abs(rises[axis]) > std::abs(rises[upright]) ? axis : upright;
    }

    for (std::size_t axis = 0; axis < rises.size(); ++axis) {
        const float lacks = kLeastSize - (frame.high[axis] - frame.low[axis]);
        if (axis != upright && lacks > 0.0F) {
            frame.low[axis] -= lacks * 0.5F;
            frame.high[axis] += lacks * 0.5F;
        }
    }

    if (rises[upright] > 0.0F) {
        frame.high[upright] = std::max(frame.high[upright], frame.low[upright] + kLeastHeight);
    } else {
        frame.low[upright] = std::min(frame.low[upright], frame.high[upright] - kLeastHeight);
    }
}

// Each ray that meets something on its way to a side of the box tells how far the wall in front of that side stands. A ray through a window tells nothing about the wall around it, and a side that most rays reach is open and stays where it is.
void ProbeRooms::fit(const BakeScene& scene, Frame& frame, const std::array<float, 3>& eye) {
    std::array<std::vector<float>, 6> distances;
    std::array<std::size_t, 6> rays{};
    const math::Vec3 origin = frame.rotation.rotate(toVector(eye));
    for (std::uint32_t ray = 0; ray < kWallRays; ++ray) {
        const math::Vec3 way = LightSampling::spread(SampleSequence(0, ray).next());
        const std::array<float, 3> steps{way.x, way.y, way.z};
        std::size_t face = 0;
        float leaves = std::numeric_limits<float>::max();
        for (std::size_t axis = 0; axis < steps.size(); ++axis) {
            const float reach = steps[axis] > 0.0F ? frame.high[axis] - eye[axis] : eye[axis] - frame.low[axis];
            const float step = std::abs(steps[axis]);
            if (step > 0.0F && reach / step < leaves) {
                leaves = reach / step;
                face = axis * 2 + (steps[axis] > 0.0F ? 0 : 1);
            }
        }

        math::Vec3 tint{1.0F, 1.0F, 1.0F};
        const std::optional<BakeScene::Hit> hit = scene.trace({.origin = origin, .direction = frame.rotation.rotate(way)}, ray, tint);
        ++rays[face];
        if (hit && hit->distance < leaves * kSideShare) {
            distances[face].push_back(hit->distance * std::abs(steps[face / 2]));
        }
    }

    for (std::size_t face = 0; face < distances.size(); ++face) {
        std::vector<float>& found = distances[face];
        if (found.size() * 2 <= rays[face]) {
            continue;
        }

        const auto wall = found.begin() + static_cast<std::ptrdiff_t>(found.size() * kWallShare / 100);
        std::ranges::nth_element(found, wall);
        const float distance = std::max(*wall, kLeastSize * 0.5F);
        const std::size_t axis = face / 2;
        if (face % 2 == 0) {
            frame.high[axis] = eye[axis] + distance;
        } else {
            frame.low[axis] = eye[axis] - distance;
        }
    }
}

// The clear place nearest the middle of the box wins, and where none is clear, the one that has the most room.
std::array<float, 3> ProbeRooms::findEye(const BakeScene& scene, const Frame& frame) {
    struct Place {
        std::array<float, 3> place{};
        int steps = 0;
    };

    std::vector<Place> places;
    float shortest = std::numeric_limits<float>::max();
    for (std::size_t axis = 0; axis < 3; ++axis) {
        shortest = std::min(shortest, frame.high[axis] - frame.low[axis]);
    }

    for (int index = 0; index < kPlaces * kPlaces * kPlaces; ++index) {
        const std::array<int, 3> cell{index % kPlaces, index / kPlaces % kPlaces, index / (kPlaces * kPlaces)};
        Place& place = places.emplace_back();
        for (std::size_t axis = 0; axis < cell.size(); ++axis) {
            const float share = static_cast<float>(cell[axis] + 1) / static_cast<float>(kPlaces + 1);
            place.place[axis] = frame.low[axis] + (frame.high[axis] - frame.low[axis]) * share;
            place.steps += (cell[axis] - kPlaces / 2) * (cell[axis] - kPlaces / 2);
        }
    }

    std::ranges::stable_sort(places, {}, &Place::steps);
    const float clear = std::min(kClearDistance, shortest * kClearShare);
    float widest = -1.0F;
    std::array<float, 3> best{};
    for (const Place& place : places) {
        const float clearance = getClearance(scene, frame.rotation.rotate(toVector(place.place)));
        if (clearance >= clear) {
            return place.place;
        }

        if (clearance > widest) {
            widest = clearance;
            best = place.place;
        }
    }

    return best;
}

float ProbeRooms::getClearance(const BakeScene& scene, math::Vec3 place) {
    float nearest = std::numeric_limits<float>::max();
    std::uint32_t inside = 0;
    for (std::uint32_t ray = 0; ray < kEyeRays; ++ray) {
        math::Vec3 tint{1.0F, 1.0F, 1.0F};
        const std::optional<BakeScene::Hit> hit = scene.trace({.origin = place, .direction = LightSampling::spread(SampleSequence(0, ray).next())}, ray, tint);
        if (hit) {
            nearest = std::min(nearest, hit->distance);
            inside += scene.isInside(*hit) ? 1U : 0U;
        }
    }

    return static_cast<float>(inside) >= LightTracer::kInside * static_cast<float>(kEyeRays) ? 0.0F : nearest;
}

ProbeRooms::Room ProbeRooms::makeRoom(const std::string& name, const Frame& frame, const std::array<float, 3>& eye) noexcept {
    const math::Vec3 low = toVector(frame.low);
    const math::Vec3 high = toVector(frame.high);
    const math::Vec3 middle = (low + high) * 0.5F;
    return {.name = name, .center = frame.rotation.rotate(middle), .rotation = frame.rotation, .size = high - low, .eye = toVector(eye) - middle};
}

} // namespace haylen::tools::model
