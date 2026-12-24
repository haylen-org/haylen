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
#include "haylen/3d/lighting/Light3D.hpp"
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
        int views = 0;
    };

    // A light that shows a flare in the view that draws, with its place on each eye of the view, or nothing on an eye that it lies behind.
    struct Flaring {
        const lighting3d::Light3D* light = nullptr;
        std::array<std::optional<ViewLight3D::Placement>, gpu::Device::kMultiviewViews> placements{};
    };

    // The blocks of the vertex stage of `flare3d` and of `flare3d_visibility`, laid out under the std140 rules, whose rows `flare3d.glsl` describes, and their blocks in a view of two eyes, which hold the light and the numbers of each eye.
    struct ElementBlock {
        std::array<float, 4> light{};
        std::array<float, 4> lightColor{};
        std::array<float, 4> element{};
        std::array<float, 4> place{};
        std::array<float, 4> seenAt{};
    };

    struct StereoElementBlock {
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> light{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> lightColor{};
        std::array<float, 4> element{};
        std::array<float, 4> place{};
        std::array<float, 4> seenAt{};
    };

    struct VisibilityBlock {
        std::array<float, 4> light{};
        std::array<float, 4> occlusion{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    struct StereoVisibilityBlock {
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> light{};
        std::array<float, 4> occlusion{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> size{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> projection{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> offsets{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> depth{};
    };

    // An image with one texel for each light that shows a flare, which holds the share of the light that the view sees, in a layer for each eye of a view of two eyes, the count of its texels and its count of layers.
    struct Seen {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int views = 0;
    };

    // The programs of the effect, in the order of the indices of their pipelines.
    static constexpr std::array<std::string_view, 3> kPrograms{"flare3d", "flare3d_combine", "flare3d_visibility"};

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
    [[nodiscard]] Flares& prepareFlares(std::size_t view, int width, int height, int views);
    void prepareSeen(Seen& seen, int width, int views);
    void measureSeen(const Frame& frame, const Seen& seen, float occlusionRadius);
    [[nodiscard]] const std::string& getProgram(std::size_t index, int views);
    [[nodiscard]] gpu::Device::Pipeline getElementPipeline(int views);
    [[nodiscard]] static std::array<float, 4> getVisibilityLight(const std::optional<ViewLight3D::Placement>& placement) noexcept;
    [[nodiscard]] static bool isFlaring(const lighting3d::Light3D& light) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Flares> slots;

    // The lights that show a flare in the view that draws, what a view sees of them, and what the whole image of the capture that draws in tiles sees of them, which the view that measures the capture writes and its tiles read, with the count of the lights that it measured.
    std::vector<Flaring> flaring;
    Seen seen;
    Seen captureSeen;
    std::size_t captureLights = 0;

    // The names of the programs for passes of one view and of two views, which the effect finds once.
    std::array<std::array<std::string, kPrograms.size()>, 2> programs;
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

        if (element.image.isValid()) {
            element.image.getResource()->requireFilterable("The image of an element of lens flares");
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

// The image of the flares of a view of two eyes is an array of a layer for each eye.
LensFlares3D::State::Flares& LensFlares3D::State::prepareFlares(std::size_t view, int width, int height, int views) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Flares& flares = slots[view];
    if (flares.image.isValid() && flares.width == width && flares.height == height && flares.views == views) {
        return flares;
    }

    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    flares.image = device.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = kFlareFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flare3d"});
    flares.width = width;
    flares.height = height;
    flares.views = views;
    return flares;
}

// The image of what a view sees keeps its texels while the lights fit in them and the view keeps its count of eyes.
void LensFlares3D::State::prepareSeen(Seen& target, int width, int views) {
    if (target.image.isValid() && target.width >= width && target.views == views) {
        return;
    }

    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    target.image = device.makeImage({.type = type, .width = width, .height = 1, .layers = views, .format = kSeenFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flare3d-seen"});
    target.width = width;
    target.views = views;
}

const std::string& LensFlares3D::State::getProgram(std::size_t index, int views) {
    std::string& name = programs[views > 1 ? 1 : 0][index];
    if (name.empty()) {
        name = ScreenPass3D::getVariant(*shader, kPrograms[index], {}, views);
    }

    return name;
}

// The light of a placement as the program of what a view sees reads it, which a light behind an eye holds with a 0 in its last number, so that eye sees none of it.
std::array<float, 4> LensFlares3D::State::getVisibilityLight(const std::optional<ViewLight3D::Placement>& placement) noexcept {
    if (!placement) {
        return {};
    }

    return {placement->device.x, placement->device.y, placement->along, 1.0F};
}

// Each light that shows a flare measures, in its texel of the image, the share of the points around it where the depth of the view sees past it, and a view of two eyes measures each eye into its layer in a pass of two views.
void LensFlares3D::State::measureSeen(const Frame& frame, const Seen& target, float occlusionRadius) {
    gpu::Device& gpu = device.getGpu();
    const auto views = static_cast<int>(frame.eyes.size());
    const gpu::Device::ColorAttachment color{.image = target.image.get(), .load = gpu::Device::Load::DontCare};
    frame.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-flare3d-seen-pass", .views = views});
    gpu.applyPipeline(ScreenPass3D::getPipeline(device, *shader, 2, getProgram(2, views), kSeenFormat, gpu::Device::ColorMask::All, views));
    gpu::Device::Bindings bindings;
    bindings.textures[kDepthSlot] = frame.depth;
    bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
    for (std::size_t index = 0; index < flaring.size(); ++index) {
        const Flaring& entry = flaring[index];
        const math::Rect2D texel{static_cast<float>(index), 0.0F, 1.0F, 1.0F};
        gpu.applyViewport(texel);
        gpu.applyScissor(texel);
        const std::array<float, 4> occlusion{occlusionRadius, frame.farDepth, entry.light->type == lighting3d::Light3D::Type::Directional ? 0.0F : 1.0F, 0.0F};
        if (views == 1) {
            const VisibilityBlock block{.light = getVisibilityLight(entry.placements[0]), .occlusion = occlusion, .reconstruction = frame.eyes[0].reconstruction};
            gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
            gpu.draw(0, 3, 1);
            continue;
        }

        StereoVisibilityBlock block{.occlusion = occlusion};
        for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
            const ViewEffect3D::Reconstruction& reconstruction = frame.eyes[eye].reconstruction;
            block.light[eye] = getVisibilityLight(entry.placements[eye]);
            block.size[eye] = reconstruction.size;
            block.projection[eye] = reconstruction.projection;
            block.offsets[eye] = reconstruction.offsets;
            block.depth[eye] = reconstruction.depth;
        }

        gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
    }

    frame.composer.endPass();
}

// The elements add their light to the image of the flares, in passes of the count of views.
gpu::Device::Pipeline LensFlares3D::State::getElementPipeline(int views) {
    const std::uint64_t key = (1ULL << 40U) | (static_cast<std::uint64_t>(views) << 41U);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = kFlareFormat};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& program = shader->getProgram(device, getProgram(0, views), views);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-flare3d"});
    return shader->keepPipeline(key, std::move(made));
}

// A visible directional, spot or point light that asks for a flare shows one.
bool LensFlares3D::State::isFlaring(const lighting3d::Light3D& light) noexcept {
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

// Each element of the flare of each light that asks for one adds its light to the image of the flares, and the image joins the light of the view in its output, and the added light of a view that keeps it in the output of that light. A view without such a light keeps its light as it is. A view of two eyes places each light on each eye and draws both eyes in each pass of two views, and a light behind one eye flares in the other alone.
PostEffect3D::Result LensFlares3D::render(const Frame& frame) {
    State& current = *state;
    const ViewTile3D& tile = frame.tile;
    const bool part = tile.reach > 0;
    if (!part && tile.capture != 0) {
        current.captureLights = 0;
    }

    if (std::ranges::none_of(frame.lights, &State::isFlaring)) {
        return {.light = frame.light, .additive = frame.additive};
    }

    current.loadShader(frame.shaders);
    current.flaring.clear();
    for (const lighting3d::Light3D& light : frame.lights) {
        if (!State::isFlaring(light)) {
            continue;
        }

        State::Flaring entry{.light = &light};
        bool placed = false;
        for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
            entry.placements[eye] = ViewLight3D::place(light, frame.eyes[eye].viewMatrix, frame.eyes[eye].projection);
            placed = placed || entry.placements[eye].has_value();
        }

        if (placed) {
            current.flaring.push_back(entry);
        }
    }

    // The world lives on between the tiles of a capture, so a light that began to flare after the view of the whole image has no measure and flares in none of them.
    if (part) {
        current.flaring.resize(std::min(current.flaring.size(), current.captureLights));
    }

    if (current.flaring.empty()) {
        return {.light = frame.light, .additive = frame.additive};
    }

    // A tile of a capture reads what the view of the whole image saw of each light, so a flare fades alike in every tile, and every other view measures it, a view of the screen into an image of its own, so the views that the app draws between the frames of a capture keep what the capture measured.
    const auto views = static_cast<int>(frame.eyes.size());
    State::Seen& seen = tile.capture != 0 ? current.captureSeen : current.seen;
    if (!part) {
        current.prepareSeen(seen, static_cast<int>(current.flaring.size()), views);
        current.measureSeen(frame, seen, pickOptions(frame.settings, current.options).occlusionRadius);
    }

    if (!part && tile.capture != 0) {
        current.captureLights = current.flaring.size();
    }

    const State::Flares& flares = current.prepareFlares(frame.view, frame.width, frame.height, views);
    gpu::Device& gpu = current.device.getGpu();
    const gpu::Device::ColorAttachment cleared{.image = flares.image.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    frame.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-flare3d-pass", .views = views});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(frame.width), static_cast<float>(frame.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(current.getElementPipeline(views));

    // The view covers a part of the whole image, all of it for a view that is no tile, whose scale and middle take the clip space of the view to that of the whole image and back.
    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const float scaleX = static_cast<float>(tile.width) / width;
    const float scaleY = static_cast<float>(tile.height) / height;
    const float middleX = 2.0F * (static_cast<float>(tile.x) + width * 0.5F) / static_cast<float>(tile.width) - 1.0F;
    const float middleY = 1.0F - 2.0F * (static_cast<float>(tile.y) + height * 0.5F) / static_cast<float>(tile.height);
    const float aspect = static_cast<float>(tile.width) / static_cast<float>(tile.height);
    const Options& options = pickOptions(frame.settings, current.options);
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    std::array<math::Vec2, gpu::Device::kMultiviewViews> wholes{};
    std::array<float, gpu::Device::kMultiviewViews> strengths{};
    for (std::size_t index = 0; index < current.flaring.size(); ++index) {
        const State::Flaring& entry = current.flaring[index];
        const math::Color color = entry.light->getLinearColor();

        // Each eye sees the light from its own place, and an eye that the light lies behind keeps no light of it, whose element the vertex stage folds away since that eye sees none of the light.
        for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
            const std::optional<ViewLight3D::Placement>& placement = entry.placements[eye];
            const math::Vec3 camera = frame.eyes[eye].viewMatrix.getAffineInverse().getTranslation();
            strengths[eye] = placement ? ViewLight3D::findLightAtCamera(*entry.light, camera) * frame.exposure * options.intensity : 0.0F;
            wholes[eye] = placement ? math::Vec2{placement->device.x / scaleX + middleX, placement->device.y / scaleY + middleY} : math::Vec2{};
        }

        for (const Element& element : options.elements) {
            const math::Color tint = element.color.getLinear();
            const graphics::Texture& image = element.image.isValid() ? element.image : current.device.getWhiteTexture();
            current.device.requestLevels(image);
            gpu::Device::Bindings bindings;
            bindings.textures[State::kImageSlot] = image.getResource()->getImage();
            bindings.samplers[State::kImageSlot] = current.device.getSampler(image.getOptions());
            bindings.textures[State::kSeenSlot] = seen.image.get();
            bindings.samplers[State::kSeenSlot] = nearest;
            gpu.applyBindings(bindings);

            const std::array<float, 4> shape{element.distance, element.size, aspect, element.image.isValid() ? 1.0F : 0.0F};
            const std::array<float, 4> place{scaleX, scaleY, middleX, middleY};
            const std::array<float, 4> seenAt{static_cast<float>(index), 0.0F, 0.0F, 0.0F};
            if (views == 1) {
                const State::ElementBlock block{
                    .light = {wholes[0].x, wholes[0].y, 0.0F, 0.0F},
                    .lightColor = {color.r * tint.r * strengths[0], color.g * tint.g * strengths[0], color.b * tint.b * strengths[0], 0.0F},
                    .element = shape,
                    .place = place,
                    .seenAt = seenAt,
                };
                gpu.applyUniforms(State::kElementBlock, std::as_bytes(std::span(&block, 1)));
            } else {
                State::StereoElementBlock block{.element = shape, .place = place, .seenAt = seenAt};
                for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
                    block.light[eye] = {wholes[eye].x, wholes[eye].y, 0.0F, 0.0F};
                    block.lightColor[eye] = {color.r * tint.r * strengths[eye], color.g * tint.g * strengths[eye], color.b * tint.b * strengths[eye], 0.0F};
                }

                gpu.applyUniforms(State::kElementBlock, std::as_bytes(std::span(&block, 1)));
            }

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
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(current.device, *current.shader, 1, current.getProgram(1, views), frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-flare3d-combine-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output};
    }

    combine.textures[State::kLightSlot] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-flare3d-combine-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput};
}

} // namespace haylen::graphics3d
