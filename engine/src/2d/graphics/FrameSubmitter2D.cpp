#include "2d/graphics/FrameSubmitter2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "2d/graphics/BlurKernel2D.hpp"
#include "2d/graphics/BoxInstance2D.hpp"
#include "2d/graphics/FrameStorage2D.hpp"
#include "2d/graphics/MaterialResource2D.hpp"
#include "2d/graphics/RendererState2D.hpp"
#include "2d/graphics/StaticBatchResource2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics2d {

const PostProcess2D FrameSubmitter2D::kNoPostProcess{};

template <typename Block> void FrameSubmitter2D::applyBlock(int slot, const Block& block) {
    static_assert(sizeof(VertexParams) == RendererState2D::kVertexBlockSize && sizeof(DrawParams) == RendererState2D::kDrawBlockSize && sizeof(LitParams) == RendererState2D::kLitBlockSize && sizeof(LightParams) == 64 && sizeof(CompositeParams) == 192 && sizeof(FilterParams) == 32 && sizeof(TurnParams) == 16);
    static_assert(sizeof(BlendVertexParams) == 144 && sizeof(BlendFragmentParams) == 160 && sizeof(BackdropVertexParams) == 128 && sizeof(BackdropFragmentParams) == 96 && sizeof(MetaballVertexParams) == 112 && sizeof(MetaballFragmentParams) == 48 && sizeof(FieldFragmentParams) == 112 && sizeof(GlassParams) == 128 && sizeof(PolygonGlassParams) == 48 && sizeof(FieldVertexParams) == 96);
    state.getGpu().applyUniforms(slot, std::as_bytes(std::span(&block, 1)));
}

FrameSubmitter2D::Matrix FrameSubmitter2D::transformed(const Matrix& matrix, const math::Transform2D& transform) noexcept {
    Matrix result = matrix;
    for (std::size_t row = 0; row < 4; ++row) {
        result[row] = matrix[row] * transform.a + matrix[4 + row] * transform.b;
        result[4 + row] = matrix[row] * transform.c + matrix[4 + row] * transform.d;
        result[12 + row] = matrix[row] * transform.tx + matrix[4 + row] * transform.ty + matrix[12 + row];
    }

    return result;
}

