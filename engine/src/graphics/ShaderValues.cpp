#include "haylen/graphics/ShaderValues.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/ShaderPackageUniformTypes.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

ShaderValues& ShaderValues::operator=(const ShaderValues& other) {
    if (this != &other) {
        assign(values, other.values);
        assign(textures, other.textures);
    }

    return *this;
}

template <typename Value> void ShaderValues::assign(std::map<std::string, Value, std::less<>>& target, const std::map<std::string, Value, std::less<>>& source) {
    if (!std::ranges::equal(std::views::keys(target), std::views::keys(source))) {
        target = source;
        return;
    }

    auto place = target.begin();
    for (const auto& [name, value] : source) {
        place->second = value;
        ++place;
    }
}

const Shader::Uniform& ShaderValues::findUniform(const Shader& shader, std::string_view name) {
    const Shader::Uniform* uniform = shader.findUniform(name);
    if (uniform == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no uniform named \"{}\".", shader.getName(), name));
    }

    return *uniform;
}

const Shader::TextureSlot& ShaderValues::findTexture(const Shader& shader, std::string_view name) {
    const Shader::TextureSlot* slot = shader.findTexture(name);
    if (slot == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no texture named \"{}\".", shader.getName(), name));
    }

    return *slot;
}

std::size_t ShaderValues::getCount(const Shader::Uniform& uniform) noexcept {
    return static_cast<std::size_t>(uniform.count * Shader::getComponentCount(uniform.type));
}

bool ShaderValues::set(const Shader& shader, std::string_view name, std::span<const float> numbers) {
    const Shader::Uniform& uniform = findUniform(shader, name);
    const std::size_t expected = getCount(uniform);
    if (numbers.size() != expected) {
        const std::string shape = uniform.count > 1 ? std::format("an array of {}", uniform.count) : std::string("a");
        throw std::invalid_argument(std::format("The uniform \"{}\" is {} \"{}\", which takes {} numbers, not {}.", name, shape, ShaderPackageUniformTypes::name(uniform.type), expected, numbers.size()));
    }

    if (!std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); })) {
        throw std::invalid_argument(std::format("The uniform \"{}\" takes finite numbers.", name));
    }

    // The largest float under the end of the range is 2147483520, so the bound itself is the first number that no integer holds.
    constexpr float kIntegerEnd = 2147483648.0F;
    if (isInteger(uniform.type) && !std::ranges::all_of(numbers, [](float number) { return number >= -kIntegerEnd && number < kIntegerEnd; })) {
        throw std::invalid_argument(std::format("The uniform \"{}\" takes whole numbers from -2147483648 to 2147483647.", name));
    }

    // A value set every frame, such as a time, reuses the storage of the last one.
    if (const auto found = values.find(name); found != values.end()) {
        if (std::ranges::equal(found->second, numbers)) {
            return false;
        }

        found->second.assign(numbers.begin(), numbers.end());
        return true;
    }

    values.emplace(std::string(name), std::vector<float>(numbers.begin(), numbers.end()));
    return true;
}

bool ShaderValues::set(const Shader& shader, std::string_view name, math::Color value) {
    if (findUniform(shader, name).type == Shader::UniformType::Vec3) {
        const std::array<float, 3> numbers{value.r, value.g, value.b};
        return set(shader, name, numbers);
    }

    const std::array<float, 4> numbers{value.r, value.g, value.b, value.a};
    return set(shader, name, numbers);
}

bool ShaderValues::setTexture(const Shader& shader, std::string_view name, Texture texture) {
    const Shader::TextureSlot& slot = findTexture(shader, name);
    if (texture.isValid() && texture.getType() != slot.type) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes a texture of the kind \"{}\", not one of \"{}\".", name, shader.getName(), Texture::typeName(slot.type), Texture::typeName(texture.getType())));
    }

    const bool depthSlot = slot.sampleType == gpu::Device::SampleType::Depth;
    if (texture.isValid() && depthSlot != gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes {}.", name, shader.getName(), depthSlot ? "the depth texture of a render target" : "a texture of colors, not the depth texture of a render target"));
    }

    if (texture.isValid() && slot.sampleType == gpu::Device::SampleType::Float && !texture.getResource()->isFilterable()) {
        texture.getResource()->requireFilterable(std::format("The texture \"{}\" of the shader \"{}\"", name, shader.getName()));
    }

    if (texture.isValid() && slot.sampleType == gpu::Device::SampleType::UnfilterableFloat && texture.getOptions().filters()) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" is read without filtering, so it takes a texture with the filter \"nearest\", also for \"minFilter\" and \"mipFilter\".", name, shader.getName()));
    }

    // A texture set every frame, such as the images that a terrain surface keeps, takes the place of the last one without allocating.
    const auto found = textures.find(name);
    if (!texture.isValid()) {
        if (found == textures.end()) {
            return false;
        }

        textures.erase(found);
        return true;
    }

    if (found != textures.end()) {
        if (found->second == texture) {
            return false;
        }

        found->second = std::move(texture);
        return true;
    }

    textures.emplace(std::string(name), std::move(texture));
    return true;
}

