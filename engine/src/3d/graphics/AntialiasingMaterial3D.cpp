#include "haylen/3d/graphics/AntialiasingMaterial3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/MaterialPasses3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics3d {

// The passes of the material, its values and what it keeps for each slot of a view: the images of the history of a shader that reads one, which take turns, one holding the frame before while the other takes the frame, those of the added light of a view that has it, the values that the slot drew last and the frames in a row that it drew while the view held still.
struct AntialiasingMaterial3D::State {
    struct Slot {
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> images;
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> added;
        std::size_t index = 0;
        int width = 0;
        int height = 0;
        int views = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        bool fresh = true;
        bool addedKept = false;
        graphics::ShaderValues values;
        std::uint64_t parameters = 0;
        std::uint64_t still = 0;
    };

    // The block of `haylen/3d/antialiasing3d.glsl`, laid out under the std140 rules, whose rows it describes.
    struct Block {
        std::array<float, 4> jitter{};
        std::array<float, 4> frame{};
    };

    static constexpr MaterialPasses3D::Kind kKind{.name = "an antialiasing material", .library = "haylen/3d/antialiasing3d.glsl", .firstOwnBlock = 3, .firstOwnTexture = 6};
    static constexpr int kHistorySlot = 5;
    static constexpr int kBlockSlot = 2;

    State(graphics::Device& graphics, Options settings) : device(graphics), options(std::move(settings)), passes(graphics, options.shader, options.passes, kKind) {}

    [[nodiscard]] Slot& prepareSlot(const Frame& frame, bool keeps);
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeImage(const Frame& frame, std::string_view label);
    [[nodiscard]] std::uint64_t getStillFrames() const noexcept;
    void draw(const Frame& frame, const MaterialPasses3D::Frame& shared, const Slot& slot, bool added);

    graphics::Device& device;
    Options options;
    MaterialPasses3D passes;
    graphics::ShaderValues values;
    std::vector<Slot> slots;
};

// A slot keeps its images while the view keeps its size, its format and its count of eyes, and new images start the history over. A view whose frame before wrote no added light starts both histories over, so the two hold the same frames.
AntialiasingMaterial3D::State::Slot& AntialiasingMaterial3D::State::prepareSlot(const Frame& frame, bool keeps) {
    if (frame.view >= slots.size()) {
        slots.resize(frame.view + 1);
    }

    Slot& slot = slots[frame.view];
    const bool adds = frame.additive.isValid();
    if (!keeps) {
        slot.images = {};
        slot.added = {};
        slot.fresh = true;
        return slot;
    }

    const bool sized = slot.images[0].isValid() && slot.width == frame.width && slot.height == frame.height && slot.format == frame.format && slot.views == frame.getViews();
    if (!sized) {
        for (graphics::GpuObject<gpu::Device::Image>& image : slot.images) {
            image = makeImage(frame, "haylen-antialiasing-material3d-history");
        }

        slot.added = {};
        slot.width = frame.width;
        slot.height = frame.height;
        slot.views = frame.getViews();
        slot.format = frame.format;
        slot.fresh = true;
    }

    if (adds && !slot.added[0].isValid()) {
        for (graphics::GpuObject<gpu::Device::Image>& image : slot.added) {
            image = makeImage(frame, "haylen-antialiasing-material3d-added-history");
        }
    }

    slot.fresh = slot.fresh || (adds && !slot.addedKept);
    slot.addedKept = adds;
    return slot;
}

