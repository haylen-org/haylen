#include "haylen/platform/ContractAnswers.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"

namespace haylen::platform {

HaylenCallback ContractAnswers::make(std::function<void(SystemAnswer answer)> function) {
    return core::ContractCallback::make<Answer>([function = std::move(function)](const Answer& value) { function(read(value)); });
}

void ContractAnswers::send(const core::ContractCallback& callback, const SystemAnswer& value) {
    std::vector<HaylenPlatformAnswerRequirement> missing;
    const HaylenPlatformAnswer answer = Answer::toC(write(value, missing));
    callback.invoke(answer.header);
}

std::function<void(SystemAnswer answer)> ContractAnswers::hold(HaylenCallback callback) {
    const auto held = std::make_shared<core::ContractCallback>(callback);
    return [held](SystemAnswer answer) { send(*held, answer); };
}

// The states of both forms share their order, so each one converts to the other as it is.
Answer ContractAnswers::write(const SystemAnswer& value, std::vector<HaylenPlatformAnswerRequirement>& missing) {
    static_assert(static_cast<AnswerState>(SystemAnswer::State::Granted) == AnswerState::Granted && static_cast<AnswerState>(SystemAnswer::State::Prompt) == AnswerState::Prompt);
    static_assert(static_cast<AnswerState>(SystemAnswer::State::Denied) == AnswerState::Denied && static_cast<AnswerState>(SystemAnswer::State::Unsupported) == AnswerState::Unsupported);

    missing.clear();
    missing.reserve(value.missing.size());
    for (const SystemAnswer::Requirement& requirement : value.missing) {
        missing.push_back(AnswerRequirement::toC({.kind = requirement.kind, .name = requirement.name, .file = requirement.file, .snippet = requirement.snippet}));
    }

    return {.state = static_cast<AnswerState>(value.state), .missing = missing, .message = value.message};
}

SystemAnswer ContractAnswers::read(const Answer& value) {
    SystemAnswer answer{.state = static_cast<SystemAnswer::State>(value.state), .message = std::string(value.message)};
    answer.missing.reserve(value.missing.size());
    for (const HaylenPlatformAnswerRequirement& entry : value.missing) {
        const AnswerRequirement requirement = AnswerRequirement::fromC(entry);
        answer.missing.push_back({.kind = std::string(requirement.kind), .name = std::string(requirement.name), .file = std::string(requirement.file), .snippet = std::string(requirement.snippet)});
    }

    return answer;
}

} // namespace haylen::platform
