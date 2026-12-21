#include "haylen/3d/graphics/LensFlares3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/ViewLight3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the image of the flares that it keeps for each slot of a view.
struct LensFlares3D::State {
    struct Flares {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
    };

    // The blocks of the vertex stage of `flare3d` and of `flare3d_visibility`, laid out under the std140 rules, whose rows `flare3d.glsl` describes.
    struct ElementBlock {
        std::array<float, 4> light{};
        std::array<float, 4> lightColor{};
        std::array<float, 4> element{};
        std::array<float, 4> place{};
        std::array<float, 4> seenAt{};
    };

    struct VisibilityBlock {
        std::array<float, 4> light{};
        std::array<float, 4> occlusion{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    // An image with one texel for each light that shows a flare, which holds the share of the light that the view sees, and the count of its texels.
    struct Seen {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
    };

    // The block of `flare3d_combine`.
    struct CombineBlock {
        std::array<float, 4> settings{};
    };

    static constexpr std::size_t kImageSlot = 0;
    static constexpr std::size_t kSeenSlot = 1;
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kFlaresSlot = 1;
    static constexpr int kElementBlock = 1;
    static constexpr int kVerticesOfAnElement = 6;

    // The flares add light far above white, so their image takes half floats, and the shares of the lights that the view sees lie between 0 and 1, which 8 bits hold.
    static constexpr gpu::Device::PixelFormat kFlareFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kSeenFormat = gpu::Device::PixelFormat::Rgba8;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] Flares& prepareFlares(std::size_t view, int width, int height);
    void prepareSeen(Seen& seen, int width);
    void measureSeen(const Frame& frame, const Seen& seen, float occlusionRadius);
    [[nodiscard]] gpu::Device::Pipeline getElementPipeline();
    [[nodiscard]] static bool isFlaring(const RenderWorld3D::LightOptions& light) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Flares> slots;

