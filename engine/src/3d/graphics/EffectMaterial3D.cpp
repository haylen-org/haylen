#include "haylen/3d/graphics/EffectMaterial3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "3d/graphics/MaterialPasses3D.hpp"
#include "3d/graphics/ScreenTrace3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The passes of the material, its values, its denoiser and what it keeps for each slot of a view: the image that the last pass measures for the denoiser, the values that the slot drew last and the frames in a row that it drew them while the view held still.
struct EffectMaterial3D::State {
    struct Slot {
        graphics::GpuObject<gpu::Device::Image> measured;
        int width = 0;
        int height = 0;
        int views = 0;
        graphics::ShaderValues values;
        std::uint64_t parameters = 0;
        std::uint64_t still = 0;
        bool drawn = false;
    };

    // The rows of the block of `haylen/3d/effect3d.glsl`, 7 for each eye and the row that the eyes share, laid out under the std140 rules, where a view of two eyes writes each row for the first eye and then for the second.
    static constexpr std::size_t kEyeRows = 7;
    static constexpr std::size_t kMaxRows = kEyeRows * gpu::Device::kMultiviewViews + 1;
    using Rows = std::array<std::array<float, 4>, kMaxRows>;

    static constexpr int kBlockSlot = 2;
    static constexpr int kPreviousLightSlot = 5;
    static constexpr int kFirstOwnBlock = 3;
    static constexpr int kFirstOwnTexture = 6;

    State(graphics::Device& graphics, Options settings) : device(graphics), options(std::move(settings)), passes(graphics, options.shader, options.passes, {.name = "an effect material", .library = "haylen/3d/effect3d.glsl", .firstOwnBlock = kFirstOwnBlock, .firstOwnTexture = kFirstOwnTexture, .scalesLast = options.denoise.has_value()}) {}

    [[nodiscard]] bool gathers() const noexcept;
    [[nodiscard]] Denoiser3D& getDenoiser();
    [[nodiscard]] MaterialPasses3D::Target prepareMeasured(const Surfaces& surfaces);
    [[nodiscard]] bool takeChange(const Surfaces& surfaces);
    [[nodiscard]] std::span<const std::array<float, 4>> writeBlock(const Surfaces& surfaces);
    [[nodiscard]] Denoiser3D::Target getOutput(const Surfaces& surfaces) const noexcept;
    void draw(const Surfaces& surfaces, const MaterialPasses3D::Target& target);

    graphics::Device& device;
    Options options;
    MaterialPasses3D passes;
    graphics::ShaderValues values;
    std::optional<Denoiser3D> denoiser;
    std::vector<Slot> slots;
    Rows rows{};
};

// Whether the material gathers its samples over the frames, for which its noise changes in every frame.
bool EffectMaterial3D::State::gathers() const noexcept {
    return options.denoise && options.denoise->history > 0.0F;
}

// The denoiser is made the first time a view measures, on a device whose support the renderer checked.
Denoiser3D& EffectMaterial3D::State::getDenoiser() {
    if (!denoiser) {
        denoiser.emplace(device, kLightFormat, *options.denoise);
    }

    return *denoiser;
}

// The image that the last pass measures has the size of the view divided by the scale of that pass, rounded up, with a layer for each eye of a view of two eyes.
MaterialPasses3D::Target EffectMaterial3D::State::prepareMeasured(const Surfaces& surfaces) {
    Slot& slot = slots[surfaces.view];
    const int scale = options.passes.empty() ? 1 : options.passes.back().scale;
    const int width = (surfaces.width + scale - 1) / scale;
    const int height = (surfaces.height + scale - 1) / scale;
    const int views = static_cast<int>(surfaces.eyes.size());
    if (!slot.measured.isValid() || slot.width != width || slot.height != height || slot.views != views) {
        const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
        slot.measured = device.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = kLightFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-effect-material3d"});
        slot.width = width;
        slot.height = height;
        slot.views = views;
    }

    return {.image = slot.measured.get(), .width = width, .height = height, .format = kLightFormat};
}

