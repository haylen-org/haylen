#include "haylen/3d/graphics/Parameters3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::graphics3d {

// The names of the blocks and the uniforms of the shader language are ASCII, whatever the language of the person.
void Parameters3D::checkName(std::string_view name, std::string_view role) {
    // clang-format off
    const bool fits = !name.empty() && std::ranges::all_of(name, [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_';
    });
    // clang-format on
    if (!fits) {
        throw std::invalid_argument(std::format("The name of {} is made of letters, digits and underscores, as the uniform block of a shader that reads it writes it, not \"{}\".", role, name));
    }
}

void Parameters3D::set(std::string_view collection, std::string_view uniform, std::span<const float> numbers) {
    store(collection, uniform, numbers, false);
}

void Parameters3D::set(std::string_view collection, std::string_view uniform, math::Color color) {
    const std::array<float, 4> numbers{color.r, color.g, color.b, color.a};
    store(collection, uniform, numbers, true);
}

// A value set every frame, such as the gust of the wind, reuses the storage of the last one.
void Parameters3D::store(std::string_view collection, std::string_view uniform, std::span<const float> numbers, bool color) {
    checkName(collection, "a collection of parameters");
    checkName(uniform, "a parameter");
    if (numbers.empty() || !std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); })) {
        throw std::invalid_argument(std::format("The parameter \"{}\" of the collection \"{}\" takes one finite number or more.", uniform, collection));
    }

    auto found = std::ranges::find(collections, collection, &Collection::name);
    if (found == collections.end()) {
        collections.push_back({.name = std::string(collection), .values = {}});
        found = collections.end() - 1;
    }

    const auto value = std::ranges::find(found->values, uniform, &Value::name);
    if (value != found->values.end()) {
        value->numbers.assign(numbers.begin(), numbers.end());
        value->color = color;
        return;
    }

    found->values.push_back({.name = std::string(uniform), .numbers = {numbers.begin(), numbers.end()}, .color = color});
}

bool Parameters3D::remove(std::string_view collection) noexcept {
    return std::erase_if(collections, [collection](const Collection& kept) { return kept.name == collection; }) > 0;
}

const Parameters3D::Collection* Parameters3D::find(std::string_view collection) const noexcept {
    return findCollection(collections, collection);
}

const Parameters3D::Collection* Parameters3D::findCollection(const std::vector<Collection>& collections, std::string_view name) noexcept {
    const auto found = std::ranges::find(collections, name, &Collection::name);
    return found != collections.end() ? &*found : nullptr;
}

const Parameters3D::Value* Parameters3D::findValue(const Collection& collection, std::string_view uniform) noexcept {
    const auto found = std::ranges::find(collection.values, uniform, &Value::name);
    return found != collection.values.end() ? &*found : nullptr;
}

std::optional<std::string_view> Parameters3D::findBase(const Place& place, std::string_view uniform) noexcept {
    if (place.ofView || !uniform.ends_with(kBeforeSuffix)) {
        return std::nullopt;
    }

    return uniform.substr(0, uniform.size() - kBeforeSuffix.size());
}

const Parameters3D::Value& Parameters3D::getDrawn(std::string_view collection, const Value& now) const noexcept {
    const Collection* drawn = findCollection(drawnCollections, collection);
    const Value* value = drawn != nullptr ? findValue(*drawn, now.name) : nullptr;
    return value != nullptr && value->numbers.size() == now.numbers.size() ? *value : now;
}

// The copy reuses the storage of the last one, so a frame whose collections keep their shape allocates nothing.
void Parameters3D::keepDrawn() {
    drawnCollections = collections;
}

void Parameters3D::forgetDrawn() noexcept {
    drawnCollections.clear();
}

std::optional<Parameters3D::Place> Parameters3D::findPlace(const graphics::Shader::Block& block) noexcept {
    const std::string_view name = block.name;
    if (name.starts_with(kScenePrefix)) {
        return Place{.ofView = false, .collection = name.substr(kScenePrefix.size())};
    }

    if (name.starts_with(kViewPrefix)) {
        return Place{.ofView = true, .collection = name.substr(kViewPrefix.size())};
    }

    return std::nullopt;
}

