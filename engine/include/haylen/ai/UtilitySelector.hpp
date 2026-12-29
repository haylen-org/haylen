#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "haylen/ai/ResponseCurve.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::ai {

// Utility AI: scores each option by the product of its considerations and picks the best one, such as attacking when the enemy is close and healthy or fleeing when health runs low.
class UtilitySelector final {
  public:
    // The input is mapped from `minimum` and `maximum` to 0 and 1 before the curve.
    struct Consideration {
        std::string name{};
        std::function<float()> input;
        float minimum = 0.0F;
        float maximum = 1.0F;
        ResponseCurve curve{};
    };

    struct Option {
        std::string name{};
        std::vector<Consideration> considerations{};
        float weight = 1.0F;
    };

    struct Choice {
        std::size_t index = 0;
        float score = 0.0F;
    };

    // Returns the index of the option. Throws `std::invalid_argument` when a consideration has no input or an empty range, and while the selector scores, as from an input that it runs, which `addConsideration` refuses too.
    std::size_t add(Option option);
    // Adds a consideration to the option of the index and returns its index in the option. Throws `std::out_of_range` for an index past the options and `std::invalid_argument` for a consideration without an input or with an empty range.
    std::size_t addConsideration(std::size_t option, Consideration consideration);

    // Multiplies the curves of the considerations, makes up for the number of factors so options with many considerations are not punished, and scales by the weight.
    [[nodiscard]] float score(std::size_t index) const;

    // Returns the option with the best score, or nothing when every option scores zero. Earlier options win ties.
    [[nodiscard]] std::optional<Choice> choose() const;

    // How a choice picks at random: the generator, and the share of the best score that an option needs at least to come up, which is clamped to [0, 1].
    struct RandomChoice {
        math::Random& random;
        float tolerance = 0.9F;
    };

    // Picks at random, weighted by score, among the options that score above zero and near the best one, which makes agents less predictable. Nothing is returned when every option scores zero.
    [[nodiscard]] std::optional<Choice> choose(const RandomChoice& choice);

    [[nodiscard]] const std::vector<Option>& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return options.size();
    }

  private:
    // Counts a score for as long as it runs, also when an input fails or scores the selector again.
    class Scoring final {
      public:
        explicit Scoring(int& value) noexcept : count(value) {
            ++count;
        }
        ~Scoring() {
            --count;
        }

        Scoring(const Scoring&) = delete;
        Scoring& operator=(const Scoring&) = delete;

      private:
        int& count;
    };

    void requireIdle() const;

    std::vector<Option> options;
    mutable int scoring = 0;
    std::vector<float> scoreBuffer;
};

} // namespace haylen::ai
