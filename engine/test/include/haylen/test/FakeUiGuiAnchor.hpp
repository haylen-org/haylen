// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `86b6d3bf1f4715a2ee53c3a9f2109774468e04c7bf6ab06bf477de651de104ff`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/GuiAnchorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.GuiAnchor`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiGuiAnchor final : public haylen::ui::GuiAnchorProvider {
  public:
    struct Answers {
        std::function<haylen::ui::GuiAnchorClient::Spot(const haylen::ui::GuiAnchorClient::Frame& frame)> locate;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::ui::GuiAnchorClient::Spot locate(const haylen::ui::GuiAnchorClient::Frame& frame) override {
        calls.emplace_back("locate");
        if (answers.locate) {
            return answers.locate(frame);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
