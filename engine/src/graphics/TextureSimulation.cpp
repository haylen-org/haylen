#include "haylen/graphics/TextureSimulation.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <exception>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/DeviceState.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/ShaderPipeline.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

// The texture that shows a state and the image that its next step draws into, which trade places once the step is recorded.
struct TextureSimulation::Slot {
    Texture texture;
    GpuObject<gpu::Device::Image> next;
};

// A program that steps states, with the version of the shader that it was checked for.
struct TextureSimulation::Program {
    std::string name;
    std::optional<std::uint32_t> version;
};

// Steps, or a copy when it has a source, with the program that each state takes, which is empty for a state that keeps what it holds, the values of the shader as the app set them for it, and the frame that asked.
struct TextureSimulation::Call {
    std::array<std::string_view, kMaxStates> programs{};
    int count = 0;
    ShaderValues values{};
    Texture source{};
    std::size_t state = 0;
    std::uint64_t frame = 0;
};

// What the handles of one simulation share: its options, the textures of its states in their order, the values of its shader with those textures among them, for the version of the shader that they were bound for, the programs that it ran, whose names stay in place for the passes that they label and the calls that wait, their pipelines for each format, the calls that wait with the count of its frames, and the storage of a step, which the next one reuses.
struct TextureSimulation::Data {
    // The block of the vertex stage of `haylen/screen.glsl`, whose turn stays the identity, since only the images of a swapchain turn.
    static constexpr std::string_view kTurnBlock = "haylen_screen_vs_params";
    static constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};

    Options options;
    std::vector<Slot> slots;
    ShaderValues values;
    std::optional<std::uint32_t> version;
    std::deque<Program> programs;
    std::deque<ShaderPipeline> pipelines;
    std::deque<Call> held;
    std::uint64_t frame = 0;
    std::vector<std::byte> bytes;
    std::vector<FrameComposer::ImagePass::Block> blocks;
    std::vector<Texture> textures;
};

std::optional<std::string> TextureSimulation::getRefusal(Device& device, std::span<const State> states) {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    for (const State& state : states) {
        const gpu::Device::FormatSupport& support = capabilities.getFormat(state.format);
        if (support.render && support.sample) {
            continue;
        }

        const gpu::Api api = device.getGpu().getApi();
        const bool needsExtension = api == gpu::Api::WebGl2 || api == gpu::Api::OpenGlEs;
        const std::string_view reason = needsExtension ? ", since its driver lacks the extension \"EXT_color_buffer_float\"" : "";
        return std::format("The graphics API \"{}\" of this device draws into no texture of the format \"{}\", which the state \"{}\" of the simulation takes{}. Keep the state in a format whose \"render\" and \"sample\" are true in \"graphics.formatSupport()\", or run without the simulation.", device.getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(state.format), state.name, reason);
    }

    return std::nullopt;
}

