#include "ui/ContractLanguageProvider.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Utf8.hpp"

namespace haylen::ui {

// The services, the kinds of suggestions and the severities of the contract keep the values of those of the engine, so they cross as they are once they are checked.
ContractLanguageProvider::ContractLanguageProvider(LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities) : client(provider), cancels(capabilities.cancels) {
    for (const std::uint32_t service : capabilities.services) {
        if (service >= kServiceCount) {
            throw std::invalid_argument(std::format("A language provider names the service {}, which code editors do not know. Name suggestions, hover, signature, actions, formatting or diagnostics.", service));
        }

        offered[service] = true;
    }

    triggers.suggestions = core::Utf8::decode(capabilities.suggestionTriggers);
    triggers.signature = core::Utf8::decode(capabilities.signatureTriggers);
}

bool ContractLanguageProvider::offers(Service service) const {
    return offered[static_cast<std::size_t>(service)];
}

LanguageProvider::Triggers ContractLanguageProvider::getTriggers() const {
    return triggers;
}

void ContractLanguageProvider::suggest(const Request& request, Answer<std::vector<Suggestion>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.suggest(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::SuggestionsAnswer>([answer = std::move(answer)](const LanguageProviderClient::SuggestionsAnswer& answered) {
        std::vector<Suggestion> suggestions;
        suggestions.reserve(answered.suggestions.size());
        for (const HaylenUiLanguageProviderSuggestion& given : answered.suggestions) {
            const LanguageProviderClient::Suggestion suggestion = LanguageProviderClient::Suggestion::fromC(given);
            if (suggestion.kind > LanguageProviderClient::SuggestionKind::Snippet) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The suggestion \"{}\" of a language provider has a kind that code editors do not know.", suggestion.label));
            }

            suggestions.push_back({.label = std::string(suggestion.label), .kind = static_cast<SuggestionKind>(suggestion.kind), .detail = std::string(suggestion.detail), .documentation = std::string(suggestion.documentation), .insert = std::string(suggestion.insert)});
        }

        answer(std::move(suggestions));
    }));
    // clang-format on
}

void ContractLanguageProvider::hover(const Request& request, Answer<std::optional<Hover>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.hover(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::HoverAnswer>([answer = std::move(answer)](const LanguageProviderClient::HoverAnswer& answered) {
        if (!answered.found) {
            answer(std::nullopt);
            return;
        }

        answer(Hover{.text = std::string(answered.text), .from = toPosition(answered.from), .to = toPosition(answered.to)});
    }));
    // clang-format on
}

void ContractLanguageProvider::signature(const Request& request, Answer<std::optional<Signature>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.signature(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::SignatureAnswer>([answer = std::move(answer)](const LanguageProviderClient::SignatureAnswer& answered) {
        if (!answered.found) {
            answer(std::nullopt);
            return;
        }

        Signature signature{.label = std::string(answered.label), .active = answered.active, .documentation = std::string(answered.documentation)};
        for (const HaylenString& parameter : answered.parameters) {
            signature.parameters.emplace_back(core::ContractValues::fromC(parameter));
        }

        answer(std::move(signature));
    }));
    // clang-format on
}

void ContractLanguageProvider::findActions(const Request& request, Answer<std::vector<Action>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.findActions(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::ActionsAnswer>([answer = std::move(answer)](const LanguageProviderClient::ActionsAnswer& answered) {
        std::vector<Action> actions;
        actions.reserve(answered.actions.size());
        for (const HaylenUiLanguageProviderAction& given : answered.actions) {
            const LanguageProviderClient::Action action = LanguageProviderClient::Action::fromC(given);
            actions.push_back({.title = std::string(action.title), .edits = readEdits(action.edits)});
        }

        answer(std::move(actions));
    }));
    // clang-format on
}

void ContractLanguageProvider::format(const Request& request, Answer<std::vector<Edit>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.format(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::EditsAnswer>([answer = std::move(answer)](const LanguageProviderClient::EditsAnswer& answered) {
        answer(readEdits(answered.edits));
    }));
    // clang-format on
}

void ContractLanguageProvider::diagnose(const Request& request, Answer<std::vector<Diagnostic>> answer) {
    const std::string text = request.text.getText();
    // clang-format off
    client.diagnose(toContract(request, text), core::ContractCallback::make<LanguageProviderClient::DiagnosticsAnswer>([answer = std::move(answer)](const LanguageProviderClient::DiagnosticsAnswer& answered) {
        std::vector<Diagnostic> diagnostics;
        diagnostics.reserve(answered.diagnostics.size());
        for (const HaylenUiLanguageProviderDiagnostic& given : answered.diagnostics) {
            const LanguageProviderClient::Diagnostic diagnostic = LanguageProviderClient::Diagnostic::fromC(given);
            if (diagnostic.severity > LanguageProviderClient::Severity::Hint) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The diagnostic \"{}\" of a language provider has a severity that code editors do not know.", diagnostic.message));
            }

            diagnostics.push_back({.line = diagnostic.line, .from = diagnostic.from, .to = diagnostic.to, .severity = static_cast<Severity>(diagnostic.severity), .message = std::string(diagnostic.message)});
        }

        answer(std::move(diagnostics));
    }));
    // clang-format on
}

void ContractLanguageProvider::cancel(std::uint64_t id) {
    if (cancels) {
        client.cancel(id);
    }
}

LanguageProviderClient::Request ContractLanguageProvider::toContract(const Request& request, const std::string& text) {
    return {
        .id = request.id,
        .revision = request.revision,
        .document = request.document,
        .language = request.language,
        .text = text,
        .position = {.line = static_cast<std::uint32_t>(request.position.line), .column = static_cast<std::uint32_t>(request.position.column)},
        .end = {.line = static_cast<std::uint32_t>(request.end.line), .column = static_cast<std::uint32_t>(request.end.column)},
        .trigger = request.trigger.value_or(U'\0'),
    };
}

LanguageProvider::Position ContractLanguageProvider::toPosition(const LanguageProviderClient::Position& position) {
    return {.line = position.line, .column = position.column};
}

std::vector<LanguageProvider::Edit> ContractLanguageProvider::readEdits(std::span<const HaylenUiLanguageProviderEdit> edits) {
    std::vector<Edit> read;
    read.reserve(edits.size());
    for (const HaylenUiLanguageProviderEdit& given : edits) {
        const LanguageProviderClient::Edit edit = LanguageProviderClient::Edit::fromC(given);
        read.push_back({.from = toPosition(edit.from), .to = toPosition(edit.to), .text = std::string(edit.text)});
    }

    return read;
}

} // namespace haylen::ui
