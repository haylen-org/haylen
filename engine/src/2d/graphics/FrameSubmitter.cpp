#include "2d/graphics/FrameSubmitter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numeric>
#include <optional>

#include "2d/graphics/BoxInstance.hpp"
#include "2d/graphics/FrameStorage.hpp"
#include "2d/graphics/MaterialResource.hpp"
#include "2d/graphics/RendererState.hpp"
#include "2d/graphics/StaticBatchResource.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics2d {

const PostProcess FrameSubmitter::kNoPostProcess{};

template <typename Block> void FrameSubmitter::applyBlock(int slot, const Block& block) {
    static_assert(sizeof(VertexParams) == RendererState::kVertexBlockSize && sizeof(DrawParams) == RendererState::kDrawBlockSize && sizeof(LitParams) == RendererState::kLitBlockSize && sizeof(LightParams) == 64 && sizeof(CompositeParams) == 192 && sizeof(FilterParams) == 32 && sizeof(TurnParams) == 16);
    static_assert(sizeof(BlendVertexParams) == 112 && sizeof(BlendFragmentParams) == 160 && sizeof(BackdropVertexParams) == 96 && sizeof(BackdropFragmentParams) == 96 && sizeof(MetaballVertexParams) == 96 && sizeof(MetaballFragmentParams) == 48 && sizeof(FieldFragmentParams) == 112 && sizeof(GlassParams) == 128 && sizeof(PolygonGlassParams) == 48);
    state.getGpu().applyUniforms(slot, std::as_bytes(std::span(&block, 1)));
}

FrameSubmitter::Matrix FrameSubmitter::transformed(const Matrix& matrix, const math::Transform2D& transform) noexcept {
    Matrix result = matrix;
    for (std::size_t row = 0; row < 4; ++row) {
        result[row] = matrix[row] * transform.a + matrix[4 + row] * transform.b;
        result[4 + row] = matrix[row] * transform.c + matrix[4 + row] * transform.d;
        result[12 + row] = matrix[row] * transform.tx + matrix[4 + row] * transform.ty + matrix[12 + row];
    }

    return result;
}

FrameSubmitter::Matrix FrameSubmitter::projection(const math::Transform2D& view, math::Vec2 viewSize) noexcept {
    const float scaleX = 2.0F / viewSize.x;
    const float scaleY = -2.0F / viewSize.y;
    Matrix matrix{};
    matrix[0] = view.a * scaleX;
    matrix[1] = view.b * scaleY;
    matrix[4] = view.c * scaleX;
    matrix[5] = view.d * scaleY;
    matrix[10] = 1.0F;
    matrix[12] = view.tx * scaleX - 1.0F;
    matrix[13] = view.ty * scaleY + 1.0F;
    matrix[15] = 1.0F;
    return matrix;
}

bool FrameSubmitter::isInstanced(const DrawItem& item) noexcept {
    return (item.program == Program::Sprite || item.program == Program::Text || item.program == Program::PlainText || item.program == Program::Recolor || item.program == Program::Effect || item.program == Program::Shape || item.program == Program::Batch || item.program == Program::GradientText || item.program == Program::Box || item.program == Program::BoxShadow) && item.batch == nullptr && item.bufferDraw < 0;
}

// The vector images and the shadow atlas of the frame reach the GPU with the dynamic textures, which the composer uploads once for every renderer.
void FrameSubmitter::prepare() {
    clearFrame();
    prepareTargets();
    castShadows();
    buildCommands();
    state.vectors.stage();
    state.ramps.stage();
    if (shadowWrite) {
        composer.addImageWrite(*shadowWrite);
    }
}

void FrameSubmitter::clearFrame() noexcept {
    instanceCursor = 0;
    splatBase = 0;
    glassBase = 0;
    uploaded = {};
    commandFloor = 0;
    identity = true;
    passLayout = {};
    shadowWrite.reset();
    screenGlass = false;
}

void FrameSubmitter::prepareTargets() {
    std::size_t litCount = 0;
    std::size_t fieldCount = 0;
    std::size_t glassCount = 0;
    bool glassOnScreen = false;
    for (Canvas& canvas : state.canvases) {
        const math::Vec2 size = state.getPassRect(canvas).getSize();
        if (canvas.isComposited()) {
            canvas.litIndex = litCount++;
            canvas.uniformLighting = canvas.isLit() && takesLightsAlike(canvas);
            getLitTargets(canvas.litIndex, size, canvas);
        }

        if (canvas.hasPostMaterials()) {
            canvas.postShade = state.shades.size();
            for (const Material& material : canvas.options.postProcess->materials) {
                state.addMaterialShade(material);
            }
        }

        for (std::size_t index = canvas.metaballBegin; index < canvas.metaballEnd; ++index) {
            state.metaballs[index].field = fieldCount;
            getField(fieldCount++, size);
        }

        if (canvas.glass) {
            glassOnScreen = prepareGlass(canvas, glassCount) || glassOnScreen;
        }
    }

    // Targets past what this frame uses go back to the device, so a peak such as a transition between two lit scenes does not keep its images.
    state.litTargets.resize(litCount);
    state.fields.resize(fieldCount);
    state.glassTargets.resize(glassCount);

    screenGlass = glassOnScreen;
}

// The draws of one shade take the lights alike, and distortion draws never reach the scene. A light reaches a draw when its item mask shares a bit with the light mask of the draw and the layer of the draw lies in its range.
bool FrameSubmitter::takesLightsAlike(const Canvas& canvas) const {
    std::optional<std::uint32_t> checked;
    for (std::size_t index = canvas.itemBegin; index < canvas.itemEnd; ++index) {
        const DrawItem& item = state.items[index];
        if (item.distortion || checked == item.shade) {
            continue;
        }

        checked = item.shade;
        const Shade& shade = state.shades[item.shade];
        if (shade.material != nullptr || shade.normalMap != nullptr || shade.emission > 0.0F || shade.unshaded) {
            return false;
        }

        for (std::size_t light = canvas.lightBegin; light < canvas.lightEnd; ++light) {
            const lighting2d::Light& drawn = state.lights[light].light;
            if (drawn.affects(shade.lightMask, shade.layer) != drawn.affects(kBackgroundLightMask, kBackgroundLayer)) {
                return false;
            }
        }
    }

    return true;
}

// Destinations of one size and range share their images of glass, which the frames that draw over the same sizes and ranges keep, in the order they first appear, so the glass of a canvas of high dynamic range keeps the light behind it.
bool FrameSubmitter::prepareGlass(const Canvas& canvas, std::size_t& glassTargetsUsed) {
    const math::Vec2 size = getDestinationSize(canvas);
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    const gpu::Device::PixelFormat format = canvas.getColorFormat();
    // clang-format off
    const auto matches = [width, height, format](const GlassTargets& targets) {
        return targets.image.isValid() && targets.image.getWidth() == width && targets.image.getHeight() == height && targets.image.getTexture().getFormat() == format;
    };
    // clang-format on
    std::size_t index = 0;
    while (index < glassTargetsUsed && !matches(state.glassTargets[index])) {
        ++index;
    }

    if (index == glassTargetsUsed) {
        ++glassTargetsUsed;
        if (state.glassTargets.size() < glassTargetsUsed) {
            state.glassTargets.resize(glassTargetsUsed);
        }

        GlassTargets& targets = state.glassTargets[index];
        if (!matches(targets)) {
            targets = {};
            targets.image = createImage(width, height, graphics::Texture::Filter::Linear, format);
        }
    }

    for (std::size_t item = canvas.itemBegin; item < canvas.itemEnd; ++item) {
        if (state.items[item].program == Program::Glass) {
            state.glasses[state.items[item].first].targets = index;
        }
    }

    return !canvas.isComposited() && canvas.kind != Canvas::Kind::Target && canvas.capture == 0;
}

// A composited canvas draws into its scene, which has the size of its pass, and other canvases draw into their render target, their capture or the screen.
math::Vec2 FrameSubmitter::getDestinationSize(const Canvas& canvas) const {
    if (canvas.isComposited()) {
        return state.getPassRect(canvas).getSize();
    }

    if (canvas.kind == Canvas::Kind::Target) {
        return canvas.target.getSize();
    }

    if (canvas.capture != 0) {
        return composer.getCaptureTarget(canvas.capture).getSize();
    }

    return state.framebufferSize;
}

LitTargets& FrameSubmitter::getLitTargets(std::size_t index, math::Vec2 size, const Canvas& canvas) {
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));

    if (state.litTargets.size() <= index) {
        state.litTargets.resize(index + 1);
    }

    // A new size or format starts over, and the targets a canvas needs appear the first time it needs them. The images of colors, the scene, the emission, the backdrop, bloom, blur and the post-processing, take the color format of the canvas, while the images of data and the distortion map keep 8 bits.
    LitTargets& targets = state.litTargets[index];
    const gpu::Device::PixelFormat colors = canvas.getColorFormat();
    if (!targets.scene.isValid() || targets.scene.getWidth() != width || targets.scene.getHeight() != height || targets.scene.getTexture().getFormat() != colors) {
        targets = {};
        targets.scene = createImage(width, height, graphics::Texture::Filter::Nearest, colors);
    }

    if (canvas.isLit() && !targets.light.isValid()) {
        targets.light = state.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear}, {.colors = {state.lightFormat}});
    }

    if (canvas.isLit() && !canvas.uniformLighting && !targets.info.isValid()) {
        targets.emission = createImage(width, height, graphics::Texture::Filter::Nearest, colors);
        targets.surface = state.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Nearest});
        targets.info = state.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Nearest});
    }

    if ((canvas.hasPostMaterials() || canvas.isStaged()) && !targets.post[0].isValid()) {
        for (graphics::RenderTarget& image : targets.post) {
            image = createImage(width, height, graphics::Texture::Filter::Linear, colors);
        }
    }

    if (canvas.hasProgressiveBlur() && !targets.blurred.isValid()) {
        targets.blurred = createImage(width, height, graphics::Texture::Filter::Linear, colors);
    }

    if (canvas.distorted && !targets.distortion.isValid()) {
        targets.distortion = state.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear});
    }

    if (canvas.backdrop && !targets.backdrop.isValid()) {
        targets.backdrop = createImage(width, height, graphics::Texture::Filter::Nearest, colors);
    }

    // The blur of the distortion map, bloom and blur start at half the size, which their filters read with linear filtering, and their chains grow the smaller sizes they need when they blur.
    if (canvas.distorted && targets.distortionBlur.empty()) {
        growChain(targets.distortionBlur, 1, width, height, gpu::Device::PixelFormat::Rgba8);
    }

    for (auto [used, chain] : {std::pair{canvas.hasBloom(), &targets.bloom}, std::pair{canvas.hasBlur(), &targets.blur}}) {
        if (used && chain->empty()) {
            growChain(*chain, 1, width, height, colors);
        }
    }

    return targets;
}

// Every size of a chain is half the one before it, starting at half the size of the canvas, in the format of the image it blurs, so a chain that blurs an image of another format starts over.
void FrameSubmitter::growChain(std::vector<std::array<graphics::RenderTarget, 2>>& chain, std::size_t levels, int width, int height, gpu::Device::PixelFormat format) {
    if (!chain.empty() && chain.front()[0].getTexture().getFormat() != format) {
        chain.clear();
    }

    while (chain.size() < levels) {
        const int shift = static_cast<int>(chain.size()) + 1;
        const int levelWidth = std::max(1, width >> shift);
        const int levelHeight = std::max(1, height >> shift);
        std::array<graphics::RenderTarget, 2>& pair = chain.emplace_back();
        for (graphics::RenderTarget& image : pair) {
            image = createImage(levelWidth, levelHeight, graphics::Texture::Filter::Linear, format);
        }
    }
}

graphics::RenderTarget FrameSubmitter::createImage(int width, int height, graphics::Texture::Filter filter, gpu::Device::PixelFormat format) {
    return state.device.createRenderTarget(width, height, {.filter = filter}, {.colors = {format}});
}

