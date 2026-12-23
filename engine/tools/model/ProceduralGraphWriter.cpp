#include "model/ProceduralGraphWriter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/procedural/TextureOperations3D.hpp"
#include "3d/procedural/TexturePatterns3D.hpp"
#include "model/ProceduralFunctions.hpp"

namespace haylen::tools::model {

// clang-format off
const std::array<ProceduralGraphWriter::Composition, 23> ProceduralGraphWriter::kCompositions{{
    {"convert", &ProceduralGraphWriter::writeConversion},
    {"combine2", &ProceduralGraphWriter::writeCombination},
    {"combine3", &ProceduralGraphWriter::writeCombination},
    {"combine4", &ProceduralGraphWriter::writeCombination},
    {"extract", &ProceduralGraphWriter::writeExtraction},
    {"hsvadjust", &ProceduralGraphWriter::writeHsvAdjustment},
    {"colorcorrect", &ProceduralGraphWriter::writeColorCorrection},
    {"ramp", &ProceduralGraphWriter::writeRamp},
    {"noise2d", &ProceduralGraphWriter::writeNoise},
    {"noise3d", &ProceduralGraphWriter::writeNoise},
    {"fractal2d", &ProceduralGraphWriter::writeFractal},
    {"fractal3d", &ProceduralGraphWriter::writeFractal},
    {"worleynoise2d", &ProceduralGraphWriter::writeScatter},
    {"worleynoise3d", &ProceduralGraphWriter::writeScatter},
    {"unifiednoise2d", &ProceduralGraphWriter::writeUnifiedNoise},
    {"unifiednoise3d", &ProceduralGraphWriter::writeUnifiedNoise},
    {"randomfloat", &ProceduralGraphWriter::writeRandomNumber},
    {"randomcolor", &ProceduralGraphWriter::writeRandomColor},
    {"tiledcircles", &ProceduralGraphWriter::writeTiledShape},
    {"tiledcloverleafs", &ProceduralGraphWriter::writeTiledShape},
    {"tiledhexagons", &ProceduralGraphWriter::writeTiledShape},
    {"image", &ProceduralGraphWriter::writeImage},
    {"tiledimage", &ProceduralGraphWriter::writeImage},
}};
// clang-format on

ProceduralGraphWriter::ProceduralGraphWriter(ShaderGraphBuilder& target, const Program& source, Images textures) : builder(target), program(source), images(std::move(textures)) {}

ProceduralGraphWriter::Value ProceduralGraphWriter::write() {
    if (program.getCoordinates()) {
        made.emplace(Program::kCoordinates, builder.readCoordinates());
    }

    for (const Step& step : program.getSteps()) {
        try {
            std::vector<Value> in;
            in.reserve(step.inputs.size());
            for (const Program::Operand& input : step.inputs) {
                in.push_back(readOperand(input));
            }

            made.emplace(step.target, resize(writeStep(step, in), step.lanes, {}));
        } catch (const std::invalid_argument& failure) {
            throw std::invalid_argument(std::format("{} {}", step.owner, failure.what()));
        }
    }

    return readOperand(program.getAnswer());
}

ProceduralGraphWriter::Value ProceduralGraphWriter::readOperand(const Program::Operand& operand) const {
    if (!operand.shared) {
        return made.at(operand.place);
    }

    const Texel& numbers = program.getConstant(operand.place);
    if (!std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); })) {
        throw std::invalid_argument("takes a value that is no number, such as the result of a division by zero.");
    }

    return ShaderGraphBuilder::constant(numbers, operand.lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeStep(const Step& step, Values in) {
    const std::string_view name = step.operation->name;
    if (const auto found = std::ranges::find(kCompositions, name, &Composition::operation); found != kCompositions.end()) {
        return (this->*found->write)(step, in);
    }

    const ProceduralFunctions::Function* const function = ProceduralFunctions::find(name);
    if (function == nullptr) {
        throw std::invalid_argument(std::format("is a \"{}\", which no shader computes.", name));
    }

    if (function->form == ProceduralFunctions::Form::Color) {
        return recolor(name, in, step.lanes);
    }

    if (function->followsInputs) {
        const std::size_t lanes = std::ranges::max(step.inputs, {}, &Program::Operand::lanes).lanes;
        return builder.call(name, in, lanes);
    }

    return builder.call(name, in, step.lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeConversion(const Step& step, Values in) {
    return resize(in.front(), step.lanes, {0.0F, 0.0F, 0.0F, 1.0F});
}

// The numbers of every input follow each other.
ProceduralGraphWriter::Value ProceduralGraphWriter::writeCombination(const Step& step, Values in) {
    if (step.operation->name != "combine2") {
        const std::size_t count = std::min(step.lanes, step.operation->name == "combine3" ? std::size_t{3} : std::size_t{4});
        return builder.join(in.first(count));
    }

    const std::size_t split = step.inputs.front().lanes;
    if (split >= step.lanes) {
        return in.front();
    }

    const Value rest = resize(in[1], step.lanes - split, {});
    std::vector<Value> parts(in.front().lanes > 1 ? 1 : split, in.front());
    parts.insert(parts.end(), rest.lanes > 1 ? 1 : step.lanes - split, rest);
    return builder.join(parts);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeExtraction(const Step& step, Values in) {
    const auto lane = static_cast<std::size_t>(std::clamp(readWhole(step, in, 1), 0, 3));
    const Value& value = in.front();
    return value.lanes > 1 && lane >= value.lanes ? ShaderGraphBuilder::constant(0.0F) : ShaderGraphBuilder::pick(value, lane, 1);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeHsvAdjustment(const Step& step, Values in) {
    const Value color = recolor("hsv_shift", {recolor("rgbtohsv", {in[0]}, step.lanes), in[1]}, step.lanes);
    return recolor("hsvtorgb", {color}, step.lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeColorCorrection(const Step& step, Values in) {
    const Value turn = builder.join({in[1], ShaderGraphBuilder::constant(1.0F), ShaderGraphBuilder::constant(1.0F)});
    const Value shifted = recolor("hsv_shift", {recolor("rgbtohsv", {in[0]}, step.lanes), turn}, step.lanes);
    const Value weights = ShaderGraphBuilder::constant(procedural3d::TextureOperations3D::kLightWeights, 3);
    const Value saturated = recolor("saturate", {recolor("hsvtorgb", {shifted}, step.lanes), in[2], weights}, step.lanes);
    return recolor("color_curve", {saturated, in[3], in[4], in[5], in[6], in[7], in[8]}, step.lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeRamp(const Step& step, Values in) {
    constexpr std::size_t kFirstStop = 4;
    const int stops = std::clamp(readWhole(step, in, 3), 2, 10);
    const Value place = builder.call("ramp_place", {in[0], in[1]}, 1);
    Value color = in[kFirstStop + 1];
    for (std::size_t stop = 1; stop < static_cast<std::size_t>(stops); ++stop) {
        const std::size_t to = kFirstStop + stop * 2;
        color = builder.call("ramp_gradient", {place, in[to - 2], in[to], in[to - 1], in[to + 1], in[2], color, ShaderGraphBuilder::constant(0.0F), ShaderGraphBuilder::constant(1.0F)}, 4);
    }

    return color;
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeNoise(const Step& step, Values in) {
    const Value noise = sumOctaves(in[0], step.operation->name == "noise2d", {}, step.lanes, std::min<std::size_t>(step.lanes, 3), {19.0F, 73.0F, 29.0F, 0.0F});
    return builder.call("add", {builder.call("multiply", {noise, in[1]}, step.lanes), in[2]}, step.lanes);
}

// Two numbers read the noise at two places, as the painter does.
ProceduralGraphWriter::Value ProceduralGraphWriter::writeFractal(const Step& step, Values in) {
    const std::size_t near = step.lanes == 2 ? 1 : std::min<std::size_t>(step.lanes, 3);
    const Value noise = sumOctaves(in[0], step.operation->name == "fractal2d", {.count = readWhole(step, in, 2), .lacunarity = in[3], .diminish = in[4]}, step.lanes, near, {19.0F, 193.0F, 17.0F, 0.0F});
    return builder.call("multiply", {noise, in[1]}, step.lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeScatter(const Step& step, Values in) {
    return scatter(in[0], step.operation->name == "worleynoise2d", in[1], readWhole(step, in, 2) == 1, std::min<std::size_t>(step.lanes, 3));
}

// A jitter apart from 1 turns the coordinates of every kind besides the scattered points, as the painter does.
ProceduralGraphWriter::Value ProceduralGraphWriter::writeUnifiedNoise(const Step& step, Values in) {
    const bool isFlat = step.operation->name == "unifiednoise2d";
    const std::size_t axes = isFlat ? 2 : 3;
    const Value one = ShaderGraphBuilder::constant(1.0F);
    const Value zero = ShaderGraphBuilder::constant(0.0F);
    const Value half = ShaderGraphBuilder::constant(0.5F);
    const Value moved = builder.call("add", {builder.call("multiply", {in[0], in[1]}, axes), in[2]}, axes);
    const Value turn = builder.call("multiply", {builder.call("subtract", {in[3], one}, 1), ShaderGraphBuilder::constant(90000.0F)}, 1);
    const Value turned = isFlat ? builder.call("rotate2d", {moved, turn}, 2) : builder.call("rotate3d", {moved, turn, ShaderGraphBuilder::constant({0.1F, 1.0F, 0.0F, 0.0F}, 3)}, 3);
    Value noise;
    switch (readWhole(step, in, 10)) {
    case 1:
        noise = builder.call(isFlat ? "cellnoise2d" : "cellnoise3d", {turned}, 1);
        break;
    case 2:
        noise = scatter(moved, isFlat, in[3], readWhole(step, in, 11) == 1, 1);
        break;
    case 3:
        noise = sumOctaves(isFlat ? builder.join({moved, turn}) : turned, false, {.count = readWhole(step, in, 7), .lacunarity = in[8], .diminish = in[9]}, 1, 1, {});
        break;
    default:
        noise = builder.call("contrast", {sumOctaves(turned, isFlat, {}, 1, 1, {}), half, one}, 1);
        break;
    }

    return builder.call("range", {noise, zero, one, one, in[4], in[5], in[6]}, 1);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeRandomNumber(const Step& /*step*/, Values in) {
    const Value one = ShaderGraphBuilder::constant(1.0F);
    return builder.call("range", {randomize(in[0], in[3]), ShaderGraphBuilder::constant(0.0F), one, one, in[1], in[2], one}, 1);
}

// The hue, the saturation and the brightness take a random value each, from seeds far from each other.
ProceduralGraphWriter::Value ProceduralGraphWriter::writeRandomColor(const Step& step, Values in) {
    constexpr std::array<float, 3> kSeeds{413.3F, 1522.4F, 1813.8F};
    std::vector<Value> parts;
    for (std::size_t part = 0; part < kSeeds.size(); ++part) {
        const Value seed = builder.call("ceil", {builder.call("add", {in[7], ShaderGraphBuilder::constant(kSeeds[part])}, 1)}, 1);
        parts.push_back(builder.call("mix", {in[2 + part * 2], in[1 + part * 2], randomize(in[0], seed)}, 1));
    }

    parts.push_back(ShaderGraphBuilder::constant(1.0F));
    return recolor("hsvtorgb", {builder.join(parts)}, step.lanes);
}

// Every tile holds a shape in its middle, or a tile of staggered rows one at each of its lower corners and one in the middle of its upper side.
ProceduralGraphWriter::Value ProceduralGraphWriter::writeTiledShape(const Step& step, Values in) {
    using Patterns = procedural3d::TexturePatterns3D;
    const std::string_view name = step.operation->name;
    const std::string_view shape = name == "tiledcircles" ? "circle" : name == "tiledhexagons" ? "hexagon" : "cloverleaf";
    const float rowHeight = shape == "cloverleaf" ? Patterns::kSquareRow : Patterns::kHexagonalRow;
    const Value tiles = builder.call("tiles", {in[0], in[1], in[2]}, 2);
    if (!in[3].constant) {
        throw std::invalid_argument("takes its \"staggered\" from other nodes, while a shader needs one value for the whole surface.");
    }

    if (in[3].constant->front() == 0.0F) {
        return builder.call(shape, {builder.call("tile_middle", {tiles}, 2), ShaderGraphBuilder::constant(0.0F), in[4]}, 1);
    }

    const Value place = builder.call("tile_row", {tiles, ShaderGraphBuilder::constant(rowHeight)}, 2);
    const Value radius = builder.call("multiply", {in[4], ShaderGraphBuilder::constant(0.5F)}, 1);
    const Value left = builder.call(shape, {place, ShaderGraphBuilder::constant(0.0F), radius}, 1);
    const Value right = builder.call(shape, {place, ShaderGraphBuilder::constant({1.0F, 0.0F, 0.0F, 0.0F}, 2), radius}, 1);
    const Value upper = builder.call(shape, {place, ShaderGraphBuilder::constant({0.5F, rowHeight, 0.0F, 0.0F}, 2), radius}, 1);
    return builder.call("max", {builder.call("max", {left, right}, 1), upper}, 1);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::writeImage(const Step& step, Values in) {
    using Edge = procedural3d::TexturePicture3D::Edge;
    if (step.sampling.edgeU == Edge::Constant || step.sampling.edgeV == Edge::Constant) {
        throw std::invalid_argument("shows one color past the edges of its image, which no sampler of a shader does.");
    }

    const Value place = step.operation->name == "tiledimage" ? builder.call("tiledimage", {in[0], in[3], in[4], in[5], in[6]}, 2) : in[0];
    return builder.readTexture(images(program.getTextures()[step.picture], step.sampling, place.isSmooth), place);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::recolor(std::string_view function, std::initializer_list<Value> in, std::size_t lanes) {
    return recolor(function, std::span(in.begin(), in.size()), lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::recolor(std::string_view function, Values in, std::size_t lanes) {
    const Value color = builder.call(function, in, 3);
    return lanes == 4 ? builder.join({color, ShaderGraphBuilder::pick(in.front(), 3, 1)}) : color;
}

ProceduralGraphWriter::Value ProceduralGraphWriter::sumOctaves(const Value& point, bool isFlat, const Octaves& octaves, std::size_t lanes, std::size_t near, const Texel& offset) {
    if (octaves.count == 0) {
        return ShaderGraphBuilder::constant(0.0F);
    }

    const std::string_view function = isFlat ? "gradient_plane" : "gradient_volume";
    const Value sum = builder.call(function, {point, octaves.lacunarity, octaves.diminish}, near, octaves.count);
    if (near == lanes) {
        return sum;
    }

    const std::size_t axes = isFlat ? 2 : 3;
    const Value moved = builder.call("add", {point, ShaderGraphBuilder::constant(offset, axes)}, axes);
    return builder.join({sum, builder.call(function, {moved, octaves.lacunarity, octaves.diminish}, 1, octaves.count)});
}

ProceduralGraphWriter::Value ProceduralGraphWriter::scatter(const Value& point, bool isFlat, const Value& jitter, bool isSolid, std::size_t lanes) {
    if (!isSolid) {
        return builder.call(isFlat ? "distances_plane" : "distances_volume", {point, jitter}, lanes);
    }

    const Value winner = builder.call(isFlat ? "nearest_plane" : "nearest_volume", {point, jitter}, isFlat ? 2 : 3);
    if (lanes == 1) {
        return builder.call(isFlat ? "cellnoise2d" : "cellnoise3d", {winner}, 1);
    }

    return builder.call(isFlat ? "cells_plane" : "cells_volume", {winner}, lanes);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::randomize(const Value& value, const Value& seed) {
    return builder.call("cellnoise2d", {builder.call("random_place", {value, seed}, 2)}, 1);
}

ProceduralGraphWriter::Value ProceduralGraphWriter::resize(const Value& value, std::size_t lanes, const Texel& rest) {
    if (value.lanes == 1 || value.lanes == lanes) {
        return value;
    }

    if (value.lanes > lanes) {
        return ShaderGraphBuilder::pick(value, 0, lanes);
    }

    std::vector<Value> parts{value};
    for (std::size_t lane = value.lanes; lane < lanes; ++lane) {
        parts.push_back(ShaderGraphBuilder::constant(rest[lane]));
    }

    return builder.join(parts);
}

int ProceduralGraphWriter::readWhole(const Step& step, Values in, std::size_t input) {
    if (!in[input].constant) {
        throw std::invalid_argument(std::format("takes its \"{}\" from other nodes, while a shader needs one value for the whole surface.", step.operation->inputs[input].name));
    }

    const float number = std::floor(in[input].constant->front());
    return std::abs(number) < 1e9F ? static_cast<int>(number) : 0;
}

} // namespace haylen::tools::model