    // The lights that show a flare in the view that draws, what a view sees of them, and what the whole image of the capture that draws in tiles sees of them, which the view that measures the capture writes and its tiles read.
    std::vector<ViewLight3D::Placement> placements;
    std::vector<const RenderWorld3D::LightOptions*> flaring;
    Seen seen;
    Seen captureSeen;
    std::uint64_t capture = 0;
};

LensFlares3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

std::vector<LensFlares3D::Element> LensFlares3D::Options::defaultElements() {
    return {
        {.distance = 0.0F, .size = 0.12F, .color = {1.0F, 0.92F, 0.8F, 1.0F}}, {.distance = 0.4F, .size = 0.03F, .color = {0.35F, 0.5F, 0.9F, 1.0F}}, {.distance = 0.7F, .size = 0.07F, .color = {0.4F, 0.75F, 0.45F, 1.0F}}, {.distance = 1.2F, .size = 0.04F, .color = {0.9F, 0.55F, 0.35F, 1.0F}}, {.distance = 1.5F, .size = 0.11F, .color = {0.35F, 0.45F, 0.8F, 1.0F}}, {.distance = 1.9F, .size = 0.05F, .color = {0.85F, 0.7F, 0.45F, 1.0F}},
    };
}

void LensFlares3D::Options::check() const {
    if (!(std::isfinite(intensity) && intensity >= 0.0F && std::isfinite(occlusionRadius) && occlusionRadius >= 0.0F)) {
        throw std::invalid_argument("The intensity and the occlusion radius of lens flares must be finite numbers of at least 0.");
    }

    if (elements.empty() || elements.size() > kMaxElements) {
        throw std::invalid_argument(std::format("Lens flares take from 1 to {} elements.", kMaxElements));
    }

    for (const Element& element : elements) {
        if (!(std::isfinite(element.distance) && std::isfinite(element.size) && element.size > 0.0F)) {
            throw std::invalid_argument("Each element of lens flares must have a finite distance and a finite size above 0.");
        }

        if (element.image.isValid() && element.image.getType() != gpu::Device::TextureType::Flat) {
            throw std::invalid_argument(std::format("The image of an element of lens flares must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(element.image.getType())));
        }
    }
}

void LensFlares3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("flare3d");
    shader->prepare(device);
}

LensFlares3D::State::Flares& LensFlares3D::State::prepareFlares(std::size_t view, int width, int height) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Flares& flares = slots[view];
    if (flares.image.isValid() && flares.width == width && flares.height == height) {
        return flares;
    }

    flares.image = device.own(device.getGpu().makeImage({.width = width, .height = height, .format = kFlareFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flare3d"}));
    flares.width = width;
    flares.height = height;
    return flares;
}

// The image of what a view sees keeps its texels while the lights fit in them.
void LensFlares3D::State::prepareSeen(Seen& target, int width) {
    if (target.image.isValid() && target.width >= width) {
        return;
    }

    target.image = device.own(device.getGpu().makeImage({.width = width, .height = 1, .format = kSeenFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flare3d-seen"}));
    target.width = width;
}

// Each light that shows a flare measures, in its texel of the image, the share of the points around it where the depth of the view sees past it.
void LensFlares3D::State::measureSeen(const Frame& frame, const Seen& target, float occlusionRadius) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = target.image.get(), .load = gpu::Device::Load::DontCare};
    frame.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-flare3d-seen-pass"});
    gpu.applyPipeline(ScreenPass3D::getPipeline(device, *shader, 2, "flare3d_visibility", kSeenFormat, gpu::Device::ColorMask::All));
    gpu::Device::Bindings bindings;
    bindings.textures[kDepthSlot] = frame.depth;
    bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
    for (std::size_t index = 0; index < placements.size(); ++index) {
        const ViewLight3D::Placement& placement = placements[index];
        const math::Rect2D texel{static_cast<float>(index), 0.0F, 1.0F, 1.0F};
        gpu.applyViewport(texel);
        gpu.applyScissor(texel);
        const VisibilityBlock block{
            .light = {placement.device.x, placement.device.y, placement.along, 1.0F},
            .occlusion = {occlusionRadius, frame.farDepth, placement.directional ? 0.0F : 1.0F, 0.0F},
            .reconstruction = frame.reconstruction,
        };
        gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
    }

    frame.composer.endPass();
}

// The elements add their light to the image of the flares.
gpu::Device::Pipeline LensFlares3D::State::getElementPipeline() {
    constexpr std::uint64_t kKey = 1ULL << 40U;
    if (const gpu::Device::Pipeline found = shader->findPipeline(kKey); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = kFlareFormat};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& program = shader->getProgram(device, "flare3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-flare3d"}));
    return shader->keepPipeline(kKey, std::move(made));
}

// A visible directional, spot or point light that asks for a flare shows one.
bool LensFlares3D::State::isFlaring(const RenderWorld3D::LightOptions& light) noexcept {
    return light.lensFlare && ViewLight3D::isPlaceable(light);
}

LensFlares3D::LensFlares3D(graphics::Device& device) : LensFlares3D(device, Options{}) {}

LensFlares3D::LensFlares3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

LensFlares3D::~LensFlares3D() = default;

const LensFlares3D::Options& LensFlares3D::getOptions() const noexcept {
    return state->options;
}

void LensFlares3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support LensFlares3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(State::kFlareFormat);
    if (!(support.render && support.blend)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws or blends no images of half floats, which hold the flares of a lens far above white, so views show their light without them."};
    }

    return {};
}

PostEffect3D::Needs LensFlares3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.depth = true, .added = true};
}

PostEffect3D::Stage LensFlares3D::getStage() const noexcept {
    return Stage::Lens;
}

// The tiles place every element in the whole image and draw the part of it that falls inside them, while the depth around a light far past a tile lies outside it, so the view of the whole image that a capture draws first measures what it sees of each light, at most `Renderer3D::kExposureSide` pixels on a side.
void LensFlares3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> LensFlares3D::getTileChanges(int, const PostSettings3D&) const {
    return {std::format("Lens flares fade by what a view of the whole image of at most {} pixels on a side sees of each light, the same in every tile.", Renderer3D::kExposureSide)};
}

