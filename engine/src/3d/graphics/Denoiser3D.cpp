#include "haylen/3d/graphics/Denoiser3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs and pipelines of the denoiser and the images it keeps for each slot of a view.
struct Denoiser3D::State {
    // The programs of the denoiser in the order of their features.
    enum class Program : std::uint8_t {
        Temporal,
        Spatial,
        Upsample,
    };

    // The images of one slot of a view, arrays of a layer for each eye of a view of two eyes: the history of this frame and of the frame before, which swap every frame, and two images that the passes of the spatial step take turns writing, with the frames that its history weighs as, the frames in a row that it gathered while the view held still, the image it returned last, and whether the settings of its effect changed since its last frame.
    struct Slot {
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> history;
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> passes;
        std::size_t current = 0;
        int width = 0;
        int height = 0;
        int views = 0;
        std::uint64_t frame = 0;
        std::uint64_t gathered = 0;
        std::uint64_t still = 0;
        gpu::Device::Image result{};
        bool filled = false;
        bool restarted = false;
    };

    // The block of the programs, laid out under the std140 rules, whose rows `denoise3d.glsl` describes.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        ViewEffect3D::Reconstruction previous;
        std::array<float, 4> settings{};
        std::array<float, 4> imageSize{};
        std::array<float, 4> blur{};
    };

    // The block of the programs for a view of two eyes, laid out under the std140 rules as the variants with `stereo` declare it: the numbers of each eye and of each eye in the frame before as arrays of two, one for each eye, and then the rows that both eyes share.
    struct StereoBlock {
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> projection{};
        std::array<std::array<float, 4>, 2> offsets{};
        std::array<std::array<float, 4>, 2> depth{};
        std::array<std::array<float, 4>, 2> previousSize{};
        std::array<std::array<float, 4>, 2> previousProjection{};
        std::array<std::array<float, 4>, 2> previousOffsets{};
        std::array<std::array<float, 4>, 2> previousDepth{};
        std::array<float, 4> settings{};
        std::array<float, 4> imageSize{};
        std::array<float, 4> blur{};
    };

    static constexpr std::array<std::string_view, 3> kFeatures{"", "spatial", "upsample"};
    static constexpr std::array<std::string_view, 3> kLabels{"haylen-denoise3d-temporal-pass", "haylen-denoise3d-spatial-pass", "haylen-denoise3d-upsample-pass"};
    static constexpr std::size_t kNoisySlot = 0;
    static constexpr std::size_t kHistorySlot = 1;
    static constexpr std::size_t kDepthSlot = 2;
    static constexpr std::size_t kNormalsSlot = 3;
    static constexpr std::size_t kMotionSlot = 3;
    static constexpr std::size_t kPreviousDepthSlot = 4;
    static constexpr float kMaxHistory = 0.98F;
    static constexpr int kMaxPasses = 4;

    State(graphics::Device& graphics, gpu::Device::PixelFormat imageFormat, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] Slot& prepareSlot(std::size_t view, int width, int height, int views);
    [[nodiscard]] const Slot* findSlot(std::size_t view) const noexcept;
    [[nodiscard]] bool continues(const Slot& slot, const ViewEffect3D::Surfaces& surfaces) const noexcept;
    [[nodiscard]] bool holds(const Slot& slot, const ViewEffect3D::Surfaces& surfaces) const noexcept;
    void drawPass(const ViewEffect3D::Surfaces& surfaces, Program program, const Target& target, int width, int height, const gpu::Device::Bindings& bindings, const Block& block);
    [[nodiscard]] const std::string& getProgram(Program program, int views);
    [[nodiscard]] static Block makeBlock(const ViewEffect3D::Surfaces& surfaces, int width, int height);
    [[nodiscard]] static std::uint64_t getGatheringFrames(float history) noexcept;
    [[nodiscard]] static float getShare(float history, std::uint64_t gathered) noexcept;

    graphics::Device& device;
    gpu::Device::PixelFormat format;
    Options options;
    std::optional<graphics::Shader> shader;
    std::vector<Slot> slots;

    // The names of the variants of the programs, for one view and for two, which the denoiser finds the first time a view of that count draws.
    std::array<std::array<std::string, kFeatures.size()>, 2> programs;
};