TextureSimulation::TextureSimulation(FrameComposer& composer, Options options) : data(std::make_shared<Data>()) {
    Device& device = composer.getDevice();
    if (!options.shader.isValid()) {
        throw std::invalid_argument("A simulation needs a shader.");
    }

    if (options.states.empty() || options.states.size() > kMaxStates) {
        throw std::invalid_argument(std::format("A simulation has from 1 to {} states, not {}.", kMaxStates, options.states.size()));
    }

    Device::validateSize(options.width, options.height, device.getMaxTextureSize());
    if (const std::optional<std::string> refusal = getRefusal(device, options.states)) {
        throw std::runtime_error(*refusal);
    }

    data->options = std::move(options);
    for (std::size_t index = 0; index < data->options.states.size(); ++index) {
        State& state = data->options.states[index];
        if (gpu::ImageInfo::isDepth(state.format)) {
            throw std::invalid_argument(std::format("The state \"{}\" of a simulation takes a format of colors, not \"{}\".", state.name, core::EnumNames<gpu::Device::PixelFormat>::name(state.format)));
        }

        const std::span<const State> before = std::span<const State>(data->options.states).first(index);
        if (state.name.empty() || std::ranges::find(before, state.name, &State::name) != before.end()) {
            throw std::invalid_argument(std::format("Each state of a simulation has a name of its own, which \"{}\" is not.", state.name));
        }

        if (state.program.empty()) {
            state.program = state.name;
        }

        state.sampling.filter = state.sampling.filter.value_or(Texture::Filter::Nearest);
        state.sampling.mipmaps = false;
        device.validateSampling(state.format, state.sampling);
        static_cast<void>(prepareProgram(device, state.program));
    }

    const int width = data->options.width;
    const int height = data->options.height;
    data->slots.reserve(data->options.states.size());
    for (const State& state : data->options.states) {
        device.state->samplers.check(state.sampling);
        Slot& slot = data->slots.emplace_back();
        slot.texture = device.state->createTargetTexture({.width = width, .height = height, .format = state.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-render-target"}, state.sampling);
        slot.next = device.makeImage({.width = width, .height = height, .format = state.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-simulation"});

        TextureResource& shown = *slot.texture.getResource();
        shown.simulated = true;
        shown.tracked.setBytes(shown.getBytes() * 2);
        for (const gpu::Device::Image image : {shown.getImage(), slot.next.get()}) {
            device.state->imageClears.add(data, image, "haylen-simulation-clear");
        }
    }

    bindStates();
    std::array<std::string_view, kMaxStates> programs{};
    std::ranges::transform(data->options.states, programs.begin(), &State::program);
    if (!compile(device, programs)) {
        composer.followSimulation(*this);
    }
}

const TextureSimulation::Options& TextureSimulation::getOptions() const noexcept {
    return data->options;
}

const ShaderValues& TextureSimulation::getValues() const noexcept {
    return data->values;
}

std::size_t TextureSimulation::findState(std::string_view state) const {
    const auto found = std::ranges::find(data->options.states, state, &State::name);
    if (found == data->options.states.end()) {
        throw std::invalid_argument(std::format("The simulation has no state \"{}\".", state));
    }

    return static_cast<std::size_t>(found - data->options.states.begin());
}

const Texture& TextureSimulation::getTexture(std::string_view state) const {
    return data->slots[findState(state)].texture;
}

void TextureSimulation::set(std::string_view name, std::span<const float> values) {
    static_cast<void>(data->values.set(data->options.shader, name, values));
}

void TextureSimulation::setTexture(std::string_view name, Texture texture) {
    checkFree(name);
    static_cast<void>(data->values.setTexture(data->options.shader, name, std::move(texture)));
}

void TextureSimulation::setValues(ShaderValues values) {
    const Shader& shader = data->options.shader;
    values.check(shader);
    for (const State& state : data->options.states) {
        if (shader.findTexture(state.name) != nullptr && values.getTexture(shader, state.name).isValid()) {
            checkFree(state.name);
        }
    }

    data->values = std::move(values);
    data->version.reset();
    bindStates();
}

void TextureSimulation::checkFree(std::string_view texture) const {
    if (std::ranges::find(data->options.states, texture, &State::name) != data->options.states.end()) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" reads the state of that name. Fill the state from a texture with \"write\".", texture, data->options.shader.getName()));
    }
}

// A shader that takes new contents may read a state that it left alone before.
void TextureSimulation::bindStates() const {
    const Shader& shader = data->options.shader;
    if (data->version == shader.getVersion()) {
        return;
    }

    for (std::size_t index = 0; index < data->slots.size(); ++index) {
        const std::string& name = data->options.states[index].name;
        if (shader.findTexture(name) != nullptr) {
            static_cast<void>(data->values.setTexture(shader, name, data->slots[index].texture));
        }
    }

    data->version = shader.getVersion();
}

const TextureSimulation::Program& TextureSimulation::prepareProgram(Device& device, std::string_view name) const {
    auto found = std::ranges::find(data->programs, name, &Program::name);
    if (found == data->programs.end()) {
        checkProgram(device, name);
        data->programs.push_back({.name = std::string(name), .version = data->options.shader.getVersion()});
        return data->programs.back();
    }

    if (found->version != data->options.shader.getVersion()) {
        checkProgram(device, name);
        found->version = data->options.shader.getVersion();
    }

    return *found;
}

// A program of a simulation covers its image with the triangle of `haylen/screen.glsl` and reads uniforms and flat textures alone, which every device has.
void TextureSimulation::checkProgram(Device& device, std::string_view name) const {
    const Shader& shader = data->options.shader;
    if (!shader.hasProgram(name)) {
        throw std::invalid_argument(std::format("The shader \"{}\" holds no program \"{}\", which steps a state of the simulation. Declare it with \"@program {} screen_vs <fragment stage>\".", shader.getName(), name, name));
    }

    const ShaderResource::LayoutInfo& layout = shader.getResource()->getLayout(name, device.getGpu());
    if (layout.compute || !layout.attributes.empty() || !layout.storageBuffers.empty() || layout.outputs != 1) {
        throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" steps no state of a simulation. Pair the vertex stage \"screen_vs\" of \"haylen/screen.glsl\" with a fragment stage that writes one color and reads uniforms and textures alone.", name, shader.getName()));
    }

    for (const ShaderResource::Block& block : layout.blocks) {
        if (ShaderResource::isEngineBlock(block.name) && block.name != Data::kTurnBlock) {
            throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" reads the values \"{}\" of a renderer, which a simulation has not.", name, shader.getName(), block.name));
        }
    }

    for (const ShaderResource::TextureInfo& texture : layout.textures) {
        if (ShaderResource::isEngineTexture(texture.name) || texture.multisampled) {
            throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" reads the texture \"{}\", which only a renderer binds. Give the texture another name and one sample.", name, shader.getName(), texture.name));
        }
    }

    if (std::ranges::find(layout.samplers, gpu::Device::SamplerType::Comparison, &ShaderResource::SamplerInfo::type) != layout.samplers.end()) {
        throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" compares depths, which only a renderer does. Read the texture with a plain sampler.", name, shader.getName()));
    }
}

