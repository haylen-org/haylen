// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `461f668f29190686babcd34eb9fe0a03b5b715fc9953d088ca29da9816ee6015`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/ModuleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.lua.Module`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaModule final : public haylen::lua::ModuleProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getSource;
        std::function<std::uint32_t()> getFieldCount;
        std::function<haylen::lua::ModuleClient::Field(std::uint32_t index)> getField;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getSource() noexcept override {
        calls.emplace_back("getSource");
        if (answers.getSource) {
            return answers.getSource();
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getFieldCount() noexcept override {
        calls.emplace_back("getFieldCount");
        if (answers.getFieldCount) {
            return answers.getFieldCount();
        }
        return {};
    }

    [[nodiscard]] haylen::lua::ModuleClient::Field getField(std::uint32_t index) override {
        calls.emplace_back("getField");
        if (answers.getField) {
            return answers.getField(index);
        }
        return {};
    }
};

} // namespace haylen::test