// Metaball fields have half the resolution of their canvas, and linear filtering keeps their surface smooth.
const graphics::RenderTarget& FrameSubmitter::getField(std::size_t index, math::Vec2 size) {
    const int width = std::max(1, static_cast<int>(std::lround(size.x * 0.5F)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y * 0.5F)));

    if (state.fields.size() <= index) {
        state.fields.resize(index + 1);
    }

    graphics::RenderTarget& field = state.fields[index];
    if (!field.isValid() || field.getWidth() != width || field.getHeight() != height) {
        field = state.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear});
    }

    return field;
}

// Every shadowed light takes one row of the atlas, and the rows are cast in parallel from the occluders of their canvas.
void FrameSubmitter::castShadows() {
    if (state.lights.empty()) {
        return;
    }

    std::vector<std::pair<LightDraw*, const Canvas*>>& casts = state.shadowCasts;
    for (const Canvas& canvas : state.canvases) {
        for (std::size_t index = canvas.lightBegin; index < canvas.lightEnd; ++index) {
            LightDraw& draw = state.lights[index];
            if (draw.light.shadows) {
                draw.shadowRow = static_cast<int>(casts.size());
                FrameStorage::append(casts, {&draw, &canvas});
            }
        }
    }

    const std::size_t rows = std::max<std::size_t>(casts.size(), 1);
    if (state.shadowRows < static_cast<int>(rows)) {
        state.shadowRows = static_cast<int>(std::bit_ceil(static_cast<unsigned>(std::max<std::size_t>(rows, 8))));
        state.shadowImage = state.device.own(state.getGpu().makeImage({.width = lighting2d::ShadowMap::kRowTexels, .height = state.shadowRows, .format = gpu::Device::PixelFormat::R32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-shadow-atlas"}));
    }

    FrameStorage::reserveFor(state.shadowTexels, rows * lighting2d::ShadowMap::kRowTexels);
    state.shadowTexels.assign(rows * lighting2d::ShadowMap::kRowTexels, lighting2d::ShadowMap::kClear);
    // clang-format off
    state.jobs.parallelFor(0, casts.size(), 1, [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const auto& [draw, canvas] = casts[index];
            const std::span<float> row(state.shadowTexels.data() + index * lighting2d::ShadowMap::kRowTexels, lighting2d::ShadowMap::kRowTexels);
            const std::span<const lighting2d::ShadowMap::Segment> segments(state.segments.data() + canvas->segmentBegin, canvas->segmentEnd - canvas->segmentBegin);
            draw->axis = lighting2d::ShadowMap::cast(draw->light, segments, canvas->getWorldBounds(), row);
        }
    });
    // clang-format on

    // The rows of the lights of the frame go to the GPU with the dynamic textures of the frame, and the rows past them, which no light of the frame samples, keep what they held.
    const gpu::Device::Region region{0, 0, lighting2d::ShadowMap::kRowTexels, static_cast<int>(rows)};
    shadowWrite = gpu::Device::ImageWrite{.image = state.shadowImage.get(), .region = region, .pixels = std::as_bytes(std::span(state.shadowTexels))};
    state.stats.uploadedBytes += shadowWrite->pixels.size();
    state.stats.shadows = casts.size();
}

// Orders every canvas, groups compatible neighbours into commands and lays instance data out in draw order.
void FrameSubmitter::buildCommands() {
    std::vector<std::uint32_t>& order = state.itemOrder;
    std::uint32_t expected = 0;
    bool inOrder = true;

    for (Canvas& canvas : state.canvases) {
        const std::size_t drawn = canvas.itemEnd - canvas.itemBegin;
        FrameStorage::reserveFor(order, drawn);
        order.resize(drawn);
        std::iota(order.begin(), order.end(), static_cast<std::uint32_t>(canvas.itemBegin));
        // clang-format off
        std::sort(order.begin(), order.end(), [&](std::uint32_t lhs, std::uint32_t rhs) {
            const DrawItem& a = state.items[lhs];
            const DrawItem& b = state.items[rhs];
            if (a.key != b.key) {
                return a.key < b.key;
            }

            return a.sortId != b.sortId ? a.sortId < b.sortId : a.sequence < b.sequence;
        });
        // clang-format on

        canvas.sceneBegin = state.commands.size();
        appendCanvas(order, false, expected, inOrder);
        canvas.sceneEnd = state.commands.size();
        canvas.distortBegin = canvas.sceneEnd;
        if (canvas.distorted) {
            appendCanvas(order, true, expected, inOrder);
        }

        canvas.distortEnd = state.commands.size();
    }

    identity = inOrder && expected == state.instances.size();
}

// The draws of the image of a canvas and its distortion draws become separate runs of commands, which never merge across.
void FrameSubmitter::appendCanvas(const std::vector<std::uint32_t>& order, bool distortion, std::uint32_t& expected, bool& inOrder) {
    commandFloor = state.commands.size();

    for (const std::uint32_t index : order) {
        const DrawItem& item = state.items[index];
        if (item.distortion != distortion) {
            continue;
        }

        if (isInstanced(item)) {
            inOrder = inOrder && item.first == expected;
            expected = item.first + item.count;
        }

        append(item);
    }
}

void FrameSubmitter::append(const DrawItem& item) {
    Command command{.program = item.program, .blend = item.blend, .clip = item.clip, .fade = item.fade, .shade = item.shade, .texture = item.texture, .batch = item.batch, .bufferDraw = item.bufferDraw, .transform = item.transform, .tint = item.tint, .count = item.count, .cornerFirst = item.cornerFirst, .cornerCount = item.cornerCount, .features = item.features};

    if (item.bufferDraw >= 0) {
        command.first = 0;
    } else if (item.program == Program::Mesh) {
        command.first = static_cast<std::uint32_t>(state.uploadIndices.size());
        const auto first = state.indices.begin() + static_cast<std::ptrdiff_t>(item.first);
        FrameStorage::reserveFor(state.uploadIndices, state.uploadIndices.size() + item.count);
        state.uploadIndices.insert(state.uploadIndices.end(), first, first + static_cast<std::ptrdiff_t>(item.count));
    } else if (item.program == Program::Glass) {
        command.first = item.first;
        placePolygon(state.glasses[item.first]);
    } else if (item.program == Program::ImageBlend || item.program == Program::Backdrop || item.program == Program::Metaball || item.program == Program::DistanceField || item.program == Program::ShadowedDistanceField) {
        command.first = item.first;
    } else if (item.batch == nullptr) {
        command.first = static_cast<std::uint32_t>(instanceCursor);
        FrameStorage::append(state.placements, {item.first, item.count});
        instanceCursor += item.count;
    }

    // Neighbours that share state and continue each other's data become one draw call.
    if (state.commands.size() > commandFloor) {
        Command& previous = state.commands.back();
        const bool sameShade = previous.shade == command.shade || state.shades[previous.shade].matches(state.shades[command.shade]);
        const bool samePlacement = previous.transform == command.transform && previous.tint == command.tint;
        const bool sameCorners = previous.cornerFirst == command.cornerFirst && previous.cornerCount == command.cornerCount;
        const bool sameState = previous.program == command.program && previous.features == command.features && previous.blend == command.blend && previous.clip == command.clip && previous.fade == command.fade && sameShade && previous.texture == command.texture && samePlacement && sameCorners;
        const bool single = command.program == Program::ImageBlend || command.program == Program::Backdrop || command.program == Program::Metaball || command.program == Program::Glass || command.program == Program::DistanceField || command.program == Program::ShadowedDistanceField;
        const bool mergeable = !single && previous.batch == nullptr && command.batch == nullptr && previous.bufferDraw < 0 && command.bufferDraw < 0 && previous.first + previous.count == command.first;
        if (sameState && mergeable) {
            previous.count += command.count;
            return;
        }
    }

    FrameStorage::append(state.commands, command);
}

// The triangles of a glass with a polygon move into the indices of the frame as those of a mesh do, and the glass takes their place there.
void FrameSubmitter::placePolygon(GlassDraw& draw) {
    if (!draw.polygon) {
        return;
    }

    const auto first = state.indices.begin() + static_cast<std::ptrdiff_t>(draw.polygon->first);
    const auto placed = static_cast<std::uint32_t>(state.uploadIndices.size());
    FrameStorage::reserveFor(state.uploadIndices, state.uploadIndices.size() + draw.polygon->count);
    state.uploadIndices.insert(state.uploadIndices.end(), first, first + static_cast<std::ptrdiff_t>(draw.polygon->count));
    draw.polygon->first = placed;
}

// The splats of metaball fields and the shapes of glass follow the instances of the draws in the same buffer.
void FrameSubmitter::upload() {
    const std::vector<GpuInstance>* source = &state.instances;
    if (!identity) {
        FrameStorage::reserveFor(state.upload, instanceCursor);
        state.upload.resize(instanceCursor);
        std::size_t cursor = 0;
        for (const auto& [first, count] : state.placements) {
            std::copy_n(state.instances.begin() + static_cast<std::ptrdiff_t>(first), count, state.upload.begin() + static_cast<std::ptrdiff_t>(cursor));
            cursor += count;
        }

        source = &state.upload;
    }

    uploaded = *source;
    splatBase = source->size();
    glassBase = splatBase + state.splats.size();
    const std::size_t total = glassBase + state.glassInstances.size();
    if (total > 0) {
        state.ensureBuffer(state.instanceBuffer, state.instanceCapacity, total, sizeof(GpuInstance), false);
    }

    writeInstances(*source, 0);
    writeInstances(state.splats, splatBase);
    writeInstances(state.glassInstances, glassBase);
    writeBuffer(state.vertexBuffer, state.vertexCapacity, std::as_bytes(std::span(state.vertices)), sizeof(GpuVertex), false);
    writeBuffer(state.indexBuffer, state.indexCapacity, std::as_bytes(std::span(state.uploadIndices)), sizeof(std::uint32_t), true);
    writeBuffer(state.cornerBuffer, state.cornerCapacity, std::as_bytes(std::span(state.outlineStrips)), sizeof(float) * 2, false);

    // Every light takes the slot of its index, so the canvases draw their own ranges of the buffer.
    FrameStorage::reserveFor(state.lightInstances, state.lights.size());
    state.lightInstances.resize(state.lights.size());

    for (const Canvas& canvas : state.canvases) {
        const math::Rect2D bounds = canvas.getWorldBounds();
        for (std::size_t index = canvas.lightBegin; index < canvas.lightEnd; ++index) {
            state.lightInstances[index] = LightInstance::make(state.lights[index], bounds);
        }
    }

    writeBuffer(state.lightBuffer, state.lightCapacity, std::as_bytes(std::span(state.lightInstances)), sizeof(LightInstance), false);

    state.stats.instances = source->size();
    state.stats.vertices = state.vertices.size();
    state.stats.indices = state.uploadIndices.size();
}

void FrameSubmitter::writeInstances(std::span<const GpuInstance> data, std::size_t offset) {
    if (data.empty()) {
        return;
    }

    state.getGpu().writeBuffer(state.instanceBuffer.get(), offset * sizeof(GpuInstance), std::as_bytes(data));
    state.stats.uploadedBytes += data.size_bytes();
}

void FrameSubmitter::writeBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::span<const std::byte> data, std::size_t elementSize, bool indexBuffer) {
    if (data.empty()) {
        return;
    }

    state.ensureBuffer(buffer, capacity, data.size() / elementSize, elementSize, indexBuffer);
    state.getGpu().writeBuffer(buffer.get(), 0, data);
    state.stats.uploadedBytes += data.size();
}

// Passes run in the order the frame recorded them, so a capture renders once the canvases it holds have their offscreen passes, and before any later canvas that draws its texture. Captures render in the order they closed, which puts a capture inside another one before the outer one. The images of the groups of a canvas render right before it, in the debug group of the canvas.
void FrameSubmitter::renderOffscreen(std::size_t entry) {
    const std::size_t index = state.entryCanvases[entry];
    composer.pushDebugGroup("haylen-canvas2d");
    for (std::size_t place = index - state.canvases[index].groups; place <= index; ++place) {
        renderFields(state.canvases[place]);
        renderCanvasOffscreen(state.canvases[place]);
    }

    composer.popDebugGroup();
}

// Every point of a metaball draw adds its soft circle to the field, which covers the view of the canvas.
void FrameSubmitter::renderFields(const Canvas& canvas) {
    const Matrix view = projection(canvas.view, canvas.viewSize);
    const graphics::TextureResource& kernel = *state.metaball.getResource();
    for (std::size_t index = canvas.metaballBegin; index < canvas.metaballEnd; ++index) {
        const MetaballDraw& draw = state.metaballs[index];
        beginOffscreenPass(state.fields[draw.field], math::Color::transparent());
        state.getGpu().applyPipeline(state.getPipeline(Program::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Additive), PassTarget2D::Offscreen, passLayout));
        applyUniforms(transformed(view, draw.transform), graphics::BlendMode::Type::Additive, state.fields[draw.field].getSize());
        applyDraw(0, {}, getTextureForm(kernel));

        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>((splatBase + draw.first) * sizeof(GpuInstance));
        bindings.textures[RendererState::kSpriteTexture] = kernel.getImage();
        bindings.samplers[RendererState::kSpriteSampler] = kernel.getSampler();
        state.getGpu().applyBindings(bindings);
        state.getGpu().draw(0, 4, static_cast<int>(draw.count));
        ++state.stats.drawCalls;
        endPass();
    }
}

