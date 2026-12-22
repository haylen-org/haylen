// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `80d3f0e59606058b430094804ca5716bdda0619b19874029bb190d2d965c6b94`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/VirtualGamepadsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.VirtualGamepads`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputVirtualGamepads final : public haylen::input::VirtualGamepadsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::VirtualGamepadClient gamepad, const haylen::input::VirtualGamepadsClient::Description& description, HaylenOwner owner)> add;
        std::function<void(HaylenHandle gamepad)> remove;
        std::function<void(HaylenHandle gamepad, const haylen::input::VirtualGamepadsClient::State& state)> write;
        std::function<std::uint32_t(HaylenHandle gamepad)> getGamepad;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::input::VirtualGamepadClient gamepad, const haylen::input::VirtualGamepadsClient::Description& description, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(gamepad, description, owner);
        }
        return {};
    }

    void remove(HaylenHandle gamepad) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(gamepad);
        }
    }

    void write(HaylenHandle gamepad, const haylen::input::VirtualGamepadsClient::State& state) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(gamepad, state);
        }
    }

    [[nodiscard]] std::uint32_t getGamepad(HaylenHandle gamepad) override {
        calls.emplace_back("getGamepad");
        if (answers.getGamepad) {
            return answers.getGamepad(gamepad);
        }
        return {};
    }
};

} // namespace haylen::test