ShaderPipeline& TextureSimulation::getPipeline(const std::string& program, gpu::Device::PixelFormat format) const {
    // clang-format off
    const auto found = std::ranges::find_if(data->pipelines, [&](const ShaderPipeline& pipeline) {
        return pipeline.getFormat() == format && pipeline.getProgram() == program;
    });
    // clang-format on
    return found != data->pipelines.end() ? *found : data->pipelines.emplace_back(data->options.shader, program, "simulation/", gpu::Device::ColorTarget{.format = format});
}

bool TextureSimulation::compile(Device& device, std::span<const std::string_view, kMaxStates> programs) const {
    for (std::size_t index = 0; index < data->options.states.size(); ++index) {
        if (!programs[index].empty()) {
            static_cast<void>(getPipeline(prepareProgram(device, programs[index]).name, data->options.states[index].format));
        }
    }

    return compileAll(device);
}

// Every program is asked, so all of them compile side by side.
bool TextureSimulation::compileAll(Device& device) const {
    try {
        bool ready = true;
        for (ShaderPipeline& pipeline : data->pipelines) {
            ready = pipeline.advance(device) && ready;
        }

        return ready;
    } catch (...) {
        data->held.clear();
        throw;
    }
}

bool TextureSimulation::isReady(FrameComposer& composer) const {
    if (compileAll(composer.getDevice()) && data->held.empty()) {
        return true;
    }

    composer.followSimulation(*this);
    return false;
}

TextureSimulation::Progress TextureSimulation::advance(FrameComposer& composer) const {
    std::deque<Call>& held = data->held;
    const bool holding = !held.empty();
    bool compiled = false;
    try {
        compiled = compileAll(composer.getDevice());
    } catch (const std::exception&) {
        // Without a call that waits, the app heard the failure or hears it in its next step.
        if (holding) {
            throw;
        }

        return Progress::Ready;
    }

    for (int caughtUp = 0; compiled && !held.empty() && caughtUp < kCaughtUpFrames; ++caughtUp) {
        const std::uint64_t frame = held.front().frame;
        while (!held.empty() && held.front().frame == frame) {
            const Call call = std::move(held.front());
            held.pop_front();
            if (call.source.isValid()) {
                copy(composer, call.state, call.source);
            } else {
                run(composer, call.programs, call.count, call.values);
            }
        }
    }

    ++data->frame;
    if (!held.empty()) {
        return Progress::Holding;
    }

    return compiled ? Progress::Ready : Progress::Compiling;
}

void TextureSimulation::hold(FrameComposer& composer, Call call) const {
    call.frame = data->frame;
    composer.getDevice().state->work.addPass();
    data->held.push_back(std::move(call));
    composer.followSimulation(*this);
}

void TextureSimulation::step(FrameComposer& composer, int count, std::span<const Update> updates) {
    if (count < 1 || count > kMaxSteps) {
        throw std::invalid_argument(std::format("A simulation takes from 1 to {} steps in one call, not {}.", kMaxSteps, count));
    }

    // The program of each state that the steps update, checked before the first pass, and an empty name for a state that keeps what it holds.
    std::array<std::string_view, kMaxStates> programs{};
    const std::vector<State>& states = data->options.states;
    for (std::size_t index = 0; updates.empty() && index < states.size(); ++index) {
        programs[index] = states[index].program;
    }

    for (const Update& update : updates) {
        const std::size_t index = findState(update.state);
        if (!programs[index].empty()) {
            throw std::invalid_argument(std::format("A step updates the state \"{}\" once. Take another step to update it again.", update.state));
        }

        programs[index] = update.program.empty() ? std::string_view(states[index].program) : update.program;
    }

    Device& device = composer.getDevice();
    for (std::string_view& program : programs) {
        if (!program.empty()) {
            program = prepareProgram(device, program).name;
        }
    }

    const QueuedWork::Batch batch(device.state->work);
    bindStates();
    if (compile(device, programs) && data->held.empty()) {
        run(composer, programs, count, data->values);
        return;
    }

    hold(composer, {.programs = programs, .count = count, .values = data->values});
}

