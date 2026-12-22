// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `55314b487d0b23753a8663ae9a710a705808074c887e0ad0d16d8089063dad61`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/ResumeStoreProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.ResumeStore`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageResumeStore final : public haylen::storage::ResumeStoreProvider {
  public:
    struct Answers {
        std::function<void(std::string_view section, std::string_view value)> keep;
        std::function<haylen::storage::ResumeStoreClient::Restored(std::string_view section)> getRestored;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void keep(std::string_view section, std::string_view value) override {
        calls.emplace_back("keep");
        if (answers.keep) {
            answers.keep(section, value);
        }
    }

    [[nodiscard]] haylen::storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
        calls.emplace_back("getRestored");
        if (answers.getRestored) {
            return answers.getRestored(section);
        }
        return {};
    }
};

} // namespace haylen::test
