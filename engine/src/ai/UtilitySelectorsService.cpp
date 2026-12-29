#include "ai/UtilitySelectorsService.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/ai/AiPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::ai {

// The selectors whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle UtilitySelectorsService::create(HaylenOwner owner, const UtilitySelectorsClient::Options& options) {
    std::erase_if(selectors, [](const auto& entry) { return entry.second.owner.isEnded(); });
    if (!(options.tolerance >= 0.0F && options.tolerance <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The tolerance of a utility selector is from 0 to 1, not {}.", options.tolerance));
    }

    const HaylenHandle handle = next++;
    selectors.emplace(handle, Held{.selector = std::make_unique<UtilitySelector>(), .owner = core::Owners(engine->getKernel()).toLifetime(owner), .tolerance = options.tolerance, .random = math::Random(options.seed), .inputs = {}});
    return handle;
}

void UtilitySelectorsService::release(HaylenHandle selector) {
    static_cast<void>(find(selector));
    selectors.erase(selector);
}

std::uint32_t UtilitySelectorsService::addOption(HaylenHandle selector, std::string_view name, float weight) {
    Held& held = find(selector);
    if (!(weight >= 0.0F && std::isfinite(weight))) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The option \"{}\" of a utility selector needs a weight of 0 or more, not {}.", name, weight));
    }

    const std::size_t index = held.selector->add({.name = std::string(name), .considerations = {}, .weight = weight});
    held.inputs.emplace_back();
    return static_cast<std::uint32_t>(index);
}

std::uint32_t UtilitySelectorsService::addConsideration(HaylenHandle selector, std::uint32_t option, const UtilitySelectorsClient::Consideration& consideration) {
    Held& held = find(selector);
    requireOption(held, selector, option);
    ResponseCurve curve = makeCurve(consideration);
    float& input = held.inputs[option].emplace_back(0.0F);

    try {
        return static_cast<std::uint32_t>(held.selector->addConsideration(option, {.name = std::string(consideration.name), .input = [&input] { return input; }, .minimum = consideration.minimum, .maximum = consideration.maximum, .curve = std::move(curve)}));
    } catch (const std::invalid_argument& error) {
        held.inputs[option].pop_back();
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The consideration \"{}\" of a utility selector is wrong. {}", consideration.name, error.what()));
    }
}

void UtilitySelectorsService::setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) {
    Held& held = find(selector);
    requireOption(held, selector, option);
    std::deque<float>& inputs = held.inputs[option];
    if (consideration >= inputs.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The option {} of the utility selector {} has {} considerations, so it has no consideration {}.", option, selector, inputs.size(), consideration));
    }

    inputs[consideration] = value;
}

float UtilitySelectorsService::score(HaylenHandle selector, std::uint32_t option) {
    Held& held = find(selector);
    requireOption(held, selector, option);
    return held.selector->score(option);
}

UtilitySelectorsClient::Choice UtilitySelectorsService::choose(HaylenHandle selector) {
    Held& held = find(selector);
    const std::optional<UtilitySelector::Choice> choice = held.tolerance > 0.0F ? held.selector->choose({.random = held.random, .tolerance = held.tolerance}) : held.selector->choose();
    if (!choice) {
        return {};
    }

    return {.found = true, .option = static_cast<std::uint32_t>(choice->index), .score = choice->score, .next = nullptr};
}

UtilitySelectorsService::Held& UtilitySelectorsService::find(HaylenHandle selector) {
    const auto found = selectors.find(selector);
    if (found == selectors.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The utility selector {} was released or its owner ended.", selector));
    }

    return found->second;
}

void UtilitySelectorsService::requireOption(const Held& held, HaylenHandle selector, std::uint32_t option) {
    if (option >= held.inputs.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The utility selector {} has {} options, so it has no option {}.", selector, held.inputs.size(), option));
    }
}

ResponseCurve UtilitySelectorsService::makeCurve(const UtilitySelectorsClient::Consideration& consideration) const {
    ResponseCurve curve{.shape = ResponseCurve::Shape::Linear, .slope = consideration.curve.slope, .exponent = consideration.curve.exponent, .shift = consideration.curve.shift, .offset = consideration.curve.offset, .addedShape = {}};
    if (consideration.shape.find('.') != std::string_view::npos) {
        if (!plugin.hasCurveShape(consideration.shape)) {
            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No shape of response curves is named \"{}\". Add the plugin that adds it to the app.", consideration.shape));
        }

        curve.shape = ResponseCurve::Shape::Added;
        curve.addedShape = plugin.findCurveShape(consideration.shape);
        return curve;
    }

    const auto shape = core::EnumNames<ResponseCurve::Shape>::fromName(consideration.shape);
    if (!shape || *shape == ResponseCurve::Shape::Added) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The consideration \"{}\" names the shape \"{}\", while a shape is \"linear\", \"polynomial\", \"logistic\", \"logit\", \"normal\" or the name of a shape that a plugin added, such as \"ballistics.arc\".", consideration.name, consideration.shape));
    }

    curve.shape = *shape;
    return curve;
}

} // namespace haylen::ai