// Each element of the flare of each light that asks for one adds its light to the image of the flares, and the image joins the light of the view in its output, and the added light of a view that keeps it in the output of that light. A view without such a light keeps its light as it is.
PostEffect3D::Result LensFlares3D::render(const Frame& frame) {
    State& current = *state;
    if (std::ranges::none_of(frame.lights, &State::isFlaring)) {
        return {.light = frame.light, .additive = frame.additive};
    }

    current.loadShader(frame.shaders);
    current.placements.clear();
    current.flaring.clear();
    for (const RenderWorld3D::LightOptions& light : frame.lights) {
        const std::optional<ViewLight3D::Placement> placement = State::isFlaring(light) ? ViewLight3D::place(light, frame.viewMatrix, frame.projection) : std::nullopt;
        if (placement) {
            current.placements.push_back(*placement);
            current.flaring.push_back(&light);
        }
    }

    if (current.placements.empty()) {
        return {.light = frame.light, .additive = frame.additive};
    }

    // A tile of a capture reads what the view of the whole image saw of each light, so a flare fades alike in every tile, and every other view measures it, a view of the screen into an image of its own, so the views that the app draws between the frames of a capture keep what the capture measured.
    const ViewTile3D& tile = frame.tile;
    const bool part = tile.reach > 0;
    const int lights = static_cast<int>(current.placements.size());
    if (part && (current.capture != tile.capture || current.captureSeen.width < lights)) {
        throw std::logic_error("A tile of a capture drew lens flares before the view of its whole image measured them.");
    }

    State::Seen& seen = tile.capture != 0 ? current.captureSeen : current.seen;
    if (!part) {
        current.prepareSeen(seen, lights);
        current.measureSeen(frame, seen, pickOptions(frame.settings, current.options).occlusionRadius);
    }

    if (!part && tile.capture != 0) {
        current.capture = tile.capture;
    }

    const State::Flares& flares = current.prepareFlares(frame.view, frame.width, frame.height);
    gpu::Device& gpu = current.device.getGpu();
    const gpu::Device::ColorAttachment cleared{.image = flares.image.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    frame.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-flare3d-pass"});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(frame.width), static_cast<float>(frame.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(current.getElementPipeline());

    // The view covers a part of the whole image, all of it for a view that is no tile, whose scale and middle take the clip space of the view to that of the whole image and back.
    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const float scaleX = static_cast<float>(tile.width) / width;
    const float scaleY = static_cast<float>(tile.height) / height;
    const float middleX = 2.0F * (static_cast<float>(tile.x) + width * 0.5F) / static_cast<float>(tile.width) - 1.0F;
    const float middleY = 1.0F - 2.0F * (static_cast<float>(tile.y) + height * 0.5F) / static_cast<float>(tile.height);
    const float aspect = static_cast<float>(tile.width) / static_cast<float>(tile.height);
    const Options& options = pickOptions(frame.settings, current.options);
    const math::Vec3 camera = frame.viewMatrix.getAffineInverse().getTranslation();
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    for (std::size_t index = 0; index < current.placements.size(); ++index) {
        const ViewLight3D::Placement& placement = current.placements[index];
        const RenderWorld3D::LightOptions& light = *current.flaring[index];
        const math::Color color = light.color.getLinear();
        const float strength = ViewLight3D::findLightAtCamera(light, camera) * frame.exposure * options.intensity;
        const math::Vec2 whole{placement.device.x / scaleX + middleX, placement.device.y / scaleY + middleY};
        for (const Element& element : options.elements) {
            const math::Color tint = element.color.getLinear();
            const graphics::Texture& image = element.image.isValid() ? element.image : current.device.getWhiteTexture();
            const State::ElementBlock block{
                .light = {whole.x, whole.y, 0.0F, 0.0F},
                .lightColor = {color.r * tint.r * strength, color.g * tint.g * strength, color.b * tint.b * strength, 0.0F},
                .element = {element.distance, element.size, aspect, element.image.isValid() ? 1.0F : 0.0F},
                .place = {scaleX, scaleY, middleX, middleY},
                .seenAt = {static_cast<float>(index), 0.0F, 0.0F, 0.0F},
            };
            gpu::Device::Bindings bindings;
            bindings.textures[State::kImageSlot] = image.getResource()->getImage();
            bindings.samplers[State::kImageSlot] = current.device.getSampler(image.getOptions());
            bindings.textures[State::kSeenSlot] = seen.image.get();
            bindings.samplers[State::kSeenSlot] = nearest;
            gpu.applyBindings(bindings);
            gpu.applyUniforms(State::kElementBlock, std::as_bytes(std::span(&block, 1)));
            gpu.draw(0, State::kVerticesOfAnElement, 1);
        }
    }

    frame.composer.endPass();

    const State::CombineBlock settings{.settings = {frame.compresses ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};
    gpu::Device::Bindings combine;
    combine.textures[State::kLightSlot] = frame.light;
    combine.samplers[State::kLightSlot] = nearest;
    combine.textures[State::kFlaresSlot] = flares.image.get();
    combine.samplers[State::kFlaresSlot] = nearest;
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(current.device, *current.shader, 1, "flare3d_combine", frame.format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-flare3d-combine-pass");
    if (!frame.additive.isValid()) {
        return {.light = frame.output};
    }

    combine.textures[State::kLightSlot] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-flare3d-combine-added-pass");
    return {.light = frame.output, .additive = frame.additiveOutput};
}

} // namespace haylen::graphics3d
