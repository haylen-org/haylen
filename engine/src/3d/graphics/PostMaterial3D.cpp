#include "haylen/3d/graphics/PostMaterial3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The values of the material, the program of each pass, the bytes and blocks of the draw, which keep their storage from frame to frame, the images of the passes before the last one for each slot of a view, the values that each slot drew last, which tell an effect of the scene when its light changed, and what the programs read of the view for the version of the shader that they were read from.
struct PostMaterial3D::State {
    // The program of a pass, its variant with `stereo` for a view of two eyes, which a source that names its variants may leave out, and the number that divides the size of the view into the size of its image.
    struct Program {
        std::string name;
        std::optional<std::string> stereo;
        int scale = 1;
    };

    // The images that the passes before the last one draw into for one slot of a view, of the size of the view, the format of its light and the count of its eyes that they were made for.
    struct Images {
        std::vector<graphics::GpuObject<gpu::Device::Image>> images;
        std::vector<std::array<int, 2>> sizes;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        int views = 1;
    };

    // The values that a slot of a view drew last, with the digest of the parameters of the scene and of the camera that its shader reads.
    struct Drawn {
        graphics::ShaderValues values;
        std::uint64_t parameters = 0;
    };

    // The bindings of the library of `haylen/3d/post3d.glsl`: the image that a pass reads, the image of the view, the depth, normals and motion of its G-buffer, and the first binding of the textures of a material.
    static constexpr int kImageSlot = 0;
    static constexpr int kLightSlot = 1;
    static constexpr int kDepthSlot = 2;
    static constexpr int kNormalsSlot = 3;
    static constexpr int kMotionSlot = 4;
    static constexpr int kFirstOwnTexture = 5;

    // The floats of the block of the library: the size of the image, the four rows of the view, the row of its depth and exposure and the row of its place in the whole image, with the four rows of the view once for each eye in the variant with `stereo`.
    static constexpr std::size_t kLibraryFloats = 28;
    static constexpr std::size_t kStereoLibraryFloats = 44;

    State(graphics::Device& graphics, Options settings) : device(graphics), options(std::move(settings)) {}

    [[nodiscard]] static bool declares(const graphics::Shader::Program& program, int slot) {
        return std::ranges::find(program.textures, slot) != program.textures.end();
    }

    [[nodiscard]] Images& prepareImages(std::size_t view, int width, int height, gpu::Device::PixelFormat format, int views);
    [[nodiscard]] const std::string& getProgramName(std::size_t index, int views) const;
    [[nodiscard]] std::span<const float> writeLibrary(const Frame& frame, int views);
    [[nodiscard]] const Needs& readNeeds();
    [[nodiscard]] std::uint64_t packParameters(const Frame& frame);

    graphics::Device& device;
    Options options;
    std::vector<Program> programs;
    graphics::ShaderValues values;
    std::vector<std::byte> bytes;
    std::array<float, kStereoLibraryFloats> library{};
    std::vector<ScreenPass3D::Uniforms> uniforms;
    std::vector<Images> slots;
    std::vector<Drawn> drawn;
    std::optional<std::uint32_t> needsVersion;
    Needs needs;
};

