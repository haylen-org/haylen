#include "haylen/3d/graphics/Material3D.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <stdexcept>
#include <string>

#include "gpu/ImageInfo.hpp"

namespace haylen::graphics3d {

// The options of a material, the version of its last change and its number, and the values of the uniforms and textures of its surface shader by name, so a reloaded shader takes the ones that still fit it, with their bytes as the blocks of the shader lay them out, packed again once the values or the version of the shader changed.
struct Material3D::State {
    Options options;
    std::uint32_t id = 0;
    std::uint32_t version = 1;
    std::map<std::string, std::vector<float>, std::less<>> values;
    std::map<std::string, graphics::Texture, std::less<>> textures;
    std::vector<std::byte> bytes;
    std::uint32_t packedVersion = 0;
    std::uint32_t packedShader = 0;

    void pack();

    // The numbers taken so far, from any thread that makes materials.
    static std::atomic<std::uint32_t> lastId;
};

std::atomic<std::uint32_t> Material3D::State::lastId{0};

// The blocks lie one after another, the elements of an array lie a stride apart, and integer uniforms hold 32-bit integers while every other uniform holds 32-bit floats.
void Material3D::State::pack() {
    using Type = graphics::Shader::UniformType;
    const graphics::Shader& shader = options.shader;
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    std::size_t size = 0;
    for (const graphics::Shader::Block& block : blocks) {
        size += block.size;
    }

    bytes.assign(size, std::byte{0});
    for (const graphics::Shader::Uniform& uniform : shader.getUniforms()) {
        const auto found = values.find(uniform.name);
        const auto components = static_cast<std::size_t>(graphics::Shader::getComponentCount(uniform.type));
        if (found == values.end() || found->second.size() != static_cast<std::size_t>(uniform.count) * components) {
            continue;
        }

        std::size_t start = 0;
        for (std::size_t block = 0; block < uniform.block; ++block) {
            start += blocks[block].size;
        }

        const std::size_t stride = graphics::Shader::getArrayStride(uniform.type);
        const bool integer = uniform.type == Type::Int || uniform.type == Type::IVec2 || uniform.type == Type::IVec3 || uniform.type == Type::IVec4;
        for (std::size_t index = 0; index < found->second.size(); ++index) {
            std::byte* target = bytes.data() + start + uniform.offset + (index / components) * stride + (index % components) * sizeof(float);
            const float value = found->second[index];
            if (integer) {
                const auto number = static_cast<std::int32_t>(std::lround(value));
                std::memcpy(target, &number, sizeof(number));
            } else {
                std::memcpy(target, &value, sizeof(value));
            }
        }
    }

    packedVersion = version;
    packedShader = shader.getVersion();
}

Material3D Material3D::create(const Options& options) {
    check(options);
    auto made = std::make_shared<State>();
    made->options = options;
    made->id = ++State::lastId;
    return Material3D(std::move(made));
}

Material3D Material3D::create() {
    return create(Options{});
}

bool Material3D::hasSurfaceTextures() const noexcept {
    const Options& options = state->options;
    return options.metallicRoughnessTexture.isValid() || options.normalTexture.isValid() || options.occlusionTexture.isValid() || options.emissiveTexture.isValid();
}

const Material3D::Options& Material3D::getOptions() const noexcept {
    return state->options;
}

void Material3D::setOptions(const Options& value) {
    check(value);
    state->options = value;
    ++state->version;
}

std::uint32_t Material3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Material3D::getVersion() const noexcept {
    return state->version;
}

bool Material3D::hasShader() const noexcept {
    return state->options.shader.isValid();
}

const graphics::Shader::Uniform& Material3D::findUniform(std::string_view name) const {
    const graphics::Shader& shader = state->options.shader;
    if (!shader.isValid()) {
        throw std::logic_error("The material has no surface shader, so it has no uniforms. Give it a shader with the option \"shader\".");
    }

    const graphics::Shader::Uniform* uniform = shader.findUniform(name);
    if (uniform == nullptr) {
        throw std::invalid_argument(std::format("The surface shader \"{}\" has no uniform named \"{}\".", shader.getName(), name));
    }

    return *uniform;
}

void Material3D::set(std::string_view name, float value) {
    const std::array<float, 1> values{value};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Vec2 value) {
    const std::array<float, 2> values{value.x, value.y};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Vec3 value) {
    const std::array<float, 3> values{value.x, value.y, value.z};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Color value) {
    if (findUniform(name).type == graphics::Shader::UniformType::Vec3) {
        const std::array<float, 3> values{value.r, value.g, value.b};
        set(name, values);
        return;
    }

    const std::array<float, 4> values{value.r, value.g, value.b, value.a};
    set(name, values);
}

void Material3D::set(std::string_view name, const math::Mat4& value) {
    set(name, std::span<const float>(value.values));
}

void Material3D::set(std::string_view name, std::span<const float> values) {
    const graphics::Shader::Uniform& uniform = findUniform(name);
    const auto expected = static_cast<std::size_t>(uniform.count * graphics::Shader::getComponentCount(uniform.type));
    if (values.size() != expected) {
        const std::string shape = uniform.count > 1 ? std::format("an array of {}", uniform.count) : std::string("a");
        throw std::invalid_argument(std::format("The uniform \"{}\" is {} \"{}\", which takes {} numbers, not {}.", name, shape, graphics::Shader::uniformTypeName(uniform.type), expected, values.size()));
    }

    if (!std::ranges::all_of(values, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument(std::format("The uniform \"{}\" takes finite numbers.", name));
    }

    // A value set every frame, such as a time, reuses the storage of the last one.
    if (const auto found = state->values.find(name); found != state->values.end()) {
        found->second.assign(values.begin(), values.end());
    } else {
        state->values.emplace(std::string(name), std::vector<float>(values.begin(), values.end()));
    }

    ++state->version;
}

void Material3D::setTexture(std::string_view name, graphics::Texture texture) {
    const graphics::Shader& shader = state->options.shader;
    if (!shader.isValid()) {
        throw std::logic_error("The material has no surface shader, so it has no textures of its own. Give it a shader with the option \"shader\".");
    }

    const graphics::Shader::TextureSlot* slot = shader.findTexture(name);
    if (slot == nullptr) {
        throw std::invalid_argument(std::format("The surface shader \"{}\" has no texture named \"{}\".", shader.getName(), name));
    }

    if (texture.isValid() && texture.getType() != slot->type) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes a texture of the kind \"{}\", not one of \"{}\".", name, shader.getName(), graphics::Texture::typeName(slot->type), graphics::Texture::typeName(texture.getType())));
    }

    // A texture set every frame, such as the images that a terrain surface keeps, takes the place of the last one without allocating.
    const auto found = state->textures.find(name);
    if (!texture.isValid()) {
        if (found != state->textures.end()) {
            state->textures.erase(found);
        }
    } else if (found != state->textures.end()) {
        found->second = std::move(texture);
    } else {
        state->textures.emplace(std::string(name), std::move(texture));
    }

    ++state->version;
}

