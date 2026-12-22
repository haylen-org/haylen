// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `56f38c6bc0c1015a530c8195698d1a460dbde2fe18611c4001b76f3a78bb8af9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/CrashReportsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.CrashReports`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformCrashReports final : public haylen::platform::CrashReportsProvider {
  public:
    struct Answers {
        std::function<void(std::string_view path)> setReport;
        std::function<std::uint64_t()> getContextRoom;
        std::function<void(std::string_view json)> setContext;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setReport(std::string_view path) override {
        calls.emplace_back("setReport");
        if (answers.setReport) {
            answers.setReport(path);
        }
    }

    [[nodiscard]] std::uint64_t getContextRoom() noexcept override {
        calls.emplace_back("getContextRoom");
        if (answers.getContextRoom) {
            return answers.getContextRoom();
        }
        return {};
    }

    void setContext(std::string_view json) noexcept override {
        calls.emplace_back("setContext");
        if (answers.setContext) {
            answers.setContext(json);
        }
    }
};

} // namespace haylen::test
