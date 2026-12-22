#include "model/ModelTool.hpp"

#include <filesystem>
#include <format>
#include <stdexcept>

#include "model/CollisionBaker.hpp"
#include "model/ExrConverter.hpp"
#include "model/FractureBaker.hpp"

namespace haylen::tools::model {

ModelTool::ModelTool(std::ostream& standardOutput, std::ostream& errorOutput) : output(standardOutput), errors(errorOutput) {}

int ModelTool::run(std::span<const std::string> arguments) {
    return common::CommandLine::run(errors, [&] { dispatch(arguments); });
}

void ModelTool::dispatch(std::span<const std::string> arguments) {
    if (arguments.empty()) {
        throw std::invalid_argument("Name a command: \"collision\", \"fracture\" or \"texture\".");
    }

    const std::string& command = arguments.front();
    common::CommandLine rest(arguments.subspan(1));
    if (command == "collision") {
        runCollision(rest);
    } else if (command == "fracture") {
        runFracture(rest);
    } else if (command == "texture") {
        runTexture(rest);
    } else {
        throw std::invalid_argument("The command \"" + command + "\" is unknown. The commands are \"collision\", \"fracture\" and \"texture\".");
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

void ModelTool::runTexture(common::CommandLine& arguments) {
    const std::filesystem::path input = arguments.takeOption("input");
    const std::filesystem::path target = arguments.takeOption("output");
    arguments.finish();

    const ExrConverter::Result result = ExrConverter::convert(input, target);
    output << std::format("Wrote the texture of {} by {} pixels with {} levels into \"{}\".\n", result.width, result.height, result.levels, target.generic_string());
}

} // namespace haylen::tools::model