// Packs the values of the material and the parameters it reads for the draws of the view, and tells whether they changed since the slot drew last.
bool EffectMaterial3D::State::takeChange(const Surfaces& surfaces) {
    if (surfaces.view >= slots.size()) {
        slots.resize(surfaces.view + 1);
    }

    Slot& slot = slots[surfaces.view];
    const std::uint64_t parameters = passes.pack(values, surfaces.camera.parameters, surfaces.parameters);
    if (slot.drawn && slot.parameters == parameters && slot.values == values) {
        slot.still = surfaces.stillFrames > 0 ? slot.still + 1 : 0;
        return false;
    }

    slot.still = 0;
    slot.values = values;
    slot.parameters = parameters;
    slot.drawn = true;
    return true;
}

std::span<const std::array<float, 4>> EffectMaterial3D::State::writeBlock(const Surfaces& surfaces) {
    const std::size_t eyes = surfaces.eyes.size();
    for (std::size_t eye = 0; eye < eyes; ++eye) {
        const std::array<float, 16>& view = surfaces.eyes[eye].viewMatrix.values;
        const std::array<std::array<float, 4>, 4> reproject = ScreenTrace3D::getReprojection(surfaces.eyes[eye], surfaces.previousEyes[eye]);
        rows[eye] = {view[0], view[4], view[8], 0.0F};
        rows[eyes + eye] = {view[1], view[5], view[9], 0.0F};
        rows[eyes * 2 + eye] = {view[2], view[6], view[10], 0.0F};
        for (std::size_t column = 0; column < reproject.size(); ++column) {
            rows[eyes * (3 + column) + eye] = reproject[column];
        }
    }

    const bool turns = gathers() && surfaces.motion.isValid();
    const bool lit = surfaces.history && surfaces.previousLight.isValid();
    const std::size_t info = eyes * kEyeRows;
    rows[info] = {turns ? static_cast<float>(surfaces.frame % kNoiseFrames) : 0.0F, lit ? 1.0F : 0.0F, 0.0F, 0.0F};
    return std::span<const std::array<float, 4>>(rows).first(info + 1);
}

// The occlusion takes the red channel alone and keeps the shadows of the contact lights in the others, and where no surface drew it lets the whole light of the sky through.
Denoiser3D::Target EffectMaterial3D::State::getOutput(const Surfaces& surfaces) const noexcept {
    switch (options.output) {
    case Output::Reflections:
        return {.image = surfaces.reflections, .format = kLightFormat};
    case Output::Indirect:
        return {.image = surfaces.indirect, .format = kLightFormat};
    case Output::Occlusion:
        break;
    }

    return {.image = surfaces.occlusion, .format = kOcclusionFormat, .channels = gpu::Device::ColorMask::Red, .empty = 1.0F, .load = surfaces.openOcclusion().load};
}

// The surfaces have no light yet, so the first pass reads a white image, and the light of the frame before reaches the shader without exposure. The images between the passes keep half floats where the device draws and filters them.
void EffectMaterial3D::State::draw(const Surfaces& surfaces, const MaterialPasses3D::Target& target) {
    const gpu::Device::TextureType type = surfaces.eyes.size() > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    const gpu::Device::Image white = device.getWhiteTexture(type).getResource()->getImage();
    const gpu::Device::FormatSupport& floats = device.getGpu().getCapabilities().getFormat(kLightFormat);
    const std::array<MaterialPasses3D::ViewImage, 4> images{{
        {.slot = MaterialPasses3D::kDepthSlot, .image = surfaces.depth},
        {.slot = MaterialPasses3D::kNormalsSlot, .image = surfaces.normals},
        {.slot = MaterialPasses3D::kMotionSlot, .image = surfaces.motion},
        {.slot = kPreviousLightSlot, .image = surfaces.previousLight.isValid() ? surfaces.previousLight : white, .filter = graphics::Texture::Filter::Linear},
    }};
    const std::array<ScreenPass3D::Uniforms, 1> blocks{{{.slot = kBlockSlot, .bytes = std::as_bytes(writeBlock(surfaces))}}};
    const MaterialPasses3D::Frame frame{
        .composer = surfaces.composer,
        .view = surfaces.view,
        .width = surfaces.width,
        .height = surfaces.height,
        .format = floats.render && floats.filter ? kLightFormat : gpu::Device::PixelFormat::Rgba8,
        .eyes = surfaces.eyes,
        .farDepth = surfaces.farDepth,
        .pixelsPerPoint = surfaces.pixelsPerPoint,
        .tile = surfaces.tile,
        .images = images,
        .blocks = blocks,
    };
    passes.draw(frame, values, white, target, "haylen-effect-material3d-pass");
}

