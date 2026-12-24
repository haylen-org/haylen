#include "model/ShaderGraphBuilder.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/ProceduralFunctions.hpp"

namespace haylen::tools::model {

ShaderGraphBuilder::Value ShaderGraphBuilder::readCoordinates() {
    return {.lanes = 2, .link = {.node = graph.addNode("uv")}};
}

ShaderGraphBuilder::Value ShaderGraphBuilder::readVertexColor() {
    return {.lanes = 4, .link = {.node = graph.addNode("vertexColor")}};
}

ShaderGraphBuilder::Value ShaderGraphBuilder::call(std::string_view function, std::initializer_list<Value> inputs, std::size_t lanes, int octaves) {
    return call(function, std::span(inputs.begin(), inputs.size()), lanes, octaves);
}

ShaderGraphBuilder::Value ShaderGraphBuilder::call(std::string_view function, std::span<const Value> inputs, std::size_t lanes, int octaves) {
    const ProceduralFunctions::Function& called = *ProceduralFunctions::find(function);
    const std::string name = octaves > 0 ? std::format("{}_{}_{}", function, lanes, octaves) : std::format("{}_{}", function, lanes);
    if (functions.insert(name).second) {
        graph.addFunction(name, ProceduralFunctions::write(called, lanes, octaves));
    }

    graphics3d::MaterialGraph3D::NodeOptions options;
    bool isSmooth = called.isSmooth;
    for (std::size_t port = 0; port < inputs.size(); ++port) {
        options.inputs.emplace(ProceduralFunctions::nameInput(port), writeInput(inputs[port], called.countLanes(port, lanes)));
        isSmooth = isSmooth && inputs[port].isSmooth;
    }

    return {.lanes = called.countLanes(lanes), .link = {.node = graph.addNode(name, options)}, .isSmooth = isSmooth};
}

ShaderGraphBuilder::Value ShaderGraphBuilder::pick(const Value& value, std::size_t first, std::size_t count) {
    if (value.lanes == 1) {
        return value;
    }

    Value made{.lanes = count, .link = value.link, .isSmooth = value.isSmooth};
    if (value.constant) {
        Texel numbers{};
        std::copy_n(value.constant->begin() + static_cast<std::ptrdiff_t>(first), count, numbers.begin());
        made.constant = count == 1 ? Texel{numbers[0], numbers[0], numbers[0], numbers[0]} : numbers;
        return made;
    }

    constexpr std::string_view kNames = "xyzw";
    const std::string_view names = value.link.channels.empty() ? kNames : std::string_view(value.link.channels);
    made.link.channels = std::string(names.substr(first, count));
    return made;
}

ShaderGraphBuilder::Value ShaderGraphBuilder::join(std::initializer_list<Value> parts) {
    return join(std::span(parts.begin(), parts.size()));
}

ShaderGraphBuilder::Value ShaderGraphBuilder::join(std::span<const Value> parts) {
    std::vector<Value> numbers;
    bool isConstant = true;
    bool isSmooth = true;
    for (const Value& part : parts) {
        for (std::size_t lane = 0; lane < part.lanes; ++lane) {
            numbers.push_back(pick(part, lane, 1));
        }

        isConstant = isConstant && part.constant.has_value();
        isSmooth = isSmooth && part.isSmooth;
    }

    if (numbers.size() == 1) {
        return numbers.front();
    }

    if (isConstant) {
        Texel made{};
        for (std::size_t lane = 0; lane < numbers.size(); ++lane) {
            made[lane] = numbers[lane].constant->front();
        }

        return constant(made, numbers.size());
    }

    constexpr std::array<std::string_view, 4> kInputs{"x", "y", "z", "w"};
    graphics3d::MaterialGraph3D::NodeOptions options;
    for (std::size_t lane = 0; lane < numbers.size(); ++lane) {
        options.inputs.emplace(kInputs[lane], writeInput(numbers[lane], 1));
    }

    return {.lanes = numbers.size(), .link = {.node = graph.addNode(std::format("vec{}", numbers.size()), options)}, .isSmooth = isSmooth};
}

std::optional<std::string> ShaderGraphBuilder::addTexture(const core::Json& info, bool isColor) {
    for (const Texture& texture : textures) {
        if (texture.info == info && texture.isColor == isColor) {
            return texture.name;
        }
    }

    if (textures.size() == kMaxTextures) {
        return std::nullopt;
    }

    textures.push_back({.name = std::format("image{}", textures.size()), .info = info, .isColor = isColor});
    const std::string& name = textures.back().name;
    using ValueType = graphics3d::MaterialGraph3D::ValueType;
    graph.addParameter(name, {.type = ValueType::Texture});
    graph.addParameter(name + std::string(gltf::GltfMaterial3D::Shader::kAcross), {.type = ValueType::Vec4});
    graph.addParameter(name + std::string(gltf::GltfMaterial3D::Shader::kDown), {.type = ValueType::Vec4});
    return name;
}

ShaderGraphBuilder::Value ShaderGraphBuilder::readTexture(const std::string& name, const Value& coordinates) {
    const Value texel{.lanes = 4, .link = {.node = graph.addNode("texture", {.inputs = {{"uv", writeInput(coordinates, 2)}}, .texture = name})}};
    if (!std::ranges::find(textures, name, &Texture::name)->isColor) {
        return texel;
    }

    const Value light = call("texture_light", {pick(texel, 0, 3), pick(readParameter(name, gltf::GltfMaterial3D::Shader::kAcross), 3, 1)}, 3);
    return join({light, pick(texel, 3, 1)});
}

ShaderGraphBuilder::Value ShaderGraphBuilder::placeTexture(const std::string& name) {
    return call("texture_place", {readCoordinates(), readParameter(name, gltf::GltfMaterial3D::Shader::kAcross), readParameter(name, gltf::GltfMaterial3D::Shader::kDown)}, 2);
}

ShaderGraphBuilder::Value ShaderGraphBuilder::readNormal(const std::string& name, float strength) {
    return {.lanes = 3, .link = {.node = graph.addNode("normalMap", {.inputs = {{"uv", writeInput(placeTexture(name), 2)}, {"strength", strength}}, .texture = name})}};
}

ShaderGraphBuilder::Value ShaderGraphBuilder::readParameter(const std::string& name, std::string_view end) {
    return {.lanes = 4, .link = {.parameter = name + std::string(end)}};
}

graphics3d::MaterialGraph3D::Input ShaderGraphBuilder::writeInput(const Value& value, std::size_t lanes) {
    if (value.lanes != 1 && value.lanes < lanes) {
        throw std::invalid_argument(std::format("takes {} numbers from a value of {}.", lanes, value.lanes));
    }

    const Value taken = pick(value, 0, lanes);
    if (!taken.constant) {
        return taken.link;
    }

    const auto [x, y, z, w] = *taken.constant;
    switch (lanes) {
    case 2:
        return math::Vec2{x, y};
    case 3:
        return math::Vec3{x, y, z};
    case 4:
        return math::Vec4{x, y, z, w};
    default:
        return x;
    }
}

} // namespace haylen::tools::model
