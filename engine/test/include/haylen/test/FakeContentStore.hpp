// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `ba65a16df29ee01112d7b7579d18f7928390b5ded53b8257f3f5d0b7e5d403df`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/StoreProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.Store`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentStore final : public haylen::content::StoreProvider {
  public:
    struct Answers {
        std::function<haylen::content::StoreFilesClient(std::string_view identifier)> open;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::content::StoreFilesClient open(std::string_view identifier) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(identifier);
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