void FrameSubmitter::renderCanvasOffscreen(Canvas& canvas) {
    if (!canvas.isComposited()) {
        if (canvas.kind == Canvas::Kind::Target) {
            const math::Rect2D rect = state.getPassRect(canvas);
            beginOffscreenPass(canvas.target, canvas.options.clear.value_or(math::Color::transparent()).getPremultiplied());
            state.getGpu().applyViewport(rect);
            drawCommands(canvas, canvas.sceneBegin, canvas.sceneEnd, PassTarget2D::Offscreen, rect, &canvas.target);
            endPass();
            state.device.generateMipmaps(canvas.target);
        }

        if (canvas.group) {
            blurGroup(canvas);
        }

        return;
    }

    LitTargets& targets = state.litTargets[canvas.litIndex];
    const math::Rect2D full{0.0F, 0.0F, static_cast<float>(targets.scene.getWidth()), static_cast<float>(targets.scene.getHeight())};
    const math::Color clear = canvas.options.clear.value_or(canvas.kind == Canvas::Kind::Target ? math::Color::transparent() : composer.getClearColor()).getPremultiplied();

    // The distortion map blurs by a deviation that grows with the bend distance, so the slope the composite bends the image along stays smooth and never folds the image into copies of itself, whatever the sharp edges of the textures of the distortion draws.
    if (canvas.distortEnd > canvas.distortBegin) {
        const PostProcess& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
        beginOffscreenPass(targets.distortion, math::Color::transparent());
        drawCommands(canvas, canvas.distortBegin, canvas.distortEnd, PassTarget2D::Offscreen, full, &targets.distortion);
        endPass();
        blurInto(targets.distortion, targets.distortionBlur, -1.0F, post.distortion * kBendDeviation / BlurPyramid2D::kDeviation * full.width / std::max(canvas.viewSize.x, 1.0F));
    }

    // The draws of a canvas whose draws take the lights alike color its scene as they would without light, which is what the color image of a lit pass holds.
    if (canvas.isLit() && !canvas.uniformLighting) {
        beginLitPass(targets, clear);
        drawCommands(canvas, canvas.sceneBegin, canvas.sceneEnd, PassTarget2D::LitScene, full, &targets.scene);
        endPass();
    } else {
        beginOffscreenPass(targets.scene, clear);
        drawCommands(canvas, canvas.sceneBegin, canvas.sceneEnd, PassTarget2D::Offscreen, full, &targets.scene);
        endPass();
    }

    if (canvas.isLit()) {
        renderLights(canvas, targets);
    }

    renderPostChain(canvas, targets);

    // A render target canvas takes its finished image the way a world canvas reaches the screen.
    if (canvas.kind == Canvas::Kind::Target) {
        const math::Rect2D rect = state.getPassRect(canvas);
        beginOffscreenPass(canvas.target, clear);
        state.getGpu().applyViewport(rect);
        drawFinal(canvas, PassTarget2D::Offscreen);
        endPass();
        state.device.generateMipmaps(canvas.target);
    }
}

// Neighbouring lights that share a blend mode, a shape and whether they cast shadows draw as the instances of one call, in the order the app drew them, where only the lights with shadows take the program that reads the shadow map, and the lights of a light buffer draw as one call of their own. A canvas whose draws take the lights alike skips the lights that miss its background and lights every pixel without reading what covers it.
void FrameSubmitter::renderLights(const Canvas& canvas, const LitTargets& targets) {
    beginOffscreenPass(targets.light, *canvas.options.ambientLight);
    const Matrix matrix = projection(canvas.view, canvas.viewSize);
    const LightParams vertex{.viewProjection = matrix};
    const gpu::Device::Sampler nearest = state.device.getSampler({.filter = graphics::Texture::Filter::Nearest});

    const bool uniform = canvas.uniformLighting;
    std::size_t first = canvas.lightBegin;
    while (first < canvas.lightEnd) {
        if (uniform && !state.lights[first].light.affects(kBackgroundLightMask, kBackgroundLayer)) {
            ++first;
            continue;
        }

        const lighting2d::Light& light = state.lights[first].light;
        const graphics::TextureResource& shape = getLightShape(light);
        const bool shadowed = state.lights[first].shadowRow >= 0;
        const std::int32_t bufferDraw = state.lights[first].bufferDraw;
        std::size_t end = first + 1;
        while (bufferDraw < 0 && end < canvas.lightEnd && state.lights[end].bufferDraw < 0 && state.lights[end].light.blend == light.blend && &getLightShape(state.lights[end].light) == &shape && (state.lights[end].shadowRow >= 0) == shadowed && (!uniform || state.lights[end].light.affects(kBackgroundLightMask, kBackgroundLayer))) {
            ++end;
        }

        const Program shaded = shadowed ? Program::ShadowedLight : Program::Light;
        const Program program = uniform ? (shadowed ? Program::ShadowedUniformLight : Program::UniformLight) : shaded;
        state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(light.blend), PassTarget2D::LightMap, passLayout));
        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = bufferDraw >= 0 ? state.bufferDraws[static_cast<std::size_t>(bufferDraw)].vertices.getGpuBuffer() : state.lightBuffer.get();
        bindings.vertexOffsets[1] = bufferDraw >= 0 ? 0 : static_cast<int>(first * sizeof(LightInstance));
        bindings.textures[RendererState::kLightShape] = shape.getImage();
        bindings.textures[RendererState::kLightShadow] = state.shadowImage.get();
        bindings.samplers[RendererState::kLightShapeSampler] = shape.getSampler();
        bindings.samplers[RendererState::kLightShadowSampler] = nearest;
        if (!uniform) {
            bindings.textures[RendererState::kLightSurface] = targets.surface.getTexture().getResource()->getImage();
            bindings.textures[RendererState::kLightInfo] = targets.info.getTexture().getResource()->getImage();
            bindings.samplers[RendererState::kLightSurfaceSampler] = nearest;
        }

        state.getGpu().applyBindings(bindings);
        applyBlock(RendererState::kVertexBlock, vertex);
        if (bufferDraw >= 0) {
            const BufferDraw& draw = state.bufferDraws[static_cast<std::size_t>(bufferDraw)];
            state.getGpu().drawIndirect({.arguments = draw.arguments.getGpuBuffer(), .offset = draw.offset});
        } else {
            state.getGpu().draw(0, 4, static_cast<int>(end - first));
        }

        ++state.stats.drawCalls;
        first = end;
    }

    endPass();
}

const graphics::TextureResource& FrameSubmitter::getLightShape(const lighting2d::Light& light) const {
    return light.texture.isValid() ? *light.texture.getResource() : *state.light.getResource();
}

// A staged canvas composites its first stage into the first post target, where bloom and blur read it, and finishes the image in the destination, or in the other post target when materials follow. The composite of a canvas with materials writes into a post target, and every material but the last draws the image before it into the other one, which leaves the input of the last material in `postImage`.
void FrameSubmitter::renderPostChain(Canvas& canvas, LitTargets& targets) {
    const bool staged = canvas.isStaged();
    if (!staged && !canvas.hasPostMaterials()) {
        return;
    }

    std::size_t current = 0;
    if (staged) {
        const PostProcess& post = *canvas.options.postProcess;
        beginOffscreenPass(targets.post[0], math::Color::transparent());
        composite(canvas, PassTarget2D::Offscreen, Stage::First);
        endPass();

        const float pixels = targets.post[0].getSize().x / std::max(canvas.viewSize.x, 1.0F);
        if (canvas.hasBloom()) {
            blurInto(targets.post[0], targets.bloom, post.bloomThreshold, post.bloomRadius * pixels);
        }

        if (canvas.hasProgressiveBlur()) {
            BlurDraw2D draw{.map = *post.blurMap, .radius = post.blur * pixels};
            draw.map.scale(pixels);
            const math::Transform2D placement = math::Transform2D::scaling({pixels, pixels}) * BlurPyramid2D::place(draw.map.area.value_or(math::Rect2D{0.0F, 0.0F, canvas.viewSize.x, canvas.viewSize.y}));
            blurProgressively(draw, placement, std::nullopt, {.image = targets.post[0], .chain = targets.blur, .atlas = targets.blurAtlas, .result = targets.blurred}, std::nullopt, gpu::Device::Load::DontCare);
        } else if (canvas.hasBlur()) {
            blurInto(targets.post[0], targets.blur, -1.0F, post.blur * pixels);
        }

        if (!canvas.hasPostMaterials()) {
            return;
        }

        beginOffscreenPass(targets.post[1], math::Color::transparent());
        composite(canvas, PassTarget2D::Offscreen, Stage::Finish);
        endPass();
        current = 1;
    } else {
        beginOffscreenPass(targets.post[0], math::Color::transparent());
        composite(canvas, PassTarget2D::Offscreen, Stage::Whole);
        endPass();
    }

    // The tones of a canvas map after its last material, which then draws into a post target as well.
    const std::size_t count = canvas.options.postProcess->materials.size();
    const std::size_t intoTargets = canvas.options.mapsTones() ? count : count - 1;
    for (std::size_t index = 0; index < intoTargets; ++index) {
        beginOffscreenPass(targets.post[1 - current], math::Color::transparent());
        drawPostMaterial(canvas.postShade + index, targets.post[current].getTexture(), PassTarget2D::Offscreen);
        endPass();
        current = 1 - current;
    }

    canvas.postImage = current;
}

// A canvas draws into the swapchain with alpha 1 there unless the window is transparent, or into an image of the format and samples of the pass, which glass reads. The clip of an earlier canvas stays applied until something sets another one.
void FrameSubmitter::composite(std::size_t entry, const graphics::FramePass& pass) {
    const Canvas& canvas = state.canvases[state.entryCanvases[entry]];
    PassTarget2D target = PassTarget2D::Offscreen;
    passLayout = {.color = pass.color, .samples = pass.samples};
    if (pass.kind == graphics::FramePass::Kind::Swapchain) {
        target = pass.transparent ? PassTarget2D::TransparentSwapchain : PassTarget2D::Swapchain;
        passLayout = {};
    }

    const math::Rect2D rect = state.getPassRect(canvas);
    state.getGpu().applyViewport(rect);
    if (canvas.isComposited()) {
        state.getGpu().applyScissor(rect);
        drawFinal(canvas, target);
        return;
    }

    drawCommands(canvas, canvas.sceneBegin, canvas.sceneEnd, target, rect, pass.image);
}

