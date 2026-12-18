#include "platform/ContractAnswers.hpp"

#include <string>
#include <utility>
#include <vector>

#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"

namespace haylen::platform {

HaylenCallback ContractAnswers::make(std::function<void(SystemAnswer answer)> function) {
    return core::ContractCallback::make<Answer>([function = std::move(function)](const Answer& value) { function(read(value)); });
}

// The states of both forms share their order, so each one converts to the other as it is.
void ContractAnswers::send(const core::ContractCallback& callback, const SystemAnswer& value) {
    static_assert(static_cast<AnswerState>(SystemAnswer::State::Granted) == AnswerState::Granted && static_cast<AnswerState>(SystemAnswer::State::Prompt) == AnswerState::Prompt);
    static_assert(static_cast<AnswerState>(SystemAnswer::State::Denied) == AnswerState::Denied && static_cast<AnswerState>(SystemAnswer::State::Unsupported) == AnswerState::Unsupported);

    std::vector<HaylenPlatformAnswerRequirement> missing;
    missing.reserve(value.missing.size());
    for (const SystemAnswer::Requirement& requirement : value.missing) {
        missing.push_back(AnswerRequirement::toC({.kind = requirement.kind, .name = requirement.name, .file = requirement.file, .snippet = requirement.snippet}));
    }

    const HaylenPlatformAnswer answer = Answer::toC({.state = static_cast<AnswerState>(value.state), .missing = missing, .message = value.message});
    callback.invoke(answer.header);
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
