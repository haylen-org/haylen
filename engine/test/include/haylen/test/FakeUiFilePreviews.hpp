// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `ffa4000b7e1c5c726c71b5c519aaa63838df769cd02e6f523947628dd6a7291d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/FilePreviewsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.FilePreviews`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiFilePreviews final : public haylen::ui::FilePreviewsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view type, const haylen::ui::FilePreviewsClient::View& view, HaylenOwner owner)> add;
        std::function<void(HaylenHandle view)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view type, const haylen::ui::FilePreviewsClient::View& view, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(type, view, owner);
        }
        return {};
    }

    void remove(HaylenHandle view) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(view);
        }
    }
};

} // namespace haylen::test
