#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Transaction.hpp"
#include "haylen/ui/LanguageProvider.hpp"
#include "text/Editing.hpp"
#include "ui/components/inputs/LanguagePopups.hpp"
#include "ui/editing/LanguageClient.hpp"

namespace haylen::ui {

class Context;

// The language services of a code editor, which the provider of its language answers: the suggestions that complete the word at the caret, which typing a word or a trigger character asks for and the list at the caret shows, the hint of the word under a resting pointer, the signature of the call that a trigger character opens, the code actions of the selection, the formatting of the whole text and the diagnostics, which the editor asks for a moment after the last edit.
class LanguageServices final {
  public:
    using Service = LanguageProvider::Service;

    // The pause after the last edit before the diagnostics are asked for, and the time the pointer rests on a word before its hint is.
    static constexpr double kDiagnoseDelay = 0.3;
    static constexpr double kHoverDelay = 0.5;

    // What the editor shows in a frame: the name of its document, the language its provider answers, and whether the person edits it.
    struct Subject {
        std::string_view document;
        std::string_view language;
        bool editing = false;
    };

    // The boxes that the floating parts point at, in UI coordinates: the main caret and the range that the hint describes.
    struct Anchors {
        math::Rect2D caret;
        math::Rect2D hovered{};
    };

    // Follows the provider of the language, takes the answers that arrived, asks what is due and returns the edits of a formatting that arrived, which the editor takes as one step of undo.
    [[nodiscard]] text::Editing::Result update(Context& context, text::Editing& editing, const Subject& subject, double now);

    // Hears the last character that the person typed, every edit of the text and a text that replaced the one shown.
    void noteTyped(char32_t typed) noexcept {
        typedLast = typed;
    }
    void noteEdit(double now);
    void noteReplaced(double now);

    // Hears the position of the document under the pointer while it rests over the lines, or nothing.
    void notePointer(std::optional<std::size_t> offset, double now);

    // Asks for a service the next time the editor updates, as a key or a command of the app does: suggestions, the hint and the signature at the main caret, the actions of the main selection, the formatting of the text or its diagnostics.
    void ask(Service service) noexcept {
        wanted[static_cast<std::size_t>(service)] = true;
    }

    // The list of choices at the caret, which the editor moves in, accepts from and closes.
    [[nodiscard]] bool isChoosing() const noexcept {
        return popups.isOpen();
    }
    void move(int step) {
        popups.move(step);
    }
    [[nodiscard]] text::Editing::Result accept(text::Editing& editing, double now);

    // Closes the list and the cards.
    void close();

    // Draws the list and the cards, and returns whether the pointer picked a row of the list, which the editor then accepts.
    [[nodiscard]] bool draw(Context& context, const Anchors& anchors);
    [[nodiscard]] bool contains(math::Vec2 point) const noexcept {
        return popups.contains(point);
    }

    // The diagnostics that the provider answered last, sorted by their lines, and whether they changed since the last call.
    [[nodiscard]] const std::vector<LanguageProvider::Diagnostic>& getDiagnostics() const noexcept {
        return diagnostics;
    }
    [[nodiscard]] bool takeDiagnosticsChanged() noexcept {
        return std::exchange(diagnosticsChanged, false);
    }

    // The range of the document that the hint that shows describes.
    [[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> getHoverRange() const noexcept {
        return hover ? std::optional(hoverRange) : std::nullopt;
    }

    // Converts between the offsets of a document and the places that providers name, and throws for a place outside the text, which only a provider that answers for another text names.
    [[nodiscard]] static LanguageProvider::Position toPosition(const text::Document& document, std::size_t offset);
    [[nodiscard]] static std::size_t toOffset(const text::Document& document, const LanguageProvider::Position& position);

    // Whether a character belongs to a word that suggestions complete: a letter, a digit, an underscore or any character past ASCII.
    [[nodiscard]] static bool isWordCharacter(char32_t character) noexcept;

  private:
    static constexpr std::size_t kServiceCount = 6;

    [[nodiscard]] LanguageProvider::Request makeRequest(Context& context, const text::Editing& editing, const Subject& subject, std::size_t from, std::size_t to, std::optional<char32_t> trigger) const;
    void takeAnswers(text::Editing& editing, const Subject& subject, text::Editing::Result& result, double now);
    void followTyping(Context& context, const text::Editing& editing, const Subject& subject);
    void followCaret(const text::Editing& editing, const Subject& subject);
    void serveWanted(Context& context, const text::Editing& editing, const Subject& subject);
    void askDue(Context& context, const text::Editing& editing, const Subject& subject, double now);
    void askSuggestions(Context& context, const text::Editing& editing, const Subject& subject, std::optional<char32_t> trigger);

    // The start of the word that ends at an offset, on its line, and the word itself in the buffer.
    [[nodiscard]] std::size_t findWordStart(const text::Document& document, std::size_t offset);
    [[nodiscard]] std::pair<std::size_t, std::size_t> findWord(const text::Document& document, std::size_t offset);

    // Applies the edits of a provider to the text as one step of undo, with the carets moved with them.
    [[nodiscard]] static text::Editing::Result applyEdits(text::Editing& editing, const std::vector<LanguageProvider::Edit>& edits, text::Transaction::Kind kind, double now);
    void colorSignature();

    LanguageClient client;
    LanguagePopups popups;
    std::array<bool, kServiceCount> wanted{};
    std::optional<char32_t> typedLast;
    std::string lineText;

    // The start of the word that the suggestions complete, the word they were last ranked by, and the start of a word whose suggestions matched nothing, which typing more of it asks for no longer.
    std::optional<std::size_t> suggestFrom;
    std::string shownWord;
    std::optional<std::size_t> declined;

    // The diagnostics, the revision they were asked at, the time of the last edit and whether a command asked for them without the pause.
    std::vector<LanguageProvider::Diagnostic> diagnostics;
    bool diagnosticsChanged = false;
    std::optional<std::uint64_t> diagnosedRevision;
    double editedAt = 0.0;
    bool diagnoseAtOnce = false;

    // Where the pointer rests and since when, the offset whose hint was asked for, and the hint with its range.
    std::optional<std::size_t> restOffset;
    double restStart = 0.0;
    std::optional<std::size_t> hoverAsked;
    std::optional<LanguageProvider::Hover> hover;
    std::pair<std::size_t, std::size_t> hoverRange;

    // The signature of the call at the caret, the line it opened on, and the color of its active parameter.
    std::optional<LanguageProvider::Signature> signature;
    std::size_t signatureLine = 0;
    std::vector<text::ColorRun> signatureColors;
};

} // namespace haylen::ui
