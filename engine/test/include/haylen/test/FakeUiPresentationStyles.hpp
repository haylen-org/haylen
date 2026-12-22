// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `54308dbd233c38986535452e9d3c73241adec423c711d42db5110c6738eee077`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/PresentationStylesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.PresentationStyles`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiPresentationStyles final : public haylen::ui::PresentationStylesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::ui::PresentationStyleClient style, HaylenOwner owner)> add;
        std::function<void(HaylenHandle style)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::ui::PresentationStyleClient style, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, style, owner);
        }
        return {};
    }

    void remove(HaylenHandle style) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(style);
        }
    }
};

} // namespace haylen::test