void TextureSimulation::run(FrameComposer& composer, std::span<const std::string_view, kMaxStates> programs, int count, const ShaderValues& values) const {
    const std::vector<State>& states = data->options.states;
    data->bytes.resize(ShaderValues::getPackedSize(data->options.shader));
    values.pack(data->options.shader, data->bytes);
    for (int repeat = 0; repeat < count; ++repeat) {
        for (std::size_t index = 0; index < states.size(); ++index) {
            if (!programs[index].empty()) {
                draw(composer, data->slots[index], states[index].format, prepareProgram(composer.getDevice(), programs[index]), values);
            }
        }

        // The states trade their images once every program of the step took what it reads.
        for (std::size_t index = 0; index < states.size(); ++index) {
            if (!programs[index].empty()) {
                show(data->slots[index]);
            }
        }
    }
}

// A texture that nothing set reads the white texture of its kind, as it does in a material. A program may keep a sampler that it declares and samples nothing with, which still needs one.
void TextureSimulation::draw(FrameComposer& composer, const Slot& slot, gpu::Device::PixelFormat format, const Program& program, const ShaderValues& values) const {
    Device& device = composer.getDevice();
    const Shader& shader = data->options.shader;
    const ShaderResource::LayoutInfo& layout = shader.getResource()->getLayout(program.name, device.getGpu());
    data->blocks.clear();
    for (const ShaderResource::Block& block : layout.blocks) {
        if (block.name == Data::kTurnBlock) {
            data->blocks.push_back({.slot = block.slot, .bytes = std::as_bytes(std::span(Data::kTurn))});
            continue;
        }

        std::size_t offset = 0;
        for (const Shader::Block& own : shader.getBlocks()) {
            if (own.name == block.name) {
                data->blocks.push_back({.slot = own.slot, .bytes = std::span<const std::byte>(data->bytes).subspan(offset, own.size)});
                break;
            }

            offset += own.size;
        }
    }

    FrameComposer::ImagePass pass{.image = slot.next.get(), .width = data->options.width, .height = data->options.height, .pipeline = getPipeline(program.name, format).get(device), .label = program.name, .owner = data};
    for (const ShaderResource::SamplerInfo& sampler : layout.samplers) {
        pass.bindings.samplers[static_cast<std::size_t>(sampler.slot)] = device.getSampler({.filter = Texture::Filter::Nearest});
    }

    for (const ShaderResource::TextureInfo& texture : layout.textures) {
        const Texture set = values.getTexture(shader, texture.name);
        const Texture& bound = set.isValid() ? set : device.getWhiteTexture(texture.type);
        device.requestLevels(bound);
        data->textures.push_back(bound);
        pass.bindings.textures[static_cast<std::size_t>(texture.slot)] = bound.getResource()->getImage();
        for (const ShaderResource::Pair& pair : layout.pairs) {
            if (pair.texture == texture.slot) {
                pass.bindings.samplers[static_cast<std::size_t>(pair.sampler)] = bound.getResource()->getSampler();
            }
        }
    }

    composer.addImagePass(std::move(pass), data->blocks, data->textures);
    data->textures.clear();
}

void TextureSimulation::show(Slot& slot) {
    TextureResource& shown = *slot.texture.getResource();
    std::swap(shown.image, slot.next);
    shown.emptied = false;
    ++shown.revision;
}

void TextureSimulation::write(FrameComposer& composer, std::string_view state, const Texture& texture) {
    const std::size_t index = findState(state);
    const bool fits = texture.isValid() && texture.getType() == gpu::Device::TextureType::Flat && !gpu::ImageInfo::isDepth(texture.getFormat());
    if (!fits || texture.getWidth() != data->options.width || texture.getHeight() != data->options.height) {
        throw std::invalid_argument(std::format("The state \"{}\" of the simulation takes a flat texture of colors of {} by {} pixels.", state, data->options.width, data->options.height));
    }

    const QueuedWork::Batch batch(composer.getDevice().state->work);
    if (data->held.empty()) {
        copy(composer, index, texture);
        return;
    }

    hold(composer, {.source = texture, .state = index});
}

void TextureSimulation::copy(FrameComposer& composer, std::size_t state, const Texture& texture) const {
    Slot& slot = data->slots[state];
    composer.getDevice().state->textureReads.copy(composer, texture, slot.next.get(), data->options.states[state].format, data);
    show(slot);
}

} // namespace haylen::graphics
