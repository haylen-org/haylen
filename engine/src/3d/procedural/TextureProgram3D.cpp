#include "3d/procedural/TextureProgram3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/procedural/TextureGraph3D.hpp"
#include "3d/procedural/TextureGraphParser3D.hpp"
#include "3d/procedural/TextureOperations3D.hpp"
#include "3d/procedural/TexturePicture3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// Writes the nodes that an output needs into the steps of a program, each one after those that it reads.
class TextureProgram3D::Compiler final {
  public:
    explicit Compiler(std::span<const TextureGraphParser3D::Definition> nodeTypes) noexcept : definitions(nodeTypes) {}

    [[nodiscard]] TextureProgram3D compile(const TextureGraph3D& graph, std::string_view output);

  private:
    using Type = TextureGraph3D::Type;
    using Operations = TextureOperations3D;

    // What feeds an input: numbers, a text or a texture of the file, or nothing.
    struct Source {
        std::optional<Operand> numbers{};
        const TextureGraph3D::Value* data = nullptr;
    };

    using Sources = std::map<std::string, Source, std::less<>>;

    // A graph that is being written, with what feeds its inputs and what its nodes made so far.
    struct Scope {
        const TextureGraph3D& graph;
        const Sources& inputs;
        std::vector<Sources> made{};
        std::size_t depth = 0;
    };

    [[nodiscard]] Sources compileGraph(const TextureGraph3D& graph, const Sources& inputs, std::span<const TextureGraph3D::Port> outputs, std::size_t depth);
    [[nodiscard]] Sources compileNode(const Scope& scope, std::size_t place);
    void countNode();
    [[nodiscard]] Sources expand(const Scope& scope, const TextureGraph3D::Node& node, const TextureGraph3D& definition, const std::string& owner);
    [[nodiscard]] Operand readImage(const Scope& scope, const TextureGraph3D::Node& node, const Operations::Operation& operation, std::vector<Operand> inputs, std::size_t lanes, const std::string& owner);

    [[nodiscard]] Source resolve(const Scope& scope, const TextureGraph3D::Port& port);
    [[nodiscard]] Source findInput(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name);
    [[nodiscard]] Operand readInput(const Scope& scope, const TextureGraph3D::Node& node, const Operations::Input& input, std::size_t lanes, const std::string& owner);
    [[nodiscard]] std::string readText(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name);
    template <typename Choice> [[nodiscard]] Choice readChoice(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name, Choice fallback, const std::string& owner);

    // The set of texture coordinates that a node names by its place.
    [[nodiscard]] std::uint32_t readSet(const Operand& index, std::size_t lanes, const std::string& owner) const;
    [[nodiscard]] Operand readCoordinates(std::uint32_t set);
    [[nodiscard]] Operand addConstant(const Texel& value, std::size_t lanes);
    [[nodiscard]] Operand addStep(const Operations::Operation& operation, std::vector<Operand> inputs, std::size_t lanes, const std::string& owner);
    [[nodiscard]] const Texel& readConstant(const Operand& operand) const noexcept;
    [[nodiscard]] const TextureGraph3D* findDefinition(const TextureGraph3D::Node& node) const noexcept;

    // A node stays open until the nodes that it reads are done.
    enum class Mark : std::uint8_t {
        Unseen,
        Open,
        Done,
    };

    // The nodes that the outputs reach, each one after those that it reads.
    [[nodiscard]] static std::vector<std::size_t> sort(const TextureGraph3D& graph, std::span<const TextureGraph3D::Port> outputs);
    [[nodiscard]] static std::size_t countLanes(const Operations::Input& input, std::size_t lanes) noexcept;
    [[nodiscard]] static std::size_t readLane(const std::string& output, const std::string& owner);
    [[noreturn]] static void fail(const std::string& sentence);

    std::span<const TextureGraphParser3D::Definition> definitions;
    TextureProgram3D program;
    std::size_t nodes = 0;
};

