#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/MaterialGraph3D.hpp"

namespace haylen::tools::model {

// The nodes of a procedural graph of glTF as functions of the Haylen shader language, which a material graph calls. Each one computes what the painter of the engine computes for the node, so a material that draws the graph shows the colors of its painting.
class ProceduralFunctions final {
  public:
    // How the code of a function computes its result: from its inputs as they are, one component after the other, or from the red, green and blue of a color whose alpha passes through.
    enum class Form : std::uint8_t {
        Whole,
        Lanes,
        Color,
    };

    struct Function {
        std::string_view name;
        Form form = Form::Whole;

        // How many numbers each input takes, and how many the result holds, where `n` is the count that the caller asks for. The code names the inputs `a`, `b` and on.
        std::string_view ports;
        char lanes = 'n';
        std::string_view code;

        // Whether the count that a caller asks for is the one of its widest input, as for the length of a vector.
        bool followsInputs = false;

        // Whether coordinates that go through the function change smoothly, so an image that reads them there picks the right size of its mipmap.
        bool isSmooth = false;

        [[nodiscard]] std::size_t countLanes(std::size_t wanted) const noexcept {
            return lanes == 'n' ? wanted : static_cast<std::size_t>(lanes - '0');
        }
        [[nodiscard]] std::size_t countLanes(std::size_t port, std::size_t wanted) const noexcept {
            return ports[port] == 'n' ? wanted : static_cast<std::size_t>(ports[port] - '0');
        }
    };

    // The function of a name, or null for a node that takes several functions or none.
    [[nodiscard]] static const Function* find(std::string_view name) noexcept;

    // The function for a count of numbers, and for a count of octaves where it sums them, as a function of a material graph.
    [[nodiscard]] static graphics3d::MaterialGraph3D::Function write(const Function& function, std::size_t lanes, int octaves);

    // The name of an input by its place.
    [[nodiscard]] static std::string nameInput(std::size_t port);

    // The type of a value of 1 to 4 numbers.
    [[nodiscard]] static graphics3d::MaterialGraph3D::ValueType getType(std::size_t lanes) noexcept;

  private:
    struct Table;

    // A part of code that several functions share, which stands in their code by its name after a `$`.
    struct Snippet {
        std::string_view name;
        std::string_view code;
    };

    static constexpr std::string_view kLaneNames = "xyzw";

    [[nodiscard]] static std::string writeLanes(const Function& function, std::size_t lanes);
    static void replace(std::string& text, std::string_view from, std::string_view to);

    // Writes the lines between `$each` and `$end` once for each of the first lanes, with `$lane` as its name and `$shift` as the first bit of a hash that it reads.
    static void repeatLanes(std::string& text, std::size_t lanes);
    [[nodiscard]] static std::string_view nameType(std::size_t lanes) noexcept;
};

} // namespace haylen::tools::model
