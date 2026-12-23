#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural3d {

// A graph of `KHR_texture_procedurals` whose nodes compute the texels of a texture, as the file gives it: the inputs of the graph with their values, the nodes with the values and the links of their inputs, and the outputs of the graph with the node that feeds each one.
struct TextureGraph3D {
    enum class Type : std::uint8_t {
        Boolean,
        Integer,
        Float,
        Color3,
        Color4,
        Vector2,
        Vector3,
        Vector4,
        String,
        Filename,
    };

    // A value of the file: the numbers of a number, a color or a vector, the text of a string or the place of a texture in the file.
    struct Value {
        std::vector<float> numbers{};
        std::string text{};
        std::optional<std::size_t> texture{};
    };

    // An input of a node or an output of a graph with the one place that feeds it: a value of its own, an input of the graph by its name, an output of a node by the place of the node and the name of the output, which is empty for the only output of a node, or a set of texture coordinates of the mesh.
    struct Port {
        std::string name{};
        Type type = Type::Float;
        std::optional<Value> value{};
        std::optional<std::string> input{};
        std::optional<std::size_t> node{};
        std::string output{};
        std::optional<std::uint32_t> coordinates{};
    };

    // A node has one type for each of its outputs, and every output of a node of several outputs has a name.
    struct Node {
        std::string name{};
        std::string operation{};
        std::vector<Port> inputs{};
        std::vector<Port> outputs{};
    };

    std::string name{};
    std::vector<Port> inputs{};
    std::vector<Port> outputs{};
    std::vector<Node> nodes{};

    // How many numbers a value of a type holds, which is none for a text and a texture.
    [[nodiscard]] static constexpr std::size_t countLanes(Type type) noexcept {
        switch (type) {
        case Type::Boolean:
        case Type::Integer:
        case Type::Float:
            return 1;
        case Type::Vector2:
            return 2;
        case Type::Color3:
        case Type::Vector3:
            return 3;
        case Type::Color4:
        case Type::Vector4:
            return 4;
        case Type::String:
        case Type::Filename:
            return 0;
        }

        return 0;
    }
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::TextureGraph3D::Type> : EnumTable<haylen::procedural3d::TextureGraph3D::Type> {
    static constexpr std::array<Entry, 10> kNames{{{"boolean", Value::Boolean}, {"integer", Value::Integer}, {"float", Value::Float}, {"color3", Value::Color3}, {"color4", Value::Color4}, {"vector2", Value::Vector2}, {"vector3", Value::Vector3}, {"vector4", Value::Vector4}, {"string", Value::String}, {"filename", Value::Filename}}};
};

} // namespace haylen::core