TextureProgram3D TextureProgram3D::compile(const TextureGraph3D& graph, std::string_view output, std::span<const TextureGraphParser3D::Definition> definitions) {
    return Compiler(definitions).compile(graph, output);
}

void TextureProgram3D::run(std::span<const math::Vec2> points, std::span<const TexturePicture3D* const> pictures, std::vector<Texel>& memory, std::span<Texel> result) const {
    memory.resize(batches * kBatch);
    std::vector<TextureOperations3D::Argument> arguments;
    for (std::size_t first = 0; first < points.size(); first += kBatch) {
        const std::size_t count = std::min(kBatch, points.size() - first);
        for (std::size_t texel = 0; texel < count; ++texel) {
            const math::Vec2 point = points[first + texel];
            memory[kCoordinates * kBatch + texel] = {point.x, point.y};
        }

        for (const Step& step : steps) {
            arguments.clear();
            for (const Operand& input : step.inputs) {
                arguments.push_back(readOperand(input, memory));
            }

            const std::span<Texel> target = std::span(memory).subspan(step.target * kBatch, count);
            if (step.operation->kernel != nullptr) {
                step.operation->kernel(arguments, target, step.lanes);
            }

            if (step.operation->role == TextureOperations3D::Role::Image) {
                // The kernel of a tiled image wrote where each texel reads.
                const TextureOperations3D::Argument& read = arguments.front();
                const std::span<const Texel> places = step.operation->kernel != nullptr ? std::span<const Texel>(target) : std::span(read.values, read.shared ? 1 : count);
                const TextureOperations3D::Argument& outside = arguments[2];
                pictures[step.picture]->sample(places, step.sampling, std::span(outside.values, outside.shared ? 1 : count), target);
                if (step.lanes == 1) {
                    for (Texel& texel : target) {
                        texel = {texel[0], texel[0], texel[0], texel[0]};
                    }
                }
            }
        }

        const TextureOperations3D::Argument made = readOperand(answer, memory);
        for (std::size_t texel = 0; texel < count; ++texel) {
            result[first + texel] = made.at(texel);
        }
    }
}

TextureOperations3D::Argument TextureProgram3D::readOperand(const Operand& operand, std::span<const Texel> memory) const noexcept {
    const Texel* const values = operand.shared ? &constants[operand.place] : &memory[operand.place * kBatch];
    return {.values = values, .shared = operand.shared, .lanes = operand.lanes};
}

TextureProgram3D TextureProgram3D::Compiler::compile(const TextureGraph3D& graph, std::string_view output) {
    if (output.empty() && graph.outputs.size() != 1) {
        fail(std::format("it has {} outputs, and the texture names none of them.", graph.outputs.size()));
    }

    const auto found = output.empty() ? graph.outputs.begin() : std::ranges::find(graph.outputs, output, &TextureGraph3D::Port::name);
    if (found == graph.outputs.end()) {
        fail(std::format("it has no output \"{}\".", output));
    }

    // The inputs of the graph hold their values, since nothing outside feeds them.
    const Sources none;
    Sources inputs;
    const Scope outside{.graph = graph, .inputs = none};
    for (const TextureGraph3D::Port& input : graph.inputs) {
        inputs.emplace(input.name, resolve(outside, input));
    }

    const Source made = compileGraph(graph, inputs, std::span(&*found, 1), 0).begin()->second;
    if (!made.numbers) {
        fail("its output holds no numbers.");
    }

    program.answer = *made.numbers;
    return std::move(program);
}

TextureProgram3D::Compiler::Sources TextureProgram3D::Compiler::compileGraph(const TextureGraph3D& graph, const Sources& inputs, std::span<const TextureGraph3D::Port> outputs, std::size_t depth) {
    Scope scope{.graph = graph, .inputs = inputs, .made = std::vector<Sources>(graph.nodes.size()), .depth = depth};
    for (const std::size_t node : sort(graph, outputs)) {
        scope.made[node] = compileNode(scope, node);
    }

    Sources made;
    for (const TextureGraph3D::Port& output : outputs) {
        made.emplace(output.name, resolve(scope, output));
    }

    return made;
}

