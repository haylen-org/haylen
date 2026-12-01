#include "3d/graphics/ShadowPlanner3D.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "haylen/math/Math.hpp"
#include "haylen/math/Sphere.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

ShadowPlanner3D::ShadowPlanner3D(const DepthConvention3D& convention, bool topLeft, int maxImageSize) noexcept : depth(convention), originTopLeft(topLeft) {
    // A device whose images stay below the full atlas takes an atlas of half the size, with tiles of half the size.
    if (maxImageSize < atlasWidth) {
        atlasWidth /= 2;
        atlasHeight /= 2;
        cascadeSize /= 2;
        spotSize /= 2;
    }
}

std::uint32_t ShadowPlanner3D::getCasterBits(const Mesh3D& mesh, const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    std::uint32_t bits = options.doubleSided ? kDoubleSidedBit : 0U;
    if (options.alphaMode == Material3D::AlphaMode::Mask) {
        bits |= kMaskBit;
        if (options.baseColorTexture.isValid() && mesh.has(MeshData3D::Semantic::Uv0)) {
            bits |= kTextureBit;
        }

        if (mesh.has(MeshData3D::Semantic::Color)) {
            bits |= kColorBit;
        }
    }

    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::UInt32 ? 1U : 0U;
    return bits | (layout << 4U) | (attributes << 5U) | (wide << 11U);
}

bool ShadowPlanner3D::casts(const Material3D& material) noexcept {
    return material.getOptions().alphaMode != Material3D::AlphaMode::Blend;
}

void ShadowPlanner3D::begin(Plan& plan, const Camera3D& camera) const noexcept {
    const math::Vec3 forward = camera.getForward();
    plan.tileCount = 0;
    plan.spotCount = 0;
    plan.sun = false;
    plan.block.forward = {forward.x, forward.y, forward.z, 0.0F};
    plan.block.atlasTexel = {1.0F / static_cast<float>(atlasWidth), 1.0F / static_cast<float>(atlasHeight), 0.0F, 0.0F};
}

// The cascades split the view from its near plane to the shadow distance, or to its far plane when that comes first, and a view whose near plane lies past the shadow distance takes no cascade. Each cascade is covered by the sphere around its part of the view, whose size stays the same as the camera turns, and whose center moves by whole texels, so the edges of the shadows hold still. Its depth reaches back to the nearest caster in front of it, so what lies between the light and the view still casts.
float ShadowPlanner3D::addSun(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& inverseViewProjection, const RenderWorld3D::LightOptions& light) const {
    const float nearDistance = camera.nearPlane;
    const float farDistance = std::min(camera.farPlane, light.shadowDistance);
    if (plan.sun || farDistance <= nearDistance) {
        return 0.0F;
    }

    const auto cascades = static_cast<std::size_t>(light.shadowCascades);
    const std::size_t first = plan.tileCount;
    const math::Vec3 eye = camera.position;
    const math::Vec3 forward = camera.getForward();
    const math::Mat4 lightView = lookFrom({}, light.direction);
    const auto [nearDepth, farDepth] = math::Mat4::getDepthEnds(depth.depthRange, depth.reversedDepth);
    const float middleDepth = (nearDepth + farDepth) * 0.5F;

    // The edges of the view run from its corners on the near plane through its corners at a deeper depth, which stays finite for a view without a far plane.
    std::array<math::Vec3, 4> starts{};
    std::array<math::Vec3, 4> ways{};
    const std::array<std::array<float, 2>, 4> corners{{{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}}};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        starts[corner] = unproject(inverseViewProjection, corners[corner][0], corners[corner][1], nearDepth);
        ways[corner] = unproject(inverseViewProjection, corners[corner][0], corners[corner][1], middleDepth) - starts[corner];
    }

    float start = nearDistance;
    for (std::size_t cascade = 0; cascade < cascades; ++cascade) {
        const float share = static_cast<float>(cascade + 1) / static_cast<float>(cascades);
        const float growing = nearDistance * std::pow(farDistance / nearDistance, share);
        const float even = nearDistance + (farDistance - nearDistance) * share;
        const float end = kSplitLambda * growing + (1.0F - kSplitLambda) * even;

        // The eight corners of this part of the view, and the sphere around them.
        std::array<math::Vec3, 8> points{};
        math::Vec3 center{};
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const math::Vec3 way = ways[corner];
            const float along = math::Vec3::dot(way, forward);
            const float offset = math::Vec3::dot(starts[corner] - eye, forward);
            points[corner] = starts[corner] + way * ((start - offset) / along);
            points[corner + 4] = starts[corner] + way * ((end - offset) / along);
            center += points[corner] + points[corner + 4];
        }

        center = center / 8.0F;
        float radius = 0.0F;
        for (const math::Vec3 point : points) {
            radius = std::max(radius, math::Vec3::distance(point, center));
        }

        // The center moves in the plane of the light by whole texels of the cascade.
        const float texel = radius * 2.0F / static_cast<float>(cascadeSize);
        math::Vec3 placed = lightView.apply(center);
        placed.x = std::floor(placed.x / texel) * texel;
        placed.y = std::floor(placed.y / texel) * texel;

        // The nearest point of a caster before the cascade, in the space of the light, whose z grows toward the light.
        float nearest = placed.z + radius;
        const RenderWorld3D::Instances instances = world.getInstances();
        for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
            if (instances.visible[place] == 0 || instances.castsShadows[place] == 0) {
                continue;
            }

            const math::Sphere& bounds = instances.bounds[place];
            const math::Vec3 local = lightView.apply(bounds.center);
            const float reach = radius + bounds.radius;
            if (std::abs(local.x - placed.x) < reach && std::abs(local.y - placed.y) < reach && local.z - bounds.radius < placed.z + radius) {
                nearest = std::max(nearest, local.z + bounds.radius);
            }
        }

        const math::Mat4 projection = math::Mat4::orthographic({.left = placed.x - radius, .right = placed.x + radius, .bottom = placed.y - radius, .top = placed.y + radius, .nearPlane = -nearest, .farPlane = radius - placed.z, .depthRange = depth.depthRange, .reversedDepth = depth.reversedDepth});
        const std::size_t index = first + cascade;
        finishTile(plan, index, projection * lightView, getCascadePixels(cascade), {texel, 0.0F, light.shadowBias, light.shadowNormalBias});
        collectCasters(plan.tiles[index], world, math::Frustum::fromMatrix(plan.tiles[index].viewProjection, depth.depthRange));
        plan.block.splits[cascade] = end;
        start = end;
    }

    plan.tileCount = first + cascades;
    plan.sun = true;
    plan.block.forward[3] = static_cast<float>(cascades);
    plan.block.fade = {farDistance, 1.0F / (farDistance * kDistanceFade), 1.0F / kCascadeBlend, 0.0F};
    return static_cast<float>(first + 1);
}

