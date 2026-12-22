// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `ad66a1fb48495db19bd156937f9f155dad2c7384b225ca96563a435c03f0290c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ProcessModeSourceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.ProcessModeSource`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreProcessModeSource final : public haylen::core::ProcessModeSourceProvider {
  public:
    struct Answers {
        std::function<haylen::core::ProcessMode()> getProcessMode;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::core::ProcessMode getProcessMode() noexcept override {
        calls.emplace_back("getProcessMode");
        if (answers.getProcessMode) {
            return answers.getProcessMode();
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