graphics::GpuObject<gpu::Device::Image> AntialiasingMaterial3D::State::makeImage(const Frame& frame, std::string_view label) {
    const gpu::Device::TextureType type = frame.getViews() > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    return device.makeImage({.type = type, .width = frame.width, .height = frame.height, .layers = frame.getViews(), .format = frame.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
}

// The frames in a row that a still view gathers: whole turns of the jitter that hold every pattern of the noise of the effects.
std::uint64_t AntialiasingMaterial3D::State::getStillFrames() const noexcept {
    const std::uint64_t turn = std::max<std::uint64_t>(options.jitter.size(), 1);
    return (ViewEffect3D::kNoiseFrames + turn - 1) / turn * turn;
}

// Draws the passes over the light of the view or over its added light, with the history of the same light.
void AntialiasingMaterial3D::State::draw(const Frame& frame, const MaterialPasses3D::Frame& shared, const Slot& slot, bool added) {
    const std::array<graphics::GpuObject<gpu::Device::Image>, 2>& kept = added ? slot.added : slot.images;
    const bool keeps = kept[0].isValid();
    const gpu::Device::Image source = added ? frame.additive : frame.light;
    const gpu::Device::Image output = added ? frame.additiveOutput : frame.output;
    const MaterialPasses3D::Target target{.image = keeps ? kept[slot.index ^ 1U].get() : output, .width = frame.width, .height = frame.height, .format = frame.format};
    const std::array<MaterialPasses3D::ViewImage, 3> images{{
        {.slot = MaterialPasses3D::kDepthSlot, .image = frame.depth},
        {.slot = MaterialPasses3D::kMotionSlot, .image = frame.motion},
        {.slot = kHistorySlot, .image = keeps ? kept[slot.index].get() : source, .filter = graphics::Texture::Filter::Linear},
    }};
    MaterialPasses3D::Frame drawing = shared;
    drawing.images = images;
    passes.draw(drawing, values, source, target, added ? "haylen-antialiasing-material3d-added-pass" : "haylen-antialiasing-material3d-pass");
}

AntialiasingMaterial3D::AntialiasingMaterial3D(graphics::Device& device, Options options) {
    if (options.jitter.size() > kMaxJitter) {
        throw std::invalid_argument(std::format("The jitter of an antialiasing material holds {} offsets, and the most that it takes is {}.", options.jitter.size(), kMaxJitter));
    }

    const auto outside = [](float value) { return !(std::abs(value) <= 0.5F); };
    if (std::ranges::any_of(options.jitter, [&outside](math::Vec2 offset) { return outside(offset.x) || outside(offset.y); })) {
        throw std::invalid_argument("Each offset of the jitter of an antialiasing material is a share of a pixel and must be from -0.5 to 0.5 along each axis.");
    }

    state = std::make_unique<State>(device, std::move(options));
}

AntialiasingMaterial3D::~AntialiasingMaterial3D() = default;

const AntialiasingMaterial3D::Options& AntialiasingMaterial3D::getOptions() const noexcept {
    return state->options;
}

void AntialiasingMaterial3D::set(std::string_view name, std::span<const float> values) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, values);
}

void AntialiasingMaterial3D::set(std::string_view name, math::Color value) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, value);
}

void AntialiasingMaterial3D::setTexture(std::string_view name, graphics::Texture texture) {
    state->values.setTexture(state->options.shader, name, std::move(texture));
}

void AntialiasingMaterial3D::setValues(graphics::ShaderValues values) {
    values.check(state->options.shader);
    Parameters3D::checkMaterialValues(state->options.shader, values);
    state->values = std::move(values);
}

const graphics::ShaderValues& AntialiasingMaterial3D::getValues() const noexcept {
    return state->values;
}

// A view gives its antialiasing no normals, a jitter needs a history that gathers it, and a shader that reads the motion runs only on a device that draws the image of motion.
Antialiasing3D::Support AntialiasingMaterial3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    if (state->passes.declares(MaterialPasses3D::kNormalsSlot)) {
        return {.state = Support::State::Unsupported, .reason = std::format("The shader \"{}\" reads the normals of the view, which a view gives its post materials and not its antialiasing.", state->options.shader.getName())};
    }

    if (!state->options.jitter.empty() && !state->passes.declares(State::kHistorySlot)) {
        return {.state = Support::State::Unsupported, .reason = std::format("It moves the samples of the view in every frame, and its shader \"{}\" reads no history to gather them in, so the image of a still view would tremble.", state->options.shader.getName())};
    }

    if (getNeeds(tier, capabilities).motion && !capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "It reads the motion of the view or the depth that comes with it, and this device draws no image of the format of motion."};
    }

    return {};
}

