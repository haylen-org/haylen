// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `47a824a713d40685f17d028b52182c74aafe11f83786fcc0c333a1b0f270f058`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/GlyphSetProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.GlyphSet`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputGlyphSet final : public haylen::input::GlyphSetProvider {
  public:
    struct Answers {
        std::function<std::string_view(const haylen::input::GlyphSetClient::Request& request)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view find(const haylen::input::GlyphSetClient::Request& request) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(request);
        }
        return {};
    }
};

} // namespace haylen::test