void TextureProgram3D::Compiler::countNode() {
    if (++nodes > kMaxNodes) {
        fail(std::format("it runs more than {} nodes.", kMaxNodes));
    }
}

TextureProgram3D::Compiler::Sources TextureProgram3D::Compiler::compileNode(const Scope& scope, std::size_t place) {
    countNode();
    const TextureGraph3D::Node& node = scope.graph.nodes[place];
    const std::string owner = node.name.empty() ? std::format("its node {}", place) : std::format("its node {} \"{}\"", place, node.name);
    if (node.outputs.empty()) {
        fail(std::format("{} has no output.", owner));
    }

    if (const TextureGraph3D* definition = findDefinition(node)) {
        return expand(scope, node, *definition, owner);
    }

    const Operations::Operation* const operation = Operations::find(node.operation);
    if (operation == nullptr) {
        const std::string_view reason = Operations::explain(node.operation);
        fail(reason.empty() ? std::format("{} is a \"{}\", which Haylen does not paint.", owner, node.operation) : std::format("{} {}.", owner, reason));
    }

    for (const TextureGraph3D::Port& input : node.inputs) {
        if (std::ranges::find(operation->inputs, input.name, &Operations::Input::name) == operation->inputs.end()) {
            fail(std::format("{} has an input \"{}\", which a \"{}\" does not take.", owner, input.name, node.operation));
        }
    }

    const TextureGraph3D::Port& output = node.outputs.front();
    const std::size_t lanes = TextureGraph3D::countLanes(output.type);
    if (lanes == 0) {
        if (operation->role != Operations::Role::Value) {
            fail(std::format("{} makes no numbers.", owner));
        }

        return {{output.name, findInput(scope, node, operation->inputs.front().name)}};
    }

    std::vector<Operand> inputs;
    inputs.reserve(operation->inputs.size());
    for (const Operations::Input& input : operation->inputs) {
        inputs.push_back(readInput(scope, node, input, lanes, owner));
    }

    switch (operation->role) {
    case Operations::Role::Value:
        inputs.front().lanes = lanes;
        return {{output.name, {.numbers = inputs.front()}}};
    case Operations::Role::Coordinates:
        return {{output.name, {.numbers = readCoordinates(readSet(inputs.front(), lanes, owner))}}};
    case Operations::Role::Separate: {
        Sources lanesByName;
        for (const TextureGraph3D::Port& part : node.outputs) {
            countNode();
            const auto lane = static_cast<float>(readLane(part.name, owner));
            const Operand index = addConstant({lane, lane, lane, lane}, 1);
            lanesByName.emplace(part.name, Source{.numbers = addStep(*Operations::find("extract"), {inputs.front(), index}, 1, owner)});
        }

        return lanesByName;
    }
    case Operations::Role::Compare:
        // A comparison of the type boolean without values of its own answers whether it holds.
        if (output.type == Type::Boolean && !findInput(scope, node, "in1").numbers && !findInput(scope, node, "in2").numbers) {
            inputs[2] = addConstant({1.0F, 1.0F, 1.0F, 1.0F}, 1);
        }

        return {{output.name, {.numbers = addStep(*operation, std::move(inputs), lanes, owner)}}};
    case Operations::Role::Image:
        return {{output.name, {.numbers = readImage(scope, node, *operation, std::move(inputs), lanes, owner)}}};
    case Operations::Role::Compute:
        break;
    }

    return {{output.name, {.numbers = addStep(*operation, std::move(inputs), lanes, owner)}}};
}