EffectMaterial3D::EffectMaterial3D(graphics::Device& device, Options options) {
    if (options.denoise) {
        options.denoise->check();
    }

    state = std::make_unique<State>(device, std::move(options));
}

EffectMaterial3D::~EffectMaterial3D() = default;

const EffectMaterial3D::Options& EffectMaterial3D::getOptions() const noexcept {
    return state->options;
}

void EffectMaterial3D::set(std::string_view name, std::span<const float> values) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, values);
}

void EffectMaterial3D::set(std::string_view name, math::Color value) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, value);
}

void EffectMaterial3D::setTexture(std::string_view name, graphics::Texture texture) {
    state->values.setTexture(state->options.shader, name, std::move(texture));
}

void EffectMaterial3D::setValues(graphics::ShaderValues values) {
    values.check(state->options.shader);
    Parameters3D::checkMaterialValues(state->options.shader, values);
    state->values = std::move(values);
}

const graphics::ShaderValues& EffectMaterial3D::getValues() const noexcept {
    return state->values;
}

// An occlusion without a denoiser writes bytes alone, and every other material keeps light or samples in half floats, as the motion of a view does.
ViewEffect3D::Support EffectMaterial3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const State& current = *state;
    const gpu::Device::FormatSupport& floats = capabilities.getFormat(kLightFormat);
    const bool reads = state->passes.declares(MaterialPasses3D::kMotionSlot) || state->passes.declares(State::kPreviousLightSlot);
    const bool writes = current.options.output != Output::Occlusion || current.options.denoise;
    if ((reads || writes) && !(floats.render && floats.filter)) {
        return {.state = Support::State::Unsupported, .reason = std::format("This device draws into or filters no images of half floats, which the effect material of the shader \"{}\" reads or keeps its result in.", current.options.shader.getName())};
    }

    return {};
}

ViewEffect3D::Needs EffectMaterial3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.motion = state->gathers() || state->passes.declares(MaterialPasses3D::kMotionSlot), .previousLight = state->passes.declares(State::kPreviousLightSlot)};
}

ViewEffect3D::Outputs EffectMaterial3D::getOutputs(Tier3D, const gpu::Device::Capabilities&) const {
    switch (state->options.output) {
    case Output::Reflections:
        return {.reflections = true};
    case Output::Indirect:
        return {.indirect = true};
    case Output::Occlusion:
        break;
    }

    return {.occlusion = gpu::Device::ColorMask::Red};
}

std::vector<std::string> EffectMaterial3D::getTileChanges(int reach) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The effect material of the shader \"{}\" sees the surfaces within the {} pixels around each tile, so a shader that reads farther shows the edges of the tiles.", state->options.shader.getName(), reach)};
}

// A material without a denoiser draws its last pass into the image of the view, which still changes while the light of the frame before that its shader reads follows from the frames before it. One with a denoiser measures into an image of its own, which the denoiser gathers and brings to the size of the view, and measures nothing while the denoiser keeps the result of a view that holds still. A value that changes counts as a view that moved, so the history follows the new values and a still view gathers their frames, while a value that changes in every frame, such as a time, still takes the noise out.
bool EffectMaterial3D::render(const Surfaces& surfaces) {
    State& current = *state;
    const bool changed = current.takeChange(surfaces);
    const Denoiser3D::Target output = current.getOutput(surfaces);
    if (!current.options.denoise) {
        current.draw(surfaces, {.image = output.image, .width = surfaces.width, .height = surfaces.height, .format = output.format, .channels = output.channels, .load = output.load});
        return changed || (current.passes.declares(State::kPreviousLightSlot) && current.slots[surfaces.view].still < kNoiseFrames);
    }

    Surfaces measured = surfaces;
    measured.stillFrames = changed ? 0 : surfaces.stillFrames;
    Denoiser3D& denoiser = current.getDenoiser();
    const MaterialPasses3D::Target samples = current.prepareMeasured(surfaces);
    if (!denoiser.keeps(measured)) {
        current.draw(measured, samples);
    }

    const gpu::Device::Image denoised = denoiser.denoise(measured, samples.image, samples.width, samples.height);
    denoiser.upsample(measured, denoised, samples.width, samples.height, output);
    return changed || denoiser.isSettling(measured);
}

} // namespace haylen::graphics3d
