#include "haylen/2d/graphics/Material.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/MaterialResource.hpp"
#include "gpu/ImageInfo.hpp"

namespace haylen::graphics2d {

const std::array<std::array<std::string_view, 2>, 10> Material::kVariants{{{}, {"lit"}, {"batch"}, {"batch", "lit"}, {"text"}, {"text", "lit"}, {"mesh"}, {"mesh", "lit"}, {"shape"}, {"shape", "lit"}}};

std::span<const std::string_view> Material::getFeatures(std::size_t variant) noexcept {
    const std::array<std::string_view, 2>& features = kVariants[variant];
    const auto count = static_cast<std::size_t>(std::ranges::count_if(features, [](std::string_view feature) { return !feature.empty(); }));
    return std::span(features).first(count);
}

Material::Material(graphics::Shader shader) {
    if (!shader.isValid()) {
        throw std::invalid_argument("A material needs a shader.");
    }

    const std::vector<std::string> programs = shader.getSourcePrograms();
    for (std::size_t variant = 0; variant < kVariants.size(); ++variant) {
        if (programs.size() != 1 || !shader.findVariant(programs.front(), getFeatures(variant))) {
            throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of one program for every kind of draw. Compile it with \"haylen app shaders\" from a source that declares one \"@program\" and includes \"haylen/material.glsl\".", shader.getName()));
        }
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The shader \"{}\" declares the multisampled texture \"{}\", which no material binds. Declare it as a \"texture2D\" to sample a texture of the material.", shader.getName(), texture.name));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the storage buffer \"{}\", which no material binds. A material reads only the storage buffers of the shader library, while a renderer of a plugin draws a shader with storage buffers of its own and binds them through the graphics device.", shader.getName(), shader.getStorageBuffers().front()));
    }

    resource = std::make_shared<MaterialResource>();
    resource->shader = std::move(shader);
}

MaterialResource& Material::getChecked() const {
    if (!resource) {
        throw std::logic_error("The material handle is empty.");
    }

    return *resource;
}

const graphics::Shader& Material::getShader() const {
    return getChecked().shader;
}

const graphics::Shader::Uniform& Material::findUniform(std::string_view name) const {
    const graphics::Shader& shader = getChecked().shader;
    const graphics::Shader::Uniform* uniform = shader.findUniform(name);
    if (uniform == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no uniform named \"{}\".", shader.getName(), name));
    }

    return *uniform;
}

void Material::set(std::string_view name, float value) {
    const std::array<float, 1> values{value};
    set(name, values);
}

void Material::set(std::string_view name, math::Vec2 value) {
    const std::array<float, 2> values{value.x, value.y};
    set(name, values);
}

void Material::set(std::string_view name, math::Color value) {
    using Type = graphics::Shader::UniformType;
    const Type type = findUniform(name).type;
    if (type == Type::Vec3) {
        const std::array<float, 3> values{value.r, value.g, value.b};
        set(name, values);
        return;
    }

    const std::array<float, 4> values{value.r, value.g, value.b, value.a};
    set(name, values);
}

// The transform moves x to `a x + c y + tx` and y to `b x + d y + ty`, and the matrix keeps z and w in place.
void Material::set(std::string_view name, const math::Transform2D& value) {
    const std::array<float, 16> values{value.a, value.b, 0.0F, 0.0F, value.c, value.d, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, value.tx, value.ty, 0.0F, 1.0F};
    set(name, values);
}

void Material::set(std::string_view name, std::span<const float> values) {
    const graphics::Shader::Uniform& uniform = findUniform(name);
    const auto expected = static_cast<std::size_t>(uniform.count * graphics::Shader::getComponentCount(uniform.type));
    if (values.size() != expected) {
        const std::string shape = uniform.count > 1 ? std::format("an array of {}", uniform.count) : std::string("a");
        throw std::invalid_argument(std::format("The uniform \"{}\" is {} \"{}\", which takes {} numbers, not {}.", name, shape, graphics::Shader::uniformTypeName(uniform.type), expected, values.size()));
    }

    // A value set every frame, such as a time, reuses the storage of the last one.
    MaterialResource& state = getChecked();
    if (const auto found = state.values.find(name); found != state.values.end()) {
        found->second.assign(values.begin(), values.end());
    } else {
        state.values.emplace(std::string(name), std::vector<float>(values.begin(), values.end()));
    }

    ++state.revision;
}

void Material::setTexture(std::string_view name, graphics::Texture texture) {
    MaterialResource& state = getChecked();
    const graphics::Shader::TextureSlot* slot = state.shader.findTexture(name);
    if (slot == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no texture named \"{}\".", state.shader.getName(), name));
    }

    if (texture.isValid() && texture.getType() != slot->type) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes a texture of the kind \"{}\", not \"{}\".", name, state.shader.getName(), graphics::Texture::typeName(slot->type), graphics::Texture::typeName(texture.getType())));
    }

    const bool depthSlot = slot->sampleType == gpu::Device::SampleType::Depth;
    if (texture.isValid() && depthSlot != gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument(std::format("The texture \"{}\" of the shader \"{}\" takes {}.", name, state.shader.getName(), depthSlot ? "the depth texture of a render target" : "a texture of colors, not the depth texture of a render target"));
    }

    state.textures.insert_or_assign(std::string(name), std::move(texture));
    ++state.revision;
}

std::vector<float> Material::get(std::string_view name) const {
    const graphics::Shader::Uniform& uniform = findUniform(name);
    const MaterialResource& state = getChecked();
    const auto expected = static_cast<std::size_t>(uniform.count * graphics::Shader::getComponentCount(uniform.type));
    const auto found = state.values.find(name);
    return found != state.values.end() && found->second.size() == expected ? found->second : std::vector<float>(expected, 0.0F);
}

graphics::Texture Material::getTexture(std::string_view name) const {
    const MaterialResource& state = getChecked();
    if (state.shader.findTexture(name) == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no texture named \"{}\".", state.shader.getName(), name));
    }

    const auto found = state.textures.find(name);
    return found == state.textures.end() ? graphics::Texture{} : found->second;
}

} // namespace haylen::graphics2d
