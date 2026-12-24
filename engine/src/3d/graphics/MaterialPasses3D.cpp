#include "3d/graphics/MaterialPasses3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

MaterialPasses3D::MaterialPasses3D(graphics::Device& graphics, graphics::Shader value, std::span<const PostMaterial3D::Pass> passes, const Kind& kind) : device(graphics), shader(std::move(value)), material(kind.name) {
    checkShader(shader, kind);
    if (passes.empty()) {
        addPass({});
    }

    for (std::size_t index = 0; index < passes.size(); ++index) {
        checkPass(passes[index], index + 1 == passes.size(), kind);
        addPass(passes[index]);
    }

    shader.prepare(device);
}

void MaterialPasses3D::checkShader(const graphics::Shader& shader, const Kind& kind) {
    if (!shader.isValid()) {
        throw std::invalid_argument(std::format("Give {} a shader to run.", kind.name));
    }

    if (shader.getSourcePrograms().size() != 1) {
        throw std::invalid_argument(std::format("The shader \"{}\" holds no single program, which {} runs. Compile it from a source that includes \"{}\" and declares one \"@program\".", shader.getName(), kind.name, kind.library));
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares the multisampled texture \"{}\", which {} cannot bind. Declare it as a \"texture2D\" to sample a texture of the material.", shader.getName(), texture.name, kind.name));
        }

        if (texture.slot < kind.firstOwnTexture) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares its texture \"{}\" at binding {}, which the library \"{}\" keeps for the images of the view. Declare the textures of the material from binding {}.", shader.getName(), texture.name, texture.slot, kind.library, kind.firstOwnTexture));
        }
    }

    for (const graphics::Shader::Block& block : shader.getBlocks()) {
        if (block.slot < kind.firstOwnBlock) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares its uniform block \"{}\" at binding {}, which the library \"{}\" keeps for the numbers of the view. Declare the uniform blocks of the material from binding {}.", shader.getName(), block.name, block.slot, kind.library, kind.firstOwnBlock));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the storage buffer \"{}\", which {} cannot bind.", shader.getName(), shader.getStorageBuffers().front(), kind.name));
    }
}

void MaterialPasses3D::checkPass(const PostMaterial3D::Pass& pass, bool last, const Kind& kind) {
    if (pass.scale < 1 || pass.scale > PostMaterial3D::kMaxScale) {
        throw std::invalid_argument(std::format("The scale of a pass of {} divides the size of the view and must be a whole number from 1 to {}.", kind.name, PostMaterial3D::kMaxScale));
    }

    if (last && pass.scale != 1 && !kind.scalesLast) {
        throw std::invalid_argument(std::format("The last pass of {} draws the image of the view, so its scale must be 1.", kind.name));
    }
}

void MaterialPasses3D::addPass(const PostMaterial3D::Pass& pass) {
    const std::string source = shader.getSourcePrograms().front();
    std::vector<std::string_view> features(pass.features.begin(), pass.features.end());
    std::optional<std::string> variant = shader.findVariant(source, features);
    if (!variant) {
        std::string named;
        for (const std::string& feature : pass.features) {
            named += std::format("{}\"{}\"", named.empty() ? "" : ", ", feature);
        }

        throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of its program \"{}\" with the features {}, which pass {} of {} draws. Declare the features with \"@feature\" and the variant with \"@variants\" in its source.", shader.getName(), source, named.empty() ? "none" : named, programs.size() + 1, material));
    }

    core::Fnv1a<std::uint32_t> digest;
    digest.mix(std::string_view(*variant));
    features.emplace_back("stereo");
    programs.push_back({.name = std::move(*variant), .stereo = shader.findVariant(source, features), .scale = pass.scale, .pipelines = std::uint64_t{digest.getValue()} << 32U});
}

