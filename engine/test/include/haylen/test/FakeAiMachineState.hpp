// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `7e8c7fb62c40345a8ba407e2f8d48caadae58f81b9e97d03832738de343a1e6a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/MachineStateProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ai.MachineState`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiMachineState final : public haylen::ai::MachineStateProvider {
  public:
    struct Answers {
        std::function<void()> enter;
        std::function<void(float deltaSeconds)> update;
        std::function<void()> exit;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void enter() override {
        calls.emplace_back("enter");
        if (answers.enter) {
            answers.enter();
        }
    }

    void update(float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(deltaSeconds);
        }
    }

    void exit() override {
        calls.emplace_back("exit");
        if (answers.exit) {
            answers.exit();
        }
    }
};

} // namespace haylen::test
