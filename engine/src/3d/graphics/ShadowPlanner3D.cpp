#include "3d/graphics/ShadowPlanner3D.hpp"

#include <algorithm>
#include <bit>
#include <bitset>
#include <cmath>
#include <limits>
#include <span>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

ShadowPlanner3D::ShadowPlanner3D(const graphics::Device& graphics, const DepthConvention3D& convention, int maxImage, bool moments, bool transmittance) noexcept : device(graphics), depth(convention), momentsDrawn(moments), transmittanceDrawn(transmittance), maxTextureSize(maxImage) {
    resize(kAtlasWidth / 4);
    layerWidth = getAtlasWidth() / 2;
}

void ShadowPlanner3D::resize(int size) noexcept {
    askedSize = size;
    mapSize = size;
    while (getAtlasWidth() > maxTextureSize && mapSize > lighting3d::Light3D::kMinShadowMapSize) {
        mapSize /= 2;
    }
}

math::Rect2D ShadowPlanner3D::getLayerPixels(const math::Rect2D& pixels) const noexcept {
    const float share = 1.0F / getLayerRatio();
    return {pixels.x * share, pixels.y * share, pixels.width * share, pixels.height * share};
}

int ShadowPlanner3D::getMinTileSize() const noexcept {
    return std::max(mapSize / kTilesAcrossMap, kLeastTileSize);
}

int ShadowPlanner3D::getMaxTileSize(const lighting3d::Light3D& light, const Quality3D::Shadows& quality) const noexcept {
    const int size = std::min(quality.resolve(light).mapSize, mapSize);
    return light.type == lighting3d::Light3D::Type::Spot ? size : size / 2;
}

math::Rect2D ShadowPlanner3D::getLocalRegion() const noexcept {
    const auto side = static_cast<float>(getAtlasHeight());
    return {side, 0.0F, side, side};
}

std::uint32_t ShadowPlanner3D::getCasterBits(const Mesh3D& mesh, const Material3D& material, bool shadows, bool transmittance) noexcept {
    const Material3D::Options& options = material.getOptions();
    const Material3D::ShadowFaces faces = shadows ? options.shadowFaces : Material3D::ShadowFaces::Auto;
    std::uint32_t bits = 0;
    if (faces == Material3D::ShadowFaces::Both || (faces == Material3D::ShadowFaces::Auto && options.doubleSided)) {
        bits |= kDoubleSidedBit;
    } else if (faces == Material3D::ShadowFaces::Back) {
        bits |= kBackFacesBit;
    }

    // The programs of the transmittance cut the alpha of every material, so only the casters of depth take a mask.
    const bool masked = options.alphaMode == Material3D::AlphaMode::Mask || options.alphaMode == Material3D::AlphaMode::Hashed;
    if (transmittance) {
        bits |= kTransmittanceBit;
    } else if (masked) {
        bits |= kMaskBit;
    }

    // The hooks of a surface shader read the texture coordinates, the colors, the normals and the tangents of the vertices whatever the material, while the standard surface reads only the texture coordinates and the colors, for the alpha of a mask and for the light that a transparent surface lets through, or its projection on a mesh without texture coordinates.
    const bool custom = material.hasShader();
    const bool reads = masked || transmittance;
    const bool extended = reads && !custom && material.hasExtendedAlpha();
    if ((custom || reads) && mesh.has(MeshData3D::Semantic::Uv0) && (custom || options.baseColorTexture.isValid() || extended)) {
        bits |= kTextureBit;
    }

    if (extended) {
        bits |= kExtensionsBit;
    }

    if (extended && !mesh.has(MeshData3D::Semantic::Uv0) && options.projection != Material3D::Projection::Uv) {
        bits |= kProjectedBit;
    }

    if ((custom || reads) && mesh.has(MeshData3D::Semantic::Color)) {
        bits |= kColorBit;
    }

    if (custom && mesh.has(MeshData3D::Semantic::Normal)) {
        bits |= kNormalBit;
    }

    if (custom && mesh.has(MeshData3D::Semantic::Tangent)) {
        bits |= kTangentBit;
    }

    // A displacement map moves the vertices of the caster along their normals, as it moves them in the views.
    if (material.isDisplaced()) {
        bits |= kDisplacedBit | kExtensionsBit | kTextureBit | kNormalBit;
    }

    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::Uint32 ? kWideIndicesBit : 0U;
    const std::uint32_t skin = mesh.isSkinned() ? kSkinBit : 0U;
    const std::uint32_t morph = mesh.hasMorphTargets() ? kMorphBit : 0U;
    return bits | (layout << kLayoutShift) | (attributes << kAttributesShift) | wide | skin | morph;
}