void FrameSubmitter::drawFinal(const Canvas& canvas, PassTarget2D pass) {
    if (!canvas.hasPostMaterials()) {
        composite(canvas, pass, canvas.isStaged() ? Stage::Finish : Stage::Whole);
        return;
    }

    if (canvas.options.mapsTones()) {
        composite(canvas, pass, Stage::Tones);
        return;
    }

    const LitTargets& targets = state.litTargets[canvas.litIndex];
    drawPostMaterial(canvas.postShade + canvas.options.postProcess->materials.size() - 1, targets.post[canvas.postImage].getTexture(), pass);
}

// A pass without a clear color keeps what the target holds, such as a canvas that goes on after a group read what lies below it. A pass draws into the first color of a render target, into its samples when it has several, which resolve into its texture as the pass ends and stay for a later pass unless the target is memoryless, and leaves its other colors and its depth as they are.
void FrameSubmitter::beginOffscreenPass(const graphics::RenderTarget& renderTarget, std::optional<math::Color> clear) {
    const graphics::RenderTarget::Options& options = renderTarget.getOptions();
    const graphics::Texture& texture = renderTarget.getTexture();
    gpu::Device::ColorAttachment attachment{.image = renderTarget.getColorAttachment(0), .load = clear ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = clear.value_or(math::Color::transparent())};
    if (options.samples > 1) {
        attachment.store = options.memoryless ? gpu::Device::Store::Discard : gpu::Device::Store::Store;
        attachment.resolve = texture.getResource()->getImage();
    }

    openPass({.colors = std::span(&attachment, 1), .label = "haylen-offscreen-pass"}, {.color = texture.getFormat(), .samples = options.samples});
}

void FrameSubmitter::openPass(const gpu::Device::PassDesc& desc, const PassLayout2D& layout) {
    composer.beginPass(desc);
    passLayout = layout;
    ++state.stats.passes;
}

// A tile GPU loads none of what a pass that discards its target held, and the pixels around the region of such a pass hold whatever the GPU leaves there.
void FrameSubmitter::beginFilterPass(const graphics::RenderTarget& destination, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    if (!region || load == gpu::Device::Load::Clear) {
        beginOffscreenPass(destination, math::Color::transparent());
        return;
    }

    if (load == gpu::Device::Load::Keep) {
        beginOffscreenPass(destination, std::nullopt);
        return;
    }

    const gpu::Device::ColorAttachment attachment{.image = destination.getTexture().getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    openPass({.colors = std::span(&attachment, 1), .label = "haylen-region-pass"}, {.color = destination.getTexture().getFormat()});
}

// The info image starts with the light mask 1 and the layer 0 of draws that set neither, so lights reach the background like such a draw.
void FrameSubmitter::beginLitPass(const LitTargets& targets, math::Color clear) {
    const std::array<gpu::Device::ColorAttachment, 4> attachments{{
        {.image = targets.scene.getTexture().getResource()->getImage(), .clear = clear},
        {.image = targets.emission.getTexture().getResource()->getImage(), .clear = math::Color(0.0F, 0.0F, 0.0F, 0.0F)},
        {.image = targets.surface.getTexture().getResource()->getImage(), .clear = math::Color(0.5F, 0.5F, 0.0F, 0.0F)},
        {.image = targets.info.getTexture().getResource()->getImage(), .clear = math::Color(static_cast<float>(kBackgroundLightMask) / 255.0F, static_cast<float>(kBackgroundLayer + 128) / 255.0F, 0.0F, 0.0F)},
    }};
    openPass({.colors = attachments, .label = "haylen-lit-scene-pass"}, {.color = targets.scene.getTexture().getFormat()});
}

void FrameSubmitter::endPass() {
    composer.endPass();
}

// The first stage and the whole composite read the scene, the rest reads the blurred image or the image of the first stage, and the tones read what the last material drew.
const graphics::RenderTarget& FrameSubmitter::getCompositeImage(const Canvas& canvas, Stage stage) const {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
    if (stage == Stage::Tones) {
        return targets.post[canvas.postImage];
    }

    if (stage != Stage::Finish) {
        return targets.scene;
    }

    if (canvas.hasProgressiveBlur()) {
        return targets.blurred;
    }

    return canvas.hasBlur() ? targets.blur.front()[0] : targets.post[0];
}

// The first stage reads the scene, the light, the emission and the distortion map, and the finish reads the image of the first stage, or its blur, and the bloom. The textures a stage leaves out bind the scene, which the shader never reads.
void FrameSubmitter::composite(const Canvas& canvas, PassTarget2D pass, Stage stage) {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
    const PostProcess& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
    const bool before = stage == Stage::Whole || stage == Stage::First;
    const bool after = stage == Stage::Whole || stage == Stage::Finish;
    const bool lit = canvas.isLit() && before;
    const bool distorts = canvas.distortEnd > canvas.distortBegin && before;
    const bool blooms = canvas.hasBloom() && after;
    const bool grades = post.colorLut.isValid() && after;
    const graphics::RenderTarget& image = getCompositeImage(canvas, stage);
    const auto viewOf = [](const graphics::RenderTarget& used) { return used.getTexture().getResource()->getImage(); };

    // A canvas without distortion, chromatic aberration, bloom, blur or a lookup texture takes the program without those steps, and one without lighting also the program without the light map.
    const bool effects = distorts || blooms || grades || (stage != Stage::Whole && stage != Stage::Tones) || post.chromaticAberration > 0.0F;
    const Program program = effects ? Program::Composite : (lit ? Program::LitComposite : Program::PlainComposite);
    state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout));
    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kCompositeScene] = viewOf(image);
    bindings.textures[RendererState::kCompositeLight] = viewOf(lit ? targets.light : image);
    bindings.textures[RendererState::kCompositeEmission] = lit && canvas.uniformLighting ? state.transparent.getResource()->getImage() : viewOf(lit ? targets.emission : image);
    bindings.textures[RendererState::kCompositeDistortion] = viewOf(distorts ? targets.distortionBlur.front()[0] : image);
    bindings.textures[RendererState::kCompositeBloom] = viewOf(blooms ? targets.bloom.front()[0] : image);
    bindings.textures[RendererState::kCompositeLut] = grades ? post.colorLut.getResource()->getImage() : viewOf(image);
    bindings.samplers[0] = state.device.getSampler({.filter = graphics::Texture::Filter::Linear});
    state.getGpu().applyBindings(bindings);

    const float stageFlag = stage == Stage::First ? 1.0F : (stage == Stage::Finish ? 2.0F : 0.0F);
    // The pass that writes the destination maps the tones and adds the grain, and a composite that materials read keeps the light above 1 of a canvas of high dynamic range.
    const bool tones = stage == Stage::Tones || (stage != Stage::First && !canvas.hasPostMaterials());
    const bool grains = stage == Stage::Tones || !(canvas.options.mapsTones() && canvas.hasPostMaterials());
    const bool keepsRange = canvas.options.highDynamicRange && stage != Stage::Tones && canvas.hasPostMaterials();
    const Renderer2D::CanvasOptions& options = canvas.options;
    const graphics::ColorVision::Matrix vision = graphics::ColorVision::getMatrix(post.colorVision, post.correctColorVision);
    const CompositeParams params{
        .tint = {post.tint.r, post.tint.g, post.tint.b, post.tint.a},
        .fade = {post.fade.r, post.fade.g, post.fade.b, post.fade.a},
        .grading = {post.saturation, post.brightness, post.contrast, grades ? post.colorLutStrength : 0.0F},
        .vignette = {post.vignetteStrength, post.vignetteRadius, post.vignetteSoftness, blooms ? post.bloomStrength : 0.0F},
        .flags = {lit ? 1.0F : 0.0F, stageFlag, distorts ? 1.0F : 0.0F, keepsRange ? 1.0F : 0.0F},
        .view = {canvas.viewSize.x, canvas.viewSize.y, post.distortion, post.chromaticAberration},
        .shape = {post.pixelate, grades ? post.colorLut.getSize().y : 0.0F, distorts ? post.distortion * kBendDeviation : 0.0F, 0.0F},
        .visionRed = {vision[0][0], vision[0][1], vision[0][2], 0.0F},
        .visionGreen = {vision[1][0], vision[1][1], vision[1][2], 0.0F},
        .visionBlue = {vision[2][0], vision[2][1], vision[2][2], 0.0F},
        .grain = grains ? Vector{post.grain, post.dither ? 1.0F : 0.0F, static_cast<float>(state.epoch % kGrainFrames), 0.0F} : Vector{},
        .tone = {tones ? static_cast<float>(options.toneMapping) : 0.0F, tones ? options.exposure : 1.0F, options.whitePoint, stage == Stage::Tones ? 1.0F : 0.0F},
    };
    applyTurn();
    applyBlock(0, params);
    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

void FrameSubmitter::filter(const graphics::RenderTarget& source, const graphics::RenderTarget& destination, float threshold, math::Vec2 step, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    beginFilterPass(destination, region, load);
    drawFilter(source, getFilterParams(source, threshold, step), graphics::Texture::Filter::Linear, region);
    endPass();
}

void FrameSubmitter::copy(const graphics::RenderTarget& source, const graphics::RenderTarget& destination, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    beginFilterPass(destination, region, load);
    drawFilter(source, {.settings = {2.0F, 0.0F, 0.0F, 0.0F}, .offset = {}}, graphics::Texture::Filter::Nearest, region);
    endPass();
}

FrameSubmitter::FilterParams FrameSubmitter::getFilterParams(const graphics::RenderTarget& source, float threshold, math::Vec2 step) noexcept {
    const math::Vec2 size = source.getSize();
    const bool shrinks = step.isZero();
    return {
        .settings = {shrinks ? 0.0F : 1.0F, threshold, 0.0F, 0.0F},
        .offset = {step.x / size.x, step.y / size.y, 0.5F / size.x, 0.5F / size.y},
    };
}

