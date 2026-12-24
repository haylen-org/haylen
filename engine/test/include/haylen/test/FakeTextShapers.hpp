// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `fb13bfac4e87b23aa726f9a03624db9e7c1197ac7729d884ccadaab1452e09d0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/ShapersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.Shapers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextShapers final : public haylen::text::ShapersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::text::ShaperClient shaper, HaylenOwner owner)> add;
        std::function<void(HaylenHandle shaper)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::text::ShaperClient shaper, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(shaper, owner);
        }
        return {};
    }

    void remove(HaylenHandle shaper) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(shaper);
        }
    }
};

} // namespace haylen::test