// The view draws the depth of its surfaces with their motion.
Antialiasing3D::Needs AntialiasingMaterial3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    MaterialPasses3D& passes = state->passes;
    return {.motion = passes.declares(MaterialPasses3D::kMotionSlot) || passes.declares(MaterialPasses3D::kDepthSlot), .jitter = !state->options.jitter.empty()};
}

math::Vec2 AntialiasingMaterial3D::getJitter(std::uint64_t frame, float) const {
    const std::vector<math::Vec2>& jitter = state->options.jitter;
    return jitter.empty() ? math::Vec2{} : jitter[static_cast<std::size_t>(frame % jitter.size())];
}

std::vector<std::string> AntialiasingMaterial3D::getTileChanges(int reach) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The antialiasing material of the shader \"{}\" reads its image within the {} pixels around each tile, so a shader that reads farther shows the edges of the tiles.", state->options.shader.getName(), reach)};
}

// A shader without a history draws every frame into the output of the view. One with a history draws into the image that the next frame reads, and once a still view gathered every frame of its jitter and of the noise of its effects, the view shows that image until something changes.
Antialiasing3D::Result AntialiasingMaterial3D::render(const Frame& frame) {
    State& current = *state;
    const bool keeps = current.passes.declares(State::kHistorySlot);
    const bool adds = frame.additive.isValid();
    State::Slot& slot = current.prepareSlot(frame, keeps);
    const std::uint64_t parameters = current.passes.pack(current.values, frame.camera.parameters, frame.parameters);
    const bool changed = slot.values != current.values || slot.parameters != parameters;
    if (changed) {
        slot.values = current.values;
        slot.parameters = parameters;
    }

    const bool holds = frame.history && !slot.fresh;
    slot.still = holds && !changed && frame.stillFrames > 0 ? slot.still + 1 : 0;
    if (slot.still > current.getStillFrames()) {
        return {.light = slot.images[slot.index].get(), .additive = adds ? slot.added[slot.index].get() : gpu::Device::Image{}, .settling = false};
    }

    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const State::Block block{
        .jitter = {frame.jitter.x / width, frame.jitter.y / height, frame.previousJitter.x / width, frame.previousJitter.y / height},
        .frame = {holds ? 1.0F : 0.0F, static_cast<float>(slot.still), 0.0F, 0.0F},
    };
    const std::array<ScreenPass3D::Uniforms, 1> blocks{{{.slot = State::kBlockSlot, .bytes = std::as_bytes(std::span(&block, 1))}}};
    const MaterialPasses3D::Frame drawing{
        .composer = frame.composer,
        .view = frame.view,
        .width = frame.width,
        .height = frame.height,
        .format = frame.format,
        .eyes = frame.eyes,
        .farDepth = frame.farDepth,
        .exposure = frame.exposure,
        .pixelsPerPoint = frame.pixelsPerPoint,
        .compresses = frame.compresses,
        .tile = frame.tile,
        .images = {},
        .blocks = blocks,
    };
    current.draw(frame, drawing, slot, false);
    if (adds) {
        current.draw(frame, drawing, slot, true);
    }

    if (!keeps) {
        return {.light = frame.output, .additive = adds ? frame.additiveOutput : gpu::Device::Image{}, .settling = changed};
    }

    slot.index ^= 1U;
    slot.fresh = false;
    return {.light = slot.images[slot.index].get(), .additive = adds ? slot.added[slot.index].get() : gpu::Device::Image{}, .settling = true};
}

} // namespace haylen::graphics3d
