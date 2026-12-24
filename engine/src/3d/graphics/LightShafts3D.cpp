#include "haylen/3d/graphics/LightShafts3D.hpp"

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
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the images of half the size of a view that it keeps for each slot: two that the glow of each light spreads between, and one that sums the shafts of every light, each an array of a layer for each eye of a view of two eyes, with the options that the slot drew with last.
struct LightShafts3D::State {
    struct Images {
        std::array<graphics::GpuObject<gpu::Device::Image>, 3> images{};
        int width = 0;
        int height = 0;
        int views = 0;
        std::optional<Options> drawn;
    };

    // The block of `shafts3d_mask` for one eye, laid out under the std140 rules, whose rows `shafts3d.glsl` describes, and a view of two eyes holds one for each eye.
    struct MaskBlock {
        std::array<float, 4> light{};
        std::array<float, 4> lightColor{};
        std::array<float, 4> glow{};
        std::array<float, 4> area{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    // The block of `shafts3d_blur` for one eye.
    struct BlurBlock {
        std::array<float, 4> light{};
        std::array<float, 4> settings{};
        std::array<float, 4> way{};
    };

    // The block of `shafts3d_combine`.
    struct CombineBlock {
        std::array<float, 4> settings{};
    };

    static constexpr std::array<std::string_view, 3> kPrograms{"shafts3d_mask", "shafts3d_blur", "shafts3d_combine"};
    static constexpr std::size_t kSourceSlot = 0;
    static constexpr std::size_t kShaftsSlot = 1;
    static constexpr std::size_t kGlowImage = 0;
    static constexpr std::size_t kSpreadImage = 1;
    static constexpr std::size_t kSumImage = 2;

    // Each lookup of a pass lies nearer to the light than the one before by the same share of the distance that is left, and each step of a pass spans the eight lookups of the pass before, so the three passes gather the glow at 512 places along the way that follow each other without gaps.
    static constexpr std::array<float, 3> kSpreads{1.0F / 64.0F, 1.0F / 8.0F, 1.0F};

    // The share of the way to the light that the lookups stop short of, since steps by a share of the distance that is left never reach the light itself.
    static constexpr float kClosest = 1.0F / 256.0F;

    // How far the weight of a lookup falls by the `length` of the way, as a power of e.
    static constexpr float kWeightFall = 3.0F;

    // The shortest share of the way that the weight falls by, far below a pixel, so the power stays a number that the shader multiplies.
    static constexpr float kShortest = 1e-6F;

    // The shafts add light far above white, so their images take half floats.
    static constexpr gpu::Device::PixelFormat kShaftFormat = gpu::Device::PixelFormat::Rgba16Float;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] Images& prepareImages(std::size_t view, int width, int height, int views);
    [[nodiscard]] gpu::Device::Pipeline getSumPipeline(int views);
    [[nodiscard]] static bool isCasting(const lighting3d::Light3D& light) noexcept;
    [[nodiscard]] static float findWeightPower(float length) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Images> slots;
};

LightShafts3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void LightShafts3D::Options::check() const {
    if (!(std::isfinite(intensity) && intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of light shafts must be a finite number of at least 0.");
    }

    if (!(std::isfinite(radius) && radius > 0.0F)) {
        throw std::invalid_argument("The radius of light shafts must be a finite share of the height of the view above 0.");
    }

    if (!(std::isfinite(length) && length > 0.0F && length <= 1.0F)) {
        throw std::invalid_argument("The length of light shafts must be a share of the way to the light above 0 and of at most 1.");
    }
}

void LightShafts3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("shafts3d");
    shader->prepare(device);
}

// The images take half the size of the view, rounded up, and a slot keeps them while the view keeps its size and its count of eyes.
LightShafts3D::State::Images& LightShafts3D::State::prepareImages(std::size_t view, int width, int height, int views) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Images& images = slots[view];
    const int halfWidth = (width + 1) / 2;
    const int halfHeight = (height + 1) / 2;
    if (images.images[0].isValid() && images.width == halfWidth && images.height == halfHeight && images.views == views) {
        return images;
    }

    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (graphics::GpuObject<gpu::Device::Image>& image : images.images) {
        image = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = kShaftFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-shafts3d"});
    }

    images.width = halfWidth;
    images.height = halfHeight;
    images.views = views;
    return images;
}

