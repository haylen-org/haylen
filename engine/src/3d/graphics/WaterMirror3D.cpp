#include "3d/graphics/WaterMirror3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "3d/graphics/ObliqueView3D.hpp"
#include "haylen/3d/graphics/PlanarCamera3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

void WaterMirror3D::begin() noexcept {
    views = 0;
    rows = {};
    largest = needed;
    needed = {};
}

void WaterMirror3D::draw(Renderer3D& renderer, const RenderWorld3D::View& view, const Scene& scene) {
    const float height = view.camera.position.y - scene.level;
    if (views == kMaxViews || !(height > 0.0F)) {
        return;
    }

    // The waves tilt a reflection a little under the still water, so the view starts there, though never closer to the mirrored eye than half its way to the water.
    Camera3D mirrored = *PlanarCamera3D::reflect(view.camera, math::Plane3D::fromPoint(math::Vec3::up(), {0.0F, scene.level, 0.0F}));
    mirrored.obliquePlane = math::Plane3D::fromPoint(math::Vec3::up(), {0.0F, scene.level - std::min(scene.depth, height * 0.5F), 0.0F});
    mirrored.layers &= scene.layers;
    mirrored.exposure = view.camera.getAppliedExposure();
    if (mirrored.physical) {
        mirrored.fieldOfView = view.camera.getVerticalFieldOfView(view.pixels.x / view.pixels.y);
        mirrored.fovAxis = Camera3D::FovAxis::Vertical;
        mirrored.physical.reset();
    }

    // A view that ends before the water, such as one that looks at the sky, shows no water that could read an image.
    if (!ObliqueView3D::reachesPlane(mirrored, view.pixels)) {
        return;
    }

    const std::optional<math::Plane3D> start = std::exchange(mirrored.obliquePlane, std::nullopt);
    float* row = rows.data() + views * kRows * 4;
    if (covers(mirrored, view.pixels)) {
        std::ranges::copy_n(row - kRows * 4, kRows * 4, row);
        row[0] = static_cast<float>(view.number);
        ++views;
        return;
    }

    // The image holds the light of the mirrored world as it is, which the view that shows the water then exposes and grades with the rest of its light.
    mirrored.autoExposure.reset();
    mirrored.post = {};
    mirrored.post.toneMapping = "none";
    mirrored.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    mirrored.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    mirrored.antialiasing.clear();
    mirrored.samples = 1;
    mirrored.resolutionScale = 1.0F;
    mirrored.renderHeight.reset();
    mirrored.dynamicResolution = false;
    mirrored.variableRateShading = false;
    mirrored.background.depth = {};

    const float scale = scene.scale * std::min(view.camera.resolutionScale, 1.0F);
    const math::Vec2 size{std::max(1.0F, std::round(view.pixels.x * scale)), std::max(1.0F, std::round(view.pixels.y * scale))};
    fit(size);
    const math::Vec2 whole{static_cast<float>(target.getWidth()), static_cast<float>(target.getHeight())};
    const math::Vec2 drawn{std::min(size.x, whole.x), std::min(size.y, whole.y)};
    const math::Vec2 share{drawn.x / whole.x, drawn.y / whole.y};
    mirrored.viewport = {0.0F, 0.0F, share.x, share.y};
    const math::Mat4 turn = mirrored.getProjectionMatrix(drawn, math::Mat4::DepthRange::ZeroToOne, false) * mirrored.getViewMatrix();
    mirrored.obliquePlane = start;

    composer.beginCapture(target);
    try {
        renderer.render(view.world, mirrored, {.without = scene.water, .feedsWorld = true});
    } catch (...) {
        composer.endCapture();
        throw;
    }

    composer.endCapture();

    // The matrix takes a point to -1 to 1 over the view, whose top is 1, and the rows to 0 to 1 over the image, whose top is 0.
    row[0] = static_cast<float>(view.number);
    row[3] = mirrored.exposure;
    for (std::size_t column = 0; column < 4; ++column) {
        const float across = turn.values[column * 4];
        const float up = turn.values[column * 4 + 1];
        const float ahead = turn.values[column * 4 + 3];
        row[4 + column] = 0.5F * share.x * (ahead + across);
        row[8 + column] = 0.5F * share.y * (ahead - up);
        row[12 + column] = ahead;
    }

    row[16] = 0.5F / whole.x;
    row[17] = 0.5F / whole.y;
    row[18] = share.x - row[16];
    row[19] = share.y - row[17];
    drawnEye = mirrored.position;
    drawnLayers = mirrored.layers;
    drawnPlanes = mirrored.clipPlanes;
    drawnClipMode = mirrored.clipMode;
    drawnDistance = mirrored.farPlane;
    ++views;
}

// Every view that draws the image writes over it, so only the last rows tell what it holds. The corners of the view lie inside of it within half a texel.
bool WaterMirror3D::covers(const Camera3D& mirrored, math::Vec2 size) const {
    const bool sameWorld = mirrored.layers == drawnLayers && mirrored.clipPlanes == drawnPlanes && mirrored.clipMode == drawnClipMode;
    if (views == 0 || mirrored.position != drawnEye || !sameWorld || mirrored.farPlane > drawnDistance) {
        return false;
    }

    const math::Mat4 back = (mirrored.getProjectionMatrix(size, math::Mat4::DepthRange::ZeroToOne, false) * mirrored.getViewMatrix()).getInverse();
    const float* row = rows.data() + (views - 1) * kRows * 4;
    for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{-1.0F, 1.0F}, math::Vec2{1.0F, 1.0F}}) {
        const math::Vec4 point = back * math::Vec4{corner.x, corner.y, 0.5F, 1.0F};
        std::array<float, 3> place{};
        for (std::size_t axis = 0; axis < place.size(); ++axis) {
            const float* numbers = row + 4 + axis * 4;
            place[axis] = (numbers[0] * point.x + numbers[1] * point.y + numbers[2] * point.z + numbers[3] * point.w) / point.w;
        }

        const float across = place[0] / place[2];
        const float down = place[1] / place[2];
        const bool inside = across >= -row[16] && across <= row[18] + 2.0F * row[16] && down >= -row[17] && down <= row[19] + 2.0F * row[17];
        if (!(place[2] > 0.0F) || !inside) {
            return false;
        }
    }

    return true;
}

void WaterMirror3D::fit(math::Vec2 size) {
    needed = {std::max(needed.x, size.x), std::max(needed.y, size.y)};
    const int width = static_cast<int>(std::max(largest.x, needed.x));
    const int height = static_cast<int>(std::max(largest.y, needed.y));
    if (views > 0 || (target.isValid() && target.getWidth() == width && target.getHeight() == height)) {
        return;
    }

    const bool levels = device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float).mipmaps;
    target = device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear, .mipmaps = levels, .colorSpace = graphics::Texture::ColorSpace::Linear}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}, .announcesLoss = false});
}

} // namespace haylen::graphics3d