Denoiser3D::State::State(graphics::Device& graphics, gpu::Device::PixelFormat imageFormat, const Options& settings) : device(graphics), format(imageFormat), options(settings) {}

void Denoiser3D::Options::check() const {
    if (!(history >= 0.0F && history <= State::kMaxHistory)) {
        throw std::invalid_argument("The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.");
    }

    if (spatialPasses < 0 || spatialPasses > State::kMaxPasses) {
        throw std::invalid_argument("The spatial passes of a denoiser must be a whole number from 0 to 4.");
    }
}

// The programs are made the first time a view needs them, and their stages start compiling on the queue of preparations where the device compiles a program when it is made.
void Denoiser3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("denoise3d");
    shader->prepare(device);
}

// A slot whose size or count of views changed makes its images again and starts its history over.
Denoiser3D::State::Slot& Denoiser3D::State::prepareSlot(std::size_t view, int width, int height, int views) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Slot& slot = slots[view];
    if (slot.history[0].isValid() && slot.width == width && slot.height == height && slot.views == views) {
        return slot;
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (std::size_t index = 0; index < 2; ++index) {
        slot.history[index] = device.own(gpu.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-denoise3d-history"}));
        slot.passes[index] = device.own(gpu.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-denoise3d-pass"}));
    }

    slot.width = width;
    slot.height = height;
    slot.views = views;
    slot.filled = false;
    return slot;
}

const Denoiser3D::State::Slot* Denoiser3D::State::findSlot(std::size_t view) const noexcept {
    return view < slots.size() ? &slots[view] : nullptr;
}

// A slot goes on from its history where it drew the frame before of a view that holds that frame and the settings of its effect stayed.
bool Denoiser3D::State::continues(const Slot& slot, const ViewEffect3D::Surfaces& surfaces) const noexcept {
    return slot.filled && !slot.restarted && slot.frame + 1 == surfaces.frame && surfaces.history;
}

// A slot whose view holds still with the settings of its effect kept gathers the plain average of its frames without rejecting or clipping its history, which holds what this frame shows.
bool Denoiser3D::State::holds(const Slot& slot, const ViewEffect3D::Surfaces& surfaces) const noexcept {
    return continues(slot, surfaces) && surfaces.stillFrames > 0 && options.history > 0.0F && surfaces.motion.isValid();
}

// A history gathers the plain average of its frames until that average weighs the history as much as the share of the options, after the share over 1 minus the share frames, 9 for 0.9, so the first frame of a history leaves no trace that must fade.
std::uint64_t Denoiser3D::State::getGatheringFrames(float history) noexcept {
    return static_cast<std::uint64_t>(std::ceil(static_cast<double>(history) / (1.0 - static_cast<double>(history))));
}

// The share of the history after `gathered` frames: 1 / 2 after one frame, 2 / 3 after two, and the share of the options once the history gathered its frames.
float Denoiser3D::State::getShare(float history, std::uint64_t gathered) noexcept {
    if (gathered >= getGatheringFrames(history)) {
        return history;
    }

    return static_cast<float>(gathered) / static_cast<float>(gathered + 1);
}

const std::string& Denoiser3D::State::getProgram(Program program, int views) {
    const auto index = static_cast<std::size_t>(program);
    std::string& name = programs[static_cast<std::size_t>(views - 1)][index];
    if (name.empty()) {
        const std::span<const std::string_view> features = std::span(kFeatures).subspan(index, program == Program::Temporal ? 0U : 1U);
        name = ScreenPass3D::getVariant(*shader, "denoise3d", features, views);
    }

    return name;
}

// The numbers of the view in this frame and in the frame before, with the size of an image that covers the view and the pixels of the view across each of its pixels.
Denoiser3D::State::Block Denoiser3D::State::makeBlock(const ViewEffect3D::Surfaces& surfaces, int width, int height) {
    const float scaleX = static_cast<float>(surfaces.width) / static_cast<float>(width);
    const float scaleY = static_cast<float>(surfaces.height) / static_cast<float>(height);
    return {.reconstruction = surfaces.eyes.front().reconstruction, .previous = surfaces.previousEyes.front().reconstruction, .settings = {0.0F, surfaces.farDepth, 0.0F, 1.0F}, .imageSize = {static_cast<float>(width), static_cast<float>(height), scaleX, scaleY}};
}

// A view of two eyes draws the pass as a pass of two views through the numbers of each eye, and every other view through the block of one view.
void Denoiser3D::State::drawPass(const ViewEffect3D::Surfaces& surfaces, Program program, const Target& target, int width, int height, const gpu::Device::Bindings& bindings, const Block& block) {
    const std::span<const ViewEffect3D::Eye> eyes = surfaces.eyes;
    const int views = static_cast<int>(eyes.size());
    const auto index = static_cast<std::size_t>(program);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, index, getProgram(program, views), target.format, target.channels, views);
    const bool whole = target.channels == gpu::Device::ColorMask::All;
    const gpu::Device::ColorAttachment color{.image = target.image, .load = whole ? gpu::Device::Load::DontCare : gpu::Device::Load::Keep};
    if (views == 1) {
        ScreenPass3D::draw(device, surfaces.composer, color, width, height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), kLabels[index]);
        return;
    }

    StereoBlock stereo{.settings = block.settings, .imageSize = block.imageSize, .blur = block.blur};
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewEffect3D::Reconstruction& numbers = eyes[eye].reconstruction;
        const ViewEffect3D::Reconstruction& previous = surfaces.previousEyes[eye].reconstruction;
        stereo.size[eye] = numbers.size;
        stereo.projection[eye] = numbers.projection;
        stereo.offsets[eye] = numbers.offsets;
        stereo.depth[eye] = numbers.depth;
        stereo.previousSize[eye] = previous.size;
        stereo.previousProjection[eye] = previous.projection;
        stereo.previousOffsets[eye] = previous.offsets;
        stereo.previousDepth[eye] = previous.depth;
    }

    ScreenPass3D::draw(device, surfaces.composer, color, width, height, pipeline, bindings, std::as_bytes(std::span(&stereo, 1)), kLabels[index], views);
}

