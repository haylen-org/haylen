#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// Grows a plant from rules that rewrite a text, as a fern or a bush repeats itself at every size. Each round replaces every symbol that has a rule, and a pen then draws the last text. The same rules and generator state always give the same plant, to the bit on every platform.
//
// The pen starts at the origin and points up. These symbols move it, and every other one only takes part in the rules:
//   F  Grows wood one step forward.
//   f  Moves one step forward without wood, so what follows stands apart.
//   + and -  Turn left and right.
//   & and ^  Pitch down and up.
//   \ and /  Roll left and right.
//   |  Turns around.
//   [ and ]  Remember where the pen stands and go back there, around a branch.
//   L  Places a leaf.
class LSystem3D final {
  public:
    // One text that a symbol turns into. A symbol with several rules takes one of them each time, by their weights.
    struct Rule {
        char symbol = 'F';
        std::string text{};
        float weight = 1.0F;
    };

    // The angle of a turn is in radians and the step in meters. A branch in brackets takes steps of the length scale of the ones around it. The variations change each turn by up to that many radians, and each step by up to that share, at random. The bend turns the pen toward the ground, or toward the sky when negative, by up to that many radians for each meter of wood.
    struct Options {
        std::string axiom = "F";
        std::vector<Rule> rules{};
        int rounds = 4;
        float angle = 0.4363323F;
        float step = 0.25F;
        float lengthScale = 1.0F;
        float angleVariation = 0.0F;
        float stepVariation = 0.0F;
        float bend = 0.0F;
        TreeSkeleton3D::Thickness thickness{};
    };

    static constexpr int kMaxRounds = 32;
    static constexpr std::size_t kMaxSymbols = 16777216;

    // The text after every round. Throws `std::invalid_argument` for rounds outside 0 to `kMaxRounds`, a weight that is not above 0 and finite, or a text of more than `kMaxSymbols` symbols.
    [[nodiscard]] static std::string expand(const Options& options, math::Random& random);

    // The plant that the pen draws. Throws `std::invalid_argument` for what `expand` refuses, a step that is not above 0, a scale outside 0 to 1, a variation of the steps outside 0 to 1, a value that is not finite, a bracket without its pair, or wood of more nodes than a tree holds.
    [[nodiscard]] static TreeSkeleton3D grow(const Options& options, math::Random& random);

  private:
    class Pen;

    static void check(const Options& options);
};

} // namespace haylen::procedural3d