std::vector<float> Material3D::get(std::string_view name) const {
    const graphics::Shader::Uniform& uniform = findUniform(name);
    if (const auto found = state->values.find(name); found != state->values.end()) {
        return found->second;
    }

    return std::vector<float>(static_cast<std::size_t>(uniform.count * graphics::Shader::getComponentCount(uniform.type)), 0.0F);
}

graphics::Texture Material3D::getTexture(std::string_view name) const {
    const auto found = state->textures.find(name);
    return found != state->textures.end() ? found->second : graphics::Texture{};
}

std::span<const std::byte> Material3D::getUniformBytes() const {
    if (!state->options.shader.isValid()) {
        return {};
    }

    if (state->packedVersion != state->version || state->packedShader != state->options.shader.getVersion()) {
        state->pack();
    }

    return state->bytes;
}

graphics::Texture Material3D::getTextureAt(int slot) const {
    const graphics::Shader& shader = state->options.shader;
    if (!shader.isValid()) {
        return {};
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.slot == slot) {
            return getTexture(texture.name);
        }
    }

    return {};
}

void Material3D::check(const Options& options) {
    if (!isFinite(options.baseColor)) {
        throw std::invalid_argument("The base color of a material must hold finite numbers.");
    }

    if (!isFinite(options.emissiveColor)) {
        throw std::invalid_argument("The emissive color of a material must hold finite numbers.");
    }

    if (!(options.alphaCutoff >= 0.0F && options.alphaCutoff <= 1.0F)) {
        throw std::invalid_argument("The alpha cutoff of a material must lie from 0 to 1.");
    }

    if (!(options.metallic >= 0.0F && options.metallic <= 1.0F)) {
        throw std::invalid_argument("The metallic share of a material must lie from 0 to 1.");
    }

    if (!(options.roughness >= 0.0F && options.roughness <= 1.0F)) {
        throw std::invalid_argument("The roughness of a material must lie from 0 to 1.");
    }

    if (!(options.occlusionStrength >= 0.0F && options.occlusionStrength <= 1.0F)) {
        throw std::invalid_argument("The occlusion strength of a material must lie from 0 to 1.");
    }

    if (!std::isfinite(options.normalScale)) {
        throw std::invalid_argument("The normal scale of a material must be a finite number.");
    }

    if (!(std::isfinite(options.emissiveStrength) && options.emissiveStrength >= 0.0F)) {
        throw std::invalid_argument("The emissive strength of a material must be a finite number of 0 or more.");
    }

    if (!(options.transmission >= 0.0F && options.transmission <= 1.0F)) {
        throw std::invalid_argument("The transmission of a material must lie from 0 to 1.");
    }

    if (!(std::isfinite(options.ior) && options.ior >= 1.0F)) {
        throw std::invalid_argument("The index of refraction of a material must be a finite number of 1 or more.");
    }

    if (!(std::isfinite(options.thickness) && options.thickness >= 0.0F)) {
        throw std::invalid_argument("The thickness of a material must be a finite number of 0 or more.");
    }

    if (!isFinite(options.attenuationColor)) {
        throw std::invalid_argument("The attenuation color of a material must hold finite numbers.");
    }

    if (!(options.attenuationDistance > 0.0F)) {
        throw std::invalid_argument("The attenuation distance of a material must be above 0, or infinite for light that keeps its color.");
    }

    if (options.transmission > 0.0F && options.model == Model::Unlit) {
        throw std::invalid_argument("An unlit material lets no light through, so its transmission must be 0. Make it lit, or set its transmission to 0.");
    }

    if (options.transmission > 0.0F && (options.alphaMode == AlphaMode::Mask || options.alphaMode == AlphaMode::Hashed)) {
        throw std::invalid_argument("A material with transmission takes the alpha mode \"opaque\" or \"blend\", since light passes through all of it.");
    }

    if (!(std::isfinite(options.softDistance) && options.softDistance >= 0.0F)) {
        throw std::invalid_argument("The soft distance of a material must be a finite number of meters of 0 or more.");
    }

    if (options.softDistance > 0.0F && (!options.shader.isValid() || options.transmission > 0.0F)) {
        throw std::invalid_argument("Only a material with a surface shader and without transmission fades softly, so give it a shader, such as the particles of \"graphics3d.getShader\", or set its soft distance to 0.");
    }

    if (options.shader.isValid()) {
        checkShader(options.shader);
    }

    if (isRawShader(options.shader)) {
        checkRaw(options);
    }

    checkTexture(options.baseColorTexture, "base color");
    checkTexture(options.metallicRoughnessTexture, "metallic and roughness");
    checkTexture(options.normalTexture, "normal");
    checkTexture(options.occlusionTexture, "occlusion");
    checkTexture(options.emissiveTexture, "emissive");
    checkData(options.metallicRoughnessTexture, "metallic and roughness");
    checkData(options.normalTexture, "normal");
    checkData(options.occlusionTexture, "occlusion");
}

