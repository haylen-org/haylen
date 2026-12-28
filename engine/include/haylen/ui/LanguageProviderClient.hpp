// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `4ea0c144a9cbb28a35138aa5418944a703902af0584c92a350ee7b997453afbb`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.LanguageProvider`, which calls the table of its provider. A source of the language services of the code editors of a language, such as a client of the Language Server Protocol that a plugin brings: the suggestions that complete the word at the caret, the hint of a word, the signature of a call, the code actions of a selection, the edits that format the text and the diagnostics of the text. The editor asks it only for the services that its capabilities name, each request with an id, the revision of the text and the whole text, and the provider answers each request once through its callback on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one or an edit left behind and drops its answer.
class LanguageProviderClient final {
  public:
    // A service that a provider may offer.
    enum class Service : std::uint32_t {
        Suggestions,
        Hover,
        Signature,
        Actions,
        Formatting,
        Diagnostics,
    };

    // What a suggestion stands for, which sets the mark beside it in the list.
    enum class SuggestionKind : std::uint32_t {
        Text,
        Keyword,
        Function,
        Method,
        Field,
        Variable,
        Constant,
        Module,
        Type,
        Snippet,
    };

    // How much a diagnostic matters, which sets its color: an error, a warning or an information underlines its columns and marks its line, and a hint only shows its message.
    enum class Severity : std::uint32_t {
        Error,
        Warning,
        Information,
        Hint,
    };

    // What a provider offers, which the registry takes with it.
    struct Capabilities {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_CAPABILITIES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Capabilities";