void Parameters3D::checkSceneName(std::string_view uniform) {
    if (uniform.ends_with(kBeforeSuffix)) {
        throw std::invalid_argument(std::format("The parameter \"{}\" of the scene holds what the frame before drew of \"{}\", which Haylen keeps by itself. Set \"{}\" alone.", uniform, uniform.substr(0, uniform.size() - kBeforeSuffix.size()), uniform.substr(0, uniform.size() - kBeforeSuffix.size())));
    }
}

void Parameters3D::checkMaterialUniform(const graphics::Shader& shader, std::string_view uniform) {
    const graphics::Shader::Uniform* found = shader.findUniform(uniform);
    if (found == nullptr) {
        return;
    }

    if (const std::optional<Place> place = findPlace(shader.getBlocks()[found->block])) {
        throw std::invalid_argument(std::format("The uniform \"{}\" of the shader \"{}\" reads the parameters \"{}\" of the {}, which every material shares. Set it with \"{}\".", uniform, shader.getName(), place->collection, place->ofView ? "view" : "scene", place->ofView ? "camera:updateParameters" : "graphics3d.setParameters"));
    }
}

void Parameters3D::checkMaterialValues(const graphics::Shader& shader, const graphics::ShaderValues& values) {
    for (const graphics::Shader::Uniform& uniform : shader.getUniforms()) {
        if (values.has(uniform.name)) {
            checkMaterialUniform(shader, uniform.name);
        }
    }
}

void Parameters3D::pack(const graphics::Shader& shader, std::size_t block, std::span<std::byte> bytes) const {
    std::ranges::fill(bytes, std::byte{0});
    const std::optional<Place> place = findPlace(shader.getBlocks()[block]);
    const Collection* collection = place ? find(place->collection) : nullptr;
    if (collection == nullptr) {
        return;
    }

    const std::string_view owner = place->ofView ? "view" : "scene";
    for (const graphics::Shader::Uniform& uniform : shader.getUniforms()) {
        if (uniform.block != block) {
            continue;
        }

        const std::optional<std::string_view> base = findBase(*place, uniform.name);
        const std::string_view name = base.value_or(uniform.name);
        const Value* value = findValue(*collection, name);
        if (value == nullptr) {
            throw std::invalid_argument(std::format("The parameters \"{}\" of the {} hold no \"{}\", which the shader \"{}\" reads. Set it with \"{}\".", collection->name, owner, name, shader.getName(), place->ofView ? "camera:updateParameters" : "graphics3d.setParameters"));
        }

        if (base) {
            value = &getDrawn(collection->name, *value);
        }

        const std::size_t expected = graphics::ShaderValues::getCount(uniform);
        const std::span<const float> numbers = value->color && expected == 3 ? std::span<const float>(value->numbers).first(3) : std::span<const float>(value->numbers);
        if (numbers.size() != expected) {
            throw std::invalid_argument(std::format("The uniform \"{}\" of the shader \"{}\" takes {} numbers, but the parameters \"{}\" of the {} give it {}.", uniform.name, shader.getName(), expected, collection->name, owner, numbers.size()));
        }

        graphics::ShaderValues::write(uniform, numbers, bytes);
    }
}

std::uint64_t Parameters3D::digestScene(const graphics::Shader& shader, std::uint64_t digest) const {
    core::Fnv1a<std::uint64_t> hash(digest);
    // clang-format off
    const auto mix = [&hash](const Value& value) {
        for (const float number : value.numbers) {
            hash.mix(std::bit_cast<std::uint32_t>(number));
        }
    };
    // clang-format on
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const std::optional<Place> place = findPlace(blocks[index]);
        const Collection* collection = place && !place->ofView ? find(place->collection) : nullptr;
        if (collection == nullptr) {
            continue;
        }

        std::ranges::for_each(collection->values, mix);
        for (const graphics::Shader::Uniform& uniform : shader.getUniforms()) {
            const std::optional<std::string_view> base = uniform.block == index ? findBase(*place, uniform.name) : std::nullopt;
            const Value* value = base ? findValue(*collection, *base) : nullptr;
            if (value != nullptr) {
                mix(getDrawn(collection->name, *value));
            }
        }
    }

    return hash.getValue();
}

} // namespace haylen::graphics3d
