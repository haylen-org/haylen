#include "haylen/2d/graphics/Material2D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/MaterialResource2D.hpp"

namespace haylen::graphics2d {

const std::array<std::array<std::string_view, 2>, 10> Material2D::kVariants{{{}, {"lit"}, {"batch"}, {"batch", "lit"}, {"text"}, {"text", "lit"}, {"mesh"}, {"mesh", "lit"}, {"shape"}, {"shape", "lit"}}};

std::span<const std::string_view> Material2D::getFeatures(std::size_t variant) noexcept {
    const std::array<std::string_view, 2>& features = kVariants[variant];
    const auto count = static_cast<std::size_t>(std::ranges::count_if(features, [](std::string_view feature) { return !feature.empty(); }));
    return std::span(features).first(count);
}

Material2D::Material2D(graphics::Shader shader) {
    if (!shader.isValid()) {
        throw std::invalid_argument("A material needs a shader.");
    }

    const std::vector<std::string> programs = shader.getSourcePrograms();
    for (std::size_t variant = 0; variant < kVariants.size(); ++variant) {
        if (programs.size() != 1 || !shader.findVariant(programs.front(), getFeatures(variant))) {
            throw std::invalid_argument(std::format("The shader \"{}\" holds no variant of one program for every kind of draw. Compile it from a source that declares one \"@program\" and includes \"haylen/material.glsl\".", shader.getName()));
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

    resource = std::make_shared<MaterialResource2D>();
    resource->shader = std::move(shader);
}

MaterialResource2D& Material2D::getChecked() const {
    if (!resource) {
        throw std::logic_error("The material handle is empty.");
    }

    return *resource;
}

const graphics::Shader& Material2D::getShader() const {
    return getChecked().shader;
}

void Material2D::set(std::string_view name, float value) {
    const std::array<float, 1> values{value};
    set(name, values);
}

void Material2D::set(std::string_view name, math::Vec2 value) {
    const std::array<float, 2> values{value.x, value.y};
    set(name, values);
}

void Material2D::set(std::string_view name, math::Color value) {
    MaterialResource2D& state = getChecked();
    if (state.values.set(state.shader, name, value)) {
        ++state.revision;
    }
}

// The transform moves x to `a x + c y + tx` and y to `b x + d y + ty`, and the matrix keeps z and w in place.
void Material2D::set(std::string_view name, const math::Transform2D& value) {
    const std::array<float, 16> values{value.a, value.b, 0.0F, 0.0F, value.c, value.d, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, value.tx, value.ty, 0.0F, 1.0F};
    set(name, values);
}

void Material2D::set(std::string_view name, std::span<const float> values) {
    MaterialResource2D& state = getChecked();
    if (state.values.set(state.shader, name, values)) {
        ++state.revision;
    }
}

void Material2D::setTexture(std::string_view name, graphics::Texture texture) {
    MaterialResource2D& state = getChecked();
    if (state.values.setTexture(state.shader, name, std::move(texture))) {
        ++state.revision;
    }
}

std::vector<float> Material2D::get(std::string_view name) const {
    const MaterialResource2D& state = getChecked();
    return state.values.get(state.shader, name);
}

graphics::Texture Material2D::getTexture(std::string_view name) const {
    const MaterialResource2D& state = getChecked();
    return state.values.getTexture(state.shader, name);
}

} // namespace haylen::graphics2d
