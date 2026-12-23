#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/text/Document.hpp"

namespace haylen::ui {

// A source of the language services of code editors: suggestions, hints, signature help, code actions, formatting and diagnostics, such as a parser of the app, a script or a client of the Language Server Protocol that a plugin brings, while the engine itself depends on none. `LanguageProviders` adds it for a language. Each request carries an id, the revision of the text it asks about and a snapshot of the document, which is safe to read on any thread, and the provider answers it once, on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one replaces or that an edit left behind, and drops the answer to a request it cancelled, so an answer never applies to a text it was not made for.
class LanguageProvider {
  public:
    // The services a provider may offer, which the editor asks only of a provider that offers them.
    enum class Service : std::uint8_t {
        Suggestions,
        Hover,
        Signature,
        Actions,
        Formatting,
        Diagnostics,
    };

    // A place in the text: its line and its column, both counted from one, the column in code points.
    struct Position {
        std::size_t line = 1;
        std::size_t column = 1;

        friend bool operator==(const Position&, const Position&) = default;
    };

    // What the editor asks about: the id of the request, the revision of the text, the name of the document and its language, the text, the place of the caret or the start of the selection, the end of the selection, and the character whose typing asked, or nothing when the person asked through a key or a command.
    struct Request {
        std::uint64_t id = 0;
        std::uint64_t revision = 0;
        std::string document;
        std::string language;
        text::Document text;
        Position position;
        Position end;
        std::optional<char32_t> trigger;
    };

    // What a suggestion stands for, which sets the mark beside it in the list.
    enum class SuggestionKind : std::uint8_t {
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

    // A suggestion that completes the word at the caret: the label the list shows and matches what the person types with, what it stands for, a short detail beside it, such as a signature, a documentation that shows next to the list while it is chosen, and the text that replaces the word, the label when it is empty.
    struct Suggestion {
        std::string label;
        SuggestionKind kind = SuggestionKind::Text;
        std::string detail{};
        std::string documentation{};
        std::string insert{};

        friend bool operator==(const Suggestion&, const Suggestion&) = default;
    };

    // A hint about the text at a place, such as the type of a name, over the range it describes.
    struct Hover {
        std::string text;
        Position from{};
        Position to{};

        friend bool operator==(const Hover&, const Hover&) = default;
    };

    // The signature of the call around the caret: its label, the text of each parameter as the label holds it, the parameter that the caret stands in, counted from zero, and its documentation.
    struct Signature {
        std::string label;
        std::vector<std::string> parameters{};
        std::size_t active = 0;
        std::string documentation{};

        friend bool operator==(const Signature&, const Signature&) = default;
    };

    // An edit of the text from one place to another, in the text of the request it answers.
    struct Edit {
        Position from;
        Position to;
        std::string text;

        friend bool operator==(const Edit&, const Edit&) = default;
    };

    // A change that the provider offers for the selection, such as a fix of a diagnostic, with the title the list shows and its edits.
    struct Action {
        std::string title;
        std::vector<Edit> edits;

        friend bool operator==(const Action&, const Action&) = default;
    };

    // How much a diagnostic matters, which sets its color: an error, a warning or an information underlines its columns and marks its line, and a hint only shows its message.
    enum class Severity : std::uint8_t {
        Error,
        Warning,
        Information,
        Hint,
    };

    // A diagnostic of a line, counted from one, over its columns from `from` to `to`, counted from one, or over the whole line at zero, with the message that shows after the line.
    struct Diagnostic {
        std::size_t line = 1;
        std::size_t from = 0;
        std::size_t to = 0;
        Severity severity = Severity::Error;
        std::string message;

        friend bool operator==(const Diagnostic&, const Diagnostic&) = default;
    };

    // The characters whose typing asks for suggestions, such as a dot after a name, and for signature help, such as an opening parenthesis or a comma.
    struct Triggers {
        std::u32string suggestions;
        std::u32string signature;
    };

    // The function a provider answers a request with, once, on the frame thread.
    template <typename Value> using Answer = std::function<void(Value)>;

    LanguageProvider() = default;
    virtual ~LanguageProvider() = default;

    LanguageProvider(const LanguageProvider&) = delete;
    LanguageProvider& operator=(const LanguageProvider&) = delete;

    [[nodiscard]] virtual bool offers(Service service) const = 0;
    [[nodiscard]] virtual Triggers getTriggers() const;

    // Answer the requests of the services that the provider offers, each with what it found, which may be nothing.
    virtual void suggest(const Request& request, Answer<std::vector<Suggestion>> answer);
    virtual void hover(const Request& request, Answer<std::optional<Hover>> answer);
    virtual void signature(const Request& request, Answer<std::optional<Signature>> answer);
    virtual void findActions(const Request& request, Answer<std::vector<Action>> answer);
    virtual void format(const Request& request, Answer<std::vector<Edit>> answer);
    virtual void diagnose(const Request& request, Answer<std::vector<Diagnostic>> answer);

    // Hears that the editor no longer wants the answer to a request, so the provider may stop its work.
    virtual void cancel(std::uint64_t id);
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::LanguageProvider::Service> : EnumTable<ui::LanguageProvider::Service> {
    static constexpr std::array<Entry, 6> kNames{{
        {"suggestions", Value::Suggestions},
        {"hover", Value::Hover},
        {"signature", Value::Signature},
        {"actions", Value::Actions},
        {"formatting", Value::Formatting},
        {"diagnostics", Value::Diagnostics},
    }};
};

template <> struct EnumNames<ui::LanguageProvider::SuggestionKind> : EnumTable<ui::LanguageProvider::SuggestionKind> {
    static constexpr std::array<Entry, 10> kNames{{
        {"text", Value::Text},
        {"keyword", Value::Keyword},
        {"function", Value::Function},
        {"method", Value::Method},
        {"field", Value::Field},
        {"variable", Value::Variable},
        {"constant", Value::Constant},
        {"module", Value::Module},
        {"type", Value::Type},
        {"snippet", Value::Snippet},
    }};
};

template <> struct EnumNames<ui::LanguageProvider::Severity> : EnumTable<ui::LanguageProvider::Severity> {
    static constexpr std::array<Entry, 4> kNames{{
        {"error", Value::Error},
        {"warning", Value::Warning},
        {"information", Value::Information},
        {"hint", Value::Hint},
    }};
};

} // namespace haylen::core