        std::span<const uint32_t> services{};
        std::string_view suggestionTriggers{};
        std::string_view signatureTriggers{};
        bool cancels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderCapabilities toC(const Capabilities& value) noexcept {
            HaylenUiLanguageProviderCapabilities result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.services = value.services.data();
            result.servicesCount = value.services.size();
            result.suggestionTriggers = haylen::core::ContractValues::toC(value.suggestionTriggers);
            result.signatureTriggers = haylen::core::ContractValues::toC(value.signatureTriggers);
            result.cancels = value.cancels;
            return result;
        }
        [[nodiscard]] static Capabilities fromC(const HaylenUiLanguageProviderCapabilities& value) noexcept {
            Capabilities result;
            result.services = value.servicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.services, value.servicesCount);
            result.suggestionTriggers = haylen::core::ContractValues::fromC(value.suggestionTriggers);
            result.signatureTriggers = haylen::core::ContractValues::fromC(value.signatureTriggers);
            result.cancels = value.cancels;
            result.next = value.header.next;
            return result;
        }
    };

    // A place in the text, its line and its column both counted from 1, the column in code points.
    struct Position {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_POSITION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Position";

        std::uint32_t line{};
        std::uint32_t column{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderPosition toC(const Position& value) noexcept {
            HaylenUiLanguageProviderPosition result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.line = value.line;
            result.column = value.column;
            return result;
        }
        [[nodiscard]] static Position fromC(const HaylenUiLanguageProviderPosition& value) noexcept {
            Position result;
            result.line = value.line;
            result.column = value.column;
            result.next = value.header.next;
            return result;
        }
    };

    // What the editor asks about.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Request";

        std::uint64_t id{};
        std::uint64_t revision{};
        std::string_view document{};
        std::string_view language{};
        std::string_view text{};
        LanguageProviderClient::Position position{};
        LanguageProviderClient::Position end{};
        char32_t trigger{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderRequest toC(const Request& value) noexcept {
            HaylenUiLanguageProviderRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.revision = value.revision;
            result.document = haylen::core::ContractValues::toC(value.document);
            result.language = haylen::core::ContractValues::toC(value.language);
            result.text = haylen::core::ContractValues::toC(value.text);
            result.position = LanguageProviderClient::Position::toC(value.position);
            result.end = LanguageProviderClient::Position::toC(value.end);
            result.trigger = value.trigger;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenUiLanguageProviderRequest& value) noexcept {
            Request result;
            result.id = value.id;
            result.revision = value.revision;
            result.document = haylen::core::ContractValues::fromC(value.document);
            result.language = haylen::core::ContractValues::fromC(value.language);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.position = LanguageProviderClient::Position::fromC(value.position);
            result.end = LanguageProviderClient::Position::fromC(value.end);
            result.trigger = value.trigger;
            result.next = value.header.next;
            return result;
        }
    };

    // A suggestion that completes the word at the caret.
    struct Suggestion {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Suggestion";

        std::string_view label{};
        LanguageProviderClient::SuggestionKind kind{};
        std::string_view detail{};
        std::string_view documentation{};
        std::string_view insert{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderSuggestion toC(const Suggestion& value) noexcept {
            HaylenUiLanguageProviderSuggestion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.detail = haylen::core::ContractValues::toC(value.detail);
            result.documentation = haylen::core::ContractValues::toC(value.documentation);
            result.insert = haylen::core::ContractValues::toC(value.insert);
            return result;
        }
        [[nodiscard]] static Suggestion fromC(const HaylenUiLanguageProviderSuggestion& value) noexcept {
            Suggestion result;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kind = static_cast<LanguageProviderClient::SuggestionKind>(value.kind);
            result.detail = haylen::core::ContractValues::fromC(value.detail);
            result.documentation = haylen::core::ContractValues::fromC(value.documentation);
            result.insert = haylen::core::ContractValues::fromC(value.insert);
            result.next = value.header.next;
            return result;
        }
    };

    // An edit of the text of the request it answers, from one place to another.
    struct Edit {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_EDIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Edit";

        LanguageProviderClient::Position from{};
        LanguageProviderClient::Position to{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderEdit toC(const Edit& value) noexcept {
            HaylenUiLanguageProviderEdit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.from = LanguageProviderClient::Position::toC(value.from);
            result.to = LanguageProviderClient::Position::toC(value.to);
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Edit fromC(const HaylenUiLanguageProviderEdit& value) noexcept {
            Edit result;
            result.from = LanguageProviderClient::Position::fromC(value.from);
            result.to = LanguageProviderClient::Position::fromC(value.to);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    // A change that the provider offers for the selection, such as the fix of a diagnostic.
    struct Action {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_ACTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Action";

        std::string_view title{};
        std::span<const HaylenUiLanguageProviderEdit> edits{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderAction toC(const Action& value) noexcept {
            HaylenUiLanguageProviderAction result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.title = haylen::core::ContractValues::toC(value.title);
            result.edits = value.edits.data();
            result.editsCount = value.edits.size();
            return result;
        }
        [[nodiscard]] static Action fromC(const HaylenUiLanguageProviderAction& value) noexcept {
            Action result;
            result.title = haylen::core::ContractValues::fromC(value.title);
            result.edits = value.editsCount == 0 ? std::span<const HaylenUiLanguageProviderEdit>() : std::span<const HaylenUiLanguageProviderEdit>(value.edits, value.editsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A diagnostic of a line over its columns, or of the whole line.
    struct Diagnostic {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_DIAGNOSTIC_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.Diagnostic";

        std::uint32_t line{};
        std::uint32_t from{};
        std::uint32_t to{};
        LanguageProviderClient::Severity severity{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderDiagnostic toC(const Diagnostic& value) noexcept {
            HaylenUiLanguageProviderDiagnostic result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.line = value.line;
            result.from = value.from;
            result.to = value.to;
            result.severity = static_cast<std::uint32_t>(value.severity);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Diagnostic fromC(const HaylenUiLanguageProviderDiagnostic& value) noexcept {
            Diagnostic result;
            result.line = value.line;
            result.from = value.from;
            result.to = value.to;
            result.severity = static_cast<LanguageProviderClient::Severity>(value.severity);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `suggest`.
    struct SuggestionsAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTIONS_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.SuggestionsAnswer";

        std::span<const HaylenUiLanguageProviderSuggestion> suggestions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderSuggestionsAnswer toC(const SuggestionsAnswer& value) noexcept {
            HaylenUiLanguageProviderSuggestionsAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.suggestions = value.suggestions.data();
            result.suggestionsCount = value.suggestions.size();
            return result;
        }
        [[nodiscard]] static SuggestionsAnswer fromC(const HaylenUiLanguageProviderSuggestionsAnswer& value) noexcept {
            SuggestionsAnswer result;
            result.suggestions = value.suggestionsCount == 0 ? std::span<const HaylenUiLanguageProviderSuggestion>() : std::span<const HaylenUiLanguageProviderSuggestion>(value.suggestions, value.suggestionsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `hover`.
    struct HoverAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_HOVER_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.HoverAnswer";

        bool found{};
        std::string_view text{};
        LanguageProviderClient::Position from{};
        LanguageProviderClient::Position to{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderHoverAnswer toC(const HoverAnswer& value) noexcept {
            HaylenUiLanguageProviderHoverAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.text = haylen::core::ContractValues::toC(value.text);
            result.from = LanguageProviderClient::Position::toC(value.from);
            result.to = LanguageProviderClient::Position::toC(value.to);
            return result;
        }
        [[nodiscard]] static HoverAnswer fromC(const HaylenUiLanguageProviderHoverAnswer& value) noexcept {
            HoverAnswer result;
            result.found = value.found;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.from = LanguageProviderClient::Position::fromC(value.from);
            result.to = LanguageProviderClient::Position::fromC(value.to);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `signature`.
    struct SignatureAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_SIGNATURE_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.SignatureAnswer";

        bool found{};
        std::string_view label{};
        std::span<const HaylenString> parameters{};
        std::uint32_t active{};
        std::string_view documentation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderSignatureAnswer toC(const SignatureAnswer& value) noexcept {
            HaylenUiLanguageProviderSignatureAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.parameters = value.parameters.data();
            result.parametersCount = value.parameters.size();
            result.active = value.active;
            result.documentation = haylen::core::ContractValues::toC(value.documentation);
            return result;
        }
        [[nodiscard]] static SignatureAnswer fromC(const HaylenUiLanguageProviderSignatureAnswer& value) noexcept {
            SignatureAnswer result;
            result.found = value.found;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.parameters = value.parametersCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.parameters, value.parametersCount);
            result.active = value.active;
            result.documentation = haylen::core::ContractValues::fromC(value.documentation);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `findActions`.
    struct ActionsAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_ACTIONS_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.ActionsAnswer";

        std::span<const HaylenUiLanguageProviderAction> actions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderActionsAnswer toC(const ActionsAnswer& value) noexcept {
            HaylenUiLanguageProviderActionsAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.actions = value.actions.data();
            result.actionsCount = value.actions.size();
            return result;
        }
        [[nodiscard]] static ActionsAnswer fromC(const HaylenUiLanguageProviderActionsAnswer& value) noexcept {
            ActionsAnswer result;
            result.actions = value.actionsCount == 0 ? std::span<const HaylenUiLanguageProviderAction>() : std::span<const HaylenUiLanguageProviderAction>(value.actions, value.actionsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `format`.
    struct EditsAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_EDITS_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.EditsAnswer";

        std::span<const HaylenUiLanguageProviderEdit> edits{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderEditsAnswer toC(const EditsAnswer& value) noexcept {
            HaylenUiLanguageProviderEditsAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.edits = value.edits.data();
            result.editsCount = value.edits.size();
            return result;
        }
        [[nodiscard]] static EditsAnswer fromC(const HaylenUiLanguageProviderEditsAnswer& value) noexcept {
            EditsAnswer result;
            result.edits = value.editsCount == 0 ? std::span<const HaylenUiLanguageProviderEdit>() : std::span<const HaylenUiLanguageProviderEdit>(value.edits, value.editsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to `diagnose`.
    struct DiagnosticsAnswer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LANGUAGE_PROVIDER_DIAGNOSTICS_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.LanguageProvider.DiagnosticsAnswer";

        std::span<const HaylenUiLanguageProviderDiagnostic> diagnostics{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLanguageProviderDiagnosticsAnswer toC(const DiagnosticsAnswer& value) noexcept {
            HaylenUiLanguageProviderDiagnosticsAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.diagnostics = value.diagnostics.data();
            result.diagnosticsCount = value.diagnostics.size();
            return result;
        }
        [[nodiscard]] static DiagnosticsAnswer fromC(const HaylenUiLanguageProviderDiagnosticsAnswer& value) noexcept {
            DiagnosticsAnswer result;
            result.diagnostics = value.diagnosticsCount == 0 ? std::span<const HaylenUiLanguageProviderDiagnostic>() : std::span<const HaylenUiLanguageProviderDiagnostic>(value.diagnostics, value.diagnosticsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.LanguageProvider";

    LanguageProviderClient() = default;
    explicit LanguageProviderClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiLanguageProviderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        return {};
    }

    void suggest(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->suggest == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no suggestions.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->suggest(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "suggest");
    }

    void hover(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->hover == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no hints.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->hover(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "hover");
    }

    void signature(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->signature == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no signatures.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->signature(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "signature");
    }

    void findActions(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->findActions == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no code actions.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->findActions(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "findActions");
    }

    void format(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->format == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language formats no text.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->format(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "format");
    }

    void diagnose(const LanguageProviderClient::Request& request, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->diagnose == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no diagnostics.");
        }
        const HaylenUiLanguageProviderRequest requestValue = LanguageProviderClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->diagnose(self, &requestValue, done, failure.getError());
        failure.check(code, kName, "diagnose");
    }

    void cancel(std::uint64_t id) const {
        if (table->cancel == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, id, failure.getError());
        failure.check(code, kName, "cancel");
    }

  private:
    const HaylenUiLanguageProviderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::LanguageProviderClient::Service> : EnumTable<haylen::ui::LanguageProviderClient::Service> {
    static constexpr std::array<Entry, 6> kNames{{{"suggestions", Value::Suggestions}, {"hover", Value::Hover}, {"signature", Value::Signature}, {"actions", Value::Actions}, {"formatting", Value::Formatting}, {"diagnostics", Value::Diagnostics}}};
};

template <> struct EnumNames<haylen::ui::LanguageProviderClient::SuggestionKind> : EnumTable<haylen::ui::LanguageProviderClient::SuggestionKind> {
    static constexpr std::array<Entry, 10> kNames{{{"text", Value::Text}, {"keyword", Value::Keyword}, {"function", Value::Function}, {"method", Value::Method}, {"field", Value::Field}, {"variable", Value::Variable}, {"constant", Value::Constant}, {"module", Value::Module}, {"type", Value::Type}, {"snippet", Value::Snippet}}};
};

template <> struct EnumNames<haylen::ui::LanguageProviderClient::Severity> : EnumTable<haylen::ui::LanguageProviderClient::Severity> {
    static constexpr std::array<Entry, 4> kNames{{{"error", Value::Error}, {"warning", Value::Warning}, {"information", Value::Information}, {"hint", Value::Hint}}};
};

} // namespace haylen::core
