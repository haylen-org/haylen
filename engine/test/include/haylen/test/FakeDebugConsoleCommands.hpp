// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `17fb0a09159ac3ae3a64953f14e7fb1ee510f7c1588a66590e291eef1499d489`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/ConsoleCommandsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.ConsoleCommands`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugConsoleCommands final : public haylen::debug::ConsoleCommandsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, haylen::debug::ConsoleCommandClient command, HaylenOwner owner)> add;
        std::function<void(HaylenHandle command)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, haylen::debug::ConsoleCommandClient command, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, help, parameters, command, owner);
        }
        return {};
    }

    void remove(HaylenHandle command) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(command);
        }
    }
};

} // namespace haylen::test