// The graph of a node type of the file takes the inputs of the node, and its own values for those that the node leaves out.
TextureProgram3D::Compiler::Sources TextureProgram3D::Compiler::expand(const Scope& scope, const TextureGraph3D::Node& node, const TextureGraph3D& definition, const std::string& owner) {
    if (scope.depth >= kMaxDepth) {
        fail(std::format("{} is a \"{}\", whose definitions use each other more than {} times deep.", owner, node.operation, kMaxDepth));
    }

    const Sources none;
    const Scope outside{.graph = definition, .inputs = none};
    Sources inputs;
    for (const TextureGraph3D::Port& input : definition.inputs) {
        const Source given = findInput(scope, node, input.name);
        inputs.emplace(input.name, given.numbers || given.data != nullptr ? given : resolve(outside, input));
    }

    Sources made = compileGraph(definition, inputs, definition.outputs, scope.depth + 1);
    for (const TextureGraph3D::Port& output : node.outputs) {
        if (made.contains(output.name)) {
            continue;
        }

        // A definition of one output may name it otherwise than the node.
        if (made.size() != 1 || node.outputs.size() != 1) {
            fail(std::format("{} has an output \"{}\", which the definition of \"{}\" lacks.", owner, output.name, node.operation));
        }

        made.emplace(output.name, made.begin()->second);
    }

    return made;
}

TextureProgram3D::Operand TextureProgram3D::Compiler::readImage(const Scope& scope, const TextureGraph3D::Node& node, const Operations::Operation& operation, std::vector<Operand> inputs, std::size_t lanes, const std::string& owner) {
    // A node without a file shows its default value.
    const Source file = findInput(scope, node, "file");
    if (file.data == nullptr || !file.data->texture) {
        return inputs[2];
    }

    const Type type = node.outputs.front().type;
    Step step{.operation = &operation, .inputs = std::move(inputs), .target = program.batches++, .lanes = lanes, .owner = owner};
    step.sampling = {
        .edgeU = readChoice(scope, node, "uaddressmode", TexturePicture3D::Edge::Periodic, owner),
        .edgeV = readChoice(scope, node, "vaddressmode", TexturePicture3D::Edge::Periodic, owner),
        .filter = readChoice(scope, node, "filtertype", TexturePicture3D::Filter::Linear, owner),
        .isColor = type == Type::Color3 || type == Type::Color4,
    };

    const auto found = std::ranges::find(program.textures, *file.data->texture);
    step.picture = static_cast<std::size_t>(found - program.textures.begin());
    if (found == program.textures.end()) {
        program.textures.push_back(*file.data->texture);
    }

    program.work += operation.work;
    program.steps.push_back(std::move(step));
    return {.place = program.steps.back().target, .lanes = lanes, .shared = false};
}

TextureProgram3D::Compiler::Source TextureProgram3D::Compiler::resolve(const Scope& scope, const TextureGraph3D::Port& port) {
    if (port.node) {
        const Sources& made = scope.made[*port.node];
        const auto found = made.find(port.output);
        return found != made.end() ? found->second : Source{};
    }

    if (port.input) {
        const auto found = scope.inputs.find(*port.input);
        return found != scope.inputs.end() ? found->second : Source{};
    }

    if (port.coordinates) {
        return {.numbers = readCoordinates(*port.coordinates)};
    }

    if (!port.value) {
        return {};
    }

    const std::vector<float>& numbers = port.value->numbers;
    if (numbers.empty()) {
        return {.data = &*port.value};
    }

    Texel value{numbers[0], numbers[0], numbers[0], numbers[0]};
    if (numbers.size() > 1) {
        value = {};
        std::ranges::copy(numbers, value.begin());
    }

    return {.numbers = addConstant(value, numbers.size())};
}

TextureProgram3D::Compiler::Source TextureProgram3D::Compiler::findInput(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name) {
    const auto found = std::ranges::find(node.inputs, name, &TextureGraph3D::Port::name);
    return found != node.inputs.end() ? resolve(scope, *found) : Source{};
}