// A spot light sees its cone through a perspective as wide as its cone.
float ShadowPlanner3D::addSpot(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light) const {
    if (plan.spotCount == kMaxSpots) {
        return 0.0F;
    }

    const std::size_t first = plan.tileCount;
    addPerspectiveTile(plan, world, light, light.direction, light.outerConeAngle * 2.0F);
    return static_cast<float>(first + 1);
}

// A point light sees all around it through the six faces of a cube, each a perspective of a right angle.
float ShadowPlanner3D::addPoint(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light) const {
    if (plan.spotCount + kCubeFaces.size() > kMaxSpots) {
        return 0.0F;
    }

    const std::size_t first = plan.tileCount;
    for (const math::Vec3 face : kCubeFaces) {
        addPerspectiveTile(plan, world, light, face, math::Math::kHalfPi);
    }

    return static_cast<float>(first + 1);
}

// The tile looks from the light along the direction through a square perspective of the field of view, from a near plane at a small share of the range of the light to its range.
void ShadowPlanner3D::addPerspectiveTile(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light, math::Vec3 direction, float fieldOfView) const {
    const std::size_t index = plan.tileCount;
    const math::Mat4 lightView = lookFrom(light.position, direction);
    const math::Mat4 projection = math::Mat4::perspective({.fieldOfView = fieldOfView, .aspect = 1.0F, .nearPlane = light.range * kSpotNear, .farPlane = light.range, .depthRange = depth.depthRange, .reversedDepth = depth.reversedDepth});
    const float texel = 2.0F * std::tan(fieldOfView * 0.5F) / static_cast<float>(spotSize);
    finishTile(plan, index, projection * lightView, getSpotPixels(plan.spotCount), {texel, 1.0F, light.shadowBias, light.shadowNormalBias});
    collectCasters(plan.tiles[index], world, math::Frustum::fromMatrix(plan.tiles[index].viewProjection, depth.depthRange));
    ++plan.spotCount;
    plan.tileCount = index + 1;
}

// The view of a light looks along its direction, with an up that stays clear of it.
math::Mat4 ShadowPlanner3D::lookFrom(math::Vec3 eye, math::Vec3 direction) {
    const math::Vec3 up = std::abs(direction.y) > 0.99F ? math::Vec3::forward() : math::Vec3::up();
    return math::Mat4::lookAt(eye, eye + direction, up);
}

math::Vec3 ShadowPlanner3D::unproject(const math::Mat4& inverseViewProjection, float x, float y, float depthValue) noexcept {
    const math::Vec4 point = inverseViewProjection * math::Vec4{x, y, depthValue, 1.0F};
    return point.getXyz() / point.w;
}