std::vector<float> ShaderValues::get(const Shader& shader, std::string_view name) const {
    const Shader::Uniform& uniform = findUniform(shader, name);
    const std::vector<float>* found = findNumbers(shader, uniform);
    if (found == nullptr) {
        return std::vector<float>(getCount(uniform), 0.0F);
    }

    std::vector<float> numbers = *found;
    if (isInteger(uniform.type)) {
        std::ranges::transform(numbers, numbers.begin(), [](float number) { return std::round(number); });
    }

    return numbers;
}

const std::vector<float>* ShaderValues::findNumbers(const Shader& shader, const Shader::Uniform& uniform) const {
    const std::size_t expected = getCount(uniform);
    for (const ShaderValues* source : std::array<const ShaderValues*, 2>{this, &shader.getResource()->defaults}) {
        const auto found = source->values.find(uniform.name);
        if (found != source->values.end() && found->second.size() == expected) {
            return &found->second;
        }
    }

    return nullptr;
}

bool ShaderValues::has(std::string_view name) const noexcept {
    return values.find(name) != values.end();
}

Texture ShaderValues::getTexture(const Shader& shader, std::string_view name) const {
    static_cast<void>(findTexture(shader, name));
    const auto found = textures.find(name);
    return found != textures.end() ? found->second : Texture{};
}

Texture ShaderValues::getTextureAt(const Shader& shader, int slot) const {
    for (const Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.slot != slot) {
            continue;
        }

        const auto found = textures.find(texture.name);
        return found != textures.end() ? found->second : Texture{};
    }

    return {};
}

void ShaderValues::check(const Shader& shader) const {
    for (const auto& [name, numbers] : values) {
        const Shader::Uniform& uniform = findUniform(shader, name);
        if (numbers.size() != getCount(uniform)) {
            throw std::invalid_argument(std::format("The uniform \"{}\" of the shader \"{}\" takes {} numbers, not {}.", name, shader.getName(), getCount(uniform), numbers.size()));
        }
    }

    for (const auto& [name, texture] : textures) {
        const Shader::TextureSlot& slot = findTexture(shader, name);
        if (texture.getType() != slot.type) {
            throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes a texture of the kind \"{}\", not one of \"{}\".", name, shader.getName(), Texture::typeName(slot.type), Texture::typeName(texture.getType())));
        }
    }
}

std::size_t ShaderValues::getPackedSize(const Shader& shader) {
    std::size_t size = 0;
    for (const Shader::Block& block : shader.getBlocks()) {
        size += block.size;
    }

    return size;
}

bool ShaderValues::isInteger(Shader::UniformType type) noexcept {
    using Type = Shader::UniformType;
    return type == Type::Int || type == Type::IVec2 || type == Type::IVec3 || type == Type::IVec4;
}

// The elements of an array lie a stride apart, and integer uniforms hold 32-bit integers while every other uniform holds 32-bit floats.
void ShaderValues::write(const Shader::Uniform& uniform, std::span<const float> numbers, std::span<std::byte> block) {
    const auto components = static_cast<std::size_t>(Shader::getComponentCount(uniform.type));
    const std::size_t stride = Shader::getArrayStride(uniform.type);
    const bool integer = isInteger(uniform.type);
    for (std::size_t index = 0; index < numbers.size(); ++index) {
        std::byte* target = block.data() + uniform.offset + (index / components) * stride + (index % components) * sizeof(float);
        const float value = numbers[index];
        if (integer) {
            const auto number = static_cast<std::int32_t>(std::lround(value));
            std::memcpy(target, &number, sizeof(number));
        } else {
            std::memcpy(target, &value, sizeof(value));
        }
    }
}

// The blocks lie one after another.
void ShaderValues::pack(const Shader& shader, std::span<std::byte> bytes) const {
    std::ranges::fill(bytes, std::byte{0});
    const std::vector<Shader::Block>& blocks = shader.getBlocks();
    for (const Shader::Uniform& uniform : shader.getUniforms()) {
        const std::vector<float>* numbers = findNumbers(shader, uniform);
        if (numbers == nullptr) {
            continue;
        }

        std::size_t start = 0;
        for (std::size_t block = 0; block < uniform.block; ++block) {
            start += blocks[block].size;
        }

        write(uniform, *numbers, bytes.subspan(start, blocks[uniform.block].size));
    }
}

} // namespace haylen::graphics
