#include "haylen/3d/graphics/PostMaterial3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The values of the material, the bytes and blocks of the draw, which keep their storage from frame to frame, and the values that each slot of a view drew last, which tell an effect of the scene when its light changed.
struct PostMaterial3D::State {
    State(graphics::Device& graphics, Options settings) : device(graphics), options(std::move(settings)) {}

    graphics::Device& device;
    Options options;
    std::string program;
    graphics::ShaderValues values;
    std::vector<std::byte> bytes;
    std::vector<ScreenPass3D::Uniforms> uniforms;
    std::vector<graphics::ShaderValues> drawn;
};

PostMaterial3D::PostMaterial3D(graphics::Device& device, Options options) {
    checkShader(options.shader);
    std::string program = options.shader.getSourcePrograms().front();
    options.shader.prepare(device);
    state = std::make_unique<State>(device, std::move(options));
    state->program = std::move(program);
}

PostMaterial3D::~PostMaterial3D() = default;

void PostMaterial3D::checkShader(const graphics::Shader& shader) {
    if (!shader.isValid()) {
        throw std::invalid_argument("A post material needs a shader.");
    }

    if (shader.getSourcePrograms().size() != 1) {
        throw std::invalid_argument(std::format("The shader \"{}\" holds no single program, which a post material runs. Compile it with \"haylen app shaders\" from a source that includes \"haylen/post3d.glsl\" and declares one \"@program\".", shader.getName()));
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares the multisampled texture \"{}\", which no post material binds. Declare it as a \"texture2D\" to sample a texture of the material.", shader.getName(), texture.name));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the storage buffer \"{}\", which no post material binds.", shader.getName(), shader.getStorageBuffers().front()));
    }
}

const PostMaterial3D::Options& PostMaterial3D::getOptions() const noexcept {
    return state->options;
}

void PostMaterial3D::set(std::string_view name, std::span<const float> values) {
    state->values.set(state->options.shader, name, values);
}

void PostMaterial3D::set(std::string_view name, math::Color value) {
    state->values.set(state->options.shader, name, value);
}

void PostMaterial3D::setTexture(std::string_view name, graphics::Texture texture) {
    state->values.setTexture(state->options.shader, name, std::move(texture));
}

void PostMaterial3D::setValues(graphics::ShaderValues values) {
    values.check(state->options.shader);
    state->values = std::move(values);
}

const graphics::ShaderValues& PostMaterial3D::getValues() const noexcept {
    return state->values;
}

PostEffect3D::Support PostMaterial3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs PostMaterial3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage PostMaterial3D::getStage() const noexcept {
    return state->options.stage;
}

void PostMaterial3D::checkSettings(const PostSettings3D& settings) const {
    if (settings.empty()) {
        return;
    }

    const Settings& values = settings.get<Settings>();
    const graphics::Shader& shader = state->options.shader;
    if (values.shader != shader) {
        throw std::invalid_argument(std::format("The values that the camera gives the post material of the shader \"{}\" are for another shader.", shader.getName()));
    }

    values.values.check(shader);
}

std::vector<std::string> PostMaterial3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The post material of the shader \"{}\" reads its image within the {} pixels around each tile, so a shader that reads farther shows the edges of the tiles.", state->options.shader.getName(), reach)};
}

// The block of the library at slot 0 gives the size of the image, and the blocks of the shader that its program declares take the values of the material or of the camera. A texture that the values leave unset reads the white texture of its kind.
PostMaterial3D::Result PostMaterial3D::render(const Frame& frame) {
    State& current = *state;
    graphics::Shader& shader = current.options.shader;
    const graphics::ShaderValues& values = frame.settings.empty() ? current.values : frame.settings.get<Settings>().values;
    current.bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, current.bytes);

    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const std::array<float, 4> size{width, height, 1.0F / width, 1.0F / height};
    const graphics::Shader::Program& program = shader.getProgram(current.device, current.program);
    current.uniforms.clear();
    current.uniforms.push_back({.slot = 0, .bytes = std::as_bytes(std::span(size))});
    std::size_t offset = 0;
    for (const graphics::Shader::Block& block : shader.getBlocks()) {
        if (std::ranges::find(program.blocks, block.slot) != program.blocks.end()) {
            current.uniforms.push_back({.slot = block.slot, .bytes = std::span<const std::byte>(current.bytes).subspan(offset, block.size)});
        }

        offset += block.size;
    }

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
        const graphics::Texture texture = values.getTextureAt(shader, slot.slot);
        const graphics::Texture& bound = texture.isValid() ? texture : current.device.getWhiteTexture(slot.type);
        bindings.textures[static_cast<std::size_t>(slot.slot)] = bound.getResource()->getImage();
        bindings.samplers[static_cast<std::size_t>(slot.slot)] = current.device.getSampler(bound.getOptions());
    }

    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, shader, 0, current.program, frame.format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::drawUniforms(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, current.uniforms, "haylen-post-material3d-pass");
    if (frame.additive.isValid()) {
        bindings.textures[0] = frame.additive;
        const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::drawUniforms(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, current.uniforms, "haylen-post-material3d-added-pass");
    }

    // An effect of the scene that changes the light of a still view, such as after new values, lets the antialiasing gather its frames again.
    if (current.drawn.size() <= frame.view) {
        current.drawn.resize(frame.view + 1);
    }

    const bool changed = current.drawn[frame.view] != values;
    if (changed) {
        current.drawn[frame.view] = values;
    }

    return {.light = frame.output, .additive = frame.additive.isValid() ? frame.additiveOutput : gpu::Device::Image{}, .settling = changed && current.options.stage == Stage::Scene};
}

} // namespace haylen::graphics3d
