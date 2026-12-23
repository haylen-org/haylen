// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `534a7810ac6a413d02d54dffbb1bc40160f1ec636e3fd849c3ad17ff93b22521`.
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
        std::function<std::string_view(std::string_view identifier)> getDirectory;
        std::function<std::string_view(std::string_view identifier)> getCacheDirectory;
        std::function<void()> persist;
        std::function<std::string_view()> getRefusal;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override {
        calls.emplace_back("getDirectory");
        if (answers.getDirectory) {
            return answers.getDirectory(identifier);
        }
        return {};
    }

    [[nodiscard]] std::string_view getCacheDirectory(std::string_view identifier) override {
        calls.emplace_back("getCacheDirectory");
        if (answers.getCacheDirectory) {
            return answers.getCacheDirectory(identifier);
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
