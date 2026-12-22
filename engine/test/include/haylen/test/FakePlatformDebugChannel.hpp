// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `530521bcf9f78a5e420edfb612bf5ebd92da912903655280823183281775c50b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/DebugChannelProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.DebugChannel`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformDebugChannel final : public haylen::platform::DebugChannelProvider {
  public:
    struct Answers {
        std::function<void(std::string_view message)> send;
        std::function<bool()> canHalt;
        std::function<bool()> pumpHalted;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void send(std::string_view message) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(message);
        }
    }

    [[nodiscard]] bool canHalt() noexcept override {
        calls.emplace_back("canHalt");
        if (answers.canHalt) {
            return answers.canHalt();
        }
        return {};
    }

    [[nodiscard]] bool pumpHalted() override {
        calls.emplace_back("pumpHalted");
        if (answers.pumpHalted) {
            return answers.pumpHalted();
        }
        return {};
    }
};

} // namespace haylen::test