ShadowPlanner3D::Cast ShadowPlanner3D::getCast(const Material3D& material) const noexcept {
    const Material3D::Options& options = material.getOptions();
    if (options.overlay || options.model == Material3D::Model::ShadowOnly || !material.drawsSurface()) {
        return Cast::None;
    }

    const bool transmits = Material3D::isTransmissive(options);
    const bool blends = options.alphaMode == Material3D::AlphaMode::Blend;
    if (!transmits && !blends) {
        return Cast::Depth;
    }

    if (transmittanceDrawn) {
        return Cast::Transmittance;
    }

    return blends ? Cast::None : Cast::Depth;
}

lighting3d::Light3D::ShadowFilter ShadowPlanner3D::getFilter(lighting3d::Light3D::ShadowFilter asked) const noexcept {
    return momentsDrawn ? asked : lighting3d::Light3D::ShadowFilter::Pcf;
}

void ShadowPlanner3D::begin(Plan& plan, const Camera3D& camera, const Quality3D::Shadows& quality, const Shares& shares) const noexcept {
    const math::Vec3 forward = camera.getForward();
    plan.quality = quality;
    plan.shares = shares;
    plan.cascadeCount = 0;
    plan.localCount = 0;
    plan.requests.clear();
    plan.sun = false;
    plan.sunCasts = false;
    plan.sunFollows = false;
    plan.pcss = false;
    plan.moments = false;
    plan.momentsRefused = 0;
    plan.block.forward = {forward.x, forward.y, forward.z, 0.0F};
    plan.block.atlasTexel = {1.0F / static_cast<float>(getAtlasWidth()), 1.0F / static_cast<float>(getAtlasHeight()), depth.reversedDepth ? 1.0F : 0.0F, getLayerRatio()};
}

