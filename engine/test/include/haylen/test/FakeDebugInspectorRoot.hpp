// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `7d678c536e872459a3de3a06eaf3b6d60e3193e55027677ed2b213438c4aed4f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/InspectorRootProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.InspectorRoot`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugInspectorRoot final : public haylen::debug::InspectorRootProvider {
  public:
    struct Answers {
        std::function<std::string_view()> summarize;
        std::function<std::string_view(std::string_view path)> list;
        std::function<void(std::string_view path, std::string_view value)> set;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view summarize() override {
        calls.emplace_back("summarize");
        if (answers.summarize) {
            return answers.summarize();
        }
        return {};
    }

    [[nodiscard]] std::string_view list(std::string_view path) override {
        calls.emplace_back("list");
        if (answers.list) {
            return answers.list(path);
        }
        return {};
    }

    void set(std::string_view path, std::string_view value) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(path, value);
        }
    }
};

} // namespace haylen::test
