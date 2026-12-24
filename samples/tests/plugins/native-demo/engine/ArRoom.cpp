#include "ArRoom.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace native_demo_plugin {

// The walls hold every ray from the inside, along the axis that the ray leaves the room through first, while the sideboard stands in front of them.
ArRoom::Hit ArRoom::cast(HaylenVec3 origin, HaylenVec3 direction) noexcept {
    Hit wall{.distance = std::numeric_limits<float>::max(), .point = {}, .normal = {}, .surface = Surface::None};
    const std::array<float, 3> start{origin.x, origin.y, origin.z};
    const std::array<float, 3> toward{direction.x, direction.y, direction.z};
    const std::array<float, 3> low{kRoomMin.x, kRoomMin.y, kRoomMin.z};
    const std::array<float, 3> high{kRoomMax.x, kRoomMax.y, kRoomMax.z};
    const std::array<std::array<Surface, 2>, 3> surfaces{{{Surface::LeftWall, Surface::RightWall}, {Surface::Floor, Surface::Ceiling}, {Surface::BackWall, Surface::FrontWall}}};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (toward[axis] == 0.0F) {
            continue;
        }

        const bool rising = toward[axis] > 0.0F;
        const float distance = ((rising ? high[axis] : low[axis]) - start[axis]) / toward[axis];
        if (distance >= 0.0F && distance < wall.distance) {
            std::array<float, 3> normal{};
            normal[axis] = rising ? -1.0F : 1.0F;
            wall = {.distance = distance, .point = {}, .normal = {normal[0], normal[1], normal[2]}, .surface = surfaces[axis][rising ? 1 : 0]};
        }
    }

    const std::optional<Hit> table = castTable(origin, direction);
    Hit nearest = table && table->distance < wall.distance ? *table : wall;
    nearest.point = ArPose::add(origin, ArPose::scale(direction, nearest.distance));
    return nearest;
}

// The light of the window and the light that the room bounces from every side fall on the paint of each surface, which the sideboard shades where it stands in the way of the window and darkens where it meets the floor.
HaylenVec3 ArRoom::shade(const Hit& hit, const Light& light) noexcept {
    const HaylenVec3 color = paint(hit);
    const HaylenVec3 toLight = ArPose::scale(light.direction, -1.0F);
    float direct = std::max(ArPose::dot(hit.normal, toLight), 0.0F) * light.sun;
    if (direct > 0.0F && castTable(ArPose::add(hit.point, ArPose::scale(hit.normal, 0.002F)), toLight)) {
        direct = 0.0F;
    }

    const float lit = (0.62F * occlude(hit) + 0.5F * direct) * light.brightness;
    return {std::min(color.x * lit, 1.0F), std::min(color.y * lit, 1.0F), std::min(color.z * lit, 1.0F)};
}

std::array<ArRoom::Plane, 5> ArRoom::getPlanes() noexcept {
    const float middleX = (kRoomMin.x + kRoomMax.x) * 0.5F;
    const float middleY = (kRoomMin.y + kRoomMax.y) * 0.5F;
    const float middleZ = (kRoomMin.z + kRoomMax.z) * 0.5F;
    const float halfX = (kRoomMax.x - kRoomMin.x) * 0.5F;
    const float halfY = (kRoomMax.y - kRoomMin.y) * 0.5F;
    const float halfZ = (kRoomMax.z - kRoomMin.z) * 0.5F;
    const HaylenVec3 tableTop{(kTableMin.x + kTableMax.x) * 0.5F, kTableMax.y, (kTableMin.z + kTableMax.z) * 0.5F};
    const HaylenQuat flat{0.0F, 0.0F, 0.0F, 1.0F};
    return {{
        {Surface::Floor, ArPose({middleX, kRoomMin.y, middleZ}, flat), halfX, halfZ, "floor", true},
        {Surface::BackWall, ArPose({middleX, middleY, kRoomMin.z}, ArPose::alongNormal({0.0F, 0.0F, 1.0F})), halfX, halfY, "wall", false},
        {Surface::LeftWall, ArPose({kRoomMin.x, middleY, middleZ}, ArPose::alongNormal({1.0F, 0.0F, 0.0F})), halfY, halfZ, "wall", false},
        {Surface::RightWall, ArPose({kRoomMax.x, middleY, middleZ}, ArPose::alongNormal({-1.0F, 0.0F, 0.0F})), halfY, halfZ, "wall", false},
        {Surface::TableTop, ArPose(tableTop, flat), (kTableMax.x - kTableMin.x) * 0.5F, (kTableMax.z - kTableMin.z) * 0.5F, "table", true},
    }};
}