// Casters sort by their pipeline, then by material and mesh, so the tile changes state as seldom as it can.
std::uint64_t ShadowPlanner3D::makeKey(std::uint32_t bits, const Mesh3D& mesh, const Material3D& material) noexcept {
    return (static_cast<std::uint64_t>(bits & 0xFFFU) << 52U) | (static_cast<std::uint64_t>(material.getId() & 0xFFFFFU) << 32U) | (static_cast<std::uint64_t>(mesh.getId() & 0xFFFFU) << 16U);
}

math::Rect ShadowPlanner3D::getCascadePixels(std::size_t cascade) const noexcept {
    const auto size = static_cast<float>(cascadeSize);
    return {static_cast<float>(cascade % 2) * size, static_cast<float>(cascade / 2) * size, size, size};
}

math::Rect ShadowPlanner3D::getSpotPixels(std::size_t spot) const noexcept {
    const auto size = static_cast<float>(spotSize);
    const auto half = static_cast<float>(atlasWidth / 2);
    return {half + static_cast<float>(spot % 4) * size, static_cast<float>(spot / 4) * size, size, size};
}

// Takes clip space to the texture coordinates of the pixels of the tile, whose rows run from the top of the atlas on most devices and from its bottom on OpenGL, and to a depth from 0 to 1.
math::Mat4 ShadowPlanner3D::makeLookup(const math::Mat4& viewProjection, const math::Rect& pixels) const noexcept {
    const auto width = static_cast<float>(atlasWidth);
    const auto height = static_cast<float>(atlasHeight);
    const float scaleX = pixels.width * 0.5F / width;
    const float offsetX = (pixels.x + pixels.width * 0.5F) / width;
    const float topY = (pixels.y + pixels.height * 0.5F) / height;
    const float scaleY = originTopLeft ? -pixels.height * 0.5F / height : pixels.height * 0.5F / height;
    const float offsetY = originTopLeft ? topY : 1.0F - topY;
    const bool half = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float scaleZ = half ? 0.5F : 1.0F;
    const float offsetZ = half ? 0.5F : 0.0F;
    const math::Mat4 bias = math::Mat4::fromColumns({scaleX, 0.0F, 0.0F, 0.0F}, {0.0F, scaleY, 0.0F, 0.0F}, {0.0F, 0.0F, scaleZ, 0.0F}, {offsetX, offsetY, offsetZ, 1.0F});
    return bias * viewProjection;
}

std::array<float, 4> ShadowPlanner3D::makeRect(const math::Rect& pixels) const noexcept {
    const auto width = static_cast<float>(atlasWidth);
    const auto height = static_cast<float>(atlasHeight);
    const float left = (pixels.x + kRectMargin) / width;
    const float right = (pixels.x + pixels.width - kRectMargin) / width;
    const float top = (pixels.y + kRectMargin) / height;
    const float bottom = (pixels.y + pixels.height - kRectMargin) / height;
    if (originTopLeft) {
        return {left, top, right, bottom};
    }

    return {left, 1.0F - bottom, right, 1.0F - top};
}

void ShadowPlanner3D::finishTile(Plan& plan, std::size_t index, const math::Mat4& viewProjection, const math::Rect& pixels, const std::array<float, 4>& info) const {
    Tile& tile = plan.tiles[index];
    tile.viewProjection = viewProjection;
    tile.pixels = pixels;
    plan.block.matrices[index] = makeLookup(viewProjection, pixels).values;
    plan.block.tiles[index] = info;
    plan.block.rects[index] = makeRect(pixels);
}

void ShadowPlanner3D::collectCasters(Tile& tile, const RenderWorld3D& world, const math::Frustum& frustum) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    tile.casters.clear();
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        if (instances.visible[place] == 0 || instances.castsShadows[place] == 0 || frustum.classify(instances.bounds[place]) == math::Frustum::Containment::Outside) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const std::vector<Material3D>& materials = instances.materials[place];
        const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes();
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = materials[std::min<std::size_t>(submeshes[submesh].material, materials.size() - 1)];
            if (casts(material)) {
                tile.casters.push_back({.key = makeKey(getCasterBits(mesh, material), mesh, material), .place = place, .submesh = submesh});
            }
        }
    }

    // clang-format off
    std::ranges::sort(tile.casters, [](const Caster& lhs, const Caster& rhs) {
        return lhs.key != rhs.key ? lhs.key < rhs.key : (lhs.place != rhs.place ? lhs.place < rhs.place : lhs.submesh < rhs.submesh);
    });
    // clang-format on
}

} // namespace haylen::graphics3d
