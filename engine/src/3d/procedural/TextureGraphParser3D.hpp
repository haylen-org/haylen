#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "3d/procedural/TextureGraph3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::procedural3d {

// Reads the graphs of `KHR_texture_procedurals` from the JSON of the extension in a document of glTF, with the ports of its nodes as objects by their names and links by name, or as lists with links by place, the two forms that its draft gives. Every failure is an `std::invalid_argument` whose sentence continues the name of the graph, such as `its node 3 names no operation.`.
class TextureGraphParser3D final {
  public:
    // The most that one graph may hold, so a hostile file never makes a graph that takes long to read.
    static constexpr std::size_t kMaxNodes = 1024;
    static constexpr std::size_t kMaxPorts = 64;
    static constexpr std::size_t kMaxDefinitions = 256;
    static constexpr std::size_t kMaxNameLength = 1024;

    // A node type that the file defines itself: the name of the operation, the type of its first output, which tells apart the definitions of one operation, and the graph that computes it, whose inputs hold the values that a node leaves out.
    struct Definition {
        std::string operation{};
        std::optional<TextureGraph3D::Type> type{};
        TextureGraph3D graph{};
    };

    [[nodiscard]] static TextureGraph3D readGraph(const core::Json& extension, std::size_t graph);
    [[nodiscard]] static std::vector<Definition> readDefinitions(const core::Json& extension);

    // The textures of the file that its graphs and definitions name, without those of a graph that the reader refuses, which paints nothing.
    [[nodiscard]] static std::set<std::size_t> findTextures(const core::Json& extension);

  private:
    using Ports = std::vector<TextureGraph3D::Port>;

    [[nodiscard]] static TextureGraph3D readGraphObject(const core::Json& object, const Ports* definedInputs);
    static void collectTextures(const TextureGraph3D& graph, std::set<std::size_t>& textures);

    // The ports under a key, whose links by place name the port of the list that they point at.
    [[nodiscard]] static Ports readPorts(const core::Json& object, std::string_view key, const std::string& owner, const Ports* graphInputs, const std::vector<TextureGraph3D::Node>* nodes);
    [[nodiscard]] static TextureGraph3D::Port readPort(const core::Json& object, std::string name, const std::string& owner, const Ports* graphInputs, const std::vector<TextureGraph3D::Node>* nodes);
    [[nodiscard]] static TextureGraph3D::Value readValue(const core::Json& value, TextureGraph3D::Type type, const std::string& owner);
    [[nodiscard]] static TextureGraph3D::Type readType(const core::Json& object, const std::string& owner);

    // The name of the port that a link gives by its name or by its place in the list.
    [[nodiscard]] static std::string readLink(const core::Json& link, const Ports& ports, const std::string& what, const std::string& owner);

    // The list under a key of the graph, or null for one that it lacks.
    [[nodiscard]] static const core::Json* findList(const core::Json& object, std::string_view key, std::size_t limit);
    [[nodiscard]] static std::string readText(const core::Json& object, std::string_view key);
    static void checkName(std::string_view name);
    [[nodiscard]] static std::optional<std::size_t> readIndex(const core::Json& object, std::string_view key);

    [[noreturn]] static void fail(const std::string& sentence);
};

} // namespace haylen::procedural3d
