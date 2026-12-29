#include "3d/graphics/ImpostorBakes3D.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ImpostorMaterial3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

ImpostorBakes3D::ImpostorBakes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept : device(graphics), composer(frames), shaders(packages) {}

void ImpostorBakes3D::add(Subject subject, Callback done, core::Lifetime owner) {
    using Limits = gltf::GltfMaterial3D::Impostor;
    const Impostor3D::Options& options = subject.options;
    if (options.views < static_cast<int>(Limits::kMinViews) || options.views > static_cast<int>(Limits::kMaxViews)) {
        throw std::invalid_argument(std::format("An impostor takes {} to {} views along each side of their grid, but {} were asked for.", Limits::kMinViews, Limits::kMaxViews, options.views));
    }

    if (options.viewSize < Impostor3D::kMinViewSize || options.viewSize > Impostor3D::kMaxViewSize || !std::has_single_bit(static_cast<unsigned>(options.viewSize))) {
        throw std::invalid_argument(std::format("The size of a view of an impostor is a power of two from {} to {} pixels, but it is {}.", Impostor3D::kMinViewSize, Impostor3D::kMaxViewSize, options.viewSize));
    }

    const int side = options.views * options.viewSize;
    const int largest = device.getGpu().getCapabilities().maxTextureSize;
    if (side > largest) {
        throw std::invalid_argument(std::format("The {} views of {} pixels along each side make images of {} pixels, longer than the {} pixels that an image of this device holds. Bake fewer views or smaller ones.", options.views, options.viewSize, side, largest));
    }

    const float reach = subject.mesh.getSphere().radius;
    if (!(reach > 0.0F)) {
        throw std::invalid_argument("The mesh of an impostor covers a single point, so no view shows it.");
    }

    // The sphere of the views leaves a pixel free around the model, so no filter reads the edge of a view.
    const auto pixels = static_cast<float>(options.viewSize);
    const auto cells = static_cast<std::size_t>(options.views) * static_cast<std::size_t>(options.views);
    Bake bake{.number = ++bakeNumber, .subject = std::move(subject), .radius = reach * pixels / (pixels - 2.0F), .drawn = std::vector<std::uint8_t>(cells, 0), .done = std::move(done), .owner = std::move(owner)};
    for (std::size_t index = 0; index < bake.images.size(); ++index) {
        const graphics::Texture::ColorSpace space = index == kColors ? graphics::Texture::ColorSpace::Srgb : graphics::Texture::ColorSpace::Linear;
        bake.images[index] = device.createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear, .mipmaps = true, .colorSpace = space, .announcesLoss = false}, {.colorFormats = {kFormats[index]}, .announcesLoss = false});
    }

    bakes.push_back(std::move(bake));
}

void ImpostorBakes3D::collect() {
    std::erase_if(bakes, [](const Bake& bake) { return bake.asked ? bake.owner.isEnded() : !isHeld(bake); });
}

// The callback may ask for another bake, so nothing of the list is held while it runs, and one bake runs at a time, so a frame hands out one at most.
void ImpostorBakes3D::deliver() {
    const auto found = std::ranges::find_if(bakes, [](const Bake& bake) { return bake.asked && bake.isDrawn() && !bake.owner.isEnded(); });
    if (found == bakes.end()) {
        return;
    }

    found->asked = false;
    const Callback done = std::move(found->done);
    done(finish(*found));
}

std::vector<ImpostorBakes3D::Cell> ImpostorBakes3D::takeCells() {
    Bake* const bake = findRunning();
    if (bake == nullptr) {
        values = {};
        valuesSide = 0;
        return {};
    }

    if (!bake->world) {
        bake->world = makeWorld(bake->subject);
    }

    // The first view asks for the streamed levels that the bake shows, and draws again until they arrived.
    const int side = bake->subject.options.viewSize * kSamples;
    bake->settled = bake->settled || !bake->subject.streams || (bake->warmed && !device.isStreaming());
    prepareValues(side);
    const std::size_t fitting = kMostPixels / (static_cast<std::size_t>(side) * static_cast<std::size_t>(side));
    const std::size_t most = bake->settled ? std::clamp(fitting, std::size_t{1}, kMostViews) : 1;
    std::vector<Cell> cells;
    for (std::size_t cell = 0; cell < bake->drawn.size() && cells.size() < most; ++cell) {
        if (bake->drawn[cell] == 0) {
            cells.push_back({.slot = {.bake = bake->number, .cell = cell}, .world = bake->world, .camera = makeCamera(*bake, cell), .side = side});
        }
    }

    return cells;
}

