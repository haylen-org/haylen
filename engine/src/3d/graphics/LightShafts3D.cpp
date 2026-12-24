#include "haylen/3d/graphics/LightShafts3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/ViewLight3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the options that each slot of a view drew with last.
struct LightShafts3D::State {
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
    static constexpr std::array<std::string_view, 3> kImageNames{"glow", "spread", "sum"};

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
    [[nodiscard]] bool takeChange(std::size_t view, const Options& given);
    [[nodiscard]] static bool isCasting(const lighting3d::Light3D& light) noexcept;
    [[nodiscard]] static float findWeightPower(float length) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<std::optional<Options>> drawn;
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

// Whether the options differ from those that the slot drew with last.
bool LightShafts3D::State::takeChange(std::size_t view, const Options& given) {
    if (view >= drawn.size()) {
        drawn.resize(view + 1);
    }

    const bool changed = drawn[view] != given;
    drawn[view] = given;
    return changed;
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
    const EffectImages3D::Shape half{.width = (frame.width + 1) / 2, .height = (frame.height + 1) / 2, .eyes = views, .format = State::kShaftFormat};
    std::array<gpu::Device::Image, State::kImageNames.size()> images;
    for (std::size_t index = 0; index < images.size(); ++index) {
        images[index] = frame.images.get(State::kImageNames[index], half).image;
    }
    const Options& options = pickOptions(frame.settings, current.options);
    const bool changed = current.takeChange(frame.view, options);
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Pipeline masking = ScreenPass3D::getPipeline(frame.composer, *current.shader, State::kPrograms[0], {}, State::kShaftFormat, gpu::Device::ColorMask::All, views);
    const gpu::Device::Pipeline spreading = ScreenPass3D::getPipeline(frame.composer, *current.shader, State::kPrograms[1], {}, State::kShaftFormat, gpu::Device::ColorMask::All, views);

    // The last pass of the spread of each light adds its shafts to the sum of the shafts of the lights before it.
    const gpu::Device::Pipeline summing = ScreenPass3D::getPipeline(frame.composer, *current.shader, State::kPrograms[1], {}, State::kShaftFormat, gpu::Device::ColorMask::All, views, ScreenPass3D::Layering::Add);
    const std::array<float, 4> area{1.0F / static_cast<float>(half.width), 1.0F / static_cast<float>(half.height), 0.0F, 0.0F};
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
        const gpu::Device::ColorAttachment glowing{.image = images[State::kGlowImage], .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(current.device, frame.composer, glowing, half.width, half.height, masking, depth, std::as_bytes(eyeMasks), "haylen-shafts3d-mask-pass", views);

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
            bindings.textures[State::kSourceSlot] = images[sources[pass]];
            bindings.samplers[State::kSourceSlot] = linear;
            gpu::Device::Load load = gpu::Device::Load::DontCare;
            if (last) {
                load = summed ? gpu::Device::Load::Keep : gpu::Device::Load::Clear;
            }

            const gpu::Device::ColorAttachment spread{.image = images[targets[pass]], .load = load, .clear = math::Color::transparent()};
            ScreenPass3D::draw(current.device, frame.composer, spread, half.width, half.height, last ? summing : spreading, bindings, std::as_bytes(eyeBlurs), "haylen-shafts3d-blur-pass", views);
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
    combine.textures[State::kShaftsSlot] = images[State::kSumImage];
    combine.samplers[State::kShaftsSlot] = linear;
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(frame.composer, *current.shader, State::kPrograms[2], {}, frame.format, gpu::Device::ColorMask::All, views);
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
