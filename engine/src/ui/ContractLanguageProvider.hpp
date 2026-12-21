#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "haylen/ui/LanguageProvider.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"

namespace haylen::ui {

// The language services that a plugin of any language gives through `haylen.ui.LanguageProvider`, which the code editors ask as they ask a provider of C++. Its capabilities say what it offers, and it hears cancelled requests only when it said that it cancels.
class ContractLanguageProvider final : public LanguageProvider {
  public:
    // Throws `std::invalid_argument` for a service or a trigger that the capabilities cannot name.
    ContractLanguageProvider(LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities);

    [[nodiscard]] bool offers(Service service) const override;
    [[nodiscard]] Triggers getTriggers() const override;

    void suggest(const Request& request, Answer<std::vector<Suggestion>> answer) override;
    void hover(const Request& request, Answer<std::optional<Hover>> answer) override;
    void signature(const Request& request, Answer<std::optional<Signature>> answer) override;
    void findActions(const Request& request, Answer<std::vector<Action>> answer) override;
    void format(const Request& request, Answer<std::vector<Edit>> answer) override;
    void diagnose(const Request& request, Answer<std::vector<Diagnostic>> answer) override;
    void cancel(std::uint64_t id) override;

  private:
    static constexpr std::size_t kServiceCount = 6;

    // The request of the contract over the text of the request, which `text` keeps for the call.
    [[nodiscard]] static LanguageProviderClient::Request toContract(const Request& request, const std::string& text);
    [[nodiscard]] static Position toPosition(const LanguageProviderClient::Position& position);
    [[nodiscard]] static std::vector<Edit> readEdits(std::span<const HaylenUiLanguageProviderEdit> edits);

    LanguageProviderClient client;
    std::array<bool, kServiceCount> offered{};
    Triggers triggers;
    bool cancels = false;
};

} // namespace haylen::ui