// The cascades split the view from its near plane to the shadow distance, or to its far plane when that comes first, and a view whose near plane lies past the shadow distance takes no cascade. Each cascade covers its part of the view where what the view holds lies, inside the square of the sphere around that part, whose size stays the same as the camera turns: each side shrinks by whole steps to the rectangle where the part of the view and the footprints of what lies in it meet, and the rectangle moves by whole texels, so the edges of the shadows hold still. Its depth reaches back to the nearest caster in front of it, so what lies between the light and the view still casts, wherever it stands, while a caster without bounds casts from the depth that the others give the cascade.
float ShadowPlanner3D::addSun(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& projection, const math::Mat4& viewMatrix, const lighting3d::Light3D& light) const {
    const Quality3D::Shadows shadows = plan.quality.resolve(light);
    const lighting3d::Light3D::ShadowFilter filter = getFilter(shadows.filter);
    const float nearDistance = camera.nearPlane;
    const float farDistance = std::min(camera.farPlane, shadows.distance);
    if (plan.sun || farDistance <= nearDistance) {
        return 0.0F;
    }

    const auto cascades = static_cast<std::size_t>(shadows.cascades);
    const auto most = static_cast<float>(std::min(shadows.mapSize, mapSize));
    const auto texels = static_cast<int>(light.shadowMapSize ? most : most * plan.shares.sun);
    plan.sunFollows = !light.shadowMapSize;
    const math::Mat4 lightView = lookFrom({}, light.direction);
    measureFootprints(plan, world, camera, projection * viewMatrix, lightView);

    const auto [nearDepth, farDepth] = math::Mat4::getDepthEnds(depth.depthRange, depth.reversedDepth);
    const float middleDepth = (nearDepth + farDepth) * 0.5F;

    // The edges of the view run from its corners on the near plane through its corners at a deeper depth, which stays finite for a view without a far plane. They stand in the space of the camera, which looks along its negative z, so the sphere around a part of the view keeps its size to the last bit as the camera turns and moves, and the texels that it gives hold their grid however far from the zero of the world they lie.
    const math::Mat4 inverseProjection = projection.getInverse();
    const math::Mat4 across = lightView * viewMatrix.getInverse();
    std::array<math::Vec3, 4> starts{};
    std::array<math::Vec3, 4> ways{};
    const std::array<std::array<float, 2>, 4> corners{{{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}}};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        starts[corner] = unproject(inverseProjection, corners[corner][0], corners[corner][1], nearDepth);
        ways[corner] = unproject(inverseProjection, corners[corner][0], corners[corner][1], middleDepth) - starts[corner];
    }

    float start = nearDistance;
    float from = nearDistance;
    for (std::size_t cascade = 0; cascade < cascades; ++cascade) {
        const float share = static_cast<float>(cascade + 1) / static_cast<float>(cascades);
        const float growing = nearDistance * std::pow(farDistance / nearDistance, share);
        const float even = nearDistance + (farDistance - nearDistance) * share;
        const float end = light.shadowCascadeSplit * growing + (1.0F - light.shadowCascadeSplit) * even;

        // The eight corners of this part of the view, which starts where the cascade before it blends into it, and the sphere around them.
        std::array<math::Vec3, 8> points{};
        math::Vec3 center{};
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const math::Vec3 way = ways[corner];
            const float offset = -starts[corner].z;
            points[corner] = starts[corner] + way * ((from - offset) / -way.z);
            points[corner + 4] = starts[corner] + way * ((end - offset) / -way.z);
            center += points[corner] + points[corner + 4];
        }

        center = center / 8.0F;
        float radius = 0.0F;
        for (const math::Vec3 point : points) {
            radius = std::max(radius, math::Vec3::distance(point, center));
        }

        // The part of the view and the footprints of what lies in it meet in a rectangle across the light, which a part of the view that holds nothing keeps whole.
        const math::Vec3 middle = across.apply(center);
        Footprint part{.left = kFar, .right = -kFar, .bottom = kFar, .top = -kFar, .nearest = 0.0F, .farthest = 0.0F};
        for (const math::Vec3 point : points) {
            const math::Vec3 local = across.apply(point);
            part = {.left = std::min(part.left, local.x), .right = std::max(part.right, local.x), .bottom = std::min(part.bottom, local.y), .top = std::max(part.top, local.y), .nearest = 0.0F, .farthest = 0.0F};
        }

        Footprint held{.left = part.right, .right = part.left, .bottom = part.top, .top = part.bottom, .nearest = 0.0F, .farthest = 0.0F};
        for (const Footprint& footprint : plan.footprints) {
            if (footprint.farthest >= from && footprint.nearest <= end) {
                held = {.left = std::min(held.left, footprint.left), .right = std::max(held.right, footprint.right), .bottom = std::min(held.bottom, footprint.bottom), .top = std::max(held.top, footprint.top), .nearest = 0.0F, .farthest = 0.0F};
            }
        }

        Footprint fit{.left = std::max(part.left, held.left), .right = std::min(part.right, held.right), .bottom = std::max(part.bottom, held.bottom), .top = std::min(part.top, held.top), .nearest = 0.0F, .farthest = 0.0F};
        if (fit.right <= fit.left || fit.top <= fit.bottom) {
            fit = part;
        }

        // Each side takes a step of the square of the sphere and two texels to spare, and its first texel lies on the grid of its texels, which stands in the world, so the edges of the shadows hold still as the origin moves.
        const auto size = static_cast<float>(texels);
        float width = fitSide((fit.right - fit.left) * (1.0F + 2.0F / size), radius * 2.0F);
        float height = fitSide((fit.top - fit.bottom) * (1.0F + 2.0F / size), radius * 2.0F);

        // The soft shadows measure their penumbra in texels, so theirs are square and the penumbra is as wide along every direction.
        if (filter == lighting3d::Light3D::ShadowFilter::Pcss) {
            width = std::max(width, height);
            height = width;
        }

        const float texelWidth = width / size;
        const float texelHeight = height / size;
        const float left = snapSide(fit.left, texelWidth, world.getOrigin(), lightView.getRow(0));
        const float bottom = snapSide(fit.bottom, texelHeight, world.getOrigin(), lightView.getRow(1));
        const float texel = std::max(texelWidth, texelHeight);
        const math::Vec3 placed{left + width * 0.5F, bottom + height * 0.5F, middle.z};

        // The nearest point of a caster before the cascade, in the space of the light, whose z grows toward the light.
        float nearest = placed.z + radius;
        const RenderWorld3D::Instances instances = world.getInstances();
        for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
            const math::Sphere3D& bounds = instances.bounds[place];
            if (!isCasting(instances, place) || bounds.radius >= RenderWorld3D::kBoundless) {
                continue;
            }

            const math::Vec3 local = lightView.apply(bounds.center);
            const bool withinWidth = std::abs(local.x - placed.x) < width * 0.5F + bounds.radius;
            const bool withinHeight = std::abs(local.y - placed.y) < height * 0.5F + bounds.radius;
            if (withinWidth && withinHeight && local.z - bounds.radius < placed.z + radius) {
                nearest = std::max(nearest, local.z + bounds.radius);
            }
        }

        const math::Mat4 lens = math::Mat4::orthographic({.left = left, .right = left + width, .bottom = bottom, .top = bottom + height, .nearPlane = -nearest, .farPlane = radius - placed.z, .depthRange = depth.depthRange, .reversedDepth = depth.reversedDepth});
        Tile& tile = plan.cascades[cascade];
        Slot slot;
        fillTile(tile, slot, light, filter, lens, lightView, getCascadePixels(cascade, texels), {texel, 0.0F, light.shadowBias, light.shadowNormalBias}, false);
        static_cast<void>(collectCasters(tile, world, math::Frustum3D::fromMatrix(tile.viewProjection, depth.depthRange)));
        markTransmittance(tile, slot);
        plan.sunCasts = plan.sunCasts || !tile.casters.empty() || !tile.transparent.empty();
        setSlot(plan.block, cascade, slot);
        plan.block.splits[cascade] = end;
        from = end - (end - (cascade == 0 ? 0.0F : start)) * light.shadowCascadeBlend;
        start = end;
    }

    plan.cascadeCount = cascades;
    plan.sun = true;
    plan.pcss = plan.pcss || filter == lighting3d::Light3D::ShadowFilter::Pcss;
    plan.moments = plan.moments || filter == lighting3d::Light3D::ShadowFilter::Vsm || filter == lighting3d::Light3D::ShadowFilter::Evsm;
    plan.momentsRefused += filter != shadows.filter ? 1 : 0;
    plan.block.forward[3] = static_cast<float>(cascades);
    plan.block.fade = {farDistance, 1.0F / (farDistance * std::max(light.shadowDistanceFade, kLeastShare)), 1.0F / std::max(light.shadowCascadeBlend, kLeastShare), 0.0F};
    return plan.sunCasts ? 1.0F : 0.0F;
}

