// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `e5054e6b90b5059394fd762e6fcafae8b34e9633dbb9cf468fd842070c9a56ce`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ProcessProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Process`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreProcess final : public haylen::core::ProcessProvider {
  public:
    struct Answers {
        std::function<void(std::int32_t status, std::string_view reason)> exit;
        std::function<void(std::string_view reason, HaylenOwner owner)> holdEngine;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void exit(std::int32_t status, std::string_view reason) override {
        calls.emplace_back("exit");
        if (answers.exit) {
            answers.exit(status, reason);
        }
    }

    void holdEngine(std::string_view reason, HaylenOwner owner) override {
        calls.emplace_back("holdEngine");
        if (answers.holdEngine) {
            answers.holdEngine(reason, owner);
        }
    }
};

} // namespace haylen::test