void FrameSubmitter::drawFilter(const graphics::RenderTarget& source, const FilterParams& params, graphics::Texture::Filter sampling, const std::optional<math::Rect2D>& region) {
    state.getGpu().applyPipeline(state.getPipeline(Program::Filter, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout));
    if (region) {
        state.getGpu().applyScissor(*region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kFilterSource] = source.getTexture().getResource()->getImage();
    bindings.samplers[0] = state.device.getSampler({.filter = sampling});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    applyBlock(0, params);
    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

// The blurs of the filter of a group work on the pixels its draws cover alone, so their cost follows that area and not the radius. The group composites the whole first image of each chain over the view of its canvas, so every image of a chain clears around the region, where the blur of the transparent pixels of the group is transparent, instead of holding whatever the GPU or an earlier frame left there.
void FrameSubmitter::blurGroup(const Canvas& canvas) {
    if (!canvas.progressive && canvas.blurPixels <= 0.0F && canvas.shadowPixels <= 0.0F) {
        return;
    }

    GroupTargets& targets = state.groupTargets[canvas.groupTarget];
    const std::optional<math::Rect2D> region = getDrawnPixels(canvas, state.getPassRect(canvas));
    if (canvas.progressive) {
        blurGroupProgressively(canvas, targets, region);
    } else if (canvas.blurPixels > 0.0F) {
        blurInto(targets.image, targets.blur, -1.0F, canvas.blurPixels, region, gpu::Device::Load::Clear);
    }

    if (canvas.shadowPixels > 0.0F) {
        blurInto(targets.image, targets.shadow, -1.0F, canvas.shadowPixels, region, gpu::Device::Load::Clear);
    }
}

// Without an area of its own, the map lies over the box of the pixels that the group drew, or over its whole image when no draw can tell them.
void FrameSubmitter::blurGroupProgressively(const Canvas& canvas, GroupTargets& targets, const std::optional<math::Rect2D>& region) {
    const BlurDraw2D& draw = *canvas.progressive;
    if (!targets.blurred.isValid()) {
        targets.blurred = createImage(targets.image.getWidth(), targets.image.getHeight(), graphics::Texture::Filter::Linear, targets.image.getTexture().getFormat());
    }

    const math::Vec2 size = targets.image.getSize();
    const math::Rect2D drawn = region.value_or(math::Rect2D{0.0F, 0.0F, size.x, size.y});
    const math::Transform2D placement = draw.area ? getPlacement(canvas, state.getPassRect(canvas)) * *draw.area : BlurPyramid2D::place(drawn);
    std::optional<BlurPyramid2D::Box> box;
    if (draw.map.edge == BlurMap2D::Edge::Bounded) {
        box = {.pixels = getAreaPixels(placement), .leavesRest = true};
    }

    blurProgressively(draw, placement, box, {.image = targets.image, .chain = targets.blur, .atlas = targets.blurAtlas, .result = targets.blurred}, region, gpu::Device::Load::Clear);
}

// The pixels of the pass that the draws of a canvas may change, or nothing when a draw cannot tell or no draw changes a pixel, where the blur works on the whole image, so no blur keeps what an earlier frame left.
std::optional<math::Rect2D> FrameSubmitter::getDrawnPixels(const Canvas& canvas, const math::Rect2D& passRect) const {
    std::optional<math::Rect2D> drawn;
    for (std::size_t index = canvas.sceneBegin; index < canvas.sceneEnd; ++index) {
        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, state.commands[index], passRect);
        if (!pixels) {
            return std::nullopt;
        }

        if (pixels->isEmpty()) {
            continue;
        }

        drawn = drawn ? math::Rect2D::fromMinMax(math::Vec2::min(drawn->getMin(), pixels->getMin()), math::Vec2::max(drawn->getMax(), pixels->getMax())) : *pixels;
    }

    return drawn;
}

// The image of a group that a draw reads: the image itself, its progressive blur, or its blur or the blur of its drop shadow, each the first size of its chain.
const graphics::TextureResource& FrameSubmitter::getGroupImage(const BlendDraw& draw) const {
    switch (draw.source) {
    case BlendDraw::Source::Blur:
        return *state.groupTargets[draw.group].blur.front()[0].getTexture().getResource();
    case BlendDraw::Source::ProgressiveBlur:
        return *state.groupTargets[draw.group].blurred.getTexture().getResource();
    case BlendDraw::Source::Shadow:
        return *state.groupTargets[draw.group].shadow.front()[0].getTexture().getResource();
    case BlendDraw::Source::Image:
        break;
    }

    return *draw.blend.from.getResource();
}

FrameSubmitter::GradeParams FrameSubmitter::getGradeParams(const Filter2D::ColorMatrix& matrix) noexcept {
    const std::array<float, 20>& values = matrix.values;
    return {
        .red = {values[0], values[1], values[2], values[3]},
        .green = {values[5], values[6], values[7], values[8]},
        .blue = {values[10], values[11], values[12], values[13]},
        .alpha = {values[15], values[16], values[17], values[18]},
        .offset = {values[4], values[9], values[14], values[19]},
    };
}

// The saturation mixes each color with its gray, the brightness scales the result, and the colors of the glass grade what they make.
Filter2D::ColorMatrix FrameSubmitter::getGlassGrade(const Glass& glass) noexcept {
    const float keep = 1.0F - glass.saturation;
    const std::array<float, 3> gray{0.2126F * keep, 0.7152F * keep, 0.0722F * keep};
    Filter2D::ColorMatrix saturation;
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            saturation.values[row * 5 + column] = gray[column] + (row == column ? glass.saturation : 0.0F);
        }
    }

    const Filter2D::ColorMatrix brightness = Filter2D::getMatrix({.kind = Filter2D::Kind::Brightness, .amount = glass.brightness});
    return saturation.then(brightness).then(glass.colors);
}

// Nine taps of the blur span four steps on each side, so the steps of a radius are a quarter of it in texels. The image shrinks into smaller sizes until the radius spans at most four texels, where the taps lie a texel or less apart and leave no gap for rings, blurs there and grows back size by size, each step averaging four taps around every texel. A blur of a region writes at each size the region moved out by a margin of texels of the smallest size, which holds every texel the taps reach from the region, so it costs what the region covers whatever the radius.
void FrameSubmitter::blurInto(const graphics::RenderTarget& image, std::vector<std::array<graphics::RenderTarget, 2>>& chain, float threshold, float radius, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    const std::size_t level = getBlurLevel(image.getWidth(), image.getHeight(), radius);
    growChain(chain, level + 1, image.getWidth(), image.getHeight(), image.getTexture().getFormat());
    const float reach = std::ldexp(radius * chain.front()[0].getSize().x / image.getSize().x, -static_cast<int>(level));

    const std::optional<math::Rect2D> around = region ? std::optional<math::Rect2D>(region->expanded(BlurPyramid2D::getMargin(level + 1))) : std::nullopt;
    filter(image, chain[0][0], threshold, {}, getChainRegion(around, chain, 0), load);

    for (std::size_t index = 1; index <= level; ++index) {
        filter(chain[index - 1][0], chain[index][0], -1.0F, {}, getChainRegion(around, chain, index), load);
    }

    const float spacing = std::max(reach * 0.25F, 0.5F);
    filter(chain[level][0], chain[level][1], -1.0F, {spacing, 0.0F}, getChainRegion(around, chain, level), load);
    filter(chain[level][1], chain[level][0], -1.0F, {0.0F, spacing}, getChainRegion(around, chain, level), load);

    for (std::size_t index = level; index > 0; --index) {
        filter(chain[index][0], chain[index - 1][0], -1.0F, {}, getChainRegion(around, chain, index - 1), load);
    }
}

// Each size of the image takes the average of four texels of the size before it and blurs over the same few of its own texels, and the resolve mixes the two sizes around the radius of each pixel, so the cost follows the region and not the radius. A group reads the whole result, so its region also takes what the blur spreads around it, while a glass reads its own region alone. A bounded blur keeps only its box in the first size, around which the image is transparent, so no size holds what lies past it.
void FrameSubmitter::blurProgressively(const BlurDraw2D& draw, const math::Transform2D& placement, const std::optional<BlurPyramid2D::Box>& box, const ProgressiveTargets& targets, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    const int width = targets.image.getWidth();
    const int height = targets.image.getHeight();
    const std::size_t levels = BlurPyramid2D::getLevelCount(width, height, draw.getLargestRadius());
    const std::optional<math::Rect2D> around = region ? std::optional<math::Rect2D>(region->expanded(BlurPyramid2D::getMargin(levels))) : std::nullopt;
    const std::optional<math::Rect2D> kept = box ? std::optional<math::Rect2D>(around ? around->intersection(box->pixels) : box->pixels) : around;
    if (levels == 0 || !placement.isInvertible() || (kept && kept->isEmpty())) {
        copy(targets.image, targets.result, region, load);
        return;
    }

    const gpu::Device::PixelFormat format = targets.image.getTexture().getFormat();
    growChain(targets.chain, levels, width, height, format);
    const math::Vec2 atlasSize = BlurPyramid2D::getAtlasSize(width, height, levels);
    const auto atlasWidth = static_cast<int>(atlasSize.x);
    const auto atlasHeight = static_cast<int>(atlasSize.y);
    if (!targets.atlas.isValid() || targets.atlas.getWidth() < atlasWidth || targets.atlas.getHeight() < atlasHeight || targets.atlas.getTexture().getFormat() != format) {
        targets.atlas = createImage(atlasWidth, atlasHeight, graphics::Texture::Filter::Linear, format);
    }

    // Only the result keeps what it held around the region, since nothing reads the sizes there.
    const gpu::Device::Load sizeLoad = load == gpu::Device::Load::Clear ? load : gpu::Device::Load::DontCare;
    filter(targets.image, targets.chain[0][0], -1.0F, {}, getChainRegion(kept, targets.chain, 0), box ? gpu::Device::Load::Clear : sizeLoad);
    for (std::size_t index = 1; index < levels; ++index) {
        filter(targets.chain[index - 1][0], targets.chain[index][0], -1.0F, {}, getChainRegion(around, targets.chain, index), sizeLoad);
    }

    for (std::size_t index = 0; index < levels; ++index) {
        filter(targets.chain[index][0], targets.chain[index][1], -1.0F, {BlurPyramid2D::kSpacing, 0.0F}, getChainRegion(around, targets.chain, index), sizeLoad);
    }

    gatherSizes(targets.chain, targets.atlas, targets.image.getSize(), levels, around);

    const math::Rect2D bounds{0.0F, 0.0F, targets.result.getSize().x, targets.result.getSize().y};
    const bool spreads = load == gpu::Device::Load::Clear && around.has_value();
    const std::optional<math::Rect2D> written = spreads ? std::optional<math::Rect2D>(around->intersection(bounds)) : region;
    beginFilterPass(targets.result, written, load);
    drawProgressive(draw, placement, box, targets, levels, written);
    endPass();
}

