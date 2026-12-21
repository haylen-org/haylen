#include "haylen/ui/LanguageProvider.hpp"

namespace haylen::ui {

LanguageProvider::Triggers LanguageProvider::getTriggers() const {
    return {};
}

// A service that the provider does not offer finds nothing, which the editor never asks for, since it asks only what `offers` names.
void LanguageProvider::suggest(const Request&, Answer<std::vector<Suggestion>> answer) {
    answer({});
}

void LanguageProvider::hover(const Request&, Answer<std::optional<Hover>> answer) {
    answer(std::nullopt);
}

void LanguageProvider::signature(const Request&, Answer<std::optional<Signature>> answer) {
    answer(std::nullopt);
}

void LanguageProvider::findActions(const Request&, Answer<std::vector<Action>> answer) {
    answer({});
}

void LanguageProvider::format(const Request&, Answer<std::vector<Edit>> answer) {
    answer({});
}

void LanguageProvider::diagnose(const Request&, Answer<std::vector<Diagnostic>> answer) {
    answer({});
}

void LanguageProvider::cancel(std::uint64_t) {}

} // namespace haylen::ui