Denoiser3D::Denoiser3D(graphics::Device& device, gpu::Device::PixelFormat format, const Options& options) {
    options.check();
    const gpu::Device::FormatSupport& support = device.getGpu().getCapabilities().getFormat(format);
    if (!support.render || !support.filter) {
        throw std::invalid_argument("A denoiser needs a format that the device draws into and filters.");
    }

    state = std::make_unique<State>(device, format, options);
}

Denoiser3D::~Denoiser3D() = default;

const Denoiser3D::Options& Denoiser3D::getOptions() const noexcept {
    return state->options;
}

void Denoiser3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
    restart();
}

void Denoiser3D::restart() noexcept {
    for (State::Slot& slot : state->slots) {
        slot.restarted = true;
    }
}

bool Denoiser3D::keeps(const ViewEffect3D::Surfaces& surfaces) const noexcept {
    const State::Slot* slot = state->findSlot(surfaces.view);
    return slot != nullptr && state->holds(*slot, surfaces) && slot->still >= ViewEffect3D::kNoiseFrames;
}

// The temporal step writes the history of this frame, which the spatial step then blurs, and a view without motion or a slot that did not draw the frame before takes the image as it is in place of the history. While the view holds still, the history gathers the plain average of the frames, and once it gathered every pattern of the noise of the effects, the slot keeps its result while the view holds still. A view of two eyes denoises an image of a layer for each eye, each eye in its layer through its own numbers.
gpu::Device::Image Denoiser3D::denoise(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image noisy, int width, int height) {
    State& current = *state;
    current.loadShader(surfaces.shaders);
    if (keeps(surfaces)) {
        State::Slot& kept = current.slots[surfaces.view];
        kept.frame = surfaces.frame;
        ++kept.still;
        return kept.result;
    }

    State::Slot& slot = current.prepareSlot(surfaces.view, width, height, static_cast<int>(surfaces.eyes.size()));
    const bool continues = current.continues(slot, surfaces);
    const bool holds = current.holds(slot, surfaces);
    float share = 0.0F;
    if (holds) {
        // The history of the frames before the view held still weighs as one of the frames that it gathers.
        slot.gathered = slot.still == 0 ? 1 : slot.gathered;
        share = static_cast<float>(slot.gathered) / static_cast<float>(slot.gathered + 1);
        slot.gathered += 1;
        slot.still += 1;
    } else if (continues) {
        share = State::getShare(current.options.history, slot.gathered);
        slot.gathered = std::min(slot.gathered + 1, State::getGatheringFrames(current.options.history));
        slot.still = 0;
    } else {
        slot.gathered = 1;
        slot.still = 0;
    }

    slot.frame = surfaces.frame;
    slot.filled = true;
    slot.restarted = false;
    slot.current ^= 1U;

    State::Block block = State::makeBlock(surfaces, width, height);
    block.settings = {share, surfaces.farDepth, continues ? 1.0F : 0.0F, 1.0F};
    block.blur = {current.options.followsRoughness ? 1.0F : 0.0F, holds ? 1.0F : 0.0F, 0.0F, 0.0F};

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    gpu::Device::Image result = noisy;
    if (surfaces.motion.isValid()) {
        gpu::Device::Bindings temporal;
        temporal.textures[State::kNoisySlot] = noisy;
        temporal.samplers[State::kNoisySlot] = nearest;
        temporal.textures[State::kHistorySlot] = slot.history[slot.current ^ 1U].get();
        temporal.samplers[State::kHistorySlot] = linear;
        temporal.textures[State::kDepthSlot] = surfaces.depth;
        temporal.samplers[State::kDepthSlot] = nearest;
        temporal.textures[State::kMotionSlot] = surfaces.motion;
        temporal.samplers[State::kMotionSlot] = nearest;
        temporal.textures[State::kPreviousDepthSlot] = surfaces.previousDepth;
        temporal.samplers[State::kPreviousDepthSlot] = nearest;
        result = slot.history[slot.current].get();
        current.drawPass(surfaces, State::Program::Temporal, {.image = result, .format = current.format}, width, height, temporal, block);
    }

    for (int pass = 0; pass < current.options.spatialPasses; ++pass) {
        block.settings[3] = static_cast<float>(1 << pass);
        gpu::Device::Bindings spatial;
        spatial.textures[State::kNoisySlot] = result;
        spatial.samplers[State::kNoisySlot] = nearest;
        spatial.textures[State::kDepthSlot] = surfaces.depth;
        spatial.samplers[State::kDepthSlot] = nearest;
        spatial.textures[State::kNormalsSlot] = surfaces.normals;
        spatial.samplers[State::kNormalsSlot] = nearest;
        const gpu::Device::Image written = slot.passes[static_cast<std::size_t>(pass) & 1U].get();
        current.drawPass(surfaces, State::Program::Spatial, {.image = written, .format = current.format}, width, height, spatial, block);
        result = written;
    }

    slot.result = result;
    return result;
}

void Denoiser3D::upsample(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image image, int width, int height, const Target& target) {
    State& current = *state;
    current.loadShader(surfaces.shaders);
    State::Block block = State::makeBlock(surfaces, width, height);
    block.blur[2] = target.empty;

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[State::kNoisySlot] = image;
    bindings.samplers[State::kNoisySlot] = nearest;
    bindings.textures[State::kDepthSlot] = surfaces.depth;
    bindings.samplers[State::kDepthSlot] = nearest;
    current.drawPass(surfaces, State::Program::Upsample, target, surfaces.width, surfaces.height, bindings, block);
}

// A view settles once the slot keeps its result, and a slot whose noise holds its place has nothing to gather.
bool Denoiser3D::isSettling(const ViewEffect3D::Surfaces& surfaces) const noexcept {
    const State::Slot* slot = state->findSlot(surfaces.view);
    if (state->options.history <= 0.0F || !surfaces.motion.isValid() || slot == nullptr) {
        return false;
    }

    return slot->still < ViewEffect3D::kNoiseFrames;
}

} // namespace haylen::graphics3d