// The last pass of the spread of each light adds its shafts to the sum of the shafts of the lights before it.
gpu::Device::Pipeline LightShafts3D::State::getSumPipeline(int views) {
    const std::uint64_t key = (1ULL << 40U) | (static_cast<std::uint64_t>(views) << 24U);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = kShaftFormat};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& blur = shader->getProgram(device, ScreenPass3D::getVariant(*shader, kPrograms[1], {}, views), views);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = blur.program.get(), .colors = std::span(&color, 1), .label = "haylen-shafts3d-sum"});
    return shader->keepPipeline(key, std::move(made));
}

bool LightShafts3D::State::isCasting(const lighting3d::Light3D& light) noexcept {
    return light.lightShafts && ViewLight3D::isPlaceable(light);
}

// The lookups of a pixel weigh their share of the distance to the light to this power, whose weight falls to about a twentieth, e to the power of -3, at the `length` of the way. The weights fade smoothly toward the light instead of ending at a share of the way, where the edges of the surfaces near the light would end the shafts in hard bands.
float LightShafts3D::State::findWeightPower(float length) noexcept {
    const float reach = -std::log1p(-std::clamp(length, kShortest, 1.0F - kClosest));
    return kWeightFall / reach;
}

LightShafts3D::LightShafts3D(graphics::Device& device) : LightShafts3D(device, Options{}) {}

LightShafts3D::LightShafts3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

LightShafts3D::~LightShafts3D() = default;

const LightShafts3D::Options& LightShafts3D::getOptions() const noexcept {
    return state->options;
}

void LightShafts3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support LightShafts3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(State::kShaftFormat);
    if (!(support.render && support.blend && support.filter)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws, blends or filters no images of half floats, which hold the shafts of light far above white, so views show their light without them."};
    }

    return {};
}

PostEffect3D::Needs LightShafts3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.depth = true, .added = true};
}

// The shafts are light that the air of the scene scatters, so the antialiasing gathers the edges of their glow with the jitter of its frames.
PostEffect3D::Stage LightShafts3D::getStage() const noexcept {
    return Stage::Scene;
}

void LightShafts3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> LightShafts3D::getTileChanges(int reach, const PostSettings3D&) const {
    return {std::format("Light shafts gather the glow at most {} pixels toward the light, so a shaft whose length reaches farther ends there.", reach)};
}

