#include "ui/components/inputs/LanguageServices.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

text::Editing::Result LanguageServices::update(Context& context, text::Editing& editing, const Subject& subject, double now) {
    text::Editing::Result result;
    std::shared_ptr<LanguageProvider> provider = subject.language.empty() ? nullptr : context.findLanguageProvider(subject.language);
    if (client.follow(std::move(provider))) {
        close();
        wanted.fill(false);
        declined.reset();
        diagnosedRevision.reset();
        diagnosticsChanged = diagnosticsChanged || !diagnostics.empty();
        diagnostics.clear();
    }

    if (!client.hasProvider()) {
        typedLast.reset();
        wanted.fill(false);
        return result;
    }

    // The editor asks before it takes the answers, so a provider that answers in the call shows its answer in the same frame.
    followTyping(context, editing, subject);
    serveWanted(context, editing, subject);
    askDue(context, editing, subject, now);
    takeAnswers(editing, subject, result, now);
    followCaret(editing, subject);
    return result;
}

// An answer counts only while the editor still wants it: suggestions while the caret stays at the end of their word, and actions while the person edits.
void LanguageServices::takeAnswers(text::Editing& editing, const Subject& subject, text::Editing::Result& result, double now) {
    const text::Document& document = editing.getDocument();
    const std::size_t caret = editing.getSelection().getMain().head;
    if (std::optional<std::vector<LanguageProvider::Suggestion>> answered = client.takeSuggestions()) {
        const bool single = editing.getSelection().size() == 1;
        if (subject.editing && single && suggestFrom && findWordStart(document, caret) == *suggestFrom) {
            shownWord.assign(lineText);
            if (!popups.showSuggestions(std::move(*answered), shownWord)) {
                declined = suggestFrom;
            }
        }
    }

    if (std::optional<std::vector<LanguageProvider::Action>> answered = client.takeActions(); answered && subject.editing && !answered->empty()) {
        static_cast<void>(popups.showActions(std::move(*answered)));
    }

    if (std::optional<std::optional<LanguageProvider::Hover>> answered = client.takeHover()) {
        hover = std::move(*answered);
        if (hover && hover->from != hover->to) {
            hoverRange = {toOffset(document, hover->from), toOffset(document, hover->to)};
        } else if (hover && hoverAsked) {
            hoverRange = findWord(document, *hoverAsked);
        }

        if (hover && hover->text.empty()) {
            hover.reset();
        }
    }

    if (std::optional<std::optional<LanguageProvider::Signature>> answered = client.takeSignature()) {
        signature = subject.editing ? std::move(*answered) : std::nullopt;
        signatureLine = document.getLineOf(caret);
        colorSignature();
    }

    if (std::optional<std::vector<LanguageProvider::Edit>> answered = client.takeFormatting(); answered && !answered->empty()) {
        result.merge(applyEdits(editing, *answered, text::Transaction::Kind::Format, now));
    }

    if (std::optional<std::vector<LanguageProvider::Diagnostic>> answered = client.takeDiagnostics()) {
        std::ranges::stable_sort(*answered, {}, &LanguageProvider::Diagnostic::line);
        diagnosticsChanged = diagnosticsChanged || *answered != diagnostics;
        diagnostics = std::move(*answered);
    }
}

// A trigger character asks for suggestions from the caret and the first characters of a word ask for those that complete it, while any other character closes the list, and the triggers of signatures ask for the signature of the call.
void LanguageServices::followTyping(Context& context, const text::Editing& editing, const Subject& subject) {
    const std::optional<char32_t> typed = std::exchange(typedLast, std::nullopt);
    if (!typed || !subject.editing || editing.getSelection().size() != 1) {
        return;
    }

    const LanguageProvider::Triggers& triggers = client.getTriggers();
    const bool suggestionTrigger = triggers.suggestions.find(*typed) != std::u32string::npos;
    if (client.offers(Service::Suggestions) && suggestionTrigger) {
        askSuggestions(context, editing, subject, typed);
    } else if (client.offers(Service::Suggestions) && isWordCharacter(*typed)) {
        const std::size_t start = findWordStart(editing.getDocument(), editing.getSelection().getMain().head);
        if (!popups.isOpen() && !client.isWaiting(Service::Suggestions) && declined != start) {
            askSuggestions(context, editing, subject, std::nullopt);
        }
    } else {
        popups.close();
        client.cancel(Service::Suggestions);
    }

    if (client.offers(Service::Signature) && triggers.signature.find(*typed) != std::u32string::npos) {
        const std::size_t caret = editing.getSelection().getMain().head;
        client.ask(Service::Signature, makeRequest(context, editing, subject, caret, caret, typed));
    } else if (*typed == U')') {
        signature.reset();
    }
}

