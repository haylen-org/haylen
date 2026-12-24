// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `29bf281138226e09b3a6e47c2fe712d8f0cf68d88bb98597e77212442978f050`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/VectorFormatsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.VectorFormats`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVectorFormats final : public haylen::graphics::VectorFormatsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::graphics::VectorFormatClient format, HaylenOwner owner)> add;
        std::function<void(HaylenHandle format)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::graphics::VectorFormatClient format, HaylenOwner owner) override {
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
