#include "ui/editing/LanguageClient.hpp"

#include <utility>

namespace haylen::ui {

bool LanguageClient::follow(std::shared_ptr<LanguageProvider> next) {
    if (next == provider) {
        return false;
    }

    cancelAll();
    provider = std::move(next);
    triggers = provider ? provider->getTriggers() : LanguageProvider::Triggers{};
    state = std::make_shared<State>();
    return true;
}

bool LanguageClient::offers(Service service) const {
    return provider && provider->offers(service);
}

// The answers that name places of the text no longer fit it, while suggestions, which name none, still complete the word being typed.
void LanguageClient::noteEdit() {
    ++revision;
    cancelAll();
    state->hover.reset();
    state->signature.reset();
    state->actions.reset();
    state->formatting.reset();
    state->diagnostics.reset();
}

// The request waits before the provider hears it, so an answer that the provider gives in the call counts.
void LanguageClient::ask(Service service, LanguageProvider::Request request) {
    cancel(service);
    request.revision = revision;
    state->pending[getIndex(service)] = {.id = request.id, .waiting = true};
    const std::shared_ptr<LanguageProvider> asked = provider;
    switch (service) {
    case Service::Suggestions:
        asked->suggest(request, makeAnswer(service, request.id, &State::suggestions));
        break;
    case Service::Hover:
        asked->hover(request, makeAnswer(service, request.id, &State::hover));
        break;
    case Service::Signature:
        asked->signature(request, makeAnswer(service, request.id, &State::signature));
        break;
    case Service::Actions:
        asked->findActions(request, makeAnswer(service, request.id, &State::actions));
        break;
    case Service::Formatting:
        asked->format(request, makeAnswer(service, request.id, &State::formatting));
        break;
    case Service::Diagnostics:
        asked->diagnose(request, makeAnswer(service, request.id, &State::diagnostics));
        break;
    }
}

void LanguageClient::cancel(Service service) {
    Pending& pending = state->pending[getIndex(service)];
    if (!pending.waiting) {
        return;
    }

    pending.waiting = false;
    provider->cancel(pending.id);
}

void LanguageClient::cancelAll() {
    for (std::size_t index = 0; index < kServiceCount; ++index) {
        cancel(static_cast<Service>(index));
    }
}

bool LanguageClient::isWaiting(Service service) const noexcept {
    return state->pending[getIndex(service)].waiting;
}

// The answer finds the state through a weak reference, so a provider that keeps it past the editor keeps nothing of the editor alive.
template <typename Value> LanguageProvider::Answer<Value> LanguageClient::makeAnswer(Service service, std::uint64_t id, std::optional<Value> State::* slot) const {
    // clang-format off
    return [held = std::weak_ptr<State>(state), index = getIndex(service), id, slot](Value value) {
        const std::shared_ptr<State> answered = held.lock();
        if (!answered || !answered->pending[index].waiting || answered->pending[index].id != id) {
            return;
        }

        answered->pending[index].waiting = false;
        (*answered).*slot = std::move(value);
    };
    // clang-format on
}

std::optional<std::vector<LanguageProvider::Suggestion>> LanguageClient::takeSuggestions() {
    return std::exchange(state->suggestions, std::nullopt);
}

std::optional<std::optional<LanguageProvider::Hover>> LanguageClient::takeHover() {
    return std::exchange(state->hover, std::nullopt);
}

std::optional<std::optional<LanguageProvider::Signature>> LanguageClient::takeSignature() {
    return std::exchange(state->signature, std::nullopt);
}

std::optional<std::vector<LanguageProvider::Action>> LanguageClient::takeActions() {
    return std::exchange(state->actions, std::nullopt);
}

std::optional<std::vector<LanguageProvider::Edit>> LanguageClient::takeFormatting() {
    return std::exchange(state->formatting, std::nullopt);
}

std::optional<std::vector<LanguageProvider::Diagnostic>> LanguageClient::takeDiagnostics() {
    return std::exchange(state->diagnostics, std::nullopt);
}

} // namespace haylen::ui