// The list follows the word at the caret, ranked again as the word grows or shrinks, and closes once the caret leaves the word, the editing ends or a second caret joins.
void LanguageServices::followCaret(const text::Editing& editing, const Subject& subject) {
    const text::Document& document = editing.getDocument();
    const std::size_t caret = editing.getSelection().getMain().head;
    if (signature && (!subject.editing || document.getLineOf(caret) != signatureLine)) {
        signature.reset();
    }

    if (!popups.isOpen() || popups.isShowingActions()) {
        if (popups.isShowingActions() && !subject.editing) {
            popups.close();
        }

        return;
    }

    if (!subject.editing || editing.getSelection().size() != 1 || findWordStart(document, caret) != suggestFrom) {
        popups.close();
        return;
    }

    if (lineText != shownWord) {
        shownWord.assign(lineText);
        if (!popups.filter(shownWord)) {
            declined = suggestFrom;
        }
    }
}

// What a key or a command asked for runs once the editor has its text of this frame, and the services that need the person to edit wait for the editing.
void LanguageServices::serveWanted(Context& context, const text::Editing& editing, const Subject& subject) {
    const text::Selection::Range& main = editing.getSelection().getMain();
    for (std::size_t index = 0; index < kServiceCount; ++index) {
        if (!std::exchange(wanted[index], false)) {
            continue;
        }

        const auto service = static_cast<Service>(index);
        if (!client.offers(service)) {
            continue;
        }

        switch (service) {
        case Service::Suggestions:
            if (subject.editing && editing.getSelection().size() == 1) {
                declined.reset();
                askSuggestions(context, editing, subject, std::nullopt);
            }
            break;
        case Service::Hover:
            hoverAsked = main.head;
            client.ask(service, makeRequest(context, editing, subject, main.head, main.head, std::nullopt));
            break;
        case Service::Signature:
            client.ask(service, makeRequest(context, editing, subject, main.head, main.head, std::nullopt));
            break;
        case Service::Actions:
            if (subject.editing) {
                popups.close();
                client.ask(service, makeRequest(context, editing, subject, main.getFrom(), main.getTo(), std::nullopt));
            }
            break;
        case Service::Formatting:
            client.ask(service, makeRequest(context, editing, subject, main.head, main.head, std::nullopt));
            break;
        case Service::Diagnostics:
            diagnosedRevision.reset();
            diagnoseAtOnce = true;
            break;
        }
    }
}

// The diagnostics wait for a pause in the edits, and a hint for a pointer that rests, each asking for the frames that end its wait.
void LanguageServices::askDue(Context& context, const text::Editing& editing, const Subject& subject, double now) {
    if (client.offers(Service::Diagnostics) && diagnosedRevision != client.getRevision() && !client.isWaiting(Service::Diagnostics)) {
        if (diagnoseAtOnce || now - editedAt >= kDiagnoseDelay) {
            diagnoseAtOnce = false;
            diagnosedRevision = client.getRevision();
            const std::size_t caret = editing.getSelection().getMain().head;
            client.ask(Service::Diagnostics, makeRequest(context, editing, subject, caret, caret, std::nullopt));
        } else {
            context.requestFrame();
        }
    }

    if (!client.offers(Service::Hover) || !restOffset || hover || hoverAsked == restOffset || client.isWaiting(Service::Hover)) {
        return;
    }

    if (now - restStart < kHoverDelay) {
        context.requestFrame();
        return;
    }

    hoverAsked = restOffset;
    client.ask(Service::Hover, makeRequest(context, editing, subject, *restOffset, *restOffset, std::nullopt));
}

void LanguageServices::askSuggestions(Context& context, const text::Editing& editing, const Subject& subject, std::optional<char32_t> trigger) {
    const std::size_t caret = editing.getSelection().getMain().head;
    popups.close();
    suggestFrom = findWordStart(editing.getDocument(), caret);
    client.ask(Service::Suggestions, makeRequest(context, editing, subject, caret, caret, trigger));
}

