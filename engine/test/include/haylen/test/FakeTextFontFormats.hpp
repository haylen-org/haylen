// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `74e185a46fabc6dea86b9504c93ba4d5af754a5fca8710c50172f915e25ec4d6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/FontFormatsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.FontFormats`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextFontFormats final : public haylen::text::FontFormatsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::text::FontFormatClient format, HaylenOwner owner)> add;
        std::function<void(HaylenHandle format)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::text::FontFormatClient format, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(format, owner);
        }
        return {};
    }

    void remove(HaylenHandle format) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(format);
        }
    }
};

} // namespace haylen::test
