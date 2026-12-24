// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `b6b43049db50e4b01c1cc8ab81bbe62361a35a04ea1f862f80a96e5f7c332d06`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/LanguageSegmenterProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.LanguageSegmenter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextLanguageSegmenter final : public haylen::text::LanguageSegmenterProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view text, std::span<const HaylenTextLanguageSegmenterScriptRun> found, HaylenSink runs)> segmentScripts;
        std::function<bool(std::string_view text, std::span<const HaylenTextLanguageSegmenterCharacterStart> found, HaylenSink starts)> segmentCharacters;
        std::function<bool(std::string_view text, std::string_view language, std::span<const HaylenTextLanguageSegmenterLineBreak> found, HaylenSink breaks)> segmentLines;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool segmentScripts(std::string_view text, std::span<const HaylenTextLanguageSegmenterScriptRun> found, HaylenSink runs) override {
        calls.emplace_back("segmentScripts");
        if (answers.segmentScripts) {
            return answers.segmentScripts(text, found, runs);
        }
        return haylen::text::LanguageSegmenterProvider::segmentScripts(text, found, runs);
    }

    [[nodiscard]] bool segmentCharacters(std::string_view text, std::span<const HaylenTextLanguageSegmenterCharacterStart> found, HaylenSink starts) override {
        calls.emplace_back("segmentCharacters");
        if (answers.segmentCharacters) {
            return answers.segmentCharacters(text, found, starts);
        }
        return haylen::text::LanguageSegmenterProvider::segmentCharacters(text, found, starts);
    }

    [[nodiscard]] bool segmentLines(std::string_view text, std::string_view language, std::span<const HaylenTextLanguageSegmenterLineBreak> found, HaylenSink breaks) override {
        calls.emplace_back("segmentLines");
        if (answers.segmentLines) {
            return answers.segmentLines(text, language, found, breaks);
        }
        return haylen::text::LanguageSegmenterProvider::segmentLines(text, language, found, breaks);
    }
};

} // namespace haylen::test
