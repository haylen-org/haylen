#include "text/ContractLanguageSegmenter.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::text {

template <std::invocable<> Function> bool ContractLanguageSegmenter::ask(bool& supported, Function&& function) {
    if (!supported) {
        return false;
    }

    try {
        return std::forward<Function>(function)();
    } catch (const core::ContractError& failure) {
        if (failure.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
            throw;
        }
    }

    supported = false;
    return false;
}

void ContractLanguageSegmenter::segmentScripts(std::u32string_view text, std::span<std::uint32_t> scripts) {
    encode(text);
    std::vector<ScriptRun> found;
    for (std::size_t index = 0; index < scripts.size(); ++index) {
        if (index == 0 || scripts[index] != scripts[index - 1]) {
            found.push_back({.from = offsets[index], .to = offsets[index], .script = writeTag(scripts[index])});
        }

        found.back().to = offsets[index + 1];
    }

    std::vector<HaylenTextLanguageSegmenterScriptRun> given;
    std::ranges::transform(found, std::back_inserter(given), [](const ScriptRun& run) { return LanguageSegmenterClient::ScriptRun::toC({.from = run.from, .to = run.to, .script = run.script}); });

    std::vector<ScriptRun> runs;
    if (!ask(changesScripts, [&] { return client.segmentScripts(encoded, given, HaylenSink{.write = &ContractLanguageSegmenter::collectScript, .user = &runs}); })) {
        return;
    }

    std::uint32_t reached = 0;
    for (const ScriptRun& run : runs) {
        if (run.from != reached || run.to <= run.from) {
            throw std::runtime_error("A language segmenter gave script runs that do not follow each other from the byte " + std::to_string(reached) + " of the text. Give runs that cover the whole text in order.");
        }

        const std::uint32_t tag = readTag(run.script);
        const std::span part = scripts.subspan(findCodePoint(run.from), findCodePoint(run.to) - findCodePoint(run.from));
        std::ranges::fill(part, tag);
        reached = run.to;
    }

    if (reached != encoded.size()) {
        throw std::runtime_error("A language segmenter gave script runs that end at the byte " + std::to_string(reached) + " of a text of " + std::to_string(encoded.size()) + " bytes. Give runs that cover the whole text in order.");
    }
}

void ContractLanguageSegmenter::segmentCharacters(std::u32string_view text, std::vector<bool>& starts) {
    encode(text);
    std::vector<HaylenTextLanguageSegmenterCharacterStart> found;
    for (std::size_t index = 0; index < starts.size(); ++index) {
        if (starts[index]) {
            found.push_back(LanguageSegmenterClient::CharacterStart::toC({.offset = offsets[index]}));
        }
    }

    std::vector<std::uint32_t> places;
    if (!ask(changesCharacters, [&] { return client.segmentCharacters(encoded, found, HaylenSink{.write = &ContractLanguageSegmenter::collectStart, .user = &places}); })) {
        return;
    }

    starts.assign(text.size(), false);
    for (const std::uint32_t place : places) {
        const std::size_t index = findCodePoint(place);
        if (index < starts.size()) {
            starts[index] = true;
        }
    }
}

void ContractLanguageSegmenter::segmentLines(std::u32string_view text, std::string_view language, std::span<Segmenter::Break> breaks) {
    encode(text);
    std::vector<HaylenTextLanguageSegmenterLineBreak> found;
    for (std::size_t index = 0; index < breaks.size(); ++index) {
        if (breaks[index] != Segmenter::Break::Never) {
            found.push_back(LanguageSegmenterClient::LineBreak::toC({.offset = offsets[index + 1], .kind = toKind(breaks[index])}));
        }
    }

    std::vector<LineBreak> places;
    if (!ask(changesLines, [&] { return client.segmentLines(encoded, language, found, HaylenSink{.write = &ContractLanguageSegmenter::collectBreak, .user = &places}); })) {
        return;
    }

    const Segmenter::Break last = breaks.back();
    std::ranges::fill(breaks, Segmenter::Break::Never);
    for (const LineBreak& place : places) {
        const std::size_t index = findCodePoint(place.offset);
        if (index == 0) {
            throw std::runtime_error("A language segmenter broke a line before the first character of the text. Give the byte where the next line starts, after the first character.");
        }

        breaks[index - 1] = toBreak(place.kind);
    }

    breaks.back() = last;
}

