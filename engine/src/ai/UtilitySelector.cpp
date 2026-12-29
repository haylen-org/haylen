#include "haylen/ai/UtilitySelector.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::ai {

std::size_t UtilitySelector::add(Option option) {
    requireIdle();
    for (const Consideration& consideration : option.considerations) {
        if (!consideration.input || consideration.minimum == consideration.maximum) {
            throw std::invalid_argument("A consideration needs an input and a range with two different ends.");
        }
    }

    options.push_back(std::move(option));
    return options.size() - 1;
}

void UtilitySelector::requireIdle() const {
    if (scoring > 0) {
        throw std::invalid_argument("A utility selector takes no option or consideration while it scores its options. Add it after the choice.");
    }
}

std::size_t UtilitySelector::addConsideration(std::size_t option, Consideration consideration) {
    requireIdle();
    Option& found = options.at(option);
    if (!consideration.input || consideration.minimum == consideration.maximum) {
        throw std::invalid_argument("A consideration needs an input and a range with two different ends.");
    }

    found.considerations.push_back(std::move(consideration));
    return found.considerations.size() - 1;
}

// The compensation raises each factor toward 1 by a share that grows with the factor count, so a product of many good factors stays good.
float UtilitySelector::score(std::size_t index) const {
    const Option& option = options.at(index);
    const Scoring running(scoring);
    const std::size_t count = option.considerations.size();
    const float modification = count > 0 ? 1.0F - 1.0F / static_cast<float>(count) : 0.0F;

    float product = 1.0F;
    for (const Consideration& consideration : option.considerations) {
        const float factor = consideration.curve.evaluate(math::Math::inverseLerp(consideration.minimum, consideration.maximum, consideration.input()));
        if (factor <= 0.0F) {
            return 0.0F;
        }

        product *= factor + (1.0F - factor) * modification * factor;
    }

    return product * option.weight;
}

std::optional<UtilitySelector::Choice> UtilitySelector::choose() const {
    std::optional<Choice> best;
    for (std::size_t index = 0; index < options.size(); ++index) {
        const float value = score(index);
        if (value > 0.0F && (!best || value > best->score)) {
            best = Choice{index, value};
        }
    }

    return best;
}

// The scores take the buffer of the selector while they are in use, so an input that chooses with the same selector again gets a buffer of its own, and a choice that repeats allocates nothing.
std::optional<UtilitySelector::Choice> UtilitySelector::choose(const RandomChoice& choice) {
    std::vector<float> scores = std::exchange(scoreBuffer, {});
    scores.clear();
    float highest = 0.0F;
    for (std::size_t index = 0; index < options.size(); ++index) {
        scores.push_back(score(index));
        highest = std::max(highest, scores.back());
    }

    const float threshold = highest * std::clamp(choice.tolerance, 0.0F, 1.0F);
    for (float& value : scores) {
        value = value > 0.0F && value >= threshold ? value : 0.0F;
    }

    std::optional<Choice> chosen;
    if (std::ranges::any_of(scores, [](float value) { return value > 0.0F; })) {
        const std::size_t index = choice.random.weightedIndex(scores);
        chosen = Choice{index, scores[index]};
    }

    scoreBuffer = std::move(scores);
    return chosen;
}

} // namespace haylen::ai
