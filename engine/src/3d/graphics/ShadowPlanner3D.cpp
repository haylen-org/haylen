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
    const bool masked = options.alphaMode == Material3D::AlphaMode::Mask || options.alphaMode == Material3D::AlphaMode::Hashed;
    if (masked) {
        bits |= kMaskBit;
    }

    // The hooks of a surface shader read the texture coordinates and the colors of the vertices whatever the material, while the standard surface reads them only for the alpha of a mask.
    const bool custom = material.hasShader();
    if ((custom || masked) && mesh.has(MeshData3D::Semantic::Uv0) && (custom || options.baseColorTexture.isValid())) {
        bits |= kTextureBit;
    }

    if ((custom || masked) && mesh.has(MeshData3D::Semantic::Color)) {
        bits |= kColorBit;
    }

    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::UInt32 ? 1U : 0U;
    const std::uint32_t skin = mesh.isSkinned() ? kSkinBit : 0U;
    const std::uint32_t morph = mesh.hasMorphTargets() ? kMorphBit : 0U;
    return bits | (layout << 4U) | (attributes << 5U) | (wide << 11U) | skin | morph;
}

bool ShadowPlanner3D::casts(const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return options.alphaMode != Material3D::AlphaMode::Blend && !options.overlay;
}

void ShadowPlanner3D::begin(Plan& plan, const Camera3D& camera) const noexcept {
    const math::Vec3 forward = camera.getForward();
    plan.tileCount = 0;
    plan.spotCount = 0;
    plan.sun = false;
    plan.block.forward = {forward.x, forward.y, forward.z, 0.0F};
    plan.block.atlasTexel = {1.0F / static_cast<float>(atlasWidth), 1.0F / static_cast<float>(atlasHeight), 0.0F, 0.0F};
}

// The cascades split the view from its near plane to the shadow distance, or to its far plane when that comes first, and a view whose near plane lies past the shadow distance takes no cascade. Each cascade covers its part of the view where what the view holds lies, inside the square of the sphere around that part, whose size stays the same as the camera turns: each side shrinks by whole steps to the rectangle where the part of the view and the footprints of what lies in it meet, and the rectangle moves by whole texels, so the edges of the shadows hold still. Its depth reaches back to the nearest caster in front of it, so what lies between the light and the view still casts, wherever it stands.
float ShadowPlanner3D::addSun(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& inverseViewProjection, const RenderWorld3D::LightOptions& light) const {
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
    measureFootprints(plan, world, camera, viewProjection, lightView);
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

        // The part of the view and the footprints of what lies in it meet in a rectangle across the light, which a part of the view that holds nothing keeps whole.
        const math::Vec3 middle = lightView.apply(center);
        Footprint part{.left = kFar, .right = -kFar, .bottom = kFar, .top = -kFar, .nearest = 0.0F, .farthest = 0.0F};
        for (const math::Vec3 point : points) {
            const math::Vec3 local = lightView.apply(point);
            part = {.left = std::min(part.left, local.x), .right = std::max(part.right, local.x), .bottom = std::min(part.bottom, local.y), .top = std::max(part.top, local.y), .nearest = 0.0F, .farthest = 0.0F};
        }

        Footprint held{.left = part.right, .right = part.left, .bottom = part.top, .top = part.bottom, .nearest = 0.0F, .farthest = 0.0F};
        for (const Footprint& footprint : plan.footprints) {
            if (footprint.farthest >= start && footprint.nearest <= end) {
                held = {.left = std::min(held.left, footprint.left), .right = std::max(held.right, footprint.right), .bottom = std::min(held.bottom, footprint.bottom), .top = std::max(held.top, footprint.top), .nearest = 0.0F, .farthest = 0.0F};
            }
        }

        Footprint fit{.left = std::max(part.left, held.left), .right = std::min(part.right, held.right), .bottom = std::max(part.bottom, held.bottom), .top = std::min(part.top, held.top), .nearest = 0.0F, .farthest = 0.0F};
        if (fit.right <= fit.left || fit.top <= fit.bottom) {
            fit = part;
        }

        // Each side takes a step of the square of the sphere and two texels to spare, and its first texel lies on the grid of its texels.
        const auto size = static_cast<float>(cascadeSize);
        const float width = fitSide((fit.right - fit.left) * (1.0F + 2.0F / size), radius * 2.0F);
        const float height = fitSide((fit.top - fit.bottom) * (1.0F + 2.0F / size), radius * 2.0F);
        const float texelWidth = width / size;
        const float texelHeight = height / size;
        const float left = std::floor(fit.left / texelWidth) * texelWidth;
        const float bottom = std::floor(fit.bottom / texelHeight) * texelHeight;
        const float texel = std::max(texelWidth, texelHeight);
        const math::Vec3 placed{left + width * 0.5F, bottom + height * 0.5F, middle.z};

        // The nearest point of a caster before the cascade, in the space of the light, whose z grows toward the light.
        float nearest = placed.z + radius;
        const RenderWorld3D::Instances instances = world.getInstances();
        for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
            if (instances.visible[place] == 0 || instances.castsShadows[place] == 0) {
                continue;
            }

            const math::Sphere& bounds = instances.bounds[place];
            const math::Vec3 local = lightView.apply(bounds.center);
            const bool withinWidth = std::abs(local.x - placed.x) < width * 0.5F + bounds.radius;
            const bool withinHeight = std::abs(local.y - placed.y) < height * 0.5F + bounds.radius;
            if (withinWidth && withinHeight && local.z - bounds.radius < placed.z + radius) {
                nearest = std::max(nearest, local.z + bounds.radius);
            }
        }

        const math::Mat4 projection = math::Mat4::orthographic({.left = left, .right = left + width, .bottom = bottom, .top = bottom + height, .nearPlane = -nearest, .farPlane = radius - placed.z, .depthRange = depth.depthRange, .reversedDepth = depth.reversedDepth});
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