// The passes before the last one draw into images of the format of the light, each of the size of the view divided by its scale, rounded up, and an array of a layer for each eye in a view of two eyes, which a slot keeps while the view keeps its size, format and eyes.
PostMaterial3D::State::Images& PostMaterial3D::State::prepareImages(std::size_t view, int width, int height, gpu::Device::PixelFormat format, int views) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Images& images = slots[view];
    if (images.width == width && images.height == height && images.format == format && images.views == views) {
        return images;
    }

    images.images.clear();
    images.sizes.clear();
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (std::size_t index = 0; index + 1 < programs.size(); ++index) {
        const int scale = programs[index].scale;
        const int passWidth = (width + scale - 1) / scale;
        const int passHeight = (height + scale - 1) / scale;
        images.images.push_back(device.own(device.getGpu().makeImage({.type = type, .width = passWidth, .height = passHeight, .layers = views, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-post-material3d"})));
        images.sizes.push_back({passWidth, passHeight});
    }

    images.width = width;
    images.height = height;
    images.format = format;
    images.views = views;
    return images;
}

// A view of two eyes draws the variant with `stereo` of each pass, which a source that declares the variants of its program by name holds only when it keeps the group of the feature in them.
const std::string& PostMaterial3D::State::getProgramName(std::size_t index, int views) const {
    const Program& pass = programs[index];
    if (views == 1) {
        return pass.name;
    }

    if (!pass.stereo) {
        throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of its program \"{}\" with the feature \"stereo\", which pass {} of the post material draws for a view of two eyes. Keep the group \"[stereo]\" in the \"@variants\" of its program.", options.shader.getName(), options.shader.getSourcePrograms().front(), index + 1));
    }

    return *pass.stereo;
}

// The rows of the view and of its depth stay the same in every pass, which only changes the size of its image, and a view of two eyes writes each row of the view for the first eye and then for the second. The tile counts the pixels that the view draws, which the effects of the display see at the size of its area.
std::span<const float> PostMaterial3D::State::writeLibrary(const Frame& frame, int views) {
    const std::size_t eyes = static_cast<std::size_t>(views);
    for (std::size_t eye = 0; eye < eyes; ++eye) {
        const ViewEffect3D::Reconstruction& view = frame.eyes[eye].reconstruction;
        const std::size_t row = 4 + eye * 4;
        std::ranges::copy(view.size, library.begin() + static_cast<std::ptrdiff_t>(row));
        std::ranges::copy(view.projection, library.begin() + static_cast<std::ptrdiff_t>(row + eyes * 4));
        std::ranges::copy(view.offsets, library.begin() + static_cast<std::ptrdiff_t>(row + eyes * 8));
        std::ranges::copy(view.depth, library.begin() + static_cast<std::ptrdiff_t>(row + eyes * 12));
    }

    const std::size_t info = 4 + eyes * 16;
    library[info] = frame.farDepth;
    library[info + 1] = frame.exposure;
    library[info + 2] = frame.pixelsPerPoint;
    library[info + 3] = frame.compresses ? 1.0F : 0.0F;

    const std::array<float, 4>& reconstructed = frame.eyes.front().reconstruction.size;
    const float across = static_cast<float>(frame.width) / reconstructed[0];
    const float down = static_cast<float>(frame.height) / reconstructed[1];
    library[info + 4] = std::round(static_cast<float>(frame.tile.x) * across);
    library[info + 5] = std::round(static_cast<float>(frame.tile.y) * down);
    library[info + 6] = std::round(static_cast<float>(frame.tile.width) * across);
    library[info + 7] = std::round(static_cast<float>(frame.tile.height) * down);
    return std::span<const float>(library).first(views > 1 ? kStereoLibraryFloats : kLibraryFloats);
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

// The blocks that read the parameters of the scene or of the camera take them in place of the values of the material, and the digest of their bytes tells whether they changed.
std::uint64_t PostMaterial3D::State::packParameters(const Frame& frame) {
    const graphics::Shader& shader = options.shader;
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    core::Fnv1a<std::uint64_t> digest;
    std::size_t offset = 0;
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const std::span<std::byte> block = std::span<std::byte>(bytes).subspan(offset, blocks[index].size);
        offset += blocks[index].size;
        const std::optional<Parameters3D::Place> place = Parameters3D::findPlace(blocks[index]);
        if (!place) {
            continue;
        }

        const Parameters3D& parameters = place->ofView ? frame.camera.parameters : frame.parameters;
        parameters.pack(shader, index, block);
        for (const std::byte byte : block) {
            digest.mix(std::to_integer<std::uint64_t>(byte));
        }
    }

    return digest.getValue();
}

PostMaterial3D::PostMaterial3D(graphics::Device& device, Options options) {
    checkShader(options.shader);
    const std::string source = options.shader.getSourcePrograms().front();
    std::vector<State::Program> programs;
    if (options.passes.empty()) {
        const std::array<std::string_view, 1> stereo{"stereo"};
        programs.push_back({.name = source, .stereo = options.shader.findVariant(source, stereo)});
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

        std::vector<std::string_view> stereo = features;
        stereo.emplace_back("stereo");
        programs.push_back({.name = std::move(*variant), .stereo = options.shader.findVariant(source, stereo), .scale = pass.scale});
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
        throw std::invalid_argument(std::format("The shader \"{}\" holds no single program, which a post material runs. Compile it from a source that includes \"haylen/3d/post3d.glsl\" and declares one \"@program\".", shader.getName()));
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
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, values);
}

void PostMaterial3D::set(std::string_view name, math::Color value) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, value);
}