// A shader of a material holds the program of the surface contract or the program of a raw shader, and binds only flat, layered, cube and volume textures that a material sets.
void Material3D::checkShader(const graphics::Shader& shader) {
    const std::vector<std::string> programs = shader.getSourcePrograms();
    if (programs.size() != 1 || (programs.front() != kSurfaceProgram && programs.front() != kRawProgram)) {
        throw std::invalid_argument(std::format("The shader \"{}\" is neither a surface shader nor a raw shader of 3D. Compile it with \"haylen app shaders\" from a source that includes \"haylen/surface3d.glsl\" and declares no program of its own, or that includes \"haylen/raw3d.glsl\" and declares the program \"raw3d\".", shader.getName()));
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The surface shader \"{}\" declares the multisampled texture \"{}\", which no material binds. Declare it as a \"texture2D\" to sample a texture of the material.", shader.getName(), texture.name));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The surface shader \"{}\" reads the storage buffer \"{}\", which no material binds. A material reads only the storage buffers of the shader library, while a renderer of a plugin draws a shader with storage buffers of its own and binds them through the graphics device.", shader.getName(), shader.getStorageBuffers().front()));
    }
}

// A raw shader draws its color unlit and reads no depth of its view, which a soft surface fades into.
void Material3D::checkRaw(const Options& options) {
    if (options.model == Model::Lit) {
        throw std::invalid_argument(std::format("The raw shader \"{}\" draws its color as it is, without the lights of its world. Set the \"model\" of its material to \"unlit\".", options.shader.getName()));
    }

    if (options.softDistance > 0.0F) {
        throw std::invalid_argument(std::format("The raw shader \"{}\" reads no depth of its view, so it does not fade softly. Set the \"softDistance\" of its material to 0.", options.shader.getName()));
    }
}

bool Material3D::isRawShader(const graphics::Shader& shader) {
    return shader.isValid() && shader.getSourcePrograms().front() == kRawProgram;
}

// The metallic share, the roughness, the normal and the occlusion are values that a surface reads as they are, so a texture of colors would bend them by the curve of sRGB.
void Material3D::checkData(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getColorSpace() != graphics::Texture::ColorSpace::Linear) {
        throw std::invalid_argument(std::format("The {} texture of a material holds values, not colors, so it takes a texture of the color space \"linear\", such as one loaded with the option colorSpace = \"linear\", not one of \"{}\".", role, graphics::Texture::colorSpaceName(texture.getColorSpace())));
    }
}

void Material3D::checkTexture(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The {} texture of a material must be a flat texture, not one of the kind \"{}\".", role, graphics::Texture::typeName(texture.getType())));
    }

    if (texture.isValid() && gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument(std::format("The {} texture of a material must hold colors, not the depth of a render target.", role));
    }
}

bool Material3D::isFinite(math::Color color) noexcept {
    return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
}

} // namespace haylen::graphics3d
