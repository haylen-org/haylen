#include "haylen/2d/graphics/Renderer2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "2d/graphics/BoxInstance2D.hpp"
#include "2d/graphics/CompositeLook2D.hpp"
#include "2d/graphics/EdgeColor2D.hpp"
#include "2d/graphics/FrameStorage2D.hpp"
#include "2d/graphics/FrameSubmitter2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "2d/graphics/PolygonMesh2D.hpp"
#include "2d/graphics/PolygonPainter2D.hpp"
#include "2d/graphics/RendererState2D.hpp"
#include "2d/graphics/TextPainter2D.hpp"
#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics2d {

const Renderer2D::CanvasOptions Renderer2D::kDefaultCanvas{};

const Renderer2D::BatchDraw Renderer2D::kDefaultBatch{};
const Renderer2D::StaticDraw Renderer2D::kDefaultStatic{};
const Renderer2D::NineSliceDraw Renderer2D::kDefaultNineSlice{};
const Renderer2D::RichTextDraw Renderer2D::kDefaultRichText{};
const Renderer2D::TrianglesDraw Renderer2D::kDefaultTriangles{};
const Renderer2D::MeshDraw Renderer2D::kDefaultMesh{};
const Renderer2D::PathDraw Renderer2D::kDefaultPath{};
const Renderer2D::MetaballStyle Renderer2D::kDefaultMetaballs{};
const Renderer2D::DistanceFieldStyle Renderer2D::kDefaultDistanceField{};

std::string_view Renderer2D::canvasKindName(CanvasKind value) noexcept {
    return core::EnumNames<CanvasKind>::name(value);
}

std::vector<std::uint8_t> Renderer2D::radialFalloff(int size) {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size * size * 4), 255);
    const float half = static_cast<float>(size) * 0.5F;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float distanceToCenter = std::hypot(static_cast<float>(x) + 0.5F - half, static_cast<float>(y) + 0.5F - half) / half;
            pixels[static_cast<std::size_t>((y * size + x) * 4 + 3)] = static_cast<std::uint8_t>(lighting2d::Light2D::falloff(distanceToCenter) * 255.0F);
        }
    }

    return pixels;
}

// The kernel of a soft circle, `(1 - d^2)^2` over the distance `d` from its center as a fraction of its reach, which sums smoothly with its neighbors.
std::vector<std::uint8_t> Renderer2D::metaballKernel(int size) {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size * size * 4), 255);
    const float half = static_cast<float>(size) * 0.5F;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float distanceToCenter = std::hypot(static_cast<float>(x) + 0.5F - half, static_cast<float>(y) + 0.5F - half) / half;
            const float inside = std::max(0.0F, 1.0F - distanceToCenter * distanceToCenter);
            pixels[static_cast<std::size_t>((y * size + x) * 4 + 3)] = static_cast<std::uint8_t>(std::lround(inside * inside * 255.0F));
        }
    }

    return pixels;
}

// The images that a canvas composites hold its high dynamic range and take its tone mapping, so a canvas keeps them only when it composites, and keeps high dynamic range only on a device whose half floats its images can be.
void Renderer2D::validateRange(const CanvasOptions& options) const {
    if (!(options.exposure > 0.0F && std::isfinite(options.exposure) && options.whitePoint > 0.0F && std::isfinite(options.whitePoint))) {
        throw std::invalid_argument("The exposure and the white point of a canvas must be positive.");
    }

    math::ColorCheck::check(options.clear.value_or(math::Color::transparent()), "clear", "a canvas");
    math::ColorCheck::check(options.ambientLight.value_or(math::Color::white()), "ambientLight", "a canvas");

    if ((options.highDynamicRange || options.mapsTones()) && !options.ambientLight && !options.postProcess) {
        throw std::invalid_argument("A canvas keeps high dynamic range and maps its tones only with lighting or post-processing, whose images hold them.");
    }

    if (options.highDynamicRange && !isHdrLighting()) {
        throw std::invalid_argument(std::format("The graphics API \"{}\" of this device does not render, blend and filter half floats, so no canvas keeps high dynamic range on it. Ask for it only where the renderer reports lighting of high dynamic range.", state->device.getApiName()));
    }
}

void Renderer2D::validatePostProcess(const CanvasOptions& options) {
    if (!options.postProcess) {
        return;
    }

    const PostProcess2D& post = *options.postProcess;
    for (const Material2D& material : post.materials) {
        if (!material.isValid()) {
            throw std::invalid_argument("A post-processing material needs a shader.");
        }
    }

    const bool distances = post.distortion >= 0.0F && post.chromaticAberration >= 0.0F && post.pixelate >= 0.0F && post.blur >= 0.0F && post.bloomStrength >= 0.0F && post.bloomThreshold >= 0.0F && post.bloomRadius > 0.0F;
    if (!distances || !std::isfinite(post.distortion + post.chromaticAberration + post.pixelate + post.blur + post.bloomStrength + post.bloomThreshold + post.bloomRadius)) {
        throw std::invalid_argument("Post-processing needs a distortion, chromatic aberration, pixelate, blur, bloom strength and bloom threshold of at least 0 and a positive bloom radius.");
    }

    if (post.blurMap) {
        checkBlurMap(*post.blurMap);
        if (post.blurMap->edge == BlurMap2D::Edge::Bounded) {
            throw std::invalid_argument("The progressive blur of post-processing covers the whole view, so it takes no bounded edge.");
        }
    }

    if (post.colorLut.isValid()) {
        const math::Vec2 size = post.colorLut.getSize();
        if (size.y < 2.0F || size.x != size.y * size.y) {
            throw std::invalid_argument("A color lookup texture is as wide as its height squared, such as 256 by 16 pixels.");
        }

        RendererState2D::requireColors(*post.colorLut.getResource());
    }

    if (!(post.colorLutStrength >= 0.0F && post.colorLutStrength <= 1.0F)) {
        throw std::invalid_argument("The strength of a color lookup texture must be from 0 to 1.");
    }

    if (!(post.grain >= 0.0F && post.grain <= 1.0F)) {
        throw std::invalid_argument("The grain of post-processing must be from 0 to 1.");
    }

    math::ColorCheck::check(post.tint, "tint", "post-processing");
    math::ColorCheck::check(post.fade, "fade", "post-processing");
}

void Renderer2D::checkBlurMap(const BlurMap2D& map) {
    map.check();
    if (map.kind == BlurMap2D::Kind::Map && !map.image.isValid()) {
        throw std::invalid_argument("A blur by the map of an image needs the image.");
    }

    if (map.image.isValid()) {
        RendererState2D::requireColors(*map.image.getResource());
    }
}

// A view without an inverse has no area of the world, which the bounds of the canvas and the shadows of its lights read without a way to fail.
void Renderer2D::checkCamera(const Camera2D& camera, const math::Rect2D& screen) {
    const math::Rect2D area = camera.getViewRect(screen);
    if (camera.viewport && (area.isEmpty() || !area.getMin().isFinite() || !area.getSize().isFinite())) {
        throw std::invalid_argument("A camera viewport needs finite numbers and a positive width and height.");
    }

    const std::array<std::pair<std::string_view, math::Vec2>, 3> places{{{"position", camera.position}, {"offset", camera.offset}, {"shake offset", camera.getShakeOffset()}}};
    for (const auto& [name, place] : places) {
        if (!place.isFinite()) {
            throw std::invalid_argument(std::format("A canvas draws through a camera with a finite {}, while it has {}, {}.", name, place.x, place.y));
        }
    }

    if (!std::isfinite(camera.getRenderRotation())) {
        throw std::invalid_argument(std::format("A canvas draws through a camera with a finite rotation, while its view turns by {}.", camera.getRenderRotation()));
    }

    const math::Transform2D view = camera.viewTransform(area.getSize());
    if (!view.isInvertible() || !view.getTranslation().isFinite()) {
        const math::Vec2 zoom = camera.getZoom();
        throw std::invalid_argument(std::format("A canvas cannot show the view of a camera at {}, {} with the zoom {}, {}. Bring the zoom nearer to 1 or the position nearer to 0, 0.", camera.position.x, camera.position.y, zoom.x, zoom.y));
    }
}

float Renderer2D::lowestPoint(std::span<const math::Vec2> points) noexcept {
    float lowest = points.front().y;
    for (const math::Vec2 point : points) {
        lowest = std::max(lowest, point.y);
    }

    return lowest;
}

Renderer2D::Renderer2D() = default;

Renderer2D::~Renderer2D() = default;

