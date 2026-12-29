// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `09c54cb391aad948ec33eae0de8db26ef010cbc7486a72ab01aa17e06cb270bb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.UserData`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformUserData final : public haylen::platform::UserDataProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view identifier)> getFolder;
        std::function<std::string_view(std::string_view identifier)> getCacheFolder;
        std::function<void()> persist;
        std::function<std::string_view()> getRefusal;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getFolder(std::string_view identifier) override {
        calls.emplace_back("getFolder");
        if (answers.getFolder) {
            return answers.getFolder(identifier);
        }
        return {};
    }

    [[nodiscard]] std::string_view getCacheFolder(std::string_view identifier) override {
        calls.emplace_back("getCacheFolder");
        if (answers.getCacheFolder) {
            return answers.getCacheFolder(identifier);
        }
        return {};
    }

    void persist() override {
        calls.emplace_back("persist");
        if (answers.persist) {
            answers.persist();
        }
    }

    [[nodiscard]] std::string_view getRefusal() override {
        calls.emplace_back("getRefusal");
        if (answers.getRefusal) {
            return answers.getRefusal();
        }
        return {};
    }
};

} // namespace haylen::test
