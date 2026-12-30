// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `6a60b16de1c2166318025aeb246cf2273864aaa4deef3609e2effe416a09b420`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/SharedContainerProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.SharedContainer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSharedContainer final : public haylen::storage::SharedContainerProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view group)> getFolder;
        std::function<haylen::platform::Answer(std::string_view group)> getAccess;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getFolder(std::string_view group) override {
        calls.emplace_back("getFolder");
        if (answers.getFolder) {
            return answers.getFolder(group);
        }
        return {};
    }

    [[nodiscard]] haylen::platform::Answer getAccess(std::string_view group) override {
        calls.emplace_back("getAccess");
        if (answers.getAccess) {
            return answers.getAccess(group);
        }
        return haylen::storage::SharedContainerProvider::getAccess(group);
    }
};

} // namespace haylen::test
