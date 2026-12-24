// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `9495c8807922950f2ac766e72bf8a496a7fbf48588ec2835157e41ce12386bee`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/GamepadMappingsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.GamepadMappings`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputGamepadMappings final : public haylen::input::GamepadMappingsProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(const haylen::input::GamepadMappingsClient::Mapping& mapping, HaylenOwner owner)> add;
        std::function<void(std::uint32_t mapping)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    std::uint32_t add(const haylen::input::GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(mapping, owner);
        }
        return {};
    }

    void remove(std::uint32_t mapping) noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(mapping);
        }
    }
};

} // namespace haylen::test
