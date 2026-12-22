// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `561aff85b88363e6f112fb8f2d8d64405f165e44b1318b481060f4299daf6aa8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/VirtualGamepadProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.VirtualGamepad`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputVirtualGamepad final : public haylen::input::VirtualGamepadProvider {
  public:
    struct Answers {
        std::function<void(float low, float high, float seconds)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void rumble(float low, float high, float seconds) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(low, high, seconds);
        }
    }
};

} // namespace haylen::test
