// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `397b1a4ad9d316c67a76e154026218cfbbb17371e8c1ef32843beb3b2e57df64`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/DrawerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.Drawer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugDrawer final : public haylen::debug::DrawerProvider {
  public:
    struct Answers {
        std::function<void(haylen::debug::DebugDrawClient target)> draw;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void draw(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(target);
        }
    }
};

} // namespace haylen::test
