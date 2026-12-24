#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/procedural/TextureGraph3D.hpp"
#include "3d/procedural/TextureGraphParser3D.hpp"
#include "3d/procedural/TextureNoise3D.hpp"
#include "3d/procedural/TextureOperations3D.hpp"
#include "3d/procedural/TexturePicture3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// An output of a texture graph as the steps that compute its value for a batch of texture coordinates. What no coordinate changes is computed once, as the program compiles.
class TextureProgram3D final {
  public:
    using Texel = TextureNoise3D::Texel;

    // The most nodes that a program runs once the node types that the file defines are written out, where each output of a node that separates a value counts as one more, and how deep those types may use each other.
    static constexpr std::size_t kMaxNodes = 4096;
    static constexpr std::size_t kMaxDepth = 8;

    // The place of the coordinates among the values that change from texel to texel.
    static constexpr std::size_t kCoordinates = 0;

    // A value of the program: one that every texel shares, or one of a batch, which the step with that target makes.
    struct Operand {
        std::size_t place = 0;
        std::size_t lanes = 1;
        bool shared = true;
    };

    struct Step {
        const TextureOperations3D::Operation* operation = nullptr;
        std::vector<Operand> inputs{};
        std::size_t target = 0;
        std::size_t lanes = 1;

        // The node that the step computes, as the sentences of a mistake name it, such as `its node 2 "Rust"`.
        std::string owner{};

        // The picture that an image reads.
        std::size_t picture = 0;
        TexturePicture3D::Sampling sampling{};
    };

    // Compiles the output of a name, or the only output of the graph for an empty one. Throws `std::invalid_argument` for a graph that no texture shows, with a sentence that continues the name of the graph, such as `its node 2 reads the position of the surface.`.
    [[nodiscard]] static TextureProgram3D compile(const TextureGraph3D& graph, std::string_view output, std::span<const TextureGraphParser3D::Definition> definitions);

    // The set of texture coordinates that the program reads, or nothing for one color all over.
    [[nodiscard]] std::optional<std::uint32_t> getCoordinates() const noexcept {
        return coordinates;
    }

    // The textures of the file whose images the program reads, in the order that `run` takes their pictures.
    [[nodiscard]] std::span<const std::size_t> getTextures() const noexcept {
        return textures;
    }

    // The work of one texel, where 1 is the sum of two numbers.
    [[nodiscard]] std::uint64_t getWork() const noexcept {
        return work;
    }

    // How many numbers the output holds, from 1 to 4. An output of one number fills every lane.
    [[nodiscard]] std::size_t getLanes() const noexcept {
        return answer.lanes;
    }

    // The steps in the order that they run, each one after those whose values it reads, and the value that the output takes.
    [[nodiscard]] std::span<const Step> getSteps() const noexcept {
        return steps;
    }
    [[nodiscard]] const Operand& getAnswer() const noexcept {
        return answer;
    }

    // A value that every texel shares, by the place of its operand.
    [[nodiscard]] const Texel& getConstant(std::size_t place) const noexcept {
        return constants[place];
    }

    // Computes the output at points that stand next to each other in one row. The memory keeps what one call allocates for the next one.
    void run(std::span<const math::Vec2> points, std::span<const TexturePicture3D* const> pictures, std::vector<Texel>& memory, std::span<Texel> result) const;

  private:
    static constexpr std::size_t kBatch = 256;

    class Compiler;

    TextureProgram3D() = default;

    [[nodiscard]] TextureOperations3D::Argument readOperand(const Operand& operand, std::span<const Texel> memory) const noexcept;

    // The first constant is 0, which stands for the inputs that hold a text or a file.
    std::vector<Texel> constants{Texel{}};
    std::vector<Step> steps{};
    std::vector<std::size_t> textures{};
    std::optional<std::uint32_t> coordinates{};
    std::size_t batches = 1;
    std::uint64_t work = 0;
    Operand answer{};
};

} // namespace haylen::procedural3d