bool MaterialPasses3D::declares(int slot) {
    if (declaredVersion != shader.getVersion()) {
        declared.clear();
        for (const Program& pass : programs) {
            const graphics::Shader::Program& program = shader.getProgram(device, pass.name);
            declared.insert(declared.end(), program.textures.begin(), program.textures.end());
        }

        declaredVersion = shader.getVersion();
    }

    return std::ranges::find(declared, slot) != declared.end();
}

// The passes before the last one draw into images of the format of the light, each of the size of the view divided by its scale, rounded up, and an array of a layer for each eye in a view of two eyes, which a slot keeps while the view keeps its size, format and eyes.
MaterialPasses3D::Images& MaterialPasses3D::prepareImages(const Frame& frame, int views) {
    if (frame.view >= slots.size()) {
        slots.resize(frame.view + 1);
    }

    Images& images = slots[frame.view];
    if (images.width == frame.width && images.height == frame.height && images.format == frame.format && images.views == views) {
        return images;
    }

    images.images.clear();
    images.sizes.clear();
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (std::size_t index = 0; index + 1 < programs.size(); ++index) {
        const int scale = programs[index].scale;
        const int passWidth = (frame.width + scale - 1) / scale;
        const int passHeight = (frame.height + scale - 1) / scale;
        images.images.push_back(device.makeImage({.type = type, .width = passWidth, .height = passHeight, .layers = views, .format = frame.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-material3d"}));
        images.sizes.push_back({passWidth, passHeight});
    }

    images.width = frame.width;
    images.height = frame.height;
    images.format = frame.format;
    images.views = views;
    return images;
}

// A view of two eyes draws the variant with `stereo` of each pass, which a source that declares the variants of its program by name holds only when it keeps the group of the feature in them.
const std::string& MaterialPasses3D::getProgramName(std::size_t index, int views) const {
    const Program& pass = programs[index];
    if (views == 1) {
        return pass.name;
    }

    if (!pass.stereo) {
        throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of its program \"{}\" with the feature \"stereo\", which pass {} of {} draws for a view of two eyes. Keep the group \"[stereo]\" in the \"@variants\" of its program.", shader.getName(), shader.getSourcePrograms().front(), index + 1, material));
    }

    return *pass.stereo;
}

// The rows of the view and of its depth stay the same in every pass, which only changes the size of its image, and a view of two eyes writes each row of the view for the first eye and then for the second.
std::span<const float> MaterialPasses3D::writeLibrary(const Frame& frame) {
    const std::size_t eyes = frame.eyes.size();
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

    library[info + 4] = static_cast<float>(frame.tile.x);
    library[info + 5] = static_cast<float>(frame.tile.y);
    library[info + 6] = static_cast<float>(frame.tile.width);
    library[info + 7] = static_cast<float>(frame.tile.height);
    return std::span<const float>(library).first(eyes > 1 ? kStereoLibraryFloats : kLibraryFloats);
}

// The blocks that read the parameters of the scene or of the camera take them in place of the values of the material. A shader or a texture that takes new contents keeps its handle, so the values alone do not tell of it.
std::uint64_t MaterialPasses3D::pack(const graphics::ShaderValues& values, const Parameters3D& ofCamera, const Parameters3D& ofScene) {
    bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, bytes);
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    core::Fnv1a<std::uint64_t> digest;
    digest.mix(static_cast<std::uint64_t>(shader.getVersion()));
    for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
        if (const graphics::Texture texture = values.getTextureAt(shader, slot.slot); texture.isValid()) {
            digest.mix(texture.getResource()->getRevision());
            digest.mix(device.getLastWrite(texture));
        }
    }

    std::size_t offset = 0;
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const std::span<std::byte> block = std::span<std::byte>(bytes).subspan(offset, blocks[index].size);
        offset += blocks[index].size;
        const std::optional<Parameters3D::Place> place = Parameters3D::findPlace(blocks[index]);
        if (!place) {
            continue;
        }

        const Parameters3D& parameters = place->ofView ? ofCamera : ofScene;
        parameters.pack(shader, index, block);
        for (const std::byte byte : block) {
            digest.mix(std::to_integer<std::uint64_t>(byte));
        }
    }

    return digest.getValue();
}