LanguageSegmenterClient::BreakKind ContractLanguageSegmenter::toKind(Segmenter::Break value) noexcept {
    switch (value) {
    case Segmenter::Break::Overflow:
        return LanguageSegmenterClient::BreakKind::Overflow;
    case Segmenter::Break::Mandatory:
        return LanguageSegmenterClient::BreakKind::Mandatory;
    case Segmenter::Break::Never:
    case Segmenter::Break::Allowed:
        break;
    }

    return LanguageSegmenterClient::BreakKind::Allowed;
}

Segmenter::Break ContractLanguageSegmenter::toBreak(LanguageSegmenterClient::BreakKind kind) noexcept {
    switch (kind) {
    case LanguageSegmenterClient::BreakKind::Overflow:
        return Segmenter::Break::Overflow;
    case LanguageSegmenterClient::BreakKind::Mandatory:
        return Segmenter::Break::Mandatory;
    case LanguageSegmenterClient::BreakKind::Allowed:
        break;
    }

    return Segmenter::Break::Allowed;
}

std::string ContractLanguageSegmenter::writeTag(std::uint32_t tag) {
    return {static_cast<char>(tag >> 24U), static_cast<char>((tag >> 16U) & 0xFFU), static_cast<char>((tag >> 8U) & 0xFFU), static_cast<char>(tag & 0xFFU)};
}

std::uint32_t ContractLanguageSegmenter::readTag(std::string_view script) {
    if (script.size() != 4) {
        throw std::runtime_error("A language segmenter named the script \"" + std::string(script) + "\". Name a script by the four letters of its ISO 15924 tag, such as \"Latn\".");
    }

    std::uint32_t tag = 0;
    for (const char letter : script) {
        tag = tag << 8U | static_cast<unsigned char>(letter);
    }

    return tag;
}

void ContractLanguageSegmenter::encode(std::u32string_view text) {
    encoded.clear();
    offsets.clear();
    for (const char32_t codePoint : text) {
        offsets.push_back(static_cast<std::uint32_t>(encoded.size()));
        core::Utf8::append(encoded, codePoint);
    }

    offsets.push_back(static_cast<std::uint32_t>(encoded.size()));
}

std::size_t ContractLanguageSegmenter::findCodePoint(std::uint32_t offset) const {
    const auto found = std::ranges::lower_bound(offsets, offset);
    if (found == offsets.end() || *found != offset) {
        throw std::runtime_error("A language segmenter named the byte " + std::to_string(offset) + " of a text of " + std::to_string(encoded.size()) + " bytes, where no character starts.");
    }

    return static_cast<std::size_t>(std::distance(offsets.begin(), found));
}

void ContractLanguageSegmenter::collectScript(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const LanguageSegmenterClient::ScriptRun run = LanguageSegmenterClient::ScriptRun::fromC(*static_cast<const HaylenTextLanguageSegmenterScriptRun*>(item));
        static_cast<std::vector<ScriptRun>*>(user)->push_back({.from = run.from, .to = run.to, .script = std::string(run.script)});
    });
    // clang-format on
}

void ContractLanguageSegmenter::collectStart(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        static_cast<std::vector<std::uint32_t>*>(user)->push_back(static_cast<const HaylenTextLanguageSegmenterCharacterStart*>(item)->offset);
    });
    // clang-format on
}

void ContractLanguageSegmenter::collectBreak(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const LanguageSegmenterClient::LineBreak place = LanguageSegmenterClient::LineBreak::fromC(*static_cast<const HaylenTextLanguageSegmenterLineBreak*>(item));
        static_cast<std::vector<LineBreak>*>(user)->push_back({.offset = place.offset, .kind = place.kind});
    });
    // clang-format on
}

} // namespace haylen::text