// A side of a cascade takes the smallest step that holds it, a step being the most it takes over a power of the fourth root of 2, so a side that changes a little keeps its size.
float ShadowPlanner3D::fitSide(float side, float most) noexcept {
    if (side >= most) {
        return most;
    }

    const float steps = std::ceil(std::log2(std::max(side, most * 1e-4F) / most) * kFitSteps);
    return most * std::exp2(steps / kFitSteps);
}

// The footprint of every instance that the view sees: the box of its mesh where its transform places it, in the space of the sun, and its sphere along the camera.
void ShadowPlanner3D::measureFootprints(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& lightView) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    const math::Frustum frustum = math::Frustum::fromMatrix(viewProjection, depth.depthRange);
    const math::Vec3 eye = camera.position;
    const math::Vec3 forward = camera.getForward();
    plan.footprints.clear();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        const math::Sphere& bounds = instances.bounds[place];
        if (instances.visible[place] == 0 || frustum.classify(bounds) == math::Frustum::Containment::Outside) {
            continue;
        }

        const math::Box& box = instances.meshes[place].getBox();
        const math::Mat4 placement = lightView * instances.transforms[place];
        const float distance = math::Vec3::dot(bounds.center - eye, forward);
        Footprint footprint{.left = kFar, .right = -kFar, .bottom = kFar, .top = -kFar, .nearest = distance - bounds.radius, .farthest = distance + bounds.radius};
        for (int corner = 0; corner < 8; ++corner) {
            const math::Vec3 point{(corner & 1) != 0 ? box.max.x : box.min.x, (corner & 2) != 0 ? box.max.y : box.min.y, (corner & 4) != 0 ? box.max.z : box.min.z};
            const math::Vec3 local = placement.apply(point);
            footprint = {.left = std::min(footprint.left, local.x), .right = std::max(footprint.right, local.x), .bottom = std::min(footprint.bottom, local.y), .top = std::max(footprint.top, local.y), .nearest = footprint.nearest, .farthest = footprint.farthest};
        }

        plan.footprints.push_back(footprint);
    }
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
        // A caster casts with the level of detail that the views drew it with last, so its shadow matches its surface.
        const std::uint32_t level = world.getLodLevels()[place];
        const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(level);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = materials[std::min<std::size_t>(submeshes[submesh].material, materials.size() - 1)];
            if (casts(material)) {
                tile.casters.push_back({.key = makeKey(getCasterBits(mesh, material), mesh, material), .place = place, .submesh = submesh, .level = level});
            }
        }
    }

    // The casters of equal keys go by level of detail and submesh first, so the instances that share a submesh at one level, a mesh and a material lie next to each other and draw as one run.
    // clang-format off
    std::ranges::sort(tile.casters, [](const Caster& lhs, const Caster& rhs) {
        if (lhs.key != rhs.key) {
            return lhs.key < rhs.key;
        }

        if (lhs.level != rhs.level) {
            return lhs.level < rhs.level;
        }

        return lhs.submesh != rhs.submesh ? lhs.submesh < rhs.submesh : lhs.place < rhs.place;
    });
    // clang-format on
}

} // namespace haylen::graphics3d
