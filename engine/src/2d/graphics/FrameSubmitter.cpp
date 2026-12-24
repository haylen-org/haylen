#include "2d/graphics/FrameSubmitter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <utility>

#include "2d/graphics/BoxInstance.hpp"
#include "2d/graphics/FrameStorage.hpp"
#include "2d/graphics/MaterialResource.hpp"
#include "2d/graphics/RendererState.hpp"
#include "2d/graphics/StaticBatchResource.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameTarget.hpp"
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
    countedCaptures.clear();
    filterDraws.clear();
    progressiveDraws.clear();
}

void FrameSubmitter::prepareTargets() {
    std::size_t litCount = 0;
    for (Canvas& canvas : state.canvases) {
        if (canvas.isComposited()) {
            canvas.litIndex = litCount++;
            canvas.uniformLighting = canvas.isLit() && takesLightsAlike(canvas);
        }

        if (canvas.hasPostMaterials()) {
            canvas.postShade = state.shades.size();
            for (const Material& material : canvas.options.postProcess->materials) {
                state.addMaterialShade(material);
            }
        }

        const bool drawsOnScreen = !countsDraws(canvas) && !canvas.isComposited() && canvas.kind != Canvas::Kind::Target && canvas.capture == 0;
        screenGlass = screenGlass || (canvas.glass && drawsOnScreen);
    }

    FrameStorage::reserveFor(state.litTargets, litCount);
    state.litTargets.assign(litCount, {});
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

// Every shadowed light takes one row of the atlas, and the rows are cast in parallel from the occluders of their canvas.
void FrameSubmitter::castShadows() {
    if (state.lights.empty()) {
        return;
    }

    std::vector<std::pair<LightDraw*, const Canvas*>>& casts = state.shadowCasts;
    for (const Canvas& canvas : state.canvases) {
        for (std::size_t index = canvas.lightBegin; index < canvas.lightEnd; ++index) {
            LightDraw& draw = state.lights[index];
            if (draw.light.castsShadows) {
                draw.shadowRow = static_cast<int>(casts.size());
                FrameStorage::append(casts, {&draw, &canvas});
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
        state.shadowImage = state.device.makeImage({.width = lighting2d::ShadowMap::kRowTexels, .height = state.shadowRows, .format = gpu::Device::PixelFormat::R32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-shadow-atlas"});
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

graphics::RenderGraph& FrameSubmitter::getGraph() const noexcept {
    return composer.getRenderGraph();
}

GraphImage2D FrameSubmitter::createImage(std::string_view name, math::Vec2 size, gpu::Device::PixelFormat format) {
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    return {.version = getGraph().createImage(name, {.width = width, .height = height, .format = format}), .width = width, .height = height, .layout = {.color = format}};
}

GraphImage2D FrameSubmitter::importTarget(std::string_view name, const graphics::RenderTarget& target) {
    return {.version = getGraph().importTarget(name, target), .width = target.getWidth(), .height = target.getHeight(), .layout = {.color = target.getTexture().getFormat(), .samples = target.getOptions().samples}};
}

graphics::RenderGraph::Pass FrameSubmitter::addPass(std::string_view name, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment, graphics::RenderGraph::Execute execute) {
    const graphics::RenderGraph::Pass pass = getGraph().addPass(name, std::move(execute));
    image.version = getGraph().writeColor(pass, image.version, attachment);
    return pass;
}

void FrameSubmitter::beginDraws(const PassLayout2D& layout) {
    passLayout = layout;
    state.stats.passes += getGraph().opensDevicePass() ? 1U : 0U;
}

// Canvases add their passes in the order the frame recorded them, so a capture renders once the canvases it holds have their offscreen passes, and before any later canvas that draws its texture. The images of the groups of a canvas render right before it, in the debug group of the canvas.
void FrameSubmitter::addOffscreenPasses(std::size_t entry) {
    const std::size_t index = state.entryCanvases[entry];
    if (countsDraws(state.canvases[index])) {
        return;
    }

    getGraph().pushGroup("haylen-canvas2d");
    for (std::size_t place = index - state.canvases[index].groups; place <= index; ++place) {
        Canvas& canvas = state.canvases[place];
        addFields(canvas);
        const GraphImage2D drawn = canvas.isComposited() ? addCompositedCanvas(canvas) : addPlainCanvas(canvas);
        if (canvas.group) {
            addGroupBlurs(canvas, drawn);
        }
    }

    getGraph().popGroup();
}

// Metaball fields have half the resolution of their canvas, and linear filtering keeps their surface smooth.
void FrameSubmitter::addFields(const Canvas& canvas) {
    const math::Vec2 size = state.getPassRect(canvas).getSize() * 0.5F;
    for (std::size_t index = canvas.metaballBegin; index < canvas.metaballEnd; ++index) {
        GraphImage2D& field = state.metaballs[index].field;
        field = createImage("haylen-metaballs2d", size, gpu::Device::PixelFormat::Rgba8);
        addPass("haylen-metaballs2d", field, {}, [this, &canvas, index](const graphics::RenderGraph&) { drawField(canvas, state.metaballs[index]); });
    }
}

// Every point of a metaball draw adds its soft circle to the field, which covers the view of the canvas.
void FrameSubmitter::drawField(const Canvas& canvas, const MetaballDraw& draw) {
    const BoundImage kernel = getBoundImage(*state.metaball.getResource());
    beginDraws(draw.field.layout);
    state.getGpu().applyPipeline(state.getPipeline(Program::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Additive), PassTarget2D::Offscreen, passLayout));
    applyUniforms(transformed(projection(canvas.view, canvas.viewSize), draw.transform), graphics::BlendMode::Type::Additive, draw.field.getSize());
    applyDraw(0, {}, kernel.form);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.vertexBuffers[1] = state.instanceBuffer.get();
    bindings.vertexOffsets[1] = static_cast<int>((splatBase + draw.first) * sizeof(GpuInstance));
    bindings.textures[RendererState::kSpriteTexture] = kernel.image;
    bindings.samplers[RendererState::kSpriteSampler] = kernel.sampler;
    state.getGpu().applyBindings(bindings);
    state.getGpu().draw(0, 4, static_cast<int>(draw.count));
    ++state.stats.drawCalls;
}

GraphImage2D FrameSubmitter::addPlainCanvas(const Canvas& canvas) {
    if (canvas.kind != Canvas::Kind::Target) {
        return {};
    }

    GraphImage2D image = importTarget("haylen-target2d", canvas.target);
    const math::Color clear = canvas.options.clear.value_or(math::Color::transparent()).getPremultiplied();
    addCommands(canvas, {.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = state.getPassRect(canvas)}, image, {.clear = clear});
    composer.addMipmaps(canvas.target, image.version);
    return image;
}

// The images of colors, the scene, the emission, the backdrop, bloom, blur and the post-processing, take the color format of the canvas, while the images of data and the distortion map keep 8 bits.
GraphImage2D FrameSubmitter::addCompositedCanvas(Canvas& canvas) {
    LitTargets& targets = state.litTargets[canvas.litIndex];
    const math::Vec2 size = state.getPassRect(canvas).getSize();
    const gpu::Device::PixelFormat colors = canvas.getColorFormat();
    targets.scene = createImage("haylen-scene2d", size, colors);
    const math::Rect2D full{0.0F, 0.0F, targets.scene.getSize().x, targets.scene.getSize().y};
    const math::Color clear = canvas.options.clear.value_or(canvas.kind == Canvas::Kind::Target ? math::Color::transparent() : composer.getClearColor()).getPremultiplied();

    // The distortion map blurs by a deviation that grows with the bend distance, so the slope the composite bends the image along stays smooth and never folds the image into copies of itself, whatever the sharp edges of the textures of the distortion draws.
    if (canvas.distortEnd > canvas.distortBegin) {
        const PostProcess& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
        GraphImage2D coverage = createImage("haylen-distortion2d", size, gpu::Device::PixelFormat::Rgba8);
        addCommands(canvas, {.begin = canvas.distortBegin, .end = canvas.distortEnd, .pass = PassTarget2D::Offscreen, .rect = full}, coverage, {});
        targets.distortion = addBlur(coverage, -1.0F, post.distortion * kBendDeviation / BlurPyramid2D::kDeviation * full.width / std::max(canvas.viewSize.x, 1.0F));
    }

    if (canvas.backdrop) {
        targets.backdrop = createImage("haylen-backdrop2d", size, colors);
    }

    // The draws of a canvas whose draws take the lights alike color its scene as they would without light, which is what the color image of a lit pass holds.
    const Draws draws{.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = PassTarget2D::Offscreen, .rect = full};
    if (canvas.isLit() && !canvas.uniformLighting) {
        addLitDraws(canvas, draws, targets, clear);
    } else {
        addCommands(canvas, draws, targets.scene, {.clear = clear});
    }

    if (canvas.isLit()) {
        addLights(canvas, targets);
    }

    addPostChain(canvas, targets);
    if (canvas.kind != Canvas::Kind::Target) {
        return {};
    }

    // A render target canvas takes its finished image the way a world canvas reaches the screen.
    GraphImage2D image = importTarget("haylen-target2d", canvas.target);
    addFinal(canvas, PassTarget2D::Offscreen, image, {.clear = clear});
    composer.addMipmaps(canvas.target, image.version);
    return image;
}

// Commands that read what the image holds under them, a group that blends with what lies below it and glass, end the pass before them, and the passes that make what they read come before the pass that goes on over what the image holds. Glass that reads no pixel ends nothing, and a run without commands still clears its image.
void FrameSubmitter::addCommands(const Canvas& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment) {
    graphics::RenderGraph::Attachment opening = attachment;
    Draws run = draws;
    for (std::size_t index = draws.begin; index < draws.end; ++index) {
        const Command& command = state.commands[index];
        const bool glass = command.program == Program::Glass;
        if ((!glass && command.program != Program::Backdrop) || !showsPixels(canvas, command.clip, draws.rect)) {
            continue;
        }

        if (glass && draws.pass != PassTarget2D::Offscreen) {
            throw std::logic_error("A glass draws only into a pass that draws into an image.");
        }

        if (glass && state.glasses[command.first].ready) {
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
            addCopy(image, state.litTargets[canvas.litIndex].backdrop);
        }
    }

    run.end = draws.end;
    if (run.begin < run.end || opening.load != gpu::Device::Load::Keep) {
        addDraws(canvas, run, image, opening);
    }
}

// A render target of the app keeps its picture, which the app draws as a texture.
bool FrameSubmitter::countsDraws(const Canvas& canvas) const noexcept {
    return state.debugView == DebugView2D::Overdraw && canvas.kind != Canvas::Kind::Target;
}

// Every draw of the canvas and of its groups goes straight into the destination, which needs none of the images that the canvas would draw on the way.
void FrameSubmitter::addCounts(const Canvas& canvas, PassTarget2D kind, GraphImage2D& image) {
    const Draws draws{.begin = canvas.sceneBegin, .end = canvas.sceneEnd, .pass = kind, .rect = state.getPassRect(canvas), .counts = true};
    graphics::RenderGraph::Attachment attachment{.load = gpu::Device::Load::Keep};
    if (std::ranges::find(countedCaptures, canvas.capture) == countedCaptures.end()) {
        attachment = {.clear = math::Color::white()};
        FrameStorage::append(countedCaptures, canvas.capture);
    }

    addPass("haylen-overdraw2d", image, attachment, makeDraws(canvas, draws, image.layout));
}

// The image of a group and the image of its mask come from canvases of their own, which share the view of the canvas around them, so their draws count in place.
void FrameSubmitter::countGroup(const graphics::Texture& image, const Draws& draws) {
    // clang-format off
    const auto group = std::ranges::find_if(state.canvases, [&image](const Canvas& canvas) {
        return canvas.group && canvas.target.getTexture().getResource() == image.getResource();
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

std::uint8_t FrameSubmitter::getBlend(const Command& command, const Draws& draws) noexcept {
    return draws.counts ? RendererState::kOverdrawBlend : static_cast<std::uint8_t>(command.blend);
}

// Counted draws read white wherever they would read an image that the frame never drew.
FrameSubmitter::BoundImage FrameSubmitter::getWhite() const {
    return getBoundImage(*state.white.getResource());
}

void FrameSubmitter::addDraws(const Canvas& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment) {
    const graphics::RenderGraph::Pass pass = addPass("haylen-draws2d", image, attachment, makeDraws(canvas, draws, image.layout));
    readImages(pass, canvas, draws);
}

// The info image starts with the light mask 1 and the layer 0 of draws that set neither, so lights reach the background like such a draw.
void FrameSubmitter::addLitDraws(const Canvas& canvas, const Draws& draws, LitTargets& targets, math::Color clear) {
    const math::Vec2 size = targets.scene.getSize();
    targets.emission = createImage("haylen-emission2d", size, canvas.getColorFormat());
    targets.surface = createImage("haylen-surface2d", size, gpu::Device::PixelFormat::Rgba8);
    targets.info = createImage("haylen-info2d", size, gpu::Device::PixelFormat::Rgba8);

    Draws lit = draws;
    lit.pass = PassTarget2D::LitScene;
    const graphics::RenderGraph::Pass pass = addPass("haylen-lit-scene2d", targets.scene, {.clear = clear}, makeDraws(canvas, lit, targets.scene.layout));
    const std::array<std::pair<GraphImage2D*, math::Color>, 3> others{{
        {&targets.emission, math::Color(0.0F, 0.0F, 0.0F, 0.0F)},
        {&targets.surface, math::Color(0.5F, 0.5F, 0.0F, 0.0F)},
        {&targets.info, math::Color(static_cast<float>(kBackgroundLightMask) / 255.0F, static_cast<float>(kBackgroundLayer + 128) / 255.0F, 0.0F, 0.0F)},
    }};
    for (const auto& [image, color] : others) {
        image->version = getGraph().writeColor(pass, image->version, {.clear = color});
    }

    readImages(pass, canvas, lit);
}

graphics::RenderGraph::Execute FrameSubmitter::makeDraws(const Canvas& canvas, const Draws& draws, const PassLayout2D& layout) {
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
void FrameSubmitter::readImages(graphics::RenderGraph::Pass pass, const Canvas& canvas, const Draws& draws) {
    for (std::size_t index = draws.begin; index < draws.end; ++index) {
        const Command& command = state.commands[index];
        if (command.program == Program::Metaball) {
            getGraph().read(pass, state.metaballs[command.first].field.version);
        } else if (command.program == Program::Glass && !state.glasses[command.first].read.isEmpty()) {
            getGraph().read(pass, state.glasses[command.first].behind.version);
        } else if (command.program == Program::ImageBlend || command.program == Program::Backdrop) {
            if (const GraphImage2D* blurred = findGroupBlur(state.blends[command.first])) {
                getGraph().read(pass, blurred->version);
            }
        }

        if (command.program == Program::Backdrop && showsPixels(canvas, command.clip, draws.rect)) {
            getGraph().read(pass, state.litTargets[canvas.litIndex].backdrop.version);
        }
    }
}

void FrameSubmitter::addLights(const Canvas& canvas, LitTargets& targets) {
    targets.light = createImage("haylen-light2d", targets.scene.getSize(), state.lightFormat);
    const graphics::RenderGraph::Pass pass = addPass("haylen-light2d", targets.light, {.clear = *canvas.options.ambientLight}, [this, &canvas](const graphics::RenderGraph&) { drawLights(canvas); });
    if (!canvas.uniformLighting) {
        getGraph().read(pass, targets.surface.version);
        getGraph().read(pass, targets.info.version);
    }
}

// Neighbouring lights that share a blend mode, a shape and whether they cast shadows draw as the instances of one call, in the order the app drew them, where only the lights with shadows take the program that reads the shadow map, and the lights of a light buffer draw as one call of their own. A canvas whose draws take the lights alike skips the lights that miss its background and lights every pixel without reading what covers it.
void FrameSubmitter::drawLights(const Canvas& canvas) {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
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
            bindings.textures[RendererState::kLightSurface] = getGraph().getImage(targets.surface.version);
            bindings.textures[RendererState::kLightInfo] = getGraph().getImage(targets.info.version);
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
}

const graphics::TextureResource& FrameSubmitter::getLightShape(const lighting2d::Light& light) const {
    return light.texture.isValid() ? *light.texture.getResource() : *state.light.getResource();
}

// A staged canvas composites its first stage into the first post image, where bloom and blur read it, and finishes the image in the destination, or in the other post image when materials follow. The composite of a canvas with materials writes into a post image, and every material but the last draws the image before it into the other one, which leaves the input of the last material in `postImage`.
void FrameSubmitter::addPostChain(Canvas& canvas, LitTargets& targets) {
    const bool staged = canvas.isStaged();
    if (!staged && !canvas.hasPostMaterials()) {
        return;
    }

    for (GraphImage2D& image : targets.post) {
        image = createImage("haylen-post2d", targets.scene.getSize(), canvas.getColorFormat());
    }

    std::size_t current = 0;
    if (staged) {
        const PostProcess& post = *canvas.options.postProcess;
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

void FrameSubmitter::addComposite(const Canvas& canvas, Stage stage, GraphImage2D& destination) {
    // clang-format off
    const graphics::RenderGraph::Pass pass = addPass("haylen-composite2d", destination, {}, [this, &canvas, stage, layout = destination.layout](const graphics::RenderGraph&) {
        beginDraws(layout);
        composite(canvas, PassTarget2D::Offscreen, stage);
    });
    // clang-format on
    readComposite(pass, canvas, stage);
}

void FrameSubmitter::readComposite(graphics::RenderGraph::Pass pass, const Canvas& canvas, Stage stage) {
    const CompositeImages images = getCompositeImages(canvas, stage);
    for (const GraphImage2D* image : {images.image, images.light, images.emission, images.distortion, images.bloom}) {
        if (image != nullptr) {
            getGraph().read(pass, image->version);
        }
    }
}

// A canvas draws into the swapchain with alpha 1 there unless the window is transparent, or into an image of the format and samples of the pass, which glass reads.
void FrameSubmitter::addCompositePasses(std::size_t entry, graphics::FrameTarget& target) {
    const Canvas& canvas = state.canvases[state.entryCanvases[entry]];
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

void FrameSubmitter::addFinal(const Canvas& canvas, PassTarget2D kind, GraphImage2D& destination, const graphics::RenderGraph::Attachment& attachment) {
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

std::optional<FrameSubmitter::Stage> FrameSubmitter::getFinalStage(const Canvas& canvas) noexcept {
    if (!canvas.hasPostMaterials()) {
        return canvas.isStaged() ? Stage::Finish : Stage::Whole;
    }

    return canvas.options.mapsTones() ? std::optional(Stage::Tones) : std::nullopt;
}

void FrameSubmitter::drawFinal(const Canvas& canvas, PassTarget2D pass) {
    if (const std::optional<Stage> stage = getFinalStage(canvas)) {
        composite(canvas, pass, *stage);
        return;
    }

    drawPostMaterial(canvas.postShade + canvas.options.postProcess->materials.size() - 1, state.litTargets[canvas.litIndex].post[canvas.postImage], pass);
}

// The first stage and the whole composite read the scene, the rest reads the blurred image or the image of the first stage, and the tones read what the last material drew.
const GraphImage2D& FrameSubmitter::getCompositeImage(const Canvas& canvas, Stage stage) const {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
    if (stage == Stage::Tones) {
        return targets.post[canvas.postImage];
    }

    if (stage != Stage::Finish) {
        return targets.scene;
    }

    return canvas.hasBlur() ? targets.blur : targets.post[0];
}

// The first stage reads the scene, the light, the emission and the distortion map, and the finish reads the image of the first stage, or its blur, and the bloom.
FrameSubmitter::CompositeImages FrameSubmitter::getCompositeImages(const Canvas& canvas, Stage stage) const {
    const LitTargets& targets = state.litTargets[canvas.litIndex];
    CompositeImages images{.image = &getCompositeImage(canvas, stage)};
    const bool before = stage == Stage::Whole || stage == Stage::First;
    const bool after = stage == Stage::Whole || stage == Stage::Finish;
    if (canvas.isLit() && before) {
        images.light = &targets.light;
        images.emission = canvas.uniformLighting ? nullptr : &targets.emission;
    }

    if (canvas.distortEnd > canvas.distortBegin && before) {
        images.distortion = &targets.distortion;
    }

    if (canvas.hasBloom() && after) {
        images.bloom = &targets.bloom;
    }

    return images;
}

// The textures a stage leaves out bind the image it draws, which the shader never reads there.
void FrameSubmitter::composite(const Canvas& canvas, PassTarget2D pass, Stage stage) {
    const CompositeImages images = getCompositeImages(canvas, stage);
    const PostProcess& post = canvas.options.postProcess ? *canvas.options.postProcess : kNoPostProcess;
    const bool lit = images.light != nullptr;
    const bool distorts = images.distortion != nullptr;
    const bool blooms = images.bloom != nullptr;
    const bool grades = post.colorLut.isValid() && (stage == Stage::Whole || stage == Stage::Finish);
    const auto viewOf = [this, &images](const GraphImage2D* used) { return getGraph().getImage((used != nullptr ? used : images.image)->version); };

    // A canvas without distortion, chromatic aberration, bloom, blur or a lookup texture takes the program without those steps, and one without lighting also the program without the light map.
    const bool effects = distorts || blooms || grades || (stage != Stage::Whole && stage != Stage::Tones) || post.chromaticAberration > 0.0F;
    const Program program = effects ? Program::Composite : (lit ? Program::LitComposite : Program::PlainComposite);
    state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout));
    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kCompositeScene] = viewOf(images.image);
    bindings.textures[RendererState::kCompositeLight] = viewOf(images.light);
    bindings.textures[RendererState::kCompositeEmission] = lit && canvas.uniformLighting ? state.transparent.getResource()->getImage() : viewOf(images.emission);
    bindings.textures[RendererState::kCompositeDistortion] = viewOf(images.distortion);
    bindings.textures[RendererState::kCompositeBloom] = viewOf(images.bloom);
    bindings.textures[RendererState::kCompositeLut] = grades ? post.colorLut.getResource()->getImage() : viewOf(images.image);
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
        .vignette = {post.vignetteStrength, post.vignetteRadius, std::max(post.vignetteSoftness, kSharpestVignette), blooms ? post.bloomStrength : 0.0F},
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

void FrameSubmitter::addFilter(const GraphImage2D& source, GraphImage2D& destination, float threshold, math::Vec2 step, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    addFilterPass("haylen-blur2d", {.source = source, .params = getFilterParams(source, threshold, step), .region = region}, destination, load);
}

void FrameSubmitter::addCopy(const GraphImage2D& source, GraphImage2D& destination, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    addFilterPass("haylen-copy2d", {.source = source, .params = {.settings = {2.0F, 0.0F, 0.0F, 0.0F}, .offset = {}}, .sampling = graphics::Texture::Filter::Nearest, .region = region}, destination, load);
}

void FrameSubmitter::addFilterPass(std::string_view name, FilterDraw draw, GraphImage2D& destination, gpu::Device::Load load) {
    draw.layout = destination.layout;
    const std::size_t index = filterDraws.size();
    const graphics::RenderGraph::Pass pass = addPass(name, destination, {.load = draw.region ? load : gpu::Device::Load::Clear}, [this, index](const graphics::RenderGraph&) { drawFilter(filterDraws[index]); });
    getGraph().read(pass, draw.source.version);
    FrameStorage::append(filterDraws, draw);
}

FrameSubmitter::FilterParams FrameSubmitter::getFilterParams(const GraphImage2D& source, float threshold, math::Vec2 step) noexcept {
    const math::Vec2 size = source.getSize();
    const bool shrinks = step.isZero();
    return {
        .settings = {shrinks ? 0.0F : 1.0F, threshold, 0.0F, 0.0F},
        .offset = {step.x / size.x, step.y / size.y, 0.5F / size.x, 0.5F / size.y},
    };
}

void FrameSubmitter::drawFilter(const FilterDraw& draw) {
    beginDraws(draw.layout);
    state.getGpu().applyPipeline(state.getPipeline(Program::Filter, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout));
    if (draw.viewport) {
        state.getGpu().applyViewport(*draw.viewport);
    }

    if (draw.region) {
        state.getGpu().applyScissor(*draw.region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kFilterSource] = getGraph().getImage(draw.source.version);
    bindings.samplers[0] = state.device.getSampler({.filter = draw.sampling});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    applyBlock(0, draw.params);
    state.getGpu().draw(0, 3, 1);
    ++state.stats.drawCalls;
}

// The blurs of the filter of a group work on the pixels its draws cover alone, so their cost follows that area and not the radius. The group composites the whole blurred image over the view of its canvas, so every image of a blur clears around the region, where the blur of the transparent pixels of the group is transparent, instead of holding whatever the GPU left there.
void FrameSubmitter::addGroupBlurs(const Canvas& canvas, const GraphImage2D& image) {
    GroupTargets& targets = state.groupTargets[canvas.groupTarget];
    targets.blur = {};
    targets.shadow = {};
    if (!canvas.progressive && canvas.blurPixels <= 0.0F && canvas.shadowPixels <= 0.0F) {
        return;
    }

    const std::optional<math::Rect2D> region = getDrawnPixels(canvas, state.getPassRect(canvas));
    if (canvas.progressive) {
        targets.blur = addProgressiveGroupBlur(canvas, image, region);
    } else if (canvas.blurPixels > 0.0F) {
        targets.blur = addBlur(image, -1.0F, canvas.blurPixels, region, gpu::Device::Load::Clear);
    }

    if (canvas.shadowPixels > 0.0F) {
        targets.shadow = addBlur(image, -1.0F, canvas.shadowPixels, region, gpu::Device::Load::Clear);
    }
}

// Without an area of its own, the map lies over the box of the pixels that the group drew, or over its whole image when no draw can tell them.
GraphImage2D FrameSubmitter::addProgressiveGroupBlur(const Canvas& canvas, const GraphImage2D& image, const std::optional<math::Rect2D>& region) {
    const BlurDraw2D& draw = *canvas.progressive;
    const math::Vec2 size = image.getSize();
    const math::Rect2D drawn = region.value_or(math::Rect2D{0.0F, 0.0F, size.x, size.y});
    const math::Transform2D placement = draw.area ? getPlacement(canvas, state.getPassRect(canvas)) * *draw.area : BlurPyramid2D::place(drawn);
    std::optional<BlurPyramid2D::Box> box;
    if (draw.map.edge == BlurMap2D::Edge::Bounded) {
        box = {.pixels = getAreaPixels(placement), .leavesRest = true};
    }

    GraphImage2D result = createImage("haylen-blur2d", size, image.layout.color);
    addProgressiveBlur({.blur = draw, .map = draw.map.image.getResource().get(), .placement = placement, .box = box}, image, result, region, gpu::Device::Load::Clear);
    return result;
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

const GraphImage2D* FrameSubmitter::findGroupBlur(const BlendDraw& draw) const noexcept {
    switch (draw.source) {
    case BlendDraw::Source::Blur:
        return &state.groupTargets[draw.group].blur;
    case BlendDraw::Source::Shadow:
        return &state.groupTargets[draw.group].shadow;
    case BlendDraw::Source::Image:
        break;
    }

    return nullptr;
}

FrameSubmitter::BoundImage FrameSubmitter::getGroupImage(const BlendDraw& draw) const {
    const GraphImage2D* blurred = findGroupBlur(draw);
    return blurred != nullptr ? getBoundImage(*blurred) : getBoundImage(*draw.blend.from.getResource());
}

FrameSubmitter::BoundImage FrameSubmitter::getBoundImage(const graphics::TextureResource& texture) const {
    return {.image = texture.getImage(), .sampler = texture.getSampler(), .size = {static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())}, .form = getTextureForm(texture)};
}

// The images of the graph hold one level, which draws read with linear filtering.
FrameSubmitter::BoundImage FrameSubmitter::getBoundImage(const GraphImage2D& image) const {
    return {.image = getGraph().getImage(image.version), .sampler = state.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false}), .size = image.getSize(), .form = TextureForm::SingleLevel};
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
GraphImage2D FrameSubmitter::addBlur(const GraphImage2D& image, float threshold, float radius, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
    const std::size_t level = getBlurLevel(image.width, image.height, radius);
    BlurChain chain = createChain(image, level + 1);
    const float reach = std::ldexp(radius * chain[0][0].getSize().x / image.getSize().x, -static_cast<int>(level));

    const std::optional<math::Rect2D> around = region ? std::optional<math::Rect2D>(region->expanded(BlurPyramid2D::getMargin(level + 1))) : std::nullopt;
    addFilter(image, chain[0][0], threshold, {}, getChainRegion(around, chain, 0), load);

    for (std::size_t index = 1; index <= level; ++index) {
        addFilter(chain[index - 1][0], chain[index][0], -1.0F, {}, getChainRegion(around, chain, index), load);
    }

    const float spacing = std::max(reach * 0.25F, 0.5F);
    addFilter(chain[level][0], chain[level][1], -1.0F, {spacing, 0.0F}, getChainRegion(around, chain, level), load);
    addFilter(chain[level][1], chain[level][0], -1.0F, {0.0F, spacing}, getChainRegion(around, chain, level), load);

    for (std::size_t index = level; index > 0; --index) {
        addFilter(chain[index][0], chain[index - 1][0], -1.0F, {}, getChainRegion(around, chain, index - 1), load);
    }

    return chain[0][0];
}

// Every size of a chain is half the one before it, starting at half the size of the image, in its format.
FrameSubmitter::BlurChain FrameSubmitter::createChain(const GraphImage2D& image, std::size_t levels) {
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
void FrameSubmitter::addProgressiveBlur(const ProgressiveBlur& progressive, const GraphImage2D& image, GraphImage2D& result, const std::optional<math::Rect2D>& region, gpu::Device::Load load) {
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
    FrameStorage::append(progressiveDraws, {.sharp = image, .atlas = atlas, .map = map, .params = params, .region = written, .layout = result.layout});
}

// The passes of the sizes follow each other over one image, so they run in one pass of the device.
GraphImage2D FrameSubmitter::addBlurAtlas(const GraphImage2D& image, const BlurChain& chain, std::size_t levels, const std::optional<math::Rect2D>& around) {
    GraphImage2D atlas = createImage("haylen-blur-atlas2d", BlurPyramid2D::getAtlasSize(image.width, image.height, levels), image.layout.color);
    for (std::size_t index = 0; index < levels; ++index) {
        const GraphImage2D& blurred = chain[index][1];
        const math::Rect2D slot = BlurPyramid2D::getSlot(image.width, image.height, index);
        const std::optional<math::Rect2D> part = getChainRegion(around, chain, index);
        const math::Rect2D covered = part ? math::Rect2D{slot.x + part->x, slot.y + part->y, part->width, part->height} : slot;
        const FilterDraw draw{.source = blurred, .params = getFilterParams(blurred, -1.0F, {0.0F, BlurPyramid2D::kSpacing}), .region = covered, .viewport = slot};
        addFilterPass("haylen-blur-atlas2d", draw, atlas, index == 0 ? gpu::Device::Load::DontCare : gpu::Device::Load::Keep);
    }

    return atlas;
}

void FrameSubmitter::drawProgressive(const ProgressiveDraw& draw) {
    const Program program = draw.map != nullptr ? Program::MappedBlur : Program::ProgressiveBlur;
    beginDraws(draw.layout);
    state.getGpu().applyPipeline(state.getPipeline(program, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout));
    if (draw.region) {
        state.getGpu().applyScissor(*draw.region);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[RendererState::kBlurSharp] = getGraph().getImage(draw.sharp.version);
    bindings.textures[RendererState::kBlurAtlas] = getGraph().getImage(draw.atlas.version);
    if (draw.map != nullptr) {
        bindings.textures[RendererState::kBlurMap] = draw.map->getImage();
    }

    bindings.samplers[0] = state.device.getSampler({.filter = graphics::Texture::Filter::Linear});
    state.getGpu().applyBindings(bindings);
    applyTurn();
    applyBlock(0, draw.params);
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

std::optional<math::Rect2D> FrameSubmitter::getChainRegion(const std::optional<math::Rect2D>& region, const BlurChain& chain, std::size_t index) noexcept {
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
void FrameSubmitter::drawPostMaterial(std::size_t shadeIndex, const GraphImage2D& image, PassTarget2D pass) {
    const Shade& shade = state.shades[shadeIndex];
    const BoundImage bound = getBoundImage(image);
    state.getGpu().applyPipeline(state.getMaterialPipeline(*shade.material, Program::Sprite, static_cast<std::uint8_t>(graphics::BlendMode::Type::Premultiplied), pass, passLayout));
    applyUniforms(gpu::SurfaceTurn::turnClip(projection(math::Transform2D::identity(), {1.0F, 1.0F}), state.getGpu().getPassTurns()), graphics::BlendMode::Type::Premultiplied, image.getSize());
    applyDraw(0, {}, bound.form);
    applyShade(shade, pass, Program::Sprite, graphics::BlendMode::Type::Premultiplied);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.vertexBuffers[1] = state.screen.get();
    bindMaterial(bindings, shade, bound, pass, Program::Sprite);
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

void FrameSubmitter::drawCommands(const Canvas& canvas, const Draws& draws) {
    const PassTarget2D pass = draws.pass;
    const math::Rect2D& passRect = draws.rect;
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

    for (std::size_t index = draws.begin; index < draws.end; ++index) {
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

        if (command.program == Program::Backdrop && !draws.counts) {
            drawBackdrop(canvas, command, placed, passRect);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        if (command.program == Program::Glass) {
            drawGlass(canvas, command, placed, draws);
            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const bool field = command.program == Program::DistanceField || command.program == Program::ShadowedDistanceField;
        const bool group = command.program == Program::ImageBlend || command.program == Program::Backdrop;
        if (group || command.program == Program::Metaball || field) {
            // These apply their own pipeline, uniforms and clip, so the next command applies them again.
            state.getGpu().applyPipeline(state.getPipeline(group ? Program::ImageBlend : command.program, getBlend(command, draws), pass, passLayout, command.features));
            applyClip(canvas, command.clip, passRect);
            applyShade(shade, pass, command.program, command.blend);

            if (group) {
                drawImageBlend(command, placed, draws.counts);
            } else if (field) {
                drawDistanceField(command, placed);
            } else {
                drawMetaball(command, placed, draws.counts);
            }

            // The drop shadow of a group draws its image a second time, whose draws count once.
            if (draws.counts && group && !state.blends[command.first].dropShadow) {
                countGroup(state.blends[command.first].blend.from, draws);
                countGroup(state.blends[command.first].blend.to, draws);
            }

            currentPipeline = {};
            currentClip.reset();
            continue;
        }

        const std::uint8_t blend = getBlend(command, draws);
        const gpu::Device::Pipeline pipeline = shade.material != nullptr ? state.getMaterialPipeline(*shade.material, command.program, blend, pass, passLayout) : state.getPipeline(command.program, blend, pass, passLayout, command.features);
        const bool fresh = pipeline.id != currentPipeline.id;
        if (fresh) {
            state.getGpu().applyPipeline(pipeline);
            currentPipeline = pipeline;
            currentClip.reset();
        }

        const TextureForm form = getTextureForm(*command.texture, command.program == Program::Batch);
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
        bindMaterial(bindings, shade, getBoundImage(*command.texture), pass, command.program);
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

void FrameSubmitter::drawImageBlend(const Command& command, const Matrix& matrix, bool counts) {
    const BlendDraw& draw = state.blends[command.first];
    const ImageBlend& blend = draw.blend;
    const BoundImage from = counts ? getWhite() : getGroupImage(draw);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kBlendFrom] = from.image;
    bindings.textures[RendererState::kBlendTo] = counts ? getWhite().image : blend.to.getResource()->getImage();
    bindings.samplers[0] = from.sampler;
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
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// The image of the group blends with the copy of what the canvas drew so far and replaces the pixels it covers. Only the scene of a canvas without lights holds such a group.
void FrameSubmitter::drawBackdrop(const Canvas& canvas, const Command& command, const Matrix& matrix, const math::Rect2D& passRect) {
    state.getGpu().applyPipeline(state.getPipeline(Program::Backdrop, static_cast<std::uint8_t>(graphics::BlendMode::Type::Opaque), PassTarget2D::Offscreen, passLayout, command.features));
    applyClip(canvas, command.clip, passRect);

    const BlendDraw& draw = state.blends[command.first];
    const BoundImage image = getGroupImage(draw);
    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kBackdropImage] = image.image;
    bindings.textures[RendererState::kBackdropMask] = draw.blend.to.getResource()->getImage();
    bindings.textures[RendererState::kBackdropCopy] = getGraph().getImage(state.litTargets[canvas.litIndex].backdrop.version);
    bindings.samplers[0] = image.sampler;
    state.getGpu().applyBindings(bindings);

    BackdropVertexParams vertex{.viewProjection = matrix};
    vertex.placement[0] = draw.origin.x;
    vertex.placement[1] = draw.origin.y;
    vertex.placement[2] = draw.rows.x;
    vertex.placement[3] = draw.rows.y;
    vertex.columns[0] = draw.columns.x;
    vertex.columns[1] = draw.columns.y;
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, image.form, command.tint);
    const float mode = static_cast<float>(static_cast<int>(command.blend) - static_cast<int>(graphics::BlendMode::Type::Overlay));
    const BackdropFragmentParams fragment{
        .settings = {mode, draw.blend.progress, draw.blend.reversed ? 1.0F : 0.0F, draw.opacity},
        .grade = getGradeParams(draw.colors),
    };
    applyBlock(RendererState::kFragmentBlock, fragment);
    state.getGpu().draw(0, 4, 1);
    ++state.stats.drawCalls;
}

// A glass that reads no pixel draws nothing.
std::optional<std::size_t> FrameSubmitter::joinGlasses(const Canvas& canvas, std::size_t first, const Draws& draws, const GraphImage2D& image) {
    const math::Rect2D& passRect = draws.rect;
    const math::Rect2D bounds{0.0F, 0.0F, image.getSize().x, image.getSize().y};
    std::optional<math::Rect2D> drawn;
    std::optional<std::size_t> last;
    for (std::size_t index = first; index < draws.end; ++index) {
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
            last = reads ? std::optional(index) : last;
        }

        const std::optional<math::Rect2D> pixels = getCommandPixels(canvas, command, passRect);
        if (!pixels) {
            break;
        }

        if (!pixels->isEmpty()) {
            drawn = drawn ? drawn->merged(*pixels) : *pixels;
        }
    }

    return last;
}

// The glasses share one image of the size of the destination, where each one writes the pixels it reads and keeps those of the others.
void FrameSubmitter::addGlasses(const Canvas& canvas, std::size_t first, std::size_t last, const math::Rect2D& passRect, const GraphImage2D& image) {
    GraphImage2D behind = createImage("haylen-glass2d", image.getSize(), canvas.getColorFormat());
    gpu::Device::Load load = gpu::Device::Load::DontCare;
    for (std::size_t index = first; index <= last; ++index) {
        const Command& command = state.commands[index];
        if (command.program == Program::Glass && !state.glasses[command.first].read.isEmpty()) {
            addBehindGlass(canvas, state.glasses[command.first], passRect, image, behind, load);
            load = gpu::Device::Load::Keep;
        }
    }

    for (std::size_t index = first; index <= last; ++index) {
        const Command& command = state.commands[index];
        if (command.program == Program::Glass) {
            state.glasses[command.first].behind = behind;
        }
    }
}

void FrameSubmitter::addBehindGlass(const Canvas& canvas, const GlassDraw& draw, const math::Rect2D& passRect, const GraphImage2D& image, GraphImage2D& behind, gpu::Device::Load load) {
    if (draw.progressive) {
        const BlurDraw2D& blur = *draw.progressive;
        const math::Transform2D placement = getPlacement(canvas, passRect) * *blur.area;
        std::optional<BlurPyramid2D::Box> box;
        if (blur.map.edge == BlurMap2D::Edge::Bounded) {
            box = {.pixels = getAreaPixels(placement), .leavesRest = blur.map.area.has_value()};
        }

        addProgressiveBlur({.blur = blur, .map = blur.map.image.getResource().get(), .placement = placement, .box = box}, image, behind, draw.read, load);
        return;
    }

    if (draw.blurPixels > 0.0F) {
        const GraphImage2D blurred = addBlur(image, -1.0F, draw.blurPixels, draw.read);
        addFilter(blurred, behind, -1.0F, {}, draw.read, load);
    } else {
        addCopy(image, behind, draw.read, load);
    }
}

math::Rect2D FrameSubmitter::getGlassSource(const math::Rect2D& read, const GlassDraw& draw, const GraphImage2D& image) noexcept {
    if (draw.blurPixels <= 0.0F) {
        return read;
    }

    const std::size_t levels = draw.progressive ? BlurPyramid2D::getLevelCount(image.width, image.height, draw.blurPixels) : getBlurLevel(image.width, image.height, draw.blurPixels) + 1;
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
void FrameSubmitter::drawGlass(const Canvas& canvas, const Command& command, const Matrix& matrix, const Draws& draws) {
    const GlassDraw& draw = state.glasses[command.first];
    if (draw.read.isEmpty() && !draws.counts) {
        return;
    }

    const Shade& shade = state.shades[command.shade];
    const std::uint8_t blend = getBlend(command, draws);
    const PassTarget2D pass = draws.pass;
    state.getGpu().applyPipeline(shade.material != nullptr ? state.getMaterialPipeline(*shade.material, Program::Glass, blend, pass, passLayout) : state.getPipeline(Program::Glass, blend, pass, passLayout, draw.polygon ? GlassDraw::kPolygonFeature : 0));
    applyClip(canvas, command.clip, draws.rect);
    const BoundImage behind = draws.counts ? getWhite() : getBoundImage(draw.behind);
    applyUniforms(matrix, command.blend, draws.rect.getSize());
    applyDraw(command.fade, command.transform, behind.form, command.tint);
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
        bindings.textures[RendererState::kSpriteTexture] = behind.image;
        bindings.samplers[RendererState::kSpriteSampler] = behind.sampler;
        const Glass& glass = draw.glass;
        const GlassParams params{
            .look = {0.0F, 0.0F, glass.refraction, glass.rim},
            .tint = {glass.tint.r, glass.tint.g, glass.tint.b, glass.tint.a},
            .rim = {glass.rimWidth, 0.0F, behind.size.x, behind.size.y},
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

void FrameSubmitter::drawMetaball(const Command& command, const Matrix& matrix, bool counts) {
    const MetaballDraw& draw = state.metaballs[command.first];
    const BoundImage field = counts ? getWhite() : getBoundImage(draw.field);

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = state.quad.get();
    bindings.textures[RendererState::kMetaballField] = field.image;
    bindings.samplers[0] = field.sampler;
    state.getGpu().applyBindings(bindings);

    MetaballVertexParams vertex{.viewProjection = matrix};
    vertex.area[0] = draw.area.x;
    vertex.area[1] = draw.area.y;
    vertex.area[2] = draw.area.width;
    vertex.area[3] = draw.area.height;
    vertex.field[0] = static_cast<float>(RendererState::getOutputColors(command.blend));
    applyBlock(RendererState::kVertexBlock, vertex);
    applyDraw(command.fade, command.transform, field.form, command.tint);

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

// The textures of a batch share their filter. A texture without mipmaps, such as the atlas of text, a render target or a dynamic texture, has a single level.
FrameSubmitter::TextureForm FrameSubmitter::getTextureForm(const graphics::TextureResource& texture, bool several) const noexcept {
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

void FrameSubmitter::bindMaterial(gpu::Device::Bindings& bindings, const Shade& shade, const BoundImage& texture, PassTarget2D pass, Program program) {
    const graphics::Shader::Program& made = state.getMaterialProgram(*shade.material, program, pass);
    for (const int slot : made.textures) {
        bindings.textures[static_cast<std::size_t>(slot)] = getMaterialImage(shade, texture, program, slot).image;
    }

    for (const auto& [sampler, view] : made.samplers) {
        bindings.samplers[static_cast<std::size_t>(sampler)] = getMaterialImage(shade, texture, program, view).sampler;
    }
}

FrameSubmitter::BoundImage FrameSubmitter::getMaterialImage(const Shade& shade, const BoundImage& texture, Program program, int slot) const {
    const std::vector<graphics::Shader::TextureSlot>& textures = shade.material->shader.getTextures();
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (textures[index].slot == slot) {
            return getBoundImage(*state.shadeTextures[shade.textureBegin + index]);
        }
    }

    if (program == Program::Batch && slot >= RendererState::kBatchTextures) {
        return getBoundImage(*shade.batchTextures[static_cast<std::size_t>(slot - RendererState::kBatchTextures)]);
    }

    return slot == 0 ? texture : getBoundImage(*state.white.getResource());
}

} // namespace haylen::graphics2d
