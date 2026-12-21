#include "haylen/3d/graphics/PostMaterial3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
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
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The values of the material, the program of each pass, the bytes and blocks of the draw, which keep their storage from frame to frame, the images of the passes before the last one for each slot of a view, the values that each slot drew last, which tell an effect of the scene when its light changed, and what the programs read of the view for the version of the shader that they were read from.
struct PostMaterial3D::State {
    // The program of a pass and the number that divides the size of the view into the size of its image.
    struct Program {
        std::string name;
        int scale = 1;
    };

    // The images that the passes before the last one draw into for one slot of a view, of the size of the view and the format of its light that they were made for.
    struct Images {
        std::vector<graphics::GpuObject<gpu::Device::Image>> images;
        std::vector<std::array<int, 2>> sizes;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
    };

    // The bindings of the library of `haylen/post3d.glsl`: the image that a pass reads, the image of the view, the depth, normals and motion of its G-buffer, and the first binding of the textures of a material.
    static constexpr int kImageSlot = 0;
    static constexpr int kLightSlot = 1;
    static constexpr int kDepthSlot = 2;
    static constexpr int kNormalsSlot = 3;
    static constexpr int kMotionSlot = 4;
    static constexpr int kFirstOwnTexture = 5;

    State(graphics::Device& graphics, Options settings) : device(graphics), options(std::move(settings)) {}

    [[nodiscard]] static bool declares(const graphics::Shader::Program& program, int slot) {
        return std::ranges::find(program.textures, slot) != program.textures.end();
    }

    [[nodiscard]] Images& prepareImages(std::size_t view, int width, int height, gpu::Device::PixelFormat format);
    [[nodiscard]] const Needs& readNeeds();

    graphics::Device& device;
    Options options;
    std::vector<Program> programs;
    graphics::ShaderValues values;
    std::vector<std::byte> bytes;
    std::array<float, 24> library{};
    std::vector<ScreenPass3D::Uniforms> uniforms;
    std::vector<Images> slots;
    std::vector<graphics::ShaderValues> drawn;
    std::optional<std::uint32_t> needsVersion;
    Needs needs;
};

// The passes before the last one draw into images of the format of the light, each of the size of the view divided by its scale, rounded up, which a slot keeps while the view keeps its size and format.
PostMaterial3D::State::Images& PostMaterial3D::State::prepareImages(std::size_t view, int width, int height, gpu::Device::PixelFormat format) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Images& images = slots[view];
    if (images.width == width && images.height == height && images.format == format) {
        return images;
    }

    images.images.clear();
    images.sizes.clear();
    for (std::size_t index = 0; index + 1 < programs.size(); ++index) {
        const int scale = programs[index].scale;
        const int passWidth = (width + scale - 1) / scale;
        const int passHeight = (height + scale - 1) / scale;
        images.images.push_back(device.own(device.getGpu().makeImage({.width = passWidth, .height = passHeight, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-post-material3d"})));
        images.sizes.push_back({passWidth, passHeight});
    }

    images.width = width;
    images.height = height;
    images.format = format;
    return images;
}

// What the material reads of the view follows the textures of the library that the programs of its passes declare, read again whenever the shader takes new contents.
const PostEffect3D::Needs& PostMaterial3D::State::readNeeds() {
    const graphics::Shader& shader = options.shader;
    if (needsVersion == shader.getVersion()) {
        return needs;
    }

    needs = {};
    for (const Program& pass : programs) {
        const graphics::Shader::Program& program = shader.getProgram(device, pass.name);
        needs.depth = needs.depth || declares(program, kDepthSlot);
        needs.normals = needs.normals || declares(program, kNormalsSlot);
        needs.motion = needs.motion || declares(program, kMotionSlot);
    }

    needsVersion = shader.getVersion();
    return needs;
}

PostMaterial3D::PostMaterial3D(graphics::Device& device, Options options) {
    checkShader(options.shader);
    const std::string source = options.shader.getSourcePrograms().front();
    std::vector<State::Program> programs;
    if (options.passes.empty()) {
        programs.push_back({.name = source});
    }

    for (std::size_t index = 0; index < options.passes.size(); ++index) {
        const Pass& pass = options.passes[index];
        checkPass(pass, index + 1 == options.passes.size());
        const std::vector<std::string_view> features(pass.features.begin(), pass.features.end());
        std::optional<std::string> variant = options.shader.findVariant(source, features);
        if (!variant) {
            std::string named;
            for (const std::string& feature : pass.features) {
                named += std::format("{}\"{}\"", named.empty() ? "" : ", ", feature);
            }

            throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of its program \"{}\" with the features {}, which pass {} of the post material draws. Declare the features with \"@feature\" and the variant with \"@variants\" in its source.", options.shader.getName(), source, named.empty() ? "none" : named, index + 1));
        }

        programs.push_back({.name = std::move(*variant), .scale = pass.scale});
    }

    options.shader.prepare(device);
    state = std::make_unique<State>(device, std::move(options));
    state->programs = std::move(programs);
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

        if (texture.slot < State::kFirstOwnTexture) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares its texture \"{}\" at binding {}, which the library of post materials keeps for the images of the view. Declare the textures of the material from binding {}.", shader.getName(), texture.name, texture.slot, State::kFirstOwnTexture));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the storage buffer \"{}\", which no post material binds.", shader.getName(), shader.getStorageBuffers().front()));
    }
}