LanguageProvider::Request LanguageServices::makeRequest(Context& context, const text::Editing& editing, const Subject& subject, std::size_t from, std::size_t to, std::optional<char32_t> trigger) const {
    const text::Document& document = editing.getDocument();
    return {
        .id = context.makeRequestId(),
        .revision = client.getRevision(),
        .document = std::string(subject.document),
        .language = std::string(subject.language),
        .text = document,
        .position = toPosition(document, from),
        .end = toPosition(document, to),
        .trigger = trigger,
    };
}

void LanguageServices::noteEdit(double now) {
    client.noteEdit();
    editedAt = now;
    hover.reset();
    hoverAsked.reset();
    if (popups.isShowingActions()) {
        popups.close();
    }
}

// A text that replaced the one shown keeps nothing that the provider answered about the one before.
void LanguageServices::noteReplaced(double now) {
    noteEdit(now);
    close();
    declined.reset();
    diagnosticsChanged = diagnosticsChanged || !diagnostics.empty();
    diagnostics.clear();
}

// A pointer that moves starts its rest again, and a hint closes once the pointer leaves the range it describes.
void LanguageServices::notePointer(std::optional<std::size_t> offset, double now) {
    if (offset == restOffset) {
        return;
    }

    restOffset = offset;
    restStart = now;
    hoverAsked.reset();
    client.cancel(Service::Hover);
    if (hover && (!offset || *offset < hoverRange.first || *offset > hoverRange.second)) {
        hover.reset();
    }
}

// A suggestion replaces the word before the caret with its text, and an action applies its edits, each as one step of undo, while a caret that left the word since the list showed accepts nothing.
text::Editing::Result LanguageServices::accept(text::Editing& editing, double now) {
    if (!popups.isOpen()) {
        return {};
    }

    if (popups.isShowingActions()) {
        const std::vector<LanguageProvider::Edit> edits = popups.getChosenAction().edits;
        popups.close();
        return applyEdits(editing, edits, text::Transaction::Kind::Command, now);
    }

    const std::size_t caret = editing.getSelection().getMain().head;
    if (editing.getSelection().size() != 1 || !suggestFrom || findWordStart(editing.getDocument(), caret) != *suggestFrom) {
        popups.close();
        return {};
    }

    const LanguageProvider::Suggestion& chosen = popups.getChosenSuggestion();
    const std::string text = chosen.insert.empty() ? chosen.label : chosen.insert;
    const std::size_t from = *suggestFrom;
    popups.close();
    declined.reset();
    return editing.replace(from, caret, text, text::Selection::cursor(from + text.size()), text::Transaction::Kind::Command, now);
}

void LanguageServices::close() {
    popups.close();
    signature.reset();
    client.cancel(Service::Suggestions);
    client.cancel(Service::Actions);
    client.cancel(Service::Signature);
}

// The signature shows above the caret, clear of the list below it, and the hint above the range it describes.
bool LanguageServices::draw(Context& context, const Anchors& anchors) {
    const bool picked = popups.draw(context, anchors.caret);
    if (signature) {
        const math::Color accent = context.getColor(Theme::Color::Accent);
        for (text::ColorRun& run : signatureColors) {
            run.color = accent;
        }

        const LanguagePopups::Card card{.title = signature->label, .titleColors = signatureColors, .body = signature->documentation, .anchor = anchors.caret, .side = PopupPlacement::Side::Top};
        static_cast<void>(LanguagePopups::drawCard(context, card, "##languageSignature"));
    }

    if (hover) {
        const LanguagePopups::Card card{.title = {}, .titleColors = {}, .body = hover->text, .anchor = anchors.hovered, .side = PopupPlacement::Side::Top};
        static_cast<void>(LanguagePopups::drawCard(context, card, "##languageHover"));
    }

    return picked;
}

// The active parameter takes the accent color where the label holds its text after the opening parenthesis of the call.
void LanguageServices::colorSignature() {
    signatureColors.clear();
    if (!signature || signature->active >= signature->parameters.size()) {
        return;
    }

    const std::string& parameter = signature->parameters[signature->active];
    const std::size_t open = signature->label.find('(');
    const std::size_t at = parameter.empty() ? std::string::npos : signature->label.find(parameter, open == std::string::npos ? 0 : open);
    if (at == std::string::npos) {
        return;
    }

    const std::string_view label = signature->label;
    const std::size_t begin = core::Utf8::countCodePoints(label.substr(0, at));
    signatureColors.push_back({.begin = begin, .end = begin + core::Utf8::countCodePoints(parameter)});
}

