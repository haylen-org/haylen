// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c3d5c84ec51f092caa357f07891e7defd2b43d3082da4f4cd41cbf307ba65878`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/NavigationEffectProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.NavigationEffect`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiNavigationEffect final : public haylen::ui::NavigationEffectProvider {
  public:
    struct Answers {
        std::function<haylen::ui::NavigationEffectClient::Pose(const haylen::ui::NavigationEffectClient::Frame& frame)> pose;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::ui::NavigationEffectClient::Pose pose(const haylen::ui::NavigationEffectClient::Frame& frame) override {
        calls.emplace_back("pose");
        if (answers.pose) {
            return answers.pose(frame);
        }
        return {};
    }
};

} // namespace haylen::test