TextureProgram3D::Operand TextureProgram3D::Compiler::readInput(const Scope& scope, const TextureGraph3D::Node& node, const Operations::Input& input, std::size_t lanes, const std::string& owner) {
    using Kind = Operations::Kind;
    if (input.kind == Kind::Text || input.kind == Kind::File) {
        return {};
    }

    const std::size_t wanted = countLanes(input, lanes);
    const Source source = findInput(scope, node, input.name);
    if (!source.numbers) {
        if (input.kind == Kind::Coordinates) {
            return readCoordinates(0);
        }

        if (input.kind == Kind::Position || input.kind == Kind::Normal) {
            fail(std::format("{} {}.", owner, Operations::explain(input.kind == Kind::Position ? "position" : "normal")));
        }

        return addConstant(input.value, input.kind == Kind::Any ? 1 : wanted);
    }

    Operand operand = *source.numbers;
    if (input.kind != Kind::Any && operand.lanes != wanted && operand.lanes != 1) {
        fail(std::format("{} takes {} numbers in its input \"{}\", which gives {}.", owner, wanted, input.name, operand.lanes));
    }

    if (input.kind == Kind::Octaves) {
        const float octaves = operand.shared ? readConstant(operand)[0] : -1.0F;
        if (!(octaves >= 0.0F && octaves <= static_cast<float>(Operations::kMaxOctaves))) {
            fail(std::format("{} sums octaves of noise that are no fixed count up to {}.", owner, Operations::kMaxOctaves));
        }
    }

    return operand;
}

std::string TextureProgram3D::Compiler::readText(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name) {
    const Source source = findInput(scope, node, name);
    return source.data != nullptr ? source.data->text : std::string();
}

template <typename Choice> Choice TextureProgram3D::Compiler::readChoice(const Scope& scope, const TextureGraph3D::Node& node, std::string_view name, Choice fallback, const std::string& owner) {
    const std::string text = readText(scope, node, name);
    if (text.empty()) {
        return fallback;
    }

    const std::optional<Choice> choice = core::EnumNames<Choice>::fromName(text);
    if (!choice) {
        fail(std::format("{} has the \"{}\" \"{}\", which Haylen does not paint.", owner, name, text));
    }

    return *choice;
}

std::uint32_t TextureProgram3D::Compiler::readSet(const Operand& index, std::size_t lanes, const std::string& owner) const {
    constexpr float kLastSet = 255.0F;
    const float set = index.shared ? readConstant(index)[0] : -1.0F;
    if (lanes != 2 || !(set >= 0.0F && set <= kLastSet)) {
        fail(std::format("{} reads texture coordinates that are no two numbers of one set.", owner));
    }

    return static_cast<std::uint32_t>(set);
}

// A texture reads one set of coordinates of the mesh.
TextureProgram3D::Operand TextureProgram3D::Compiler::readCoordinates(std::uint32_t set) {
    if (program.coordinates.value_or(set) != set) {
        fail(std::format("it reads the sets {} and {} of texture coordinates, while a texture reads one.", *program.coordinates, set));
    }

    program.coordinates = set;
    return {.place = kCoordinates, .lanes = 2, .shared = false};
}

TextureProgram3D::Operand TextureProgram3D::Compiler::addConstant(const Texel& value, std::size_t lanes) {
    program.constants.push_back(value);
    return {.place = program.constants.size() - 1, .lanes = lanes, .shared = true};
}

TextureProgram3D::Operand TextureProgram3D::Compiler::addStep(const Operations::Operation& operation, std::vector<Operand> inputs, std::size_t lanes, const std::string& owner) {
    // clang-format off
    const bool shared = std::ranges::all_of(inputs, [](const Operand& input) { return input.shared; });
    // clang-format on
    if (shared) {
        std::vector<Operations::Argument> arguments;
        for (const Operand& input : inputs) {
            arguments.push_back(program.readOperand(input, {}));
        }

        Texel value{};
        operation.kernel(arguments, std::span(&value, 1), lanes);
        return addConstant(value, lanes);
    }

    program.work += operation.work;
    if (operation.octaveWork > 0) {
        const auto octaves = std::ranges::find(operation.inputs, Operations::Kind::Octaves, &Operations::Input::kind);
        const Operand& count = inputs[static_cast<std::size_t>(octaves - operation.inputs.begin())];
        program.work += static_cast<std::uint64_t>(readConstant(count)[0]) * operation.octaveWork;
    }

    const std::size_t target = program.batches++;
    program.steps.push_back({.operation = &operation, .inputs = std::move(inputs), .target = target, .lanes = lanes, .owner = owner});
    return {.place = target, .lanes = lanes, .shared = false};
}