// A side of a cascade takes the smallest step that holds it, a step being the most it takes over a power of the fourth root of 2, so a side that changes a little keeps its size.
float ShadowPlanner3D::fitSide(float side, float most) noexcept {
    if (side >= most) {
        return most;
    }

    const float steps = std::ceil(std::log2(std::max(side, most * 1e-4F) / most) * kFitSteps);
    return most * std::exp2(steps / kFitSteps);
}

float ShadowPlanner3D::snapSide(float side, float texel, const math::DVec3& origin, math::Vec4 axis) noexcept {
    const double along = origin.x * static_cast<double>(axis.x) + origin.y * static_cast<double>(axis.y) + origin.z * static_cast<double>(axis.z);
    const auto rest = static_cast<float>(std::fmod(along, static_cast<double>(texel)));
    return std::floor((side + rest) / texel) * texel - rest;
}

// The footprint of every instance with bounds that the view sees: the box of its mesh where its transform places it, or the sphere around the copies of a batch, in the space of the sun, and its sphere along the camera.
void ShadowPlanner3D::measureFootprints(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& lightView) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, depth.depthRange);
    const math::Vec3 eye = camera.position;
    const math::Vec3 forward = camera.getForward();
    plan.footprints.clear();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        const math::Sphere3D& bounds = instances.bounds[place];
        const LodGroups3D::Member* member = instances.getMember(place);
        if (instances.visible[place] == 0 || instances.shadowOnly[place] != 0 || bounds.radius >= RenderWorld3D::kBoundless || (member != nullptr && member->leftOut) || frustum.classify(bounds) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float distance = math::Vec3::dot(bounds.center - eye, forward);
        if (instances.batches[place].batched) {
            const math::Vec3 middle = lightView.apply(bounds.center);
            plan.footprints.push_back({.left = middle.x - bounds.radius, .right = middle.x + bounds.radius, .bottom = middle.y - bounds.radius, .top = middle.y + bounds.radius, .nearest = distance - bounds.radius, .farthest = distance + bounds.radius});
            continue;
        }

        const math::Box3D& box = instances.meshes[place].getBox();
        const math::Mat4 placement = lightView * instances.transforms[place];
        Footprint footprint{.left = kFar, .right = -kFar, .bottom = kFar, .top = -kFar, .nearest = distance - bounds.radius, .farthest = distance + bounds.radius};
        for (int corner = 0; corner < 8; ++corner) {
            const math::Vec3 point{(corner & 1) != 0 ? box.max.x : box.min.x, (corner & 2) != 0 ? box.max.y : box.min.y, (corner & 4) != 0 ? box.max.z : box.min.z};
            const math::Vec3 local = placement.apply(point);
            footprint = {.left = std::min(footprint.left, local.x), .right = std::max(footprint.right, local.x), .bottom = std::min(footprint.bottom, local.y), .top = std::max(footprint.top, local.y), .nearest = footprint.nearest, .farthest = footprint.farthest};
        }

        plan.footprints.push_back(footprint);
    }
}

// A spot light sees its cone through one tile, which wants a texel for each pixel that the reach of its light covers.
float ShadowPlanner3D::addSpot(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, const math::Mat4& viewProjection, math::Vec3 up, float height) const {
    if (plan.localCount == kMaxLocalTiles) {
        return 0.0F;
    }

    const std::size_t first = kCascades + plan.localCount;
    addRequest(plan, place, index, light, 0, measureTexels(getSpotReach(light), viewProjection, up, height));
    return static_cast<float>(first + 1);
}

// A point light sees all around it through the six faces of a cube, each of which covers about half of the reach of the light across.
float ShadowPlanner3D::addPoint(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, const math::Mat4& viewProjection, math::Vec3 up, float height) const {
    if (plan.localCount + kCubeFaces.size() > kMaxLocalTiles) {
        return 0.0F;
    }

    const std::size_t first = kCascades + plan.localCount;
    const float texels = measureTexels({light.position, light.range}, viewProjection, up, height) * 0.5F;
    for (std::uint32_t face = 0; face < kCubeFaces.size(); ++face) {
        addRequest(plan, place, index, light, face, texels);
    }

    return static_cast<float>(first + 1);
}