// The slabs of the box of the sideboard, which a ray from outside enters through the last slab it crosses into.
std::optional<ArRoom::Hit> ArRoom::castTable(HaylenVec3 origin, HaylenVec3 direction) noexcept {
    const std::array<float, 3> start{origin.x, origin.y, origin.z};
    const std::array<float, 3> toward{direction.x, direction.y, direction.z};
    const std::array<float, 3> low{kTableMin.x, kTableMin.y, kTableMin.z};
    const std::array<float, 3> high{kTableMax.x, kTableMax.y, kTableMax.z};
    float enter = 0.0F;
    float leave = std::numeric_limits<float>::max();
    std::size_t entered = 3;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (toward[axis] == 0.0F) {
            if (start[axis] < low[axis] || start[axis] > high[axis]) {
                return std::nullopt;
            }

            continue;
        }

        const float nearSide = ((toward[axis] > 0.0F ? low[axis] : high[axis]) - start[axis]) / toward[axis];
        const float farSide = ((toward[axis] > 0.0F ? high[axis] : low[axis]) - start[axis]) / toward[axis];
        if (nearSide > enter) {
            enter = nearSide;
            entered = axis;
        }

        leave = std::min(leave, farSide);
    }

    if (entered == 3 || enter > leave) {
        return std::nullopt;
    }

    std::array<float, 3> normal{};
    normal[entered] = toward[entered] > 0.0F ? -1.0F : 1.0F;
    const Surface surface = entered == 1 && normal[1] > 0.0F ? Surface::TableTop : Surface::TableSide;
    return Hit{.distance = enter, .point = {}, .normal = {normal[0], normal[1], normal[2]}, .surface = surface};
}

// The paint of each surface in sRGB: planks of oak of 16 centimeters with a tint of their own, a back wall of sage with a white skirting and a framed picture, walls and a ceiling of warm white and a sideboard of walnut.
HaylenVec3 ArRoom::paint(const Hit& hit) noexcept {
    const HaylenVec3& point = hit.point;
    switch (hit.surface) {
    case Surface::Floor: {
        const auto plank = static_cast<std::int32_t>(std::floor(point.x / 0.16F));
        const float grain = tint(plank) * (0.97F + 0.03F * std::sin(point.z * 9.0F + tint(plank + 31) * 20.0F));
        return {0.66F * grain, 0.49F * grain, 0.33F * grain};
    }
    case Surface::BackWall: {
        if (point.y < 0.1F) {
            return {0.93F, 0.92F, 0.89F};
        }

        const bool frame = point.x > -1.5F && point.x < -0.3F && point.y > 1.25F && point.y < 1.95F;
        const bool picture = point.x > -1.44F && point.x < -0.36F && point.y > 1.31F && point.y < 1.89F;
        if (picture) {
            const float hill = 1.45F + 0.12F * std::sin(point.x * 5.0F);
            return point.y < hill ? HaylenVec3{0.55F, 0.66F, 0.47F} : HaylenVec3{0.93F, 0.78F, 0.58F};
        }

        return frame ? HaylenVec3{0.24F, 0.2F, 0.18F} : HaylenVec3{0.69F, 0.76F, 0.69F};
    }
    case Surface::TableTop:
        return {0.47F, 0.32F, 0.21F};
    case Surface::TableSide:
        return point.y > kTableMax.y - 0.04F ? HaylenVec3{0.47F, 0.32F, 0.21F} : HaylenVec3{0.38F, 0.25F, 0.16F};
    case Surface::Ceiling:
        return {0.95F, 0.94F, 0.92F};
    default:
        return point.y < 0.1F ? HaylenVec3{0.93F, 0.92F, 0.89F} : HaylenVec3{0.9F, 0.86F, 0.8F};
    }
}

// The light that the room bounces fades where the floor meets the walls and the foot of the sideboard.
float ArRoom::occlude(const Hit& hit) noexcept {
    if (hit.surface != Surface::Floor) {
        return 1.0F;
    }

    const HaylenVec3& point = hit.point;
    const float wall = std::min({point.x - kRoomMin.x, kRoomMax.x - point.x, point.z - kRoomMin.z});
    const float acrossTable = std::max({kTableMin.x - point.x, point.x - kTableMax.x, 0.0F});
    const float alongTable = std::max({kTableMin.z - point.z, point.z - kTableMax.z, 0.0F});
    const float table = std::sqrt(acrossTable * acrossTable + alongTable * alongTable);
    return (1.0F - 0.25F * std::exp(-wall / 0.25F)) * (1.0F - 0.45F * std::exp(-table / 0.12F));
}

// A tint between 0.86 and 1.08 that each number keeps, from a hash of its bits.
float ArRoom::tint(std::int32_t index) noexcept {
    auto bits = static_cast<std::uint32_t>(index) * 0x9E3779B9U;
    bits ^= bits >> 16U;
    bits *= 0x85EBCA6BU;
    bits ^= bits >> 13U;
    return 0.86F + 0.22F * static_cast<float>(bits & 0xFFFFU) / 65535.0F;
}

} // namespace native_demo_plugin