void Renderer2D::start(graphics::Device& device, core::JobSystem& jobs, graphics::FrameComposer& composer) {
    if (state) {
        throw std::logic_error("The 2D renderer already runs.");
    }

    state = std::make_unique<RendererState2D>(device, jobs, composer, *this);
    submitter = std::make_unique<FrameSubmitter2D>(*state, composer);
    constexpr std::array<math::Vec2, RendererState2D::kQuadCorners + RendererState2D::kRingCorners> kCorners{{
        {0.0F, 0.0F},
        {1.0F, 0.0F},
        {0.0F, 1.0F},
        {1.0F, 1.0F},
        {0.0F, 0.0F},
        {0.25F, 0.25F},
        {1.0F, 0.0F},
        {0.75F, 0.25F},
        {1.0F, 1.0F},
        {0.75F, 0.75F},
        {0.0F, 1.0F},
        {0.25F, 0.75F},
        {0.0F, 0.0F},
        {0.25F, 0.25F},
    }};
    state->quad = device.makeBuffer({.data = std::as_bytes(std::span(kCorners)), .usage = {.vertex = true}, .label = "haylen-quad"});

    constexpr std::uint16_t kFull = 65535;
    const GpuInstance2D screen{.position = {0.0F, 0.0F}, .size = {1.0F, 1.0F}, .uv = {0, 0, kFull, kFull}, .color = 0xFFFFFFFFU, .flash = 0, .rotation = 0.0F, .parameters = {0, 0, 0, 0}, .pivot = {0.0F, 0.0F}};
    state->screen = device.makeBuffer({.data = std::as_bytes(std::span(&screen, 1)), .usage = {.vertex = true}, .label = "haylen-screen"});
    state->loadPrograms();

    // Light maps hold light in floating point where the device renders, blends and filters it, so lights can brighten the scene beyond its unlit colors.
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    const gpu::Device::FormatSupport& halfFloat = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    state->lightFormat = halfFloat.render && halfFloat.blend && halfFloat.filter ? gpu::Device::PixelFormat::Rgba16Float : device.getOffscreenFormat();

    state->transparent = device.createTexture(graphics::Image(1, 1), {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    state->light = device.createTexture(graphics::Image(RendererState2D::kLightTextureSize, RendererState2D::kLightTextureSize, radialFalloff(RendererState2D::kLightTextureSize)), {.filter = graphics::Texture::Filter::Linear});

    // The metaball kernel keeps its exact values at every size of a splat, which the threshold of the field depends on.
    state->metaball = device.createTexture(graphics::Image(RendererState2D::kMetaballTextureSize, RendererState2D::kMetaballTextureSize, metaballKernel(RendererState2D::kMetaballTextureSize)), {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
}

void Renderer2D::stop() noexcept {
    submitter.reset();
    state.reset();
}

bool Renderer2D::isRunning() const noexcept {
    return state != nullptr;
}

void Renderer2D::releaseUnshown() {
    requireRunning();
    state->vectors.releaseUnshown(state->frame);
}

void Renderer2D::requireRunning() const {
    if (!state) {
        throw std::logic_error("The 2D renderer draws only while its plugin runs.");
    }
}

void Renderer2D::beginFrame(graphics::FrameComposer& composer) {
    const graphics::Viewport& viewport = composer.getViewport();
    ++state->frame;
    state->pixelRect = viewport.getPixelRect();
    state->visibleRect = viewport.getVisibleRect();
    state->framebufferSize = viewport.getFramebufferSize();
    state->stats = {};
}

void Renderer2D::closeEntry() {
    finishCanvas();
}

void Renderer2D::prepare(graphics::FrameComposer&) {
    finishCanvas();
    submitter->prepare();
}

void Renderer2D::upload(graphics::FrameComposer&) {
    submitter->upload();
}

bool Renderer2D::readsScreen() const {
    return submitter->readsScreen();
}

void Renderer2D::addOffscreenPasses(graphics::FrameComposer&, std::size_t entry) {
    submitter->addOffscreenPasses(entry);
}

void Renderer2D::addCompositePasses(graphics::FrameComposer&, std::size_t entry, graphics::FrameTarget& target) {
    submitter->addCompositePasses(entry, target);
}

// The frame drops what it recorded whether it was submitted or failed on the way, such as a group left open that cannot close, so the next frame starts clean.
void Renderer2D::endFrame() noexcept {
    submitter->clearFrame();
    state->resetFrame();
}

void Renderer2D::beginWorld(const Camera2D& camera, const CanvasOptions& options) {
    requireRunning();
    if (options.clear && !options.ambientLight && !options.postProcess) {
        throw std::invalid_argument("World canvases only support a clear color with lighting or post-processing.");
    }

    validatePostProcess(options);
    validateRange(options);
    checkCamera(camera, state->visibleRect);

    const math::Rect2D area = camera.getViewRect(state->visibleRect);
    finishCanvas();
    state->clearPlacement();
    state->openCanvas({.kind = Canvas2D::Kind::World, .options = options, .viewSize = area.getSize(), .view = camera.viewTransform(area.getSize()), .frame = Canvas2D::frameOf(area, state->visibleRect), .flash = camera.getFlashColor()});
}

void Renderer2D::beginScreen(const CanvasOptions& options) {
    requireRunning();
    if (options.ambientLight || options.postProcess || options.highDynamicRange || options.mapsTones()) {
        throw std::invalid_argument("Screen canvases do not support lighting, post-processing, high dynamic range or tone mapping.");
    }

    if (options.clear) {
        throw std::invalid_argument("Screen canvases do not support a clear color.");
    }

    finishCanvas();
    state->clearPlacement();
    state->openCanvas({.kind = Canvas2D::Kind::Screen, .options = options, .viewSize = state->visibleRect.getSize(), .view = math::Transform2D::translation(-state->visibleRect.getMin())});
}

void Renderer2D::beginTarget(const graphics::RenderTarget& target, const Camera2D& camera, const CanvasOptions& options) {
    requireRunning();
    if (!target.isValid()) {
        throw std::invalid_argument("A render target canvas needs a valid render target.");
    }

    requireBlendedColor(target);
    validatePostProcess(options);
    validateRange(options);

    const math::Rect2D whole{0.0F, 0.0F, target.getSize().x, target.getSize().y};
    checkCamera(camera, whole);

    const math::Rect2D area = camera.getViewRect(whole);
    finishCanvas();
    state->clearPlacement();
    state->openCanvas({.kind = Canvas2D::Kind::Target, .options = options, .target = target, .viewSize = area.getSize(), .view = camera.viewTransform(area.getSize()), .frame = Canvas2D::frameOf(area, whole)});
}

// A canvas draws into the first color of a render target, and its draws blend there.
void Renderer2D::requireBlendedColor(const graphics::RenderTarget& target) const {
    const gpu::Device::PixelFormat format = target.getTexture().getFormat();
    if (state->device.getGpu().getCapabilities().getFormat(format).blend) {
        return;
    }

    throw std::invalid_argument(std::format("A canvas draws into the first color of a render target, of the format \"{}\", which the graphics API \"{}\" of this device does not blend into. Give the target a first color whose format support has \"blend\".", core::EnumNames<gpu::Device::PixelFormat>::name(format), state->device.getApiName()));
}

void Renderer2D::drawList(const DrawList2D& list) {
    replay(list, 0, list.size(), {});
}

void Renderer2D::drawList(const DrawList2D& list, std::size_t first, std::size_t end) {
    if (first > end || end > list.size()) {
        throw std::out_of_range(std::format("A draw list of {} commands has no commands from {} to {}.", list.size(), first, end));
    }

    replay(list, first, end, {});
}

// The draws of the list and the images of its groups stand on one line of a canvas that sorts by y, wherever they lie, and a draw that fails leaves the draws after the list their own lines.
void Renderer2D::drawList(const DrawList2D& list, const DrawOrder2D& order) {
    if (!state->accepts(order)) {
        return;
    }

    const std::optional<float> around = std::exchange(state->listStanding, state->transform.getTranslation().y);
    try {
        replay(list, 0, list.size(), order);
    } catch (...) {
        state->listStanding = around;
        throw;
    }

    state->listStanding = around;
}

// An image draws as the quad of its area with the texture coordinates of its source, without the fade of the edges of a mesh, so its edges stay where the pixels of the texture end, an image of a render target blends its colors as the canvases left them, premultiplied by their alpha, and an image of an empty texture draws nothing.
void Renderer2D::replay(const DrawList2D& list, std::size_t first, std::size_t end, const DrawOrder2D& order) {
    // clang-format off
    const auto place = [&order](graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha, const Material2D& material = {}, const graphics::Texture& normalMap = {}) {
        DrawOrder2D placed = order;
        placed.blend = blend;
        placed.material = material;
        placed.normalMap = normalMap;
        placed.partMask = {};
        return placed;
    };
    // clang-format on

    const std::span<const DrawList2D::Command> commands = list.getCommands().subspan(first, end - first);
    for (const DrawList2D::Command& command : commands) {
        // clang-format off
        std::visit([this, &place](const auto& drawn) {
            using Kind = std::decay_t<decltype(drawn)>;
            if constexpr (std::is_same_v<Kind, DrawList2D::Shape>) {
                drawShape(drawn.shape, place(drawn.blend, drawn.material));
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Glass>) {
                drawGlass(drawn.shape, drawn.glass, place(drawn.blend, drawn.material));
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Box>) {
                drawBox(drawn.rect, drawn.box, place());
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Polygon>) {
                fillPath(drawn.kept.follow(drawn.points, true), {.color = drawn.color}, {.order = place()});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Polyline>) {
                strokePath(drawn.kept.follow(drawn.points, drawn.closed), {.width = drawn.width, .color = drawn.color, .join = drawn.join, .cap = drawn.cap}, {.order = place()});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PathFill>) {
                fillPath(*drawn.path, drawn.fill, {.order = place(drawn.blend, drawn.material), .transform = drawn.transform});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PathStroke>) {
                Stroke2D stroke = drawn.stroke;
                stroke.dashes = drawn.dashes;
                strokePath(*drawn.path, stroke, {.order = place(drawn.blend, drawn.material), .transform = drawn.transform});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Text>) {
                drawText(*drawn.layout, drawn.position, drawn.style, drawn.colors, place());
            } else if constexpr (std::is_same_v<Kind, DrawList2D::RichText>) {
                drawRichText(*drawn.richText, drawn.position, {.order = place(), .scale = drawn.scale, .tint = drawn.tint});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::NineSlice>) {
                drawNineSlice(drawn.slice, drawn.area, drawn.color, {.order = place(), .borderScale = drawn.borderScale});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Image>) {
                const math::Vec2 size = drawn.texture.getSize();
                if (size.x > 0.0F && size.y > 0.0F) {
                    const bool premultiplied = drawn.texture.getResource()->isPremultiplied();
                    const math::Color color = premultiplied ? drawn.tint.getPremultiplied() : drawn.tint;
                    const graphics::BlendMode::Type blend = premultiplied ? graphics::BlendMode::Type::Premultiplied : graphics::BlendMode::Type::Alpha;
                    draw(Sprite2D{.texture = drawn.texture, .source = drawn.source, .position = drawn.area.getMin(), .size = drawn.area.getSize(), .pivot = {}, .color = color, .order = place(blend, drawn.material, drawn.normalMap)});
                }
            } else if constexpr (std::is_same_v<Kind, DrawList2D::Mesh>) {
                drawMesh(drawn.texture, drawn.vertices, drawn.indices, {.order = place(drawn.blend, drawn.material, drawn.normalMap), .fadeEdges = drawn.fadeEdges});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PushClip>) {
                openClip(drawn.rect, drawn.radius, place());
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PopClip>) {
                popClip();
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PushFade>) {
                pushFade(drawn.rect, drawn.fade);
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PopFade>) {
                popFade();
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PushFilter>) {
                beginGroup({.order = place(), .filter = {.colors = drawn.colors}});
            } else if constexpr (std::is_same_v<Kind, DrawList2D::PopFilter>) {
                endGroup();
            }
        }, command);
        // clang-format on
    }
}

void Renderer2D::draw(const Sprite2D& sprite) {
    if (!sprite.texture.isValid()) {
        throw std::invalid_argument("Cannot draw a sprite without a texture.");
    }

    if (!state->accepts(sprite.order)) {
        return;
    }

    const math::Rect2D source = sprite.source.isEmpty() ? math::Rect2D{0.0F, 0.0F, sprite.texture.getSize().x, sprite.texture.getSize().y} : sprite.source;
    const math::Vec2 size = (sprite.size.isZero() ? source.getSize() : sprite.size) * sprite.scale;
    const SpriteInstance2D instance{
        .position = sprite.position,
        .size = size,
        .source = source,
        .pivot = sprite.pivot,
        .rotation = sprite.rotation,
        .tilt = sprite.tilt,
        .color = sprite.color,
        .flash = sprite.flash,
        .flip = sprite.flip,
    };
    const GpuInstance2D gpu = GpuInstance2D::make(*sprite.texture.getResource(), instance);
    if (sprite.effect.isActive()) {
        if (sprite.order.partMask.isValid()) {
            throw std::invalid_argument("A sprite takes a part mask or an effect, not both.");
        }

        sprite.effect.validate();
        // The columns of the source run down the quad of a sprite mirrored across its diagonal.
        const math::Vec2 shown = sprite.flip.diagonal ? math::Vec2{source.height, source.width} : source.getSize();
        const std::array<GpuInstance2D, 2> affected{gpu, GpuInstance2D::makeEffect(sprite.effect, shown)};
        state->addInstances(Program2D::Effect, sprite.order, sprite.texture, affected, sprite.position.y);
        return;
    }

    DrawItem2D* item = nullptr;
    if (sprite.order.partMask.isValid()) {
        const std::array<GpuInstance2D, 2> recolored{gpu, GpuInstance2D::makeParts(sprite.partColors)};
        item = state->addInstances(Program2D::Recolor, sprite.order, sprite.texture, recolored, sprite.position.y);
    } else {
        item = state->addInstances(Program2D::Sprite, sprite.order, sprite.texture, std::span(&gpu, 1), sprite.position.y);
    }

    if (item != nullptr && sprite.outline) {
        state->addOutline(*item, sprite.outline, sprite.texture, instance);
    }
}

template <typename DataAt> void Renderer2D::checkBatch(std::span<const graphics::Texture> textures, std::size_t count, const DataAt& dataAt, bool hasData) {
    SpriteBatch2D::checkTextures(textures);

    if (!hasData) {
        return;
    }

    for (std::size_t index = 0; index < count; ++index) {
        if (dataAt(index).texture >= textures.size()) {
            throw std::invalid_argument(std::format("A sprite of a batch names a texture past the {} textures of the batch.", textures.size()));
        }
    }
}

template <typename SpriteAt, typename PartsAt, typename DataAt> void Renderer2D::addBatch(std::span<const graphics::Texture> textures, std::size_t count, const DrawOrder2D& order, const SpriteAt& spriteAt, const PartsAt& partsAt, const DataAt& dataAt, bool hasData) {
    checkBatch(textures, count, dataAt, hasData);

    if (count == 0 || !state->accepts(order)) {
        return;
    }

    // A recolored sprite takes a second record with its part colors, and a sprite of the batch program one with its data, which only a material or several textures need. A y-sorted canvas sorts every sprite of the batch on its own, so each one becomes an item.
    const bool recolored = order.partMask.isValid();
    const bool several = textures.size() > 1;
    if (recolored && several) {
        throw std::invalid_argument("A sprite batch with several textures draws without a part mask.");
    }

    const bool batched = !recolored && (several || (hasData && order.material.isValid()));
    const Program2D program = recolored ? Program2D::Recolor : (batched ? Program2D::Batch : Program2D::Sprite);
    const std::uint8_t features = batched && !order.material.isValid() ? RendererState2D::getBatchFeatures(textures.size()) : 0;
    const std::size_t stride = recolored || batched ? 2 : 1;
    const std::span<const graphics::Texture> listed = batched ? textures : std::span<const graphics::Texture>{};
    graphics::TextureResource* first = textures.front().getResource().get();
    std::array<const graphics::TextureResource*, SpriteData2D::kMaxTextures> resources{};
    for (std::size_t index = 0; index < textures.size(); ++index) {
        state->retain(textures[index]);
        resources[index] = textures[index].getResource().get();
    }

    const auto begin = static_cast<std::uint32_t>(state->instances.size());
    if (state->getCanvas().options.sort == SortMode::Y) {
        for (std::size_t index = 0; index < count; ++index) {
            DrawItem2D& item = state->addItem(program, order, first, spriteAt(index).position.y, listed);
            item.features = features;
            item.first = begin + static_cast<std::uint32_t>(index * stride);
            item.count = static_cast<std::uint32_t>(stride);
        }
    } else {
        DrawItem2D& item = state->addItem(program, order, first, spriteAt(0).position.y, listed);
        item.features = features;
        item.first = begin;
        item.count = static_cast<std::uint32_t>(count * stride);
    }

    FrameStorage2D::reserveFor(state->instances, state->instances.size() + count * stride);
    state->instances.resize(state->instances.size() + count * stride);

    // Large batches convert their instances on the worker pool while the frame thread takes its own share.
    GpuInstance2D* output = state->instances.data() + begin;
    // clang-format off
    const auto convert = [&](std::size_t from, std::size_t to) {
        for (std::size_t index = from; index < to; ++index) {
            if (recolored) {
                output[index * stride] = GpuInstance2D::make(*first, spriteAt(index));
                output[index * stride + 1] = GpuInstance2D::makeParts(partsAt(index));
            } else if (hasData) {
                const SpriteData2D data = dataAt(index);
                output[index * stride] = GpuInstance2D::make(*resources[data.texture], spriteAt(index));

                if (batched) {
                    output[index * stride + 1] = GpuInstance2D::makeData(data);
                }
            } else {
                output[index * stride] = GpuInstance2D::make(*first, spriteAt(index));

                if (batched) {
                    output[index * stride + 1] = GpuInstance2D::makeData({});
                }
            }
        }
    };
    // clang-format on

    if (count >= RendererState2D::kParallelThreshold) {
        state->jobs.parallelFor(0, count, RendererState2D::kParallelGrain, convert);
    } else {
        convert(0, count);
    }

    if (order.distortion > 0.0F) {
        RendererState2D::scaleCoverage(std::span(state->instances).subspan(begin, count * stride), program, order.distortion);
    }

    state->stats.sprites += count;
}

void Renderer2D::drawBatch(const graphics::Texture& texture, std::span<const SpriteInstance2D> sprites, const BatchDraw& draw) {
    drawBatch(std::span(&texture, 1), sprites, {}, draw);
}

void Renderer2D::drawBatch(const graphics::Texture& texture, std::span<const float> values, const SpriteLayout2D& layout, const DrawOrder2D& order) {
    drawBatch(std::span(&texture, 1), values, layout, order);
}

void Renderer2D::drawBatch(std::span<const graphics::Texture> textures, std::span<const SpriteInstance2D> sprites, std::span<const SpriteData2D> data, const BatchDraw& draw) {
    const auto spriteAt = [sprites](std::size_t index) -> const SpriteInstance2D& { return sprites[index]; };
    const auto partsAt = [partColors = draw.partColors](std::size_t index) { return index < partColors.size() ? partColors[index] : PartColors2D{}; };
    const auto dataAt = [data](std::size_t index) { return index < data.size() ? data[index] : SpriteData2D{}; };
    addBatch(textures, sprites.size(), draw.order, spriteAt, partsAt, dataAt, !data.empty());
}

void Renderer2D::drawBatch(std::span<const graphics::Texture> textures, std::span<const float> values, const SpriteLayout2D& layout, const DrawOrder2D& order) {
    const auto spriteAt = [values, &layout](std::size_t index) { return layout.makeSprite(values, index); };
    const auto partsAt = [](std::size_t) { return PartColors2D{}; };
    const auto dataAt = [values, &layout](std::size_t index) { return layout.makeData(values, index); };
    addBatch(textures, layout.getCount(values), order, spriteAt, partsAt, dataAt, layout.hasData());
}

void Renderer2D::drawStatic(const StaticSpriteBatch2D& batch, const StaticDraw& draw) {
    const DrawOrder2D& order = draw.order;
    if (order.partMask.isValid()) {
        throw std::invalid_argument("A baked sprite batch draws without a part mask. Draw a sprite batch to recolor its sprites.");
    }

    if (order.distortion > 0.0F) {
        throw std::invalid_argument("A baked sprite batch draws without a distortion. Draw a sprite batch to distort with its sprites.");
    }

    if (!batch.isValid() || batch.size() == 0 || !state->accepts(order)) {
        return;
    }

    state->retain(batch.getTexture());
    state->retain(batch.getResource());

    DrawItem2D& item = state->addItem(Program2D::Sprite, order, batch.getTexture().getResource().get(), batch.getBounds().getBottom() + draw.offset.y);
    item.batch = batch.getResource().get();
    item.transform = state->transform * math::Transform2D::translation(draw.offset);
    item.count = static_cast<std::uint32_t>(batch.size());
    state->stats.sprites += batch.size();
}

void Renderer2D::drawSpriteBuffer(const graphics::Texture& texture, const SpriteBuffer2D& sprites, const DrawOrder2D& order) {
    if (order.partMask.isValid() || order.distortion > 0.0F) {
        throw std::invalid_argument("A sprite buffer draws without a part mask and without a distortion.");
    }

    if (!texture.isValid()) {
        throw std::invalid_argument("A sprite buffer draws with a texture.");
    }

    requireUsage(sprites.instances, &graphics::Buffer::Usage::vertex, "sprite records", "vertex");
    requireRecord(sprites.arguments, sprites.offset, gpu::Device::kDrawArgumentsSize);
    if (!state->accepts(order)) {
        return;
    }

    state->retain(texture);
    const std::int32_t draw = addBufferDraw(sprites.instances, {}, sprites.arguments, sprites.offset);
    DrawItem2D& item = state->addItem(Program2D::Sprite, order, texture.getResource().get(), sprites.standingY);
    item.bufferDraw = draw;
}

void Renderer2D::drawMeshBuffer(const graphics::Texture& texture, const MeshBuffer2D& mesh, const DrawOrder2D& order) {
    if (order.partMask.isValid() || order.distortion > 0.0F) {
        throw std::invalid_argument("A mesh buffer draws without a part mask and without a distortion.");
    }

    requireUsage(mesh.vertices, &graphics::Buffer::Usage::vertex, "mesh vertices", "vertex");
    requireUsage(mesh.indices, &graphics::Buffer::Usage::index, "mesh indices", "index");
    requireRecord(mesh.arguments, mesh.offset, gpu::Device::kIndexedDrawArgumentsSize);
    if (!state->accepts(order)) {
        return;
    }

    const graphics::Texture& used = texture.isValid() ? texture : state->white;
    state->retain(used);
    const std::int32_t draw = addBufferDraw(mesh.vertices, mesh.indices, mesh.arguments, mesh.offset);
    DrawItem2D& item = state->addItem(Program2D::Mesh, order, used.getResource().get(), mesh.standingY);
    item.bufferDraw = draw;
}

void Renderer2D::requireUsage(const graphics::Buffer& buffer, bool graphics::Buffer::Usage::* usage, std::string_view role, std::string_view name) {
    if (!buffer.isValid() || !(buffer.getUsage().*usage)) {
        throw std::invalid_argument(std::format("The {} of a buffer draw lie in a buffer of the usage \"{}\".", role, name));
    }
}

void Renderer2D::requireRecord(const graphics::Buffer& arguments, std::size_t offset, std::size_t size) {
    requireUsage(arguments, &graphics::Buffer::Usage::indirect, "draw arguments", "indirect");
    if (offset % 4 != 0 || offset > arguments.getSize() || arguments.getSize() - offset < size) {
        throw std::invalid_argument(std::format("The draw record of a buffer draw takes {} bytes of its arguments, from an offset that is a multiple of 4.", size));
    }
}

std::int32_t Renderer2D::addBufferDraw(graphics::Buffer vertices, graphics::Buffer indices, graphics::Buffer arguments, std::size_t offset) {
    const auto place = static_cast<std::int32_t>(state->bufferDraws.size());
    FrameStorage2D::append(state->bufferDraws, {.vertices = std::move(vertices), .indices = std::move(indices), .arguments = std::move(arguments), .offset = offset});
    return place;
}

void Renderer2D::drawNineSlice(const NineSlice2D& slice, const math::Rect2D& area, math::Color color, const NineSliceDraw& draw) {
    if (!slice.isValid()) {
        throw std::invalid_argument("Cannot draw a nine-slice without a texture.");
    }

    if (!state->accepts(draw.order)) {
        return;
    }

    std::vector<NineSlice2D::Patch>& patches = state->patches;
    patches.clear();
    slice.layout(area, draw.borderScale, patches);

    if (patches.empty()) {
        return;
    }

    const graphics::TextureResource& resource = *slice.texture.getResource();
    std::vector<GpuInstance2D>& quads = state->scratchInstances;
    quads.clear();
    FrameStorage2D::reserveFor(quads, patches.size());
    for (const NineSlice2D::Patch& patch : patches) {
        quads.push_back(GpuInstance2D::make(resource, {.position = patch.area.getMin(), .size = patch.area.getSize(), .source = patch.source, .pivot = {}, .color = color}));
    }

    state->addInstances(Program2D::Sprite, draw.order, slice.texture, quads, area.getBottom());
}

void Renderer2D::drawVector(const graphics::VectorImage& image, const Sprite2D& sprite) {
    if (!image.isValid()) {
        throw std::invalid_argument("Cannot draw a vector image without a document.");
    }

    if (sprite.order.partMask.isValid()) {
        throw std::invalid_argument("A vector image draws without a part mask.");
    }

    if (!state->accepts(sprite.order)) {
        return;
    }

    const math::Vec2 natural = image.getSize();
    const math::Vec2 size = (sprite.size.isZero() ? natural : sprite.size) * sprite.scale;
    const float scale = std::max(std::fabs(size.x) / natural.x, std::fabs(size.y) / natural.y) * state->getPixelsPerUnit();
    if (!(scale > 0.0F && std::isfinite(scale))) {
        return;
    }

    const VectorAtlas2D::Raster raster = state->vectors.find(image, scale, state->frame);
    Sprite2D placed = sprite;
    placed.texture = raster.texture;
    placed.source = raster.source;
    placed.outline.reset();
    placed.size = size;
    placed.scale = {1.0F, 1.0F};
    draw(placed);
}

void Renderer2D::drawText(text::Font& font, std::string_view content, math::Vec2 position, const text::Style& style, const DrawOrder2D& order) {
    if (state->accepts(order)) {
        drawText(*font.layout(content, style), position, style, {}, order);
    }
}

void Renderer2D::drawText(text::FontFamily& family, std::string_view content, math::Vec2 position, const text::Style& style, const DrawOrder2D& order) {
    if (state->accepts(order)) {
        drawText(*family.layout(content, style), position, style, {}, order);
    }
}

// The fonts of the layout upload the glyphs it added before its instances draw.
void Renderer2D::drawText(const text::Layout& layout, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors, const DrawOrder2D& order) {
    text::ColorRun::check(colors);
    if (!state->accepts(order)) {
        return;
    }

    layout.syncFonts(state->isKeptImage());
    state->painter.paintText(layout, position, style, colors, state->getTextTarget(), style.pixelSnap ? state->getPixelGrid() : std::nullopt);
    state->addText(order, position.y);
}

void Renderer2D::drawTextOnPath(text::Font& font, std::string_view content, const TextPath2D& path, const text::Style& style, const DrawOrder2D& order) {
    requirePathStyle(style);
    if (state->accepts(order)) {
        drawTextOnPath(*font.layout(content, style), path, style, {}, order);
    }
}

void Renderer2D::drawTextOnPath(text::FontFamily& family, std::string_view content, const TextPath2D& path, const text::Style& style, const DrawOrder2D& order) {
    requirePathStyle(style);
    if (state->accepts(order)) {
        drawTextOnPath(*family.layout(content, style), path, style, {}, order);
    }
}

void Renderer2D::drawTextOnPath(const text::Layout& layout, const TextPath2D& path, const text::Style& style, std::span<const text::ColorRun> colors, const DrawOrder2D& order) {
    requirePathStyle(style);
    text::ColorRun::check(colors);
    if (!state->accepts(order)) {
        return;
    }

    layout.syncFonts(state->isKeptImage());
    state->painter.paintTextOnPath(layout, path, style, colors, state->getTextTarget());
    state->addText(order, getPathMiddle(layout, path, style.scale).y);
}

// Rich text draws the frame of this moment, with its effects and reveal, along the path.
void Renderer2D::drawRichTextOnPath(text::RichText& richText, const TextPath2D& path, const RichTextDraw& draw) {
    if (!state->accepts(draw.order)) {
        return;
    }

    const text::Layout& frame = richText.getFrame();
    frame.syncFonts(state->isKeptImage());
    state->painter.paintRichTextOnPath(frame, path, state->getTextTarget(), draw.scale, draw.tint);
    state->addText(draw.order, getPathMiddle(frame, path, draw.scale).y);
}

void Renderer2D::requirePathStyle(const text::Style& style) {
    if (style.anchor != math::Vec2{} || style.rotation != 0.0F) {
        throw std::invalid_argument("Text on a path takes no anchor or rotation in its style, since the path places and turns it. Use the alignment, the offset and the distance of the path instead.");
    }
}

math::Vec2 Renderer2D::getPathMiddle(const text::Layout& layout, const TextPath2D& path, math::Vec2 scale) noexcept {
    const float width = layout.size.x * scale.x;
    return path.getFrame(path.getTextStart(width) + width * 0.5F).point;
}

// Rich text draws the frame of this moment, with its effects and reveal, and uploads the glyphs its fonts added.
void Renderer2D::drawRichText(text::RichText& richText, math::Vec2 position, const RichTextDraw& draw) {
    if (!state->accepts(draw.order)) {
        return;
    }

    const text::Layout& frame = richText.getFrame();
    frame.syncFonts(state->isKeptImage());
    state->painter.paintRichText(frame, position, state->getTextTarget(), draw.scale, draw.tint, richText.getOptions().pixelSnap ? state->getPixelGrid() : std::nullopt);
    state->addText(draw.order, position.y + frame.size.y * draw.scale.y);
}

void Renderer2D::drawMesh(const graphics::Texture& texture, std::span<const MeshVertex2D> vertices, std::span<const std::uint32_t> indices, const TrianglesDraw& draw) {
    Mesh2D::checkIndices(vertices.size(), indices);
    addMesh(texture, vertices, indices, draw.order, nullptr, draw.fadeEdges);
}

void Renderer2D::drawMesh(const Mesh2D& mesh, const MeshDraw& draw) {
    addMesh(mesh.getTexture(), mesh.getVertices(), mesh.getIndices(), draw.order, &draw.transform, draw.fadeEdges);
}

void Renderer2D::addMesh(const graphics::Texture& texture, std::span<const MeshVertex2D> vertices, std::span<const std::uint32_t> indices, const DrawOrder2D& order, const math::Transform2D* transform, bool fadeEdges) {
    if (!state->accepts(order)) {
        return;
    }

    const graphics::Texture& used = texture.isValid() ? texture : state->white;
    std::vector<GpuVertex2D>& packed = state->scratchVertices;
    packed.clear();
    FrameStorage2D::reserveFor(packed, vertices.size());
    for (const MeshVertex2D& vertex : vertices) {
        const math::Vec2 position = transform != nullptr ? transform->apply(vertex.position) : vertex.position;
        packed.push_back({{position.x, position.y}, {vertex.uv.x, vertex.uv.y}, vertex.color.toRgba8()});
    }

    if (!fadeEdges) {
        state->addMesh(used, packed, indices, order);
        return;
    }

    state->meshFringe.build(packed, indices, state->getPixelSize(), EdgeColor2D(order.blend));
    state->addMesh(used, state->meshFringe.getVertices(), state->meshFringe.getIndices(), order);
}

void Renderer2D::drawStroke(std::span<const math::Vec2> points, const Stroke2D& stroke, const DrawOrder2D& order) {
    if (points.size() < 2 || !state->accepts(order)) {
        return;
    }

    const graphics::Texture& used = stroke.texture.isValid() ? stroke.texture : state->white;
    state->strokes.build(points, stroke, state->getPixelSize(), used.getSize(), EdgeColor2D(order.blend));
    state->addMesh(used, state->strokes.getVertices(), state->strokes.getIndices(), order);
}

void Renderer2D::drawStroke(const math::Spline2D& spline, const Stroke2D& stroke, const DrawOrder2D& order) {
    if (!stroke.widths.empty() || !stroke.colors.empty()) {
        throw std::invalid_argument("A stroke along a spline takes one width and one color, without widths or colors for each point.");
    }

    if (!state->accepts(order) || !state->coversPixels()) {
        return;
    }

    spline.flatten(state->getPixelSize() * 0.25F, state->curvePoints);
    Stroke2D along = stroke;
    along.closed = spline.isClosed();
    drawStroke(state->curvePoints, along, order);
}

void Renderer2D::drawImageBlend(const ImageBlend2D& blend, const DrawOrder2D& order) {
    if (!blend.from.isValid() || !blend.to.isValid()) {
        throw std::invalid_argument("An image blend needs a texture to blend from and one to blend to.");
    }

    if (!state->accepts(order)) {
        return;
    }

    state->requireReadable(blend.to.getResource().get());
    state->retain(blend.from);
    state->retain(blend.to);
    DrawItem2D& item = state->addItem(Program2D::ImageBlend, order, blend.from.getResource().get(), blend.area.getBottom());
    item.first = static_cast<std::uint32_t>(state->blends.size());
    item.count = 1;
    FrameStorage2D::append(state->blends, {.blend = blend, .origin = blend.area.getMin(), .rows = {blend.area.width, 0.0F}, .columns = {0.0F, blend.area.height}});
}

void Renderer2D::drawLight(const lighting2d::Light2D& light) {
    if (!state->getCanvas().isLit()) {
        throw std::logic_error("Lights can only be drawn in a lit canvas, a world or render target canvas with ambient light.");
    }

    if (!state->transforms.empty()) {
        throw std::logic_error("Lights take the coordinates of the canvas. Draw them outside \"pushTransform\".");
    }

    light.validate();

    if (!light.visible) {
        return;
    }

    if (light.texture.isValid()) {
        state->retain(light.texture);
    }

    FrameStorage2D::append(state->lights, {.light = light});
    ++state->stats.lights;
}

void Renderer2D::drawLightBuffer(const LightBuffer2D& lights) {
    if (!state->getCanvas().isLit()) {
        throw std::logic_error("Lights can only be drawn in a lit canvas, a world or render target canvas with ambient light.");
    }

    if (!state->transforms.empty()) {
        throw std::logic_error("Lights take the coordinates of the canvas. Draw them outside \"pushTransform\".");
    }

    lights.light.validate();
    if (lights.light.type == lighting2d::Light2D::Type::Directional || lights.light.castsShadows) {
        throw std::invalid_argument("The lights of a light buffer are point or spot lights without shadows, since a canvas places directional lights and shadows for each light it draws.");
    }

    requireUsage(lights.lights, &graphics::Buffer::Usage::vertex, "light records", "vertex");
    requireRecord(lights.arguments, lights.offset, gpu::Device::kDrawArgumentsSize);
    if (!lights.light.visible) {
        return;
    }

    if (lights.light.texture.isValid()) {
        state->retain(lights.light.texture);
    }

    const std::int32_t draw = addBufferDraw(lights.lights, {}, lights.arguments, lights.offset);
    FrameStorage2D::append(state->lights, {.light = lights.light, .bufferDraw = draw});
}

void Renderer2D::drawOccluder(const lighting2d::Occluder2D& occluder) {
    if (!state->getCanvas().isLit()) {
        throw std::logic_error("Occluders can only be drawn in a lit canvas, a world or render target canvas with ambient light.");
    }

    if (!state->transforms.empty()) {
        throw std::logic_error("Occluders take the coordinates of the canvas. Draw them outside \"pushTransform\".");
    }

    occluder.validate();
    FrameStorage2D::reserveFor(state->segments, state->segments.size() + lighting2d::ShadowMap2D::getSegmentCount(occluder));
    lighting2d::ShadowMap2D::appendSegments(occluder, state->segments);
    ++state->stats.occluders;
}

void Renderer2D::drawMetaballs(std::span<const math::Vec2> points, float radius, const MetaballStyle& style, const DrawOrder2D& order) {
    if (!(radius > 0.0F && std::isfinite(radius))) {
        throw std::invalid_argument("A metaball radius must be positive.");
    }

    if (!(style.threshold > 0.0F && style.threshold < 1.0F)) {
        throw std::invalid_argument("A metaball threshold must be between 0 and 1.");
    }

    if (!(style.outlineWidth >= 0.0F && style.threshold + style.outlineWidth < 1.0F)) {
        throw std::invalid_argument("A metaball outline width must be zero or more and keep the threshold plus the width below 1.");
    }

    if (points.empty() || !state->accepts(order)) {
        return;
    }

    // Every point splats one soft circle whose kernel reaches the threshold of 0.5 at the radius.
    const float reach = radius * kMetaballReach;
    math::Rect2D area = math::Rect2D::fromCenter(points.front(), math::Vec2{});
    for (const math::Vec2 point : points) {
        area = area.merged(math::Rect2D::fromCenter(point, {reach * 2.0F, reach * 2.0F}));
    }

    // The item goes first, so a draw it rejects leaves no field behind.
    DrawItem2D& item = state->addItem(Program2D::Metaball, order, state->metaball.getResource().get(), area.getBottom());
    item.first = static_cast<std::uint32_t>(state->metaballs.size());
    item.count = 1;
    state->retain(state->metaball);

    const graphics::TextureResource& kernel = *state->metaball.getResource();
    const auto first = static_cast<std::uint32_t>(state->splats.size());

    FrameStorage2D::reserveFor(state->splats, state->splats.size() + points.size());
    for (const math::Vec2 point : points) {
        state->splats.push_back(GpuInstance2D::make(kernel, {.position = point, .size = {reach * 2.0F, reach * 2.0F}}));
    }

    FrameStorage2D::append(state->metaballs, {.first = first, .count = static_cast<std::uint32_t>(points.size()), .area = area, .transform = state->transform, .style = style});
}

void Renderer2D::drawDistanceField(const DistanceField2D& field, const DistanceFieldStyle& style, const DrawOrder2D& order) {
    if (!(style.outlineWidth >= 0.0F && std::isfinite(style.outlineWidth) && style.glowRadius >= 0.0F && std::isfinite(style.glowRadius))) {
        throw std::invalid_argument("The outline width and the glow radius of a distance field draw must be zero or more.");
    }

    if (!(style.softness > 0.0F && std::isfinite(style.softness))) {
        throw std::invalid_argument("The softness of the shadows of a distance field draw must be positive.");
    }

    math::ColorCheck::check(style.fill, "fill", "a distance field draw");
    math::ColorCheck::check(style.outlineColor, "outlineColor", "a distance field draw");
    math::ColorCheck::check(style.glowColor, "glowColor", "a distance field draw");
    math::ColorCheck::check(style.shadowColor, "shadowColor", "a distance field draw");

    const graphics::Texture& texture = field.getTexture();
    if (!texture.isValid()) {
        throw std::logic_error("A distance field draws once its texture is on the device. Upload the field after it builds.");
    }

    if (!state->accepts(order)) {
        return;
    }

    const Program2D program = style.light ? Program2D::ShadowedDistanceField : Program2D::DistanceField;
    state->retain(texture);
    DrawItem2D& item = state->addItem(program, order, texture.getResource().get(), field.getArea().getBottom());
    item.first = static_cast<std::uint32_t>(state->distanceFields.size());
    item.count = 1;
    FrameStorage2D::append(state->distanceFields, {.area = field.getArea(), .cellSize = field.getCellSize(), .style = style});
}

void Renderer2D::drawRect(const math::Rect2D& rect, math::Color color, const DrawOrder2D& order) {
    if (!state->accepts(order)) {
        return;
    }

    const GpuInstance2D gpu = GpuInstance2D::make(*state->white.getResource(), {.position = rect.getMin(), .size = rect.getSize(), .pivot = {}, .color = color});
    state->addInstances(Program2D::Sprite, order, state->white, std::span(&gpu, 1), rect.getBottom());
}

// The outline is one closed stroke along the middle of its band inside the rectangle, whose corners meet in miters, so a y-sorted canvas keeps it together. A band that fills the rectangle is one wide line along its longer side.
void Renderer2D::drawRectOutline(const math::Rect2D& rect, float thickness, math::Color color, const DrawOrder2D& order) {
    if (!(thickness > 0.0F && rect.width > 0.0F && rect.height > 0.0F)) {
        return;
    }

    const math::Vec2 center = rect.getCenter();
    if (thickness * 2.0F >= std::min(rect.width, rect.height)) {
        const bool wide = rect.width >= rect.height;
        const std::array<math::Vec2, 2> line{wide ? math::Vec2{rect.getLeft(), center.y} : math::Vec2{center.x, rect.getTop()}, wide ? math::Vec2{rect.getRight(), center.y} : math::Vec2{center.x, rect.getBottom()}};
        drawStroke(line, {.width = wide ? rect.height : rect.width, .color = color}, order);
        return;
    }

    const float inset = thickness * 0.5F;
    const std::array<math::Vec2, 4> corners{math::Vec2{rect.getLeft() + inset, rect.getTop() + inset}, math::Vec2{rect.getRight() - inset, rect.getTop() + inset}, math::Vec2{rect.getRight() - inset, rect.getBottom() - inset}, math::Vec2{rect.getLeft() + inset, rect.getBottom() - inset}};
    drawStroke(corners, {.width = thickness, .color = color, .closed = true}, order);
}

void Renderer2D::drawLine(math::Vec2 from, math::Vec2 to, float thickness, math::Color color, const DrawOrder2D& order) {
    const std::array<math::Vec2, 2> points{from, to};
    drawPolyline(points, thickness, color, false, order);
}

// A polyline is one stroke whose segments meet in miters, which turn into bevels past the miter limit, so its edges fade like the edges of strokes and a translucent polyline covers every pixel once.
void Renderer2D::drawPolyline(std::span<const math::Vec2> points, float thickness, math::Color color, bool closed, const DrawOrder2D& order) {
    if (thickness > 0.0F) {
        drawStroke(points, {.width = thickness, .color = color, .closed = closed}, order);
    }
}

void Renderer2D::drawCircle(math::Vec2 center, float radius, math::Color color, const DrawOrder2D& order) {
    if (radius > 0.0F) {
        drawShape({.bounds = math::Rect2D::fromCenter(center, {radius * 2.0F, radius * 2.0F}), .radii = {radius, radius, radius, radius}, .color = color}, order);
    }
}

void Renderer2D::drawEllipse(math::Vec2 center, math::Vec2 radii, math::Color color, const DrawOrder2D& order) {
    if (radii.x > 0.0F && radii.y > 0.0F) {
        drawShape({.kind = Shape2D::Kind::Ellipse, .bounds = math::Rect2D::fromCenter(center, radii * 2.0F), .color = color}, order);
    }
}

void Renderer2D::drawRing(math::Vec2 center, float radius, float thickness, math::Color color, const DrawOrder2D& order) {
    drawArc(center, radius, thickness, 0.0F, math::Math::kTau, color, order);
}

// The band of a ring is the border of the circle around its outer edge, inside a clear fill.
void Renderer2D::drawArc(math::Vec2 center, float radius, float thickness, float startAngle, float endAngle, math::Color color, const DrawOrder2D& order) {
    const float outer = radius + thickness * 0.5F;
    if (!(thickness > 0.0F && outer > 0.0F)) {
        return;
    }

    const Shape2D band{
        .bounds = math::Rect2D::fromCenter(center, {outer * 2.0F, outer * 2.0F}),
        .radii = {outer, outer, outer, outer},
        .startAngle = std::min(startAngle, endAngle),
        .sweep = std::fabs(endAngle - startAngle),
        .color = math::Color::transparent(),
        .borderWidth = thickness,
        .borderColor = color,
    };
    drawShape(band, order);
}

void Renderer2D::drawShape(const Shape2D& shape, const DrawOrder2D& order) {
    const bool measured = std::ranges::all_of(shape.radii, [](float radius) { return radius >= 0.0F; }) && shape.borderWidth >= 0.0F && shape.softness >= 0.0F;
    if (!measured) {
        throw std::invalid_argument("A shape needs corner radii, a border width and a softness of zero or more.");
    }

    if (!(shape.bounds.width > 0.0F && shape.bounds.height > 0.0F && state->accepts(order))) {
        return;
    }

    if (shape.polygon) {
        PolygonPainter2D(*this, *state).drawShape(shape, order);
    } else {
        state->addShape(shape, order);
    }
}

void Renderer2D::drawBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order) {
    BoxInstance2D::check(box);
    if (order.material.isValid()) {
        throw std::invalid_argument("A box draws with the programs of the renderer and takes no material. Draw a shape with the material instead.");
    }

    if (order.distortion > 0.0F) {
        throw std::invalid_argument("A box draws no distortion. Draw a shape with the distortion instead.");
    }

    if (!(rect.width > 0.0F && rect.height > 0.0F && state->accepts(order))) {
        return;
    }

    if (box.polygon) {
        PolygonPainter2D(*this, *state).drawBox(rect, box, order);
    } else {
        state->addBox(rect, box, order);
    }
}

void Renderer2D::drawGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order) {
    const bool measured = std::ranges::all_of(shape.radii, [](float radius) { return radius >= 0.0F; }) && shape.borderWidth >= 0.0F && shape.softness >= 0.0F;
    if (!measured) {
        throw std::invalid_argument("A glass needs corner radii, a border width and a softness of zero or more.");
    }

    if (shape.texture.isValid()) {
        throw std::invalid_argument("A glass shows the image behind it, so its shape takes no texture.");
    }

    if (glass.blurMap) {
        checkBlurMap(*glass.blurMap);
    }

    if (!(glass.blur >= 0.0F && glass.saturation >= 0.0F && glass.brightness >= 0.0F && glass.rimWidth >= 0.0F && glass.refraction >= 0.0F)) {
        throw std::invalid_argument("A glass needs a blur, a saturation, a brightness, a rim width and a refraction of zero or more.");
    }

    if (!(glass.rim >= 0.0F && glass.rim <= 1.0F)) {
        throw std::invalid_argument("A glass needs a rim from 0 to 1.");
    }

    if (!(shape.bounds.width > 0.0F && shape.bounds.height > 0.0F && state->accepts(order))) {
        return;
    }

    if (shape.polygon) {
        PolygonPainter2D(*this, *state).drawGlass(shape, glass, order);
    } else {
        state->addGlass(shape, glass, order);
    }
}

void Renderer2D::drawPoints(std::span<const math::Vec2> points, float radius, std::span<const math::Color> colors, const DrawOrder2D& order) {
    if (colors.size() != 1 && colors.size() != points.size()) {
        throw std::invalid_argument(std::format("Points take one color, or one for each of their {} points.", points.size()));
    }

    if (points.empty() || !(radius > 0.0F) || !state->accepts(order)) {
        return;
    }

    const float margin = state->getPixelSize();
    std::vector<GpuInstance2D>& dots = state->scratchInstances;
    dots.clear();
    FrameStorage2D::reserveFor(dots, points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        const Shape2D dot{.bounds = math::Rect2D::fromCenter(points[index], {radius * 2.0F, radius * 2.0F}), .radii = {radius, radius, radius, radius}, .color = colors[colors.size() == 1 ? 0 : index]};
        dots.push_back(GpuInstance2D::makeShape(dot, margin));
    }

    state->addInstances(Program2D::Shape, order, state->white, dots, lowestPoint(points) + radius);
}

void Renderer2D::drawPolygon(std::span<const math::Vec2> points, math::Color color, const DrawOrder2D& order) {
    const std::array<std::uint32_t, 1> counts{static_cast<std::uint32_t>(points.size())};
    drawPolygon(points, counts, color, order);
}

// The outlines of a shape follow each other in storage the renderer keeps, so a shape drawn every frame allocates nothing once it has grown.
void Renderer2D::drawPolygon(std::span<const std::vector<math::Vec2>> shape, math::Color color, const DrawOrder2D& order) {
    std::vector<math::Vec2>& points = state->polygonPoints;
    std::vector<std::uint32_t>& counts = state->polygonCounts;
    points.clear();
    counts.clear();
    FrameStorage2D::reserveFor(counts, shape.size());
    for (const std::vector<math::Vec2>& outline : shape) {
        FrameStorage2D::reserveFor(points, points.size() + outline.size());
        points.insert(points.end(), outline.begin(), outline.end());
        counts.push_back(static_cast<std::uint32_t>(outline.size()));
    }

    drawPolygon(points, counts, color, order);
}

void Renderer2D::drawPolygon(std::span<const math::Vec2> points, std::span<const std::uint32_t> counts, math::Color color, const DrawOrder2D& order) {
    const std::uint64_t counted = std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
    if (counted != points.size()) {
        throw std::invalid_argument(std::format("The outlines of a polygon count {} points, and it has {}.", counted, points.size()));
    }

    if (!state->accepts(order)) {
        return;
    }

    PolygonMesh2D& polygon = state->polygons;
    polygon.build(points, counts, color.toRgba8(), state->getPixelSize(), EdgeColor2D(order.blend));
    state->addMesh(state->white, polygon.getVertices(), polygon.getIndices(), order);
}

float Renderer2D::getLeastScale(const math::Transform2D& transform) noexcept {
    return std::min(std::hypot(transform.a, transform.b), std::hypot(transform.c, transform.d));
}

// A path builds its triangles in its own units, where a pixel of the destination spans the pixel of the canvas over the scale of the transform.
void Renderer2D::fillPath(const Path2D& path, const Path2D::Fill& fill, const PathDraw& draw) {
    const float scale = getLeastScale(draw.transform);
    if (path.empty() || !(scale > 0.0F && std::isfinite(scale)) || !state->accepts(draw.order) || !state->coversPixels()) {
        return;
    }

    PathTessellation2D& tessellation = path.getTessellation();
    const std::uint64_t built = tessellation.getBuildCount();
    const PathTessellation2D::Triangles& triangles = tessellation.getFill(path, fill.rule, state->getPixelSize() / scale, state->polygons);
    state->stats.pathBuilds += static_cast<std::size_t>(tessellation.getBuildCount() - built);
    state->addTintedMesh(fill.texture.isValid() ? fill.texture : state->white, triangles.vertices, triangles.indices, fill.color, draw.transform, draw.order);
}

void Renderer2D::strokePath(const Path2D& path, const Stroke2D& stroke, const PathDraw& draw) {
    const float scale = getLeastScale(draw.transform);
    if (path.empty() || !(scale > 0.0F && std::isfinite(scale)) || !state->accepts(draw.order) || !state->coversPixels()) {
        return;
    }

    const graphics::Texture& used = stroke.texture.isValid() ? stroke.texture : state->white;
    PathTessellation2D& tessellation = path.getTessellation();
    const std::uint64_t built = tessellation.getBuildCount();
    const PathTessellation2D::Triangles& triangles = tessellation.getStroke(path, stroke, state->getPixelSize() / scale, used.getSize(), state->strokes);
    state->stats.pathBuilds += static_cast<std::size_t>(tessellation.getBuildCount() - built);
    state->addTintedMesh(used, triangles.vertices, triangles.indices, stroke.color, draw.transform, draw.order);
}

core::Connection Renderer2D::addCanvasOverlay(CanvasOverlay overlay, core::Lifetime owner) {
    return state->overlays.connect(std::move(overlay), {.owner = std::move(owner)});
}

const Renderer2D::CanvasOptions& Renderer2D::getCanvasOptions() const {
    return state->getCanvas().options;
}

Renderer2D::CanvasKind Renderer2D::getCanvasKind() const {
    return state->getCanvas().kind;
}

// The canvas of a group shares the view and the options of the canvas it draws over, without a clear color, lighting or post-processing, and renders into an image of the frame with the pixels of its pass and the range of that canvas.
void Renderer2D::openGroup(GroupScope2D scope) {
    const Canvas2D& parent = state->getCanvas();
    Canvas2D next{.kind = Canvas2D::Kind::Target, .options = parent.options, .viewSize = parent.viewSize, .view = parent.view, .group = true};
    next.options.clear = math::Color::transparent();
    next.options.ambientLight.reset();
    next.options.postProcess.reset();
    const math::Vec2 pass = state->getPassRect(parent).getSize();
    scope.image = state->groupImages.size();
    next.groupImage = scope.image;
    FrameStorage2D::append(state->groupImages, {.pass = pass, .part = {0.0F, 0.0F, pass.x, pass.y}, .size = pass});

    // Draws that cover no pixel, such as those of a panel that grows from nothing, leave the blurs of the filter nothing to spread.
    if (!scope.filter.isEmpty() && !state->coversPixels()) {
        scope.filter.dropBlurs();
    }

    // The drop shadow falls under the blurred image, so its blur adds to the blur of the group as two Gaussian blurs do.
    const float pixels = scope.filter.isEmpty() ? 0.0F : state->getPixelsPerUnit();
    next.blurPixels = scope.filter.blur * pixels;
    if (const std::optional<BlurMap2D>& map = scope.filter.blurMap; map && map->blurs()) {
        next.progressive = state->makeProgressiveBlur(*map, scope.filter.blur, map->area ? std::optional(BlurPyramid2D::place(*map->area)) : std::nullopt);
        next.blurPixels = next.progressive->getLargestRadius();
    }

    if (scope.filter.dropShadow && scope.filter.dropShadow->blur > 0.0F) {
        const float shadowBlur = scope.filter.dropShadow->blur;
        next.shadowPixels = std::sqrt(scope.filter.blur * scope.filter.blur + shadowBlur * shadowBlur) * pixels;
    }

    scope.parent = state->canvases.size() - 1;
    scope.itemStart = state->items.size();
    scope.metaballStart = state->metaballs.size();
    scope.clipStart = state->savedClips.size();
    scope.fadeEdgeStart = state->savedFadeEdges.size();
    scope.fadeMarkStart = state->savedFadeMarks.size();
    scope.layerOffsetStart = state->savedLayerOffsets.size();
    scope.layerOffset = state->layerOffset;
    FrameStorage2D::reserveFor(state->savedClips, state->savedClips.size() + state->clipStack.size());
    state->savedClips.insert(state->savedClips.end(), state->clipStack.begin(), state->clipStack.end());
    FrameStorage2D::reserveFor(state->savedFadeEdges, state->savedFadeEdges.size() + state->openFadeEdges.size());
    state->savedFadeEdges.insert(state->savedFadeEdges.end(), state->openFadeEdges.begin(), state->openFadeEdges.end());
    FrameStorage2D::reserveFor(state->savedFadeMarks, state->savedFadeMarks.size() + state->fadeMarks.size());
    state->savedFadeMarks.insert(state->savedFadeMarks.end(), state->fadeMarks.begin(), state->fadeMarks.end());
    FrameStorage2D::reserveFor(state->savedLayerOffsets, state->savedLayerOffsets.size() + state->layerOffsets.size());
    state->savedLayerOffsets.insert(state->savedLayerOffsets.end(), state->layerOffsets.begin(), state->layerOffsets.end());
    FrameStorage2D::append(state->groups, std::move(scope));
    state->openCanvas(std::move(next));
}

// The draws and metaballs of a group and of the groups inside it move ahead of those of the canvas it drew over, which keeps the draws of every canvas in one run, and its canvas moves ahead of that canvas, so its image renders first.
void Renderer2D::closeGroup() {
    const GroupScope2D& scope = state->groups.back();
    state->closeCanvas();
    std::vector<Canvas2D>& canvases = state->canvases;
    Canvas2D& parent = canvases[scope.parent];
    const std::size_t itemsBefore = scope.itemStart - parent.itemBegin;
    const std::size_t itemsMoved = state->items.size() - scope.itemStart;
    const std::size_t metaballsBefore = scope.metaballStart - parent.metaballBegin;
    const std::size_t metaballsMoved = state->metaballs.size() - scope.metaballStart;
    const auto itemBegin = state->items.begin() + static_cast<std::ptrdiff_t>(parent.itemBegin);
    std::rotate(itemBegin, itemBegin + static_cast<std::ptrdiff_t>(itemsBefore), state->items.end());
    const auto metaballBegin = state->metaballs.begin() + static_cast<std::ptrdiff_t>(parent.metaballBegin);
    std::rotate(metaballBegin, metaballBegin + static_cast<std::ptrdiff_t>(metaballsBefore), state->metaballs.end());

    for (std::size_t index = parent.itemBegin; index < state->items.size(); ++index) {
        DrawItem2D& item = state->items[index];
        if (item.program == Program2D::Metaball) {
            item.first = item.first >= scope.metaballStart ? item.first - static_cast<std::uint32_t>(metaballsBefore) : item.first + static_cast<std::uint32_t>(metaballsMoved);
        }
    }

    for (std::size_t index = scope.parent + 1; index < canvases.size(); ++index) {
        canvases[index].itemBegin -= itemsBefore;
        canvases[index].itemEnd -= itemsBefore;
        canvases[index].metaballBegin -= metaballsBefore;
        canvases[index].metaballEnd -= metaballsBefore;
    }

    parent.itemBegin += itemsMoved;
    parent.metaballBegin += metaballsMoved;
    const auto parentPlace = canvases.begin() + static_cast<std::ptrdiff_t>(scope.parent);
    std::rotate(parentPlace, parentPlace + 1, canvases.end());
    Canvas2D& moved = canvases.back();
    moved.groups += canvases.size() - 1 - scope.parent;
    if (!moved.group) {
        state->entryCanvases[moved.entry] = canvases.size() - 1;
    }

    state->clipStack.assign(state->savedClips.begin() + static_cast<std::ptrdiff_t>(scope.clipStart), state->savedClips.end());
    state->openFadeEdges.assign(state->savedFadeEdges.begin() + static_cast<std::ptrdiff_t>(scope.fadeEdgeStart), state->savedFadeEdges.end());
    state->fadeMarks.assign(state->savedFadeMarks.begin() + static_cast<std::ptrdiff_t>(scope.fadeMarkStart), state->savedFadeMarks.end());
    state->fadeClip.reset();
    state->layerOffsets.assign(state->savedLayerOffsets.begin() + static_cast<std::ptrdiff_t>(scope.layerOffsetStart), state->savedLayerOffsets.end());
    state->savedClips.resize(scope.clipStart);
    state->savedFadeEdges.resize(scope.fadeEdgeStart);
    state->savedFadeMarks.resize(scope.fadeMarkStart);
    state->savedLayerOffsets.resize(scope.layerOffsetStart);
    state->layerOffset = scope.layerOffset;
    state->canvasOpen = true;
}

// The drop shadow of a filter draws under the image, in the blend of plain transparency, and the image draws with its blend.
void Renderer2D::composite(const GroupScope2D& scope) {
    using Mode = graphics::BlendMode::Type;
    DrawOrder2D order = scope.order;
    const bool backdrop = graphics::BlendMode::readsBackdrop(order.blend);

    if (order.blend == Mode::Alpha || order.blend == Mode::Premultiplied) {
        order.blend = Mode::Premultiplied;
    }

    if (!state->isVisible(order)) {
        return;
    }

    const Filter2D& filter = scope.filter;
    const bool blurs = filter.blur > 0.0F || (filter.blurMap && filter.blurMap->blurs());

    // A blend that replaces what lies below and a color matrix that shows empty pixels change pixels that the group never drew, and a dither reads its mask around the pixel.
    state->groupImages[scope.image].whole = order.blend == Mode::Opaque || filter.colors.values.back() > 0.0F;
    if (scope.shape) {
        state->groupImages[*scope.shape].whole = scope.dither > 0.0F;
    }

    const BlendDraw2D::Source blurred = blurs ? BlendDraw2D::Source::Blur : BlendDraw2D::Source::Image;
    if (filter.dropShadow) {
        const Filter2D::DropShadow& shadow = *filter.dropShadow;
        const BlendDraw2D::Source source = shadow.blur > 0.0F ? BlendDraw2D::Source::Shadow : blurred;
        DrawOrder2D under = order;
        under.blend = Mode::Premultiplied;
        addComposite(scope, under, false, {.colors = filter.colors.then(getShadowMatrix(shadow.color)), .source = source, .offset = shadow.offset, .dropShadow = true});
    }

    addComposite(scope, order, backdrop, {.colors = filter.colors, .source = blurred});
}

// The image covers the view of the canvas, moved by the offset, so its corners follow the view however it turns or stretches, and it draws in the coordinates of the canvas without the transforms and tints its draws took. Plain transparency composites the premultiplied image as it is, the blends of the GPU take its colors straight, and a blend that mixes with what lies below reads a copy of it.
void Renderer2D::addComposite(const GroupScope2D& scope, const DrawOrder2D& order, bool backdrop, const CompositeLook2D& look) {
    const bool straighten = !backdrop && order.blend != graphics::BlendMode::Type::Premultiplied;
    const Canvas2D& canvas = state->getCanvas();
    const math::Transform2D inverse = canvas.view.getInverse();
    const math::Vec2 origin = inverse.apply(math::Vec2{}) + look.offset;
    const math::Vec2 rows = inverse.applyVector({canvas.viewSize.x, 0.0F});
    const math::Vec2 columns = inverse.applyVector({0.0F, canvas.viewSize.y});
    const ImageBlend2D blend{.pattern = ImageBlend2D::Pattern::Mask, .from = state->white, .to = state->white, .progress = scope.shape ? 1.0F : 0.0F, .reversed = scope.outside};
    const float bottom = std::max({origin.y, origin.y + rows.y, origin.y + columns.y, origin.y + rows.y + columns.y});
    DrawItem2D& item = state->addItem(backdrop ? Program2D::Backdrop : Program2D::ImageBlend, order, state->white.getResource().get(), bottom);
    item.key = DrawItem2D::makeKey(order, state->layerOffset, canvas.options.sort, state->listStanding.value_or(bottom));
    item.transform = {};
    item.tint = math::Color::white();
    item.first = static_cast<std::uint32_t>(state->blends.size());
    item.count = 1;
    item.features = look.colors.isIdentity() ? 0 : BlendDraw2D::kFilteredFeature;
    FrameStorage2D::append(state->blends, {.blend = blend, .origin = origin, .rows = rows, .columns = columns, .opacity = scope.opacity, .dither = scope.dither, .straighten = straighten, .colors = look.colors, .source = look.source, .dropShadow = look.dropShadow, .offset = look.offset, .group = scope.image, .shape = scope.shape});
}

// The shadow keeps the coverage of the image in its own color.
Filter2D::ColorMatrix Renderer2D::getShadowMatrix(math::Color color) noexcept {
    return {{0.0F, 0.0F, 0.0F, 0.0F, color.r, 0.0F, 0.0F, 0.0F, 0.0F, color.g, 0.0F, 0.0F, 0.0F, 0.0F, color.b, 0.0F, 0.0F, 0.0F, color.a, 0.0F}};
}

// A group with a mask draws the mask first as the shape of a mask that belongs to the group, inside a group of its own when its blur or its drop shadow must fall under the masked image, and otherwise as the one scope of the group.
void Renderer2D::beginGroup(const GroupOptions& options) {
    if (!(options.opacity >= 0.0F && options.opacity <= 1.0F)) {
        throw std::invalid_argument("A group needs an opacity from 0 to 1.");
    }

    if (!(options.dither >= 0.0F)) {
        throw std::invalid_argument("A group needs a dither of zero or more.");
    }

    if (options.mask && options.mask->gradient.has_value() == options.mask->image.isValid()) {
        throw std::invalid_argument("The mask of a group needs a gradient or an image, and only one of them.");
    }

    if (options.filter.blurMap) {
        checkBlurMap(*options.filter.blurMap);
    }

    const GroupScope2D group{.stage = GroupScope2D::Stage::Group, .opacity = options.opacity, .dither = options.dither, .order = options.order, .filter = options.filter};
    if (!options.mask) {
        openGroup(group);
        return;
    }

    const std::size_t around = state->groups.size();
    const math::Color tint = state->tint;
    const bool outside = options.mask->mode == MaskMode::Outside;
    if (options.filter.blur > 0.0F || options.filter.blurMap || options.filter.dropShadow) {
        openGroup(group);
        openGroup({.stage = GroupScope2D::Stage::MaskShape, .outside = outside, .groupMask = true, .innerMask = true});
    } else {
        GroupScope2D masked = group;
        masked.stage = GroupScope2D::Stage::MaskShape;
        masked.outside = outside;
        masked.groupMask = true;
        openGroup(masked);
    }

    // A mask that cannot draw leaves no group open and no other tint behind its error.
    try {
        drawGroupMask(*options.mask);
    } catch (...) {
        state->tint = tint;
        closeGroups(around);
        throw;
    }

    endMaskShape();
}

// The mask covers by its alpha alone, whatever the tint of the draws around it, and an image stretches over the area without the fade of the edges of a mesh, so its edges stay where its pixels end.
void Renderer2D::drawGroupMask(const GroupMask& mask) {
    static constexpr std::array<std::uint32_t, 6> kIndices{0, 1, 2, 0, 2, 3};
    const math::Color tint = state->tint;
    state->tint = math::Color::white();
    if (mask.gradient) {
        Box2D& box = state->maskBox;
        box.background.color = math::Color::transparent();
        box.background.gradient = *mask.gradient;
        drawBox(mask.area, box);
    } else {
        const math::Vec2 min = mask.area.getMin();
        const math::Vec2 max = mask.area.getMax();
        const std::array<MeshVertex2D, 4> vertices{{
            {.position = min, .uv = {0.0F, 0.0F}, .color = math::Color::white()},
            {.position = {max.x, min.y}, .uv = {1.0F, 0.0F}, .color = math::Color::white()},
            {.position = max, .uv = {1.0F, 1.0F}, .color = math::Color::white()},
            {.position = {min.x, max.y}, .uv = {0.0F, 1.0F}, .color = math::Color::white()},
        }};
        drawMesh(mask.image, vertices, kIndices, {.fadeEdges = false});
    }

    state->tint = tint;
}

// The mask of a group closes first, and the group around it after it when the mask has one.
void Renderer2D::endGroup() {
    if (state->groups.empty()) {
        throw std::logic_error("The \"endGroup\" call has no matching \"beginGroup\".");
    }

    const GroupScope2D& open = state->groups.back();
    if (open.stage == GroupScope2D::Stage::MaskContent && open.groupMask) {
        const GroupScope2D mask = open;
        closeGroup();
        state->groups.pop_back();
        composite(mask);
        if (!mask.innerMask) {
            return;
        }
    } else if (open.stage != GroupScope2D::Stage::Group) {
        throw std::logic_error("The \"endGroup\" call has no matching \"beginGroup\".");
    }

    const GroupScope2D scope = state->groups.back();
    closeGroup();
    state->groups.pop_back();
    composite(scope);
}

void Renderer2D::pushMask(const MaskOptions& options) {
    if (!(options.dither >= 0.0F)) {
        throw std::invalid_argument("A mask needs a dither of zero or more.");
    }

    openGroup({.stage = GroupScope2D::Stage::MaskShape, .dither = options.dither, .outside = options.mode == MaskMode::Outside, .order = options.order});
}

void Renderer2D::endMaskShape() {
    if (state->groups.empty() || state->groups.back().stage != GroupScope2D::Stage::MaskShape) {
        throw std::logic_error("The \"endMaskShape\" call has no matching \"pushMask\".");
    }

    GroupScope2D scope = state->groups.back();
    scope.shape = scope.image;
    closeGroup();
    state->groups.pop_back();
    scope.stage = GroupScope2D::Stage::MaskContent;
    openGroup(std::move(scope));
}

void Renderer2D::popMask() {
    if (state->groups.empty() || state->groups.back().stage != GroupScope2D::Stage::MaskContent || state->groups.back().groupMask) {
        throw std::logic_error("The \"popMask\" call has no matching \"pushMask\".");
    }

    const GroupScope2D scope = state->groups.back();
    closeGroup();
    state->groups.pop_back();
    composite(scope);
}

std::size_t Renderer2D::getOpenGroupCount() const noexcept {
    return state->groups.size();
}

void Renderer2D::closeGroups(std::size_t count) {
    while (state->groups.size() > count) {
        switch (state->groups.back().stage) {
        case GroupScope2D::Stage::Group:
            endGroup();
            break;
        case GroupScope2D::Stage::MaskShape:
            endMaskShape();
            break;
        case GroupScope2D::Stage::MaskContent:
            if (state->groups.back().groupMask) {
                endGroup();
            } else {
                popMask();
            }
            break;
        }
    }
}

// The flash of the camera covers what the canvas holds, then the overlays run, and the canvas closes even when one of them fails.
void Renderer2D::finishCanvas() {
    if (state->canvasOpen) {
        closeGroups(0);
        drawFlash();
        runOverlays();
    }

    state->closeCanvas();
}

void Renderer2D::drawFlash() {
    const math::Color flash = state->canvases.back().flash;
    if (!(flash.a > 0.0F)) {
        return;
    }

    state->canvases.back().flash = math::Color::transparent();
    state->clearPlacement();
    state->clipStack.clear();
    state->clearFades();
    state->layerOffset = 0;
    drawRect(getCanvasBounds().expanded(1.0F), flash, {.layer = std::numeric_limits<int>::max() / 2 - 1, .unshaded = true});
}

// An overlay may add or remove overlays, and they never run inside each other. The groups and masks that an overlay leaves open end with it, so none reaches the canvas after it.
void Renderer2D::runOverlays() {
    if (state->overlays.empty() || state->drawingOverlays) {
        return;
    }

    state->clearPlacement();
    state->clipStack.clear();
    state->clearFades();
    state->layerOffsets.clear();
    state->layerOffset = 0;
    state->drawingOverlays = true;
    try {
        state->overlays.emit(*this);
    } catch (...) {
        state->drawingOverlays = false;
        closeGroups(0);
        state->closeCanvas();
        throw;
    }

    state->drawingOverlays = false;
    closeGroups(0);
}

void Renderer2D::drawBounds(text::FontFamily& family, math::Color color, float labelSize) {
    const float unit = getCanvasUnitSize();
    const DrawOrder2D order{.layer = std::numeric_limits<int>::max() / 2, .unshaded = true};
    // clang-format off
    visitDrawn([&](const Drawn& drawn) {
        if (drawn.text) {
            drawRectOutline(math::Geometry2D::bounds(drawn.corners), unit, color.withAlpha(color.a * 0.6F), order);
            return;
        }

        drawPolyline(drawn.corners, unit, color, true, order);

        if (!drawn.label.empty()) {
            drawText(family, drawn.label, drawn.corners[0], {.size = labelSize * unit, .color = color, .shadowOffset = {unit, unit}, .shadowColor = math::Color::black()}, order);
        }
    });
    // clang-format on
}

// A text draw is one block, and every quad of a sprite draw is a sprite of its own, named on its first quad or when it is the only one.
void Renderer2D::visitDrawn(const DrawnVisitor& visitor) const {
    const Canvas2D& canvas = state->getCanvas();
    const std::size_t end = state->items.size();
    for (std::size_t index = canvas.itemBegin; index < end; ++index) {
        const DrawItem2D item = state->items[index];
        const bool sprite = item.program == Program2D::Sprite || item.program == Program2D::Recolor || item.program == Program2D::Effect || item.program == Program2D::Batch;
        const bool text = item.program == Program2D::Text || item.program == Program2D::PlainText || item.program == Program2D::GradientText;
        if ((!sprite && !text) || item.distortion || item.texture == state->white.getResource().get()) {
            continue;
        }

        const math::Transform2D& placed = item.transform;
        if (item.batch != nullptr) {
            const math::Rect2D& bounds = item.batch->bounds;
            visitor({.corners = {placed.apply(bounds.getMin()), placed.apply({bounds.getRight(), bounds.y}), placed.apply(bounds.getMax()), placed.apply({bounds.x, bounds.getBottom()})}});
            continue;
        }

        const std::size_t stride = item.program == Program2D::Recolor || item.program == Program2D::Effect || item.program == Program2D::Batch ? 2 : 1;

        if (text) {
            const std::size_t step = item.program == Program2D::GradientText ? 2 : 1;
            math::Rect2D block = math::Rect2D::fromCenter(math::Vec2{state->instances[item.first].position[0], state->instances[item.first].position[1]}, {});
            for (std::size_t quad = item.first; quad < item.first + item.count; quad += step) {
                block = block.merged(math::Geometry2D::bounds(state->instances[quad].getCorners()));
            }

            visitor({.corners = {placed.apply(block.getMin()), placed.apply({block.getRight(), block.y}), placed.apply(block.getMax()), placed.apply({block.x, block.getBottom()})}, .text = true});
            continue;
        }

        for (std::size_t quad = item.first; quad < item.first + item.count; quad += stride) {
            const bool named = quad == item.first || item.count == stride;
            const std::size_t texture = item.program == Program2D::Batch ? state->instances[quad + 1].getDataTexture() : 0;
            const graphics::TextureResource* drawn = texture == 0 ? item.texture : state->shades[item.shade].batchTextures[texture - 1];
            std::array<math::Vec2, 4> corners = state->instances[quad].getCorners();
            for (math::Vec2& corner : corners) {
                corner = placed.apply(corner);
            }

            visitor({.corners = corners, .label = named ? std::string_view(drawn->getLabel()) : std::string_view()});
        }
    }
}

void Renderer2D::setPicking(debug::Picking* value) noexcept {
    picking = value;
}

// A canvas reaches the screen at its area of the visible rectangle, so the view of the canvas and the place of that area take its coordinates to the design units of the screen.
bool Renderer2D::ScreenPlacement::covers(math::Vec2 point) const {
    return area.contains(point) && (!clip || clip->contains(canvas.getInverse().apply(point)));
}

std::optional<Renderer2D::ScreenPlacement> Renderer2D::getScreenPlacement() const {
    static_cast<void>(state->getCanvas());
    const std::size_t index = state->groups.empty() ? state->canvases.size() - 1 : state->groups.front().parent;
    const Canvas2D& canvas = state->canvases[index];
    if (canvas.kind == Canvas2D::Kind::Target || canvas.capture != 0 || !state->transformShows || !canvas.view.isInvertible()) {
        return std::nullopt;
    }

    const math::Rect2D& visible = state->visibleRect;
    const math::Rect2D area{visible.x + canvas.frame.x * visible.width, visible.y + canvas.frame.y * visible.height, canvas.frame.width * visible.width, canvas.frame.height * visible.height};
    const math::Transform2D toScreen = math::Transform2D::translation(area.getMin()) * canvas.view;
    ScreenPlacement placement{.canvas = toScreen, .draws = toScreen * state->transform, .pixelsPerUnit = state->getPixelsPerUnit(), .area = area, .order = canvas.options.order, .index = index, .sort = canvas.options.sort, .layerOffset = state->layerOffset};

    // The clips of one stack hold those under them, and the canvases that the open groups draw over keep stacks of their own.
    // clang-format off
    const auto cut = [this, &placement](std::span<const std::uint32_t> stack) {
        if (!stack.empty()) {
            const math::Rect2D& clip = state->clips[stack.back() - 1U];
            placement.clip = placement.clip ? placement.clip->intersection(clip) : clip;
        }
    };
    // clang-format on
    const std::span<const std::uint32_t> saved(state->savedClips);
    for (std::size_t group = 0; group < state->groups.size(); ++group) {
        const std::size_t first = state->groups[group].clipStart;
        const std::size_t end = group + 1 < state->groups.size() ? state->groups[group + 1].clipStart : saved.size();
        cut(saved.subspan(first, end - first));
    }

    cut(state->clipStack);
    return placement;
}

void Renderer2D::offerPick(const debug::Picking::Tag& tag, const debug::Picking::Placement& placement, int layer) {
    static_cast<void>(state->getCanvas());
    if (!isPicking()) {
        return;
    }

    const std::optional<ScreenPlacement> screen = getScreenPlacement();
    if (!screen) {
        return;
    }

    debug::Picking::Placement onScreen = placement;
    onScreen.frame = screen->draws * placement.frame;
    for (math::Vec2& corner : onScreen.outline) {
        corner = screen->draws.apply(corner);
    }

    picking->offer(tag, onScreen, {.canvasOrder = screen->order, .canvas = screen->index, .layer = layer + screen->layerOffset});
}

// A clip through a mask also clips the image of the mask to the bounds of its shape, so the image covers only those pixels as it draws.
void Renderer2D::pushClip(const math::Rect2D& rect, float radius) {
    openClip(rect, radius, {});
}

void Renderer2D::openClip(const math::Rect2D& rect, float radius, const DrawOrder2D& order) {
    static_cast<void>(state->getCanvas());
    if (!(radius >= 0.0F)) {
        throw std::invalid_argument("A clip needs a corner radius of zero or more.");
    }

    const math::Transform2D& transform = state->transform;
    const std::array<math::Vec2, 4> corners{transform.apply(rect.getMin()), transform.apply({rect.getRight(), rect.y}), transform.apply(rect.getMax()), transform.apply({rect.x, rect.getBottom()})};
    const math::Rect2D bounds = math::Geometry2D::bounds(corners);
    const bool upright = transform.b == 0.0F && transform.c == 0.0F;
    if (upright && radius == 0.0F) {
        openScissor(bounds);
        FrameStorage2D::append(state->openClips, {.masked = false, .depth = state->groups.size()});
        return;
    }

    openScissor(bounds.expanded(state->getCanvasPixelSize()));
    FrameStorage2D::append(state->openClips, {.masked = true, .depth = state->groups.size()});
    pushMask({.order = order});

    // The shape of the mask covers by its coverage alone, whatever the tint of the draws around it.
    const math::Color tint = state->tint;
    state->tint = math::Color::white();
    drawShape({.bounds = rect, .radii = {radius, radius, radius, radius}, .color = math::Color::white()});
    state->tint = tint;
    endMaskShape();
}

void Renderer2D::openScissor(const math::Rect2D& rect) {
    math::Rect2D clip = rect;
    if (!state->clipStack.empty()) {
        clip = clip.intersection(state->clips[state->clipStack.back() - 1U]);
    }

    // Draws clipped to the same rectangle one after the other share its index, so they can share a draw call.
    if (state->clips.empty() || !(state->clips.back() == clip)) {
        FrameStorage2D::append(state->clips, clip);
    }

    FrameStorage2D::append(state->clipStack, static_cast<std::uint32_t>(state->clips.size()));
}

void Renderer2D::popClip() {
    if (state->openClips.empty()) {
        throw std::logic_error("The \"popClip\" call has no matching \"pushClip\".");
    }

    const RendererState2D::OpenClip clip = state->openClips.back();
    const std::size_t inside = clip.masked ? clip.depth + 1 : clip.depth;
    const bool closes = state->groups.size() == inside && (!clip.masked || state->groups.back().stage == GroupScope2D::Stage::MaskContent);
    if (!closes) {
        throw std::logic_error("The \"popClip\" call would close a clip while a group or mask that began inside it is open. Close them first.");
    }

    state->openClips.pop_back();
    if (clip.masked) {
        popMask();
    }

    state->clipStack.pop_back();
}

void Renderer2D::pushTransform(const math::Transform2D& transform) {
    static_cast<void>(state->getCanvas());
    FrameStorage2D::append(state->transforms, state->transform);
    state->place(state->transform * transform);
}

void Renderer2D::popTransform() {
    if (state->transforms.empty()) {
        throw std::logic_error("The \"popTransform\" call has no matching \"pushTransform\".");
    }

    state->place(state->transforms.back());
    state->transforms.pop_back();
}

void Renderer2D::pushTint(math::Color tint) {
    static_cast<void>(state->getCanvas());
    FrameStorage2D::append(state->tints, state->tint);
    state->tint = state->tint * tint;
}

void Renderer2D::popTint() {
    if (state->tints.empty()) {
        throw std::logic_error("The \"popTint\" call has no matching \"pushTint\".");
    }

    state->tint = state->tints.back();
    state->tints.pop_back();
}

void Renderer2D::pushFade(const math::Rect2D& rect, const Fade& fade) {
    static_cast<void>(state->getCanvas());
    state->pushFade(rect, fade);
}

void Renderer2D::popFade() {
    state->popFade();
}

void Renderer2D::pushLayerOffset(int offset) {
    static_cast<void>(state->getCanvas());
    FrameStorage2D::append(state->layerOffsets, state->layerOffset);
    state->layerOffset += offset;
}

void Renderer2D::popLayerOffset() {
    if (state->layerOffsets.empty()) {
        throw std::logic_error("The \"popLayerOffset\" call has no matching \"pushLayerOffset\".");
    }

    state->layerOffset = state->layerOffsets.back();
    state->layerOffsets.pop_back();
}

StaticSpriteBatch2D Renderer2D::createStaticBatch(const graphics::Texture& texture, std::span<const SpriteInstance2D> sprites) {
    requireRunning();
    if (!texture.isValid() || sprites.empty()) {
        throw std::invalid_argument("A static batch needs a texture and at least one sprite.");
    }

    std::vector<GpuInstance2D> packed(sprites.size());
    math::Rect2D bounds = math::Rect2D::fromCenter(sprites.front().position, math::Vec2{});
    for (std::size_t index = 0; index < sprites.size(); ++index) {
        packed[index] = GpuInstance2D::make(*texture.getResource(), sprites[index]);
        bounds = bounds.merged(packed[index].getBounds());
    }

    auto resource = std::make_shared<StaticBatchResource2D>();
    resource->buffer = state->device.makeBuffer({.data = std::as_bytes(std::span(packed)), .usage = {.vertex = true}, .label = "haylen-static-batch"});
    resource->count = sprites.size();
    resource->tracked.setBytes(packed.size() * sizeof(GpuInstance2D));
    resource->texture = texture;
    resource->bounds = bounds;
    return StaticSpriteBatch2D(std::move(resource));
}

const graphics::Texture& Renderer2D::getLightTexture() const noexcept {
    return state->light;
}

bool Renderer2D::isHdrLighting() const noexcept {
    return state->lightFormat == gpu::Device::PixelFormat::Rgba16Float;
}

void Renderer2D::setDebugView(DebugView2D value) noexcept {
    state->debugView = value;
}

DebugView2D Renderer2D::getDebugView() const noexcept {
    return state->debugView;
}

const Renderer2D::Stats& Renderer2D::getStats() const noexcept {
    return state->stats;
}

std::uint64_t Renderer2D::getFrame() const noexcept {
    return state->frame;
}

void Renderer2D::reportStats(debug::Counters& counters) const {
    const Stats& stats = state->stats;
    counters.add("canvases", "Canvases", stats.canvases);
    counters.add("passes", "Passes", stats.passes);
    counters.add("drawCalls", "Draw calls", stats.drawCalls);
    counters.add("sprites", "Sprites", stats.sprites);
    counters.add("instances", "Instances", stats.instances);
    counters.add("vertices", "Vertices", stats.vertices);
    counters.add("indices", "Indices", stats.indices);
    counters.add("pathBuilds", "Path builds", stats.pathBuilds);
    counters.add("lights", "Lights", stats.lights);
    counters.add("occluders", "Occluders", stats.occluders);
    counters.add("shadows", "Shadow maps", stats.shadows);
    counters.add("textureSwitches", "Texture switches", stats.textureSwitches);
    counters.add("uploadedBytes", "Uploaded bytes", stats.uploadedBytes, debug::Counters::Unit::Bytes);
}

math::Rect2D Renderer2D::getCanvasBounds() const noexcept {
    return state->canvasOpen ? state->canvases.back().getWorldBounds() : math::Rect2D{};
}

// The clips lie in the coordinates of the canvas, so the transform turns what is left of the canvas inside them into the coordinates of the draws.
math::Rect2D Renderer2D::getDrawBounds() const noexcept {
    math::Rect2D shown = getCanvasBounds();
    if (!state->clipStack.empty()) {
        shown = shown.intersection(state->clips[state->clipStack.back() - 1U]);
    }

    if (shown.isEmpty() || !state->transformShows) {
        return {};
    }

    const math::Transform2D inverse = state->transform.getInverse();
    const std::array<math::Vec2, 4> corners{inverse.apply(shown.getMin()), inverse.apply({shown.getRight(), shown.y}), inverse.apply(shown.getMax()), inverse.apply({shown.x, shown.getBottom()})};
    return math::Geometry2D::bounds(corners);
}

float Renderer2D::getCanvasUnitSize() const {
    const Canvas2D& canvas = state->getCanvas();
    return 1.0F / std::sqrt(std::fabs(canvas.view.getDeterminant()));
}

float Renderer2D::getPixelSize() const {
    return state->getPixelSize();
}

bool Renderer2D::isCanvasLit() const {
    return state->getCanvas().isLit();
}

} // namespace haylen::graphics2d
