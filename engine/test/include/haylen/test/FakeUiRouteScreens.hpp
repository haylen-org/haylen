// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `e7c28c02bea92b283addd43c16efbbf1e0d73b37daf97f1884728896094a962c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/RouteScreensProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.RouteScreens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiRouteScreens final : public haylen::ui::RouteScreensProvider {
  public:
    struct Answers {
        std::function<haylen::ui::ScreenClient(std::string_view route, const haylen::core::Variant& parameters)> makeScreen;
        std::function<void(std::string_view link)> unmatched;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::ui::ScreenClient makeScreen(std::string_view route, const haylen::core::Variant& parameters) override {
        calls.emplace_back("makeScreen");
        if (answers.makeScreen) {
            return answers.makeScreen(route, parameters);
        }
        return {};
    }

    void unmatched(std::string_view link) noexcept override {
        calls.emplace_back("unmatched");
        if (answers.unmatched) {
            answers.unmatched(link);
        }
    }
};

} // namespace haylen::test
