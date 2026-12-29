// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `bfda48b84c86f2793a52692c0f0b4f472a0e20b0f0770d1b48e2e93b15ae1111`.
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
        std::function<void(const haylen::platform::Rumble& rumble)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void rumble(const haylen::platform::Rumble& rumble) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(rumble);
        }
    }
};

} // namespace haylen::test