void ShadowPlanner3D::addRequest(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, std::uint32_t face, float texels) const {
    const lighting3d::Light3D::ShadowFilter asked = plan.quality.resolve(light).filter;
    const lighting3d::Light3D::ShadowFilter filter = getFilter(asked);
    plan.requests.push_back({.light = place, .index = index, .face = face, .texels = texels, .slot = kCascades + plan.localCount, .entry = std::nullopt});
    ++plan.localCount;
    plan.pcss = plan.pcss || filter == lighting3d::Light3D::ShadowFilter::Pcss;
    plan.moments = plan.moments || filter == lighting3d::Light3D::ShadowFilter::Vsm || filter == lighting3d::Light3D::ShadowFilter::Evsm;
    plan.momentsRefused += face == 0 && filter != asked ? 1 : 0;
}

// The reach of a spot light is the sphere around its cone, from the light to its range, whose middle lies halfway along its direction: it holds the light, the point of the cone at its range and the rim of the cone.
math::Sphere3D ShadowPlanner3D::getSpotReach(const lighting3d::Light3D& light) noexcept {
    const float rim = std::sqrt(std::max(1.25F - std::cos(light.outerConeAngle), 0.25F));
    return {light.position + light.direction * (light.range * 0.5F), light.range * rim};
}

// The texels across the reach of a light that give each pixel of the view a texel: its diameter on the screen in pixels, measured along the up direction of the camera, or the largest tile for a reach that holds the camera or reaches behind it.
float ShadowPlanner3D::measureTexels(const math::Sphere3D& reach, const math::Mat4& viewProjection, math::Vec3 up, float height) noexcept {
    const math::Vec4 middle = viewProjection * math::Vec4::fromVec3(reach.center, 1.0F);
    const math::Vec4 edge = viewProjection * math::Vec4::fromVec3(reach.center + up * reach.radius, 1.0F);
    if (middle.w <= reach.radius || edge.w <= 0.0F) {
        return std::numeric_limits<float>::max();
    }

    const float across = std::abs(edge.y / edge.w - middle.y / middle.w);
    return across * height;
}

// Each tile looks from the light along the direction of a spot light or of a face of a point light, through a square perspective of the field of view, from a near plane at a small share of the range of the light to its range. Its digest holds its casters, its filter, its pixels and its projection, which follows the place, the direction, the range and the cone of the light.
std::uint64_t ShadowPlanner3D::prepareLocal(Tile& tile, Slot& slot, const RenderWorld3D& world, const lighting3d::Light3D& light, const Quality3D::Shadows& quality, std::uint32_t face, const math::Rect2D& pixels) const {
    const bool spot = light.type == lighting3d::Light3D::Type::Spot;
    const math::Vec3 direction = spot ? light.direction : kCubeFaces[face];
    const float fieldOfView = spot ? light.outerConeAngle * 2.0F : math::Math::kHalfPi;
    const math::Mat4 lightView = lookFrom(light.position, direction);
    const math::Mat4 projection = math::Mat4::perspective({.fieldOfView = fieldOfView, .aspect = 1.0F, .nearPlane = light.range * kSpotNear, .farPlane = light.range, .depthRange = depth.depthRange, .reversedDepth = depth.reversedDepth});
    const float texel = 2.0F * std::tan(fieldOfView * 0.5F) / pixels.width;
    fillTile(tile, slot, light, getFilter(quality.resolve(light).filter), projection, lightView, pixels, {texel, 1.0F / light.range, light.shadowBias, light.shadowNormalBias}, true);
    std::uint64_t digest = collectCasters(tile, world, math::Frustum3D::fromMatrix(tile.viewProjection, depth.depthRange));
    markTransmittance(tile, slot);
    digest = mix(digest ^ (static_cast<std::uint64_t>(tile.filter) << 32U | face));
    const std::array<float, 4> shown{tile.blur, pixels.x, pixels.y, pixels.width};
    for (const float value : shown) {
        digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
    }

    for (const float value : tile.viewProjection.values) {
        digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
    }

    return digest;
}

void ShadowPlanner3D::fillTile(Tile& tile, Slot& slot, const lighting3d::Light3D& light, lighting3d::Light3D::ShadowFilter filter, const math::Mat4& projection, const math::Mat4& lightView, const math::Rect2D& pixels, const std::array<float, 4>& info, bool perspective) const {
    tile.viewProjection = projection * lightView;
    tile.pixels = pixels;
    tile.filter = filter;
    tile.blur = light.shadowBlur;
    tile.momentsLight = perspective ? std::array<float, 4>{light.position.x, light.position.y, light.position.z, 1.0F / light.range} : std::array<float, 4>{};
    slot.matrix = makeLookup(tile.viewProjection, pixels).values;
    slot.info = info;
    slot.rect = makeRect(pixels);
    slot.filter = makeFilter(light, filter, projection, perspective);
    tile.reach = {slot.filter[2], perspective ? slot.filter[3] / light.range : 0.0F, perspective ? 1.0F : 0.0F, 0.0F};
}

