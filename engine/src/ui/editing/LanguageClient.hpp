#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/ui/LanguageProvider.hpp"

namespace haylen::ui {

// Asks the provider of the language of a code editor for its services and keeps what it answers. Each service has at most one request that waits, which a newer request of the service or an edit of the text cancels, and an answer counts only while its request still waits, so an answer that arrives late, or twice, or after the editor went away changes nothing.
class LanguageClient final {
  public:
    using Service = LanguageProvider::Service;

    // Follows the provider that answers the language of the editor now, and starts over with nothing asked or answered when it is another one. Returns whether it changed.
    bool follow(std::shared_ptr<LanguageProvider> next);

    [[nodiscard]] bool hasProvider() const noexcept {
        return provider != nullptr;
    }
    [[nodiscard]] bool offers(Service service) const;
    [[nodiscard]] const LanguageProvider::Triggers& getTriggers() const noexcept {
        return triggers;
    }

    // The revision of the text, which grows with every edit and every text that replaced the one shown, cancels every request that waits and drops the answers that name places of the text before it.
    void noteEdit();
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // Asks the provider for a service with a request whose id the UI gave, at the revision of the text, which cancels the request of the service that waits.
    void ask(Service service, LanguageProvider::Request request);
    void cancel(Service service);
    [[nodiscard]] bool isWaiting(Service service) const noexcept;

    // Takes the answer of a service that arrived since the last take.
    [[nodiscard]] std::optional<std::vector<LanguageProvider::Suggestion>> takeSuggestions();
    [[nodiscard]] std::optional<std::optional<LanguageProvider::Hover>> takeHover();
    [[nodiscard]] std::optional<std::optional<LanguageProvider::Signature>> takeSignature();
    [[nodiscard]] std::optional<std::vector<LanguageProvider::Action>> takeActions();
    [[nodiscard]] std::optional<std::vector<LanguageProvider::Edit>> takeFormatting();
    [[nodiscard]] std::optional<std::vector<LanguageProvider::Diagnostic>> takeDiagnostics();

  private:
    static constexpr std::size_t kServiceCount = 6;

    // The request of a service that waits for its answer.
    struct Pending {
        std::uint64_t id = 0;
        bool waiting = false;
    };

    // What the answers reach, which outlives the client while a provider keeps its answer functions.
    struct State {
        std::array<Pending, kServiceCount> pending;
        std::optional<std::vector<LanguageProvider::Suggestion>> suggestions;
        std::optional<std::optional<LanguageProvider::Hover>> hover;
        std::optional<std::optional<LanguageProvider::Signature>> signature;
        std::optional<std::vector<LanguageProvider::Action>> actions;
        std::optional<std::vector<LanguageProvider::Edit>> formatting;
        std::optional<std::vector<LanguageProvider::Diagnostic>> diagnostics;
    };

    template <typename Value> [[nodiscard]] LanguageProvider::Answer<Value> makeAnswer(Service service, std::uint64_t id, std::optional<Value> State::* slot) const;
    void cancelAll();

    [[nodiscard]] static std::size_t getIndex(Service service) noexcept {
        return static_cast<std::size_t>(service);
    }

    std::shared_ptr<LanguageProvider> provider;
    LanguageProvider::Triggers triggers;
    std::shared_ptr<State> state = std::make_shared<State>();
    std::uint64_t revision = 0;
};

} // namespace haylen::ui