void PostMaterial3D::setTexture(std::string_view name, graphics::Texture texture) {
    state->values.setTexture(state->options.shader, name, std::move(texture));
}

void PostMaterial3D::setValues(graphics::ShaderValues values) {
    values.check(state->options.shader);
    Parameters3D::checkMaterialValues(state->options.shader, values);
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
    Parameters3D::checkMaterialValues(shader, values.values);
}

std::vector<std::string> PostMaterial3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The post material of the shader \"{}\" reads its image within the {} pixels around each tile, so a shader that reads farther shows the edges of the tiles.", state->options.shader.getName(), reach)};
}

// Each pass draws its program over its image: the block of the library at slot 0 gives the size of that image and the numbers of the view, and the blocks of the shader that the program declares take the values of the material or of the camera. A texture that the values leave unset reads the white texture of its kind. A view of two eyes draws both eyes in each pass, a pass of two views into images of two layers.
void PostMaterial3D::drawPasses(const Frame& frame, const graphics::ShaderValues& values, gpu::Device::Image source, gpu::Device::Image target, std::string_view label) {
    State& current = *state;
    graphics::Shader& shader = current.options.shader;
    const std::size_t count = current.programs.size();
    const int views = static_cast<int>(frame.eyes.size());
    State::Images* images = count > 1 ? &current.prepareImages(frame.view, frame.width, frame.height, frame.format, views) : nullptr;
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});

    const std::span<const float> library = current.writeLibrary(frame, views);

    gpu::Device::Image read = source;
    for (std::size_t index = 0; index < count; ++index) {
        const bool last = index + 1 == count;
        const int width = last ? frame.width : images->sizes[index][0];
        const int height = last ? frame.height : images->sizes[index][1];
        const gpu::Device::Image output = last ? target : images->images[index].get();
        const std::string& name = current.getProgramName(index, views);
        const graphics::Shader::Program& program = shader.getProgram(current.device, name);

        current.library[0] = static_cast<float>(width);
        current.library[1] = static_cast<float>(height);
        current.library[2] = 1.0F / static_cast<float>(width);
        current.library[3] = 1.0F / static_cast<float>(height);
        current.uniforms.clear();
        current.uniforms.push_back({.slot = 0, .bytes = std::as_bytes(library)});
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

        const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, shader, index, name, frame.format, gpu::Device::ColorMask::All, views);
        const gpu::Device::ColorAttachment color{.image = output, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::drawUniforms(current.device, frame.composer, color, width, height, pipeline, bindings, current.uniforms, label, views);
        read = output;
    }
}

PostMaterial3D::Result PostMaterial3D::render(const Frame& frame) {
    return draw(frame, frame.settings.empty() ? state->values : frame.settings.get<Settings>().values);
}

PostMaterial3D::Result PostMaterial3D::draw(const Frame& frame, const graphics::ShaderValues& values) {
    State& current = *state;
    graphics::Shader& shader = current.options.shader;
    current.bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, current.bytes);
    const std::uint64_t parameters = current.packParameters(frame);

    drawPasses(frame, values, frame.light, frame.output, "haylen-post-material3d-pass");
    if (frame.additive.isValid()) {
        drawPasses(frame, values, frame.additive, frame.additiveOutput, "haylen-post-material3d-added-pass");
    }

    // An effect of the scene that changes the light of a still view, such as after new values, lets the antialiasing gather its frames again.
    if (current.drawn.size() <= frame.view) {
        current.drawn.resize(frame.view + 1);
    }

    State::Drawn& drawn = current.drawn[frame.view];
    const bool changed = drawn.values != values || drawn.parameters != parameters;
    if (changed) {
        drawn = {.values = values, .parameters = parameters};
    }

    return {.light = frame.output, .additive = frame.additive.isValid() ? frame.additiveOutput : gpu::Device::Image{}, .settling = changed && current.options.stage == Stage::Scene};
}

} // namespace haylen::graphics3d
