// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `bd2c8053c454443ce39c22221c511dd8e4953e3e7136cedcb269303bd101e5fd`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ComponentChildrenProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.ComponentChildren`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiComponentChildren final : public haylen::ui::ComponentChildrenProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getCount;
        std::function<haylen::math::Vec2(std::uint32_t index, haylen::math::Vec2 available)> measure;
        std::function<void(std::uint32_t index, haylen::math::Rect2D bounds)> place;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 measure(std::uint32_t index, haylen::math::Vec2 available) override {
        calls.emplace_back("measure");
        if (answers.measure) {
            return answers.measure(index, available);
        }
        return {};
    }

    void place(std::uint32_t index, haylen::math::Rect2D bounds) override {
        calls.emplace_back("place");
        if (answers.place) {
            answers.place(index, bounds);
        }
    }
};

} // namespace haylen::test