// For each light that casts shafts, the glow of the open sky around it spreads toward it in three passes, the last of which adds the shafts of the light to their sum, and the sum joins the light of the view in its output, and the added light of a view that keeps it in the output of that light. A view without such a light keeps its light as it is. A view of two eyes draws every pass for both eyes at once, with the light placed on each eye, and an eye that sees a light behind its camera draws no glow of it.
PostEffect3D::Result LightShafts3D::render(const Frame& frame) {
    State& current = *state;
    if (std::ranges::none_of(frame.lights, &State::isCasting)) {
        return {.light = frame.light, .additive = frame.additive};
    }

    current.loadShader(frame.shaders);
    const int views = static_cast<int>(frame.eyes.size());
    State::Images& images = current.prepareImages(frame.view, frame.width, frame.height, views);
    const Options& options = pickOptions(frame.settings, current.options);
    const bool changed = images.drawn != options;
    images.drawn = options;
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Pipeline masking = ScreenPass3D::getPipeline(current.device, *current.shader, 0, State::kPrograms[0], {}, State::kShaftFormat, gpu::Device::ColorMask::All, views);
    const gpu::Device::Pipeline spreading = ScreenPass3D::getPipeline(current.device, *current.shader, 1, State::kPrograms[1], {}, State::kShaftFormat, gpu::Device::ColorMask::All, views);
    const gpu::Device::Pipeline summing = current.getSumPipeline(views);
    const std::array<float, 4> area{1.0F / static_cast<float>(images.width), 1.0F / static_cast<float>(images.height), 0.0F, 0.0F};
    const std::array<float, 4> glow{options.radius * static_cast<float>(frame.tile.height) / static_cast<float>(frame.height), static_cast<float>(frame.width) / static_cast<float>(frame.height), frame.farDepth, 0.0F};
    bool summed = false;
    for (const lighting3d::Light3D& light : frame.lights) {
        if (!State::isCasting(light)) {
            continue;
        }

        // The light places itself on each eye, and an eye that sees it behind its camera keeps a glow without light.
        const math::Color color = light.getLinearColor();
        std::array<State::MaskBlock, gpu::Device::kMultiviewViews> masks{};
        bool placed = false;
        for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
            const ViewEffect3D::Eye& seen = frame.eyes[eye];
            State::MaskBlock& mask = masks[eye];
            mask.glow = glow;
            mask.area = area;
            mask.reconstruction = seen.reconstruction;
            const std::optional<ViewLight3D::Placement> placement = ViewLight3D::place(light, seen.viewMatrix, seen.projection);
            if (!placement) {
                continue;
            }

            // The place of the light counts its rows from the top of the images.
            const float across = placement->device.x * 0.5F + 0.5F;
            const float down = 0.5F - placement->device.y * 0.5F;
            mask.light = {across, down, placement->along, placement->directional ? 0.0F : 1.0F};
            const math::Vec3 camera = seen.viewMatrix.getAffineInverse().getTranslation();
            const float strength = ViewLight3D::findLightAtCamera(light, camera) * frame.exposure * options.intensity;
            mask.lightColor = {color.r * strength, color.g * strength, color.b * strength, 0.0F};
            placed = true;
        }

        if (!placed) {
            continue;
        }

        const std::span<const State::MaskBlock> eyeMasks = std::span(masks).first(frame.eyes.size());
        gpu::Device::Bindings depth;
        depth.textures[State::kSourceSlot] = frame.depth;
        depth.samplers[State::kSourceSlot] = nearest;
        const gpu::Device::ColorAttachment glowing{.image = images.images[State::kGlowImage].get(), .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(current.device, frame.composer, glowing, images.width, images.height, masking, depth, std::as_bytes(eyeMasks), "haylen-shafts3d-mask-pass", views);

        // The glow spreads from the first image into the second, back into the first, and into the sum.
        const std::array<std::size_t, 3> sources{State::kGlowImage, State::kSpreadImage, State::kGlowImage};
        const std::array<std::size_t, 3> targets{State::kSpreadImage, State::kGlowImage, State::kSumImage};
        for (std::size_t pass = 0; pass < State::kSpreads.size(); ++pass) {
            const bool last = pass + 1 == State::kSpreads.size();
            std::array<State::BlurBlock, gpu::Device::kMultiviewViews> blurs{};
            for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
                blurs[eye] = {.light = masks[eye].light, .settings = {area[0], area[1], State::kSpreads[pass], 0.0F}, .way = {State::findWeightPower(options.length), State::kClosest, static_cast<float>(frame.tile.reach) * 0.5F, 0.0F}};
            }

            const std::span<const State::BlurBlock> eyeBlurs = std::span(blurs).first(frame.eyes.size());
            gpu::Device::Bindings bindings;
            bindings.textures[State::kSourceSlot] = images.images[sources[pass]].get();
            bindings.samplers[State::kSourceSlot] = linear;
            gpu::Device::Load load = gpu::Device::Load::DontCare;
            if (last) {
                load = summed ? gpu::Device::Load::Keep : gpu::Device::Load::Clear;
            }

            const gpu::Device::ColorAttachment spread{.image = images.images[targets[pass]].get(), .load = load, .clear = math::Color::transparent()};
            ScreenPass3D::draw(current.device, frame.composer, spread, images.width, images.height, last ? summing : spreading, bindings, std::as_bytes(eyeBlurs), "haylen-shafts3d-blur-pass", views);
        }

        summed = true;
    }

    if (!summed) {
        return {.light = frame.light, .additive = frame.additive};
    }

    const State::CombineBlock settings{.settings = {frame.compresses ? 1.0F : 0.0F, 1.0F / static_cast<float>(frame.width), 1.0F / static_cast<float>(frame.height), 0.0F}};
    gpu::Device::Bindings combine;
    combine.textures[State::kSourceSlot] = frame.light;
    combine.samplers[State::kSourceSlot] = nearest;
    combine.textures[State::kShaftsSlot] = images.images[State::kSumImage].get();
    combine.samplers[State::kShaftsSlot] = linear;
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(current.device, *current.shader, 2, State::kPrograms[2], {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-shafts3d-combine-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = changed};
    }

    combine.textures[State::kSourceSlot] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-shafts3d-combine-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = changed};
}

} // namespace haylen::graphics3d