// Every filter turns a depth of the tile into a distance from the light, which the percentage-closer filters measure the penumbra with and scattering surfaces the thickness that the light crosses: for a perspective, whose depth runs as `a + b / distance`, the distance is `b / (depth - a)`, and for a cascade, whose depth runs evenly from its near plane, the distance from that plane is `(depth - a) / b`. Depths count from 0 to 1 as the lookups of the tile do, so the numbers take the range of depth of the device and its direction from the projection. The percentage-closer filters, with or without the soft shadows, also take the size of the source of the light, and the variance filters 1 over the range of a spot or point light.
std::array<float, 4> ShadowPlanner3D::makeFilter(const lighting3d::Light3D& light, lighting3d::Light3D::ShadowFilter filter, const math::Mat4& projection, bool perspective) const noexcept {
    const bool half = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float scale = half ? 0.5F : 1.0F;
    const float offset = half ? 0.5F : 0.0F;
    const float depthScale = projection.values[10];
    const float depthOffset = projection.values[14];
    const float a = perspective ? offset - scale * depthScale : (depth.reversedDepth ? 1.0F : 0.0F);
    const float b = perspective ? scale * depthOffset : -scale * depthScale;

    if (filter == lighting3d::Light3D::ShadowFilter::Vsm || filter == lighting3d::Light3D::ShadowFilter::Evsm) {
        const bool exponential = filter == lighting3d::Light3D::ShadowFilter::Evsm;
        return {exponential ? kEvsmMode : kVsmMode, light.shadowLeakReduction * (exponential ? kExponentialLeak : kVarianceLeak), a, b};
    }

    const float mode = filter == lighting3d::Light3D::ShadowFilter::Pcss ? kPcssMode : kPcfMode;
    const float source = perspective ? light.sourceRadius : std::tan(light.sourceAngle * 0.5F);
    return {mode, source, a, b};
}

// A tile with transparent casters fills its part of the transmittance map, which the mode of its filter tells the lit surfaces to read.
void ShadowPlanner3D::markTransmittance(const Tile& tile, Slot& slot) noexcept {
    if (!tile.transparent.empty()) {
        slot.filter[0] += kTransmittanceMode;
    }
}

void ShadowPlanner3D::setSlot(Block& block, std::size_t index, const Slot& slot) noexcept {
    block.matrices[index] = slot.matrix;
    block.tiles[index] = slot.info;
    block.rects[index] = slot.rect;
    block.filters[index] = slot.filter;
}

// The view of a light turns from straight down onto its direction by the shortest way, so a light that moves turns its texels around as little as it can. An up of the world would spin them as a sun passes overhead and make the edges of its shadows flicker.
math::Mat4 ShadowPlanner3D::lookFrom(math::Vec3 eye, math::Vec3 direction) {
    const math::Vec3 up = math::Quat::between(-math::Vec3::up(), direction).rotate(math::Vec3::forward());
    return math::Mat4::lookAt(eye, eye + direction, up);
}

math::Vec3 ShadowPlanner3D::unproject(const math::Mat4& inverseProjection, float x, float y, float depthValue) noexcept {
    const math::Vec4 point = inverseProjection * math::Vec4{x, y, depthValue, 1.0F};
    return point.getXyz() / point.w;
}

// Casters sort by their pipeline, then by material and mesh, so the tile changes state as seldom as it can.
std::uint64_t ShadowPlanner3D::makeKey(std::uint32_t bits, const Mesh3D& mesh, const Material3D& material) noexcept {
    return (static_cast<std::uint64_t>(bits & 0x1FFFU) << 51U) | (static_cast<std::uint64_t>(material.getId() & 0x7FFFFU) << 32U) | (static_cast<std::uint64_t>(mesh.getId() & 0xFFFFU) << 16U);
}

// Each cascade has room for a whole shadow map in the left half of the atlas, whose first texels a light of smaller maps takes.
math::Rect2D ShadowPlanner3D::getCascadePixels(std::size_t cascade, int size) const noexcept {
    const auto step = static_cast<float>(mapSize);
    const auto side = static_cast<float>(size);
    return {static_cast<float>(cascade % 2) * step, static_cast<float>(cascade / 2) * step, side, side};
}

// Takes clip space to the texture coordinates of the pixels of the tile, whose rows run from the top of the atlas, and to a depth from 0 to 1.
math::Mat4 ShadowPlanner3D::makeLookup(const math::Mat4& viewProjection, const math::Rect2D& pixels) const noexcept {
    const auto width = static_cast<float>(getAtlasWidth());
    const auto height = static_cast<float>(getAtlasHeight());
    const float scaleX = pixels.width * 0.5F / width;
    const float offsetX = (pixels.x + pixels.width * 0.5F) / width;
    const float scaleY = -pixels.height * 0.5F / height;
    const float offsetY = (pixels.y + pixels.height * 0.5F) / height;
    const bool half = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float scaleZ = half ? 0.5F : 1.0F;
    const float offsetZ = half ? 0.5F : 0.0F;
    const math::Mat4 bias = math::Mat4::fromColumns({scaleX, 0.0F, 0.0F, 0.0F}, {0.0F, scaleY, 0.0F, 0.0F}, {0.0F, 0.0F, scaleZ, 0.0F}, {offsetX, offsetY, offsetZ, 1.0F});
    return bias * viewProjection;
}