// Each pass draws its program over its image: the block of the library at slot 0 gives the size of that image and the numbers of the view, and the blocks of the shader that the program declares take the packed values. A texture that the values leave unset reads the white texture of its kind. A view of two eyes draws both eyes in each pass, a pass of two views into images of two layers.
void MaterialPasses3D::draw(const Frame& frame, const graphics::ShaderValues& values, gpu::Device::Image source, const Target& target, std::string_view label) {
    const std::size_t count = programs.size();
    const int views = static_cast<int>(frame.eyes.size());
    const Images* images = count > 1 ? &prepareImages(frame, views) : nullptr;
    const std::span<const float> numbers = writeLibrary(frame);
    const ViewImage light{.slot = kLightSlot, .image = source, .filter = graphics::Texture::Filter::Linear};

    gpu::Device::Image read = source;
    for (std::size_t index = 0; index < count; ++index) {
        const bool last = index + 1 == count;
        const Target drawn = last ? target : Target{.image = images->images[index].get(), .width = images->sizes[index][0], .height = images->sizes[index][1], .format = frame.format};
        const std::string& name = getProgramName(index, views);
        const graphics::Shader::Program& program = shader.getProgram(device, name);
        const auto takes = [&program](int slot) { return std::ranges::find(program.blocks, slot) != program.blocks.end(); };

        library[0] = static_cast<float>(drawn.width);
        library[1] = static_cast<float>(drawn.height);
        library[2] = 1.0F / library[0];
        library[3] = 1.0F / library[1];
        uniforms.clear();
        uniforms.push_back({.slot = 0, .bytes = std::as_bytes(numbers)});
        for (const ScreenPass3D::Uniforms& block : frame.blocks) {
            if (takes(block.slot)) {
                uniforms.push_back(block);
            }
        }

        std::size_t offset = 0;
        for (const graphics::Shader::Block& block : shader.getBlocks()) {
            if (takes(block.slot)) {
                uniforms.push_back({.slot = block.slot, .bytes = std::span<const std::byte>(bytes).subspan(offset, block.size)});
            }

            offset += block.size;
        }

        // The library binds only the images of the view that the program declares, so a pass that reads no G-buffer binds none of it.
        gpu::Device::Bindings bindings;
        // clang-format off
        const auto bind = [this, &bindings](const ViewImage& image) {
            bindings.textures[static_cast<std::size_t>(image.slot)] = image.image;
            bindings.samplers[static_cast<std::size_t>(image.slot)] = device.getSampler({.filter = image.filter, .mipmaps = false});
        };
        const auto bindDeclared = [&bind, &program](const ViewImage& image) {
            if (std::ranges::find(program.textures, image.slot) != program.textures.end()) {
                bind(image);
            }
        };
        // clang-format on
        bind({.slot = kImageSlot, .image = read, .filter = graphics::Texture::Filter::Linear});
        bindDeclared(light);
        std::ranges::for_each(frame.images, bindDeclared);

        for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
            const graphics::Texture texture = values.getTextureAt(shader, slot.slot);
            const graphics::Texture& bound = texture.isValid() ? texture : device.getWhiteTexture(slot.type);
            device.requestLevels(bound);
            bindings.textures[static_cast<std::size_t>(slot.slot)] = bound.getResource()->getImage();
            bindings.samplers[static_cast<std::size_t>(slot.slot)] = device.getSampler(bound.getOptions());
        }

        const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, shader, programs[index].pipelines, name, drawn.format, drawn.channels, views);
        const bool whole = drawn.channels == gpu::Device::ColorMask::All;
        const gpu::Device::ColorAttachment color{.image = drawn.image, .load = whole ? gpu::Device::Load::DontCare : gpu::Device::Load::Keep};
        ScreenPass3D::drawUniforms(device, frame.composer, color, drawn.width, drawn.height, pipeline, bindings, uniforms, label, views);
        read = drawn.image;
    }
}

} // namespace haylen::graphics3d