FrameSubmitter2D::Matrix FrameSubmitter2D::projection(const math::Transform2D& view, math::Vec2 viewSize) noexcept {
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

FrameSubmitter2D::Matrix FrameSubmitter2D::projection(const Canvas2D& canvas) noexcept {
    if (!canvas.part) {
        return projection(canvas.view, canvas.viewSize);
    }

    const math::Vec2 unitsPerPixel = canvas.viewSize / canvas.part->pass;
    return projection(math::Transform2D::translation(-(canvas.part->pixels.getMin() * unitsPerPixel)) * canvas.view, canvas.part->pixels.getSize() * unitsPerPixel);
}

bool FrameSubmitter2D::isInstanced(const DrawItem2D& item) noexcept {
    return (item.program == Program2D::Sprite || item.program == Program2D::Text || item.program == Program2D::PlainText || item.program == Program2D::Recolor || item.program == Program2D::Effect || item.program == Program2D::Shape || item.program == Program2D::Batch || item.program == Program2D::GradientText || item.program == Program2D::Box || item.program == Program2D::BoxShadow) && item.batch == nullptr && item.bufferDraw < 0;
}

// The vector images and the shadow atlas of the frame reach the GPU with the dynamic textures, which the composer uploads once for every renderer.
void FrameSubmitter2D::prepare() {
    clearFrame();
    prepareTargets();
    castShadows();
    buildCommands();
    state.vectors.stage(state.frame);
    state.ramps.stage();
    if (shadowWrite) {
        composer.addImageWrite(*shadowWrite);
    }
}

void FrameSubmitter2D::clearFrame() noexcept {
    instanceCursor = 0;
    splatBase = 0;
    glassBase = 0;
    uploaded = {};
    commandFloor = 0;
    identity = true;
    passLayout = {};
    shadowWrite.reset();
    screenGlass = false;
    countedCaptures.clear();
    filterDraws.clear();
    progressiveDraws.clear();
}

void FrameSubmitter2D::prepareTargets() {
    std::size_t litCount = 0;
    for (Canvas2D& canvas : state.canvases) {
        if (canvas.isComposited()) {
            canvas.litIndex = litCount++;
            canvas.uniformLighting = canvas.isLit() && takesLightsAlike(canvas);
            canvas.emits = canvas.uniformLighting && hasEmission(canvas);
        }

        if (canvas.hasPostMaterials()) {
            canvas.postShade = state.shades.size();
            for (const Material2D& material : canvas.options.postProcess->materials) {
                state.addMaterialShade(material);
            }
        }

        const bool drawsOnScreen = !countsDraws(canvas) && !canvas.isComposited() && canvas.kind != Canvas2D::Kind::Target && canvas.capture == 0;
        screenGlass = screenGlass || (canvas.glass && drawsOnScreen);
    }

    FrameStorage2D::reserveFor(state.litTargets, litCount);
    state.litTargets.assign(litCount, {});
}

// The draws of one shade take the lights alike, and distortion draws never reach the scene. A light reaches a draw when its item mask shares a bit with the light mask of the draw and the layer of the draw lies in its range.
bool FrameSubmitter2D::takesLightsAlike(const Canvas2D& canvas) const {
    std::optional<std::uint32_t> checked;
    for (std::size_t index = canvas.itemBegin; index < canvas.itemEnd; ++index) {
        const DrawItem2D& item = state.items[index];
        if (item.distortion || checked == item.shade) {
            continue;
        }

        checked = item.shade;
        const Shade2D& shade = state.shades[item.shade];
        if (shade.material != nullptr || shade.normalMap != nullptr) {
            return false;
        }

        for (std::size_t light = canvas.lightBegin; light < canvas.lightEnd; ++light) {
            const lighting2d::Light2D& drawn = state.lights[light].light;
            if (drawn.affects(shade.lightMask, shade.layer) != drawn.affects(kBackgroundLightMask, kBackgroundLayer)) {
                return false;
            }
        }
    }

    return true;
}

bool FrameSubmitter2D::hasEmission(const Canvas2D& canvas) const {
    const std::span<const DrawItem2D> items = std::span(state.items).subspan(canvas.itemBegin, canvas.itemEnd - canvas.itemBegin);
    // clang-format off
    return std::ranges::any_of(items, [this](const DrawItem2D& item) {
        const Shade2D& shade = state.shades[item.shade];
        return !item.distortion && (shade.emission > 0.0F || shade.unshaded);
    });
    // clang-format on
}

// Every shadowed light takes one row of the atlas, and the rows are cast in parallel from the occluders of their canvas.
void FrameSubmitter2D::castShadows() {
    if (state.lights.empty()) {
        return;
    }

    std::vector<std::pair<LightDraw2D*, const Canvas2D*>>& casts = state.shadowCasts;
    for (const Canvas2D& canvas : state.canvases) {
        for (std::size_t index = canvas.lightBegin; index < canvas.lightEnd; ++index) {
            LightDraw2D& draw = state.lights[index];
            if (draw.light.castsShadows) {
                draw.shadowRow = static_cast<int>(casts.size());
                FrameStorage2D::append(casts, {&draw, &canvas});
            }
        }
    }

    // Lights without shadows never read the atlas, so it only has to exist for them.
    if (casts.empty() && state.shadowRows > 0) {
        return;
    }

    const std::size_t rows = std::max<std::size_t>(casts.size(), 1);
    if (state.shadowRows < static_cast<int>(rows)) {
        state.shadowRows = static_cast<int>(std::bit_ceil(static_cast<unsigned>(std::max<std::size_t>(rows, 8))));
        state.shadowImage = state.device.makeImage({.width = lighting2d::ShadowMap2D::kRowTexels, .height = state.shadowRows, .format = gpu::Device::PixelFormat::R32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-shadow-atlas"});
    }

    FrameStorage2D::reserveFor(state.shadowTexels, rows * lighting2d::ShadowMap2D::kRowTexels);
    state.shadowTexels.assign(rows * lighting2d::ShadowMap2D::kRowTexels, lighting2d::ShadowMap2D::kClear);
    // clang-format off
    state.jobs.parallelFor(0, casts.size(), 1, [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const auto& [draw, canvas] = casts[index];
            const std::span<float> row(state.shadowTexels.data() + index * lighting2d::ShadowMap2D::kRowTexels, lighting2d::ShadowMap2D::kRowTexels);
            const std::span<const lighting2d::ShadowMap2D::Segment> segments(state.segments.data() + canvas->segmentBegin, canvas->segmentEnd - canvas->segmentBegin);
            draw->axis = lighting2d::ShadowMap2D::cast(draw->light, segments, canvas->getWorldBounds(), row);
        }
    });
    // clang-format on

    // The rows of the lights of the frame go to the GPU with the dynamic textures of the frame, and the rows past them, which no light of the frame samples, keep what they held.
    const gpu::Device::Region region{0, 0, lighting2d::ShadowMap2D::kRowTexels, static_cast<int>(rows)};
    shadowWrite = gpu::Device::ImageWrite{.image = state.shadowImage.get(), .region = region, .pixels = std::as_bytes(std::span(state.shadowTexels))};
    state.stats.uploadedBytes += shadowWrite->pixels.size();
    state.stats.shadows = casts.size();
}

// Orders every canvas, groups compatible neighbors into commands and lays instance data out in draw order.
void FrameSubmitter2D::buildCommands() {
    std::vector<std::uint32_t>& order = state.itemOrder;
    std::uint32_t expected = 0;
    bool inOrder = true;

    for (Canvas2D& canvas : state.canvases) {
        const std::size_t drawn = canvas.itemEnd - canvas.itemBegin;
        FrameStorage2D::reserveFor(order, drawn);
        order.resize(drawn);
        std::iota(order.begin(), order.end(), static_cast<std::uint32_t>(canvas.itemBegin));
        // clang-format off
        std::sort(order.begin(), order.end(), [&](std::uint32_t lhs, std::uint32_t rhs) {
            const DrawItem2D& a = state.items[lhs];
            const DrawItem2D& b = state.items[rhs];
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
void FrameSubmitter2D::appendCanvas(const std::vector<std::uint32_t>& order, bool distortion, std::uint32_t& expected, bool& inOrder) {
    commandFloor = state.commands.size();

    for (const std::uint32_t index : order) {
        const DrawItem2D& item = state.items[index];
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

void FrameSubmitter2D::append(const DrawItem2D& item) {
    Command2D command{.program = item.program, .blend = item.blend, .clip = item.clip, .fade = item.fade, .shade = item.shade, .part = item.part, .texture = item.texture, .batch = item.batch, .bufferDraw = item.bufferDraw, .transform = item.transform, .tint = item.tint, .count = item.count, .cornerFirst = item.cornerFirst, .cornerCount = item.cornerCount, .features = item.features, .even = item.even};

    if (item.bufferDraw >= 0) {
        command.first = 0;
    } else if (item.program == Program2D::Mesh) {
        command.first = static_cast<std::uint32_t>(state.uploadIndices.size());
        const auto first = state.indices.begin() + static_cast<std::ptrdiff_t>(item.first);
        FrameStorage2D::reserveFor(state.uploadIndices, state.uploadIndices.size() + item.count);
        state.uploadIndices.insert(state.uploadIndices.end(), first, first + static_cast<std::ptrdiff_t>(item.count));
    } else if (item.program == Program2D::Glass) {
        command.first = item.first;
        placePolygon(state.glasses[item.first]);
    } else if (item.program == Program2D::ImageBlend || item.program == Program2D::Backdrop || item.program == Program2D::Metaball || item.program == Program2D::DistanceField || item.program == Program2D::ShadowedDistanceField) {
        command.first = item.first;
    } else if (item.batch == nullptr) {
        command.first = static_cast<std::uint32_t>(instanceCursor);
        FrameStorage2D::append(state.placements, {item.first, item.count});
        instanceCursor += item.count;
    }

    // Neighbors that share state and continue each other's data become one draw call.
    if (state.commands.size() > commandFloor) {
        Command2D& previous = state.commands.back();
        const bool sameShade = previous.shade == command.shade || state.shades[previous.shade].matches(state.shades[command.shade]);
        const bool samePlacement = previous.transform == command.transform && previous.tint == command.tint;
        const bool sameCorners = previous.cornerFirst == command.cornerFirst && previous.cornerCount == command.cornerCount;
        const bool sameState = previous.program == command.program && previous.features == command.features && previous.blend == command.blend && previous.clip == command.clip && previous.fade == command.fade && previous.part == command.part && sameShade && previous.texture == command.texture && samePlacement && sameCorners;
        const bool single = command.program == Program2D::ImageBlend || command.program == Program2D::Backdrop || command.program == Program2D::Metaball || command.program == Program2D::Glass || command.program == Program2D::DistanceField || command.program == Program2D::ShadowedDistanceField;
        const bool mergeable = !single && previous.batch == nullptr && command.batch == nullptr && previous.bufferDraw < 0 && command.bufferDraw < 0 && previous.first + previous.count == command.first;
        if (sameState && mergeable) {
            previous.count += command.count;
            previous.even = previous.even && command.even;
            return;
        }
    }

    FrameStorage2D::append(state.commands, command);
}

// The triangles of a glass with a polygon move into the indices of the frame as those of a mesh do, and the glass takes their place there.
void FrameSubmitter2D::placePolygon(GlassDraw2D& draw) {
    if (!draw.polygon) {
        return;
    }

    const auto first = state.indices.begin() + static_cast<std::ptrdiff_t>(draw.polygon->first);
    const auto placed = static_cast<std::uint32_t>(state.uploadIndices.size());
    FrameStorage2D::reserveFor(state.uploadIndices, state.uploadIndices.size() + draw.polygon->count);
    state.uploadIndices.insert(state.uploadIndices.end(), first, first + static_cast<std::ptrdiff_t>(draw.polygon->count));
    draw.polygon->first = placed;
}

// The splats of metaball fields and the shapes of glass follow the instances of the draws in the same buffer.
void FrameSubmitter2D::upload() {
    const std::vector<GpuInstance2D>* source = &state.instances;
    if (!identity) {
        FrameStorage2D::reserveFor(state.upload, instanceCursor);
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
        state.ensureBuffer(state.instanceBuffer, state.instanceCapacity, total, sizeof(GpuInstance2D), false);
    }

    writeInstances(*source, 0);
    writeInstances(state.splats, splatBase);
    writeInstances(state.glassInstances, glassBase);
    writeBuffer(state.vertexBuffer, state.vertexCapacity, std::as_bytes(std::span(state.vertices)), sizeof(GpuVertex2D), false);
    writeBuffer(state.indexBuffer, state.indexCapacity, std::as_bytes(std::span(state.uploadIndices)), sizeof(std::uint32_t), true);
    writeBuffer(state.cornerBuffer, state.cornerCapacity, std::as_bytes(std::span(state.outlineStrips)), sizeof(float) * 2, false);

    // Every light takes the slot of its index, so the canvases draw their own ranges of the buffer.
    FrameStorage2D::reserveFor(state.lightInstances, state.lights.size());
    state.lightInstances.resize(state.lights.size());

    for (const Canvas2D& canvas : state.canvases) {
        const math::Rect2D bounds = canvas.getWorldBounds();
        for (std::size_t index = canvas.lightBegin; index < canvas.lightEnd; ++index) {
            state.lightInstances[index] = LightInstance2D::make(state.lights[index], bounds);
        }
    }

    writeBuffer(state.lightBuffer, state.lightCapacity, std::as_bytes(std::span(state.lightInstances)), sizeof(LightInstance2D), false);

    state.stats.instances = source->size();
    state.stats.vertices = state.vertices.size();
    state.stats.indices = state.uploadIndices.size();
}

void FrameSubmitter2D::writeInstances(std::span<const GpuInstance2D> data, std::size_t offset) {
    if (data.empty()) {
        return;
    }

    state.getGpu().writeBuffer(state.instanceBuffer.get(), offset * sizeof(GpuInstance2D), std::as_bytes(data));
    state.stats.uploadedBytes += data.size_bytes();
}

void FrameSubmitter2D::writeBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::span<const std::byte> data, std::size_t elementSize, bool indexBuffer) {
    if (data.empty()) {
        return;
    }

    state.ensureBuffer(buffer, capacity, data.size() / elementSize, elementSize, indexBuffer);
    state.getGpu().writeBuffer(buffer.get(), 0, data);
    state.stats.uploadedBytes += data.size();
}

graphics::RenderGraph& FrameSubmitter2D::getGraph() const noexcept {
    return composer.getRenderGraph();
}

GraphImage2D FrameSubmitter2D::createImage(std::string_view name, math::Vec2 size, gpu::Device::PixelFormat format) {
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    return {.version = getGraph().createImage(name, {.width = width, .height = height, .format = format}), .width = width, .height = height, .layout = {.color = format}};
}

GraphImage2D FrameSubmitter2D::importTarget(std::string_view name, const graphics::RenderTarget& target) {
    return {.version = getGraph().importTarget(name, target), .width = target.getWidth(), .height = target.getHeight(), .layout = {.color = target.getTexture().getFormat(), .samples = target.getOptions().sampleCount}};
}

graphics::RenderGraph::Pass FrameSubmitter2D::addPass(std::string_view name, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment, graphics::RenderGraph::Execute execute) {
    const graphics::RenderGraph::Pass pass = getGraph().addPass(name, std::move(execute));
    image.version = getGraph().writeColor(pass, image.version, attachment);
    return pass;
}

void FrameSubmitter2D::beginDraws(const PassLayout2D& layout) {
    passLayout = layout;
    state.stats.passes += getGraph().opensDevicePass() ? 1U : 0U;
}

// Canvases add their passes in the order the frame recorded them, so a capture renders once the canvases it holds have their offscreen passes, and before any later canvas that draws its texture. The images of the groups of a canvas render right before it, in the debug group of the canvas.
void FrameSubmitter2D::addOffscreenPasses(std::size_t entry) {
    const std::size_t index = state.entryCanvases[entry];
    Canvas2D& canvas = state.canvases[index];
    const std::size_t firstGroup = index - canvas.groups;
    const std::size_t levels = canvas.groups > 0 ? measureGroups(firstGroup, index) : 0;
    if (countsDraws(canvas)) {
        return;
    }

    getGraph().pushGroup("haylen-canvas2d");
    for (std::size_t level = 0; level < levels; ++level) {
        addGroups(firstGroup, index, level);
    }

    static_cast<void>(addCanvas(canvas));
    getGraph().popGroup();
}

GraphImage2D FrameSubmitter2D::addCanvas(Canvas2D& canvas) {
    addFields(canvas);
    return canvas.drawsThroughScene() ? addCompositedCanvas(canvas) : addPlainCanvas(canvas);
}

// The groups inside a canvas come before it, so the boxes of the groups that a canvas draws are known by the time it is measured.
std::size_t FrameSubmitter2D::measureGroups(std::size_t firstGroup, std::size_t canvasIndex) {
    std::size_t levels = 0;
    for (std::size_t index = firstGroup; index <= canvasIndex; ++index) {
        const Canvas2D& canvas = state.canvases[index];
        std::size_t level = 0;
        bool shaded = false;
        for (std::size_t place = canvas.sceneBegin; place < canvas.distortEnd; ++place) {
            const Command2D& command = state.commands[place];
            level = std::max(level, showGroup(canvas, command));
            shaded = shaded || state.shades[command.shade].material != nullptr;
        }

        levels = std::max(levels, level);
        if (canvas.group) {
            GroupImage2D& image = state.groupImages[canvas.groupImage];
            image.level = level;
            image.whole = image.whole || shaded || canvas.drawsThroughScene() || canvas.glass || canvas.metaballEnd > canvas.metaballBegin;
            image.drawn = getDrawnPixels(canvas, state.getPassRect(canvas));
            measureBlurs(canvas, image);
        }
    }

    hideGroups(firstGroup, canvasIndex);
    return levels;
}

void FrameSubmitter2D::measureBlurs(const Canvas2D& canvas, GroupImage2D& image) noexcept {
    const int width = static_cast<int>(image.pass.x);
    const int height = static_cast<int>(image.pass.y);
    if (canvas.progressive) {
        image.blurLevels = BlurPyramid2D::getLevelCount(width, height, canvas.progressive->getLargestRadius());
    } else if (canvas.blurPixels > 0.0F) {
        image.blurLevels = getBlurLevel(width, height, canvas.blurPixels) + 1;
    }

    if (canvas.shadowPixels > 0.0F) {
        image.blurLevels = std::max(image.blurLevels, getBlurLevel(width, height, canvas.shadowPixels) + 1);
    }

    if (image.blurLevels > 0) {
        image.reach = BlurPyramid2D::getMargin(image.blurLevels);
    }
}

// The groups inside a group that nothing shows show nothing either. A group comes before the canvas that draws it, so the way back from the last canvas reaches every group after the one around it.
void FrameSubmitter2D::hideGroups(std::size_t firstGroup, std::size_t canvasIndex) noexcept {
    for (std::size_t index = canvasIndex; index-- > firstGroup;) {
        const Canvas2D& canvas = state.canvases[index];
        if (!getGroupImage(canvas).shown.isEmpty()) {
            continue;
        }

        for (std::size_t place = canvas.sceneBegin; place < canvas.distortEnd; ++place) {
            const Command2D& command = state.commands[place];
            if (!drawsGroup(command)) {
                continue;
            }

            const BlendDraw2D& draw = state.blends[command.first];
            state.groupImages[*draw.group].shown = {};
            if (draw.shape) {
                state.groupImages[*draw.shape].shown = {};
            }
        }
    }
}

bool FrameSubmitter2D::drawsGroup(const Command2D& command) const noexcept {
    return (command.program == Program2D::ImageBlend || command.program == Program2D::Backdrop) && state.blends[command.first].group.has_value();
}

math::Vec2 FrameSubmitter2D::getPassStart(const Canvas2D& canvas, const math::Rect2D& passRect) noexcept {
    return canvas.part ? passRect.getMin() - canvas.part->pixels.getMin() : passRect.getMin();
}

math::Vec2 FrameSubmitter2D::getGroupOffset(const Canvas2D& canvas, const BlendDraw2D& draw) const noexcept {
    return canvas.view.applyVector(draw.offset) * (state.groupImages[*draw.group].pass / canvas.viewSize);
}

// A composite shows its group inside its clip, and a mask that keeps the inside of its shape shows it only where that shape drew. The shape draws no more than the composite reads of it. A group with a drop shadow composites twice, so it shows what either of them does.
std::size_t FrameSubmitter2D::showGroup(const Canvas2D& canvas, const Command2D& command) {
    if (!drawsGroup(command)) {
        return 0;
    }

    const BlendDraw2D& draw = state.blends[command.first];
    const math::Rect2D passRect = state.getPassRect(canvas);
    const math::Rect2D clip = getClipScissor(canvas, command.clip, passRect);
    GroupImage2D& image = state.groupImages[*draw.group];
    if (clip.isEmpty()) {
        return 0;
    }

    const math::Rect2D seen = getTouched(clip.translated(-passRect.getMin() - getGroupOffset(canvas, draw)));
    const math::Rect2D shown = image.whole || image.drawn.isEmpty() ? image.drawn : image.drawn.expanded(image.reach).intersection(image.part).intersection(seen);
    if (image.whole) {
        image.shown = image.part;
    } else if (!shown.isEmpty()) {
        image.shown = image.shown.isEmpty() ? shown : image.shown.merged(shown);
    }

    if (!draw.shape) {
        return image.level + 1;
    }

    GroupImage2D& shape = state.groupImages[*draw.shape];
    if (!image.whole && !shape.whole && !draw.blend.reversed) {
        image.shown = image.shown.intersection(shape.drawn);
    }

    shape.shown = shape.whole && !image.shown.isEmpty() ? shape.part : image.shown;
    return std::max(image.level, shape.level) + 1;
}

// The groups of a level draw no group of the same level, so those that need no more than their own pixels share images, and so do those that blur alike. A group with a progressive blur, one that holds one that reads a copy of what lies below it, and one with a blur that draws up to the edge of its pass take an image of their own.
void FrameSubmitter2D::addGroups(std::size_t firstGroup, std::size_t end, std::size_t level) {
    std::vector<std::size_t>& order = state.groupOrder;
    order.clear();
    state.blurOrder.clear();
    for (std::size_t index = firstGroup; index < end; ++index) {
        Canvas2D& canvas = state.canvases[index];
        GroupImage2D& image = state.groupImages[canvas.groupImage];
        if (image.level != level || image.shown.isEmpty()) {
            continue;
        }

        if (!image.whole && image.blurLevels == 0 && !canvas.backdrop) {
            FrameStorage2D::append(order, index);
            continue;
        }

        if (!image.whole) {
            holdGroup(canvas, image);
            if (!canvas.backdrop && !canvas.progressive && liesInside(image)) {
                FrameStorage2D::append(state.blurOrder, index);
                continue;
            }
        }

        image.image = addCanvas(canvas);
        addGroupBlurs(canvas, image.image);
    }

    if (!order.empty()) {
        placeGroups();
        addAtlases();
    }

    if (!state.blurOrder.empty()) {
        addBlurredGroups();
    }
}

// A blur goes on past the edge of an image with the pixels at that edge, so a group that the edge of its pass cuts keeps that edge as the edge of its image, and its blur does not fade there.
bool FrameSubmitter2D::liesInside(const GroupImage2D& image) noexcept {
    return image.drawn.x > 0.0F && image.drawn.y > 0.0F && image.drawn.getRight() < image.pass.x && image.drawn.getBottom() < image.pass.y;
}

bool FrameSubmitter2D::blursAlike(std::size_t lhs, std::size_t rhs) const noexcept {
    const Canvas2D& left = state.canvases[lhs];
    const Canvas2D& right = state.canvases[rhs];
    return left.blurPixels == right.blurPixels && left.shadowPixels == right.shadowPixels && left.getColorFormat() == right.getColorFormat();
}

void FrameSubmitter2D::addBlurredGroups() {
    std::vector<std::size_t>& order = state.blurOrder;
    // clang-format off
    std::ranges::sort(order, [this](std::size_t lhs, std::size_t rhs) {
        const Canvas2D& left = state.canvases[lhs];
        const Canvas2D& right = state.canvases[rhs];
        const auto leftKey = std::tuple(left.getColorFormat(), left.blurPixels, left.shadowPixels, -getGroupImage(left).part.height, lhs);
        return leftKey < std::tuple(right.getColorFormat(), right.blurPixels, right.shadowPixels, -getGroupImage(right).part.height, rhs);
    });
    // clang-format on
    std::span<const std::size_t> rest = order;
    while (!rest.empty()) {
        std::size_t count = 1;
        while (count < rest.size() && blursAlike(rest.front(), rest[count])) {
            ++count;
        }

        placeBlurredGroups(rest.first(count));
        for (std::span<const std::size_t> left = rest.first(count); !left.empty();) {
            left = left.subspan(addBlurredPage(left));
        }

        rest = rest.subspan(count);
    }
}

// Every place starts where every size of the blurs starts a texel, as the part of the pass that lies there does, so a group looks the same wherever it lies.
void FrameSubmitter2D::placeBlurredGroups(std::span<const std::size_t> alike) {
    const GroupImage2D& first = getGroupImage(state.canvases[alike.front()]);
    state.groupAtlas.begin(first.pass, {.gap = first.reach, .step = std::ldexp(1.0F, static_cast<int>(first.blurLevels))});
    for (const std::size_t index : alike) {
        GroupImage2D& image = getGroupImage(state.canvases[index]);
        const GroupAtlas2D::Place place = state.groupAtlas.add(image.part.getSize());
        image.place = place.position;
        image.page = place.page;
    }
}

// The passes of the groups draw into one image and none of them reads it, so the graph runs them in one pass of the device.
std::size_t FrameSubmitter2D::addBlurredPage(std::span<const std::size_t> groups) {
    const GroupImage2D& first = getGroupImage(state.canvases[groups.front()]);
    std::size_t count = 1;
    while (count < groups.size() && getGroupImage(state.canvases[groups[count]]).page == first.page) {
        ++count;
    }

    const std::span<const std::size_t> page = groups.first(count);
    GraphImage2D image = createImage("haylen-groups2d", math::Vec2::max(state.groupAtlas.getPageSize(first.page), first.size), state.canvases[page.front()].getColorFormat());
    gpu::Device::Load load = gpu::Device::Load::Clear;
    for (const std::size_t index : page) {
        const Canvas2D& canvas = state.canvases[index];
        addCommands(canvas, {.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = state.getPassRect(canvas)}, image, {.load = load});
        load = gpu::Device::Load::Keep;
    }

    for (const std::size_t index : page) {
        getGroupImage(state.canvases[index]).image = image;
    }

    addSharedBlurs(page, image);
    return count;
}

// The image holds every pixel that the blurs of what shows read, and starts where every size of the blurs starts a texel in the image of a whole pass too, so a group that moves keeps the look of its blur. Its size grows in coarse steps, which leave the blurs as many sizes as the whole pass does.
void FrameSubmitter2D::holdGroup(Canvas2D& canvas, GroupImage2D& image) noexcept {
    const math::Rect2D read = image.shown.expanded(image.reach).intersection(image.drawn.expanded(image.reach)).intersection(image.part);
    const float step = std::ldexp(1.0F, static_cast<int>(image.blurLevels));
    image.part = math::Rect2D::fromMinMax(math::Vec2::floor(read.getMin() / step) * step, read.getMax());
    const float smallest = step * static_cast<float>(BlurPyramid2D::kSmallest);
    image.size = GroupAtlas2D::getImageSize(math::Vec2::max(image.part.getSize(), {smallest, smallest}), image.pass);
    canvas.part = {.pass = image.pass, .pixels = image.part};
}

void FrameSubmitter2D::placeGroups() {
    // clang-format off
    std::ranges::sort(state.groupOrder, [this](std::size_t lhs, std::size_t rhs) {
        const float left = getGroupImage(state.canvases[lhs]).shown.height;
        const float right = getGroupImage(state.canvases[rhs]).shown.height;
        return left != right ? left > right : lhs < rhs;
    });
    // clang-format on
    state.groupAtlas.begin(getGroupImage(state.canvases[state.groupOrder.front()]).pass, {});
    for (const std::size_t index : state.groupOrder) {
        Canvas2D& canvas = state.canvases[index];
        GroupImage2D& image = getGroupImage(canvas);
        const GroupAtlas2D::Place place = state.groupAtlas.add(image.shown.getSize());
        image.part = image.shown;
        image.place = place.position;
        image.page = place.page;
        canvas.part = {.pass = image.pass, .pixels = image.part};
    }
}

// The passes of a page draw into one image and none of them reads it, so the graph runs them in one pass of the device.
void FrameSubmitter2D::addAtlases() {
    const std::vector<std::size_t>& order = state.groupOrder;
    std::size_t begin = 0;
    while (begin < order.size()) {
        const std::size_t page = getGroupImage(state.canvases[order[begin]]).page;
        GraphImage2D image = createImage("haylen-groups2d", state.groupAtlas.getPageSize(page), state.canvases[order[begin]].getColorFormat());
        std::size_t end = begin;
        for (; end < order.size() && getGroupImage(state.canvases[order[end]]).page == page; ++end) {
            const Canvas2D& canvas = state.canvases[order[end]];
            const gpu::Device::Load load = end == begin ? gpu::Device::Load::Clear : gpu::Device::Load::Keep;
            addCommands(canvas, {.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = state.getPassRect(canvas)}, image, {.load = load});
        }

        for (; begin < end; ++begin) {
            getGroupImage(state.canvases[order[begin]]).image = image;
        }
    }
}

GroupImage2D& FrameSubmitter2D::getGroupImage(const Canvas2D& canvas) const noexcept {
    return state.groupImages[canvas.groupImage];
}

// The image of a group lives in the graph of the frame, and a render target canvas draws into the target of the app.
GraphImage2D FrameSubmitter2D::makeDestination(const Canvas2D& canvas) {
    return canvas.group ? createImage("haylen-group2d", getGroupImage(canvas).size, canvas.getColorFormat()) : importTarget("haylen-target2d", canvas.target);
}

void FrameSubmitter2D::addMipmaps(const Canvas2D& canvas, const GraphImage2D& image) {
    if (!canvas.group) {
        composer.addMipmaps(canvas.target, image.version);
    }
}

// The fields of the metaball draws of a canvas lie side by side in shared images at half the resolution of the canvas, each no larger than the pixels that its surface can cover, so many small surfaces fill one image in one pass.
void FrameSubmitter2D::addFields(const Canvas2D& canvas) {
    placeFields(canvas);
    for (std::size_t begin = canvas.metaballBegin; begin < canvas.metaballEnd;) {
        const std::size_t page = state.metaballs[begin].page;
        GraphImage2D image{};
        std::size_t end = begin;
        for (; end < canvas.metaballEnd && state.metaballs[end].page == page; ++end) {
            if (!image.isValid() && !state.metaballs[end].texels.isEmpty()) {
                image = createImage("haylen-metaballs2d", state.fieldAtlas.getPageSize(page), gpu::Device::PixelFormat::Rgba8);
                addPass("haylen-metaballs2d", image, {}, [this, &canvas, end, page](const graphics::RenderGraph&) { drawFields(canvas, end, page); });
            }
        }

        for (; begin < end; ++begin) {
            if (!state.metaballs[begin].texels.isEmpty()) {
                state.metaballs[begin].field = image;
            }
        }
    }
}

// A field keeps the grid of texels of the whole canvas and a texel around its surface, which the linear filter reads at the edge, so a surface looks the same wherever its field lies. A surface out of the canvas takes no room.
void FrameSubmitter2D::placeFields(const Canvas2D& canvas) {
    if (canvas.metaballBegin == canvas.metaballEnd) {
        return;
    }

    const math::Vec2 whole = getFieldSize(canvas);
    const math::Rect2D shown = math::Rect2D::fromMinMax({}, whole).expanded(1.0F);
    state.fieldAtlas.begin(shown.getSize(), {});
    std::size_t page = 0;
    for (std::size_t index = canvas.metaballBegin; index < canvas.metaballEnd; ++index) {
        MetaballDraw2D& draw = state.metaballs[index];
        const math::Transform2D view = getFieldView(canvas, draw, whole);
        const math::Rect2D& area = draw.area;
        const std::array<math::Vec2, 4> corners{view.apply(area.getMin()), view.apply({area.getRight(), area.y}), view.apply(area.getMax()), view.apply({area.x, area.getBottom()})};
        draw.texels = getTouched(math::Geometry2D::bounds(corners)).expanded(1.0F).intersection(shown);
        draw.page = page;
        if (!draw.texels.isEmpty()) {
            const GroupAtlas2D::Place place = state.fieldAtlas.add(draw.texels.getSize());
            draw.place = place.position;
            draw.page = place.page;
            page = place.page;
        }
    }
}

math::Vec2 FrameSubmitter2D::getFieldSize(const Canvas2D& canvas) const {
    return math::Vec2::max(math::Vec2::round(state.getPassRect(canvas).getSize() * 0.5F), {1.0F, 1.0F});
}

// Takes the units of a metaball draw to the texels of a field as large as the canvas.
math::Transform2D FrameSubmitter2D::getFieldView(const Canvas2D& canvas, const MetaballDraw2D& draw, math::Vec2 whole) noexcept {
    return math::Transform2D::scaling(whole / canvas.viewSize) * canvas.view * draw.transform;
}

// Every point of a metaball draw adds its soft circle to its field, whose viewport keeps it apart from the others of the page. The first draw is one with a field.
void FrameSubmitter2D::drawFields(const Canvas2D& canvas, std::size_t first, std::size_t page) {
    beginDraws(state.metaballs[first].field.layout);
    const BoundImage kernel = getBoundImage(*state.metaball.getResource());
    const math::Vec2 unitsPerTexel = canvas.viewSize / getFieldSize(canvas);
    for (std::size_t index = first; index < canvas.metaballEnd && state.metaballs[index].page == page; ++index) {
        const MetaballDraw2D& draw = state.metaballs[index];
        if (draw.texels.isEmpty()) {
            continue;
        }

        const math::Vec2 size = draw.texels.getSize();
        const math::Rect2D viewport{draw.place.x, draw.place.y, size.x, size.y};
        const math::Transform2D view = math::Transform2D::translation(-(draw.texels.getMin() * unitsPerTexel)) * canvas.view;
        state.getGpu().applyViewport(viewport);
        state.getGpu().applyPipeline(state.getPipeline(Program2D::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Additive), PassTarget2D::Offscreen, passLayout));
        state.getGpu().applyScissor(viewport);
        applyUniforms(transformed(projection(view, size * unitsPerTexel), draw.transform), graphics::BlendMode::Type::Additive, size, getHalfTexel({1.0F, 1.0F}));
        applyDraw(0, {}, kernel.form);

        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>((splatBase + draw.first) * sizeof(GpuInstance2D));
        bindings.textures[RendererState2D::kSpriteTexture] = kernel.image;
        bindings.samplers[RendererState2D::kSpriteSampler] = kernel.sampler;
        state.getGpu().applyBindings(bindings);
        state.getGpu().draw(0, 4, static_cast<int>(draw.count));
        ++state.stats.drawCalls;
    }
}

GraphImage2D FrameSubmitter2D::addPlainCanvas(const Canvas2D& canvas) {
    if (canvas.kind != Canvas2D::Kind::Target) {
        return {};
    }

    GraphImage2D image = makeDestination(canvas);
    if (canvas.backdrop) {
        state.litTargets[canvas.litIndex].backdrop = createImage("haylen-backdrop2d", image.getSize(), canvas.getColorFormat());
    }

    const math::Color clear = canvas.options.clear.value_or(math::Color::transparent()).getPremultiplied();
    addCommands(canvas, {.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = state.getPassRect(canvas)}, image, {.clear = clear});
    addMipmaps(canvas, image);
    return image;
}

// The images of colors, the scene, the emission, the backdrop, bloom, blur and the post-processing, take the color format of the canvas, while the images of data and the distortion map keep 8 bits.
GraphImage2D FrameSubmitter2D::addCompositedCanvas(Canvas2D& canvas) {
    LitTargets2D& targets = state.litTargets[canvas.litIndex];
    const math::Vec2 size = state.getPassRect(canvas).getSize();
    const gpu::Device::PixelFormat colors = canvas.getColorFormat();
    targets.scene = createImage("haylen-scene2d", size, colors);
    const math::Rect2D full{0.0F, 0.0F, targets.scene.getSize().x, targets.scene.getSize().y};
    const math::Color clear = canvas.options.clear.value_or(canvas.kind == Canvas2D::Kind::Target ? math::Color::transparent() : composer.getClearColor()).getPremultiplied();

    // The distortion map blurs by a deviation that grows with the bend distance, so the slope the composite bends the image along stays smooth and never folds the image into copies of itself, whatever the sharp edges of the textures of the distortion draws.
    if (canvas.distortEnd > canvas.distortBegin) {
        const PostProcess2D& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
        GraphImage2D coverage = createImage("haylen-distortion2d", size, gpu::Device::PixelFormat::Rgba8);
        addCommands(canvas, {.begin = canvas.distortBegin, .end = canvas.distortEnd, .pass = PassTarget2D::Offscreen, .rect = full}, coverage, {});
        targets.distortion = addBlur(coverage, -1.0F, post.distortion * kBendDeviation / BlurPyramid2D::kDeviation * full.width / std::max(canvas.viewSize.x, 1.0F));
    }

    if (canvas.backdrop) {
        targets.backdrop = createImage("haylen-backdrop2d", size, colors);
    }

    // The draws of a canvas whose draws take the lights alike color its scene as they would without light, which is what the color image of a lit pass holds.
    const Draws draws{.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = full};
    if (canvas.isLit() && (!canvas.uniformLighting || canvas.emits)) {
        addLitDraws(canvas, draws, targets, clear);
    } else {
        addCommands(canvas, draws, targets.scene, {.clear = clear});
    }

    if (canvas.isLit()) {
        addLights(canvas, targets);
    }

    addPostChain(canvas, targets);
    if (canvas.kind != Canvas2D::Kind::Target) {
        return {};
    }

    // A render target canvas takes its finished image the way a world canvas reaches the screen.
    GraphImage2D image = makeDestination(canvas);
    addFinal(canvas, PassTarget2D::Offscreen, image, {.clear = clear});
    addMipmaps(canvas, image);
    return image;
}

// Commands that read what the image holds under them, a group that blends with what lies below it and glass, end the pass before them, and the passes that make what they read come before the pass that goes on over what the image holds. Glass that reads no pixel ends nothing, and a run without commands still clears its image.
void FrameSubmitter2D::addCommands(const Canvas2D& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment) {
    graphics::RenderGraph::Attachment opening = attachment;
    Draws run = draws;
    if (const std::optional<math::Color> cover = takeCover(canvas, run, image.getSize())) {
        opening = {.clear = *cover};
    }

    for (std::size_t index = run.begin; index < draws.end; ++index) {
        const Command2D& command = state.commands[index];
        const bool glass = command.program == Program2D::Glass;
        if ((!glass && command.program != Program2D::Backdrop) || !showsGroup(command) || !showsPixels(canvas, command.clip, draws.rect)) {
            continue;
        }

        if (glass && draws.pass != PassTarget2D::Offscreen) {
            throw std::logic_error("A glass draws only into a pass that draws into an image.");
        }

        if (glass && state.glasses[command.first].ready) {
            continue;
        }

        if (!glass && state.blends[command.first].copied) {
            continue;
        }

        const std::optional<std::size_t> last = glass ? joinGlasses(canvas, index, draws, image) : std::nullopt;
        if (glass && !last) {
            continue;
        }

        run.end = index;
        if (run.begin < run.end || opening.load != gpu::Device::Load::Keep) {
            addDraws(canvas, run, image, opening);
        }

        opening = {.load = gpu::Device::Load::Keep};
        run.begin = index;
        if (last) {
            addGlasses(canvas, index, *last, draws.rect, image);
        } else {
            const math::Rect2D below = joinBackdrops(canvas, index, draws);
            addCopy(image, state.litTargets[canvas.litIndex].backdrop, below);
        }
    }

    run.end = draws.end;
    if (run.begin < run.end || opening.load != gpu::Device::Load::Keep) {
        addDraws(canvas, run, image, opening);
    }
}

// The commands lie in the order they draw in, so a rectangle that covers the image at the start of the run hides everything before it, and the graph leaves out the passes whose pixels nothing shows.
std::optional<math::Color> FrameSubmitter2D::takeCover(const Canvas2D& canvas, Draws& draws, math::Vec2 size) {
    std::optional<math::Color> cover;
    while (draws.begin < draws.end && coversWhole(canvas, state.commands[draws.begin], draws, size)) {
        Command2D& command = state.commands[draws.begin];
        const std::uint32_t color = uploaded[command.first].color;
        cover = math::Color::fromRgba8(static_cast<std::uint8_t>(color), static_cast<std::uint8_t>(color >> 8U), static_cast<std::uint8_t>(color >> 16U)) * command.tint.withAlpha(1.0F);
        ++command.first;
        --command.count;
        if (command.count == 0) {
            ++draws.begin;
        }
    }

    return cover;
}

// A pixel belongs to a rectangle when its center does, or one of its samples, which lie further out, so the rectangle has to reach within a hundredth of a pixel of every corner of the image.
bool FrameSubmitter2D::coversWhole(const Canvas2D& canvas, const Command2D& command, const Draws& draws, math::Vec2 size) const {
    constexpr float kInset = 0.01F;
    const bool plain = command.program == Program2D::Sprite && command.batch == nullptr && command.bufferDraw < 0 && command.cornerCount == 0;
    const bool replaces = command.blend == graphics::BlendMode::Type::Alpha || command.blend == graphics::BlendMode::Type::Premultiplied || command.blend == graphics::BlendMode::Type::Opaque;
    if (!plain || !replaces || command.fade != 0 || state.shades[command.shade].material != nullptr || getTextureForm(*command.texture) != TextureForm::White) {
        return false;
    }

    const math::Rect2D whole{0.0F, 0.0F, size.x, size.y};
    const GpuInstance2D& instance = uploaded[command.first];
    const bool opaque = (instance.color >> 24U) == 0xFFU && (instance.flash >> 24U) == 0 && command.tint.a >= 1.0F;
    const bool leans = instance.parameters[2] != 0 || instance.parameters[3] != 0;
    if (!opaque || leans || draws.rect != whole || getClipScissor(canvas, command.clip, draws.rect) != whole) {
        return false;
    }

    const math::Vec2 scale = size / canvas.viewSize;
    std::array<math::Vec2, 4> corners = instance.getCorners();
    for (math::Vec2& corner : corners) {
        corner = canvas.view.apply(command.transform.apply(corner)) * scale;
    }

    const math::Rect2D inner = whole.expanded(-kInset);
    const std::array<math::Vec2, 4> reached{inner.getMin(), math::Vec2{inner.getRight(), inner.getTop()}, inner.getMax(), math::Vec2{inner.getLeft(), inner.getBottom()}};
    return std::ranges::all_of(reached, [&corners](math::Vec2 point) { return math::Geometry2D::contains(corners, point); });
}

// A render target of the app keeps its picture, which the app draws as a texture.
bool FrameSubmitter2D::countsDraws(const Canvas2D& canvas) const noexcept {
    return state.debugView == DebugView2D::Overdraw && canvas.kind != Canvas2D::Kind::Target;
}

// Every draw of the canvas and of its groups goes straight into the destination, which needs none of the images that the canvas would draw on the way.
void FrameSubmitter2D::addCounts(const Canvas2D& canvas, PassTarget2D kind, GraphImage2D& image) {
    const Draws draws{.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = kind, .rect = state.getPassRect(canvas), .counts = true};
    graphics::RenderGraph::Attachment attachment{.load = gpu::Device::Load::Keep};
    if (std::ranges::find(countedCaptures, canvas.capture) == countedCaptures.end()) {
        attachment = {.clear = math::Color::white()};
        FrameStorage2D::append(countedCaptures, canvas.capture);
    }

    addPass("haylen-overdraw2d", image, attachment, makeDraws(canvas, draws, image.layout));
}

// The image of a group and the image of its mask come from canvases of their own, which share the view of the canvas around them, so their draws count in place.
void FrameSubmitter2D::countGroup(std::optional<std::size_t> image, const Draws& draws) {
    // clang-format off
    const auto group = std::ranges::find_if(state.canvases, [image](const Canvas2D& canvas) {
        return canvas.group && canvas.groupImage == image;
    });
    // clang-format on
    if (group == state.canvases.end()) {
        return;
    }

    Draws counted = draws;
    counted.begin = group->sceneBegin;
    counted.end = group->sceneEnd;
    drawCommands(*group, counted);
}

std::uint8_t FrameSubmitter2D::getBlend(const Command2D& command, const Draws& draws) noexcept {
    return draws.counts ? RendererState2D::kOverdrawBlend : static_cast<std::uint8_t>(command.blend);
}

// Most of what fills a screen is a texture, a color or plain text outside every fade, which programs without the other steps draw.
std::uint8_t FrameSubmitter2D::getFeatures(const Command2D& command, PassTarget2D pass, TextureForm form) const noexcept {
    const bool text = command.program == Program2D::PlainText;
    const bool fills = text || command.program == Program2D::Sprite || command.program == Program2D::Mesh || command.program == Program2D::Shape;
    if (!fills || RendererState2D::isLitPass(pass) || command.fade != 0 || (!text && form == TextureForm::PixelArt)) {
        return command.features;
    }

    const bool solid = !text && form == TextureForm::White && (command.program != Program2D::Shape || command.even);
    if (!takesSmall(command, solid)) {
        return command.features;
    }

    return solid ? RendererState2D::kSolidFeature : RendererState2D::kDirectFeature;
}

// The small programs of shapes and glyphs write colors multiplied by their alpha, which the blend `opaque` would keep that way. A color that varies over its draw, from a texture or the vertices of a mesh, reaches the fragment stage before its alpha multiplies it, which `multiply` and `screen` need, and a shape multiplies its texels by their alpha, which those of the blend `premultiplied` hold already.
bool FrameSubmitter2D::takesSmall(const Command2D& command, bool solid) noexcept {
    const RendererState2D::OutputColors colors = RendererState2D::getOutputColors(command.blend);
    if (command.program == Program2D::PlainText || command.program == Program2D::Shape) {
        const bool texels = command.program == Program2D::Shape && !solid;
        return command.blend != graphics::BlendMode::Type::Opaque && !(texels && colors == RendererState2D::OutputColors::Premultiplied);
    }

    return colors != RendererState2D::OutputColors::Premultiply || (solid && command.program == Program2D::Sprite);
}

// Counted draws read white wherever they would read an image that the frame never drew.
FrameSubmitter2D::BoundImage FrameSubmitter2D::getWhite() const {
    return getBoundImage(*state.white.getResource());
}

void FrameSubmitter2D::addDraws(const Canvas2D& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment) {
    const graphics::RenderGraph::Pass pass = addPass("haylen-draws2d", image, attachment, makeDraws(canvas, draws, image.layout));
    readImages(pass, canvas, draws);
}

// A canvas whose draws take the lights alike fills its scene and its emission, and any other one also the surface and the info. The info image starts with the light mask 1 and the layer 0 of draws that set neither, so lights reach the background like such a draw.
void FrameSubmitter2D::addLitDraws(const Canvas2D& canvas, const Draws& draws, LitTargets2D& targets, math::Color clear) {
    const math::Vec2 size = targets.scene.getSize();
    targets.emission = createImage("haylen-emission2d", size, canvas.getColorFormat());
    Draws lit = draws;
    lit.pass = canvas.uniformLighting ? PassTarget2D::LitColors : PassTarget2D::LitScene;
    const graphics::RenderGraph::Pass pass = addPass("haylen-lit-scene2d", targets.scene, {.clear = clear}, makeDraws(canvas, lit, targets.scene.layout));
    targets.emission.version = getGraph().writeColor(pass, targets.emission.version, {.clear = math::Color(0.0F, 0.0F, 0.0F, 0.0F)});
    readImages(pass, canvas, lit);
    if (canvas.uniformLighting) {
        return;
    }

    targets.surface = createImage("haylen-surface2d", size, gpu::Device::PixelFormat::Rgba8);
    targets.info = createImage("haylen-info2d", size, gpu::Device::PixelFormat::Rgba8);

    const std::array<std::pair<GraphImage2D*, math::Color>, 2> others{{
        {&targets.surface, math::Color(0.5F, 0.5F, 0.0F, 0.0F)},
        {&targets.info, math::Color(static_cast<float>(kBackgroundLightMask) / 255.0F, static_cast<float>(kBackgroundLayer + 128) / 255.0F, 0.0F, 0.0F)},
    }};
    for (const auto& [image, color] : others) {
        image->version = getGraph().writeColor(pass, image->version, {.clear = color});
    }
}

graphics::RenderGraph::Execute FrameSubmitter2D::makeDraws(const Canvas2D& canvas, const Draws& draws, const PassLayout2D& layout) {
    // clang-format off
    return [this, &canvas, draws, layout](const graphics::RenderGraph&) {
        beginDraws(layout);
        state.getGpu().applyViewport(draws.rect);
        if (draws.counts) {
            state.getGpu().applyBlendColor(kCountColor);
        }

        drawCommands(canvas, draws);
    };
    // clang-format on
}

// The draws sample the images of the graph that hold the blurs of groups, what lies under groups and behind glass and the fields of metaballs, and every other image is a texture that the frame keeps.
void FrameSubmitter2D::readImages(graphics::RenderGraph::Pass pass, const Canvas2D& canvas, const Draws& draws) {
    graphics::RenderGraph::Resource shared{};
    for (std::size_t index = draws.begin; index < draws.end; ++index) {
        const Command2D& command = state.commands[index];
        if (command.program == Program2D::Metaball) {
            const graphics::RenderGraph::Resource field = state.metaballs[command.first].field.version;
            if (field.isValid() && field != shared) {
                getGraph().read(pass, field);
                shared = field;
            }
        } else if (command.program == Program2D::Glass && !state.glasses[command.first].read.isEmpty()) {
            getGraph().read(pass, state.glasses[command.first].behind.version);
        } else if (command.program == Program2D::ImageBlend || command.program == Program2D::Backdrop) {
            const BlendDraw2D& blend = state.blends[command.first];
            for (const GraphImage2D* read : {findGroupImage(blend), findShape(blend)}) {
                if (read != nullptr && showsGroup(command) && read->version != shared) {
                    getGraph().read(pass, read->version);
                    shared = read->version;
                }
            }
        }

        if (command.program == Program2D::Backdrop && showsGroup(command) && showsPixels(canvas, command.clip, draws.rect)) {
            getGraph().read(pass, state.litTargets[canvas.litIndex].backdrop.version);
        }
    }
}

// A light without shadows whose falloff spreads over many pixels changes so little from one pixel to the next that a map of half the size, read between its texels, holds the same light.
bool FrameSubmitter2D::hasSoftLights(const Canvas2D& canvas, math::Vec2 size) const {
    if (!canvas.uniformLighting || state.lightFormat != gpu::Device::PixelFormat::Rgba16Float) {
        return false;
    }

    const math::Vec2 unit = canvas.view.applyVector({1.0F, 0.0F});
    const float pixels = unit.getLength() * size.x / std::max(canvas.viewSize.x, 1.0F);
    const auto lights = std::span(state.lights).subspan(canvas.lightBegin, canvas.lightEnd - canvas.lightBegin);
    // clang-format off
    return std::ranges::all_of(lights, [pixels](const LightDraw2D& draw) {
        const lighting2d::Light2D& light = draw.light;
        const bool falls = light.type == lighting2d::Light2D::Type::Point && !light.texture.isValid() && light.radius * pixels >= kSoftLightPixels * std::max(light.intensity, 1.0F);
        return !light.castsShadows && draw.bufferDraw < 0 && (falls || light.type == lighting2d::Light2D::Type::Directional);
    });
    // clang-format on
}

void FrameSubmitter2D::addLights(const Canvas2D& canvas, LitTargets2D& targets) {
    const math::Vec2 size = targets.scene.getSize();
    targets.light = createImage("haylen-light2d", hasSoftLights(canvas, size) ? size * 0.5F : size, state.lightFormat);
    const graphics::RenderGraph::Pass pass = addPass("haylen-light2d", targets.light, {.clear = *canvas.options.ambientLight}, [this, &canvas](const graphics::RenderGraph&) { drawLights(canvas); });
    if (!canvas.uniformLighting) {
        getGraph().read(pass, targets.surface.version);
        getGraph().read(pass, targets.info.version);
    }
}

// Neighboring lights that share a blend mode, a shape and whether they cast shadows draw as the instances of one call, in the order the app drew them, where only the lights with shadows take the program that reads the shadow map, and the lights of a light buffer draw as one call of their own. A canvas whose draws take the lights alike skips the lights that miss its background and lights every pixel without reading what covers it.
void FrameSubmitter2D::drawLights(const Canvas2D& canvas) {
    const LitTargets2D& targets = state.litTargets[canvas.litIndex];
    beginDraws(targets.light.layout);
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

        const lighting2d::Light2D& light = state.lights[first].light;
        const graphics::TextureResource& shape = getLightShape(light);
        const bool shadowed = state.lights[first].shadowRow >= 0;
        const bool directional = light.type == lighting2d::Light2D::Type::Directional;
        const std::int32_t bufferDraw = state.lights[first].bufferDraw;
        std::size_t end = first + 1;
        while (bufferDraw < 0 && end < canvas.lightEnd && state.lights[end].bufferDraw < 0 && state.lights[end].light.blend == light.blend && &getLightShape(state.lights[end].light) == &shape && (state.lights[end].shadowRow >= 0) == shadowed && (state.lights[end].light.type == lighting2d::Light2D::Type::Directional) == directional && (!uniform || state.lights[end].light.affects(kBackgroundLightMask, kBackgroundLayer))) {
            ++end;
        }

        const Program2D shaded = shadowed ? Program2D::ShadowedLight : Program2D::Light;
        const Program2D program = uniform ? (shadowed ? Program2D::ShadowedUniformLight : Program2D::UniformLight) : shaded;
        state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(light.blend), PassTarget2D::LightMap, passLayout, directional ? RendererState2D::kDirectionalFeature : std::uint8_t{0}));
        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = bufferDraw >= 0 ? state.bufferDraws[static_cast<std::size_t>(bufferDraw)].vertices.getGpuBuffer() : state.lightBuffer.get();
        bindings.vertexOffsets[1] = bufferDraw >= 0 ? 0 : static_cast<int>(first * sizeof(LightInstance2D));
        bindings.textures[RendererState2D::kLightShape] = shape.getImage();
        bindings.textures[RendererState2D::kLightShadow] = state.shadowImage.get();
        bindings.samplers[RendererState2D::kLightShapeSampler] = shape.getSampler();
        bindings.samplers[RendererState2D::kLightShadowSampler] = nearest;
        if (!uniform) {
            bindings.textures[RendererState2D::kLightSurface] = getGraph().getImage(targets.surface.version);
            bindings.textures[RendererState2D::kLightInfo] = getGraph().getImage(targets.info.version);
            bindings.samplers[RendererState2D::kLightSurfaceSampler] = nearest;
        }

        state.getGpu().applyBindings(bindings);
        applyBlock(RendererState2D::kVertexBlock, vertex);
        if (bufferDraw >= 0) {
            const BufferDraw2D& draw = state.bufferDraws[static_cast<std::size_t>(bufferDraw)];
            state.getGpu().drawIndirect({.arguments = draw.arguments.getGpuBuffer(), .offset = draw.offset});
        } else {
            state.getGpu().draw(0, 4, static_cast<int>(end - first));
        }

        ++state.stats.drawCalls;
        first = end;
    }
}

const graphics::TextureResource& FrameSubmitter2D::getLightShape(const lighting2d::Light2D& light) const {
    return light.texture.isValid() ? *light.texture.getResource() : *state.light.getResource();
}

// A staged canvas composites its first stage into the first post image, where bloom and blur read it, and finishes the image in the destination, or in the other post image when materials follow. The composite of a canvas with materials writes into a post image, and every material but the last draws the image before it into the other one, which leaves the input of the last material in `postImage`.
void FrameSubmitter2D::addPostChain(Canvas2D& canvas, LitTargets2D& targets) {
    const bool staged = canvas.isStaged();
    if (!staged && !canvas.hasPostMaterials()) {
        return;
    }

    for (GraphImage2D& image : targets.post) {
        image = createImage("haylen-post2d", targets.scene.getSize(), canvas.getColorFormat());
    }

    std::size_t current = 0;
    if (staged) {
        const PostProcess2D& post = *canvas.options.postProcess;
        addComposite(canvas, Stage::First, targets.post[0]);

        const float pixels = targets.post[0].getSize().x / std::max(canvas.viewSize.x, 1.0F);
        if (canvas.hasBloom()) {
            targets.bloom = addBlur(targets.post[0], post.bloomThreshold, post.bloomRadius * pixels);
        }

        if (canvas.hasProgressiveBlur()) {
            BlurDraw2D draw{.map = *post.blurMap, .radius = post.blur * pixels};
            draw.map.scale(pixels);
            const math::Transform2D placement = math::Transform2D::scaling({pixels, pixels}) * BlurPyramid2D::place(draw.map.area.value_or(math::Rect2D{0.0F, 0.0F, canvas.viewSize.x, canvas.viewSize.y}));
            const graphics::TextureResource* map = post.blurMap->image.getResource().get();
            targets.blur = createImage("haylen-blur2d", targets.scene.getSize(), canvas.getColorFormat());
            addProgressiveBlur({.blur = draw, .map = map, .placement = placement}, targets.post[0], targets.blur);
        } else if (canvas.hasBlur()) {
            targets.blur = addBlur(targets.post[0], -1.0F, post.blur * pixels);
        }

        if (!canvas.hasPostMaterials()) {
            return;
        }

        addComposite(canvas, Stage::Finish, targets.post[1]);
        current = 1;
    } else {
        addComposite(canvas, Stage::Whole, targets.post[0]);
    }

    // The tones of a canvas map after its last material, which then draws into a post image as well.
    const std::size_t count = canvas.options.postProcess->materials.size();
    const std::size_t intoImages = canvas.options.mapsTones() ? count : count - 1;
    for (std::size_t index = 0; index < intoImages; ++index) {
        GraphImage2D& next = targets.post[1 - current];
        // clang-format off
        const graphics::RenderGraph::Pass pass = addPass("haylen-post-material2d", next, {}, [this, &canvas, index, current, layout = next.layout](const graphics::RenderGraph&) {
            beginDraws(layout);
            drawPostMaterial(canvas.postShade + index, state.litTargets[canvas.litIndex].post[current], PassTarget2D::Offscreen);
        });
        // clang-format on
        getGraph().read(pass, targets.post[current].version);
        current = 1 - current;
    }

    canvas.postImage = current;
}

void FrameSubmitter2D::addComposite(const Canvas2D& canvas, Stage stage, GraphImage2D& destination) {
    // clang-format off
    const graphics::RenderGraph::Pass pass = addPass("haylen-composite2d", destination, {}, [this, &canvas, stage, layout = destination.layout](const graphics::RenderGraph&) {
        beginDraws(layout);
        composite(canvas, PassTarget2D::Offscreen, stage);
    });
    // clang-format on
    readComposite(pass, canvas, stage);
}

void FrameSubmitter2D::readComposite(graphics::RenderGraph::Pass pass, const Canvas2D& canvas, Stage stage) {
    const CompositeImages images = getCompositeImages(canvas, stage);
    for (const GraphImage2D* image : {images.image, images.light, images.emission, images.distortion, images.bloom}) {
        if (image != nullptr) {
            getGraph().read(pass, image->version);
        }
    }
}

// A canvas draws into the swapchain with alpha 1 there unless the window is transparent, or into an image of the format and samples of the pass, which glass reads.
void FrameSubmitter2D::addCompositePasses(std::size_t entry, graphics::FrameTarget& target) {
    const Canvas2D& canvas = state.canvases[state.entryCanvases[entry]];
    const graphics::FramePass& pass = target.getPass();
    const math::Vec2 size = pass.bounds.getSize();
    GraphImage2D image{.version = target.getImage(), .width = static_cast<int>(std::lround(size.x)), .height = static_cast<int>(std::lround(size.y)), .layout = {.color = pass.color, .samples = pass.samples}};
    PassTarget2D kind = PassTarget2D::Offscreen;
    if (pass.kind == graphics::FramePass::Kind::Swapchain) {
        kind = pass.transparent ? PassTarget2D::TransparentSwapchain : PassTarget2D::Swapchain;
        image.layout = {};
    }

    const graphics::RenderGraph::Attachment keep{.load = gpu::Device::Load::Keep};
    if (countsDraws(canvas)) {
        addCounts(canvas, kind, image);
    } else if (canvas.isComposited()) {
        addFinal(canvas, kind, image, keep);
    } else {
        addCommands(canvas, {.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = kind, .rect = state.getPassRect(canvas)}, image, keep);
    }

    target.setImage(image.version);
}

void FrameSubmitter2D::addFinal(const Canvas2D& canvas, PassTarget2D kind, GraphImage2D& destination, const graphics::RenderGraph::Attachment& attachment) {
    // clang-format off
    const graphics::RenderGraph::Pass pass = addPass("haylen-composite2d", destination, attachment, [this, &canvas, kind, rect = state.getPassRect(canvas), layout = destination.layout](const graphics::RenderGraph&) {
        beginDraws(layout);
        state.getGpu().applyViewport(rect);
        state.getGpu().applyScissor(rect);
        drawFinal(canvas, kind);
    });
    // clang-format on
    if (const std::optional<Stage> stage = getFinalStage(canvas)) {
        readComposite(pass, canvas, *stage);
    } else {
        getGraph().read(pass, state.litTargets[canvas.litIndex].post[canvas.postImage].version);
    }
}

std::optional<FrameSubmitter2D::Stage> FrameSubmitter2D::getFinalStage(const Canvas2D& canvas) noexcept {
    if (!canvas.hasPostMaterials()) {
        return canvas.isStaged() ? Stage::Finish : Stage::Whole;
    }

    return canvas.options.mapsTones() ? std::optional(Stage::Tones) : std::nullopt;
}

void FrameSubmitter2D::drawFinal(const Canvas2D& canvas, PassTarget2D pass) {
    if (const std::optional<Stage> stage = getFinalStage(canvas)) {
        composite(canvas, pass, *stage);
        return;
    }

    drawPostMaterial(canvas.postShade + canvas.options.postProcess->materials.size() - 1, state.litTargets[canvas.litIndex].post[canvas.postImage], pass);
}

// The first stage and the whole composite read the scene, the rest reads the blurred image or the image of the first stage, and the tones read what the last material drew.
const GraphImage2D& FrameSubmitter2D::getCompositeImage(const Canvas2D& canvas, Stage stage) const {
    const LitTargets2D& targets = state.litTargets[canvas.litIndex];
    if (stage == Stage::Tones) {
        return targets.post[canvas.postImage];
    }

    if (stage != Stage::Finish) {
        return targets.scene;
    }

    return canvas.hasBlur() ? targets.blur : targets.post[0];
}

// The first stage reads the scene, the light, the emission and the distortion map, and the finish reads the image of the first stage, or its blur, and the bloom.
FrameSubmitter2D::CompositeImages FrameSubmitter2D::getCompositeImages(const Canvas2D& canvas, Stage stage) const {
    const LitTargets2D& targets = state.litTargets[canvas.litIndex];
    CompositeImages images{.image = &getCompositeImage(canvas, stage)};
    const bool before = stage == Stage::Whole || stage == Stage::First;
    const bool after = stage == Stage::Whole || stage == Stage::Finish;
    if (canvas.isLit() && before) {
        images.light = &targets.light;
        images.emission = canvas.uniformLighting && !canvas.emits ? nullptr : &targets.emission;
    }

    if (canvas.distortEnd > canvas.distortBegin && before) {
        images.distortion = &targets.distortion;
    }

    if (canvas.hasBloom() && after) {
        images.bloom = &targets.bloom;
    }

    return images;
}

// The steps that read textures and that a canvas skips stay out of its program: the distortion and the split of the colors belong to the image before bloom and blur, and the lookup texture to what follows them. The tones are 0 where the pass leaves them as they are, 1 for the exposure alone and one more for each curve, which the pass after bloom or blur takes a program of its own for.
std::uint8_t FrameSubmitter2D::getCompositeFeatures(Stage stage, bool effects, bool lookup, bool finishes, std::uint8_t tones) noexcept {
    const std::uint8_t before = effects ? RendererState2D::kEffectsFeature : 0U;
    const std::uint8_t after = lookup ? RendererState2D::kLookupFeature : 0U;
    switch (stage) {
    case Stage::First:
        return static_cast<std::uint8_t>(RendererState2D::kFirstFeature | before);
    case Stage::Finish:
        return static_cast<std::uint8_t>(RendererState2D::kFinishFeature | after | (tones * RendererState2D::kTonesFeature));
    case Stage::Tones:
        return RendererState2D::kTonesFeature;
    case Stage::Whole:
        break;
    }

    if (!effects && !lookup && !finishes) {
        return RendererState2D::kPlainFeature;
    }

    return static_cast<std::uint8_t>(before | after | (tones > 0 ? RendererState2D::kTonesFeature : 0U));
}

// The textures a stage leaves out bind the image it draws, which the shader never reads there.
void FrameSubmitter2D::composite(const Canvas2D& canvas, PassTarget2D pass, Stage stage) {
    const CompositeImages images = getCompositeImages(canvas, stage);
    const PostProcess2D& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
    const bool lit = images.light != nullptr;
    const bool distorts = images.distortion != nullptr;
    const bool blooms = images.bloom != nullptr;
    const bool grades = post.colorLut.isValid() && (stage == Stage::Whole || stage == Stage::Finish);
    const auto viewOf = [this, &images](const GraphImage2D* used) { return getGraph().getImage((used != nullptr ? used : images.image)->version); };

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState2D::kCompositeScene] = viewOf(images.image);
    bindings.textures[RendererState2D::kCompositeLight] = viewOf(images.light);
    bindings.textures[RendererState2D::kCompositeEmission] = lit && images.emission == nullptr ? state.transparent.getResource()->getImage() : viewOf(images.emission);
    bindings.textures[RendererState2D::kCompositeDistortion] = viewOf(images.distortion);
    bindings.textures[RendererState2D::kCompositeBloom] = viewOf(images.bloom);
    bindings.textures[RendererState2D::kCompositeLut] = grades ? post.colorLut.getResource()->getImage() : viewOf(images.image);
    bindings.samplers[0] = state.device.getSampler({.filter = graphics::Texture::Filter::Linear});

    // The pass that writes the destination maps the tones and adds the grain, and a composite that materials read keeps the light above 1 of a canvas of high dynamic range.
    const bool tones = stage == Stage::Tones || (stage != Stage::First && !canvas.hasPostMaterials());
    const bool grains = stage == Stage::Tones || !(canvas.options.mapsTones() && canvas.hasPostMaterials());
    const bool keepsRange = canvas.options.highDynamicRange && stage != Stage::Tones && canvas.hasPostMaterials();
    const Renderer2D::CanvasOptions& options = canvas.options;
    const graphics::ColorVision::Matrix vision = graphics::ColorVision::getMatrix(post.colorVision, post.correctColorVision);

    // An image that nothing grades and whose tones, grain and pixels stay as they are takes the program without those steps.
    const bool graded = post.saturation != 1.0F || post.brightness != 1.0F || post.contrast != 1.0F || post.colorVision != graphics::ColorVision::Kind::Normal;
    const bool finishes = graded || post.pixelate > 0.0F || (grains && (post.grain > 0.0F || post.dither)) || (tones && options.mapsTones()) || keepsRange || stage == Stage::Tones;
    const auto curve = static_cast<std::uint8_t>(tones && options.mapsTones() ? 1U + static_cast<unsigned>(options.toneMapping) : 0U);
    const std::uint8_t features = getCompositeFeatures(stage, distorts || post.chromaticAberration > 0.0F, grades, finishes, curve);
    state.getGpu().applyPipeline(state.getPipeline(lit ? Program2D::LitComposite : Program2D::Composite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout, features));
    state.getGpu().applyBindings(bindings);

    const CompositeParams params{
        .tint = {post.tint.r, post.tint.g, post.tint.b, post.tint.a},
        .fade = {post.fade.r, post.fade.g, post.fade.b, post.fade.a},
        .grading = {post.saturation, post.brightness, post.contrast, grades ? post.colorLutStrength : 0.0F},
        .vignette = {post.vignetteStrength, post.vignetteRadius, std::max(post.vignetteSoftness, kSharpestVignette), blooms ? post.bloomStrength : 0.0F},
        .flags = {distorts ? 1.0F : 0.0F, keepsRange ? 1.0F : 0.0F, 0.0F, 0.0F},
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

void FrameSubmitter2D::addFilter(const GraphImage2D& source, GraphImage2D& destination, float threshold, math::Vec2 step, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    FilterDraw draw = makeFilter(source, destination.getSize(), threshold, step);
    draw.region = region;
    addFilterPass("haylen-blur2d", draw, destination, load);
}

void FrameSubmitter2D::addCopy(const GraphImage2D& source, GraphImage2D& destination, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    addFilterPass("haylen-copy2d", {.source = source, .sampling = graphics::Texture::Filter::Nearest, .region = region}, destination, load);
}

void FrameSubmitter2D::addFilterPass(std::string_view name, FilterDraw draw, GraphImage2D& destination, gpu::Device::Load load) {
    draw.layout = destination.layout;
    const std::size_t index = filterDraws.size();
    const graphics::RenderGraph::Pass pass = addPass(name, destination, {.load = draw.region ? load : gpu::Device::Load::Clear}, [this, index](const graphics::RenderGraph&) { drawFilter(filterDraws[index]); });
    getGraph().read(pass, draw.source.version);
    FrameStorage2D::append(filterDraws, draw);
}

// A step blurs along it, and no step takes the image to the size, half its own or twice as large. A pixel of exactly half the size lies between four texels, which one read averages.
FrameSubmitter2D::FilterDraw FrameSubmitter2D::makeFilter(const GraphImage2D& source, math::Vec2 target, float threshold, math::Vec2 step) noexcept {
    const math::Vec2 size = source.getSize();
    if (step.isZero()) {
        const std::uint8_t features = size == target * 2.0F ? RendererState2D::kHalfFeature : RendererState2D::kShrinkFeature;
        return {.source = source, .features = features, .params = {.taps = {0.5F / size.x, 0.5F / size.y, threshold, 0.0F}}};
    }

    const BlurKernel2D kernel = BlurKernel2D::make(step, size);
    std::uint8_t features = RendererState2D::kWideBlurFeature;
    if (kernel.reads != BlurKernel2D::Reads::Nine) {
        features = kernel.reads == BlurKernel2D::Reads::Three ? RendererState2D::kNearBlurFeature : RendererState2D::kBlurFeature;
    }

    return {.source = source, .features = features, .params = {.taps = kernel.taps, .weights = kernel.weights}};
}

void FrameSubmitter2D::drawFilter(const FilterDraw& draw) {
    beginDraws(draw.layout);
    state.getGpu().applyPipeline(state.getPipeline(Program2D::Filter, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout, draw.features));
    if (draw.viewport) {
        state.getGpu().applyViewport(*draw.viewport);
    }

    if (draw.region) {
        state.getGpu().applyScissor(*draw.region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState2D::kFilterSource] = getGraph().getImage(draw.source.version);
    bindings.samplers[0] = state.device.getSampler({.filter = draw.sampling});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    if (draw.features != 0) {
        applyBlock(0, draw.params);
    }

    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

// The blurs of the filter of a group work on the pixels its draws cover alone, so their cost follows that area and not the radius. The group composites the whole blurred image over the view of its canvas, so every image of a blur clears around the region, where the blur of the transparent pixels of the group is transparent, instead of holding whatever the GPU left there.
void FrameSubmitter2D::addGroupBlurs(const Canvas2D& canvas, const GraphImage2D& image) {
    if (!canvas.progressive && canvas.blurPixels <= 0.0F && canvas.shadowPixels <= 0.0F) {
        return;
    }

    GroupImage2D& group = getGroupImage(canvas);
    const math::Rect2D held = getHeldPixels(group);
    const bool everywhere = held.isEmpty() || held.getSize() == image.getSize();
    const std::optional<math::Rect2D> region = everywhere ? std::nullopt : std::optional(held);
    const std::span<const math::Rect2D> regions = everywhere ? std::span<const math::Rect2D>{} : std::span(&held, 1);
    if (canvas.progressive) {
        group.blur = addProgressiveGroupBlur(canvas, image, region);
    } else if (canvas.blurPixels > 0.0F) {
        group.blur = addBlur(image, -1.0F, canvas.blurPixels, regions, gpu::Device::Load::Clear);
    }

    if (canvas.shadowPixels > 0.0F) {
        group.shadow = addBlur(image, -1.0F, canvas.shadowPixels, regions, gpu::Device::Load::Clear);
    }
}

math::Rect2D FrameSubmitter2D::getHeldPixels(const GroupImage2D& group) noexcept {
    return group.drawn.intersection(group.part).translated(group.place - group.part.getMin());
}

// The blur writes around the pixels of each group alone, so a page costs what its groups cover, and it runs each of its steps in one pass of the device for all of them.
void FrameSubmitter2D::addSharedBlurs(std::span<const std::size_t> groups, const GraphImage2D& image) {
    std::vector<math::Rect2D>& regions = state.blurRegions;
    regions.clear();
    for (const std::size_t index : groups) {
        FrameStorage2D::append(regions, getHeldPixels(getGroupImage(state.canvases[index])));
    }

    const Canvas2D& first = state.canvases[groups.front()];
    const GraphImage2D blur = first.blurPixels > 0.0F ? addBlur(image, -1.0F, first.blurPixels, regions, gpu::Device::Load::Clear) : GraphImage2D{};
    const GraphImage2D shadow = first.shadowPixels > 0.0F ? addBlur(image, -1.0F, first.shadowPixels, regions, gpu::Device::Load::Clear) : GraphImage2D{};
    for (const std::size_t index : groups) {
        GroupImage2D& group = getGroupImage(state.canvases[index]);
        group.blur = blur;
        group.shadow = shadow;
    }
}

// Without an area of its own, the map lies over the box of the pixels that the group drew, or over its whole image when no draw can tell them.
GraphImage2D FrameSubmitter2D::addProgressiveGroupBlur(const Canvas2D& canvas, const GraphImage2D& image, const std::optional<math::Rect2D>& region) {
    const BlurDraw2D& draw = *canvas.progressive;
    const math::Vec2 size = image.getSize();
    const GroupImage2D& group = getGroupImage(canvas);
    const math::Rect2D drawn = region ? group.drawn.translated(-group.part.getMin()) : math::Rect2D{0.0F, 0.0F, size.x, size.y};
    const math::Transform2D placement = draw.area ? getPlacement(canvas, state.getPassRect(canvas)) * *draw.area : BlurPyramid2D::place(drawn);
    std::optional<BlurPyramid2D::Box> box;
    if (draw.map.edge == BlurMap2D::Edge::Bounded) {
        box = {.pixels = getAreaPixels(placement), .leavesRest = true};
    }

    GraphImage2D result = createImage("haylen-blur2d", size, image.layout.color);
    addProgressiveBlur({.blur = draw, .map = draw.map.image.getResource().get(), .placement = placement, .box = box}, image, result, region, gpu::Device::Load::Clear);
    return result;
}

// The pixels of the pass that the draws of a canvas may change, which are all of them when a draw cannot tell.
math::Rect2D FrameSubmitter2D::getDrawnPixels(const Canvas2D& canvas, const math::Rect2D& passRect) const {
    std::optional<math::Rect2D> drawn;
    for (std::size_t index = canvas.sceneBegin; index < canvas.sceneEnd; ++index) {
        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, state.commands[index], passRect);
        if (!pixels) {
            return passRect;
        }

        if (!pixels->isEmpty()) {
            drawn = drawn ? drawn->merged(*pixels) : *pixels;
        }

        if (drawn && drawn->contains(passRect)) {
            break;
        }
    }

    return drawn.value_or(math::Rect2D{});
}

const GraphImage2D* FrameSubmitter2D::findGroupImage(const BlendDraw2D& draw) const noexcept {
    switch (draw.source) {
    case BlendDraw2D::Source::Blur:
        return &state.groupImages[*draw.group].blur;
    case BlendDraw2D::Source::Shadow:
        return &state.groupImages[*draw.group].shadow;
    case BlendDraw2D::Source::Image:
        break;
    }

    return draw.group ? &state.groupImages[*draw.group].image : nullptr;
}

const GraphImage2D* FrameSubmitter2D::findShape(const BlendDraw2D& draw) const noexcept {
    return draw.shape ? &state.groupImages[*draw.shape].image : nullptr;
}

FrameSubmitter2D::BoundImage FrameSubmitter2D::getBlendImage(const GraphImage2D* group, const graphics::Texture& texture) const {
    return group != nullptr ? getBoundImage(*group) : getBoundImage(*texture.getResource());
}

bool FrameSubmitter2D::showsGroup(const Command2D& command) const noexcept {
    return !drawsGroup(command) || !state.groupImages[*state.blends[command.first].group].shown.isEmpty();
}

// The composite of a group covers the pixels that show it, whatever the turn and the zoom of the view.
FrameSubmitter2D::BlendQuad FrameSubmitter2D::getBlendQuad(const BlendDraw2D& draw) const noexcept {
    if (!draw.group) {
        return {.origin = draw.origin, .rows = draw.rows, .columns = draw.columns};
    }

    const GroupImage2D& image = state.groupImages[*draw.group];
    const math::Vec2 first = image.shown.getMin() / image.pass;
    const math::Vec2 share = image.shown.getSize() / image.pass;
    return {
        .origin = draw.origin + draw.rows * first.x + draw.columns * first.y,
        .rows = draw.rows * share.x,
        .columns = draw.columns * share.y,
        .from = getGroupArea(image, image.shown),
        .to = draw.shape ? getGroupArea(state.groupImages[*draw.shape], image.shown) : kWholeImage,
    };
}

FrameSubmitter2D::Vector FrameSubmitter2D::getGroupArea(const GroupImage2D& group, const math::Rect2D& pixels) noexcept {
    if (!group.image.isValid()) {
        return kWholeImage;
    }

    const math::Vec2 size = group.image.getSize();
    const math::Vec2 first = (group.place + pixels.getMin() - group.part.getMin()) / size;
    return {first.x, first.y, pixels.width / size.x, pixels.height / size.y};
}

FrameSubmitter2D::BoundImage FrameSubmitter2D::getBoundImage(const graphics::TextureResource& texture) const {
    return {.image = texture.getImage(), .sampler = texture.getSampler(), .size = {static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())}, .form = getTextureForm(texture)};
}

// The images of the graph hold one level, which draws read with linear filtering.
FrameSubmitter2D::BoundImage FrameSubmitter2D::getBoundImage(const GraphImage2D& image) const {
    return {.image = getGraph().getImage(image.version), .sampler = state.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false}), .size = image.getSize(), .form = TextureForm::SingleLevel};
}

FrameSubmitter2D::GradeParams FrameSubmitter2D::getGradeParams(const Filter2D::ColorMatrix& matrix) noexcept {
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
Filter2D::ColorMatrix FrameSubmitter2D::getGlassGrade(const Glass2D& glass) noexcept {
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

// Nine taps of the blur span four steps on each side, so the steps of a radius are a quarter of it in texels. The image shrinks into smaller sizes until the radius spans at most four texels, where the taps lie a texel or less apart, leave no gap for rings and take the few reads of `BlurKernel2D`, blurs there and grows back size by size, each step averaging four taps around every texel. A blur of a region writes at each size the region moved out by a margin of texels of the smallest size, which holds every texel the taps reach from the region, so it costs what the region covers whatever the radius.
GraphImage2D FrameSubmitter2D::addBlur(const GraphImage2D& image, float threshold, float radius, std::span<const math::Rect2D> regions, gpu::Device::Load load) {
    const std::size_t level = getBlurLevel(image.width, image.height, radius);
    BlurChain chain = createChain(image, level + 1);
    const float reach = std::ldexp(radius * chain[0][0].getSize().x / image.getSize().x, -static_cast<int>(level));
    const float margin = BlurPyramid2D::getMargin(level + 1);
    addBlurStep({.source = image, .destination = chain[0][0], .threshold = threshold}, chain, regions, margin, load);

    for (std::size_t index = 1; index <= level; ++index) {
        addBlurStep({.source = chain[index - 1][0], .destination = chain[index][0], .size = index}, chain, regions, margin, load);
    }

    const float spacing = std::max(reach * 0.25F, 0.5F);
    addBlurStep({.source = chain[level][0], .destination = chain[level][1], .step = {spacing, 0.0F}, .size = level}, chain, regions, margin, load);
    addBlurStep({.source = chain[level][1], .destination = chain[level][0], .step = {0.0F, spacing}, .size = level}, chain, regions, margin, load);

    for (std::size_t index = level; index > 0; --index) {
        addBlurStep({.source = chain[index][0], .destination = chain[index - 1][0], .size = index - 1}, chain, regions, margin, load);
    }

    return chain[0][0];
}

// The regions of a step draw into one image one after the other, so the graph runs them in one pass of the device. Where two of them overlap, both write the same texels, since each texel depends on the size before it alone.
void FrameSubmitter2D::addBlurStep(const BlurStep& step, const BlurChain& chain, std::span<const math::Rect2D> regions, float margin, gpu::Device::Load load) {
    if (regions.empty()) {
        addFilter(step.source, step.destination, step.threshold, step.step, std::nullopt, load);
        return;
    }

    gpu::Device::Load next = load;
    for (const math::Rect2D& region : regions) {
        addFilter(step.source, step.destination, step.threshold, step.step, getChainRegion(region.expanded(margin), chain, step.size), next);
        next = gpu::Device::Load::Keep;
    }
}

// Every size of a chain is half the one before it, starting at half the size of the image, in its format.
FrameSubmitter2D::BlurChain FrameSubmitter2D::createChain(const GraphImage2D& image, std::size_t levels) {
    BlurChain chain;
    for (std::size_t index = 0; index < levels; ++index) {
        const int shift = static_cast<int>(index) + 1;
        const math::Vec2 size{static_cast<float>(image.width >> shift), static_cast<float>(image.height >> shift)};
        for (GraphImage2D& made : chain[index]) {
            made = createImage("haylen-blur2d", size, image.layout.color);
        }
    }

    return chain;
}

// Each size of the image takes the average of four texels of the size before it and blurs over the same few of its own texels, and the resolve mixes the two sizes around the radius of each pixel, so the cost follows the region and not the radius. A group reads the whole result, so its region also takes what the blur spreads around it, while a glass reads its own region alone. A bounded blur keeps only its box in the first size, around which the image is transparent, so no size holds what lies past it.
void FrameSubmitter2D::addProgressiveBlur(const ProgressiveBlur& progressive, const GraphImage2D& image, GraphImage2D& result, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    const std::optional<BlurPyramid2D::Box>& box = progressive.box;
    const std::size_t levels = BlurPyramid2D::getLevelCount(image.width, image.height, progressive.blur.getLargestRadius());
    const std::optional<math::Rect2D> around = region ? std::optional<math::Rect2D>(region->expanded(BlurPyramid2D::getMargin(levels))) : std::nullopt;
    const std::optional<math::Rect2D> kept = box ? std::optional<math::Rect2D>(around ? around->intersection(box->pixels) : box->pixels) : around;
    if (levels == 0 || !progressive.placement.isInvertible() || (kept && kept->isEmpty())) {
        addCopy(image, result, region, load);
        return;
    }

    // Only the result keeps what it held around the region, since nothing reads the sizes there.
    const gpu::Device::Load sizeLoad = load == gpu::Device::Load::Clear ? load : gpu::Device::Load::DontCare;
    BlurChain chain = createChain(image, levels);
    addFilter(image, chain[0][0], -1.0F, {}, getChainRegion(kept, chain, 0), box ? gpu::Device::Load::Clear : sizeLoad);
    for (std::size_t index = 1; index < levels; ++index) {
        addFilter(chain[index - 1][0], chain[index][0], -1.0F, {}, getChainRegion(around, chain, index), sizeLoad);
    }

    for (std::size_t index = 0; index < levels; ++index) {
        addFilter(chain[index][0], chain[index][1], -1.0F, {BlurPyramid2D::kSpacing, 0.0F}, getChainRegion(around, chain, index), sizeLoad);
    }

    const GraphImage2D atlas = addBlurAtlas(image, chain, levels, around);
    const math::Rect2D bounds{0.0F, 0.0F, result.getSize().x, result.getSize().y};
    const bool spreads = load == gpu::Device::Load::Clear && around.has_value();
    const std::optional<math::Rect2D> written = spreads ? std::optional<math::Rect2D>(around->intersection(bounds)) : region;
    const std::size_t index = progressiveDraws.size();
    const graphics::RenderGraph::Pass pass = addPass("haylen-progressive-blur2d", result, {.load = written ? load : gpu::Device::Load::Clear}, [this, index](const graphics::RenderGraph&) { drawProgressive(progressiveDraws[index]); });
    getGraph().read(pass, image.version);
    getGraph().read(pass, atlas.version);

    const graphics::TextureResource* map = progressive.blur.map.kind == BlurMap2D::Kind::Map ? progressive.map : nullptr;
    const BlurPyramid2D::Params params = BlurPyramid2D::makeParams(progressive.blur, progressive.placement, box ? &*box : nullptr, image.width, image.height, levels, atlas.getSize());
    FrameStorage2D::append(progressiveDraws, {.sharp = image, .atlas = atlas, .map = map, .params = params, .region = written, .layout = result.layout});
}

// The passes of the sizes follow each other over one image, so they run in one pass of the device.
GraphImage2D FrameSubmitter2D::addBlurAtlas(const GraphImage2D& image, const BlurChain& chain, std::size_t levels, const std::optional<math::Rect2D>& around) {
    GraphImage2D atlas = createImage("haylen-blur-atlas2d", BlurPyramid2D::getAtlasSize(image.width, image.height, levels), image.layout.color);
    for (std::size_t index = 0; index < levels; ++index) {
        const GraphImage2D& blurred = chain[index][1];
        const math::Rect2D slot = BlurPyramid2D::getSlot(image.width, image.height, index);
        const std::optional<math::Rect2D> part = getChainRegion(around, chain, index);
        const math::Rect2D covered = part ? math::Rect2D{slot.x + part->x, slot.y + part->y, part->width, part->height} : slot;
        FilterDraw draw = makeFilter(blurred, slot.getSize(), -1.0F, {0.0F, BlurPyramid2D::kSpacing});
        draw.region = covered;
        draw.viewport = slot;
        addFilterPass("haylen-blur-atlas2d", draw, atlas, index == 0 ? gpu::Device::Load::DontCare : gpu::Device::Load::Keep);
    }

    return atlas;
}

void FrameSubmitter2D::drawProgressive(const ProgressiveDraw& draw) {
    const Program2D program = draw.map != nullptr ? Program2D::MappedBlur : Program2D::ProgressiveBlur;
    beginDraws(draw.layout);
    state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout));
    if (draw.region) {
        state.getGpu().applyScissor(*draw.region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState2D::kBlurSharp] = getGraph().getImage(draw.sharp.version);
    bindings.textures[RendererState2D::kBlurAtlas] = getGraph().getImage(draw.atlas.version);
    if (draw.map != nullptr) {
        bindings.textures[RendererState2D::kBlurMap] = draw.map->getImage();
    }

    bindings.samplers[0] = state.device.getSampler({.filter = graphics::Texture::Filter::Linear});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    applyBlock(0, draw.params);
    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

math::Transform2D FrameSubmitter2D::getPlacement(const Canvas2D& canvas, const math::Rect2D& passRect) noexcept {
    const math::Vec2 start = getPassStart(canvas, passRect);
    return math::Transform2D::translation(start) * math::Transform2D::scaling((canvas.part ? canvas.part->pass : passRect.getSize()) / canvas.viewSize) * canvas.view;
}

math::Rect2D FrameSubmitter2D::getAreaPixels(const math::Transform2D& placement) noexcept {
    const std::array<math::Vec2, 4> corners{placement.apply({0.0F, 0.0F}), placement.apply({1.0F, 0.0F}), placement.apply({1.0F, 1.0F}), placement.apply({0.0F, 1.0F})};
    const math::Rect2D pixels = math::Geometry2D::bounds(corners);
    return math::Rect2D::fromMinMax(math::Vec2::round(pixels.getMin()), math::Vec2::round(pixels.getMax()));
}

std::size_t FrameSubmitter2D::getBlurLevel(int width, int height, float radius) noexcept {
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

std::optional<math::Rect2D> FrameSubmitter2D::getChainRegion(const std::optional<math::Rect2D>& region, const BlurChain& chain, std::size_t index) noexcept {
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
void FrameSubmitter2D::drawPostMaterial(std::size_t shadeIndex, const GraphImage2D& image, PassTarget2D pass) {
    const Shade2D& shade = state.shades[shadeIndex];
    const BoundImage bound = getBoundImage(image);
    state.getGpu().applyPipeline(state.getMaterialPipeline(*shade.material, Program2D::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout));
    applyUniforms(gpu::SurfaceTurn::turnClip(projection(math::Transform2D::identity(), {1.0F, 1.0F}), state.getGpu().getPassTurns()), graphics::BlendMode::Type::Premultiplied, image.getSize(), getHalfTexel(image.getSize()));
    applyDraw(0, {}, bound.form);
    applyShade(shade, pass, Program2D::Sprite, graphics::BlendMode::Type::Premultiplied);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.vertexBuffers[1] = state.screen.get();
    bindMaterial(bindings, shade, bound, pass, Program2D::Sprite);
    state.getGpu().applyBindings(bindings);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// A pixel belongs to a clip when its center does, so each edge of the clip rounds to the nearest pixel boundary on its own.
math::Rect2D FrameSubmitter2D::getScissor(const Canvas2D& canvas, const math::Rect2D& clip, const math::Rect2D& passRect) noexcept {
    const std::array<math::Vec2, 4> corners{clip.getMin(), math::Vec2{clip.getRight(), clip.getTop()}, clip.getMax(), math::Vec2{clip.getLeft(), clip.getBottom()}};
    const math::Rect2D scissor = getPixels(canvas, corners, passRect, false).intersection(passRect);
    return {scissor.x, scissor.y, std::max(0.0F, scissor.width), std::max(0.0F, scissor.height)};
}

math::Rect2D FrameSubmitter2D::getPixels(const Canvas2D& canvas, const std::array<math::Vec2, 4>& corners, const math::Rect2D& passRect, bool touched) noexcept {
    const math::Vec2 scale = (canvas.part ? canvas.part->pass : passRect.getSize()) / canvas.viewSize;
    const math::Vec2 start = getPassStart(canvas, passRect);
    std::array<math::Vec2, 4> placed = corners;
    for (math::Vec2& corner : placed) {
        corner = canvas.view.apply(corner);
    }

    const math::Rect2D units = math::Geometry2D::bounds(placed);
    const math::Vec2 low = start + units.getMin() * scale;
    const math::Vec2 high = start + units.getMax() * scale;
    if (touched) {
        return getTouched(math::Rect2D::fromMinMax(low, high));
    }

    return math::Rect2D::fromMinMax(math::Vec2::round(low), math::Vec2::round(high));
}

math::Rect2D FrameSubmitter2D::getTouched(const math::Rect2D& area) noexcept {
    return math::Rect2D::fromMinMax(math::Vec2::floor(area.getMin()), {std::ceil(area.getRight()), std::ceil(area.getBottom())});
}

// The clip 0 covers the whole pass.
math::Rect2D FrameSubmitter2D::getClipScissor(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept {
    return clip == 0 ? passRect : getScissor(canvas, state.clips[clip - 1U], passRect);
}

bool FrameSubmitter2D::showsPixels(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept {
    const math::Rect2D scissor = getClipScissor(canvas, clip, passRect);
    return scissor.width > 0.0F && scissor.height > 0.0F;
}

void FrameSubmitter2D::applyClip(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect) {
    state.getGpu().applyScissor(getClipScissor(canvas, clip, passRect));
}

void FrameSubmitter2D::drawCommands(const Canvas2D& canvas, const Draws& draws) {
    const PassTarget2D pass = draws.pass;
    const math::Rect2D& passRect = draws.rect;
    const Matrix matrix = gpu::SurfaceTurn::turnClip(projection(canvas), state.getGpu().getPassTurns());
    gpu::Device::Pipeline currentPipeline;
    graphics::TextureResource* currentTexture = nullptr;
    std::optional<std::uint32_t> currentClip;
    std::uint32_t currentShade = 0;
    std::uint32_t currentFade = 0;
    math::Transform2D currentTransform{};
    math::Color currentTint = math::Color::white();
    TextureForm currentForm = TextureForm::Levels;
    math::Vec2 currentSize{};
    std::uint32_t currentPart = 0;
    std::optional<std::uint32_t> checkedClip;
    bool clipShows = true;

    for (std::size_t index = draws.begin; index < draws.end; ++index) {
        const Command2D& command = state.commands[index];

        // A clip that covers no pixel of the pass hides its commands whole, so they draw nothing and change no state, and no device sees a scissor without pixels.
        if (checkedClip != command.clip) {
            checkedClip = command.clip;
            clipShows = showsPixels(canvas, command.clip, passRect);
        }

        if (!clipShows || !showsGroup(command)) {
            continue;
        }

        const Shade2D& shade = state.shades[command.shade];
        const Matrix placed = transformed(matrix, command.transform);

        if (command.program == Program2D::Backdrop && !draws.counts) {
            drawBackdrop(canvas, command, placed, passRect);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        if (command.program == Program2D::Glass) {
            drawGlass(canvas, command, placed, draws);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const bool field = command.program == Program2D::DistanceField || command.program == Program2D::ShadowedDistanceField;
        const bool group = command.program == Program2D::ImageBlend || command.program == Program2D::Backdrop;
        if (group || command.program == Program2D::Metaball || field) {
            // These apply their own pipeline, uniforms and clip, so the next command applies them again.
            state.getGpu().applyPipeline(state.getPipeline(group ? Program2D::ImageBlend : command.program, getBlend(command, draws), pass, passLayout, command.features));
            applyClip(canvas, command.clip, passRect);
            applyShade(shade, pass, command.program, command.blend);

            if (group) {
                drawImageBlend(command, placed, draws.counts);
            } else if (field) {
                drawDistanceField(command, placed);
            } else {
                drawMetaball(canvas, command, placed, draws.counts);
            }

            // The drop shadow of a group draws its image a second time, whose draws count once.
            if (draws.counts && group && !state.blends[command.first].dropShadow) {
                countGroup(state.blends[command.first].group, draws);
                countGroup(state.blends[command.first].shape, draws);
            }

            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const TextureForm form = getTextureForm(*command.texture, command.program == Program2D::Batch);
        const std::uint8_t blend = getBlend(command, draws);
        const std::uint8_t features = shade.material != nullptr ? std::uint8_t{0} : getFeatures(command, pass, form);
        const gpu::Device::Pipeline pipeline = shade.material != nullptr ? state.getMaterialPipeline(*shade.material, command.program, blend, pass, passLayout) : state.getPipeline(command.program, blend, pass, passLayout, features);
        const bool fresh = pipeline.id != currentPipeline.id;
        if (fresh) {
            state.getGpu().applyPipeline(pipeline);
            currentPipeline = pipeline;
            currentClip.reset();
        }

        const math::Vec2 size{static_cast<float>(command.texture->getWidth()), static_cast<float>(command.texture->getHeight())};
        if (fresh || size != currentSize || command.transform != currentTransform || command.tint != currentTint || command.fade != currentFade || form != currentForm || command.part != currentPart) {
            applyUniforms(placed, command.blend, passRect.getSize(), getTexels(command, size), command.tint);
            if (!RendererState2D::isSmall(command.program, features)) {
                applyDraw(command.fade, command.transform, form, command.tint);
            }

            currentTransform = command.transform;
            currentTint = command.tint;
            currentFade = command.fade;
            currentForm = form;
            currentSize = size;
            currentPart = command.part;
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
            const BufferDraw2D& draw = state.bufferDraws[static_cast<std::size_t>(command.bufferDraw)];
            state.getGpu().drawIndirect({.arguments = draw.arguments.getGpuBuffer(), .offset = draw.offset});
        } else if (command.program == Program2D::Mesh) {
            state.getGpu().draw(static_cast<int>(command.first), static_cast<int>(command.count), 1);
        } else {
            const bool ring = command.program == Program2D::BoxShadow;
            const int corners = command.cornerCount > 0 ? static_cast<int>(command.cornerCount) : RendererState2D::kQuadCorners;
            state.getGpu().draw(ring ? RendererState2D::kQuadCorners : 0, ring ? RendererState2D::kRingCorners : corners, static_cast<int>(command.count / getStride(command)));
        }

        ++state.stats.drawCalls;
    }
}

// A recolored sprite, a sprite with an effect, a sprite of a batch and a glyph with a gradient read the record after their own, a box one more with a gradient, and a shadow of a box the record after its own.
std::size_t FrameSubmitter2D::getStride(const Command2D& command) noexcept {
    switch (command.program) {
    case Program2D::Recolor:
    case Program2D::Effect:
    case Program2D::Batch:
    case Program2D::GradientText:
    case Program2D::BoxShadow:
        return 2;
    case Program2D::Box:
        return BoxInstance2D::getRecordCount(command.features);
    case Program2D::Sprite:
    case Program2D::Text:
    case Program2D::Mesh:
    case Program2D::ImageBlend:
    case Program2D::Composite:
    case Program2D::Light:
    case Program2D::Metaball:
    case Program2D::DistanceField:
    case Program2D::ShadowedDistanceField:
    case Program2D::Filter:
    case Program2D::ProgressiveBlur:
    case Program2D::MappedBlur:
    case Program2D::Shape:
    case Program2D::Backdrop:
    case Program2D::Glass:
    case Program2D::LitComposite:
    case Program2D::ShadowedLight:
    case Program2D::UniformLight:
    case Program2D::ShadowedUniformLight:
    case Program2D::PlainText:
        break;
    }

    return 1;
}

// A program that reads several records of each instance reads each one after the first through another buffer of the same instances.
gpu::Device::Bindings FrameSubmitter2D::makeBindings(const Command2D& command, const Shade2D& shade, PassTarget2D pass) {
    gpu::Device::Bindings bindings;
    if (command.bufferDraw >= 0) {
        const BufferDraw2D& draw = state.bufferDraws[static_cast<std::size_t>(command.bufferDraw)];
        const bool mesh = command.program == Program2D::Mesh;
        bindings.vertexBuffers[0] = mesh ? draw.vertices.getGpuBuffer() : state.quad.get();
        bindings.vertexBuffers[1] = mesh ? gpu::Device::Buffer{} : draw.vertices.getGpuBuffer();
        bindings.indexBuffer = mesh ? draw.indices.getGpuBuffer() : gpu::Device::Buffer{};
    } else if (command.program == Program2D::Mesh) {
        bindings.vertexBuffers[0] = state.vertexBuffer.get();
        bindings.indexBuffer = state.indexBuffer.get();
    } else if (command.cornerCount > 0) {
        bindings.vertexBuffers[0] = state.cornerBuffer.get();
        bindings.vertexOffsets[0] = static_cast<int>(command.cornerFirst * sizeof(float) * 2);
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>(command.first * sizeof(GpuInstance2D));
    } else {
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = command.batch != nullptr ? command.batch->buffer.get() : state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>(command.first * sizeof(GpuInstance2D));
    }

    const std::size_t stride = getStride(command);
    for (std::size_t record = 1; record < stride; ++record) {
        bindings.vertexBuffers[record + 1] = state.instanceBuffer.get();
        bindings.vertexOffsets[record + 1] = static_cast<int>((command.first + record) * sizeof(GpuInstance2D));
    }

    if (command.program == Program2D::Recolor) {
        bindings.textures[RendererState2D::kPartMask] = shade.partMask->getImage();
    }

    if (shade.material != nullptr) {
        bindMaterial(bindings, shade, getBoundImage(*command.texture), pass, command.program);
    } else if (command.program == Program2D::Batch) {
        bindBatch(bindings, shade, *command.texture, pass);
    } else {
        bindings.textures[RendererState2D::kSpriteTexture] = command.texture->getImage();
        bindings.samplers[RendererState2D::kSpriteSampler] = command.texture->getSampler();
        if (pass == PassTarget2D::LitScene && command.program == Program2D::Sprite) {
            bindings.textures[RendererState2D::kNormalTexture] = (shade.normalMap != nullptr ? shade.normalMap : state.white.getResource().get())->getImage();
        }
    }

    return bindings;
}

void FrameSubmitter2D::drawImageBlend(const Command2D& command, const Matrix& matrix, bool counts) {
    const BlendDraw2D& draw = state.blends[command.first];
    const ImageBlend2D& blend = draw.blend;
    const BoundImage from = counts ? getWhite() : getBlendImage(findGroupImage(draw), blend.from);
    const BoundImage to = counts ? getWhite() : getBlendImage(findShape(draw), blend.to);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState2D::kBlendFrom] = from.image;
    bindings.textures[RendererState2D::kBlendTo] = to.image;
    bindings.samplers[0] = from.sampler;
    state.getGpu().applyBindings(bindings);

    const BlendQuad quad = getBlendQuad(draw);
    const BlendVertexParams vertex{
        .viewProjection = matrix,
        .placement = {quad.origin.x, quad.origin.y, quad.rows.x, quad.rows.y},
        .columns = {quad.columns.x, quad.columns.y, 0.0F, 0.0F},
        .from = quad.from,
        .to = quad.to,
        .premultiply = static_cast<float>(RendererState2D::getOutputColors(command.blend)),
    };
    applyBlock(RendererState2D::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, from.form, command.tint);

    const float rows = draw.rows.getLength();
    const float columns = draw.columns.getLength();
    const BlendFragmentParams fragment{
        .settings = {static_cast<float>(blend.pattern), blend.progress, blend.reversed ? 1.0F : 0.0F, blend.angle},
        .shape = {blend.center.x, blend.center.y, blend.cellSize, blend.blockSize},
        .color = {blend.color.r, blend.color.g, blend.color.b, blend.color.a},
        .image = {from.size.x, from.size.y, columns > 0.0F ? rows / columns : 1.0F, 0.0F},
        .fade = {draw.opacity, draw.straighten ? 1.0F : 0.0F, draw.dither, 0.0F},
        .grade = getGradeParams(draw.colors),
    };
    applyBlock(RendererState2D::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The image of the group blends with the copy of what the canvas drew so far and replaces the pixels it covers. Only the scene of a canvas without lights holds such a group.
void FrameSubmitter2D::drawBackdrop(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, const math::Rect2D& passRect) {
    state.getGpu().applyPipeline(state.getPipeline(Program2D::Backdrop, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout, command.features));
    applyClip(canvas, command.clip, passRect);

    const BlendDraw2D& draw = state.blends[command.first];
    const BoundImage image = getBlendImage(findGroupImage(draw), draw.blend.from);
    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState2D::kBackdropImage] = image.image;
    bindings.textures[RendererState2D::kBackdropMask] = getBlendImage(findShape(draw), draw.blend.to).image;
    bindings.textures[RendererState2D::kBackdropCopy] = getGraph().getImage(state.litTargets[canvas.litIndex].backdrop.version);
    bindings.samplers[0] = image.sampler;
    state.getGpu().applyBindings(bindings);

    const BlendQuad quad = getBlendQuad(draw);
    const BackdropVertexParams vertex{
        .viewProjection = matrix,
        .placement = {quad.origin.x, quad.origin.y, quad.rows.x, quad.rows.y},
        .columns = {quad.columns.x, quad.columns.y, 0.0F, 0.0F},
        .from = quad.from,
        .to = quad.to,
    };
    applyBlock(RendererState2D::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, image.form, command.tint);
    const float mode = static_cast<float>(static_cast<int>(command.blend) - static_cast<int>(graphics::BlendMode::Type::Overlay));
    const BackdropFragmentParams fragment{
        .settings = {mode, draw.blend.progress, draw.blend.reversed ? 1.0F : 0.0F, draw.opacity},
        .grade = getGradeParams(draw.colors),
    };
    applyBlock(RendererState2D::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// A glass that reads no pixel draws nothing.
std::optional<std::size_t> FrameSubmitter2D::joinGlasses(const Canvas2D& canvas, std::size_t first, const Draws& draws, const GraphImage2D& image) {
    const math::Rect2D& passRect = draws.rect;
    const math::Rect2D bounds{0.0F, 0.0F, image.getSize().x, image.getSize().y};
    DrawnBoxes2D& drawn = state.drawnBoxes;
    drawn.clear();
    std::optional<std::size_t> last;
    for (std::size_t index = first; index < draws.end; ++index) {
        const Command2D& command = state.commands[index];
        if (!showsPixels(canvas, command.clip, passRect)) {
            continue;
        }

        if (command.program == Program2D::Glass) {
            GlassDraw2D& draw = state.glasses[command.first];
            const math::Rect2D clip = getClipScissor(canvas, command.clip, passRect);
            const math::Rect2D read = getPixels(canvas, draw.corners, passRect, true).intersection(clip.expanded(std::ceil(draw.refractionPixels))).intersection(bounds);
            const bool reads = read.width > 0.0F && read.height > 0.0F;
            const bool untouched = !drawn.intersects(getGlassSource(read, draw, image));
            bool apart = true;
            for (std::size_t other = first; other < index && apart; ++other) {
                const Command2D& earlier = state.commands[other];
                apart = earlier.program != Program2D::Glass || !state.glasses[earlier.first].read.intersects(read);
            }

            // A glass that cannot join ends the group, so no glass of the group draws after another end of the pass rewrote the image behind it.
            if (index != first && reads && !(untouched && apart)) {
                break;
            }

            draw.read = reads ? read : math::Rect2D{};
            draw.ready = true;
            last = reads ? std::optional(index) : last;
        }

        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, command, passRect);
        if (!pixels) {
            break;
        }

        drawn.add(*pixels);
    }

    return last;
}

math::Rect2D FrameSubmitter2D::joinBackdrops(const Canvas2D& canvas, std::size_t first, const Draws& draws) {
    DrawnBoxes2D& drawn = state.drawnBoxes;
    drawn.clear();
    math::Rect2D below{};
    for (std::size_t index = first; index < draws.end; ++index) {
        const Command2D& command = state.commands[index];
        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, command, draws.rect);
        if (!pixels) {
            break;
        }

        if (pixels->isEmpty()) {
            continue;
        }

        if (command.program == Program2D::Backdrop) {
            if (drawn.intersects(*pixels)) {
                break;
            }

            state.blends[command.first].copied = true;
            below = below.isEmpty() ? *pixels : below.merged(*pixels);
        }

        drawn.add(*pixels);
    }

    return below;
}

// The glasses share one image of the size of the destination, where each one writes the pixels it reads and keeps those of the others, and the glasses of one radius share the images of their blur.
void FrameSubmitter2D::addGlasses(const Canvas2D& canvas, std::size_t first, std::size_t last, const math::Rect2D& passRect, const GraphImage2D& image) {
    GraphImage2D behind = createImage("haylen-glass2d", image.getSize(), canvas.getColorFormat());
    gpu::Device::Load load = gpu::Device::Load::DontCare;
    for (std::size_t index = first; index <= last; ++index) {
        GlassDraw2D* const draw = findReadingGlass(index);
        if (draw != nullptr && draw->progressive) {
            addProgressiveGlass(canvas, *draw, passRect, image, behind, load);
            load = gpu::Device::Load::Keep;
        } else if (draw != nullptr && draw->blurPixels > 0.0F && !draw->behind.isValid()) {
            blurGlasses(index, last, image);
        }
    }

    for (std::size_t index = first; index <= last; ++index) {
        const GlassDraw2D* const draw = findReadingGlass(index);
        if (draw == nullptr || draw->progressive) {
            continue;
        }

        if (draw->behind.isValid()) {
            addFilter(draw->behind, behind, -1.0F, {}, draw->read, load);
        } else {
            addCopy(image, behind, draw->read, load);
        }

        load = gpu::Device::Load::Keep;
    }

    for (std::size_t index = first; index <= last; ++index) {
        if (GlassDraw2D* const draw = findReadingGlass(index)) {
            draw->behind = behind;
        }
    }
}

GlassDraw2D* FrameSubmitter2D::findReadingGlass(std::size_t index) const noexcept {
    const Command2D& command = state.commands[index];
    if (command.program != Program2D::Glass || state.glasses[command.first].read.isEmpty()) {
        return nullptr;
    }

    return &state.glasses[command.first];
}

// Blurs the image once for the glass of the first command and every later one of its radius, which hold the blurred image until the image behind the glasses takes it.
void FrameSubmitter2D::blurGlasses(std::size_t first, std::size_t last, const GraphImage2D& image) {
    const float radius = findReadingGlass(first)->blurPixels;
    std::vector<math::Rect2D>& regions = state.glassRegions;
    regions.clear();
    const auto shares = [radius](const GlassDraw2D* draw) { return draw != nullptr && !draw->progressive && draw->blurPixels == radius; };
    for (std::size_t index = first; index <= last; ++index) {
        if (const GlassDraw2D* const draw = findReadingGlass(index); shares(draw)) {
            FrameStorage2D::append(regions, draw->read);
        }
    }

    const GraphImage2D blurred = addBlur(image, -1.0F, radius, regions);
    for (std::size_t index = first; index <= last; ++index) {
        if (GlassDraw2D* const draw = findReadingGlass(index); shares(draw)) {
            draw->behind = blurred;
        }
    }
}

void FrameSubmitter2D::addProgressiveGlass(const Canvas2D& canvas, const GlassDraw2D& draw, const math::Rect2D& passRect, const GraphImage2D& image, GraphImage2D& behind, gpu::Device::Load load) {
    const BlurDraw2D& blur = *draw.progressive;
    const math::Transform2D placement = getPlacement(canvas, passRect) * *blur.area;
    std::optional<BlurPyramid2D::Box> box;
    if (blur.map.edge == BlurMap2D::Edge::Bounded) {
        box = {.pixels = getAreaPixels(placement), .leavesRest = blur.map.area.has_value()};
    }

    addProgressiveBlur({.blur = blur, .map = blur.map.image.getResource().get(), .placement = placement, .box = box}, image, behind, draw.read, load);
}

math::Rect2D FrameSubmitter2D::getGlassSource(const math::Rect2D& read, const GlassDraw2D& draw, const GraphImage2D& image) noexcept {
    if (draw.blurPixels <= 0.0F) {
        return read;
    }

    const std::size_t levels = draw.progressive ? BlurPyramid2D::getLevelCount(image.width, image.height, draw.blurPixels) : getBlurLevel(image.width, image.height, draw.blurPixels) + 1;
    return read.expanded(BlurPyramid2D::getMargin(levels));
}

std::optional<math::Rect2D> FrameSubmitter2D::getCommandPixels(const Canvas2D& canvas, const Command2D& command, const math::Rect2D& passRect) const {
    if (drawsGroup(command)) {
        const BlendDraw2D& draw = state.blends[command.first];
        const GroupImage2D& group = state.groupImages[*draw.group];
        const math::Rect2D clip = getClipScissor(canvas, command.clip, passRect);
        return group.whole ? clip : clip.intersection(getTouched(group.shown.translated(getPassStart(canvas, passRect) + getGroupOffset(canvas, draw))));
    }

    const std::optional<math::Rect2D> units = getCommandBounds(command);
    if (!units) {
        return std::nullopt;
    }

    const math::Transform2D& placed = command.transform;
    const std::array<math::Vec2, 4> corners{placed.apply(units->getMin()), placed.apply({units->getRight(), units->y}), placed.apply(units->getMax()), placed.apply({units->x, units->getBottom()})};
    return getPixels(canvas, corners, passRect, true).intersection(getClipScissor(canvas, command.clip, passRect));
}

// The quads of sprites, glyphs and shapes, the vertices of meshes and the bounds of baked batches hold what their draws change, while the quads of effects reach past their sprites by an outline and a glow, and image blends, groups and metaballs cover areas of their own.
std::optional<math::Rect2D> FrameSubmitter2D::getCommandBounds(const Command2D& command) const {
    if (command.program == Program2D::Glass) {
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
    case Program2D::Mesh:
        for (std::size_t index = command.first; index < command.first + command.count; ++index) {
            const GpuVertex2D& vertex = state.vertices[state.uploadIndices[index]];
            merge(math::Rect2D{vertex.position[0], vertex.position[1], 0.0F, 0.0F});
        }

        return bounds;
    case Program2D::Shape:
        for (std::size_t index = command.first; index < command.first + command.count; ++index) {
            merge(uploaded[index].getShapeBounds());
        }

        return bounds;
    case Program2D::Sprite:
    case Program2D::Text:
    case Program2D::PlainText:
    case Program2D::Recolor:
    case Program2D::Batch:
    case Program2D::GradientText: {
        const std::size_t stride = getStride(command);
        for (std::size_t index = command.first; index < command.first + command.count; index += stride) {
            merge(uploaded[index].getBounds());
        }

        return bounds;
    }
    case Program2D::Box:
    case Program2D::BoxShadow: {
        const std::size_t stride = getStride(command);
        for (std::size_t index = command.first; index < command.first + command.count; index += stride) {
            merge(BoxInstance2D::getBounds(uploaded.subspan(index, stride), command.program == Program2D::BoxShadow));
        }

        return bounds;
    }
    case Program2D::ImageBlend:
    case Program2D::Composite:
    case Program2D::Light:
    case Program2D::Metaball:
    case Program2D::DistanceField:
    case Program2D::ShadowedDistanceField:
    case Program2D::Filter:
    case Program2D::ProgressiveBlur:
    case Program2D::MappedBlur:
    case Program2D::Effect:
    case Program2D::Backdrop:
    case Program2D::Glass:
    case Program2D::LitComposite:
    case Program2D::ShadowedLight:
    case Program2D::UniformLight:
    case Program2D::ShadowedUniformLight:
        break;
    }

    return std::nullopt;
}

// The shape, or the triangles of its polygon, draws over the image behind it, read at its own pixels, with the program of the glass or the shape program of its material.
void FrameSubmitter2D::drawGlass(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, const Draws& draws) {
    const GlassDraw2D& draw = state.glasses[command.first];
    if (draw.read.isEmpty() && !draws.counts) {
        return;
    }

    const Shade2D& shade = state.shades[command.shade];
    const std::uint8_t blend = getBlend(command, draws);
    const PassTarget2D pass = draws.pass;
    state.getGpu().applyPipeline(shade.material != nullptr ? state.getMaterialPipeline(*shade.material, Program2D::Glass, blend, pass, passLayout) : state.getPipeline(Program2D::Glass, blend, pass, passLayout, draw.polygon ? GlassDraw2D::kPolygonFeature : 0));
    applyClip(canvas, command.clip, draws.rect);
    const BoundImage behind = draws.counts ? getWhite() : getBoundImage(draw.behind);
    applyUniforms(matrix, command.blend, draws.rect.getSize(), {0.0F, 0.0F, 1.0F, 1.0F});
    applyDraw(command.fade, command.transform, behind.form, command.tint);
    applyShade(shade, pass, Program2D::Glass, command.blend);

    gpu::Device::Bindings bindings;
    if (draw.polygon) {
        bindings.vertexBuffers[0] = state.vertexBuffer.get();
        bindings.indexBuffer = state.indexBuffer.get();
    } else {
        bindings.vertexBuffers[0] = state.quad.get();
        bindings.vertexBuffers[1] = state.instanceBuffer.get();
        bindings.vertexOffsets[1] = static_cast<int>((glassBase + draw.instance) * sizeof(GpuInstance2D));
    }

    if (shade.material != nullptr) {
        bindMaterial(bindings, shade, behind, pass, Program2D::Glass);
    } else {
        bindings.textures[RendererState2D::kSpriteTexture] = behind.image;
        bindings.samplers[RendererState2D::kSpriteSampler] = behind.sampler;
        const Glass2D& glass = draw.glass;
        const GlassParams params{
            .look = {0.0F, 0.0F, glass.refraction, glass.rim},
            .tint = {glass.tint.r, glass.tint.g, glass.tint.b, glass.tint.a},
            .rim = {glass.rimWidth, 0.0F, behind.size.x, behind.size.y},
            .grade = getGradeParams(getGlassGrade(glass)),
        };
        applyBlock(RendererState2D::kFragmentBlock, params);
        if (draw.polygon) {
            const GlassDraw2D::Polygon& polygon = *draw.polygon;
            applyBlock(RendererState2D::kPolygonBlock, PolygonGlassParams{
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

// The surface reads its field through the units of its draw and not through its place on the screen, which a turned swapchain turns.
void FrameSubmitter2D::drawMetaball(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, bool counts) {
    const MetaballDraw2D& draw = state.metaballs[command.first];
    if (!counts && !draw.field.isValid()) {
        return;
    }

    const BoundImage field = counts ? getWhite() : getBoundImage(draw.field);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState2D::kMetaballField] = field.image;
    bindings.samplers[0] = field.sampler;
    state.getGpu().applyBindings(bindings);

    const math::Vec2 imageSize = math::Vec2::max(draw.field.getSize(), {1.0F, 1.0F});
    const math::Transform2D place = math::Transform2D::scaling(math::Vec2{1.0F, 1.0F} / imageSize) * math::Transform2D::translation(draw.place - draw.texels.getMin()) * getFieldView(canvas, draw, getFieldSize(canvas));
    const MetaballVertexParams vertex{
        .viewProjection = matrix,
        .area = {draw.area.x, draw.area.y, draw.area.width, draw.area.height},
        .fieldX = {place.a, place.c, place.tx, static_cast<float>(RendererState2D::getOutputColors(command.blend))},
        .fieldY = {place.b, place.d, place.ty, 0.0F},
    };
    applyBlock(RendererState2D::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, field.form, command.tint);

    const Renderer2D::MetaballStyle& style = draw.style;
    const MetaballFragmentParams fragment{
        .fill = {style.color.r, style.color.g, style.color.b, style.color.a},
        .outlineColor = {style.outlineColor.r, style.outlineColor.g, style.outlineColor.b, style.outlineColor.a},
        .levels = {style.threshold, style.outlineWidth, 0.0F, 0.0F},
    };
    applyBlock(RendererState2D::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The field is a texture over its area, which its draw covers with one quad, and the march toward a light reads it at the points of the area.
void FrameSubmitter2D::drawDistanceField(const Command2D& command, const Matrix& matrix) {
    const DistanceFieldDraw2D& draw = state.distanceFields[command.first];
    const graphics::TextureResource& field = *command.texture;

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState2D::kDistanceField] = field.getImage();
    bindings.samplers[0] = field.getSampler();
    state.getGpu().applyBindings(bindings);

    const Vector area{draw.area.x, draw.area.y, draw.area.width, draw.area.height};
    FieldVertexParams vertex{.viewProjection = matrix, .area = area};
    vertex.field[0] = static_cast<float>(RendererState2D::getOutputColors(command.blend));
    applyBlock(RendererState2D::kVertexBlock, vertex);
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
    applyBlock(RendererState2D::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The triangle of the composite and filter programs covers the viewport, and turns with the images of a swapchain pass.
void FrameSubmitter2D::applyTurn() {
    const Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, state.getGpu().getPassTurns());
    const TurnParams params{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    applyBlock(RendererState2D::kTurnBlock, params);
}

// The viewport of a pass whose images are turned a quarter takes the width of the window as its height.
std::array<float, 4> FrameSubmitter2D::getHalfTexel(math::Vec2 textureSize) noexcept {
    return {0.5F / textureSize.x, 0.5F / textureSize.y, 0.0F, 0.0F};
}

std::array<float, 4> FrameSubmitter2D::getTexels(const Command2D& command, math::Vec2 textureSize) const noexcept {
    if (command.program != Program2D::Shape) {
        return getHalfTexel(textureSize);
    }

    const math::Rect2D& part = command.part == 0 ? RendererState2D::kWholeTexture : state.parts[command.part - 1U];
    return {part.x, part.y, part.width, part.height};
}

void FrameSubmitter2D::applyUniforms(const Matrix& matrix, graphics::BlendMode::Type blend, math::Vec2 viewport, const std::array<float, 4>& texels, math::Color tint) {
    const bool across = (state.getGpu().getPassTurns() & 1) != 0;
    const std::array<float, 2> pixels = across ? std::array{viewport.y, viewport.x} : std::array{viewport.x, viewport.y};
    const VertexParams params{.viewProjection = matrix, .premultiply = static_cast<float>(RendererState2D::getOutputColors(blend)), .viewport = pixels, .texels = texels, .tint = {tint.r, tint.g, tint.b, tint.a}};
    applyBlock(RendererState2D::kVertexBlock, params);
}

void FrameSubmitter2D::applyDraw(std::uint32_t fade, const math::Transform2D& transform, TextureForm form, math::Color tint) {
    DrawParams params{.tint = {tint.r, tint.g, tint.b, tint.a}};
    if (fade != 0) {
        const auto [begin, count] = state.fades[fade - 1U];
        for (std::uint32_t index = 0; index < count; ++index) {
            const FadeEdge2D edge = state.fadeEdges[begin + index].through(transform);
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
    applyBlock(RendererState2D::kDrawBlock, params);
}

// The textures of a batch share their filter. A texture without mipmaps, such as the atlas of text, a render target or a dynamic texture, has a single level.
FrameSubmitter2D::TextureForm FrameSubmitter2D::getTextureForm(const graphics::TextureResource& texture, bool several) const noexcept {
    const graphics::Texture::Options& options = texture.getOptions();
    if (options.filter == graphics::Texture::Filter::PixelArt) {
        return TextureForm::PixelArt;
    }

    if (several) {
        return TextureForm::Levels;
    }

    if (&texture == state.white.getResource().get()) {
        return TextureForm::White;
    }

    return options.mipmaps.value_or(false) ? TextureForm::Levels : TextureForm::SingleLevel;
}

// Alpha and opaque draws cover the surface and the info by straight alpha and premultiplied draws by premultiplied alpha, while adding, multiplying and screen draws leave them, and multiplying draws also leave the emission.
void FrameSubmitter2D::applyShade(const Shade2D& shade, PassTarget2D pass, Program2D program, graphics::BlendMode::Type blend) {
    if (RendererState2D::isLitPass(pass)) {
        using Mode = graphics::BlendMode::Type;
        const float covers = blend == Mode::Alpha || blend == Mode::Opaque ? 1.0F : (blend == Mode::Premultiplied ? 2.0F : 0.0F);
        const LitParams lit{
            .surface = {shade.specular, shade.emission, shade.unshaded ? 1.0F : 0.0F, covers},
            .info = {static_cast<float>(shade.lightMask) / 255.0F, static_cast<float>(shade.layer + 128) / 255.0F, shade.normalMap != nullptr ? shade.shininess / 255.0F : 0.0F, blend == Mode::Multiply ? 1.0F : 0.0F},
        };
        applyBlock(RendererState2D::kLitBlock, lit);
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

void FrameSubmitter2D::bindBatch(gpu::Device::Bindings& bindings, const Shade2D& shade, const graphics::TextureResource& texture, PassTarget2D pass) {
    bindings.textures[RendererState2D::kSpriteTexture] = texture.getImage();
    for (std::size_t index = 0; index < shade.batchTextures.size(); ++index) {
        bindings.textures[RendererState2D::kBatchTextures + index] = shade.batchTextures[index]->getImage();
    }

    bindings.samplers[RendererState2D::kSpriteSampler] = texture.getSampler();
    if (pass == PassTarget2D::LitScene) {
        bindings.textures[RendererState2D::kNormalTexture] = (shade.normalMap != nullptr ? shade.normalMap : state.white.getResource().get())->getImage();
    }
}

void FrameSubmitter2D::bindMaterial(gpu::Device::Bindings& bindings, const Shade2D& shade, const BoundImage& texture, PassTarget2D pass, Program2D program) {
    const graphics::Shader::Program& made = state.getMaterialProgram(*shade.material, program, pass);
    for (const int slot : made.textures) {
        bindings.textures[static_cast<std::size_t>(slot)] = getMaterialImage(shade, texture, program, slot).image;
    }

    for (const auto& [sampler, view] : made.samplers) {
        bindings.samplers[static_cast<std::size_t>(sampler)] = getMaterialImage(shade, texture, program, view).sampler;
    }
}

FrameSubmitter2D::BoundImage FrameSubmitter2D::getMaterialImage(const Shade2D& shade, const BoundImage& texture, Program2D program, int slot) const {
    const std::vector<graphics::Shader::TextureSlot>& textures = shade.material->shader.getTextures();
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (textures[index].slot == slot) {
            return getBoundImage(*state.shadeTextures[shade.textureBegin + index]);
        }
    }

    if (program == Program2D::Batch && slot >= RendererState2D::kBatchTextures) {
        return getBoundImage(*shade.batchTextures[static_cast<std::size_t>(slot - RendererState2D::kBatchTextures)]);
    }

    return slot == 0 ? texture : getBoundImage(*state.white.getResource());
}

} // namespace haylen::graphics2d