std::array<float, 4> ShadowPlanner3D::makeRect(const math::Rect2D& pixels) const noexcept {
    const auto width = static_cast<float>(getAtlasWidth());
    const auto height = static_cast<float>(getAtlasHeight());
    const float left = (pixels.x + kRectMargin) / width;
    const float right = (pixels.x + pixels.width - kRectMargin) / width;
    const float top = (pixels.y + kRectMargin) / height;
    const float bottom = (pixels.y + pixels.height - kRectMargin) / height;
    return {left, top, right, bottom};
}

// The digest of the casters adds the digest of each one, so it holds the same for the same casters in any order, and their count.
std::uint64_t ShadowPlanner3D::collectCasters(Tile& tile, const RenderWorld3D& world, const math::Frustum3D& frustum) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    std::uint64_t digest = 0;
    tile.casters.clear();
    tile.transparent.clear();
    tile.hooked = false;
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        if (!isCasting(instances, place) || frustum.classify(instances.bounds[place]) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        // A caster casts with the level of detail that the views drew it with last, so its shadow matches its surface.
        if (!instances.drawsBlocks(place)) {
            digest += addCasters(tile, instances, place, world.getLodLevels()[place], 0);
            continue;
        }

        // The blocks of a batch cast each at its own level, and the tile draws again only once a block that it reaches changes its level.
        std::bitset<std::numeric_limits<std::uint8_t>::max() + 1> levels;
        std::uint64_t shapes = 0;
        const std::span<const CopyBlocks3D::Block> blocks = instances.batches[place].blocks.getBlocks();
        for (std::size_t index = 0; index < blocks.size(); ++index) {
            if (reachesBlock(instances, place, blocks[index], frustum)) {
                levels.set(blocks[index].level);
                shapes = mix(shapes ^ (static_cast<std::uint64_t>(index) << 32U | blocks[index].level));
            }
        }

        for (std::uint32_t level = 0; level <= instances.meshes[place].getLods().size(); ++level) {
            if (levels.test(level)) {
                digest += addCasters(tile, instances, place, level, shapes);
            }
        }
    }

    sortCasters(tile.casters);
    sortCasters(tile.transparent);
    return mix(digest + tile.casters.size() + (static_cast<std::uint64_t>(tile.transparent.size()) << 32U));
}

// Lists the submeshes of a caster at a level and returns the sum of their digests, each of which holds the digest of the levels of the blocks around it.
std::uint64_t ShadowPlanner3D::addCasters(Tile& tile, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint64_t shapes) const {
    const std::uint32_t moments = tile.filter == lighting3d::Light3D::ShadowFilter::Vsm || tile.filter == lighting3d::Light3D::ShadowFilter::Evsm ? kMomentsBit : 0U;
    const Mesh3D& mesh = instances.meshes[place];
    const std::vector<Material3D>& materials = instances.materials[place];
    const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(level);
    std::uint64_t digest = 0;
    for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
        const Material3D& material = materials[std::min<std::size_t>(submeshes[submesh].material, materials.size() - 1)];
        const Cast cast = getCast(material);
        if (cast == Cast::None) {
            continue;
        }

        const bool transparent = cast == Cast::Transmittance;
        const std::uint64_t key = makeKey(getCasterBits(mesh, material, true, transparent) | (transparent ? 0U : moments), mesh, material);
        std::vector<Caster>& list = transparent ? tile.transparent : tile.casters;
        for (const bool mirrored : {false, true}) {
            if (instances.getCopyCount(place, mirrored) != 0) {
                list.push_back({.key = key | (mirrored ? kMirroredKey : 0U), .place = place, .submesh = submesh, .level = level});
            }
        }

        tile.hooked = tile.hooked || material.hasShader();
        const std::uint64_t caster = digestCaster(instances, place, submesh, level, key, transparent);
        digest += shapes != 0 ? mix(caster ^ shapes) : caster;
    }

    return digest;
}

// An instance that takes no culling casts every block, since its surface shader may move the copies out of their spheres.
bool ShadowPlanner3D::reachesBlock(const RenderWorld3D::Instances& instances, std::size_t place, const CopyBlocks3D::Block& block, const math::Frustum3D& frustum) noexcept {
    return instances.culled[place] == 0 || frustum.classify(RenderWorld3D::placeBounds(block.bounds, instances.transforms[place])) != math::Frustum3D::Containment::Outside;
}

