// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `e9db3c30c3646fe56076bf7e13108592eb346101f9fc0820b20a9b096c6ba4f3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/InspectorProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Inspector`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugInspector final : public haylen::debug::InspectorProvider {
  public:
    struct Answers {
        std::function<void(bool visible)> setVisible;
        std::function<bool()> isVisible;
        std::function<std::string_view(std::string_view path)> list;
        std::function<void(std::string_view path, std::string_view value)> set;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setVisible(bool visible) override {
        calls.emplace_back("setVisible");
        if (answers.setVisible) {
            answers.setVisible(visible);
        }
    }

    [[nodiscard]] bool isVisible() noexcept override {
        calls.emplace_back("isVisible");
        if (answers.isVisible) {
            return answers.isVisible();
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