void ImpostorBakes3D::fail(const core::Failure& failure) {
    const auto found = std::ranges::find_if(bakes, [](const Bake& bake) { return !bake.isDrawn(); });
    if (found == bakes.end()) {
        return;
    }

    const bool asked = found->asked;
    const bool heard = !found->owner.isEnded();
    const Callback done = std::move(found->done);
    bakes.erase(found);
    if (asked && heard) {
        done(failure);
    } else if (!asked) {
        core::Log::error("An impostor cannot draw again on the graphics device that replaced a lost one. {}", failure.message);
    }
}

void ImpostorBakes3D::write(const Slot& slot, const Drawn& drawn) {
    const auto found = std::ranges::find(bakes, slot.bake, &Bake::number);
    if (found == bakes.end() || found->drawn[slot.cell] != 0) {
        return;
    }

    if (!found->settled) {
        found->warmed = true;
        return;
    }

    std::array<gpu::Device::ColorAttachment, 3> colors{};
    for (std::size_t index = 0; index < colors.size(); ++index) {
        colors[index] = {.image = found->images[index].getColorAttachment(0), .load = found->drawnCount == 0 ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::transparent()};
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getPipeline();
    composer.beginPass({.colors = colors, .label = "haylen-impostor3d-pass"});
    const math::Rect2D place = getPlace(*found, slot.cell);
    gpu.applyViewport(place);
    gpu.applyScissor(place);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[0] = drawn.depth;
    bindings.textures[1] = drawn.normals;
    for (std::size_t value = 0; value < kValues; ++value) {
        bindings.textures[2 + value] = values[value].get();
    }

    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const math::Vec3 toward = getFrame(*found, slot.cell).toward;
    const Block block{
        .place = {place.x, place.y, place.width, static_cast<float>(kSamples)},
        .toward = {toward.x, toward.y, toward.z, 1.0F / found->radius},
        .empty = {drawn.emptyDepth, 0.0F, 0.0F, 0.0F},
        .size = drawn.reconstruction.size,
        .offsets = drawn.reconstruction.offsets,
        .depth = drawn.reconstruction.depth,
    };
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    gpu.draw(0, 3, 1);
    composer.endPass();

    found->drawn[slot.cell] = 1;
    ++found->drawnCount;
    if (!found->isDrawn()) {
        return;
    }

    found->world.reset();
    for (const graphics::RenderTarget& image : found->images) {
        device.generateMipmaps(image);
    }
}

bool ImpostorBakes3D::isBaking() const noexcept {
    return std::ranges::any_of(bakes, [](const Bake& bake) { return bake.asked || !bake.isDrawn(); });
}

void ImpostorBakes3D::forget() noexcept {
    for (Bake& bake : bakes) {
        std::ranges::fill(bake.drawn, std::uint8_t{0});
        bake.drawnCount = 0;
        bake.warmed = false;
        bake.settled = false;
    }
}

ImpostorBakes3D::Bake* ImpostorBakes3D::findRunning() noexcept {
    const auto found = std::ranges::find_if(bakes, [](const Bake& bake) { return !bake.isDrawn(); });
    return found == bakes.end() ? nullptr : &*found;
}

// The render target of each image holds its texture once.
bool ImpostorBakes3D::isHeld(const Bake& bake) noexcept {
    return std::ranges::any_of(bake.images, [](const graphics::RenderTarget& image) { return image.getTexture().getResource().use_count() > 1; });
}

ImpostorViews3D::Frame ImpostorBakes3D::getFrame(const Bake& bake, std::size_t cell) noexcept {
    const auto views = static_cast<std::size_t>(bake.subject.options.views);
    return ImpostorViews3D(views, bake.subject.options.hemisphere).getFrame(cell % views, cell / views);
}

math::Rect2D ImpostorBakes3D::getPlace(const Bake& bake, std::size_t cell) noexcept {
    const auto views = static_cast<std::size_t>(bake.subject.options.views);
    const auto side = static_cast<float>(bake.subject.options.viewSize);
    return {static_cast<float>(cell % views) * side, static_cast<float>(cell / views) * side, side, side};
}

// The model stands alone at the origin of a world of its own whose time holds still, at its finest level of detail whatever share of a view it covers.
std::shared_ptr<RenderWorld3D> ImpostorBakes3D::makeWorld(const Subject& subject) {
    constexpr float kFinestLevel = 1.0e6F;
    auto world = std::make_shared<RenderWorld3D>();
    world->setTimeScale(0.0F);
    static_cast<void>(world->add({.mesh = subject.mesh, .materials = subject.materials, .castsShadows = false, .receivesShadows = false, .lodBias = kFinestLevel}));
    return world;
}

// The view takes parallel rays over the sphere of the model, from two radii away from its middle.
Camera3D ImpostorBakes3D::makeCamera(const Bake& bake, std::size_t cell) {
    const ImpostorViews3D::Frame frame = getFrame(bake, cell);
    Camera3D camera;
    camera.position = bake.subject.mesh.getSphere().center + frame.toward * (2.0F * bake.radius);
    camera.rotation = math::Quat::fromMatrix(math::Mat3::fromColumns(frame.right, frame.up, frame.toward));
    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 2.0F * bake.radius;
    camera.nearPlane = 0.5F * bake.radius;
    camera.farPlane = 3.5F * bake.radius;
    camera.clear = Camera3D::Clear::Color;
    camera.clearColor = math::Color::transparent();
    camera.post.toneMapping = "none";
    camera.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    camera.samples = 1;
    return camera;
}

// A model whose every material is unlit stays unlit from far away.
Impostor3D::Baked ImpostorBakes3D::finish(const Bake& bake) const {
    const bool lit = std::ranges::any_of(bake.subject.materials, [](const Material3D& material) { return Material3D::isLit(material.getOptions().model); });
    const Material3D::Options look{
        .model = lit ? Material3D::Model::Lit : Material3D::Model::Unlit,
        .baseColorTexture = bake.images[kColors].getTexture(),
        .metallic = 1.0F,
        .roughness = 1.0F,
        .metallicRoughnessTexture = bake.images[kSurfaces].getTexture(),
        .alphaMode = Material3D::AlphaMode::Mask,
        .doubleSided = true,
    };
    const ModelData3D::Impostor shape{.views = static_cast<std::uint32_t>(bake.subject.options.views), .hemisphere = bake.subject.options.hemisphere, .center = bake.subject.mesh.getSphere().center, .radius = bake.radius};
    return {.mesh = Mesh3D::create(device, Impostor3D::makeQuad(bake.subject.mesh.getBox())), .material = ImpostorMaterial3D::create(shaders, look, shape, bake.images[kNormals].getTexture())};
}

void ImpostorBakes3D::prepareValues(int side) {
    if (!shader) {
        shader = shaders.get(kProgram);
        shader->prepare(device);
    }

    if (valuesSide == side) {
        return;
    }

    for (graphics::GpuObject<gpu::Device::Image>& image : values) {
        image = device.makeImage({.width = side, .height = side, .format = gpu::Device::PixelFormat::Rgba16Float, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-impostor3d-values"});
    }

    valuesSide = side;
}

gpu::Device::Pipeline ImpostorBakes3D::getPipeline() {
    constexpr std::uint64_t kKey = 0;
    if (const gpu::Device::Pipeline found = shader->findPipeline(kKey); found.isValid()) {
        return found;
    }

    std::array<gpu::Device::ColorTarget, kFormats.size()> colors{};
    for (std::size_t index = 0; index < colors.size(); ++index) {
        colors[index].format = kFormats[index];
    }

    const graphics::Shader::Program& program = shader->getProgram(device, kProgram);
    return shader->keepPipeline(kKey, device.makePipeline({.program = program.program.get(), .colors = colors, .label = "haylen-impostor3d"}));
}

} // namespace haylen::graphics3d