// A batched instance draws only its copies, so one without copies casts nothing, and a member of a group of levels of detail casts at the level that the views drew the group at last.
bool ShadowPlanner3D::isCasting(const RenderWorld3D::Instances& instances, std::size_t place) noexcept {
    const RenderWorld3D::Batch& batch = instances.batches[place];
    const LodGroups3D::Member* member = instances.getMember(place);
    return instances.visible[place] != 0 && instances.castsShadows[place] != 0 && !(batch.batched && batch.shown == 0) && !(member != nullptr && member->leftOut);
}

// The casters of equal keys go by level of detail and submesh first, so the instances that share a submesh at one level, a mesh and a material lie next to each other and draw as one run.
void ShadowPlanner3D::sortCasters(std::vector<Caster>& casters) {
    // clang-format off
    std::ranges::sort(casters, [](const Caster& lhs, const Caster& rhs) {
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

// A caster casts differently when its instance, its world matrix, its mesh or the contents of the mesh, its material or the settings of the material that its shadow shows, the pixels of the textures that it reads, its level of detail, the alpha of its tint, which a masked caster reads, the color of its tint, which a transparent caster reads, the copies of its batch, which count by the revision of the batch, the clip groups around it that cut its shadow, or the joint palette and the morph weights that bend it change. The palette and the weights count by their values, so an animation that sets the same pose again keeps the tile.
std::uint64_t ShadowPlanner3D::digestCaster(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t submesh, std::uint32_t level, std::uint64_t key, bool transparent) const noexcept {
    const Mesh3D& mesh = instances.meshes[place];
    const std::vector<Material3D>& materials = instances.materials[place];
    const Material3D& material = materials[std::min<std::size_t>(mesh.getSubmeshes(level)[submesh].material, materials.size() - 1)];
    const std::uint32_t slot = instances.slots[place];
    std::uint64_t digest = mix(key ^ (static_cast<std::uint64_t>(slot) << 32U | instances.generations[slot]));
    // The light that passes through a transparent caster takes its color, and a surface shader may cut or move its caster by any value.
    const bool colored = transparent || material.hasShader();
    digest = mix(digest ^ (static_cast<std::uint64_t>(mesh.getVersion()) << 32U | (colored ? material.getVersion() : material.getCasterVersion())));
    digest = mix(digest ^ (static_cast<std::uint64_t>(submesh) << 32U | level));
    digest = mix(digest ^ (static_cast<std::uint64_t>(instances.batches[place].revision) << 32U | std::bit_cast<std::uint32_t>(instances.tints[place].a)));
    const ClipGroup3D clipGroup = instances.clipGroups[place];
    digest = mix(digest ^ (instances.clips->countPlanes(clipGroup, true) != 0 ? instances.clips->getVersion(clipGroup) : 0U));
    digest = digestTextures(digest, material, transparent);
    if (transparent) {
        const math::Color tint = instances.tints[place];
        for (const float value : std::array{tint.r, tint.g, tint.b}) {
            digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
        }
    }

    for (const float value : instances.transforms[place].values) {
        digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
    }

    for (const float value : instances.palettes[place]) {
        digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
    }

    for (const float value : instances.morphWeights[place]) {
        digest = mix(digest ^ std::bit_cast<std::uint32_t>(value));
    }

    return digest;
}

// A caster that cuts or lets light through reads its color and its maps, one that is displaced the maps, and a surface shader any texture of its own. A texture that a lost GPU device left empty counts apart, so the shadow draws again once it holds its pixels, and one that the GPU draws into counts its last write too, so the shadow draws again in the frame after each of them.
std::uint64_t ShadowPlanner3D::digestTextures(std::uint64_t digest, const Material3D& material, bool transparent) const noexcept {
    // clang-format off
    const auto fold = [this, &digest](const graphics::Texture& texture) {
        if (texture.isValid()) {
            const graphics::TextureResource& resource = *texture.getResource();
            digest = mix(digest ^ (static_cast<std::uint64_t>(resource.getId()) << 32U ^ resource.getRevision() << 1U ^ (resource.isEmptied() ? 1U : 0U)));
            digest = resource.isTarget() ? mix(digest ^ device.getLastWrite(texture)) : digest;
        }
    };
    // clang-format on

    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            fold(material.getTextureAt(slot.slot));
        }

        return digest;
    }

    const bool cuts = transparent || options.alphaMode == Material3D::AlphaMode::Mask || options.alphaMode == Material3D::AlphaMode::Hashed;
    if (cuts) {
        fold(options.baseColorTexture);
    }

    if (cuts || material.isDisplaced()) {
        fold(options.mapTexture);
    }

    return digest;
}

// The finalizer of a 64-bit hash, which spreads each bit of the value over every bit of the result.
std::uint64_t ShadowPlanner3D::mix(std::uint64_t value) noexcept {
    value ^= value >> 30U;
    value *= 0xBF58476D1CE4E5B9ULL;
    value ^= value >> 27U;
    value *= 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
}

} // namespace haylen::graphics3d
