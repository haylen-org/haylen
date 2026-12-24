// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `4318c35c6031e85eebbdb4e1e16966c3bfbf733457b28ec4895af62772fe288b`.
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

    HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, haylen::debug::ConsoleCommandClient command, HaylenOwner owner) override {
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