text::Editing::Result LanguageServices::applyEdits(text::Editing& editing, const std::vector<LanguageProvider::Edit>& edits, text::Transaction::Kind kind, double now) {
    const text::Document& document = editing.getDocument();
    std::vector<text::ChangeSet::Change> changes;
    changes.reserve(edits.size());
    for (const LanguageProvider::Edit& edit : edits) {
        const std::size_t from = toOffset(document, edit.from);
        const std::size_t to = toOffset(document, edit.to);
        if (to < from) {
            throw std::invalid_argument("The language provider answered an edit that ends before it starts, at line " + std::to_string(edit.from.line) + ".");
        }

        changes.push_back({.from = from, .to = to, .text = edit.text});
    }

    std::ranges::sort(changes, {}, &text::ChangeSet::Change::from);
    for (std::size_t index = 1; index < changes.size(); ++index) {
        if (changes[index].from < changes[index - 1].to) {
            throw std::invalid_argument("The language provider answered edits that overlap. Answer edits that lie apart.");
        }
    }

    const text::ChangeSet set(document.size(), changes);
    const text::Selection after = editing.getSelection().map(set);
    return editing.replace(std::move(changes), after, kind, now);
}

LanguageProvider::Position LanguageServices::toPosition(const text::Document& document, std::size_t offset) {
    using Unit = text::Document::Unit;
    const std::size_t line = document.getLineOf(offset);
    const std::size_t start = document.convert(document.getLineStart(line), Unit::Byte, Unit::CodePoint);
    return {.line = line + 1, .column = document.convert(offset, Unit::Byte, Unit::CodePoint) - start + 1};
}

std::size_t LanguageServices::toOffset(const text::Document& document, const LanguageProvider::Position& position) {
    using Unit = text::Document::Unit;
    if (position.line < 1 || position.line > document.getLineCount()) {
        throw std::invalid_argument("The language provider answered line " + std::to_string(position.line) + ", which the text does not hold. Lines count from 1.");
    }

    const std::size_t start = document.convert(document.getLineStart(position.line - 1), Unit::Byte, Unit::CodePoint);
    const std::size_t end = document.convert(document.getLineEnd(position.line - 1), Unit::Byte, Unit::CodePoint);
    if (position.column < 1 || position.column - 1 > end - start) {
        throw std::invalid_argument("The language provider answered column " + std::to_string(position.column) + " of line " + std::to_string(position.line) + ", which the line does not hold. Columns count code points from 1.");
    }

    return document.convert(start + position.column - 1, Unit::CodePoint, Unit::Byte);
}

bool LanguageServices::isWordCharacter(char32_t character) noexcept {
    const bool lower = character >= U'a' && character <= U'z';
    const bool upper = character >= U'A' && character <= U'Z';
    const bool digit = character >= U'0' && character <= U'9';
    return lower || upper || digit || character == U'_' || character >= 0x80U;
}

// The word is read from the start of its line into the buffer, which keeps its storage, so a list that follows the caret every frame allocates nothing.
std::size_t LanguageServices::findWordStart(const text::Document& document, std::size_t offset) {
    const std::size_t lineStart = document.getLineStart(document.getLineOf(offset));
    lineText.clear();
    document.appendText(lineStart, offset, lineText);
    std::size_t start = lineText.size();
    while (start > 0) {
        std::size_t previous = start - 1;
        while (previous > 0 && (static_cast<unsigned char>(lineText[previous]) & 0xC0U) == 0x80U) {
            --previous;
        }

        std::size_t at = previous;
        if (!isWordCharacter(core::Utf8::decode(lineText, at))) {
            break;
        }

        start = previous;
    }

    lineText.erase(0, start);
    return lineStart + start;
}

// The word around an offset, as far as its characters reach on either side.
std::pair<std::size_t, std::size_t> LanguageServices::findWord(const text::Document& document, std::size_t offset) {
    const std::size_t from = findWordStart(document, offset);
    const std::size_t lineEnd = document.getLineEnd(document.getLineOf(offset));
    using Unit = text::Document::Unit;
    std::size_t to = offset;
    while (to < lineEnd && isWordCharacter(document.getCodePoint(to))) {
        to = document.convert(document.convert(to, Unit::Byte, Unit::CodePoint) + 1, Unit::CodePoint, Unit::Byte);
    }

    return {from, to};
}

} // namespace haylen::ui
