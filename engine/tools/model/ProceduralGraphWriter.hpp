#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "3d/procedural/TexturePicture3D.hpp"
#include "3d/procedural/TextureProgram3D.hpp"
#include "model/ShaderGraphBuilder.hpp"

namespace haylen::tools::model {

// Writes the program of a procedural graph of glTF as nodes of a material graph, step by step, so the shader compiler makes the surface that the painter of the engine would paint.
class ProceduralGraphWriter final {
  public:
    using Program = procedural3d::TextureProgram3D;
    using Sampling = procedural3d::TexturePicture3D::Sampling;
    using Value = ShaderGraphBuilder::Value;

    // The name of the parameter of the material that shows a texture of the file with the edges and the filter of a node, with smaller sizes for a picture that shows smaller than it is.
    using Images = std::function<std::string(std::size_t texture, const Sampling& sampling, bool hasLevels)>;

    ProceduralGraphWriter(ShaderGraphBuilder& target, const Program& source, Images images);

    // The value of the output. Throws `std::invalid_argument` for a node that no shader computes, with a sentence that names it.
    [[nodiscard]] Value write();

  private:
    using Step = Program::Step;
    using Values = std::span<const Value>;
    using Texel = ShaderGraphBuilder::Texel;

    // A node that takes several functions.
    struct Composition {
        std::string_view operation;
        Value (ProceduralGraphWriter::*write)(const Step& step, Values in);
    };

    // How a gradient noise sums its octaves, where one octave is the noise itself.
    struct Octaves {
        int count = 1;
        Value lacunarity = ShaderGraphBuilder::constant(1.0F);
        Value diminish = ShaderGraphBuilder::constant(1.0F);
    };

    [[nodiscard]] Value writeStep(const Step& step, Values in);
    [[nodiscard]] Value writeConversion(const Step& step, Values in);
    [[nodiscard]] Value writeCombination(const Step& step, Values in);
    [[nodiscard]] Value writeExtraction(const Step& step, Values in);
    [[nodiscard]] Value writeHsvAdjustment(const Step& step, Values in);
    [[nodiscard]] Value writeColorCorrection(const Step& step, Values in);
    [[nodiscard]] Value writeRamp(const Step& step, Values in);
    [[nodiscard]] Value writeNoise(const Step& step, Values in);
    [[nodiscard]] Value writeFractal(const Step& step, Values in);
    [[nodiscard]] Value writeScatter(const Step& step, Values in);
    [[nodiscard]] Value writeUnifiedNoise(const Step& step, Values in);
    [[nodiscard]] Value writeRandomNumber(const Step& step, Values in);
    [[nodiscard]] Value writeRandomColor(const Step& step, Values in);
    [[nodiscard]] Value writeTiledShape(const Step& step, Values in);
    [[nodiscard]] Value writeImage(const Step& step, Values in);

    // A function on the red, the green and the blue of its first input, whose alpha passes through to a result of four numbers.
    [[nodiscard]] Value recolor(std::string_view function, Values in, std::size_t lanes);
    [[nodiscard]] Value recolor(std::string_view function, std::initializer_list<Value> in, std::size_t lanes);

    // Up to three numbers of a gradient noise at one point, followed by one at a point moved by an offset for the numbers past `near`.
    [[nodiscard]] Value sumOctaves(const Value& point, bool isFlat, const Octaves& octaves, std::size_t lanes, std::size_t near, const Texel& offset);
    [[nodiscard]] Value scatter(const Value& point, bool isFlat, const Value& jitter, bool isSolid, std::size_t lanes);
    [[nodiscard]] Value randomize(const Value& value, const Value& seed);

    [[nodiscard]] Value readOperand(const Program::Operand& operand) const;

    // The value with a count of numbers, where those that it lacks take the ones of the rest.
    [[nodiscard]] Value resize(const Value& value, std::size_t lanes, const Texel& rest);

    // The whole number of an input that decides what the node computes, which has to be the same for every pixel.
    [[nodiscard]] static int readWhole(const Step& step, Values in, std::size_t input);

    static const std::array<Composition, 23> kCompositions;

    ShaderGraphBuilder& builder;
    const Program& program;
    Images images;
    std::map<std::size_t, Value> made{};
};

} // namespace haylen::tools::model