void PostMaterial3D::checkPass(const Pass& pass, bool last) {
    if (pass.scale < 1 || pass.scale > kMaxScale) {
        throw std::invalid_argument(std::format("The scale of a pass of a post material divides the size of the view and must be a whole number from 1 to {}.", kMaxScale));
    }

    if (last && pass.scale != 1) {
        throw std::invalid_argument("The last pass of a post material draws the image of the view, so its scale must be 1.");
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

// A material that reads the motion of the view runs only on a device that draws the image of motion.
PostEffect3D::Support PostMaterial3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    if (getNeeds(tier, capabilities).motion && !capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "It reads the motion of the view, and this device draws no image of the format of motion."};
    }

    return {};
}

PostEffect3D::Needs PostMaterial3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return state->readNeeds();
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

// Each pass draws its program over its image: the block of the library at slot 0 gives the size of that image and the numbers of the view, and the blocks of the shader that the program declares take the values of the material or of the camera. A texture that the values leave unset reads the white texture of its kind.
void PostMaterial3D::drawPasses(const Frame& frame, const graphics::ShaderValues& values, gpu::Device::Image source, gpu::Device::Image target, std::string_view label) {
    State& current = *state;
    graphics::Shader& shader = current.options.shader;
    const std::size_t count = current.programs.size();
    State::Images* images = count > 1 ? &current.prepareImages(frame.view, frame.width, frame.height, frame.format) : nullptr;
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});

    // The rows of the view and of its depth stay the same in every pass, which only changes the size of its image.
    const ViewEffect3D::Reconstruction& view = frame.reconstruction;
    std::ranges::copy(view.size, current.library.begin() + 4);
    std::ranges::copy(view.projection, current.library.begin() + 8);
    std::ranges::copy(view.offsets, current.library.begin() + 12);
    std::ranges::copy(view.depth, current.library.begin() + 16);
    current.library[20] = frame.farDepth;
    current.library[21] = frame.exposure;

    gpu::Device::Image read = source;
    for (std::size_t index = 0; index < count; ++index) {
        const bool last = index + 1 == count;
        const int width = last ? frame.width : images->sizes[index][0];
        const int height = last ? frame.height : images->sizes[index][1];
        const gpu::Device::Image output = last ? target : images->images[index].get();
        const std::string& name = current.programs[index].name;
        const graphics::Shader::Program& program = shader.getProgram(current.device, name);

        current.library[0] = static_cast<float>(width);
        current.library[1] = static_cast<float>(height);
        current.library[2] = 1.0F / static_cast<float>(width);
        current.library[3] = 1.0F / static_cast<float>(height);
        current.uniforms.clear();
        current.uniforms.push_back({.slot = 0, .bytes = std::as_bytes(std::span(current.library))});
        std::size_t offset = 0;
        for (const graphics::Shader::Block& block : shader.getBlocks()) {
            if (std::ranges::find(program.blocks, block.slot) != program.blocks.end()) {
                current.uniforms.push_back({.slot = block.slot, .bytes = std::span<const std::byte>(current.bytes).subspan(offset, block.size)});
            }

            offset += block.size;
        }

        // The library binds only the images of the view that the program declares, so a pass that reads no G-buffer binds none of it.
        gpu::Device::Bindings bindings;
        bindings.textures[State::kImageSlot] = read;
        bindings.samplers[State::kImageSlot] = linear;
        const std::array<std::pair<int, gpu::Device::Image>, 4> viewImages{{{State::kLightSlot, source}, {State::kDepthSlot, frame.depth}, {State::kNormalsSlot, frame.normals}, {State::kMotionSlot, frame.motion}}};
        for (const auto& [slot, image] : viewImages) {
            if (State::declares(program, slot)) {
                bindings.textures[static_cast<std::size_t>(slot)] = image;
                bindings.samplers[static_cast<std::size_t>(slot)] = slot == State::kLightSlot ? linear : nearest;
            }
        }

        for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
            const graphics::Texture texture = values.getTextureAt(shader, slot.slot);
            const graphics::Texture& bound = texture.isValid() ? texture : current.device.getWhiteTexture(slot.type);
            bindings.textures[static_cast<std::size_t>(slot.slot)] = bound.getResource()->getImage();
            bindings.samplers[static_cast<std::size_t>(slot.slot)] = current.device.getSampler(bound.getOptions());
        }

        const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, shader, index, name, frame.format, gpu::Device::ColorMask::All);
        const gpu::Device::ColorAttachment color{.image = output, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::drawUniforms(current.device, frame.composer, color, width, height, pipeline, bindings, current.uniforms, label);
        read = output;
    }
}

PostMaterial3D::Result PostMaterial3D::render(const Frame& frame) {
    State& current = *state;
    graphics::Shader& shader = current.options.shader;
    const graphics::ShaderValues& values = frame.settings.empty() ? current.values : frame.settings.get<Settings>().values;
    current.bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, current.bytes);

    drawPasses(frame, values, frame.light, frame.output, "haylen-post-material3d-pass");
    if (frame.additive.isValid()) {
        drawPasses(frame, values, frame.additive, frame.additiveOutput, "haylen-post-material3d-added-pass");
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
