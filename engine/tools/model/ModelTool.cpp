#include "model/ModelTool.hpp"

#include <filesystem>
#include <format>
#include <stdexcept>
#include <vector>

#include "model/CollisionBaker.hpp"
#include "model/FractureBaker.hpp"
#include "model/ModelPreparer.hpp"
#include "model/TextureEncoder.hpp"

namespace haylen::tools::model {

ModelTool::ModelTool(std::ostream& standardOutput, std::ostream& errorOutput) : output(standardOutput), errors(errorOutput) {}

int ModelTool::run(std::span<const std::string> arguments) {
    return common::CommandLine::run(errors, [&] { dispatch(arguments); });
}

void ModelTool::dispatch(std::span<const std::string> arguments) {
    if (arguments.empty()) {
        throw std::invalid_argument("Name a command: \"collision\", \"fracture\", \"prepare\" or \"texture\".");
    }

    const std::string& command = arguments.front();
    common::CommandLine rest(arguments.subspan(1));
    if (command == "collision") {
        runCollision(rest);
    } else if (command == "fracture") {
        runFracture(rest);
    } else if (command == "prepare") {
        runPrepare(rest);
    } else if (command == "texture") {
        runTexture(rest);
    } else {
        throw std::invalid_argument("The command \"" + command + "\" is unknown. The commands are \"collision\", \"fracture\", \"prepare\" and \"texture\".");
    }
}

void ModelTool::runCollision(common::CommandLine& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = arguments.takeOptions<CollisionBaker::Options>();
    arguments.finish();

    for (const CollisionBaker::Split& split : CollisionBaker::bake(app, model, target, options)) {
        output << std::format("Split the collider of the node {} into {} convex hulls.\n", split.node, split.hulls);
    }

    output << std::format("Wrote the hulls into \"{}\".\n", target);
}

void ModelTool::runFracture(common::CommandLine& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string node = arguments.takeOption("node");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = arguments.takeOptions<FractureBaker::Options>();
    arguments.finish();

    const FractureBaker::Result result = FractureBaker::bake(app, model, target, node, options);
    output << std::format("Split the node {} into {} pieces.\n", result.node, result.pieces);
    output << std::format("Wrote the pieces into \"{}\".\n", target);
}

void ModelTool::runPrepare(common::CommandLine& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = arguments.takeOptions<ModelPreparer::Options>();
    const std::vector<double> levels = arguments.takeDecimals("levels");
    arguments.finish();

    const ModelPreparer::Result result = ModelPreparer::prepare(app, model, target, options, levels);
    for (const ModelPreparer::Mesh& mesh : result.meshes) {
        if (!mesh.kept.empty()) {
            output << std::format("Kept the mesh {} as it is, since {}.\n", mesh.mesh, mesh.kept);
            continue;
        }

        const std::string levelsText = mesh.levels == 0 ? "" : std::format(", with {} levels of detail", mesh.levels);
        output << std::format("Prepared the mesh {} from {} to {} vertices and from {} to {} triangles{}.\n", mesh.mesh, mesh.verticesBefore, mesh.vertices, mesh.trianglesBefore, mesh.triangles, levelsText);
    }

    output << std::format("Wrote \"{}\" in {} bytes, which were {}.\n", target, result.bytes, result.bytesBefore);
}

void ModelTool::runTexture(common::CommandLine& arguments) {
    const std::filesystem::path input = arguments.takeOption("input");
    const std::filesystem::path target = arguments.takeOption("output");
    std::vector<TextureEncoder::Format> formats = arguments.takeNames<TextureEncoder::Format>("formats");
    if (formats.empty()) {
        formats.assign(TextureEncoder::kPlain.begin(), TextureEncoder::kPlain.end());
    }

    const auto options = arguments.takeOptions<TextureEncoder::Options>();
    arguments.finish();

    const TextureEncoder::Result result = TextureEncoder::write(input, target, formats, options);
    output << std::format("Wrote the texture of {} by {} pixels in {} with {} levels into \"{}\".\n", result.width, result.height, result.encoding, result.levels, target.generic_string());
}

} // namespace haylen::tools::model
