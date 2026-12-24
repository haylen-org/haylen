#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// A graph of a material of 3D that code builds, the document of a `.materialgraph` file: typed nodes with stable ids, the links between them, the parameters that the material takes, the functions of its own and the groups of nodes that it uses as one. The shader compiler turns the file into a shader package, in the build of the app and in the development server, so the engine writes graphs and never compiles one. Tools and editors make their graphs with it, and the kinds of the nodes, their inputs and their defaults belong to the compiler, which names the node of every mistake that it finds.
class MaterialGraph3D final {
  public:
    // The type of a parameter, and of the values that functions and subgraphs take and give, which are never textures.
    enum class ValueType : std::uint8_t {
        Float,
        Vec2,
        Vec3,
        Vec4,
        Texture,
    };

    // The value of a parameter that the app sets, or the value of a node, of its output with that name for a node of several outputs. One of `node` and `parameter` names where the value comes from, and `channels` picks up to four of its components, such as `rgb`.
    struct Link {
        std::string node{};
        std::string parameter{};
        std::string output{};
        std::string channels{};
    };

    // What an input of a node takes: a number, a vector or a link.
    using Input = std::variant<float, math::Vec2, math::Vec3, math::Vec4, Link>;

    // A parameter of the material with what an editor of materials shows of it.
    struct Parameter {
        ValueType type = ValueType::Float;
        bool color = false;
        std::optional<math::FloatRange> range{};
        std::string unit{};
        std::string group{};
    };

    // A node without an id takes one after its type, such as `multiply2`. The texture names the parameter that a node of a texture reads, the steps are those of a node that marches, the name is that of the input of a subgraph that an `input` node gives, and a subgraph holds the node in place of the graph.
    struct NodeOptions {
        std::string id{};
        std::map<std::string, Input> inputs{};
        std::string texture{};
        std::optional<int> steps{};
        std::string name{};
        std::string subgraph{};
    };

    // Code of the shader language that nodes call by the name of the function.
    struct Function {
        std::map<std::string, ValueType> inputs{};
        ValueType returns = ValueType::Float;
        std::string code{};
    };

    // The values that a group of nodes takes and gives, whose nodes `addNode` adds.
    struct Subgraph {
        std::map<std::string, ValueType> inputs{};
        std::map<std::string, ValueType> outputs{};
    };

    // A mistake that the graph shows before it compiles, with the node it belongs to and the subgraph that holds the node, or none for a mistake of the whole graph.
    struct Problem {
        std::string node{};
        std::string subgraph{};
        std::string message{};
    };

    // The kinds of nodes that end a graph, of which every graph has one.
    static constexpr std::array<std::string_view, 8> kOutputs{"surface", "unlit", "toon", "hair", "particle", "sky", "fog", "post"};
    static constexpr std::string_view kExtension = ".materialgraph";
    // The folder of the content whose sources compile.
    static constexpr std::string_view kFolder = "shaders/";

    MaterialGraph3D();

    // Reads the text of a `.materialgraph` file, whose name the message of a mistake shows. Throws `std::invalid_argument` for text that is no graph.
    [[nodiscard]] static MaterialGraph3D parse(std::string_view text, std::string_view name);

    // The features of 3D that the material draws with, by the names of `Features3D::kFeatures`, so its shader compiles only the variants that they and the app need. Nothing takes every feature that the app keeps. Throws `std::invalid_argument` for a name that is no feature, or a name given twice.
    void setFeatures(const std::optional<std::vector<std::string>>& names);
    [[nodiscard]] std::optional<std::vector<std::string>> getFeatures() const;

    // A name that the graph holds already takes the new value in its place.
    void addParameter(const std::string& name, const Parameter& parameter);
    void addFunction(const std::string& name, const Function& function);

    // Adds an empty group of nodes, and throws for a name that the graph holds already, since its nodes would go with it.
    void addSubgraph(const std::string& name, const Subgraph& subgraph);

    void removeParameter(std::string_view name);
    void removeFunction(std::string_view name);
    void removeSubgraph(std::string_view name);

    // Adds a node of a kind of the compiler, of a function or of a subgraph and returns its id. Throws for an id that another node of the same place has.
    std::string addNode(const std::string& type, const NodeOptions& options);
    std::string addNode(const std::string& type) {
        return addNode(type, NodeOptions{});
    }

    // Takes the node out with every link that reads it.
    void removeNode(std::string_view id, std::string_view subgraph = {});

    void setInput(std::string_view id, const std::string& input, const Input& value, std::string_view subgraph = {});
    // Gives the input its default again.
    void removeInput(std::string_view id, std::string_view input, std::string_view subgraph = {});

    // The graph as the document of its file, whose keys `parameters`, `nodes`, `functions` and `subgraphs` hold everything by name and whose key `features` lists the features of 3D it draws with.
    [[nodiscard]] const core::Json& getDocument() const noexcept {
        return document;
    }

    // The text of its file, which is the same for the same graph in whatever order its parts came.
    [[nodiscard]] std::string getText() const;

    // The mistakes that need no compiler: a link to what the graph lacks, a texture that no parameter gives, wrong channels, nodes that form a cycle and a graph without its one output.
    [[nodiscard]] std::vector<Problem> findProblems() const;

    // Whether the development server, the one place that a graph saves to, is in reach now.
    [[nodiscard]] static bool canSave(const core::Engine& engine);

    // Saves the graph into the content of the app on the machine of the developer, under a path such as `shaders/lava.materialgraph`, through the development server, which compiles it into the package `shaders/lava.shader` and pushes both to the app before `done` hears how it ended, with the failure of a graph that does not compile or was not written, or of a server out of reach. Throws `std::invalid_argument` for a graph with problems or another path, and `std::logic_error` for an app that runs without a development server.
    void save(const core::Engine& engine, std::string_view path, platform::DevelopmentSession::SaveHandler done, core::Lifetime owner = {}) const;

  private:
    static constexpr std::size_t kMaxDepth = 16;

    static void checkName(std::string_view name, std::string_view subject);
    static void checkShape(const core::Json& document, std::string_view name);
    [[nodiscard]] static core::Json writeInput(const Input& value);
    [[nodiscard]] static core::Json writePorts(const std::map<std::string, ValueType>& ports, std::string_view subject);

    [[nodiscard]] core::Json& getNodes(std::string_view subgraph);
    [[nodiscard]] core::Json& getNode(std::string_view id, std::string_view subgraph);
    void remove(std::string_view section, std::string_view name);

    void findNodeProblems(const core::Json& nodes, std::string_view subgraph, std::vector<Problem>& problems) const;
    [[nodiscard]] std::string findLinkProblem(const core::Json& nodes, const core::Json& value) const;
    static void findCycles(const core::Json& nodes, std::string_view subgraph, std::vector<Problem>& problems);

    core::Json document;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::MaterialGraph3D::ValueType> : EnumTable<haylen::graphics3d::MaterialGraph3D::ValueType> {
    static constexpr std::array<Entry, 5> kNames{{{"float", Value::Float}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"vec4", Value::Vec4}, {"texture", Value::Texture}}};
};

} // namespace haylen::core
