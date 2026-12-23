#include "haylen/3d/procedural/LSystem3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// Draws the text of a system. It looks along its own up axis, turns around its forward axis, pitches around its right axis and rolls around the way it looks.
class LSystem3D::Pen final {
  public:
    Pen(const Options& systemOptions, math::Random& generator) noexcept : options(systemOptions), random(generator) {}

    [[nodiscard]] TreeSkeleton3D draw(std::string_view text) {
        for (const char symbol : text) {
            read(symbol);
        }

        if (!kept.empty()) {
            throw std::invalid_argument("The rules open a bracket \"[\" that no \"]\" closes.");
        }

        return std::move(tree);
    }

  private:
    struct Place {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float step = 0.0F;

        // The node that the wood goes on from, or none before the first step and after a step without wood.
        std::uint32_t node = TreeSkeleton3D::kNoParent;
    };

    void read(char symbol) {
        switch (symbol) {
        case 'F':
            growForward();
            break;
        case 'f':
            place.position += getHeading() * takeStep();
            place.node = TreeSkeleton3D::kNoParent;
            break;
        case '+':
            turn({0.0F, 0.0F, 1.0F}, takeAngle());
            break;
        case '-':
            turn({0.0F, 0.0F, 1.0F}, -takeAngle());
            break;
        case '&':
            turn({1.0F, 0.0F, 0.0F}, takeAngle());
            break;
        case '^':
            turn({1.0F, 0.0F, 0.0F}, -takeAngle());
            break;
        case '\\':
            turn({0.0F, 1.0F, 0.0F}, takeAngle());
            break;
        case '/':
            turn({0.0F, 1.0F, 0.0F}, -takeAngle());
            break;
        case '|':
            turn({0.0F, 0.0F, 1.0F}, math::Math::kPi);
            break;
        case '[':
            kept.push_back(place);
            place.step *= options.lengthScale;
            break;
        case ']':
            if (kept.empty()) {
                throw std::invalid_argument("The rules close a bracket \"]\" that no \"[\" opened.");
            }
            place = kept.back();
            kept.pop_back();
            break;
        case 'L':
            tree.leaves.push_back({getNode(), getHeading()});
            break;
        default:
            break;
        }
    }

    [[nodiscard]] math::Vec3 getHeading() const noexcept {
        return place.rotation.rotate(math::Vec3::up());
    }

    [[nodiscard]] float takeStep() noexcept {
        return options.stepVariation == 0.0F ? place.step : place.step * random.range(1.0F - options.stepVariation, 1.0F + options.stepVariation);
    }

    [[nodiscard]] float takeAngle() noexcept {
        return options.angleVariation == 0.0F ? options.angle : options.angle + random.range(-options.angleVariation, options.angleVariation);
    }

    void turn(math::Vec3 axis, float angle) {
        place.rotation = (place.rotation * math::Quat::fromAxisAngle(axis, angle)).getNormalized();
    }

    [[nodiscard]] std::uint32_t addNode(std::uint32_t parent) {
        if (tree.nodes.size() == TreeSkeleton3D::kMaxNodes) {
            throw std::invalid_argument(std::format("The rules grow more than the {} nodes that a tree holds. Take fewer rounds.", TreeSkeleton3D::kMaxNodes));
        }

        tree.nodes.push_back({.position = place.position, .parent = parent});
        return static_cast<std::uint32_t>(tree.nodes.size() - 1);
    }

    [[nodiscard]] std::uint32_t getNode() {
        if (place.node == TreeSkeleton3D::kNoParent) {
            place.node = addNode(TreeSkeleton3D::kNoParent);
        }
        return place.node;
    }

    void growForward() {
        const std::uint32_t parent = getNode();
        const float length = takeStep();
        bendDown(length);
        place.position += getHeading() * length;
        place.node = addNode(parent);
    }

    // Turns the pen toward the ground by the sine of its angle to it, so wood that stands upright keeps its way.
    void bendDown(float length) {
        const math::Vec3 side = math::Vec3::cross(getHeading(), -math::Vec3::up());
        const float reach = side.getLength();
        if (options.bend == 0.0F || reach < 1e-4F) {
            return;
        }

        place.rotation = (math::Quat::fromAxisAngle(side / reach, options.bend * length * reach) * place.rotation).getNormalized();
    }

    const Options& options;
    math::Random& random;
    Place place{.step = options.step};
    std::vector<Place> kept;
    TreeSkeleton3D tree;
};

std::string LSystem3D::expand(const Options& options, math::Random& random) {
    if (options.rounds < 0 || options.rounds > kMaxRounds) {
        throw std::invalid_argument(std::format("The rounds of an L-system must be from 0 to {}, not {}.", kMaxRounds, options.rounds));
    }

    struct Choice {
        std::vector<const Rule*> rules;
        std::vector<float> weights;
    };
    std::array<Choice, std::numeric_limits<unsigned char>::max() + 1> choices;
    for (const Rule& rule : options.rules) {
        if (!(rule.weight > 0.0F) || !std::isfinite(rule.weight)) {
            throw std::invalid_argument(std::format("The weight of a rule of \"{}\" must be above 0 and finite.", rule.symbol));
        }

        Choice& choice = choices[static_cast<unsigned char>(rule.symbol)];
        choice.rules.push_back(&rule);
        choice.weights.push_back(rule.weight);
    }

    std::string text = options.axiom;
    std::string next;
    for (int round = 0; round < options.rounds; ++round) {
        next.clear();
        for (const char symbol : text) {
            const Choice& choice = choices[static_cast<unsigned char>(symbol)];
            if (choice.rules.empty()) {
                next.push_back(symbol);
            } else {
                next += choice.rules[choice.rules.size() == 1 ? 0 : random.weightedIndex(choice.weights)]->text;
            }

            if (next.size() > kMaxSymbols) {
                throw std::invalid_argument(std::format("The rules of an L-system make a text of more than {} symbols. Take fewer rounds.", kMaxSymbols));
            }
        }
        text.swap(next);
    }

    return text;
}

TreeSkeleton3D LSystem3D::grow(const Options& options, math::Random& random) {
    check(options);
    TreeSkeleton3D tree = Pen(options, random).draw(expand(options, random));
    tree.thicken(options.thickness);
    return tree;
}

void LSystem3D::check(const Options& options) {
    if (!(options.step > 0.0F) || !std::isfinite(options.step)) {
        throw std::invalid_argument("The step of an L-system must be above 0 and finite.");
    }
    if (!(options.lengthScale > 0.0F && options.lengthScale <= 1.0F)) {
        throw std::invalid_argument("The length scale of an L-system must be above 0 and at most 1.");
    }
    if (!(options.stepVariation >= 0.0F && options.stepVariation < 1.0F)) {
        throw std::invalid_argument("The step variation of an L-system must be from 0 to below 1.");
    }
    if (!std::isfinite(options.angle) || !std::isfinite(options.bend) || !std::isfinite(options.angleVariation) || options.angleVariation < 0.0F) {
        throw std::invalid_argument("The angle and the bend of an L-system must be finite, and its angle variation 0 or above.");
    }
}

} // namespace haylen::procedural3d