const TextureProgram3D::Texel& TextureProgram3D::Compiler::readConstant(const Operand& operand) const noexcept {
    return program.constants[operand.place];
}

// One operation may have a definition for each type of its result.
const TextureGraph3D* TextureProgram3D::Compiler::findDefinition(const TextureGraph3D::Node& node) const noexcept {
    for (const TextureGraphParser3D::Definition& definition : definitions) {
        if (definition.operation == node.operation && definition.type.value_or(node.outputs.front().type) == node.outputs.front().type) {
            return &definition.graph;
        }
    }

    return nullptr;
}

std::vector<std::size_t> TextureProgram3D::Compiler::sort(const TextureGraph3D& graph, std::span<const TextureGraph3D::Port> outputs) {
    std::vector<Mark> marks(graph.nodes.size(), Mark::Unseen);
    std::vector<std::size_t> order;
    std::vector<std::size_t> open;
    for (const TextureGraph3D::Port& output : outputs) {
        if (output.node) {
            open.push_back(*output.node);
        }
    }

    // The open nodes are those on the way to the node at hand, so one that a node reads while it is open reads its own result.
    while (!open.empty()) {
        const std::size_t node = open.back();
        if (marks[node] != Mark::Unseen) {
            if (marks[node] == Mark::Open) {
                marks[node] = Mark::Done;
                order.push_back(node);
            }

            open.pop_back();
            continue;
        }

        marks[node] = Mark::Open;
        for (const TextureGraph3D::Port& input : graph.nodes[node].inputs) {
            if (!input.node) {
                continue;
            }

            if (marks[*input.node] == Mark::Open) {
                fail(std::format("its node {} reads its own result.", *input.node));
            }

            if (marks[*input.node] == Mark::Unseen) {
                open.push_back(*input.node);
            }
        }
    }

    return order;
}

std::size_t TextureProgram3D::Compiler::countLanes(const Operations::Input& input, std::size_t lanes) noexcept {
    switch (input.kind) {
    case Operations::Kind::Two:
    case Operations::Kind::Coordinates:
        return 2;
    case Operations::Kind::Three:
    case Operations::Kind::Position:
    case Operations::Kind::Normal:
        return 3;
    case Operations::Kind::Four:
        return 4;
    case Operations::Kind::Same:
        return lanes;
    case Operations::Kind::Any:
    case Operations::Kind::One:
    case Operations::Kind::Octaves:
    case Operations::Kind::Text:
    case Operations::Kind::File:
        return 1;
    }

    return 1;
}

// The outputs of a node that takes a value apart end with the letter of their number, such as `outx` or `outr`.
std::size_t TextureProgram3D::Compiler::readLane(const std::string& output, const std::string& owner) {
    constexpr std::string_view kVector = "xyzw";
    constexpr std::string_view kColor = "rgba";
    const char letter = output.empty() ? ' ' : output.back();
    const std::size_t vector = kVector.find(letter);
    const std::size_t lane = vector != std::string_view::npos ? vector : kColor.find(letter);
    if (lane == std::string_view::npos) {
        fail(std::format("{} has an output \"{}\", which names no number of its input.", owner, output));
    }

    return lane;
}

void TextureProgram3D::Compiler::fail(const std::string& sentence) {
    throw std::invalid_argument(sentence);
}

} // namespace haylen::procedural3d