void FrameSubmitter::gatherSizes(const std::vector<std::array<graphics::RenderTarget, 2>>& chain, const graphics::RenderTarget& atlas, math::Vec2 size, std::size_t levels, const std::optional<math::Rect2D>& around) {
    const gpu::Device::ColorAttachment attachment{.image = atlas.getTexture().getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    openPass({.colors = std::span(&attachment, 1), .label = "haylen-blur-atlas-pass"}, {.color = atlas.getTexture().getFormat()});
    for (std::size_t index = 0; index < levels; ++index) {
        const math::Rect2D slot = BlurPyramid2D::getSlot(static_cast<int>(size.x), static_cast<int>(size.y), index);
        const std::optional<math::Rect2D> part = getChainRegion(around, chain, index);
        const math::Rect2D covered = part ? math::Rect2D{slot.x + part->x, slot.y + part->y, part->width, part->height} : slot;
        state.getGpu().applyViewport(slot);
        drawFilter(chain[index][1], getFilterParams(chain[index][1], -1.0F, {0.0F, BlurPyramid2D::kSpacing}), graphics::Texture::Filter::Linear, covered);
    }

    endPass();
}

void FrameSubmitter::drawProgressive(const BlurDraw2D& draw, const math::Transform2D& placement, const std::optional<BlurPyramid2D::Box>& box, const ProgressiveTargets& targets, std::size_t levels, const std::optional<math::Rect2D>& region) {
    const bool mapped = draw.map.kind == BlurMap2D::Kind::Map;
    const Program program = mapped ? Program::MappedBlur : Program::ProgressiveBlur;
    state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout));
    if (region) {
        state.getGpu().applyScissor(*region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kBlurSharp] = targets.image.getTexture().getResource()->getImage();
    bindings.textures[RendererState::kBlurAtlas] = targets.atlas.getTexture().getResource()->getImage();
    if (mapped) {
        bindings.textures[RendererState::kBlurMap] = draw.map.image.getResource()->getImage();
    }

    bindings.samplers[0] = state.device.getSampler({.filter = graphics::Texture::Filter::Linear});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    applyBlock(0, BlurPyramid2D::makeParams(draw, placement, box ? &*box : nullptr, targets.image.getWidth(), targets.image.getHeight(), levels, targets.atlas.getSize()));
    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

math::Transform2D FrameSubmitter::getPlacement(const Canvas& canvas, const math::Rect2D& passRect) noexcept {
    return math::Transform2D::translation(passRect.getMin()) * math::Transform2D::scaling(passRect.getSize() / canvas.viewSize) * canvas.view;
}

math::Rect2D FrameSubmitter::getAreaPixels(const math::Transform2D& placement) noexcept {
    const std::array<math::Vec2, 4> corners{placement.apply({0.0F, 0.0F}), placement.apply({1.0F, 0.0F}), placement.apply({1.0F, 1.0F}), placement.apply({0.0F, 1.0F})};
    const math::Rect2D pixels = math::Geometry2D::bounds(corners);
    return math::Rect2D::fromMinMax(math::Vec2::round(pixels.getMin()), math::Vec2::round(pixels.getMax()));
}

std::size_t FrameSubmitter::getBlurLevel(int width, int height, float radius) noexcept {
    const int firstWidth = std::max(1, width >> 1);
    const int firstHeight = std::max(1, height >> 1);
    float reach = radius * static_cast<float>(firstWidth) / static_cast<float>(width);
    std::size_t level = 0;
    while (reach > kBlurReach && level + 1 < BlurPyramid2D::kLevels && std::min(firstWidth, firstHeight) >> (level + 1) >= BlurPyramid2D::kSmallest) {
        reach *= 0.5F;
        ++level;
    }

    return level;
}

std::optional<math::Rect2D> FrameSubmitter::getChainRegion(const std::optional<math::Rect2D>& region, const std::vector<std::array<graphics::RenderTarget, 2>>& chain, std::size_t index) noexcept {
    if (!region) {
        return std::nullopt;
    }

    const float scale = std::ldexp(1.0F, -static_cast<int>(index) - 1);
    const math::Vec2 low = math::Vec2::floor(region->getMin() * scale);
    const math::Vec2 high{std::ceil(region->getRight() * scale), std::ceil(region->getBottom() * scale)};
    const math::Rect2D bounds{0.0F, 0.0F, chain[index][0].getSize().x, chain[index][0].getSize().y};
    return math::Rect2D::fromMinMax(low, high).intersection(bounds);
}

// A post-processing material draws the image as one sprite over the unit square, which covers the viewport of the pass.
void FrameSubmitter::drawPostMaterial(std::size_t shadeIndex, const graphics::Texture& image, PassTarget2D pass) {
    const Shade& shade = state.shades[shadeIndex];
    const graphics::TextureResource& resource = *image.getResource();
    state.getGpu().applyPipeline(state.getMaterialPipeline(*shade.material, Program::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout));
    applyUniforms(gpu::SurfaceTurn::turnClip(projection(math::Transform2D::identity(), {1.0F, 1.0F}), state.getGpu().getPassTurns()), graphics::BlendMode::Type::Premultiplied, image.getSize());
    applyDraw(0, {}, getTextureForm(resource));
    applyShade(shade, pass, Program::Sprite, graphics::BlendMode::Type::Premultiplied);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.vertexBuffers[1] = state.screen.get();
    bindMaterial(bindings, shade, resource, pass, Program::Sprite);
    state.getGpu().applyBindings(bindings);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// A pixel belongs to a clip when its center does, so each edge of the clip rounds to the nearest pixel boundary on its own.
math::Rect2D FrameSubmitter::getScissor(const Canvas& canvas, const math::Rect2D& clip, const math::Rect2D& passRect) noexcept {
    const std::array<math::Vec2, 4> corners{clip.getMin(), math::Vec2{clip.getRight(), clip.getTop()}, clip.getMax(), math::Vec2{clip.getLeft(), clip.getBottom()}};
    const math::Rect2D scissor = getPixels(canvas, corners, passRect, false).intersection(passRect);
    return {scissor.x, scissor.y, std::max(0.0F, scissor.width), std::max(0.0F, scissor.height)};
}

math::Rect2D FrameSubmitter::getPixels(const Canvas& canvas, const std::array<math::Vec2, 4>& corners, const math::Rect2D& passRect, bool touched) noexcept {
    const math::Vec2 scale = passRect.getSize() / canvas.viewSize;
    std::array<math::Vec2, 4> placed = corners;
    for (math::Vec2& corner : placed) {
        corner = canvas.view.apply(corner);
    }

    const math::Rect2D units = math::Geometry2D::bounds(placed);
    const math::Vec2 low = passRect.getMin() + units.getMin() * scale;
    const math::Vec2 high = passRect.getMin() + units.getMax() * scale;
    if (touched) {
        return math::Rect2D::fromMinMax(math::Vec2::floor(low), {std::ceil(high.x), std::ceil(high.y)});
    }

    return math::Rect2D::fromMinMax(math::Vec2::round(low), math::Vec2::round(high));
}

// The clip 0 covers the whole pass.
math::Rect2D FrameSubmitter::getClipScissor(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept {
    return clip == 0 ? passRect : getScissor(canvas, state.clips[clip - 1U], passRect);
}

bool FrameSubmitter::showsPixels(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept {
    const math::Rect2D scissor = getClipScissor(canvas, clip, passRect);
    return scissor.width > 0.0F && scissor.height > 0.0F;
}

void FrameSubmitter::applyClip(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect) {
    state.getGpu().applyScissor(getClipScissor(canvas, clip, passRect));
}

void FrameSubmitter::drawCommands(const Canvas& canvas, std::size_t begin, std::size_t end, PassTarget2D pass, const math::Rect2D& passRect, const graphics::RenderTarget* image) {
    const Matrix matrix = gpu::SurfaceTurn::turnClip(projection(canvas.view, canvas.viewSize), state.getGpu().getPassTurns());
    gpu::Device::Pipeline currentPipeline;
    graphics::TextureResource* currentTexture = nullptr;
    std::optional<std::uint32_t> currentClip;
    std::uint32_t currentShade = 0;
    std::uint32_t currentFade = 0;
    math::Transform2D currentTransform{};
    math::Color currentTint = math::Color::white();
    TextureForm currentForm = TextureForm::Levels;
    std::optional<std::uint32_t> checkedClip;
    bool clipShows = true;

    for (std::size_t index = begin; index < end; ++index) {
        const Command& command = state.commands[index];

        // A clip that covers no pixel of the pass hides its commands whole, so they draw nothing and change no state, and no device sees a scissor without pixels.
        if (checkedClip != command.clip) {
            checkedClip = command.clip;
            clipShows = showsPixels(canvas, command.clip, passRect);
        }

        if (!clipShows) {
            continue;
        }

        const Shade& shade = state.shades[command.shade];
        const Matrix placed = transformed(matrix, command.transform);

        if (command.program == Program::Backdrop) {
            drawBackdrop(canvas, command, placed, passRect);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        if (command.program == Program::Glass) {
            if (image == nullptr) {
                throw std::logic_error("A glass draws only into a pass that draws into an image.");
            }

            if (!state.glasses[command.first].ready) {
                prepareGlasses(canvas, index, end, passRect, *image);
            }

            drawGlass(canvas, command, placed, passRect);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const bool field = command.program == Program::DistanceField || command.program == Program::ShadowedDistanceField;
        if (command.program == Program::ImageBlend || command.program == Program::Metaball || field) {
            // These apply their own pipeline, uniforms and clip, so the next command applies them again.
            state.getGpu().applyPipeline(state.getPipeline(command.program, static_cast<std::uint8_t>(command.blend), pass, passLayout, command.features));
            applyClip(canvas, command.clip, passRect);
            applyShade(shade, pass, command.program, command.blend);

            if (command.program == Program::ImageBlend) {
                drawImageBlend(command, placed);
            } else if (field) {
                drawDistanceField(command, placed);
            } else {
                drawMetaball(command, placed);
            }

            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const auto blend = static_cast<std::uint8_t>(command.blend);
        const gpu::Device::Pipeline pipeline = shade.material != nullptr ? state.getMaterialPipeline(*shade.material, command.program, blend, pass, passLayout) : state.getPipeline(command.program, blend, pass, passLayout, command.features);
        const bool fresh = pipeline.id != currentPipeline.id;
        if (fresh) {
            state.getGpu().applyPipeline(pipeline);
            currentPipeline = pipeline;
            currentClip.reset();
        }

        const TextureForm form = command.program == Program::Batch ? TextureForm::Levels : getTextureForm(*command.texture);
        if (fresh || command.transform != currentTransform || command.tint != currentTint || command.fade != currentFade || form != currentForm) {
            applyUniforms(placed, command.blend, passRect.getSize());
            applyDraw(command.fade, command.transform, form, command.tint);
            currentTransform = command.transform;
            currentTint = command.tint;
            currentFade = command.fade;
            currentForm = form;
        }

        if (fresh || command.shade != currentShade) {
            applyShade(shade, pass, command.program, command.blend);
            currentShade = command.shade;
        }

        if (currentClip != command.clip) {
            applyClip(canvas, command.clip, passRect);
            currentClip = command.clip;
        }

        if (currentTexture != command.texture) {
            ++state.stats.textureSwitches;
            currentTexture = command.texture;
        }

        const gpu::Device::Bindings bindings = makeBindings(command, shade, pass);
        state.getGpu().applyBindings(bindings);

        if (command.bufferDraw >= 0) {
            const BufferDraw& draw = state.bufferDraws[static_cast<std::size_t>(command.bufferDraw)];
            state.getGpu().drawIndirect({.arguments = draw.arguments.getGpuBuffer(), .offset = draw.offset});
        } else if (command.program == Program::Mesh) {
            state.getGpu().draw(static_cast<int>(command.first), static_cast<int>(command.count), 1);
        } else {
            const int corners = command.cornerCount > 0 ? static_cast<int>(command.cornerCount) : 4;
            state.getGpu().draw(0, corners, static_cast<int>(command.count / getStride(command)));
        }

        ++state.stats.drawCalls;
    }
}

// A recolored sprite, a sprite with an effect, a sprite of a batch and a glyph with a gradient read the record after their own, a box one more with a gradient, and a shadow of a box the record after its own.
std::size_t FrameSubmitter::getStride(const Command& command) noexcept {
    switch (command.program) {
    case Program::Recolor:
    case Program::Effect:
    case Program::Batch:
    case Program::GradientText:
    case Program::BoxShadow:
        return 2;
    case Program::Box:
        return BoxInstance::getRecordCount(command.features);
    case Program::Sprite:
    case Program::Text:
    case Program::Mesh:
    case Program::ImageBlend:
    case Program::Composite:
    case Program::Light:
    case Program::Metaball:
    case Program::DistanceField:
    case Program::ShadowedDistanceField:
    case Program::Filter:
    case Program::ProgressiveBlur:
    case Program::MappedBlur:
    case Program::Shape:
    case Program::Backdrop:
    case Program::Glass:
    case Program::LitComposite:
    case Program::PlainComposite:
    case Program::ShadowedLight:
    case Program::UniformLight:
    case Program::ShadowedUniformLight:
    case Program::PlainText:
        break;
    }

    return 1;
}

// A program that reads several records of each instance reads each one after the first through another buffer of the same instances.
gpu::Device::Bindings FrameSubmitter::makeBindings(const Command& command, const Shade& shade, PassTarget2D pass) {
    gpu::Device::Bindings bindings;
    if (command.bufferDraw >= 0) {
        const BufferDraw& draw = state.bufferDraws[static_cast<std::size_t>(command.bufferDraw)];
        const bool mesh = command.program == Program::Mesh;
        bindings.vertexBuffers[0] = mesh ? draw.vertices.getGpuBuffer() : state.quad.get();
        bindings.vertexBuffers[1] = mesh ? gpu::Device::Buffer{} : draw.vertices.getGpuBuffer();
        bindings.indexBuffer = mesh ? draw.indices.getGpuBuffer() : gpu::Device::Buffer{};
    } else if (command.program == Program::Mesh) {
        bindings.vertexBuffers[0] = state.vertexBuffer.get();
        bindings.indexBuffer = state.indexBuffer.get();
    } else if (command.cornerCount > 0) {
        bindings.vertexBuffers[0] = state.cornerBuffer.get();
        bindings.vertexOffsets[0] = static_cast<int>(command.cornerFirst * sizeof(float) * 2);
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>(command.first * sizeof(GpuInstance));
    } else {
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = command.batch != nullptr ? command.batch->buffer.get() : state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>(command.first * sizeof(GpuInstance));
    }

    const std::size_t stride = getStride(command);
    for (std::size_t record = 1; record < stride; ++record) {
        bindings.vertexBuffers[record + 1] = state.instanceBuffer.get();
        bindings.vertexOffsets[record + 1] = static_cast<int>((command.first + record) * sizeof(GpuInstance));
    }

    if (command.program == Program::Recolor) {
        bindings.textures[RendererState::kPartMask] = shade.partMask->getImage();
    }

    if (shade.material != nullptr) {
        bindMaterial(bindings, shade, *command.texture, pass, command.program);
    } else if (command.program == Program::Batch) {
        bindBatch(bindings, shade, *command.texture, pass);
    } else {
        bindings.textures[RendererState::kSpriteTexture] = command.texture->getImage();
        bindings.samplers[RendererState::kSpriteSampler] = command.texture->getSampler();
        if (pass == PassTarget2D::LitScene && command.program == Program::Sprite) {
            bindings.textures[RendererState::kNormalTexture] = (shade.normalMap != nullptr ? shade.normalMap : state.white.getResource().get())->getImage();
        }
    }

    return bindings;
}

void FrameSubmitter::drawImageBlend(const Command& command, const Matrix& matrix) {
    const BlendDraw& draw = state.blends[command.first];
    const ImageBlend& blend = draw.blend;
    const graphics::TextureResource& from = getGroupImage(draw);
    const graphics::TextureResource& to = *blend.to.getResource();

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kBlendFrom] = from.getImage();
    bindings.textures[RendererState::kBlendTo] = to.getImage();
    bindings.samplers[0] = from.getSampler();
    state.getGpu().applyBindings(bindings);

    BlendVertexParams vertex{.viewProjection = matrix};
    vertex.placement[0] = draw.origin.x;
    vertex.placement[1] = draw.origin.y;
    vertex.placement[2] = draw.rows.x;
    vertex.placement[3] = draw.rows.y;
    vertex.columns[0] = draw.columns.x;
    vertex.columns[1] = draw.columns.y;
    vertex.premultiply = static_cast<float>(RendererState::getOutputColors(command.blend));
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, getTextureForm(from), command.tint);

    const float rows = draw.rows.getLength();
    const float columns = draw.columns.getLength();
    const BlendFragmentParams fragment{
        .settings = {static_cast<float>(blend.pattern), blend.progress, blend.reversed ? 1.0F : 0.0F, blend.angle},
        .shape = {blend.center.x, blend.center.y, blend.cellSize, blend.blockSize},
        .color = {blend.color.r, blend.color.g, blend.color.b, blend.color.a},
        .image = {static_cast<float>(from.getWidth()), static_cast<float>(from.getHeight()), columns > 0.0F ? rows / columns : 1.0F, 0.0F},
        .fade = {draw.opacity, draw.straighten ? 1.0F : 0.0F, draw.dither, 0.0F},
        .grade = getGradeParams(draw.colors),
    };
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The canvas stops its pass, copies the image it drew so far and goes on with a pass that keeps it, where the image of the group blends with the copy and replaces the pixels it covers. Only the scene of a canvas without lights holds such a group.
void FrameSubmitter::drawBackdrop(const Canvas& canvas, const Command& command, const Matrix& matrix, const math::Rect2D& passRect) {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
    endPass();
    copy(targets.scene, targets.backdrop);
    beginOffscreenPass(targets.scene, std::nullopt);
    state.getGpu().applyViewport(passRect);
    state.getGpu().applyPipeline(state.getPipeline(Program::Backdrop, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout, command.features));
    applyClip(canvas, command.clip, passRect);

    const BlendDraw& draw = state.blends[command.first];
    const graphics::TextureResource& image = getGroupImage(draw);
    const graphics::TextureResource& mask = *draw.blend.to.getResource();
    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kBackdropImage] = image.getImage();
    bindings.textures[RendererState::kBackdropMask] = mask.getImage();
    bindings.textures[RendererState::kBackdropCopy] = targets.backdrop.getTexture().getResource()->getImage();
    bindings.samplers[0] = image.getSampler();
    state.getGpu().applyBindings(bindings);

    BackdropVertexParams vertex{.viewProjection = matrix};
    vertex.placement[0] = draw.origin.x;
    vertex.placement[1] = draw.origin.y;
    vertex.placement[2] = draw.rows.x;
    vertex.placement[3] = draw.rows.y;
    vertex.columns[0] = draw.columns.x;
    vertex.columns[1] = draw.columns.y;
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, getTextureForm(image), command.tint);
    const float mode = static_cast<float>(static_cast<int>(command.blend) - static_cast<int>(graphics::BlendMode::Type::Overlay));
    const BackdropFragmentParams fragment{
        .settings = {mode, draw.blend.progress, draw.blend.reversed ? 1.0F : 0.0F, draw.opacity},
        .grade = getGradeParams(draw.colors),
    };
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// A glass whose image behind it reads no pixel draws nothing.
void FrameSubmitter::prepareGlasses(const Canvas& canvas, std::size_t first, std::size_t end, const math::Rect2D& passRect, const graphics::RenderTarget& image) {
    const math::Rect2D bounds{0.0F, 0.0F, image.getSize().x, image.getSize().y};
    std::optional<math::Rect2D> drawn;
    std::size_t last = first;
    for (std::size_t index = first; index < end; ++index) {
        const Command& command = state.commands[index];
        if (!showsPixels(canvas, command.clip, passRect)) {
            continue;
        }

        if (command.program == Program::Glass) {
            GlassDraw& draw = state.glasses[command.first];
            const math::Rect2D clip = getClipScissor(canvas, command.clip, passRect);
            const math::Rect2D read = getPixels(canvas, draw.corners, passRect, true).intersection(clip.expanded(std::ceil(draw.refractionPixels))).intersection(bounds);
            const bool reads = read.width > 0.0F && read.height > 0.0F;
            const bool untouched = !drawn || !drawn->intersects(getGlassSource(read, draw, image));
            bool apart = true;
            for (std::size_t other = first; other < index && apart; ++other) {
                const Command& earlier = state.commands[other];
                apart = earlier.program != Program::Glass || !state.glasses[earlier.first].read.intersects(read);
            }

            // A glass that cannot join ends the group, so no glass of the group draws after another end of the pass rewrote the image behind it.
            if (index != first && reads && !(untouched && apart)) {
                break;
            }

            draw.read = reads ? read : math::Rect2D{};
            draw.ready = true;
            last = index;
        }

        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, command, passRect);
        if (!pixels) {
            break;
        }

        if (!pixels->isEmpty()) {
            drawn = drawn ? drawn->merged(*pixels) : *pixels;
        }
    }

    bool ended = false;
    for (std::size_t index = first; index <= last; ++index) {
        const Command& command = state.commands[index];
        if (command.program != Program::Glass || !state.glasses[command.first].ready || state.glasses[command.first].read.isEmpty()) {
            continue;
        }

        if (!ended) {
            endPass();
        }

        renderBehindGlass(canvas, state.glasses[command.first], passRect, image, ended);
        ended = true;
    }

    if (ended) {
        beginOffscreenPass(image, std::nullopt);
        state.getGpu().applyViewport(passRect);
    }
}

void FrameSubmitter::renderBehindGlass(const Canvas& canvas, const GlassDraw& draw, const math::Rect2D& passRect, const graphics::RenderTarget& image, bool keeps) {
    GlassTargets& targets = state.glassTargets[draw.targets];
    const gpu::Device::Load load = keeps ? gpu::Device::Load::Keep : gpu::Device::Load::DontCare;
    if (draw.progressive) {
        const math::Transform2D placement = getPlacement(canvas, passRect) * *draw.progressive->area;
        std::optional<BlurPyramid2D::Box> box;
        if (draw.progressive->map.edge == BlurMap2D::Edge::Bounded) {
            box = {.pixels = getAreaPixels(placement), .leavesRest = draw.progressive->map.area.has_value()};
        }

        blurProgressively(*draw.progressive, placement, box, {.image = image, .chain = targets.chain, .atlas = targets.atlas, .result = targets.image}, draw.read, load);
        return;
    }

    if (draw.blurPixels > 0.0F) {
        blurInto(image, targets.chain, -1.0F, draw.blurPixels, draw.read);
        filter(targets.chain.front()[0], targets.image, -1.0F, {}, draw.read, load);
    } else {
        copy(image, targets.image, draw.read, load);
    }
}

math::Rect2D FrameSubmitter::getGlassSource(const math::Rect2D& read, const GlassDraw& draw, const graphics::RenderTarget& image) noexcept {
    if (draw.blurPixels <= 0.0F) {
        return read;
    }

    const int width = image.getWidth();
    const int height = image.getHeight();
    const std::size_t levels = draw.progressive ? BlurPyramid2D::getLevelCount(width, height, draw.blurPixels) : getBlurLevel(width, height, draw.blurPixels) + 1;
    return read.expanded(BlurPyramid2D::getMargin(levels));
}

std::optional<math::Rect2D> FrameSubmitter::getCommandPixels(const Canvas& canvas, const Command& command, const math::Rect2D& passRect) const {
    const std::optional<math::Rect2D> units = getCommandBounds(command);
    if (!units) {
        return std::nullopt;
    }

    const math::Transform2D& placed = command.transform;
    const std::array<math::Vec2, 4> corners{placed.apply(units->getMin()), placed.apply({units->getRight(), units->y}), placed.apply(units->getMax()), placed.apply({units->x, units->getBottom()})};
    return getPixels(canvas, corners, passRect, true).intersection(getClipScissor(canvas, command.clip, passRect));
}

// The quads of sprites, glyphs and shapes, the vertices of meshes and the bounds of baked batches hold what their draws change, while the quads of effects reach past their sprites by an outline and a glow, and image blends, groups and metaballs cover areas of their own.
std::optional<math::Rect2D> FrameSubmitter::getCommandBounds(const Command& command) const {
    if (command.program == Program::Glass) {
        return math::Geometry2D::bounds(state.glasses[command.first].corners);
    }

    if (command.batch != nullptr) {
        return command.batch->bounds;
    }

    // The GPU writes what a buffer draw covers, so the CPU cannot tell.
    if (command.bufferDraw >= 0) {
        return std::nullopt;
    }

    std::optional<math::Rect2D> bounds;
    const auto merge = [&bounds](const math::Rect2D& next) { bounds = bounds ? bounds->merged(next) : next; };
    switch (command.program) {
    case Program::Mesh:
        for (std::size_t index = command.first; index < command.first + command.count; ++index) {
            const GpuVertex& vertex = state.vertices[state.uploadIndices[index]];
            merge(math::Rect2D{vertex.position[0], vertex.position[1], 0.0F, 0.0F});
        }

        return bounds;
    case Program::Shape:
        for (std::size_t index = command.first; index < command.first + command.count; ++index) {
            merge(uploaded[index].getShapeBounds());
        }

        return bounds;
    case Program::Sprite:
    case Program::Text:
    case Program::PlainText:
    case Program::Recolor:
    case Program::Batch:
    case Program::GradientText: {
        const std::size_t stride = getStride(command);
        for (std::size_t index = command.first; index < command.first + command.count; index += stride) {
            merge(uploaded[index].getBounds());
        }

        return bounds;
    }
    case Program::Box:
    case Program::BoxShadow: {
        const std::size_t stride = getStride(command);
        for (std::size_t index = command.first; index < command.first + command.count; index += stride) {
            merge(BoxInstance::getBounds(uploaded.subspan(index, stride), command.program == Program::BoxShadow));
        }

        return bounds;
    }
    case Program::ImageBlend:
    case Program::Composite:
    case Program::Light:
    case Program::Metaball:
    case Program::DistanceField:
    case Program::ShadowedDistanceField:
    case Program::Filter:
    case Program::ProgressiveBlur:
    case Program::MappedBlur:
    case Program::Effect:
    case Program::Backdrop:
    case Program::Glass:
    case Program::LitComposite:
    case Program::PlainComposite:
    case Program::ShadowedLight:
    case Program::UniformLight:
    case Program::ShadowedUniformLight:
        break;
    }

    return std::nullopt;
}

// The shape, or the triangles of its polygon, draws over the image behind it, read at its own pixels, with the program of the glass or the shape program of its material.
void FrameSubmitter::drawGlass(const Canvas& canvas, const Command& command, const Matrix& matrix, const math::Rect2D& passRect) {
    const GlassDraw& draw = state.glasses[command.first];
    if (draw.read.isEmpty()) {
        return;
    }

    const GlassTargets& targets = state.glassTargets[draw.targets];
    const Shade& shade = state.shades[command.shade];
    const auto blend = static_cast<std::uint8_t>(command.blend);
    const PassTarget2D pass = PassTarget2D::Offscreen;
    state.getGpu().applyPipeline(shade.material != nullptr ? state.getMaterialPipeline(*shade.material, Program::Glass, blend, pass, passLayout) : state.getPipeline(Program::Glass, blend, pass, passLayout, draw.polygon ? GlassDraw::kPolygonFeature : 0));
    applyClip(canvas, command.clip, passRect);
    const graphics::TextureResource& behind = *targets.image.getTexture().getResource();
    applyUniforms(matrix, command.blend, passRect.getSize());
    applyDraw(command.fade, command.transform, getTextureForm(behind), command.tint);
    applyShade(shade, pass, Program::Glass, command.blend);

    gpu::Device::Bindings bindings;
    if (draw.polygon) {
        bindings.vertexBuffers[0] = state.vertexBuffer.get();
        bindings.indexBuffer = state.indexBuffer.get();
    } else {
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>((glassBase + draw.instance) * sizeof(GpuInstance));
    }

    if (shade.material != nullptr) {
        bindMaterial(bindings, shade, behind, pass, Program::Glass);
    } else {
        bindings.textures[RendererState::kSpriteTexture] = behind.getImage();
        bindings.samplers[RendererState::kSpriteSampler] = behind.getSampler();
        const Glass& glass = draw.glass;
        const GlassParams params{
            .look = {0.0F, 0.0F, glass.refraction, glass.rim},
            .tint = {glass.tint.r, glass.tint.g, glass.tint.b, glass.tint.a},
            .rim = {glass.rimWidth, 0.0F, 0.0F, 0.0F},
            .grade = getGradeParams(getGlassGrade(glass)),
        };
        applyBlock(RendererState::kFragmentBlock, params);
        if (draw.polygon) {
            const GlassDraw::Polygon& polygon = *draw.polygon;
            applyBlock(RendererState::kPolygonBlock, PolygonGlassParams{
                                                         .form = {polygon.ramp, polygon.borderWidth, polygon.half, polygon.rotation},
                                                         .fill = {polygon.fill.r, polygon.fill.g, polygon.fill.b, polygon.fill.a},
                                                         .border = {polygon.border.r, polygon.border.g, polygon.border.b, polygon.border.a},
                                                     });
        }
    }

    state.getGpu().applyBindings(bindings);
    if (draw.polygon) {
        state.getGpu().draw(static_cast<int>(draw.polygon->first), static_cast<int>(draw.polygon->count), 1);
    } else {
        state.getGpu().draw(0, 4, 1);
    }

    ++state.stats.drawCalls;
}

void FrameSubmitter::drawMetaball(const Command& command, const Matrix& matrix) {
    const MetaballDraw& draw = state.metaballs[command.first];
    const graphics::TextureResource& field = *state.fields[draw.field].getTexture().getResource();

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kMetaballField] = field.getImage();
    bindings.samplers[0] = field.getSampler();
    state.getGpu().applyBindings(bindings);

    MetaballVertexParams vertex{.viewProjection = matrix};
    vertex.area[0] = draw.area.x;
    vertex.area[1] = draw.area.y;
    vertex.area[2] = draw.area.width;
    vertex.area[3] = draw.area.height;
    vertex.field[0] = static_cast<float>(RendererState::getOutputColors(command.blend));
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, getTextureForm(field), command.tint);

    const Renderer2D::MetaballStyle& style = draw.style;
    const MetaballFragmentParams fragment{
        .fill = {style.color.r, style.color.g, style.color.b, style.color.a},
        .outlineColor = {style.outlineColor.r, style.outlineColor.g, style.outlineColor.b, style.outlineColor.a},
        .levels = {style.threshold, style.outlineWidth, 0.0F, 0.0F},
    };
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The field is a texture over its area, which its draw covers with one quad, and the march toward a light reads it at the points of the area.
void FrameSubmitter::drawDistanceField(const Command& command, const Matrix& matrix) {
    const DistanceFieldDraw& draw = state.distanceFields[command.first];
    const graphics::TextureResource& field = *command.texture;

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kDistanceField] = field.getImage();
    bindings.samplers[0] = field.getSampler();
    state.getGpu().applyBindings(bindings);

    const Vector area{draw.area.x, draw.area.y, draw.area.width, draw.area.height};
    MetaballVertexParams vertex{.viewProjection = matrix, .area = area};
    vertex.field[0] = static_cast<float>(RendererState::getOutputColors(command.blend));
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, getTextureForm(field), command.tint);

    const Renderer2D::DistanceFieldStyle& style = draw.style;
    const math::Vec2 light = style.light.value_or(math::Vec2{});
    const FieldFragmentParams fragment{
        .fill = {style.fill.r, style.fill.g, style.fill.b, style.fill.a},
        .outlineColor = {style.outlineColor.r, style.outlineColor.g, style.outlineColor.b, style.outlineColor.a},
        .glowColor = {style.glowColor.r, style.glowColor.g, style.glowColor.b, style.glowColor.a},
        .shadowColor = {style.shadowColor.r, style.shadowColor.g, style.shadowColor.b, style.shadowColor.a},
        .sizes = {style.outlineWidth, style.glowRadius, style.softness, 0.0F},
        .light = {light.x, light.y, draw.cellSize.x, draw.cellSize.y},
        .area = area,
    };
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The triangle of the composite and filter programs covers the viewport, and turns with the images of a swapchain pass.
void FrameSubmitter::applyTurn() {
    const Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, state.getGpu().getPassTurns());
    const TurnParams params{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    applyBlock(RendererState::kTurnBlock, params);
}

// The viewport of a pass whose images are turned a quarter takes the width of the window as its height.
void FrameSubmitter::applyUniforms(const Matrix& matrix, graphics::BlendMode::Type blend, math::Vec2 viewport) {
    const bool across = (state.getGpu().getPassTurns() & 1) != 0;
    const std::array<float, 2> pixels = across ? std::array{viewport.y, viewport.x} : std::array{viewport.x, viewport.y};
    const VertexParams params{.viewProjection = matrix, .premultiply = static_cast<float>(RendererState::getOutputColors(blend)), .viewport = pixels};
    applyBlock(RendererState::kVertexBlock, params);
}

void FrameSubmitter::applyDraw(std::uint32_t fade, const math::Transform2D& transform, TextureForm form, math::Color tint) {
    DrawParams params{.tint = {tint.r, tint.g, tint.b, tint.a}};
    if (fade != 0) {
        const auto [begin, count] = state.fades[fade - 1U];
        for (std::uint32_t index = 0; index < count; ++index) {
            const FadeEdge edge = state.fadeEdges[begin + index].through(transform);
            const std::size_t lane = index % 4U;
            Vector& x = index < 4U ? params.x : params.moreX;
            Vector& y = index < 4U ? params.y : params.moreY;
            Vector& shift = index < 4U ? params.offset : params.moreOffset;
            x[lane] = edge.slope.x;
            y[lane] = edge.slope.y;
            shift[lane] = edge.offset;
        }

        params.fadeCount = static_cast<float>(count);
    }

    params.textureForm = static_cast<float>(form);
    applyBlock(RendererState::kDrawBlock, params);
}

// A texture without mipmaps, such as the atlas of text, a render target or a dynamic texture, has a single level.
FrameSubmitter::TextureForm FrameSubmitter::getTextureForm(const graphics::TextureResource& texture) const noexcept {
    if (&texture == state.white.getResource().get()) {
        return TextureForm::White;
    }

    return texture.getOptions().mipmaps.value_or(false) ? TextureForm::Levels : TextureForm::SingleLevel;
}

// Alpha and opaque draws cover the surface and the info by straight alpha and premultiplied draws by premultiplied alpha, while adding, multiplying and screen draws leave them, and multiplying draws also leave the emission.
void FrameSubmitter::applyShade(const Shade& shade, PassTarget2D pass, Program program, graphics::BlendMode::Type blend) {
    if (pass == PassTarget2D::LitScene) {
        using Mode = graphics::BlendMode::Type;
        const float covers = blend == Mode::Alpha || blend == Mode::Opaque ? 1.0F : (blend == Mode::Premultiplied ? 2.0F : 0.0F);
        const LitParams lit{
            .surface = {shade.specular, shade.emission, shade.unshaded ? 1.0F : 0.0F, covers},
            .info = {static_cast<float>(shade.lightMask) / 255.0F, static_cast<float>(shade.layer + 128) / 255.0F, shade.normalMap != nullptr ? shade.shininess / 255.0F : 0.0F, blend == Mode::Multiply ? 1.0F : 0.0F},
        };
        applyBlock(RendererState::kLitBlock, lit);
    }

    if (shade.material == nullptr) {
        return;
    }

    // Each uniform block of the material shader that the program declares takes its part of the copied values.
    const graphics::Shader::Program& made = state.getMaterialProgram(*shade.material, program, pass);
    std::size_t offset = shade.uniformBegin;
    for (const graphics::Shader::Block& block : shade.material->shader.getBlocks()) {
        if (std::find(made.blocks.begin(), made.blocks.end(), block.slot) != made.blocks.end()) {
            state.getGpu().applyUniforms(block.slot, std::as_bytes(std::span(state.uniformBytes).subspan(offset, block.size)));
        }

        offset += block.size;
    }
}

void FrameSubmitter::bindBatch(gpu::Device::Bindings& bindings, const Shade& shade, const graphics::TextureResource& texture, PassTarget2D pass) {
    bindings.textures[RendererState::kSpriteTexture] = texture.getImage();
    for (std::size_t index = 0; index < shade.batchTextures.size(); ++index) {
        bindings.textures[RendererState::kBatchTextures + index] = shade.batchTextures[index]->getImage();
    }

    bindings.samplers[RendererState::kSpriteSampler] = texture.getSampler();
    if (pass == PassTarget2D::LitScene) {
        bindings.textures[RendererState::kNormalTexture] = (shade.normalMap != nullptr ? shade.normalMap : state.white.getResource().get())->getImage();
    }
}

void FrameSubmitter::bindMaterial(gpu::Device::Bindings& bindings, const Shade& shade, const graphics::TextureResource& texture, PassTarget2D pass, Program program) {
    const graphics::Shader::Program& made = state.getMaterialProgram(*shade.material, program, pass);
    for (const int slot : made.textures) {
        bindings.textures[static_cast<std::size_t>(slot)] = getMaterialTexture(shade, texture, program, slot).getImage();
    }

    for (const auto& [sampler, view] : made.samplers) {
        bindings.samplers[static_cast<std::size_t>(sampler)] = getMaterialTexture(shade, texture, program, view).getSampler();
    }
}

const graphics::TextureResource& FrameSubmitter::getMaterialTexture(const Shade& shade, const graphics::TextureResource& texture, Program program, int slot) const {
    const std::vector<graphics::Shader::TextureSlot>& textures = shade.material->shader.getTextures();
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (textures[index].slot == slot) {
            return *state.shadeTextures[shade.textureBegin + index];
        }
    }

    if (program == Program::Batch && slot >= RendererState::kBatchTextures) {
        return *shade.batchTextures[static_cast<std::size_t>(slot - RendererState::kBatchTextures)];
    }

    return slot == 0 ? texture : *state.white.getResource();
}

} // namespace haylen::graphics2d
